#include "ScriptNetSlotWidget.h"
#include "ScriptNetSlotBuilding.h"
#include "ScriptNetRack.h"
#include "ScriptNetAdapter.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"
#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"

// ------------------------------------------------------------------ Handler

void UScriptNetCellHandler::OnPress()              { if (Owner.IsValid()) Owner->HandlePress(Slot); }
void UScriptNetCellHandler::OnToggle(bool bChecked) { if (Owner.IsValid()) Owner->HandleToggle(Slot, bChecked); }
void UScriptNetCellHandler::OnKnob(float Value)     { if (Owner.IsValid()) Owner->HandleKnob(Slot, Value); }
void UScriptNetCellHandler::OnInsert()             { if (Owner.IsValid()) Owner->HandleInsert(Slot, Type); }
void UScriptNetCellHandler::OnRemove()             { if (Owner.IsValid()) Owner->HandleRemove(Slot); }
void UScriptNetCellHandler::OnPrevTarget()         { if (Owner.IsValid()) Owner->HandleCycleTarget(Slot, -1); }
void UScriptNetCellHandler::OnNextTarget()         { if (Owner.IsValid()) Owner->HandleCycleTarget(Slot, +1); }
void UScriptNetCellHandler::OnNextMode()           { if (Owner.IsValid()) Owner->HandleNextMode(Slot); }

// ------------------------------------------------------------------ Hilfen

namespace
{
	UTextBlock* MakeText(UWidgetTree* Tree, const FString& S, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(S));
		T->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		T->SetColorAndOpacity(FSlateColor(Color));
		return T;
	}

	UButton* MakeButton(UWidgetTree* Tree, const FString& Label, const FLinearColor& Color, int32 Size = 14)
	{
		UButton* B = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		B->SetBackgroundColor(Color);
		UTextBlock* T = MakeText(Tree, Label, Size, FLinearColor::White);
		T->SetJustification(ETextJustify::Center);
		B->AddChild(T);
		return B;
	}

	UBorder* MakeBox(UWidgetTree* Tree, const FLinearColor& Color, float Pad = 8.f)
	{
		UBorder* B = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		B->SetBrushColor(Color);
		B->SetPadding(FMargin(Pad));
		return B;
	}

	const FLinearColor ColBg(0.015f, 0.018f, 0.022f, 0.97f);
	const FLinearColor ColCell(0.06f, 0.065f, 0.075f, 1.f);
	const FLinearColor ColOrange(0.98f, 0.5f, 0.08f);
}

// ------------------------------------------------------------------ Aufbau

bool UScriptNetSlotWidget::Initialize()
{
	const bool bResult = Super::Initialize();
	SetDesiredHorizontalAlignment(HAlign_Center);
	SetDesiredVerticalAlignment(VAlign_Center);
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return bResult;
}

void UScriptNetSlotWidget::BuildLayout()
{
	UWidgetTree* Tree = WidgetTree;

	USizeBox* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetWidthOverride(1100.f);
	Size->SetHeightOverride(800.f);
	Tree->RootWidget = Size;

	UBorder* Frame = MakeBox(Tree, ColBg, 18.f);
	Size->AddChild(Frame);
	UVerticalBox* Column = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Frame->AddChild(Column);

	// Kopfzeile
	UHorizontalBox* Header = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TitleText = MakeText(Tree, TEXT("SCRIPTNET"), 22, ColOrange);
	Header->AddChildToHorizontalBox(TitleText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	OperateButton = MakeButton(Tree, TEXT("Bedienen"), FLinearColor(0.1f, 0.3f, 0.15f));
	Header->AddChildToHorizontalBox(OperateButton)->SetPadding(FMargin(4.f, 0.f));
	ConnectButton = MakeButton(Tree, TEXT("Verbinden"), FLinearColor(0.35f, 0.22f, 0.05f));
	Header->AddChildToHorizontalBox(ConnectButton)->SetPadding(FMargin(4.f, 0.f));
	AssembleButton = MakeButton(Tree, TEXT("Bestuecken"), FLinearColor(0.15f, 0.22f, 0.4f));
	Header->AddChildToHorizontalBox(AssembleButton)->SetPadding(FMargin(4.f, 0.f));
	CloseButton = MakeButton(Tree, TEXT("  X  "), FLinearColor(0.5f, 0.1f, 0.1f));
	Header->AddChildToHorizontalBox(CloseButton)->SetPadding(FMargin(4.f, 0.f));
	Column->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	InfoText = MakeText(Tree, TEXT(""), 13, FLinearColor(0.75f, 0.75f, 0.75f));
	InfoText->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(InfoText)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	Grid = Tree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass());
	Grid->SetSlotPadding(FMargin(5.f));
	UVerticalBoxSlot* GridSlot = Column->AddChildToVerticalBox(Grid);
	GridSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	MessageText = MakeText(Tree, TEXT(""), 14, FLinearColor(1.f, 0.6f, 0.3f));
	Column->AddChildToVerticalBox(MessageText)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
}

UScriptNetSlotWidget::UScriptNetSlotWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Maus und Tastatur an das Fenster geben (Mauszeiger sichtbar, Umsehen gesperrt)
	mUseKeyboard = true;
	mUseMouse = true;
	mHideCursorDuringCapture = false;
	mDisablePlayerActions = true;
	mDisableBuildGunActions = true;
}

void UScriptNetSlotWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (OperateButton)  OperateButton->OnClicked.AddUniqueDynamic(this, &UScriptNetSlotWidget::OnModeOperate);
	if (AssembleButton) AssembleButton->OnClicked.AddUniqueDynamic(this, &UScriptNetSlotWidget::OnModeAssemble);
	if (ConnectButton)  ConnectButton->OnClicked.AddUniqueDynamic(this, &UScriptNetSlotWidget::OnModeConnect);
	if (CloseButton)    CloseButton->OnClicked.AddUniqueDynamic(this, &UScriptNetSlotWidget::OnCloseClicked);

	Building = Cast<AScriptNetSlotBuilding>(mInteractObject);
	bIsPanel = Building.IsValid() && Building->IsA<AScriptNetPanel>();

	if (TitleText)
	{
		TitleText->SetText(FText::FromString(!bIsPanel ? TEXT("HARDWARE-GEHAEUSE")
			: (Building->IsA<AScriptNetWallPanel>() ? TEXT("WAND-SCHALTPULT") : TEXT("SCHALTPULT"))));
	}
	if (OperateButton)
	{
		OperateButton->SetVisibility(bIsPanel ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (ConnectButton)
	{
		ConnectButton->SetVisibility(bIsPanel ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	// Leeres Geraet oder Rack: gleich im Bestueck-Modus starten
	bool bEmpty = true;
	if (Building.IsValid())
	{
		for (int32 i = 0; i < Building->GetNumSlots(); ++i)
		{
			if (Building->GetSlotType(i) >= 0) { bEmpty = false; break; }
		}
	}
	bAssembleMode = !bIsPanel || bEmpty;
	bConnectMode = false;
	RebuildGrid();
}

void UScriptNetSlotWidget::OnModeOperate()  { bAssembleMode = false; bConnectMode = false; RebuildGrid(); }
void UScriptNetSlotWidget::OnModeAssemble() { bAssembleMode = true;  bConnectMode = false; RebuildGrid(); }
void UScriptNetSlotWidget::OnModeConnect()  { bAssembleMode = false; bConnectMode = true;  RebuildGrid(); }
void UScriptNetSlotWidget::OnCloseClicked() { OnEscapePressed(); }

UFGInventoryComponent* UScriptNetSlotWidget::GetPlayerInventory() const
{
	if (AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(GetOwningPlayerPawn()))
	{
		return Player->GetInventory();
	}
	return nullptr;
}

void UScriptNetSlotWidget::ShowMessage(const FString& Msg, bool bError)
{
	if (MessageText)
	{
		MessageText->SetText(FText::FromString(Msg));
		MessageText->SetColorAndOpacity(FSlateColor(bError ? FLinearColor(1.f, 0.35f, 0.25f) : FLinearColor(0.4f, 1.f, 0.5f)));
	}
}

// ------------------------------------------------------------------ Raster

void UScriptNetSlotWidget::RebuildGrid()
{
	if (!Grid || !WidgetTree) return;
	Grid->ClearChildren();
	Handlers.Reset();
	ScreenTexts.Reset();
	LampBorders.Reset();

	AScriptNetSlotBuilding* B = Building.Get();
	if (!B) return;

	UWidgetTree* Tree = WidgetTree;
	const int32 N = B->GetNumSlots();
	AScriptNetPanel* Panel = Cast<AScriptNetPanel>(B);
	const int32 Cols = Panel ? Panel->GetCols() : 2;
	TArray<AScriptNetAdapter*> Adapters;
	if (Panel && bConnectMode) Adapters = Panel->GetNetworkAdapters();
	ScreenTexts.SetNum(N);
	LampBorders.SetNum(N);

	UFGInventoryComponent* Inv = GetPlayerInventory();

	if (InfoText)
	{
		if (bAssembleMode)
		{
			InfoText->SetText(FText::FromString(bIsPanel
				? TEXT("Bauteile aus deinem Inventar einsetzen. Platz 1 ist oben links, gezaehlt wird zeilenweise.")
				: TEXT("CPU = schnellere Skripte, RAM = mehr Speicher, Grafikkarte = Schaltpult-Bildschirme, SSD = Dateien & Datenspeicher.")));
		}
		else if (bConnectMode)
		{
			FString Info = FString::Printf(TEXT("Jeden Platz mit einem Netzwerk-Adapter verknuepfen: die Maschine wird dann automatisch angezeigt/gesteuert. %d Adapter im Netzwerk."), Adapters.Num());
			if (Panel && !Panel->HasComputerInNetwork()) Info += TEXT("  ACHTUNG: kein Computer im Netzwerk!");
			if (Adapters.Num() == 0) Info += TEXT("  Verbinde Adapter per Netzwerkkabel mit diesem Pult.");
			InfoText->SetText(FText::FromString(Info));
		}
		else
		{
			InfoText->SetText(FText::FromString(TEXT("Knoepfe druecken, Schalter umlegen, Regler drehen. Verknuepfte Plaetze steuern ihre Maschine, alle anderen steuert dein Skript.")));
		}
	}

	for (int32 i = 0; i < N; ++i)
	{
		const int32 Type = B->GetSlotType(i);

		UBorder* Cell = MakeBox(Tree, ColCell, 8.f);
		UVerticalBox* Box = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Cell->AddChild(Box);

		const FString Head = Type >= 0
			? FString::Printf(TEXT("%d  %s"), i + 1, *B->GetTypeName(Type))
			: FString::Printf(TEXT("%d  (leer)"), i + 1);
		Box->AddChildToVerticalBox(MakeText(Tree, Head, 12, FLinearColor(0.6f, 0.6f, 0.6f)));

		auto MakeHandler = [&](int32 HandlerType) -> UScriptNetCellHandler*
		{
			UScriptNetCellHandler* H = NewObject<UScriptNetCellHandler>(this);
			H->Owner = this;
			H->Slot = i;
			H->Type = HandlerType;
			Handlers.Add(H);
			return H;
		};

		if (bAssembleMode)
		{
			if (Type >= 0)
			{
				UButton* Remove = MakeButton(Tree, TEXT("Ausbauen"), FLinearColor(0.4f, 0.12f, 0.1f), 12);
				Remove->OnClicked.AddDynamic(MakeHandler(Type), &UScriptNetCellHandler::OnRemove);
				Box->AddChildToVerticalBox(Remove)->SetPadding(FMargin(0.f, 4.f));
			}
			else
			{
				// Ein Knopf je Bauteiltyp, mit Anzahl im Inventar
				for (int32 T = 0; T < B->GetNumTypes(); ++T)
				{
					const int32 Have = (Inv && B->GetTypeItem(T)) ? Inv->GetNumItems(B->GetTypeItem(T)) : 0;
					UButton* Insert = MakeButton(Tree,
						(Have > 0 ? FString::Printf(TEXT("%s einsetzen (%d)"), *B->GetTypeName(T), Have)
						           : FString::Printf(TEXT("%s - fehlt (Werkbank)"), *B->GetTypeName(T))),
						Have > 0 ? FLinearColor(0.12f, 0.3f, 0.5f) : FLinearColor(0.15f, 0.15f, 0.15f), 11);
					Insert->SetIsEnabled(Have > 0);
					Insert->OnClicked.AddDynamic(MakeHandler(T), &UScriptNetCellHandler::OnInsert);
					Box->AddChildToVerticalBox(Insert)->SetPadding(FMargin(0.f, 2.f));
				}
			}
		}
		else if (bConnectMode && Panel)
		{
			if (Type < 0)
			{
				Box->AddChildToVerticalBox(MakeText(Tree, TEXT("erst ein Bauteil einsetzen"), 12, FLinearColor(0.5f, 0.5f, 0.5f)));
			}
			else
			{
				AScriptNetAdapter* Bound = Panel->GetBinding(i);
				const FString TargetLabel = Bound ? Bound->GetLabel() : FString(TEXT("(Skript)"));
				UTextBlock* TargetText = MakeText(Tree, TargetLabel, 13, Bound ? FLinearColor(0.4f, 1.f, 0.5f) : FLinearColor(0.8f, 0.8f, 0.8f));
				TargetText->SetAutoWrapText(true);
				Box->AddChildToVerticalBox(TargetText)->SetPadding(FMargin(0.f, 3.f));

				UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
				UButton* Prev = MakeButton(Tree, TEXT(" < "), FLinearColor(0.2f, 0.2f, 0.25f), 13);
				Prev->OnClicked.AddDynamic(MakeHandler(Type), &UScriptNetCellHandler::OnPrevTarget);
				Row->AddChildToHorizontalBox(Prev)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				UButton* Next = MakeButton(Tree, TEXT(" > "), FLinearColor(0.2f, 0.2f, 0.25f), 13);
				Next->OnClicked.AddDynamic(MakeHandler(Type), &UScriptNetCellHandler::OnNextTarget);
				Row->AddChildToHorizontalBox(Next)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				Box->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 2.f));

				const TArray<FString> Modes = AScriptNetPanel::GetModeNames(B->GetTypeKey(Type));
				if (Bound && Modes.Num() > 0)
				{
					const FString ModeName = Modes[FMath::Clamp(Panel->GetBindingMode(i), 0, Modes.Num() - 1)];
					UButton* ModeBtn = MakeButton(Tree, TEXT("Anzeige: ") + ModeName, FLinearColor(0.35f, 0.22f, 0.05f), 11);
					ModeBtn->SetIsEnabled(Modes.Num() > 1);
					ModeBtn->OnClicked.AddDynamic(MakeHandler(Type), &UScriptNetCellHandler::OnNextMode);
					Box->AddChildToVerticalBox(ModeBtn)->SetPadding(FMargin(0.f, 2.f));
				}
			}
		}
		else if (Type >= 0)
		{
			const FString Label = B->GetSlotText(i);
			const FString Key = B->GetTypeKey(Type);
			if (Key == TEXT("button"))
			{
				UButton* Btn = MakeButton(Tree, Label.IsEmpty() ? TEXT("DRUECKEN") : Label, FLinearColor(0.6f, 0.08f, 0.06f), 16);
				Btn->OnClicked.AddDynamic(MakeHandler(Type), &UScriptNetCellHandler::OnPress);
				Box->AddChildToVerticalBox(Btn)->SetPadding(FMargin(0.f, 6.f));
			}
			else if (Key == TEXT("switch"))
			{
				UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
				UCheckBox* Check = Tree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass());
				Check->SetIsChecked(B->GetSlotValue(i) > 0.5f);
				Check->OnCheckStateChanged.AddDynamic(MakeHandler(Type), &UScriptNetCellHandler::OnToggle);
				Row->AddChildToHorizontalBox(Check);
				Row->AddChildToHorizontalBox(MakeText(Tree, Label.IsEmpty() ? TEXT("  AN / AUS") : TEXT("  ") + Label, 14, FLinearColor::White));
				Box->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 6.f));
			}
			else if (Key == TEXT("knob"))
			{
				Box->AddChildToVerticalBox(MakeText(Tree, Label.IsEmpty() ? TEXT("Regler") : Label, 14, FLinearColor::White));
				USlider* Slider = Tree->ConstructWidget<USlider>(USlider::StaticClass());
				Slider->SetMinValue(0.f);
				Slider->SetMaxValue(1.f);
				Slider->SetValue(B->GetSlotValue(i));
				Slider->SetSliderHandleColor(ColOrange);
				Slider->OnValueChanged.AddDynamic(MakeHandler(Type), &UScriptNetCellHandler::OnKnob);
				Box->AddChildToVerticalBox(Slider)->SetPadding(FMargin(0.f, 6.f));
			}
			else if (Key == TEXT("screen"))
			{
				UBorder* Screen = MakeBox(Tree, FLinearColor(0.f, 0.02f, 0.01f, 1.f), 6.f);
				UTextBlock* T = MakeText(Tree, Label, 15, B->GetSlotColor(i));
				T->SetFont(FCoreStyle::GetDefaultFontStyle("Mono", 15));
				T->SetAutoWrapText(true);
				Screen->AddChild(T);
				ScreenTexts[i] = T;
				Box->AddChildToVerticalBox(Screen)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
			else if (Key == TEXT("lamp"))
			{
				UBorder* Lamp = MakeBox(Tree, B->GetSlotColor(i), 4.f);
				Lamp->AddChild(MakeText(Tree, Label.IsEmpty() ? TEXT(" ") : Label, 13, FLinearColor::Black));
				LampBorders[i] = Lamp;
				Box->AddChildToVerticalBox(Lamp)->SetPadding(FMargin(0.f, 6.f));
			}
		}

		UUniformGridSlot* GSlot = Grid->AddChildToUniformGrid(Cell, i / Cols, i % Cols);
		GSlot->SetHorizontalAlignment(HAlign_Fill);
		GSlot->SetVerticalAlignment(VAlign_Fill);
	}

	LastVersion = B->GetStateVersion();
}

void UScriptNetSlotWidget::UpdateLiveValues()
{
	AScriptNetSlotBuilding* B = Building.Get();
	if (!B) return;
	for (int32 i = 0; i < ScreenTexts.Num(); ++i)
	{
		if (ScreenTexts[i])
		{
			ScreenTexts[i]->SetText(FText::FromString(B->GetSlotText(i)));
			ScreenTexts[i]->SetColorAndOpacity(FSlateColor(B->GetSlotColor(i)));
		}
		if (LampBorders.IsValidIndex(i) && LampBorders[i])
		{
			LampBorders[i]->SetBrushColor(B->GetSlotColor(i));
		}
	}
}

void UScriptNetSlotWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshTimer += InDeltaTime;
	if (RefreshTimer < 0.2f) return;
	RefreshTimer = 0.f;

	AScriptNetSlotBuilding* B = Building.Get();
	if (!B) return;
	if (B->GetStateVersion() != LastVersion)
	{
		// Im Bedien-Modus nur Anzeigen aktualisieren (sonst springen Regler/Schalter)
		if (bAssembleMode) RebuildGrid();
		else { UpdateLiveValues(); LastVersion = B->GetStateVersion(); }
	}
}

// ------------------------------------------------------------------ Aktionen

void UScriptNetSlotWidget::HandlePress(int32 SlotIndex)
{
	if (Building.IsValid()) { Building->AddPress(SlotIndex); Building->OnUserPress(SlotIndex); }
}

void UScriptNetSlotWidget::HandleToggle(int32 SlotIndex, bool bOn)
{
	if (Building.IsValid()) { Building->SetSlotValue(SlotIndex, bOn ? 1.f : 0.f); Building->AddPress(SlotIndex); Building->OnUserValue(SlotIndex); }
}

void UScriptNetSlotWidget::HandleKnob(int32 SlotIndex, float Value)
{
	if (Building.IsValid()) { Building->SetSlotValue(SlotIndex, Value); Building->OnUserValue(SlotIndex); }
}

void UScriptNetSlotWidget::HandleInsert(int32 SlotIndex, int32 Type)
{
	if (!Building.IsValid()) return;
	FString Err;
	if (Building->InsertFromInventory(SlotIndex, Type, GetPlayerInventory(), Err))
	{
		ShowMessage(FString::Printf(TEXT("%s in Platz %d eingesetzt."), *Building->GetTypeName(Type), SlotIndex + 1), false);
	}
	else
	{
		ShowMessage(Err, true);
	}
	RebuildGrid();
}

void UScriptNetSlotWidget::HandleRemove(int32 SlotIndex)
{
	if (!Building.IsValid()) return;
	FString Err;
	if (Building->RemoveToInventory(SlotIndex, GetPlayerInventory(), Err))
	{
		ShowMessage(FString::Printf(TEXT("Platz %d ausgebaut."), SlotIndex + 1), false);
	}
	else
	{
		ShowMessage(Err, true);
	}
	RebuildGrid();
}

void UScriptNetSlotWidget::HandleCycleTarget(int32 SlotIndex, int32 Dir)
{
	AScriptNetPanel* Panel = Cast<AScriptNetPanel>(Building.Get());
	if (!Panel) return;
	const TArray<AScriptNetAdapter*> Adapters = Panel->GetNetworkAdapters();
	// Reihenfolge: (Skript), A1, A2, ...
	int32 Index = Adapters.IndexOfByKey(Panel->GetBinding(SlotIndex)); // -1 = Skript
	const int32 Count = Adapters.Num() + 1;
	int32 Pos = (Index + 1 + Dir + Count) % Count;
	AScriptNetAdapter* NewBinding = Pos == 0 ? nullptr : Adapters[Pos - 1];
	Panel->SetBinding(SlotIndex, NewBinding);
	if (Adapters.Num() == 0)
	{
		ShowMessage(TEXT("Keine Adapter im Netzwerk. Adapter neben die Maschine bauen und per Netzwerkkabel mit dem Pult verbinden."), true);
	}
	else
	{
		ShowMessage(FString::Printf(TEXT("Platz %d: %s"), SlotIndex + 1, NewBinding ? *NewBinding->GetLabel() : TEXT("vom Skript gesteuert")), false);
	}
	RebuildGrid();
}

void UScriptNetSlotWidget::HandleNextMode(int32 SlotIndex)
{
	AScriptNetPanel* Panel = Cast<AScriptNetPanel>(Building.Get());
	if (!Panel) return;
	Panel->SetBindingMode(SlotIndex, Panel->GetBindingMode(SlotIndex) + 1);
	RebuildGrid();
}
