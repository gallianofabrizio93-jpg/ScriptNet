#pragma once

#include "CoreMinimal.h"
#include "ScriptNetSlotBuilding.h"
#include "ScriptNetNetwork.h"
#include "ScriptNetRack.generated.h"

class AScriptNetAdapter;

/** Hardware-Gehaeuse (Server-Rack) mit 8 Einschueben fuer CPU, RAM, Grafikkarte und SSD.
 *  Ein Computer nutzt die Gehaeuse, die per Netzwerkkabel mit ihm verbunden sind. */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetRack : public AScriptNetSlotBuilding
{
	GENERATED_BODY()

public:
	AScriptNetRack(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual FTransform GetSlotTransform(int32 Slot) const override;
	virtual FTransform GetTextTransform(int32 Slot, bool bIsScreen) const override;
	virtual float GetTextSize(bool bIsScreen) const override { return 4.f; }
};

/**
 * Modulares Schaltpult (schraeg): 12 Plaetze (4 x 3) fuer Knopf, Schalter, Regler, Bildschirm und Lampe.
 *
 * Jeder Platz kann im Fenster ("Verbinden") mit einem Netzwerk-Adapter verknuepft werden.
 * Dann zeigt bzw. steuert er dessen Maschine automatisch, ganz ohne Skript.
 * Voraussetzung: Pult, Adapter und ein Computer haengen im selben Netzwerk.
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetPanel : public AScriptNetSlotBuilding
{
	GENERATED_BODY()

public:
	AScriptNetPanel(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual int32 GetCols() const { return 4; }
	virtual int32 GetRows() const { return 3; }

	// ---------- Verknuepfungen ----------
	AScriptNetAdapter* GetBinding(int32 Slot) const;
	int32 GetBindingMode(int32 Slot) const { return SlotModes.IsValidIndex(Slot) ? SlotModes[Slot] : 0; }
	void SetBinding(int32 Slot, AScriptNetAdapter* Adapter);
	void SetBindingMode(int32 Slot, int32 Mode);
	/** Anzeige-/Steuerarten fuer einen Bauteiltyp (z. B. "Temperatur", "Auslastung" ...) */
	static TArray<FString> GetModeNames(const FString& TypeKey);
	/** Adapter im Netzwerk dieses Pults (nach Nummer sortiert) */
	TArray<AScriptNetAdapter*> GetNetworkAdapters();
	bool HasComputerInNetwork();

	virtual void OnUserPress(int32 Slot) override;
	virtual void OnUserValue(int32 Slot) override;

protected:
	virtual float GetTiltDeg() const { return 35.f; }
	virtual FVector GetFaceCenter() const { return FVector(10.f, 0.f, 102.f); }
	virtual float GetColStep() const { return 37.5f; }
	virtual float GetRowStep() const { return 22.f; }

	virtual FTransform GetSlotTransform(int32 Slot) const override;
	virtual FTransform GetTextTransform(int32 Slot, bool bIsScreen) const override;
	virtual FQuat GetValueRotation(int32 Slot) const override;
	virtual bool IsScreenType(int32 Type) const override;
	virtual bool IsLampType(int32 Type) const override;
	virtual float GetTextSize(bool bIsScreen) const override { return bIsScreen ? 3.2f : 2.6f; }

	FVector SlotCenter(int32 Slot) const;
	FVector FaceNormal() const;
	FVector FaceUp() const;

	void RefreshNetwork(bool bForce);
	void UpdateBoundSlot(int32 Slot);
	class AFGBuildableFactory* GetBoundFactory(int32 Slot);

	UPROPERTY(SaveGame)
	TArray<TObjectPtr<AScriptNetAdapter>> SlotBindings;

	UPROPERTY(SaveGame)
	TArray<int32> SlotModes;

	FScriptNetNetworkView Net;
	float TickAccum = 0.f;
};

/** Wand-Schaltpult (hochkant): senkrechte Bedienflaeche mit 16 Plaetzen (4 x 4) */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetWallPanel : public AScriptNetPanel
{
	GENERATED_BODY()

public:
	AScriptNetWallPanel(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual int32 GetRows() const override { return 4; }

protected:
	virtual float GetTiltDeg() const override { return 90.f; }
	virtual FVector GetFaceCenter() const override { return FVector(20.f, 0.f, 112.f); }
	virtual float GetRowStep() const override { return 36.f; }
};
