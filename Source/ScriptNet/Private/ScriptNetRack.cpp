#include "ScriptNetRack.h"
#include "ScriptNetLayout.h"
#include "ScriptNetAdapter.h"
#include "ScriptNetNetwork.h"

#include "Buildables/FGBuildableFactory.h"

// =========================================================== Rack

AScriptNetRack::AScriptNetRack(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NumSlots = ScriptNetLayout::RackBays;
	TypeKeys  = { TEXT("cpu"), TEXT("ram"), TEXT("gpu"), TEXT("ssd") };
	TypeNames = { TEXT("CPU"), TEXT("RAM-Riegel"), TEXT("Grafikkarte"), TEXT("SSD") };
	Connector->SetRelativeLocation(FVector(-45.4f, 0.f, 175.f));
}

FTransform AScriptNetRack::GetSlotTransform(int32 Slot) const
{
	return FTransform(FRotator::ZeroRotator, ScriptNetLayout::RackBayLocation(Slot));
}

FTransform AScriptNetRack::GetTextTransform(int32 Slot, bool) const
{
	// Beschriftung links neben dem Einschub (vom Spieler aus gesehen)
	const FVector L = ScriptNetLayout::RackBayLocation(Slot) + FVector(6.f, ScriptNetLayout::RackLabelY, 0.f);
	return FTransform(FRotator::ZeroRotator, L);
}

// =========================================================== Panel

namespace
{
	enum EPanelType { PT_Button = 0, PT_Switch = 1, PT_Knob = 2, PT_Screen = 3, PT_Lamp = 4 };

	const FLinearColor ColGreen(0.15f, 1.f, 0.3f);
	const FLinearColor ColYellow(1.f, 0.85f, 0.1f);
	const FLinearColor ColRed(1.f, 0.12f, 0.08f);
	const FLinearColor ColBlue(0.2f, 0.55f, 1.f);
	const FLinearColor ColGrey(0.45f, 0.45f, 0.45f);
	const FLinearColor ColOff(0.f, 0.f, 0.f);

	FString ShortName(const FString& N, int32 Max = 12)
	{
		return N.Len() <= Max ? N : N.Left(Max - 1) + TEXT(".");
	}

	FLinearColor HeatColor(float Heat)
	{
		return Heat >= 90.f ? ColRed : (Heat >= 75.f ? ColYellow : ColGreen);
	}
}

AScriptNetPanel::AScriptNetPanel(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NumSlots = 4 * 3;
	TypeKeys  = { TEXT("button"), TEXT("switch"), TEXT("knob"), TEXT("screen"), TEXT("lamp") };
	TypeNames = { TEXT("Knopf"), TEXT("Kippschalter"), TEXT("Drehregler"), TEXT("Mini-Bildschirm"), TEXT("Warnlampe") };
	Connector->SetRelativeLocation(FVector(-29.f, 0.f, 135.f));

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void AScriptNetPanel::BeginPlay()
{
	Super::BeginPlay();
	SlotBindings.SetNum(NumSlots);
	SlotModes.SetNumZeroed(NumSlots);
	SetActorTickEnabled(true);
}

bool AScriptNetPanel::IsScreenType(int32 Type) const { return Type == PT_Screen; }
bool AScriptNetPanel::IsLampType(int32 Type) const { return Type == PT_Lamp; }

FVector AScriptNetPanel::FaceNormal() const
{
	const float R = FMath::DegreesToRadians(GetTiltDeg());
	return FVector(FMath::Sin(R), 0.f, FMath::Cos(R));
}

FVector AScriptNetPanel::FaceUp() const
{
	const float R = FMath::DegreesToRadians(GetTiltDeg());
	return FVector(-FMath::Cos(R), 0.f, FMath::Sin(R));
}

FVector AScriptNetPanel::SlotCenter(int32 Slot) const
{
	const int32 Cols = GetCols();
	const int32 Rows = GetRows();
	const int32 Col = Slot % Cols;
	const int32 Row = Slot / Cols;
	const float Y = (Cols - 1) * 0.5f * GetColStep() - Col * GetColStep();   // Spalte 1 links (vom Spieler aus)
	const float Up = ((Rows - 1) * 0.5f - Row) * GetRowStep();              // Reihe 1 oben
	return GetFaceCenter() + FVector(0.f, Y, 0.f) + FaceUp() * Up;
}

FTransform AScriptNetPanel::GetSlotTransform(int32 Slot) const
{
	const FQuat Rot = FRotator(-GetTiltDeg(), 0.f, 0.f).Quaternion();   // lokal +Z = Flaechennormale
	return FTransform(Rot, SlotCenter(Slot) + FaceNormal() * 0.6f);
}

FTransform AScriptNetPanel::GetTextTransform(int32 Slot, bool bIsScreen) const
{
	const FVector N = FaceNormal();
	const FVector Up = FaceUp();
	const FVector Loc = bIsScreen
		? SlotCenter(Slot) + N * 3.2f
		: SlotCenter(Slot) + N * 0.6f - Up * 8.5f;
	return FTransform(FRotator(90.f - GetTiltDeg(), 0.f, 0.f).Quaternion(), Loc);
}

FQuat AScriptNetPanel::GetValueRotation(int32 Slot) const
{
	const int32 Type = GetSlotType(Slot);
	const float V = GetSlotValue(Slot);
	if (Type == PT_Knob) // Drehregler: -135 .. +135 Grad
	{
		return FQuat(FVector::UpVector, FMath::DegreesToRadians(-135.f + 270.f * V));
	}
	if (Type == PT_Switch) // Kippschalter: Hebel kippt
	{
		return FQuat(FVector::RightVector, FMath::DegreesToRadians(V > 0.5f ? -25.f : 25.f));
	}
	return FQuat::Identity;
}

// ------------------------------------------------------------------ Verknuepfungen

TArray<FString> AScriptNetPanel::GetModeNames(const FString& TypeKey)
{
	if (TypeKey == TEXT("screen")) return { TEXT("Temperatur"), TEXT("Auslastung"), TEXT("Strom"), TEXT("Status"), TEXT("Alles") };
	if (TypeKey == TEXT("lamp"))   return { TEXT("Ueberhitzung"), TEXT("Laeuft / steht") };
	if (TypeKey == TEXT("button")) return { TEXT("Pause an/aus") };
	if (TypeKey == TEXT("switch")) return { TEXT("Maschine an/aus") };
	if (TypeKey == TEXT("knob"))   return { TEXT("Takt") };
	return {};
}

AScriptNetAdapter* AScriptNetPanel::GetBinding(int32 Slot) const
{
	return SlotBindings.IsValidIndex(Slot) && IsValid(SlotBindings[Slot]) ? SlotBindings[Slot].Get() : nullptr;
}

void AScriptNetPanel::SetBinding(int32 Slot, AScriptNetAdapter* Adapter)
{
	if (!SlotBindings.IsValidIndex(Slot)) return;
	SlotBindings[Slot] = Adapter;
	if (!Adapter)
	{
		// Verknuepfung geloest: Anzeige zuruecksetzen, Skript uebernimmt wieder
		SetSlotText(Slot, FString());
		SetSlotColor(Slot, ColGreen);
	}
	else
	{
		RefreshNetwork(true);
		UpdateBoundSlot(Slot);
	}
	BumpVersion();
}

void AScriptNetPanel::SetBindingMode(int32 Slot, int32 Mode)
{
	if (!SlotModes.IsValidIndex(Slot)) return;
	const int32 Num = GetModeNames(GetTypeKey(GetSlotType(Slot))).Num();
	SlotModes[Slot] = Num > 0 ? ((Mode % Num) + Num) % Num : 0;
	UpdateBoundSlot(Slot);
	BumpVersion();
}

void AScriptNetPanel::RefreshNetwork(bool bForce)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (bForce || Now - Net.BuiltAt > 2.0)
	{
		Net.Build(this, Now);
	}
}

TArray<AScriptNetAdapter*> AScriptNetPanel::GetNetworkAdapters()
{
	RefreshNetwork(true);
	TArray<AScriptNetAdapter*> Out;
	Net.GetDevices(Out);
	Out.Sort([](const AScriptNetAdapter& A, const AScriptNetAdapter& B) { return A.GetNumber() < B.GetNumber(); });
	return Out;
}

bool AScriptNetPanel::HasComputerInNetwork()
{
	RefreshNetwork(false);
	return Net.HasComputer();
}

AFGBuildableFactory* AScriptNetPanel::GetBoundFactory(int32 Slot)
{
	AScriptNetAdapter* A = GetBinding(Slot);
	if (!A) return nullptr;
	RefreshNetwork(false);
	if (!Net.Reachable.Contains(A) || !Net.HasComputer()) return nullptr;
	return Cast<AFGBuildableFactory>(A->GetTarget());
}

void AScriptNetPanel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority()) return;

	TickAccum += DeltaSeconds;
	if (TickAccum < 0.5f) return;
	TickAccum = 0.f;

	bool bAny = false;
	for (int32 i = 0; i < NumSlots; ++i)
	{
		if (GetBinding(i)) { bAny = true; break; }
	}
	if (!bAny) return;

	RefreshNetwork(false);
	for (int32 i = 0; i < NumSlots; ++i)
	{
		if (GetBinding(i)) UpdateBoundSlot(i);
	}
}

void AScriptNetPanel::UpdateBoundSlot(int32 Slot)
{
	AScriptNetAdapter* A = GetBinding(Slot);
	const int32 Type = GetSlotType(Slot);
	if (!A || Type < 0) return;

	const int32 Mode = GetBindingMode(Slot);
	const bool bLinked = Net.Reachable.Contains(A);
	const bool bComputer = Net.HasComputer();
	AFGBuildable* Target = A->GetTarget();
	AFGBuildableFactory* F = (bLinked && bComputer) ? Cast<AFGBuildableFactory>(Target) : nullptr;
	const FString Name = ShortName(IsValid(Target) ? ScriptNetStats::DisplayName(Target) : FString(TEXT("A?")));

	if (Type == PT_Screen)
	{
		FString Text;
		FLinearColor Color = ColGreen;
		if (!bLinked)        { Text = TEXT("KEIN SIGNAL\nKabel pruefen"); Color = ColRed; }
		else if (!bComputer) { Text = TEXT("KEIN COMPUTER\nim Netzwerk"); Color = ColYellow; }
		else if (!F)         { Text = Name + TEXT("\nkeine Maschine"); Color = ColGrey; }
		else
		{
			const float Heat = ScriptNetStats::Heat(F);
			const float Load = F->IsProducing() ? F->GetProductivity() * 100.f : 0.f;
			switch (Mode)
			{
			case 0: Text = FString::Printf(TEXT("%s\n%.0f C"), *Name, Heat); Color = HeatColor(Heat); break;
			case 1: Text = FString::Printf(TEXT("%s\n%.0f %%"), *Name, Load); Color = Load > 1.f ? ColGreen : ColYellow; break;
			case 2: Text = FString::Printf(TEXT("%s\n%.1f MW"), *Name, F->GetProducingPowerConsumption()); Color = ColBlue; break;
			case 3:
			{
				const TCHAR* State = F->IsProductionPaused() ? TEXT("PAUSE")
					: (!F->HasPower() ? TEXT("KEIN STROM") : (F->IsProducing() ? TEXT("LAEUFT") : TEXT("STEHT")));
				Text = FString::Printf(TEXT("%s\n%s"), *Name, State);
				Color = F->IsProducing() ? ColGreen : (F->IsProductionPaused() ? ColYellow : ColRed);
				break;
			}
			default:
				Text = FString::Printf(TEXT("%s\n%.0fC %.0f%%"), *Name, Heat, Load);
				Color = HeatColor(Heat);
				break;
			}
		}
		SetSlotText(Slot, Text);
		SetSlotColor(Slot, Color);
	}
	else if (Type == PT_Lamp)
	{
		FLinearColor Color = ColOff;
		if (F)
		{
			Color = Mode == 0 ? HeatColor(ScriptNetStats::Heat(F)) : (F->IsProducing() ? ColGreen : ColRed);
		}
		else if (!bLinked)
		{
			Color = ColRed * 0.3f;
		}
		SetSlotColor(Slot, Color);
		SetSlotText(Slot, Name);
	}
	else if (Type == PT_Switch)
	{
		if (F) SetSlotValue(Slot, F->IsProductionPaused() ? 0.f : 1.f);
		SetSlotText(Slot, Name);
	}
	else if (Type == PT_Knob)
	{
		if (F)
		{
			const float Min = F->GetCurrentMinPotential();
			const float Max = F->GetCurrentMaxPotential();
			const float Pot = F->GetPendingPotential();
			SetSlotValue(Slot, Max > Min ? (Pot - Min) / (Max - Min) : 0.f);
			SetSlotText(Slot, FString::Printf(TEXT("%s %.0f%%"), *ShortName(Name, 8), Pot * 100.f));
		}
		else
		{
			SetSlotText(Slot, Name);
		}
	}
	else if (Type == PT_Button)
	{
		SetSlotText(Slot, Name);
	}
}

void AScriptNetPanel::OnUserPress(int32 Slot)
{
	if (GetSlotType(Slot) != PT_Button) return;
	if (AFGBuildableFactory* F = GetBoundFactory(Slot))
	{
		F->SetIsProductionPaused(!F->IsProductionPaused());
		UpdateBoundSlot(Slot);
	}
}

void AScriptNetPanel::OnUserValue(int32 Slot)
{
	AFGBuildableFactory* F = GetBoundFactory(Slot);
	if (!F) return;
	const int32 Type = GetSlotType(Slot);
	const float V = GetSlotValue(Slot);
	if (Type == PT_Switch)
	{
		F->SetIsProductionPaused(V < 0.5f);
	}
	else if (Type == PT_Knob)
	{
		const float Min = F->GetCurrentMinPotential();
		const float Max = F->GetCurrentMaxPotential();
		F->SetPendingPotential(FMath::Lerp(Min, Max, FMath::Clamp(V, 0.f, 1.f)));
	}
	UpdateBoundSlot(Slot);
}

// =========================================================== Wand-Schaltpult

AScriptNetWallPanel::AScriptNetWallPanel(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NumSlots = 4 * 4;
	Connector->SetRelativeLocation(FVector(-24.f, 0.f, 180.f));
}
