#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ScriptNetCableColor.generated.h"

/**
 * Darstellung der ScriptNet-Netzwerkkabel: das durchhaengende Kabelmodell des Spiels wird ausgeblendet
 * und durch ein eigenes, gerades rot-schwarzes Kabel ersetzt, das exakt von Buchse zu Buchse laeuft.
 * Die Kabel-Logik (Verbindung, Abbauen, Kosten) bleibt die des Spiels.
 */
UCLASS()
class SCRIPTNET_API UScriptNetCableColor : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UScriptNetCableColor, STATGROUP_Tickables); }
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<class UStaticMesh> StraightMesh;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInterface> CableMaterial;

	float Accum = 1.f;
	bool bTriedLoad = false;
};
