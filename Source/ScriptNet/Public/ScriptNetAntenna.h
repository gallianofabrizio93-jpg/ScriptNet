#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "ScriptNetAntenna.generated.h"

class UScriptNetConnector;
class UTextRenderComponent;

/**
 * WLAN-Antenne: verbindet ScriptNet-Netzwerke ohne Kabel.
 * Alle Antennen mit demselben Kanal, die in Reichweite zueinander stehen,
 * bilden ein gemeinsames Netzwerk. Mit E den Kanal wechseln (1..8).
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetAntenna : public AFGBuildable
{
	GENERATED_BODY()

public:
	AScriptNetAntenna(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual bool IsUseable_Implementation() const override { return true; }
	virtual void OnUse_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual FText GetLookAtDecription_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) const override;

	/** Reichweite in Metern */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float RangeMeters = 1000.f;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocation = FVector(-16.4f, 0.f, 60.f);

	/** Lage der Kanalanzeige (lokal) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector LabelLocation = FVector(16.f, 0.f, 120.f);

	int32 GetChannel() const { return Channel; }
	void SetChannel(int32 InChannel);

	/** Alle Antennen, die mit dieser verbunden sind (gleicher Kanal, in Reichweite) */
	void GetLinkedAntennas(TArray<AScriptNetAntenna*>& Out) const;

protected:
	UPROPERTY(SaveGame)
	int32 Channel = 1;

	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;

	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UTextRenderComponent> ChannelText;

	void UpdateLabel();
};
