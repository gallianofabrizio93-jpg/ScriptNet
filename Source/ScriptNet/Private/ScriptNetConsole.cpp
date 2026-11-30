#include "ScriptNetConsole.h"
#include "ScriptNetDevices.h"
#include "ScriptNetTextGrid.h"
#include "ScriptNetNetwork.h"
#include "ScriptNetAdapter.h"

#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"

#include "Buildables/FGBuildableFactory.h"

namespace
{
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

// =========================================================== Pult-Segment

AScriptNetConsole::AScriptNetConsole(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetRelativeLocation(FVector(-29.f, 0.f, 135.f));
	Connector->SetMaxLinks(8);
}

void AScriptNetConsole::BeginPlay()
{
	Super::BeginPlay();
	if (Connector) Connector->SetRelativeLocation(ConnectorLocation);
	LinkNeighbours();
}

void AScriptNetConsole::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Connector)
	{
		// Nachbarn sauber trennen
		TArray<UFGCircuitConnectionComponent*> Hidden;
		Connector->GetHiddenConnections(Hidden);
		for (UFGCircuitConnectionComponent* H : Hidden)
		{
			if (H) H->RemoveHiddenConnection(Connector);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AScriptNetConsole::GetChildDismantleActors_Implementation(TArray<AActor*>& out_ChildDismantleActors) const
{
	Super::GetChildDismantleActors_Implementation(out_ChildDismantleActors);
	// Beim Abreissen des Segments die aufgesetzten Bauteile mit abreissen (inkl. Rueckerstattung)
	for (const TWeakObjectPtr<AScriptNetModule>& M : Modules)
	{
		if (M.IsValid()) out_ChildDismantleActors.AddUnique(M.Get());
	}
}

FVector AScriptNetConsole::GetFaceNormalLocal() const
{
	const float R = FMath::DegreesToRadians(TiltDeg);
	return FVector(FMath::Sin(R), 0.f, FMath::Cos(R));
}

FVector AScriptNetConsole::GetFaceUpLocal() const
{
	const float R = FMath::DegreesToRadians(TiltDeg);
	return FVector(-FMath::Cos(R), 0.f, FMath::Sin(R));
}

bool AScriptNetConsole::ProjectToFace(const FVector& WorldPoint, float Margin, float Grid, FTransform& OutWorldTransform) const
{
	const FTransform T = GetActorTransform();
	const FVector Local = T.InverseTransformPosition(WorldPoint) - FaceCenter;
	const FVector N = GetFaceNormalLocal();
	const FVector Up = GetFaceUpLocal();

	float U = Local.Y;                   // quer
	float V = FVector::DotProduct(Local, Up);  // entlang der Flaeche nach oben
	const float HalfW = FaceWidth * 0.5f;
	const float HalfH = FaceHeight * 0.5f;
	const bool bInside = FMath::Abs(U) <= HalfW + 2.f && FMath::Abs(V) <= HalfH + 2.f;

	if (Grid > 0.f)
	{
		U = FMath::GridSnap(U, Grid);
		V = FMath::GridSnap(V, Grid);
	}
	U = FMath::Clamp(U, -HalfW + Margin, HalfW - Margin);
	V = FMath::Clamp(V, -HalfH + Margin, HalfH - Margin);

	// 0,6 cm ueber der Flaeche, damit nichts flimmert
	const FVector LocalPos = FaceCenter + FVector(0.f, U, 0.f) + Up * V + N * 0.6f;
	const FTransform LocalT(GetModuleRotationLocal(), LocalPos);
	OutWorldTransform = LocalT * T;
	return bInside;
}

void AScriptNetConsole::LinkNeighbours()
{
	if (!Connector || !GetWorld()) return;
	const FTransform T = GetActorTransform();
	for (TActorIterator<AScriptNetConsole> It(GetWorld()); It; ++It)
	{
		AScriptNetConsole* Other = *It;
		if (Other == this || !Other->Connector) continue;
		if (FVector::DistSquared(Other->GetActorLocation(), GetActorLocation()) > FMath::Square(FaceWidth + Other->FaceWidth)) continue;

		// Gleiche Ausrichtung und direkt seitlich daneben?
		const FVector Rel = T.InverseTransformPosition(Other->GetActorLocation());
		const float Expected = 0.5f * (FaceWidth + Other->FaceWidth);
		const bool bSameDir = FVector::DotProduct(GetActorForwardVector(), Other->GetActorForwardVector()) > 0.98f;
		const bool bSide = FMath::Abs(FMath::Abs(Rel.Y) - Expected) < 10.f && FMath::Abs(Rel.X) < 6.f && FMath::Abs(Rel.Z) < 6.f;
		if (bSameDir && bSide && !Connector->HasHiddenConnection(Other->Connector))
		{
			Connector->AddHiddenConnection(Other->Connector);
			if (!Other->Connector->HasHiddenConnection(Connector))
			{
				Other->Connector->AddHiddenConnection(Connector);
			}
		}
	}
}

void AScriptNetConsole::RegisterModule(AScriptNetModule* Module)
{
	if (Module) Modules.AddUnique(Module);
}

void AScriptNetConsole::UnregisterModule(AScriptNetModule* Module)
{
	Modules.Remove(Module);
}

void AScriptNetConsole::GetModules(TArray<AScriptNetModule*>& Out) const
{
	for (const TWeakObjectPtr<AScriptNetModule>& M : Modules)
	{
		if (M.IsValid()) Out.Add(M.Get());
	}
}

void AScriptNetConsole::GetChain(TArray<AScriptNetConsole*>& Out)
{
	Out.Reset();
	TArray<AScriptNetConsole*> Queue;
	Queue.Add(this);
	while (Queue.Num() > 0 && Out.Num() < 200)
	{
		AScriptNetConsole* C = Queue.Pop(EAllowShrinking::No);
		if (!C || Out.Contains(C)) continue;
		Out.Add(C);
		if (!C->Connector) continue;
		TArray<UFGCircuitConnectionComponent*> Hidden;
		C->Connector->GetHiddenConnections(Hidden);
		for (UFGCircuitConnectionComponent* H : Hidden)
		{
			if (AScriptNetConsole* N = H ? Cast<AScriptNetConsole>(H->GetOwner()) : nullptr) Queue.Add(N);
		}
	}
}

void AScriptNetConsole::GetChainModules(TArray<AScriptNetModule*>& Out)
{
	Out.Reset();
	TArray<AScriptNetConsole*> Chain;
	GetChain(Chain);
	for (AScriptNetConsole* C : Chain) C->GetModules(Out);

	// Sortieren: von oben nach unten, dann von links nach rechts (aus Sicht des Spielers vor dem Pult)
	const FTransform T = GetActorTransform();
	const FVector Up = GetFaceUpLocal();
	Out.Sort([&](const AScriptNetModule& A, const AScriptNetModule& B)
	{
		const FVector LA = T.InverseTransformPosition(A.GetActorLocation());
		const FVector LB = T.InverseTransformPosition(B.GetActorLocation());
		const float VA = FVector::DotProduct(LA, Up), VB = FVector::DotProduct(LB, Up);
		if (FMath::Abs(VA - VB) > 8.f) return VA > VB;
		return LA.Y > LB.Y; // +Y ist vom Spieler aus links
	});
}

const FScriptNetNetworkView& AScriptNetConsole::GetNetwork(bool bForce)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (bForce || Now - Net.BuiltAt > 2.0)
	{
		Net.Build(this, Now);
	}
	return Net;
}

TArray<AScriptNetAdapter*> AScriptNetConsole::GetNetworkAdapters()
{
	TArray<AScriptNetAdapter*> Out;
	GetNetwork(true).GetDevices(Out);
	Out.Sort([](const AScriptNetAdapter& A, const AScriptNetAdapter& B) { return A.GetNumber() < B.GetNumber(); });
	return Out;
}

// =========================================================== Bauteil

AScriptNetModule::AScriptNetModule(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	TextComp = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ModuleText"));
	TextComp->SetupAttachment(RootComponent);
	TextComp->SetHorizontalAlignment(EHTA_Center);
	TextComp->SetVerticalAlignment(EVRTA_TextCenter);
	TextComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// Text liegt flach auf dem Bauteil: lokal +Z = Blickrichtung, lokal -X = oben
	TextComp->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));

}

FString AScriptNetModule::GetTypeKey() const
{
	static const TCHAR* Keys[] = { TEXT("button"), TEXT("switch"), TEXT("knob"), TEXT("screen"), TEXT("lamp"), TEXT("display"), TEXT("gauge"), TEXT("label"), TEXT("monitor"), TEXT("flush") };
	if (IsEStop()) return TEXT("notaus");
	if (IsBuzzer()) return TEXT("summer");
	return ModuleType >= 0 && ModuleType < NumTypes ? Keys[ModuleType] : TEXT("?");
}

FString AScriptNetModule::GetTypeName() const
{
	static const TCHAR* Names[] = { TEXT("Knopf"), TEXT("Kippschalter"), TEXT("Drehregler"), TEXT("Mini-Bildschirm"), TEXT("Warnlampe"),
		TEXT("Zahlenanzeige"), TEXT("Zeigerinstrument"), TEXT("Beschriftungsschild"), TEXT("Pult-Monitor"), TEXT("Einbaubildschirm") };
	if (IsEStop()) return TEXT("Not-Aus");
	if (IsBuzzer()) return TEXT("Summer");
	return ModuleType >= 0 && ModuleType < NumTypes ? Names[ModuleType] : TEXT("Bauteil");
}

void AScriptNetModule::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(true);

	// Modell-Komponente aus dem Blueprint suchen (fuer Lampenfarbe und Bewegung)
	TInlineComponentArray<UStaticMeshComponent*> Meshes(this);
	for (UStaticMeshComponent* M : Meshes)
	{
		if (M && M->GetStaticMesh()) { MeshComp = M; break; }
	}
	// Unsichtbare Klickflaeche in Groesse des Modells: hingucken + E bedient das Bauteil direkt
	if (MeshComp && MeshComp->GetStaticMesh() && !UseBox)
	{
		const FBox B = MeshComp->GetStaticMesh()->GetBoundingBox();
		UseBox = NewObject<UBoxComponent>(this, TEXT("UseBox"));
		UseBox->SetupAttachment(MeshComp);
		UseBox->SetRelativeLocation(B.GetCenter());
		UseBox->SetBoxExtent(B.GetExtent() + FVector(0.5f));
		UseBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		UseBox->SetCollisionObjectType(ECC_WorldDynamic);
		UseBox->SetCollisionResponseToAllChannels(ECR_Block);
		UseBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		UseBox->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		UseBox->SetGenerateOverlapEvents(false);
		UseBox->SetHiddenInGame(true);
		UseBox->RegisterComponent();
	}
	if (ModuleType == Gauge && NeedleMesh && !NeedleComp)
	{
		NeedleComp = NewObject<UStaticMeshComponent>(this, TEXT("Needle"));
		NeedleComp->SetupAttachment(RootComponent);
		NeedleComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		NeedleComp->SetCastShadow(false);
		NeedleComp->SetStaticMesh(NeedleMesh);
		NeedleComp->SetRelativeLocation(NeedleOffset);
		NeedleComp->SetRelativeScale3D(FVector(NeedleScale));
		NeedleComp->RegisterComponent();
	}
	SetupDisplay();

	if (IsValid(Console)) Console->RegisterModule(this);
	RefreshVisual();
}

void AScriptNetModule::SetupDisplay()
{
	if (!HasDisplay() || Grid) return;
	// Standardmasse je Typ (passend zu den mitgelieferten Modellen)
	FVector Center(0.f, 0.f, 2.35f);
	FVector2D Size(30.f, 18.f);
	int32 C = 28, R = 9;
	switch (ModuleType)
	{
	case Display: Center = FVector(0.f, 0.f, 6.25f); Size = FVector2D(15.f, 12.f); C = 7; R = 2; break;
	case Monitor: Center = FVector(-2.2f, 0.f, 4.9f); Size = FVector2D(19.f, 11.2f); C = 24; R = 8; break;
	case Flush:   Center = FVector(-0.3f, 0.f, 5.8f); Size = FVector2D(19.2f, 12.8f); C = 24; R = 9; break;
	default: break;
	}
	if (!ScreenCenter.IsZero()) Center = ScreenCenter;
	if (ScreenSize.X > 0.f && ScreenSize.Y > 0.f) Size = ScreenSize;
	if (ScreenCols > 0) C = ScreenCols;
	if (ScreenRows > 0) R = ScreenRows;

	Grid = NewObject<UScriptNetTextGrid>(this, TEXT("ModuleScreen"));
	Grid->SetupAttachment(RootComponent);
	// Bild zeigt nach lokal +Z (Flaechennormale), oben = lokal -X
	Grid->SetRelativeLocation(Center);
	Grid->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	Grid->RegisterComponent();
	Grid->Setup(C, R, Size.X, Size.Y);
	if (TextComp) TextComp->SetVisibility(false);
}

FScriptNetTextBuffer* AScriptNetModule::GetScriptBuffer()
{
	if (!Grid) SetupDisplay();
	if (!Grid || !Grid->GetBuffer().IsValid()) return nullptr;
	if (!bScriptDisplay)
	{
		bScriptDisplay = true;
		Grid->Buf().Clear();
	}
	return &Grid->Buf();
}

void AScriptNetModule::ScriptClear()
{
	if (FScriptNetTextBuffer* B = GetScriptBuffer()) B->Clear();
}

void AScriptNetModule::RenderScreenText()
{
	if (!Grid || bScriptDisplay) return;
	FScriptNetTextBuffer& B = Grid->Buf();
	B.Clear();
	TArray<FString> Lines;
	Text.ParseIntoArray(Lines, TEXT("\n"), false);
	if (ModuleType == Display)
	{
		// Wert gross rechtsbuendig in Zeile 1, Rest klein darunter
		if (Lines.Num() > 0) B.Print(B.Width - Lines[0].Len(), 0, Lines[0], Color);
		if (Lines.Num() > 1) B.Print((B.Width - Lines[1].Len()) / 2, 1, Lines[1], FLinearColor(0.5f, 0.55f, 0.6f));
		return;
	}
	// Zeilen mittig ausrichten
	const int32 N = FMath::Min(Lines.Num(), B.Height);
	const int32 Top = FMath::Max(0, (B.Height - N) / 2);
	for (int32 i = 0; i < N; ++i)
	{
		const FString L = Lines[i].Left(B.Width);
		B.Print((B.Width - L.Len()) / 2, Top + i, L, i == 0 && N > 1 ? FLinearColor(0.85f, 0.88f, 0.9f) : Color);
	}
}

void AScriptNetModule::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Console)) Console->UnregisterModule(this);
	Super::EndPlay(EndPlayReason);
}

void AScriptNetModule::SetConsole(AScriptNetConsole* InConsole)
{
	Console = InConsole;
}

bool AScriptNetModule::IsUseable_Implementation() const
{
	return ModuleType == Button || ModuleType == Switch || ModuleType == Knob || IsBuzzer();
}

void AScriptNetModule::OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state)
{
	// Direkt bedienen, kein Fenster
	if (IsBuzzer())                { ScriptNetSound::Beep(this, BuzzerAudio, 1000.f, 0.25f, 0.7f); return; }
	if (ModuleType == Button)      UserPress();
	else if (ModuleType == Switch) UserSetValue(Value > 0.5f ? 0.f : 1.f);
	else if (ModuleType == Knob)
	{
		// Einstellfenster oeffnen (im Blueprint eingetragen), sonst wie bisher weiterdrehen
		if (bKnobWindow) Super::OnUse_Implementation(byCharacter, state);
		else UserSetValue(Value >= 0.999f ? 0.f : FMath::Min(1.f, Value + 0.1f));
	}
}

FString AScriptNetModule::GetKnobTitle() const
{
	const FString Target = IsValid(Binding) ? Binding->GetLabel() : FString(TEXT("Skript"));
	return FString::Printf(TEXT("DREHREGLER  -  %s"), *Target);
}

void AScriptNetModule::GetKnobDisplayRange(float& OutLo, float& OutHi) const
{
	OutLo = KnobValueToDisplay(0.f);
	OutHi = KnobValueToDisplay(1.f);
}

float AScriptNetModule::KnobValueToDisplay(float V) const
{
	if (AFGBuildableFactory* F = const_cast<AScriptNetModule*>(this)->GetBoundFactory())
	{
		if (ModuleType == Knob && BindingMode == 0) return FMath::Lerp(F->GetCurrentMinPotential(), F->GetCurrentMaxPotential(), V) * 100.f;
	}
	return V * 100.f;
}

float AScriptNetModule::KnobDisplayToValue(float D) const
{
	const float Lo = KnobValueToDisplay(0.f), Hi = KnobValueToDisplay(1.f);
	if (Hi - Lo < 0.001f) return 0.f;
	return FMath::Clamp((D - Lo) / (Hi - Lo), 0.f, 1.f);
}

FString AScriptNetModule::DescribeKnobValue(float V) const
{
	if (const_cast<AScriptNetModule*>(this)->GetBoundFactory() && BindingMode == 0) return FString::Printf(TEXT("Taktung %.0f %%"), KnobValueToDisplay(V));
	return FString::Printf(TEXT("%.0f %%"), V * 100.f);
}

FText AScriptNetModule::GetLookAtDecription_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) const
{
	FString Target = IsValid(Binding) ? Binding->GetLabel() : FString(TEXT("Skript"));
	FString Action;
	if (IsBuzzer())                Action = TEXT("Testton");
	else if (ModuleType == Button) Action = TEXT("druecken");
	else if (IsEStop())            Action = Value > 0.5f ? TEXT("entriegeln") : TEXT("NOT-AUS druecken");
	else if (ModuleType == Switch) Action = Value > 0.5f ? TEXT("ausschalten") : TEXT("einschalten");
	else if (ModuleType == Knob)   Action = FString::Printf(TEXT("einstellen (%s)"), *DescribeKnobValue(Value));
	return FText::FromString(FString::Printf(TEXT("%s [%s]: %s"), *GetTypeName(), *Target, *Action));
}

void AScriptNetModule::SetText(const FString& InText)
{
	if (Text == InText && !bScriptDisplay) return;
	Text = InText;
	bScriptDisplay = false;
	++StateVersion;
	RefreshVisual();
}

void AScriptNetModule::SetValue(float InValue)
{
	InValue = FMath::Clamp(InValue, 0.f, 1.f);
	if (FMath::IsNearlyEqual(Value, InValue)) return;
	Value = InValue;
	++StateVersion;
	RefreshVisual();
}

void AScriptNetModule::SetColor(const FLinearColor& InColor)
{
	if (Color.Equals(InColor)) return;
	Color = InColor;
	++StateVersion;
	RefreshVisual();
}

AScriptNetAdapter* AScriptNetModule::GetBinding() const
{
	return IsValid(Binding) ? Binding.Get() : nullptr;
}

void AScriptNetModule::SetBinding(AScriptNetAdapter* Adapter)
{
	Binding = Adapter;
	if (!Adapter)
	{
		SetText(FString());
		SetColor(ColGreen);
	}
	else
	{
		if (IsValid(Console)) Console->GetNetwork(true);
		UpdateBound();
	}
	++StateVersion;
}

void AScriptNetModule::SetBindingMode(int32 Mode)
{
	const int32 Num = GetModeNames(ModuleType).Num();
	BindingMode = Num > 0 ? ((Mode % Num) + Num) % Num : 0;
	UpdateBound();
	++StateVersion;
}

TArray<FString> AScriptNetModule::GetModeNames(int32 Type)
{
	switch (Type)
	{
	case Screen: case Monitor: case Flush:
		return { TEXT("Temperatur"), TEXT("Auslastung"), TEXT("Strom"), TEXT("Status"), TEXT("Alles"),
		TEXT("Ist / Soll pro min"), TEXT("Gesamt produziert"), TEXT("Lagerbestand"), TEXT("Puffer ein/aus") };
	case Lamp:    return { TEXT("Ueberhitzung"), TEXT("Laeuft / steht"), TEXT("Eingang fehlt"), TEXT("Ausgang voll"), TEXT("Lager fast leer") };
	case Display: return { TEXT("Ausgangspuffer"), TEXT("Eingangspuffer"), TEXT("Ist pro min"), TEXT("Soll pro min"),
		TEXT("Gesamt produziert"), TEXT("Lagerbestand"), TEXT("Produktivitaet %"), TEXT("Temperatur") };
	case Gauge:   return { TEXT("Produktivitaet"), TEXT("Lager-Fuellstand"), TEXT("Eingangspuffer"), TEXT("Ausgangspuffer"),
		TEXT("Temperatur"), TEXT("Takt") };
	case Label:   return { TEXT("Produkt"), TEXT("Gebaeudename"), TEXT("Adapter + Produkt") };
	case Button: return { TEXT("Pause an/aus") };
	case Switch: return { TEXT("Maschine an/aus") };
	case Knob:   return { TEXT("Takt") };
	default:     return {};
	}
}

AFGBuildableFactory* AScriptNetModule::GetBoundFactory()
{
	AScriptNetAdapter* A = GetBinding();
	if (!A || !IsValid(Console)) return nullptr;
	const FScriptNetNetworkView& Net = Console->GetNetwork();
	if (!Net.Reachable.Contains(A) || !Net.HasComputer()) return nullptr;
	return Cast<AFGBuildableFactory>(A->GetTarget());
}

void AScriptNetModule::UserPress()
{
	AddPress();
	if (ModuleType == Button)
	{
		if (AFGBuildableFactory* F = GetBoundFactory())
		{
			F->SetIsProductionPaused(!F->IsProductionPaused());
			UpdateBound();
		}
	}
	++StateVersion;
	if (IsValid(Console)) ScriptNetNetwork::PostEvent(Console, TEXT("knopf"), this, true, 1.0, Text);
}

void AScriptNetModule::UserSetValue(float InValue)
{
	SetValue(InValue);
	AddPress();
	if (AFGBuildableFactory* F = GetBoundFactory())
	{
		if (ModuleType == Switch)
		{
			F->SetIsProductionPaused(IsEStop() ? Value >= 0.5f : Value < 0.5f);
		}
		else if (ModuleType == Knob)
		{
			F->SetPendingPotential(FMath::Lerp(F->GetCurrentMinPotential(), F->GetCurrentMaxPotential(), Value));
		}
		UpdateBound();
	}
	if (IsValid(Console)) ScriptNetNetwork::PostEvent(Console, IsEStop() ? TEXT("notaus") : (ModuleType == Switch ? TEXT("schalter") : TEXT("regler")), this, true, Value, Text);
}

void AScriptNetModule::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsBuzzer())
	{
		// Summer: piept bei Gelb (langsam) und Rot (schnell); Gruen und Aus sind still
		BuzzerAccum += DeltaSeconds;
		const bool bOn = Color.R > 0.5f;
		const bool bUrgent = Color.R > 0.5f && Color.G < 0.4f;
		if (bOn && BuzzerAccum >= (bUrgent ? 0.4f : 1.2f))
		{
			BuzzerAccum = 0.f;
			ScriptNetSound::Beep(this, BuzzerAudio, bUrgent ? 1400.f : 1000.f, 0.18f, 0.6f);
		}
	}
	if (!HasAuthority() || !GetBinding()) return;
	TickAccum += DeltaSeconds;
	if (TickAccum < 0.5f) return;
	TickAccum = 0.f;
	UpdateBound();
}

void AScriptNetModule::UpdateBound()
{
	AScriptNetAdapter* A = GetBinding();
	if (!A || !IsValid(Console)) return;

	const FScriptNetNetworkView& Net = Console->GetNetwork();
	const bool bLinked = Net.Reachable.Contains(A);
	const bool bComputer = Net.HasComputer();
	AFGBuildable* Target = A->GetTarget();
	AFGBuildableFactory* F = (bLinked && bComputer) ? Cast<AFGBuildableFactory>(Target) : nullptr;
	const FString Name = ShortName(IsValid(Target) ? ScriptNetStats::DisplayName(Target) : FString(TEXT("A?")));
	const int32 Mode = BindingMode;
	const bool bData = bLinked && bComputer && IsValid(Target);
	FScriptNetInfo Info;
	if (bData) ScriptNetStats::GetInfo(Target, Info, A->GetProduced());
	const FString Product = ShortName(Info.Product.IsEmpty() ? Name : Info.Product, 14);

	switch (ModuleType)
	{
	case Screen:
	case Monitor:
	case Flush:
	{
		FString T;
		FLinearColor C = ColGreen;
		if (!bLinked)        { T = TEXT("KEIN SIGNAL\nKabel pruefen"); C = ColRed; }
		else if (!bComputer) { T = TEXT("KEIN COMPUTER\nim Netzwerk"); C = ColYellow; }
		else if (!F && bData && Info.Stock.Num() + Info.StockMax > 0.f)
		{
			T = FString::Printf(TEXT("%s\n%s / %s"), *Product, *ScriptNetStats::Num(Info.StockTotal), *ScriptNetStats::Num(Info.StockMax));
			C = Info.Fill < 0.15f ? ColRed : (Info.Fill < 0.5f ? ColYellow : ColGreen);
		}
		else if (!F)         { T = Name + TEXT("\nkeine Maschine"); C = ColGrey; }
		else
		{
			const float Heat = ScriptNetStats::Heat(F);
			const float Load = F->IsProducing() ? F->GetProductivity() * 100.f : 0.f;
			switch (Mode)
			{
			case 0: T = FString::Printf(TEXT("%s\n%.0f C"), *Name, Heat); C = HeatColor(Heat); break;
			case 1: T = FString::Printf(TEXT("%s\n%.0f %%"), *Name, Load); C = Load > 1.f ? ColGreen : ColYellow; break;
			case 2: T = FString::Printf(TEXT("%s\n%.1f MW"), *Name, F->GetProducingPowerConsumption()); C = ColBlue; break;
			case 3:
			{
				const TCHAR* State = F->IsProductionPaused() ? TEXT("PAUSE")
					: (!F->HasPower() ? TEXT("KEIN STROM") : (F->IsProducing() ? TEXT("LAEUFT") : TEXT("STEHT")));
				T = FString::Printf(TEXT("%s\n%s"), *Name, State);
				C = F->IsProducing() ? ColGreen : (F->IsProductionPaused() ? ColYellow : ColRed);
				break;
			}
			case 5:
				T = FString::Printf(TEXT("%s\n%s / %s"), *Product, *ScriptNetStats::Num(Info.ActualPerMin), *ScriptNetStats::Num(Info.TargetPerMin));
				C = Info.ActualPerMin >= Info.TargetPerMin * 0.9f ? ColGreen : ColYellow;
				break;
			case 6:
				T = FString::Printf(TEXT("%s\n%s"), *Product, *ScriptNetStats::Num(Info.Produced, 8));
				C = ColBlue;
				break;
			case 7:
				if (!Info.bFactory)
				{
					// Lager/Tank/Bahnhof
					T = FString::Printf(TEXT("%s\n%s / %s"), *Product, *ScriptNetStats::Num(Info.StockTotal), *ScriptNetStats::Num(Info.StockMax));
					C = Info.Fill < 0.15f ? ColRed : (Info.Fill < 0.5f ? ColYellow : ColGreen);
				}
				else
				{
					float In = 0.f;
					for (const FScriptNetItemLine& X : Info.Inputs) In += X.Count;
					T = FString::Printf(TEXT("%s\nLager %s"), *Name, *ScriptNetStats::Num(In));
					C = Info.Missing.Num() ? ColRed : ColGreen;
				}
				break;
			case 8:
				T = FString::Printf(TEXT("%s\nE %.0f%%  A %.0f%%"), *Name, Info.InFill * 100.f, Info.OutFill * 100.f);
				C = Info.OutFill >= 0.95f ? ColRed : (Info.InFill < 0.15f && Info.Inputs.Num() ? ColYellow : ColGreen);
				break;
			default:
				T = FString::Printf(TEXT("%s\n%.0fC %.0f%%"), *Name, Heat, Load);
				C = HeatColor(Heat);
				break;
			}
		}
		SetText(T);
		SetColor(C);
		break;
	}
	case Lamp:
	{
		FLinearColor C = ColOff;
		if (bData && Mode == 2)      C = Info.Missing.Num() > 0 ? ColRed : ColGreen;
		else if (bData && Mode == 3) C = Info.OutFill >= 0.95f ? ColRed : ColGreen;
		else if (bData && Mode == 4) C = Info.Fill < 0.15f ? ColRed : (Info.Fill < 0.5f ? ColYellow : ColGreen);
		else if (F) C = Mode == 0 ? HeatColor(ScriptNetStats::Heat(F)) : (F->IsProducing() ? ColGreen : ColRed);
		else if (!bLinked) C = ColRed * 0.3f;
		SetColor(C);
		SetText(Name);
		break;
	}
	case Switch:
		if (F) SetValue(F->IsProductionPaused() == IsEStop() ? 1.f : 0.f);
		SetText(Name);
		break;
	case Knob:
		if (F)
		{
			const float Min = F->GetCurrentMinPotential();
			const float Max = F->GetCurrentMaxPotential();
			const float Pot = F->GetPendingPotential();
			SetValue(Max > Min ? (Pot - Min) / (Max - Min) : 0.f);
			SetText(FString::Printf(TEXT("%s %.0f%%"), *ShortName(Name, 8), Pot * 100.f));
		}
		else
		{
			SetText(Name);
		}
		break;
	case Display:
	{
		if (!bLinked)        { SetText(TEXT("----")); SetColor(ColRed); break; }
		if (!bComputer)      { SetText(TEXT("----")); SetColor(ColYellow); break; }
		float V = 0.f;
		FLinearColor C = ColGreen;
		auto Buffer = [](const TArray<FScriptNetItemLine>& L) { float S = 0.f; for (const FScriptNetItemLine& X : L) S += X.Count; return S; };
		switch (Mode)
		{
		case 0: V = Info.bFactory ? Buffer(Info.Outputs) : Info.StockTotal; C = Info.OutFill >= 0.95f ? ColRed : ColGreen; break;
		case 1: V = Info.bFactory ? Buffer(Info.Inputs) : Info.StockTotal; C = Info.Missing.Num() ? ColRed : ColGreen; break;
		case 2: V = Info.ActualPerMin; break;
		case 3: V = Info.TargetPerMin; break;
		case 4: V = Info.Produced; C = ColBlue; break;
		case 5: V = Info.StockTotal > 0.f ? Info.StockTotal : Buffer(Info.Inputs); C = Info.Fill < 0.15f && !Info.bFactory ? ColRed : ColGreen; break;
		case 6: V = Info.Productivity; C = V >= 90.f ? ColGreen : (V >= 50.f ? ColYellow : ColRed); break;
		default: V = Info.Heat; C = HeatColor(V); break;
		}
		SetText(ScriptNetStats::Num(V, 6));
		SetColor(C);
		break;
	}
	case Gauge:
	{
		float V = 0.f;
		FString Caption = Product;
		if (bData)
		{
			switch (Mode)
			{
			case 0: V = Info.Productivity / 100.f; Caption = FString::Printf(TEXT("%s %.0f%%"), *ShortName(Product, 9), Info.Productivity); break;
			case 1: V = Info.Fill; break;
			case 2: V = Info.InFill; break;
			case 3: V = Info.OutFill; break;
			case 4: V = Info.Heat / 120.f; Caption = FString::Printf(TEXT("%s %.0fC"), *ShortName(Name, 9), Info.Heat); break;
			default: V = Info.Potential / 250.f; Caption = FString::Printf(TEXT("%s %.0f%%"), *ShortName(Name, 9), Info.Potential); break;
			}
		}
		SetValue(V);
		SetText(Caption);
		break;
	}
	case Label:
		if (Mode == 1)      SetText(Name);
		else if (Mode == 2) SetText(FString::Printf(TEXT("A%d %s"), A->GetNumber(), *Product));
		else                SetText(Product);
		break;
	default:
		SetText(Name);
		break;
	}
}

void AScriptNetModule::RefreshVisual()
{
	// Bewegliche Teile
	if (MeshComp)
	{
		if (ModuleType == Knob && bAnimateMesh)
		{
			MeshComp->SetRelativeRotation(FRotator(0.f, -135.f + 270.f * Value, 0.f));
		}
		else if (ModuleType == Switch && bAnimateMesh)
		{
			MeshComp->SetRelativeRotation(FRotator(0.f, 0.f, 0.f) + FRotator(Value > 0.5f ? -25.f : 25.f, 0.f, 0.f));
		}
		else if (ModuleType == Lamp)
		{
			// Leuchten-Platz am Namen suchen (die Reihenfolge der Plaetze ist nicht garantiert)
			int32 LampIdx = INDEX_NONE;
			const TArray<FName> SlotNames = MeshComp->GetMaterialSlotNames();
			for (const FName& SlotName : SlotNames)
			{
				if (SlotName.ToString().Contains(TEXT("Lamp"))) { LampIdx = MeshComp->GetMaterialIndex(SlotName); break; }
			}
			if (UMaterialInstanceDynamic* MID = LampIdx != INDEX_NONE ? MeshComp->CreateDynamicMaterialInstance(LampIdx) : nullptr)
			{
				const bool bLampOn = Color.GetMax() > 0.05f;
				MID->SetVectorParameterValue(TEXT("Color"), bLampOn ? FLinearColor(Color.R * 3.f + 0.04f, Color.G * 3.f + 0.04f, Color.B * 3.f + 0.04f) : FLinearColor(0.07f, 0.07f, 0.08f));
				// gedaempft, damit die Lampe nicht flimmert/ueberstrahlt
				MID->SetScalarParameterValue(TEXT("Emissive"), Color.GetMax() > 0.05f ? 3.f : 0.f);
			}
		}
	}

	if (NeedleComp && ModuleType == Gauge)
	{
		// -135 Grad (links unten) .. +135 Grad (rechts unten), 0,5 = senkrecht nach oben
		NeedleComp->SetRelativeRotation(FRotator(0.f, -135.f + 270.f * Value, 0.f));
	}

	if (Grid)
	{
		RenderScreenText();
		return;
	}
	if (!TextComp) return;
	const FString Content = Text;
	TextComp->SetText(FText::FromString(Content));
	switch (ModuleType)
	{
	case Screen:
		TextComp->SetWorldSize(3.4f);
		TextComp->SetTextRenderColor(Color.ToFColor(true));
		TextComp->SetRelativeLocation(FVector(0.f, 0.f, 3.2f));
		break;
	case Display:
		// grosse Leuchtziffern auf dem Glas
		TextComp->SetWorldSize(6.2f);
		TextComp->SetTextRenderColor(Color.ToFColor(true));
		TextComp->SetRelativeLocation(FVector(0.f, 0.f, 2.4f));
		break;
	case Label:
		TextComp->SetWorldSize(2.3f);
		TextComp->SetTextRenderColor(FColor(15, 15, 18));
		TextComp->SetRelativeLocation(FVector(0.f, 0.f, 1.3f));
		break;
	case Gauge:
		TextComp->SetWorldSize(2.2f);
		TextComp->SetTextRenderColor(FColor(235, 235, 235));
		TextComp->SetRelativeLocation(FVector(10.8f, 0.f, 0.4f));
		break;
	default:
		TextComp->SetWorldSize(2.4f);
		TextComp->SetTextRenderColor(FColor(235, 235, 235));
		// Beschriftung unter dem Bauteil auf der Flaeche
		TextComp->SetRelativeLocation(FVector(9.5f, 0.f, 0.4f));
		break;
	}
	if (!TextOffset.IsZero()) TextComp->SetRelativeLocation(TextOffset);
	if (TextSize > 0.f) TextComp->SetWorldSize(TextSize);
	TextComp->SetVisibility(!Content.IsEmpty());
}
