#include "ScriptNetHandheld.h"
#include "ScriptNetLoc.h"
#include "ScriptNetTextGrid.h"
#include "ScriptNetNetwork.h"
#include "ScriptNetAdapter.h"
#include "ScriptNetComputer.h"
#include "ScriptNetNameWidget.h"
#include "FGPlayerController.h"
#include "UI/FGGameUI.h"

#include "FGCharacterPlayer.h"
#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableFoundation.h"
#include "Buildables/FGBuildableWall.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "Resources/FGItemDescriptor.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace
{
	const FLinearColor HWhite(0.85f, 0.88f, 0.9f);
	const FLinearColor HGreen(0.1f, 1.f, 0.25f);
	const FLinearColor HYellow(1.f, 0.85f, 0.1f);
	const FLinearColor HRed(1.f, 0.15f, 0.1f);
	const FLinearColor HBlue(0.25f, 0.6f, 1.f);
	const FLinearColor HGrey(0.45f, 0.48f, 0.5f);

	FString HCut(const FString& S, int32 Max)
	{
		return S.Len() <= Max ? S : S.Left(FMath::Max(1, Max - 1)) + TEXT(".");
	}

	AScriptNetAdapter* HAdapterOf(const AActor* Target)
	{
		if (!Target || !Target->GetWorld()) return nullptr;
		for (TActorIterator<AScriptNetAdapter> It(Target->GetWorld()); It; ++It)
		{
			if (It->GetTarget() == Target) return *It;
		}
		return nullptr;
	}
}

AScriptNetHandheld::AScriptNetHandheld()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	if (!GetRootComponent())
	{
		RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("HandheldRoot"));
	}
	mEquipmentSlot = EEquipmentSlot::ES_ARMS;
	mDefaultEquipmentActions = static_cast<uint8>(EDefaultEquipmentAction::PrimaryFire);
	mNeedsDefaultEquipmentMappingContext = true;
}

void AScriptNetHandheld::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(true);
	ApplyPose();
	EnsureGrid();
}

void AScriptNetHandheld::EnsureGrid()
{
	if (Grid || !GetRootComponent()) return;
	USceneComponent* Parent = GetRootComponent();
	// Bildschirm haengt am Modell, damit er dessen Lage in der Hand mitmacht
	TInlineComponentArray<UStaticMeshComponent*> Meshes(this);
	for (UStaticMeshComponent* M : Meshes)
	{
		if (M && M->GetStaticMesh()) { Parent = M; break; }
	}
	Grid = NewObject<UScriptNetTextGrid>(this, TEXT("HandheldScreen"));
	Grid->SetupAttachment(Parent);
	Grid->SetRelativeLocation(ScreenCenter);
	// Bild zeigt nach lokal +Z; Textzeilen laufen entlang +X des Tablets, oben = +Y
	const FQuat Face = FRotator(90.f, 0.f, 0.f).Quaternion();
	Grid->SetRelativeRotation(FQuat(FVector::UpVector, -UE_HALF_PI) * Face);
	Grid->RegisterComponent();
	Grid->Setup(FMath::Max(10, ScreenCols), FMath::Max(4, ScreenRows), ScreenSize.X, ScreenSize.Y);
}

void AScriptNetHandheld::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PoseAccum += DeltaSeconds;
	if (PoseAccum >= 1.f) { PoseAccum = 0.f; ApplyPose(); }
	if (!IsEquipped() || !IsLocalInstigator()) return;
	Accum += DeltaSeconds;
	if (Accum < 0.3f) return;
	Accum = 0.f;
	EnsureGrid();
	Refresh();
}

void AScriptNetHandheld::ApplyPose()
{
	UStaticMeshComponent* Mesh = nullptr;
	TInlineComponentArray<UStaticMeshComponent*> Meshes(this);
	for (UStaticMeshComponent* M : Meshes)
	{
		if (M && M->GetStaticMesh()) { Mesh = M; break; }
	}
	if (!Mesh) return;

	// Einstelldatei: <Saved>/ScriptNet/handheld.txt, sonst <Saved>/SaveGames/blueprints/handheld.txt
	FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("ScriptNet"), TEXT("handheld.txt"));
	if (!IFileManager::Get().FileExists(*Path))
	{
		Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), TEXT("blueprints"), TEXT("handheld.txt"));
	}
	const FDateTime Stamp = IFileManager::Get().GetTimeStamp(*Path);
	if (bPoseApplied && Stamp == PoseStamp) return;
	bPoseApplied = true;
	PoseStamp = Stamp;

	FRotator Rot = MeshRotation;
	FVector Loc = MeshOffset;
	float Scale = MeshScale;
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *Path))
	{
		TArray<FString> P;
		Text.ParseIntoArrayWS(P);
		if (P.Num() >= 6)
		{
			// Datei: roll pitch yaw x y z [groesse]
			Rot = FRotator(FCString::Atof(*P[1]), FCString::Atof(*P[2]), FCString::Atof(*P[0]));
			Loc = FVector(FCString::Atof(*P[3]), FCString::Atof(*P[4]), FCString::Atof(*P[5]));
			if (P.Num() >= 7) Scale = FCString::Atof(*P[6]);
		}
	}
	Mesh->SetRelativeLocationAndRotation(Loc, Rot);
	Mesh->SetRelativeScale3D(FVector(FMath::Clamp(Scale, 0.2f, 3.f)));
}

AFGBuildable* AScriptNetHandheld::FindAimed(float& OutDistance) const
{
	OutDistance = 0.f;
	const AFGCharacterPlayer* Char = GetInstigatorCharacter();
	UWorld* World = GetWorld();
	if (!Char || !World) return nullptr;
	const APlayerController* PC = Cast<APlayerController>(Char->GetController());
	if (!PC) return nullptr;

	FVector Eye; FRotator Rot;
	PC->GetPlayerViewPoint(Eye, Rot);
	const FVector Dir = Rot.Vector();
	FCollisionQueryParams Params(FName(TEXT("ScriptNetHandheld")), false, Char);
	Params.AddIgnoredActor(this);
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * Range, ECC_Visibility, Params)) return nullptr;

	// Viele Gebaeude werden als Instanzen gezeichnet: der Treffer nennt dann nicht das Gebaeude selbst.
	// Deshalb das Gebaeude suchen, in dessen Huelle der Trefferpunkt liegt.
	const FVector Point = Hit.ImpactPoint + Dir * 8.f;
	OutDistance = Hit.Distance;
	AFGBuildable* Best = nullptr;
	float BestScore = 60.f; // hoechstens 60 cm neben der Huelle
	for (TActorIterator<AFGBuildable> It(World); It; ++It)
	{
		AFGBuildable* B = *It;
		if (!B || B->IsA<AFGBuildableFoundation>() || B->IsA<AFGBuildableWall>() || B->IsA<AFGBuildableConveyorBase>()) continue;
		if (FVector::DistSquared(B->GetActorLocation(), Point) > FMath::Square(4000.f)) continue;
		const bool bOurs = ScriptNetNetwork::FindConnector(B) != nullptr;
		if (!bOurs && !B->IsA<AFGBuildableFactory>()) continue;
		// Huelle: Maschinen werden als Instanzen gezeichnet und haben kaum eigene Komponenten.
		// Deshalb zuerst den Freiraum-Kasten des Gebaeudes nehmen (lokal), sonst die Komponenten.
		float Score = TNumericLimits<float>::Max();
		float Size = 0.f;
		const FBox Local = B->GetCombinedClearanceBox();
		if (Local.IsValid && Local.GetExtent().GetMin() > 0.5f)
		{
			const FVector LP = B->GetActorTransform().InverseTransformPosition(Point);
			Score = FMath::Sqrt(Local.ComputeSquaredDistanceToPoint(LP));
			Size = Local.GetExtent().GetMax();
		}
		const FBox Box = B->GetComponentsBoundingBox(true);
		if (Box.IsValid)
		{
			const float S2 = FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(Point));
			if (S2 < Score) { Score = S2; Size = FMath::Max(Size, Box.GetExtent().GetMax()); }
		}
		if (Score > 1.e8f) continue;
		// kleine Geraete (Adapter, Buchsen) gewinnen gegen die grosse Maschine daneben
		Score += FMath::Min(40.f, Size * 0.02f);
		if (Score < BestScore) { BestScore = Score; Best = B; }
	}
	return Best;
}

AActor* AScriptNetHandheld::SubjectOf(AFGBuildable* Aim, AScriptNetAdapter*& OutAdapter)
{
	OutAdapter = Cast<AScriptNetAdapter>(Aim);
	AActor* Subject = Aim;
	if (OutAdapter && OutAdapter->GetTarget()) Subject = OutAdapter->GetTarget();
	if (!OutAdapter) OutAdapter = HAdapterOf(Aim);
	return Subject;
}

void AScriptNetHandheld::FindComputers(AActor* Subject, TArray<AScriptNetComputer*>& Out)
{
	if (!Subject || !Subject->GetWorld()) return;
	const AActor* Start = nullptr;
	if (ScriptNetNetwork::FindConnector(Subject)) Start = Subject;
	else if (AScriptNetAdapter* Ad = HAdapterOf(Subject)) Start = Ad;
	if (!Start) return;
	FScriptNetNetworkView Net;
	Net.Build(Start, Subject->GetWorld()->GetTimeSeconds());
	Net.GetDevices(Out);
}

void AScriptNetHandheld::HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction action, EDefaultEquipmentActionEvent actionEvent)
{
	Super::HandleDefaultEquipmentActionEvent(action, actionEvent);
	if (action != EDefaultEquipmentAction::PrimaryFire || actionEvent != EDefaultEquipmentActionEvent::Pressed) return;
	if (!IsEquipped() || !IsLocalInstigator()) return;
	float Dist = 0.f;
	AFGBuildable* Aim = FindAimed(Dist);
	if (!Aim) return;
	AScriptNetAdapter* Adapter = nullptr;
	AActor* Subject = SubjectOf(Aim, Adapter);
	const AFGCharacterPlayer* Char = GetInstigatorCharacter();
	AFGPlayerController* PC = Char ? Cast<AFGPlayerController>(Char->GetController()) : nullptr;
	UFGGameUI* UI = PC ? PC->GetGameUI() : nullptr;
	if (UI && Subject) UI->OnToggleInteractWidget(UScriptNetNameWidget::StaticClass(), Subject);
}

void AScriptNetHandheld::Refresh()
{
	if (!Grid || !Grid->GetBuffer().IsValid()) return;
	FScriptNetTextBuffer& B = Grid->Buf();
	const int32 W = B.Width;
	B.Clear();
	B.Fill(0, 0, W, 1, TEXT(' '), HWhite, FLinearColor(0.02f, 0.12f, 0.25f, 1.f));
	B.Print(1, 0, SN_T("SCRIPTNET HANDCOMPUTER", "SCRIPTNET HAND-HELD"), HWhite);

	float Dist = 0.f;
	AFGBuildable* Aim = FindAimed(Dist);
	if (!Aim)
	{
		B.Print(1, 2, SN_T("Auf ein Geraet oder eine", "Aim at a device or"), HGrey);
		B.Print(1, 3, SN_T("Maschine zielen ...", "a machine ..."), HGrey);
		// Hilfe zur Fehlersuche: trifft der Zielstrahl ueberhaupt etwas?
		if (Dist > 0.f) B.Print(1, 5, (ScriptNetLoc::IsGerman() ? FString::Printf(TEXT("Treffer in %.0f m - kein Geraet"), Dist / 100.f) : FString::Printf(TEXT("Hit at %.0f m - no device"), Dist / 100.f)), HGrey);
		else B.Print(1, 5, SN_T("Kein Treffer in Reichweite", "Nothing in range"), HGrey);
		Grid->MarkChanged();
		return;
	}

	// Adapter selbst angezielt -> sein Ziel anzeigen
	AScriptNetAdapter* Adapter = nullptr;
	AActor* Subject = SubjectOf(Aim, Adapter);

	FString Name;
	if (const AFGBuildable* SB = Cast<AFGBuildable>(Subject))
	{
		Name = UFGItemDescriptor::GetItemName(SB->GetBuiltWithDescriptor()).ToString();
	}
	if (Name.IsEmpty()) Name = Subject->GetClass()->GetName();
	B.Print(1, 2, HCut(Name, W - 2), HWhite);
	B.Print(W - 1 - 6, 0, FString::Printf(TEXT("%4.0f m"), Dist / 100.f), HGrey);

	int32 Row = 3;
	if (Adapter)
	{
		B.Print(1, Row++, FString::Printf(TEXT("Adapter:  A%d"), Adapter->GetNumber()), HGreen);
	}
	else if (ScriptNetNetwork::FindConnector(Aim))
	{
		B.Print(1, Row++, SN_T("ScriptNet-Geraet", "ScriptNet device"), HBlue);
	}
	else
	{
		B.Print(1, Row++, SN_T("Adapter:  keiner", "Adapter:  none"), HYellow);
	}

	// Netzwerk: vom Adapter bzw. vom Geraet aus
	const AActor* NetStart = Adapter ? static_cast<const AActor*>(Adapter) : (ScriptNetNetwork::FindConnector(Aim) ? static_cast<const AActor*>(Aim) : nullptr);
	if (NetStart)
	{
		FScriptNetNetworkView Net;
		Net.Build(NetStart, GetWorld()->GetTimeSeconds());
		if (Net.HasComputer())
		{
			B.Print(1, Row++, (ScriptNetLoc::IsGerman() ? FString::Printf(TEXT("Netzwerk: %d Geraete, Computer"), Net.Devices.Num()) : FString::Printf(TEXT("Network:  %d devices, computer"), Net.Devices.Num())), HGreen);
		}
		else
		{
			B.Print(1, Row++, (ScriptNetLoc::IsGerman() ? FString::Printf(TEXT("Netzwerk: %d Geraete, KEIN PC"), Net.Devices.Num()) : FString::Printf(TEXT("Network:  %d devices, NO PC"), Net.Devices.Num())), Net.Devices.Num() > 1 ? HYellow : HRed);
		}
	}
	else
	{
		B.Print(1, Row++, SN_T("Netzwerk: nicht verbunden", "Network:  not connected"), HGrey);
	}

	// Zustand der Maschine / des Lagers
	if (Subject->IsA<AFGBuildableFactory>())
	{
		FScriptNetInfo I;
		ScriptNetStats::GetInfo(Subject, I, Adapter ? Adapter->GetProduced() : 0.f);
		++Row;
		const bool bGood = I.bProducing || I.Status == TEXT("OK") || I.Status == TEXT("LAEUFT");
		B.Print(1, Row++, TEXT("Status:   ") + HCut(I.Status, W - 12), bGood ? HGreen : (I.bPaused ? HYellow : HRed));
		if (I.bFactory)
		{
			if (!I.Product.IsEmpty()) B.Print(1, Row++, FString(SN_T("Produkt:  ", "Product:  ")) + HCut(I.Product, W - 12), HWhite);
			B.Print(1, Row++, (ScriptNetLoc::IsGerman() ? FString::Printf(TEXT("Ist/Soll: %.1f / %.1f pro min"), I.ActualPerMin, I.TargetPerMin) : FString::Printf(TEXT("Rate:     %.1f / %.1f per min"), I.ActualPerMin, I.TargetPerMin)), HWhite);
			B.Print(1, Row++, (ScriptNetLoc::IsGerman() ? FString::Printf(TEXT("Leistung: %.0f %%"), I.Productivity) : FString::Printf(TEXT("Output:   %.0f %%"), I.Productivity)), I.Productivity >= 90.f ? HGreen : (I.Productivity >= 50.f ? HYellow : HRed));
			if (I.Missing.Num() > 0 && Row < B.Height) B.Print(1, Row++, FString(SN_T("Fehlt:    ", "Missing:  ")) + HCut(I.Missing[0], W - 12), HRed);
		}
		else if (I.StockMax > 0.f)
		{
			const FString Content = I.Stock.Num() ? I.Stock[0].Name : FString(SN_T("leer", "empty"));
			B.Print(1, Row++, FString(SN_T("Inhalt:   ", "Content:  ")) + HCut(Content, W - 12), HWhite);
			B.Print(1, Row++, (ScriptNetLoc::IsGerman() ? FString::Printf(TEXT("Menge:    %.0f / %.0f"), I.StockTotal, I.StockMax) : FString::Printf(TEXT("Amount:   %.0f / %.0f"), I.StockTotal, I.StockMax)), HWhite);
			B.Print(1, Row++, (ScriptNetLoc::IsGerman() ? FString::Printf(TEXT("Fuellung: %d %%"), FMath::RoundToInt(I.Fill * 100.f)) : FString::Printf(TEXT("Fill:     %d %%"), FMath::RoundToInt(I.Fill * 100.f))), HBlue);
		}
	}
	// Eigener Name (falls vergeben) und Bedienhinweis in der letzten Zeile
	{
		TArray<AScriptNetComputer*> Computers;
		FindComputers(Subject, Computers);
		FString Nick;
		for (AScriptNetComputer* C : Computers) { Nick = C->GetNickOf(Subject); if (!Nick.IsEmpty()) break; }
		if (!Nick.IsEmpty()) B.Print(1, 1, HCut(TEXT("\"") + Nick + TEXT("\""), W - 2), HYellow);
		B.Print(1, B.Height - 1, SN_T("Linksklick: Name vergeben", "Left click: set name"), HGrey);
	}
	Grid->MarkChanged();
}
