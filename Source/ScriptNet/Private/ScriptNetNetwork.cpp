#include "ScriptNetNetwork.h"
#include "ScriptNetConfig.h"
#include "ScriptNetComputer.h"
#include "ScriptNetAdapter.h"
#include "ScriptNetConsole.h"
#include "ScriptNetAntenna.h"
#include "ScriptNetDevices.h"

#include "FGCircuitSubsystem.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"
#include "Buildables/FGBuildable.h"

#if SN_WITH_TRAINS
#include "FGTrain.h"
#include "FGTrainStationIdentifier.h"
#include "FGRailroadTimeTable.h"
#include "Buildables/FGBuildableRailroadStation.h"
#endif

// =========================================================== Circuit

UFGCircuit* UScriptNetCircuit::SplitCircuit(AFGCircuitSubsystem* subsystem) const
{
	return NewObject<UScriptNetCircuit>(subsystem ? static_cast<UObject*>(subsystem) : GetTransientPackage());
}

UFGCircuitGroup* UScriptNetCircuit::CreateCircuitGroup(AFGCircuitSubsystem* subsystem) const
{
	return NewObject<UScriptNetCircuitGroup>(subsystem ? static_cast<UObject*>(subsystem) : GetTransientPackage());
}

// =========================================================== Anschluss

UScriptNetConnector::UScriptNetConnector()
{
	mCircuitType = UScriptNetCircuit::StaticClass();
	mMaxNumConnectionLinks = 6;
}

void UScriptNetConnector::BeginPlay()
{
	Super::BeginPlay();
	// Aeltere Blueprints hatten "1 Kabel" gespeichert: jede Buchse nimmt mindestens 4 Kabel
	if (mMaxNumConnectionLinks < 4) mMaxNumConnectionLinks = 4;
	UWorld* World = GetWorld();
	if (!bShowSocket || !World || !World->IsGameWorld()) return;
	// einen Tick warten: die Geraete setzen ihren Anschlusspunkt erst in ihrem BeginPlay
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UScriptNetConnector::PlaceSocket));
}

void UScriptNetConnector::PlaceSocket()
{
	AActor* Owner = GetOwner();
	if (!Owner || SocketMesh) return;
	// Diese Bauteile haben ihre Buchse schon im Modell
	const FString OwnerCls = Owner->GetClass()->GetName();
	if (OwnerCls.Contains(TEXT("SN_Adapter")) || OwnerCls.Contains(TEXT("SN_WallMount")) || OwnerCls.Contains(TEXT("SN_Pole"))) return;

	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/ScriptNet/Tripo/SM_SN_F_Socket.SM_SN_F_Socket"));
	if (!Mesh) Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/ScriptNet/Tripo/SM_SN_B_Socket.SM_SN_B_Socket"));
	if (!Mesh) Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/ScriptNet/Tripo/SM_SN_T_Socket.SM_SN_T_Socket"));
	if (!Mesh) Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/ScriptNet/Meshes/SM_SN_Socket.SM_SN_Socket"));
	if (!Mesh) return;

	const FTransform ActorXf = Owner->GetActorTransform();
	const FVector Local = ActorXf.InverseTransformPosition(GetComponentLocation());

	// Gehaeuse-Grenzen aus den eigenen Modellen (lokal)
	FBox Box(ForceInit);
	TInlineComponentArray<UStaticMeshComponent*> Comps(Owner);
	for (UStaticMeshComponent* C : Comps)
	{
		if (!C || !C->GetStaticMesh() || C->GetAttachParent() == this) continue;
		const FTransform Rel = C->GetComponentTransform().GetRelativeTransform(ActorXf);
		Box += C->GetStaticMesh()->GetBoundingBox().TransformBy(Rel);
	}

	// Richtung: naechste Aussenflaeche (ohne Boden); liegt der Punkt tief innen -> Rueckseite (-X)
	FVector Dir = -FVector::XAxisVector;
	if (Box.IsValid)
	{
		const float D[5] = { Box.Max.X - Local.X, Local.X - Box.Min.X, Box.Max.Y - Local.Y, Local.Y - Box.Min.Y, Box.Max.Z - Local.Z };
		const FVector N[5] = { FVector::XAxisVector, -FVector::XAxisVector, FVector::YAxisVector, -FVector::YAxisVector, FVector::ZAxisVector };
		int32 Best = 1;
		for (int32 i = 0; i < 5; ++i) if (FMath::Abs(D[i]) < FMath::Abs(D[Best])) Best = i;
		if (FMath::Abs(D[Best]) <= 12.f) Dir = N[Best];
	}

	// Die Buchse sitzt genau am Anschlusspunkt: die Punkte liegen auf der Gehaeuseflaeche
	// (aus den Modellen berechnet). Die Mod-Modelle haben keine Kollision, deshalb wird nicht gemessen.
	const FVector WorldDir = ActorXf.TransformVectorNoScale(Dir);
	const FVector Surface = GetComponentLocation();

	SocketMesh = NewObject<UStaticMeshComponent>(Owner, TEXT("NetSocketMesh"));
	SocketMesh->SetMobility(EComponentMobility::Movable);
	SocketMesh->SetStaticMesh(Mesh);
	SocketMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SocketMesh->SetCastShadow(false);
	SocketMesh->SetupAttachment(Owner->GetRootComponent());
	SocketMesh->RegisterComponent();
	SocketMesh->SetWorldLocationAndRotation(Surface, FRotationMatrix::MakeFromX(WorldDir).ToQuat());

	// Kabel endet vorne in der Buchse
	SetWorldLocation(Surface + WorldDir * 4.6f);
}

// =========================================================== Suche

bool ScriptNetNetwork::TraceOwnerSurface(const AActor* Owner, const FBox& LocalBox, const FVector& Start, const FVector& End, FHitResult& OutHit, const AActor* Ignore)
{
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World) return false;
	FCollisionQueryParams Params(TEXT("SNSurface"), true);
	if (Ignore) Params.AddIgnoredActor(Ignore);
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
	TArray<FHitResult> Hits;
	World->LineTraceMultiByObjectType(Hits, Start, End, Obj, Params);
	if (Hits.Num() == 0) World->LineTraceMultiByChannel(Hits, Start, End, ECC_Visibility, Params);
	const FTransform T = Owner->GetActorTransform();
	const FBox Grown = LocalBox.IsValid ? LocalBox.ExpandBy(30.f) : FBox(ForceInit);
	for (const FHitResult& H : Hits)
	{
		const AActor* A = H.GetActor();
		if (!A) continue;
		const bool bMine = A == Owner;
		const bool bInBox = Grown.IsValid && Grown.IsInside(T.InverseTransformPosition(H.ImpactPoint));
		// eigene Komponente, oder ein Treffer in unserem Kasten, der nicht zur Landschaft gehoert:
		// die Kollision der Gebaeude-Modelle liegt beim Instanz-Verwalter des Spiels.
		// Boden, Erzknoten, Felsen, Pflanzen und andere Gebaeude zaehlen nicht.
		const FString Cls = A->GetClass()->GetName();
		const bool bWorldStuff = A->IsA<AFGBuildable>() || A->IsA<AStaticMeshActor>()
			|| Cls.Contains(TEXT("Landscape")) || Cls.Contains(TEXT("Resource")) || Cls.Contains(TEXT("Foliage"))
			|| Cls.Contains(TEXT("Terrain")) || Cls.Contains(TEXT("Rock")) || Cls.Contains(TEXT("Cliff")) || Cls.Contains(TEXT("Water"));
		if (bMine || (bInBox && !bWorldStuff))
		{
			OutHit = H;
			return true;
		}
	}
	return false;
}

void ScriptNetNetwork::PostEvent(const AActor* From, const FString& Name, UObject* Sender, bool bNumber, double Number, const FString& Text, const FString& Extra, const AActor* Skip)
{
	UWorld* World = From ? From->GetWorld() : nullptr;
	if (!World) return;
	AScriptNetComputer::FEvent E;
	E.Name = Name; E.Sender = Sender; E.bNumber = bNumber; E.Number = Number; E.Text = Text; E.Extra = Extra;
	for (TActorIterator<AScriptNetComputer> It(World); It; ++It)
	{
		AScriptNetComputer* C = *It;
		if (!C || C == Skip) continue;
		if (C == From || C->GetNetwork().Contains(From)) C->PushEvent(E);
	}
}

UScriptNetConnector* ScriptNetNetwork::FindConnector(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UScriptNetConnector>() : nullptr;
}

void ScriptNetNetwork::GatherDevices(const AActor* Start, TArray<AActor*>& Out)
{
	Out.Reset();
	if (!Start) return;

	TSet<const UFGCircuitConnectionComponent*> Seen;
	TSet<const AActor*> SeenActors;
	TArray<UFGCircuitConnectionComponent*> Queue;
	TArray<AActor*> Pending;

	auto AddActor = [&](AActor* A, const UFGCircuitConnectionComponent* Via)
	{
		if (!A || SeenActors.Contains(A)) return;
		SeenActors.Add(A);
		Out.Add(A);
		// Router: gehoert zum Netzwerk, aber die Suche geht nicht durch ihn hindurch auf die andere Seite
		if (Via && A != Start && A->IsA<AScriptNetRouter>()) return;
		TInlineComponentArray<UScriptNetConnector*> Conns(A);
		for (UScriptNetConnector* C : Conns)
		{
			if (C && !Seen.Contains(C)) { Seen.Add(C); Queue.Add(C); }
		}
		// WLAN: Antennen auf demselben Kanal in Reichweite gehoeren zum selben Netzwerk
		if (const AScriptNetAntenna* Ant = Cast<AScriptNetAntenna>(A))
		{
			TArray<AScriptNetAntenna*> Linked;
			Ant->GetLinkedAntennas(Linked);
			for (AScriptNetAntenna* L : Linked) Pending.Add(L);
		}
	};

	AddActor(const_cast<AActor*>(Start), nullptr);

	int32 Guard = 0;
	while ((Queue.Num() > 0 || Pending.Num() > 0) && ++Guard < 20000)
	{
		if (Queue.Num() == 0)
		{
			AddActor(Pending.Pop(EAllowShrinking::No), nullptr);
			continue;
		}
		UFGCircuitConnectionComponent* C = Queue.Pop(EAllowShrinking::No);
		TArray<UFGCircuitConnectionComponent*> Others;
		C->GetConnections(Others);
		C->GetHiddenConnections(Others);
		for (UFGCircuitConnectionComponent* O : Others)
		{
			if (!O || !O->IsA<UScriptNetConnector>()) continue;
			if (!Seen.Contains(O))
			{
				Seen.Add(O);
				Queue.Add(O);
			}
			AddActor(O->GetOwner(), O);
		}
	}
}

// =========================================================== Netzwerk-Ansicht

void FScriptNetNetworkView::Build(const AActor* Start, double Now)
{
	Devices.Reset();
	Targets.Reset();
	Reachable.Reset();
	BuiltAt = Now;

	TArray<AActor*> Found;
	ScriptNetNetwork::GatherDevices(Start, Found);
	for (AActor* A : Found)
	{
		Devices.Add(A);
		Reachable.Add(A);
		if (const AScriptNetConsole* Console = Cast<AScriptNetConsole>(A))
		{
			// Bauteile auf dem Pult gehoeren mit zum Netzwerk
			TArray<AScriptNetModule*> Mods;
			Console->GetModules(Mods);
			for (AScriptNetModule* M : Mods)
			{
				Devices.Add(M);
				Reachable.Add(M);
			}
		}
		if (const AScriptNetAdapter* Adapter = Cast<AScriptNetAdapter>(A))
		{
			if (AFGBuildable* T = Adapter->GetTarget())
			{
				Targets.Add(T);
				Reachable.Add(T);
			}
		}
	}
}

bool FScriptNetNetworkView::Contains(const UObject* Obj) const
{
	if (!Obj) return false;
	if (const AActor* A = Cast<AActor>(Obj))
	{
		if (Reachable.Contains(A)) return true;
	}
#if SN_WITH_TRAINS
	if (const AFGTrainStationIdentifier* St = Cast<AFGTrainStationIdentifier>(Obj))
	{
		return Reachable.Contains(static_cast<const AActor*>(St->GetStation()));
	}
	if (const AFGTrain* Train = Cast<AFGTrain>(Obj))
	{
		// Ein Zug ist erreichbar, wenn einer seiner Bahnhoefe einen verbundenen Adapter hat
		if (AFGRailroadTimeTable* TT = const_cast<AFGTrain*>(Train)->GetTimeTable())
		{
			TArray<FTimeTableStop> Stops;
			TT->GetStops(Stops);
			for (const FTimeTableStop& S : Stops)
			{
				if (S.Station && Reachable.Contains(static_cast<const AActor*>(S.Station->GetStation()))) return true;
			}
		}
		return false;
	}
#endif
	return false;
}

bool FScriptNetNetworkView::HasComputer() const
{
	for (const TWeakObjectPtr<AActor>& D : Devices)
	{
		if (Cast<AScriptNetComputer>(D.Get())) return true;
	}
	return false;
}
