#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableSplitterSmart.h"
#include "ScriptNetSplitter.generated.h"

class UScriptNetConnector;

/**
 * ScriptNet-Weiche: der programmierbare Splitter des Spiels mit eigener Netzwerkbuchse.
 * Die Ware bewegt weiterhin das Spiel; das Skript legt nur fest, welche Ware an welchem Ausgang hinaus darf,
 * und kann mitzaehlen, was durchgelaufen ist.
 * Ausgaenge (von der Eingangsseite aus gesehen): 0 = Mitte (geradeaus), 1 = rechts, 2 = links.
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetSplitter : public AFGBuildableSplitterSmart
{
	GENERATED_BODY()

public:
	AScriptNetSplitter();

	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocation = FVector(0.f, 0.f, 52.f);

	/** Legt fest, welche Waren an einem Ausgang hinaus duerfen (leere Liste = nichts) */
	void SetOutputItems(int32 Output, const TArray<TSubclassOf<UFGItemDescriptor>>& Items);
	void GetOutputItems(int32 Output, TArray<TSubclassOf<UFGItemDescriptor>>& Out) const;

	/** Durchgelaufene Stueckzahl einer Ware (Item = nullptr: alle zusammen) */
	int32 GetPassed(TSubclassOf<UFGItemDescriptor> Item) const;
	void GetPassedAll(TMap<TSubclassOf<UFGItemDescriptor>, int32>& Out) const;
	void ResetPassed();

protected:
	virtual bool Factory_GrabOutput_Implementation(class UFGFactoryConnectionComponent* connection, FInventoryItem& out_item, float& out_OffsetBeyond, TSubclassOf<UFGItemDescriptor> type) override;

	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;

	/** Zaehler je Ware. Wird im Fabrik-Takt (anderer Thread) erhoeht, deshalb mit Sperre. */
	UPROPERTY(SaveGame)
	TMap<TSubclassOf<UFGItemDescriptor>, int32> Passed;

	mutable FCriticalSection PassedLock;
};
