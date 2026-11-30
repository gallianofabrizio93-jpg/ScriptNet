#pragma once

#include "CoreMinimal.h"
#include "Hologram/FGWireHologram.h"
#include "Hologram/FGBuildableHologram.h"
#include "ScriptNetHolograms.generated.h"

class UScriptNetConnector;

/**
 * Platzierung des Netzwerkkabels: rastet nur an ScriptNet-Netzwerkbuchsen ein
 * (Computer, Gehaeuse, Pulte, Adapter, Verteiler) - nie an Stromanschluessen.
 */
UCLASS()
class SCRIPTNET_API AScriptNetCableHologram : public AFGWireHologram
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual bool TrySnapToActor(const FHitResult& hitResult) override;

protected:
	UScriptNetConnector* FindBestConnector(AActor* Actor, const FVector& Near, const UFGCircuitConnectionComponent* Exclude) const;
	int32 GetCurrentConnectionIndex() const;
	void ForceNetworkCircuitType();
};

/**
 * Platzierung des Netzwerk-Adapters: wird direkt an eine Maschine geklebt
 * (Seite oder Oberseite) und koppelt sich an genau diese Maschine.
 * Auf dem Boden/Fundament verhaelt er sich wie ein normales Gebaeude.
 */
UCLASS()
class SCRIPTNET_API AScriptNetAdapterHologram : public AFGBuildableHologram
{
	GENERATED_BODY()

public:
	virtual bool IsValidHitResult(const FHitResult& hitResult) const override;
	virtual bool TrySnapToActor(const FHitResult& hitResult) override;
	virtual void SetHologramLocationAndRotation(const FHitResult& hitResult) override;
	virtual void ConfigureActor(class AFGBuildable* inBuildable) const override;
	/** Mausrad: Hoehe des Andockpunkts wechseln (0,5 / 1 / 1,5 / 2 m) */
	virtual void ScrollRotate(int32 delta, int32 step) override;

protected:
	virtual void CheckValidPlacement() override;

	/** gewaehlte Andockhoehe (Index in die Hoehenliste) */
	int32 HeightIndex = 1;

	/** Maschine, an der der Adapter gerade klebt (oder null) */
	UPROPERTY(Transient)
	TObjectPtr<class AFGBuildable> AttachTarget;

	/** Andockpunkt ist schon von einem anderen Adapter belegt */
	bool bSpotTaken = false;
};

/**
 * Platzierung eines Pult-Bauteils: klebt frei auf der Bedienflaeche eines Pult-Segments
 * (Raster 2,5 cm). Ausserhalb eines Pults nicht baubar.
 */
UCLASS()
class SCRIPTNET_API AScriptNetModuleHologram : public AFGBuildableHologram
{
	GENERATED_BODY()

public:
	virtual bool IsValidHitResult(const FHitResult& hitResult) const override;
	virtual bool TrySnapToActor(const FHitResult& hitResult) override;
	virtual void SetHologramLocationAndRotation(const FHitResult& hitResult) override;
	virtual void ConfigureActor(class AFGBuildable* inBuildable) const override;

protected:
	virtual void CheckValidPlacement() override;

	static class AScriptNetConsole* ConsoleFromHit(const FHitResult& hitResult);

	UPROPERTY(Transient)
	TObjectPtr<class AScriptNetConsole> TargetConsole;
};

/**
 * Netzwerk-Wandhalter: klebt an Waenden, Decken, Fundamenten, Traegern und Saeulen,
 * richtet sich zur Flaeche aus (Buchse zeigt weg von der Flaeche) und rastet im 25-cm-Raster ein.
 */
UCLASS()
class SCRIPTNET_API AScriptNetWallMountHologram : public AFGBuildableHologram
{
	GENERATED_BODY()

public:
	virtual bool IsValidHitResult(const FHitResult& hitResult) const override;
	virtual bool TrySnapToActor(const FHitResult& hitResult) override;
	virtual void SetHologramLocationAndRotation(const FHitResult& hitResult) override;

protected:
	virtual void CheckValidPlacement() override;

	bool bOnSurface = false;
};
