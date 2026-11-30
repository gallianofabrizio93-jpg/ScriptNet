#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "ScriptNetSlotBuilding.generated.h"

class UFGItemDescriptor;
class UFGInventoryComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class UScriptNetConnector;

/**
 * Gebaeude mit Steckplaetzen, in die der Spieler Bauteile (Items) selbst einsetzt.
 * Basis fuer das Hardware-Gehaeuse (CPU/RAM/GPU/SSD) und das modulare Schaltpult
 * (Knopf/Schalter/Regler/Bildschirm/Lampe).
 *
 * Eingesetzte Teile werden als eigene Modelle am Gebaeude angezeigt und beim
 * Abreissen zurueckerstattet.
 */
UCLASS(Abstract, Blueprintable)
class SCRIPTNET_API AScriptNetSlotBuilding : public AFGBuildable
{
	GENERATED_BODY()

public:
	AScriptNetSlotBuilding(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void GetDismantleRefund_Implementation(TArray<FInventoryStack>& out_refund, bool noBuildCostEnabled) const override;

	// ---------- Steckplaetze ----------
	int32 GetNumSlots() const { return NumSlots; }
	int32 GetNumTypes() const { return TypeKeys.Num(); }
	/** -1 = leer, sonst Index in TypeKeys/AcceptedItems */
	int32 GetSlotType(int32 Slot) const;
	FString GetTypeKey(int32 Type) const { return TypeKeys.IsValidIndex(Type) ? TypeKeys[Type] : FString(); }
	FString GetTypeName(int32 Type) const { return TypeNames.IsValidIndex(Type) ? TypeNames[Type] : FString(); }
	int32 FindTypeByKey(const FString& Key) const;
	TSubclassOf<UFGItemDescriptor> GetTypeItem(int32 Type) const;
	int32 CountType(const FString& Key) const;

	bool InsertFromInventory(int32 Slot, int32 Type, UFGInventoryComponent* Inventory, FString& OutError);
	bool RemoveToInventory(int32 Slot, UFGInventoryComponent* Inventory, FString& OutError);

	// ---------- Zustand je Platz (fuer Module) ----------
	FString GetSlotText(int32 Slot) const { return SlotTexts.IsValidIndex(Slot) ? SlotTexts[Slot] : FString(); }
	void SetSlotText(int32 Slot, const FString& Text);
	float GetSlotValue(int32 Slot) const { return SlotValues.IsValidIndex(Slot) ? SlotValues[Slot] : 0.f; }
	void SetSlotValue(int32 Slot, float Value);
	FLinearColor GetSlotColor(int32 Slot) const { return SlotColors.IsValidIndex(Slot) ? SlotColors[Slot] : FLinearColor::White; }
	void SetSlotColor(int32 Slot, const FLinearColor& Color);
	void AddPress(int32 Slot);
	int32 ConsumePresses(int32 Slot);

	/** Vom Spieler im Fenster ausgeloest (fuer automatische Verknuepfungen am Pult) */
	virtual void OnUserPress(int32 Slot) {}
	virtual void OnUserValue(int32 Slot) {}

	/** Wird hochgezaehlt, wenn sich Belegung oder Anzeige aendert (fuer die UI) */
	int32 GetStateVersion() const { return StateVersion; }

	/** Modelle je Typ (gleiche Reihenfolge wie TypeKeys). Im Editor gesetzt. */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	TArray<TObjectPtr<UStaticMesh>> ModuleMeshes;

	/** Items je Typ (gleiche Reihenfolge wie TypeKeys). Im Editor gesetzt. */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	TArray<TSubclassOf<UFGItemDescriptor>> AcceptedItems;

protected:
	/** Netzwerkanschluss (Netzwerkkabel) */
	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;

	/** Lage eines Moduls relativ zum Gebaeude */
	virtual FTransform GetSlotTransform(int32 Slot) const { return FTransform::Identity; }
	/** Lage der Beschriftung/des Bildschirmtextes relativ zum Gebaeude */
	virtual FTransform GetTextTransform(int32 Slot, bool bIsScreen) const { return FTransform::Identity; }
	/** Zusaetzliche Drehung je nach Wert (Regler, Schalter) */
	virtual FQuat GetValueRotation(int32 Slot) const { return FQuat::Identity; }
	virtual bool IsScreenType(int32 Type) const { return false; }
	virtual bool IsLampType(int32 Type) const { return false; }
	virtual float GetTextSize(bool bIsScreen) const { return bIsScreen ? 3.5f : 2.5f; }

	void EnsureArrays();
	void RefreshSlotVisual(int32 Slot);
	void RefreshAllVisuals();
	void BumpVersion() { ++StateVersion; }

	int32 NumSlots = 0;
	TArray<FString> TypeKeys;
	TArray<FString> TypeNames;

	UPROPERTY(SaveGame)
	TArray<int32> SlotTypes;

	UPROPERTY(SaveGame)
	TArray<FString> SlotTexts;

	UPROPERTY(SaveGame)
	TArray<float> SlotValues;

	UPROPERTY(SaveGame)
	TArray<FLinearColor> SlotColors;

	TArray<int32> SlotPresses;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> SlotMeshComps;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextRenderComponent>> SlotTextComps;

	int32 StateVersion = 0;
};
