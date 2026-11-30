#include "ScriptNetAdapter.h"
#include "ScriptNetConfig.h"
#include "ScriptNetNetwork.h"
#include "ScriptNetComputer.h"
#include "ScriptNetSlotBuilding.h"

#include "ScriptNetTextGrid.h"
#include "Buildables/FGBuildableWidgetSign.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"

#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableWire.h"
#include "Buildables/FGBuildableFoundation.h"
#include "Buildables/FGBuildableFactoryBuilding.h"
#include "Buildables/FGBuildableWall.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "Buildables/FGBuildablePowerPole.h"
#include "Buildables/FGBuildablePole.h"
#include "Buildables/FGBuildablePipeBase.h"
#include "Buildables/FGBuildableRailroadTrack.h"
#include "Resources/FGItemDescriptor.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableGenerator.h"
#include "Buildables/FGBuildableStorage.h"
#include "Buildables/FGBuildablePipeReservoir.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "FGInventoryComponent.h"
#include "FGRecipe.h"
#include "TimerManager.h"
#if SN_WITH_BUILDING_TAGS
#include "FGBuildingTagInterface.h"
#endif

// =========================================================== Hilfen

FString ScriptNetStats::DisplayName(const AActor* Actor)
{
	if (!Actor) return FString();
#if SN_WITH_BUILDING_TAGS
	if (Actor->Implements<UFGBuildingTagInterface>())
	{
		const FString Tag = IFGBuildingTagInterface::Execute_GetBuildingTag(const_cast<AActor*>(Actor));
		if (!Tag.IsEmpty()) return Tag;
	}
#endif
	if (const AFGBuildable* B = Cast<AFGBuildable>(Actor))
	{
		if (TSubclassOf<UFGItemDescriptor> D = B->GetBuiltWithDescriptor())
		{
			const FString N = UFGItemDescriptor::GetItemName(D).ToString();
			if (!N.IsEmpty()) return N;
		}
	}
	FString N = Actor->GetClass()->GetName();
	N.RemoveFromStart(TEXT("Build_"));
	N.RemoveFromEnd(TEXT("_C"));
	return N;
}

float ScriptNetStats::Heat(AFGBuildableFactory* F)
{
	if (!F) return 0.f;
	const float Load = F->IsProducing() ? FMath::Clamp(F->GetProductivity(), 0.f, 1.f) : 0.f;
	const float Pot = FMath::Max(F->GetCurrentPotential(), 0.01f);
	const float Boost = FMath::Max(F->GetCurrentProductionBoost(), 1.f);
	return 22.f + Load * 48.f * FMath::Pow(Pot, 1.4f) + (Boost - 1.f) * 12.f;
}

FString ScriptNetStats::Num(float V, int32 MaxChars)
{
	const float A = FMath::Abs(V);
	FString S;
	if (A >= 1000000.f)     S = FString::Printf(TEXT("%.1fM"), V / 1000000.f);
	else if (A >= 10000.f)  S = FString::Printf(TEXT("%.1fk"), V / 1000.f);
	else if (A >= 100.f || FMath::IsNearlyEqual(V, FMath::RoundToFloat(V), 0.01f)) S = FString::Printf(TEXT("%.0f"), V);
	else if (A >= 10.f)     S = FString::Printf(TEXT("%.1f"), V);
	else                    S = FString::Printf(TEXT("%.2f"), V);
	return S.Len() > MaxChars ? S.Left(MaxChars) : S;
}

namespace
{
	bool IsFluid(TSubclassOf<UFGItemDescriptor> Item)
	{
		return Item && UFGItemDescriptor::GetForm(Item) != EResourceForm::RF_SOLID;
	}

	float Units(TSubclassOf<UFGItemDescriptor> Item, float N)
	{
		return IsFluid(Item) ? N / 1000.f : N;
	}

	FString ItemName(TSubclassOf<UFGItemDescriptor> Item)
	{
		return Item ? UFGItemDescriptor::GetItemName(Item).ToString() : FString();
	}

	/** Inventar nach Gegenstand zusammenfassen; leere Plaetze zaehlen mit der Stapelgroesse des Hauptgegenstands */
	void Summarize(const UFGInventoryComponent* Inv, TArray<FScriptNetItemLine>& Out, float& Total, float& Max)
	{
		if (!Inv) return;
		TMap<UClass*, int32> Index;
		TArray<int32> Slots;
		Slots.SetNumZeroed(Out.Num());
		int32 Empty = 0;
		const int32 N = Inv->GetSizeLinear();
		for (int32 i = 0; i < N; ++i)
		{
			FInventoryStack S;
			Inv->GetStackFromIndex(i, S);
			TSubclassOf<UFGItemDescriptor> Item = S.Item.GetItemClass();
			if (!S.HasItems() || !Item) { ++Empty; continue; }
			int32* Idx = Index.Find(Item);
			if (!Idx)
			{
				FScriptNetItemLine L;
				L.Name = ItemName(Item);
				L.bFluid = IsFluid(Item);
				Slots.Add(0);
				Idx = &Index.Add(Item, Out.Add(L));
			}
			FScriptNetItemLine& L = Out[*Idx];
			L.Count += Units(Item, S.NumItems);
			L.Max += Units(Item, Inv->GetSlotSize(i, Item));
			++Slots[*Idx];
		}
		// Platz der leeren Plaetze dem groessten Posten zurechnen
		if (Empty > 0 && Out.Num() > 0)
		{
			int32 Big = 0;
			for (int32 i = 1; i < Out.Num(); ++i) if (Out[i].Count > Out[Big].Count) Big = i;
			Out[Big].Max += Out[Big].Max / FMath::Max(1, Slots[Big]) * Empty;
		}
		Total = 0.f; Max = 0.f;
		for (const FScriptNetItemLine& L : Out) { Total += L.Count; Max += L.Max; }
	}

	/** Puffer einer Maschine nach Rezept auflisten (auch leere Eingaenge) */
	void RecipeLines(const UObject* Ctx, const UFGInventoryComponent* Inv, const TArray<FItemAmount>& Amounts, TArray<FScriptNetItemLine>& Out, float& Fill)
	{
		float FillSum = 0.f;
		for (const FItemAmount& A : Amounts)
		{
			if (!A.ItemClass) continue;
			FScriptNetItemLine L;
			L.Name = ItemName(A.ItemClass);
			L.bFluid = IsFluid(A.ItemClass);
			L.PerCycle = Units(A.ItemClass, A.Amount);
			if (Inv)
			{
				L.Count = Units(A.ItemClass, Inv->GetNumItems(A.ItemClass));
				// Platz: Stapelgroesse (fest) bzw. Fluessigkeitsplatz 50 m3
				L.Max = L.bFluid ? 50.f : (float)UFGItemDescriptor::GetStackSize(A.ItemClass);
			}
			FillSum += L.Max > 0.f ? FMath::Clamp(L.Count / L.Max, 0.f, 1.f) : 0.f;
			Out.Add(L);
		}
		Fill = Out.Num() > 0 ? FillSum / Out.Num() : 0.f;
	}
}

void ScriptNetStats::GetInfo(AActor* Target, FScriptNetInfo& Out, float Produced)
{
	Out = FScriptNetInfo();
	Out.Produced = Produced;
	if (!IsValid(Target)) { Out.Status = TEXT("KEIN ZIEL"); return; }
	Out.Name = DisplayName(Target);

	// ---------- Lager ----------
	if (AFGBuildablePipeReservoir* Tank = Cast<AFGBuildablePipeReservoir>(Target))
	{
		Out.Kind = TEXT("tank");
		Out.StockTotal = Tank->GetFluidContent();
		Out.StockMax = Tank->GetFluidContentMax();
		Out.NetPerMin = (Tank->GetFlowFill() - Tank->GetFlowDrain()) * 60.f;
		FScriptNetItemLine L;
		L.Name = ItemName(Tank->GetFluidDescriptor());
		L.Count = Out.StockTotal; L.Max = Out.StockMax; L.bFluid = true;
		Out.Product = L.Name;
		Out.Stock.Add(L);
		Out.Fill = Out.StockMax > 0.f ? Out.StockTotal / Out.StockMax : 0.f;
		Out.Status = Out.NetPerMin > 0.5f ? TEXT("FUELLT") : (Out.NetPerMin < -0.5f ? TEXT("LEERT") : TEXT("STABIL"));
		return;
	}
	if (AFGBuildableStorage* St = Cast<AFGBuildableStorage>(Target))
	{
		Out.Kind = TEXT("storage");
		Summarize(St->GetStorageInventory(), Out.Stock, Out.StockTotal, Out.StockMax);
		if (Out.Stock.Num() == 0) Out.StockMax = St->GetStorageInventory() ? St->GetStorageInventory()->GetSizeLinear() * 100.f : 0.f;
		Out.Fill = Out.StockMax > 0.f ? Out.StockTotal / Out.StockMax : 0.f;
		if (Out.Stock.Num() > 0) Out.Product = Out.Stock[0].Name;
		Out.Status = Out.Fill >= 0.99f ? TEXT("VOLL") : (Out.StockTotal <= 0.f ? TEXT("LEER") : TEXT("OK"));
		return;
	}
#if SN_WITH_CARGO
	if (AFGBuildableTrainPlatformCargo* Cargo = Cast<AFGBuildableTrainPlatformCargo>(Target))
	{
		Out.Kind = TEXT("station");
		Summarize(Cargo->GetInventory(), Out.Stock, Out.StockTotal, Out.StockMax);
		Out.Fill = Out.StockMax > 0.f ? Out.StockTotal / Out.StockMax : 0.f;
		if (Out.Stock.Num() > 0) Out.Product = Out.Stock[0].Name;
		Out.NetPerMin = (Cargo->GetInflowRate() - Cargo->GetOutflowRate()) * 60.f;
		Out.Status = Cargo->GetIsInLoadMode() ? TEXT("BELADEN") : TEXT("ENTLADEN");
		return;
	}
#endif

	AFGBuildableFactory* F = Cast<AFGBuildableFactory>(Target);
	if (!F) { Out.Status = TEXT("KEINE MASCHINE"); return; }

	Out.bFactory = true;
	Out.Kind = TEXT("machine");
	Out.bProducing = F->IsProducing();
	Out.bPaused = F->IsProductionPaused();
	Out.bPower = F->HasPower();
	Out.Productivity = FMath::Clamp(F->GetProductivity(), 0.f, 1.f) * 100.f;
	Out.Potential = F->GetCurrentPotential() * 100.f;
	Out.Heat = Heat(F);
	Out.PowerMW = F->GetProducingPowerConsumption();

	const float Cycle = FMath::Max(F->GetProductionCycleTime(), 0.001f);

	if (AFGBuildableManufacturer* M = Cast<AFGBuildableManufacturer>(F))
	{
		if (TSubclassOf<UFGRecipe> R = M->GetCurrentRecipe())
		{
			RecipeLines(M, M->GetInputInventory(), UFGRecipe::GetIngredients(M, R), Out.Inputs, Out.InFill);
			RecipeLines(M, M->GetOutputInventory(), UFGRecipe::GetProducts(R), Out.Outputs, Out.OutFill);
			if (Out.Outputs.Num() > 0)
			{
				Out.Product = Out.Outputs[0].Name;
				Out.TargetPerMin = Out.Outputs[0].PerCycle * 60.f / Cycle * FMath::Max(F->GetCurrentProductionBoost(), 1.f);
			}
			for (const FScriptNetItemLine& L : Out.Inputs)
			{
				if (L.Count + 0.001f < L.PerCycle) Out.Missing.Add(L.Name);
			}
		}
		else
		{
			Out.Status = TEXT("KEIN REZEPT");
		}
	}
	else if (AFGBuildableResourceExtractor* X = Cast<AFGBuildableResourceExtractor>(F))
	{
		Out.Kind = TEXT("extractor");
		Out.TargetPerMin = X->GetExtractionPerMinute();
		TArray<FScriptNetItemLine> Lines; float T = 0.f, Mx = 0.f;
		Summarize(X->GetOutputInventory(), Lines, T, Mx);
		if (Lines.Num() > 0) { Out.Product = Lines[0].Name; Out.Outputs = Lines; Out.OutFill = Mx > 0.f ? T / Mx : 0.f; }
	}
	else if (AFGBuildableGenerator* G = Cast<AFGBuildableGenerator>(F))
	{
		Out.Kind = TEXT("generator");
		Out.Product = TEXT("MW");
		Out.TargetPerMin = G->GetPowerProductionCapacity();
		Out.ActualPerMin = Out.TargetPerMin * G->GetLoadPercentage() / 100.f;
		TArray<UFGInventoryComponent*> Invs;
		G->GetComponents<UFGInventoryComponent>(Invs);
		float T = 0.f, Mx = 0.f;
		for (UFGInventoryComponent* I : Invs) Summarize(I, Out.Inputs, T, Mx);
		Out.InFill = Mx > 0.f ? T / Mx : 0.f;
	}

	if (Out.Kind != TEXT("generator"))
	{
		Out.ActualPerMin = Out.bProducing ? Out.TargetPerMin * Out.Productivity / 100.f : 0.f;
	}

	if (Out.Status.IsEmpty())
	{
		if (Out.bPaused)            Out.Status = TEXT("PAUSE");
		else if (!Out.bPower)       Out.Status = TEXT("KEIN STROM");
		else if (Out.bProducing)    Out.Status = TEXT("LAEUFT");
		else if (Out.Missing.Num()) Out.Status = TEXT("FEHLT");
		else if (Out.OutFill >= 0.99f) Out.Status = TEXT("VOLL");
		else                        Out.Status = TEXT("STEHT");
	}
}

// =========================================================== Adapter

AScriptNetAdapter::AScriptNetAdapter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetRelativeLocation(FVector(0.f, 0.f, 33.f));

	LabelText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("LabelText"));
	LabelText->SetupAttachment(RootComponent);
	LabelText->SetRelativeLocation(FVector(8.6f, 0.f, 14.f));
	LabelText->SetHorizontalAlignment(EHTA_Center);
	LabelText->SetVerticalAlignment(EVRTA_TextCenter);
	LabelText->SetWorldSize(6.f);
	LabelText->SetTextRenderColor(FColor(90, 255, 140));
	LabelText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AScriptNetAdapter::BeginPlay()
{
	Super::BeginPlay();
	if (Connector) Connector->SetRelativeLocation(ConnectorLocation);
	if (LabelText) LabelText->SetRelativeLocation(LabelLocation);
	if (HasAuthority())
	{
		if (Number <= 0) AssignNumber();
		if (!IsValid(Target)) FindTarget();
		GetWorldTimerManager().SetTimer(StatsTimer, this, &AScriptNetAdapter::TickStats, 1.f, true, 1.f);
	}
	UpdateLabel();
}

// ---------- Schilder des Spiels als Monitor

bool AScriptNetAdapter::IsSignTarget() const
{
	return IsValid(Target) && Target->IsA<AFGBuildableWidgetSign>();
}

void AScriptNetAdapter::OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state)
{
	if (IsSignTarget()) SetSignMonitor(!bSignMonitor);
}

FText AScriptNetAdapter::GetLookAtDecription_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) const
{
	if (!IsSignTarget()) return FText::GetEmpty();
	return FText::FromString(bSignMonitor
		? TEXT("Schild [Monitor-Betrieb]\nE: zurueck zum normalen Schild")
		: TEXT("Schild [normal]\nE: als ScriptNet-Monitor benutzen"));
}

void AScriptNetAdapter::SetSignMonitor(bool bOn)
{
	bSignMonitor = bOn && IsSignTarget();
	bSignScript = false;
	if (!bSignMonitor)
	{
		if (SignGrid) { SignGrid->DestroyComponent(); SignGrid = nullptr; }
		return;
	}
	EnsureSignGrid();
	DrawSignHint();
}

void AScriptNetAdapter::EnsureSignGrid()
{
	if (SignGrid || !bSignMonitor) return;
	AFGBuildableWidgetSign* Sign = Cast<AFGBuildableWidgetSign>(Target);
	if (!Sign) return;
	const FTransform SignXf = Sign->GetActorTransform();

	// Bildflaeche des Schilds: die Anzeige-Ebene des Spiels (Breite = X, Hoehe = Z, Vorderseite = +Y)
	FBox Face(ForceInit);
	if (FObjectProperty* Prop = FindFProperty<FObjectProperty>(AFGBuildableWidgetSign::StaticClass(), TEXT("mSignProxyPlane")))
	{
		if (UStaticMeshComponent* Plane = Cast<UStaticMeshComponent>(Prop->GetObjectPropertyValue_InContainer(Sign)))
		{
			if (Plane->GetStaticMesh())
			{
				Face = Plane->GetStaticMesh()->GetBoundingBox().TransformBy(Plane->GetComponentTransform().GetRelativeTransform(SignXf));
			}
		}
	}
	FVector2D Size(0.f, 0.f);
	FVector Center = FVector::ZeroVector;
	if (Face.IsValid && Face.GetSize().X > 20.f && Face.GetSize().Z > 20.f && Face.GetSize().Y < 0.5f * Face.GetSize().X)
	{
		Size = FVector2D(Face.GetSize().X, Face.GetSize().Z);
		Center = FVector(Face.GetCenter().X, Face.Max.Y + 1.f, Face.GetCenter().Z);
	}
	else
	{
		// Notloesung: Gesamtgroesse aller Modelle des Schilds
		const FBox All = Sign->CalculateComponentsBoundingBoxInLocalSpace(false);
		if (!All.IsValid) return;
		Size = FVector2D(All.GetSize().X, All.GetSize().Z);
		Center = FVector(All.GetCenter().X, All.Max.Y + 1.f, All.GetCenter().Z);
	}
	if (Size.X < 20.f || Size.Y < 20.f) return;

	// Zeichengroesse wie beim grossen Bildschirm (3,5 x 6,3 cm), bei riesigen Tafeln groesser
	const float CellW = FMath::Max(3.5f, Size.X / 96.f) * FMath::Clamp(SignScale, 1.f, 12.f);
	const float CellH = CellW * 1.8f;
	const int32 C = FMath::Clamp(FMath::FloorToInt(Size.X / CellW), 4, 96);
	const int32 R = FMath::Clamp(FMath::FloorToInt(Size.Y / CellH), 1, 60);

	SignGrid = NewObject<UScriptNetTextGrid>(this, TEXT("SignMonitor"));
	SignGrid->SetupAttachment(RootComponent);
	SignGrid->RegisterComponent();
	const FVector N = SignXf.TransformVectorNoScale(FVector::YAxisVector);
	const FVector Up = SignXf.TransformVectorNoScale(FVector::ZAxisVector);
	SignGrid->SetWorldLocationAndRotation(SignXf.TransformPosition(Center), FRotationMatrix::MakeFromXZ(N, Up).ToQuat());
	SignGrid->Setup(C, R, Size.X, Size.Y);
	UE_LOG(LogTemp, Display, TEXT("[ScriptNet] Schild-Monitor %s: %.0f x %.0f cm, %d x %d Zeichen"), *Sign->GetName(), Size.X, Size.Y, C, R);
}

void AScriptNetAdapter::DrawSignHint()
{
	if (!SignGrid || !SignGrid->GetBuffer().IsValid() || bSignScript) return;
	FScriptNetTextBuffer& B = SignGrid->Buf();
	B.Clear();
	const FString L1 = FString::Printf(TEXT("SCRIPTNET MONITOR  %s"), *GetLabel());
	B.Print(1, 0, L1.Left(B.Width - 1), FLinearColor(0.2f, 0.8f, 1.f));
	if (B.Height > 2) B.Print(1, 2, FString::Printf(TEXT("%d x %d Zeichen - bereit fuer screen:print"), B.Width, B.Height).Left(B.Width - 1), FLinearColor(0.85f, 0.88f, 0.9f));
}

FScriptNetTextBuffer* AScriptNetAdapter::GetSignScriptBuffer()
{
	if (!IsSignTarget()) return nullptr;
	if (!bSignMonitor) bSignMonitor = true;
	EnsureSignGrid();
	if (!SignGrid || !SignGrid->GetBuffer().IsValid()) return nullptr;
	if (!bSignScript)
	{
		bSignScript = true;
		SignGrid->Buf().Clear();
	}
	return &SignGrid->Buf();
}

void AScriptNetAdapter::SetSignScale(float InScale)
{
	const float NewScale = FMath::Clamp(InScale, 1.f, 12.f);
	if (FMath::IsNearlyEqual(NewScale, SignScale) && SignGrid) return;
	SignScale = NewScale;
	if (!bSignMonitor) return;
	// Gitter mit neuer Zeichengroesse neu anlegen
	if (SignGrid) { SignGrid->DestroyComponent(); SignGrid = nullptr; }
	EnsureSignGrid();
	if (!bSignScript) DrawSignHint();
}

void AScriptNetAdapter::ClearSignScript()
{
	bSignScript = false;
	DrawSignHint();
}

void AScriptNetAdapter::AssignNumber()
{
	int32 Max = 0;
	for (TActorIterator<AScriptNetAdapter> It(GetWorld()); It; ++It)
	{
		if (*It != this) Max = FMath::Max(Max, It->Number);
	}
	Number = Max + 1;
}

bool AScriptNetAdapter::IsBindable(const AFGBuildable* B)
{
	if (!B) return false;
	// Bau- und Leitungsteile sowie eigene Netzwerkgeraete nie koppeln
	return !(B->IsA<AFGBuildableWire>() || B->IsA<AFGBuildableFoundation>() || B->IsA<AFGBuildableWall>() || B->IsA<AFGBuildableFactoryBuilding>()
		|| B->IsA<AFGBuildableConveyorBase>() || B->IsA<AFGBuildablePowerPole>() || B->IsA<AFGBuildablePole>()
		|| B->IsA<AFGBuildablePipeBase>() || B->IsA<AFGBuildableRailroadTrack>()
		|| B->IsA<AScriptNetAdapter>() || B->IsA<AScriptNetPole>()
		|| B->IsA<AScriptNetSlotBuilding>() || B->IsA<AScriptNetComputer>());
}

void AScriptNetAdapter::SetTarget(AFGBuildable* NewTarget)
{
	Target = IsBindable(NewTarget) ? NewTarget : nullptr;
	UpdateLabel();
}

void AScriptNetAdapter::FindTarget()
{
	const FVector Loc = GetActorLocation();
	AFGBuildable* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();

	for (TActorIterator<AFGBuildable> It(GetWorld()); It; ++It)
	{
		AFGBuildable* B = *It;
		if (B == this || !IsBindable(B)) continue;
		if (FVector::DistSquared(B->GetActorLocation(), Loc) > FMath::Square(5000.f)) continue;

		const FBox Box = B->GetComponentsBoundingBox(true);
		if (!Box.IsValid) continue;
		float Dist = FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(Loc));
		if (Dist > BindRange) continue;
		// Maschinen bevorzugen
		if (B->IsA<AFGBuildableFactory>()) Dist -= 50.f;
		if (Dist < BestScore)
		{
			BestScore = Dist;
			Best = B;
		}
	}
	Target = Best;
}

void AScriptNetAdapter::TickStats()
{
	if (bSignMonitor && !SignGrid)
	{
		EnsureSignGrid();
		DrawSignHint();
	}
	// Stueckzahl hochzaehlen: aktuelle Ist-Rate ueber 1 s
	AFGBuildableFactory* F = Cast<AFGBuildableFactory>(Target);
	if (!F || !F->IsProducing() || F->IsA<AFGBuildableStorage>() || F->IsA<AFGBuildablePipeReservoir>() || F->IsA<AFGBuildableGenerator>()) return;
	FScriptNetInfo Info;
	ScriptNetStats::GetInfo(Target, Info);
	Produced += Info.ActualPerMin / 60.f;
}

FString AScriptNetAdapter::GetLabel() const
{
	const FString Name = IsValid(Target) ? ScriptNetStats::DisplayName(Target) : FString(TEXT("(nichts gekoppelt)"));
	return FString::Printf(TEXT("A%d %s"), Number, *Name);
}

void AScriptNetAdapter::UpdateLabel()
{
	if (!LabelText) return;
	LabelText->SetText(FText::FromString(IsValid(Target) ? FString::Printf(TEXT("A%d"), Number) : TEXT("A?")));
	LabelText->SetTextRenderColor(IsValid(Target) ? FColor(90, 255, 140) : FColor(255, 80, 60));
}

// =========================================================== Verteiler

AScriptNetPole::AScriptNetPole(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetRelativeLocation(FVector(0.f, 0.f, 197.f));
	Connector->SetMaxLinks(10);
}

void AScriptNetPole::BeginPlay()
{
	Super::BeginPlay();
	if (Connector) Connector->SetRelativeLocation(ConnectorLocation);
}
