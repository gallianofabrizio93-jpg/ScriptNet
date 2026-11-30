#include "ScriptNetSlotBuilding.h"
#include "ScriptNetNetwork.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FGInventoryComponent.h"
#include "Resources/FGItemDescriptor.h"

AScriptNetSlotBuilding::AScriptNetSlotBuilding(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
}

void AScriptNetSlotBuilding::EnsureArrays()
{
	const int32 OldTypes = SlotTypes.Num();
	SlotTypes.SetNum(NumSlots);
	for (int32 i = 0; i < NumSlots; ++i)
	{
		if (i >= OldTypes || SlotTypes[i] < -1 || SlotTypes[i] >= GetNumTypes())
		{
			SlotTypes[i] = -1;
		}
	}
	if (SlotTexts.Num() != NumSlots) SlotTexts.SetNum(NumSlots);
	if (SlotValues.Num() != NumSlots) SlotValues.SetNumZeroed(NumSlots);
	const int32 OldColors = SlotColors.Num();
	SlotColors.SetNum(NumSlots);
	for (int32 i = OldColors; i < NumSlots; ++i) SlotColors[i] = FLinearColor(0.2f, 1.f, 0.3f);
	SlotPresses.SetNumZeroed(NumSlots);
}

void AScriptNetSlotBuilding::BeginPlay()
{
	Super::BeginPlay();

	EnsureArrays();

	USceneComponent* Root = GetRootComponent();
	SlotMeshComps.SetNum(NumSlots);
	SlotTextComps.SetNum(NumSlots);
	for (int32 i = 0; i < NumSlots; ++i)
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("SlotMesh%d"), i));
		Mesh->SetupAttachment(Root);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->RegisterComponent();
		SlotMeshComps[i] = Mesh;

		UTextRenderComponent* Text = NewObject<UTextRenderComponent>(this, *FString::Printf(TEXT("SlotText%d"), i));
		Text->SetupAttachment(Root);
		Text->SetMobility(EComponentMobility::Movable);
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Text->RegisterComponent();
		SlotTextComps[i] = Text;
	}
	RefreshAllVisuals();
}

void AScriptNetSlotBuilding::GetDismantleRefund_Implementation(TArray<FInventoryStack>& out_refund, bool noBuildCostEnabled) const
{
	Super::GetDismantleRefund_Implementation(out_refund, noBuildCostEnabled);
	// Eingesetzte Bauteile zurueckgeben
	for (const int32 Type : SlotTypes)
	{
		TSubclassOf<UFGItemDescriptor> Item = GetTypeItem(Type);
		if (Item)
		{
			out_refund.Add(FInventoryStack(1, Item));
		}
	}
}

int32 AScriptNetSlotBuilding::GetSlotType(int32 Slot) const
{
	return SlotTypes.IsValidIndex(Slot) ? SlotTypes[Slot] : -1;
}

int32 AScriptNetSlotBuilding::FindTypeByKey(const FString& Key) const
{
	for (int32 i = 0; i < TypeKeys.Num(); ++i)
	{
		if (TypeKeys[i].Equals(Key, ESearchCase::IgnoreCase)) return i;
	}
	return -1;
}

TSubclassOf<UFGItemDescriptor> AScriptNetSlotBuilding::GetTypeItem(int32 Type) const
{
	return AcceptedItems.IsValidIndex(Type) ? AcceptedItems[Type] : nullptr;
}

int32 AScriptNetSlotBuilding::CountType(const FString& Key) const
{
	const int32 Type = FindTypeByKey(Key);
	int32 Count = 0;
	for (const int32 T : SlotTypes)
	{
		if (T == Type && Type >= 0) ++Count;
	}
	return Count;
}

bool AScriptNetSlotBuilding::InsertFromInventory(int32 Slot, int32 Type, UFGInventoryComponent* Inventory, FString& OutError)
{
	if (!SlotTypes.IsValidIndex(Slot)) { OutError = TEXT("Ungueltiger Platz"); return false; }
	if (SlotTypes[Slot] >= 0) { OutError = TEXT("Platz ist schon belegt"); return false; }
	TSubclassOf<UFGItemDescriptor> Item = GetTypeItem(Type);
	if (!Item) { OutError = TEXT("Dieses Bauteil passt hier nicht"); return false; }
	if (!Inventory || !Inventory->HasItems(Item, 1))
	{
		OutError = FString::Printf(TEXT("Kein '%s' im Inventar"), *GetTypeName(Type));
		return false;
	}
	Inventory->Remove(Item, 1);
	SlotTypes[Slot] = Type;
	SlotTexts[Slot] = FString();
	SlotValues[Slot] = 0.f;
	SlotPresses[Slot] = 0;
	RefreshSlotVisual(Slot);
	BumpVersion();
	return true;
}

bool AScriptNetSlotBuilding::RemoveToInventory(int32 Slot, UFGInventoryComponent* Inventory, FString& OutError)
{
	if (!SlotTypes.IsValidIndex(Slot) || SlotTypes[Slot] < 0) { OutError = TEXT("Platz ist leer"); return false; }
	TSubclassOf<UFGItemDescriptor> Item = GetTypeItem(SlotTypes[Slot]);
	if (Item)
	{
		const FInventoryStack Stack(1, Item);
		if (!Inventory || !Inventory->HasEnoughSpaceForStack(Stack))
		{
			OutError = TEXT("Kein Platz im Inventar");
			return false;
		}
		Inventory->AddStack(Stack);
	}
	SlotTypes[Slot] = -1;
	SlotTexts[Slot] = FString();
	RefreshSlotVisual(Slot);
	BumpVersion();
	return true;
}

void AScriptNetSlotBuilding::SetSlotText(int32 Slot, const FString& Text)
{
	if (!SlotTexts.IsValidIndex(Slot) || SlotTexts[Slot] == Text) return;
	SlotTexts[Slot] = Text;
	RefreshSlotVisual(Slot);
	BumpVersion();
}

void AScriptNetSlotBuilding::SetSlotValue(int32 Slot, float Value)
{
	if (!SlotValues.IsValidIndex(Slot)) return;
	Value = FMath::Clamp(Value, 0.f, 1.f);
	if (FMath::IsNearlyEqual(SlotValues[Slot], Value)) return;
	SlotValues[Slot] = Value;
	RefreshSlotVisual(Slot);
	BumpVersion();
}

void AScriptNetSlotBuilding::SetSlotColor(int32 Slot, const FLinearColor& Color)
{
	if (!SlotColors.IsValidIndex(Slot) || SlotColors[Slot].Equals(Color)) return;
	SlotColors[Slot] = Color;
	RefreshSlotVisual(Slot);
	BumpVersion();
}

void AScriptNetSlotBuilding::AddPress(int32 Slot)
{
	if (SlotPresses.IsValidIndex(Slot)) ++SlotPresses[Slot];
}

int32 AScriptNetSlotBuilding::ConsumePresses(int32 Slot)
{
	if (!SlotPresses.IsValidIndex(Slot)) return 0;
	const int32 N = SlotPresses[Slot];
	SlotPresses[Slot] = 0;
	return N;
}

void AScriptNetSlotBuilding::RefreshAllVisuals()
{
	for (int32 i = 0; i < NumSlots; ++i)
	{
		RefreshSlotVisual(i);
	}
}

void AScriptNetSlotBuilding::RefreshSlotVisual(int32 Slot)
{
	if (!SlotMeshComps.IsValidIndex(Slot) || !SlotMeshComps[Slot]) return;

	UStaticMeshComponent* Mesh = SlotMeshComps[Slot];
	UTextRenderComponent* Text = SlotTextComps[Slot];
	const int32 Type = GetSlotType(Slot);

	if (Type < 0)
	{
		Mesh->SetVisibility(false);
		Text->SetVisibility(false);
		return;
	}

	// Modell
	UStaticMesh* ModuleMesh = ModuleMeshes.IsValidIndex(Type) ? ModuleMeshes[Type].Get() : nullptr;
	Mesh->SetStaticMesh(ModuleMesh);
	FTransform T = GetSlotTransform(Slot);
	T.SetRotation(T.GetRotation() * GetValueRotation(Slot));
	Mesh->SetRelativeTransform(T);
	Mesh->SetVisibility(ModuleMesh != nullptr);

	// Lampenfarbe ueber dynamisches Material (Parameter "Color" / "Emissive")
	if (IsLampType(Type) && ModuleMesh)
	{
		if (UMaterialInstanceDynamic* MID = Mesh->CreateDynamicMaterialInstance(0))
		{
			const FLinearColor C = GetSlotColor(Slot);
			MID->SetVectorParameterValue(TEXT("Color"), C);
			MID->SetScalarParameterValue(TEXT("Emissive"), C.GetMax() > 0.05f ? 3.f : 0.f);
		}
	}

	// Text: Bildschirminhalt oder Beschriftung
	const bool bScreen = IsScreenType(Type);
	FString Content = GetSlotText(Slot);
	if (!bScreen && Content.IsEmpty())
	{
		Content = FString::Printf(TEXT("%d"), Slot + 1);
	}
	Text->SetText(FText::FromString(Content));
	Text->SetWorldSize(GetTextSize(bScreen));
	Text->SetTextRenderColor((bScreen ? GetSlotColor(Slot) : FLinearColor(0.9f, 0.9f, 0.9f)).ToFColor(true));
	Text->SetRelativeTransform(GetTextTransform(Slot, bScreen));
	Text->SetVisibility(true);
}
