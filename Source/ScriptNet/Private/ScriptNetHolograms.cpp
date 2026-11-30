#include "ScriptNetHolograms.h"
#include "ScriptNetNetwork.h"
#include "ScriptNetAdapter.h"
#include "ScriptNetConsole.h"
#include "Buildables/FGBuildableWidgetSign.h"
#include "FGConstructDisqualifier.h"

#include "UObject/UnrealType.h"
#include "EngineUtils.h"
#include "Buildables/FGBuildable.h"

// =========================================================== Netzwerkkabel

void AScriptNetCableHologram::BeginPlay()
{
	Super::BeginPlay();
	ForceNetworkCircuitType();
}

void AScriptNetCableHologram::ForceNetworkCircuitType()
{
	// mCircuitType ist privat im Spiel-Code: ueber die Reflection setzen
	if (FClassProperty* Prop = FindFProperty<FClassProperty>(AFGWireHologram::StaticClass(), TEXT("mCircuitType")))
	{
		Prop->SetObjectPropertyValue_InContainer(this, UScriptNetCircuit::StaticClass());
	}
}

int32 AScriptNetCableHologram::GetCurrentConnectionIndex() const
{
	if (const FIntProperty* Prop = FindFProperty<FIntProperty>(AFGWireHologram::StaticClass(), TEXT("mCurrentConnection")))
	{
		return FMath::Clamp(Prop->GetPropertyValue_InContainer(this), 0, 1);
	}
	return GetConnection(0) ? 1 : 0;
}

UScriptNetConnector* AScriptNetCableHologram::FindBestConnector(AActor* Actor, const FVector& Near, const UFGCircuitConnectionComponent* Exclude) const
{
	if (!Actor) return nullptr;
	TInlineComponentArray<UScriptNetConnector*> Conns(Actor);
	UScriptNetConnector* Best = nullptr;
	double BestDist = TNumericLimits<double>::Max();
	for (UScriptNetConnector* C : Conns)
	{
		if (!C || C == Exclude || C->GetNumFreeConnections() <= 0) continue;
		const double D = FVector::DistSquared(C->GetComponentLocation(), Near);
		if (D < BestDist) { BestDist = D; Best = C; }
	}
	return Best;
}

bool AScriptNetCableHologram::TrySnapToActor(const FHitResult& hitResult)
{
	AActor* Hit = hitResult.GetActor();
	const int32 Index = GetCurrentConnectionIndex();
	const UFGCircuitConnectionComponent* Other = GetConnection(1 - Index);

	UScriptNetConnector* Conn = FindBestConnector(Hit, hitResult.ImpactPoint, Other);
	if (!Conn)
	{
		// Nur Netzwerkbuchsen sind erlaubt
		SetConnection(Index, nullptr);
		return false;
	}

	ForceNetworkCircuitType();
	SetConnection(Index, Conn);
	SetActorLocation(Conn->GetComponentLocation());
	return true;
}

// =========================================================== Adapter

bool AScriptNetAdapterHologram::IsValidHitResult(const FHitResult& hitResult) const
{
	if (AScriptNetAdapter::IsBindable(Cast<AFGBuildable>(hitResult.GetActor())))
	{
		return true;
	}
	return Super::IsValidHitResult(hitResult);
}

bool AScriptNetAdapterHologram::TrySnapToActor(const FHitResult& hitResult)
{
	// An Maschinen nie an deren Andockpunkte schnappen, sondern frei ankleben
	if (AScriptNetAdapter::IsBindable(Cast<AFGBuildable>(hitResult.GetActor())))
	{
		return false;
	}
	return Super::TrySnapToActor(hitResult);
}

namespace
{
	struct FSNBuildingInfo
	{
		const TCHAR* Cls;
		FBox Box;
		TArray<FVector> Keep;
	};

	/** Masse + Sperrpunkte aller Fabrikgebaeude (aus dem Spiel ausgelesen) */
	const FSNBuildingInfo* FindBuildingInfo(const UClass* Cls)
	{
		static const TArray<FSNBuildingInfo> Table = {
#include "ScriptNetBuildingData.inl"
		};
		static TMap<FName, int32> Index;
		if (Index.Num() == 0) for (int32 i = 0; i < Table.Num(); ++i) Index.Add(FName(Table[i].Cls), i);
		for (const UClass* C = Cls; C; C = C->GetSuperClass())
		{
			if (const int32* I = Index.Find(C->GetFName())) return &Table[*I];
		}
		return nullptr;
	}

	const float AdapterHeights[] = { 50.f, 100.f, 150.f, 200.f };
}

void AScriptNetAdapterHologram::ScrollRotate(int32 delta, int32 step)
{
	if (AttachTarget && delta != 0)
	{
		const int32 N = (int32)UE_ARRAY_COUNT(AdapterHeights);
		HeightIndex = (HeightIndex + (delta > 0 ? 1 : -1) + N) % N;
		return;
	}
	Super::ScrollRotate(delta, step);
}

void AScriptNetAdapterHologram::SetHologramLocationAndRotation(const FHitResult& hitResult)
{
	AFGBuildable* Target = Cast<AFGBuildable>(hitResult.GetActor());
	if (!AScriptNetAdapter::IsBindable(Target))
	{
		AttachTarget = nullptr;
		bSpotTaken = false;
		Super::SetHologramLocationAndRotation(hitResult);
		return;
	}
	AttachTarget = Target;

	const FTransform T = Target->GetActorTransform();
	const FSNBuildingInfo* Info = FindBuildingInfo(Target->GetClass());
	const FBox Box = Info ? Info->Box : Target->CalculateComponentsBoundingBoxInLocalSpace(false);
	const FVector C = Box.GetCenter();
	const FVector Lp = T.InverseTransformPosition(hitResult.ImpactPoint);
	const FVector LocalN = T.InverseTransformVectorNoScale(hitResult.ImpactNormal.GetSafeNormal());

	FVector Surface = hitResult.ImpactPoint;
	FVector Out = hitResult.ImpactNormal.GetSafeNormal();
	bool bTop = LocalN.Z > 0.7f;
	bool bFound = false;
	bool bStanding = false;
	// Schild / Anzeigetafel des Spiels: Adapter haengt mittig direkt unter der Tafel, Rueckseite buendig mit ihr
	const bool bSign = Target->IsA<AFGBuildableWidgetSign>();

	if (bSign)
	{
		Out = T.TransformVectorNoScale(FVector::YAxisVector).GetSafeNormal();
		bTop = false;
	}
	else if (bTop)
	{
		// oben mittig
		const FVector P = T.TransformPosition(FVector(C.X, C.Y, Box.Max.Z));
		FHitResult H;
		if (ScriptNetNetwork::TraceOwnerSurface(Target, Box, P + FVector(0, 0, 300.f), P - FVector(0, 0, 600.f), H, this))
		{
			Surface = H.ImpactPoint;
			bFound = true;
		}
		Out = FVector::UpVector;
	}
	else
	{
		// Seite waehlen: die Kastenseite, die dem Zielpunkt am naechsten liegt
		const float D[4] = { FMath::Abs(Box.Max.X - Lp.X), FMath::Abs(Lp.X - Box.Min.X), FMath::Abs(Box.Max.Y - Lp.Y), FMath::Abs(Lp.Y - Box.Min.Y) };
		int32 F = 0;
		for (int32 i = 1; i < 4; ++i) if (D[i] < D[F]) F = i;
		const bool bX = F < 2;
		const FVector LocalOut = bX ? FVector(F == 0 ? 1.f : -1.f, 0.f, 0.f) : FVector(0.f, F == 2 ? 1.f : -1.f, 0.f);
		const float FaceV = F == 0 ? Box.Max.X : F == 1 ? Box.Min.X : F == 2 ? Box.Max.Y : Box.Min.Y;
		const float Lo = bX ? Box.Min.Y : Box.Min.X, Hi = bX ? Box.Max.Y : Box.Max.X;
		const float Depth = bX ? Box.GetSize().X : Box.GetSize().Y;
		const float Along = bX ? Lp.Y : Lp.X;
		const float Z = FMath::Min(Box.Min.Z + AdapterHeights[HeightIndex], Box.Max.Z - 25.f);
		const FVector OutW = T.TransformVectorNoScale(LocalOut).GetSafeNormal();

		// Rasterpunkte alle 50 cm entlang der Seite, nach Abstand zum Zielpunkt sortiert
		TArray<float> Cand;
		for (float c = FMath::GridSnap(Lo, 50.f); c <= Hi; c += 50.f)
		{
			if (c > Lo + 35.f && c < Hi - 35.f) Cand.Add(c);
		}
		Cand.Sort([Along](float A, float B) { return FMath::Abs(A - Along) < FMath::Abs(B - Along); });

		int32 Tries = 0;
		bool bHaveFree = false;
		float FirstFree = Along;
		for (float c : Cand)
		{
			if (++Tries > 14) break;
			// Sperrpunkte: Band-/Rohr-/Stromanschluesse, Leitern, Lampen
			bool bBlocked = false;
			if (Info)
			{
				for (const FVector& K : Info->Keep)
				{
					const float KA = bX ? K.Y : K.X, KF = bX ? K.X : K.Y;
					if (FMath::Abs(KF - FaceV) < 160.f && FMath::Abs(KA - c) < 70.f && FMath::Abs(K.Z - Z) < 90.f) { bBlocked = true; break; }
				}
			}
			if (bBlocked) continue;
			if (!bHaveFree) { bHaveFree = true; FirstFree = c; }
			const FVector LP = bX ? FVector(FaceV, c, Z) : FVector(c, FaceV, Z);
			const FVector P = T.TransformPosition(LP);
			FHitResult H;
			// nur gerade, senkrechte Flaechen (bis ca. 15 Grad), hoechstens 1 m tief im Kasten
			if (ScriptNetNetwork::TraceOwnerSurface(Target, Box, P + OutW * 120.f, P - OutW * 100.f, H, this)
				&& FVector::DotProduct(H.ImpactNormal, OutW) > 0.96f)
			{
				Surface = H.ImpactPoint;
				Surface.Z = P.Z;
				Out = OutW;
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			// Keine gerade Wand (Miner, Pumpen, ...): als Standgeraet auf den Boden an die Gebaeudekante
			const float c = bHaveFree ? FirstFree : FMath::Clamp(FMath::GridSnap(Along, 50.f), Lo + 40.f, Hi - 40.f);
			const FVector LP = bX ? FVector(FaceV, c, Box.Min.Z) : FVector(c, FaceV, Box.Min.Z);
			Surface = T.TransformPosition(LP);
			Out = OutW;
			bStanding = true;
		}
	}

	FRotator Rot;
	FVector Loc;
	if (bTop)
	{
		// oben: aufrecht, Buchse zeigt nach oben, Anzeige in Richtung der Maschinen-Vorderseite
		Rot = FRotationMatrix::MakeFromXZ(Target->GetActorForwardVector(), FVector::UpVector).Rotator();
		Loc = Surface;
	}
	else
	{
		// Seite: Rueckseite buendig an der Wand, Mitte auf Andockhoehe
		Rot = FRotationMatrix::MakeFromXZ(Out, FVector::UpVector).Rotator();
		Loc = bStanding ? Surface + Out * 18.2f : Surface + Out * 18.2f - FVector(0.f, 0.f, 13.3f);
		if (bSign) Loc = T.TransformPosition(FVector(C.X, Box.Min.Y + 17.7f, Box.Min.Z - 29.f));
	}
	SetActorLocationAndRotation(Loc, Rot);

	// Andockpunkt schon belegt?
	bSpotTaken = false;
	for (TActorIterator<AScriptNetAdapter> It(GetWorld()); It; ++It)
	{
		if (It->GetTarget() == Target && FVector::DistSquared(It->GetActorLocation(), Loc) < FMath::Square(20.f))
		{
			bSpotTaken = true;
			break;
		}
	}
}

void AScriptNetAdapterHologram::CheckValidPlacement()
{
	if (AttachTarget)
	{
		// Direkt an einer Maschine: kein Boden und kein Freiraum noetig, nur der Andockpunkt muss frei sein
		if (bSpotTaken) AddConstructDisqualifier(UFGCDInvalidPlacement::StaticClass());
		return;
	}
	Super::CheckValidPlacement();
}

void AScriptNetAdapterHologram::ConfigureActor(AFGBuildable* inBuildable) const
{
	Super::ConfigureActor(inBuildable);
	if (AScriptNetAdapter* Adapter = Cast<AScriptNetAdapter>(inBuildable))
	{
		Adapter->SetTarget(AttachTarget);
	}
}

// =========================================================== Pult-Bauteil

AScriptNetConsole* AScriptNetModuleHologram::ConsoleFromHit(const FHitResult& hitResult)
{
	AActor* A = hitResult.GetActor();
	if (AScriptNetConsole* C = Cast<AScriptNetConsole>(A)) return C;
	if (AScriptNetModule* M = Cast<AScriptNetModule>(A)) return M->GetConsole();
	return nullptr;
}

bool AScriptNetModuleHologram::IsValidHitResult(const FHitResult& hitResult) const
{
	return ConsoleFromHit(hitResult) != nullptr || Super::IsValidHitResult(hitResult);
}

bool AScriptNetModuleHologram::TrySnapToActor(const FHitResult& hitResult)
{
	return false;
}

void AScriptNetModuleHologram::SetHologramLocationAndRotation(const FHitResult& hitResult)
{
	AScriptNetConsole* C = ConsoleFromHit(hitResult);
	FTransform T;
	if (C && C->ProjectToFace(hitResult.ImpactPoint, 6.f, 2.5f, T))
	{
		TargetConsole = C;
		SetActorTransform(T);
		return;
	}
	TargetConsole = nullptr;
	Super::SetHologramLocationAndRotation(hitResult);
}

void AScriptNetModuleHologram::CheckValidPlacement()
{
	if (TargetConsole)
	{
		return; // auf der Pultflaeche immer erlaubt
	}
	AddConstructDisqualifier(UFGCDMustSnap::StaticClass());
}

void AScriptNetModuleHologram::ConfigureActor(AFGBuildable* inBuildable) const
{
	Super::ConfigureActor(inBuildable);
	if (AScriptNetModule* M = Cast<AScriptNetModule>(inBuildable))
	{
		M->SetConsole(TargetConsole);
	}
}

// =========================================================== Netzwerk-Wandhalter

bool AScriptNetWallMountHologram::IsValidHitResult(const FHitResult& hitResult) const
{
	return Cast<AFGBuildable>(hitResult.GetActor()) != nullptr || Super::IsValidHitResult(hitResult);
}

bool AScriptNetWallMountHologram::TrySnapToActor(const FHitResult& hitResult)
{
	return false;
}

void AScriptNetWallMountHologram::SetHologramLocationAndRotation(const FHitResult& hitResult)
{
	AFGBuildable* Surface = Cast<AFGBuildable>(hitResult.GetActor());
	if (!Surface)
	{
		bOnSurface = false;
		Super::SetHologramLocationAndRotation(hitResult);
		return;
	}
	bOnSurface = true;

	const FTransform T = Surface->GetActorTransform();
	const FVector N = hitResult.ImpactNormal.GetSafeNormal();
	const FVector LN = T.InverseTransformVectorNoScale(N);

	// Raster 25 cm in der Flaeche (bezogen auf das Gebaeude), Tiefe bleibt auf der Oberflaeche
	FVector L = T.InverseTransformPosition(hitResult.ImpactPoint);
	const FVector A(FMath::Abs(LN.X), FMath::Abs(LN.Y), FMath::Abs(LN.Z));
	if (A.X >= A.Y && A.X >= A.Z)      { L.Y = FMath::GridSnap(L.Y, 25.f); L.Z = FMath::GridSnap(L.Z, 25.f); }
	else if (A.Y >= A.X && A.Y >= A.Z) { L.X = FMath::GridSnap(L.X, 25.f); L.Z = FMath::GridSnap(L.Z, 25.f); }
	else                               { L.X = FMath::GridSnap(L.X, 25.f); L.Y = FMath::GridSnap(L.Y, 25.f); }
	FVector P = T.TransformPosition(L);

	// Nach dem Einrasten die echte Oberflaeche an der neuen Stelle suchen (buendig)
	FHitResult H;
	FCollisionQueryParams Params(TEXT("SNWallMount"), true);
	if (Surface->ActorLineTraceSingle(H, P + N * 30.f, P - N * 30.f, ECC_Visibility, Params))
	{
		P = H.ImpactPoint;
	}

	// Ausrichtung: lokal +X = von der Flaeche weg. Wand: aufrecht. Decke/Boden: entlang des Gebaeudes.
	FRotator Rot;
	if (FMath::Abs(N.Z) < 0.7f)
	{
		FVector Out = N;
		Out.Z = 0.f;
		Out.Normalize();
		Rot = FRotationMatrix::MakeFromXZ(Out, FVector::UpVector).Rotator();
	}
	else
	{
		Rot = FRotationMatrix::MakeFromXZ(N, Surface->GetActorForwardVector()).Rotator();
	}
	SetActorLocationAndRotation(P, Rot);
}

void AScriptNetWallMountHologram::CheckValidPlacement()
{
	// An einer Flaeche: kein Boden und kein Freiraum noetig
	if (bOnSurface) return;
	Super::CheckValidPlacement();
}
