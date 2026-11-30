#include "ScriptNetCableColor.h"

#include "Buildables/FGBuildableWire.h"
#include "FGCircuitConnectionComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const FName StraightTag(TEXT("SNStraightCable"));
	/** Laenge des geraden Kabelmodells (cm, entlang X) */
	const float StraightMeshLength = 100.f;
}

bool UScriptNetCableColor::ShouldCreateSubsystem(UObject* Outer) const
{
	// nur in Spielwelten, nicht im Editor-Vorschaufenster
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

void UScriptNetCableColor::Tick(float DeltaTime)
{
	Accum += DeltaTime;
	if (Accum < 0.5f) return;
	Accum = 0.f;

	if (!bTriedLoad)
	{
		bTriedLoad = true;
		StraightMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/ScriptNet/Meshes/SM_SN_CableStraight.SM_SN_CableStraight"));
		CableMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/ScriptNet/Materials/MI_SN_CableRB.MI_SN_CableRB"));
		UE_LOG(LogTemp, Display, TEXT("[ScriptNet] Kabel: gerades Modell %s"), StraightMesh ? TEXT("geladen") : TEXT("FEHLT"));
	}

	for (TActorIterator<AFGBuildableWire> It(GetWorld()); It; ++It)
	{
		AFGBuildableWire* Wire = *It;
		if (!Wire || !Wire->GetClass()->GetName().Contains(TEXT("SN_Cable"))) continue;

		const TArray<FWireInstance>& Instances = Wire->GetWireInstances();

		if (!StraightMesh)
		{
			// Notloesung ohne eigenes Modell: Spiel-Kabel nur einfaerben
			if (CableMaterial)
			{
				for (const FWireInstance& W : Instances)
				{
					if (W.WireMesh && W.WireMesh->GetMaterial(0) != CableMaterial) W.WireMesh->SetMaterial(0, CableMaterial);
				}
			}
			continue;
		}

		// vorhandene gerade Kabelstuecke dieses Kabels
		TArray<UStaticMeshComponent*> Straight;
		{
			TInlineComponentArray<UStaticMeshComponent*> All(Wire);
			for (UStaticMeshComponent* C : All)
			{
				if (C && C->ComponentHasTag(StraightTag)) Straight.Add(C);
			}
		}
		if (Straight.Num() != Instances.Num())
		{
			for (UStaticMeshComponent* C : Straight) C->DestroyComponent();
			Straight.Reset();
			for (int32 i = 0; i < Instances.Num(); ++i)
			{
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Wire);
				C->ComponentTags.Add(StraightTag);
				C->SetMobility(EComponentMobility::Movable);
				C->SetStaticMesh(StraightMesh);
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->SetCastShadow(false);
				C->SetupAttachment(Wire->GetRootComponent());
				C->RegisterComponent();
				Straight.Add(C);
			}
		}

		// Endpunkte: bei einem einfachen Kabel direkt die Buchsen (auch wenn sie sich verschoben haben)
		const UFGCircuitConnectionComponent* A = Wire->GetConnection(0);
		const UFGCircuitConnectionComponent* B = Wire->GetConnection(1);
		const bool bUseConnections = Instances.Num() == 1 && A && B;

		for (int32 i = 0; i < Instances.Num(); ++i)
		{
			const FWireInstance& W = Instances[i];
			if (W.WireMesh && W.WireMesh->IsVisible()) W.WireMesh->SetVisibility(false);

			const FVector P0 = bUseConnections ? A->GetComponentLocation() : W.Locations[0];
			const FVector P1 = bUseConnections ? B->GetComponentLocation() : W.Locations[1];
			const FVector D = P1 - P0;
			const float Len = D.Size();
			if (Len < 1.f) continue;
			const FVector Scale(Len / StraightMeshLength, 1.f, 1.f);
			UStaticMeshComponent* C = Straight[i];
			if (!C->GetComponentLocation().Equals(P0, 0.5f) || !C->GetComponentScale().Equals(Scale, 0.005f)
				|| FVector::DotProduct(C->GetForwardVector(), D / Len) < 0.9999f)
			{
				C->SetWorldLocationAndRotation(P0, FRotationMatrix::MakeFromX(D).ToQuat());
				C->SetWorldScale3D(Scale);
			}
		}
	}
}
