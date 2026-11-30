#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "ScriptNetScanner.generated.h"

class UScriptNetConnector;

/**
 * Fahrzeug-Scanner: meldet dem Netzwerk, wenn ein Fahrzeug (Lkw, Traktor, Zug, Drohne ...) in seinen
 * Bereich kommt oder ihn verlaesst. Ereignis "fahrzeug": wert 1 = angekommen, 0 = weg, zusatz = Fahrzeugname.
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetScanner : public AFGBuildable
{
	GENERATED_BODY()

public:
	AScriptNetScanner(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual bool IsUseable_Implementation() const override { return true; }
	virtual FText GetLookAtDecription_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) const override;

	/** Reichweite in cm */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float Range = 1000.f;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocation = FVector(-25.f, 0.f, 10.f);

	TArray<FString> GetVehicleNames() const;
	static FString VehicleName(const AActor* Vehicle);

protected:
	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;

	TArray<TWeakObjectPtr<AActor>> Inside;
	FTimerHandle ScanTimer;
	void Scan();
};
