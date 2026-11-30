#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "ScriptNetSignal.generated.h"

class UScriptNetConnector;

/**
 * Signalmast: Mast mit farbiger Leuchte fuer die Fabrikhalle. Farbe und Blinken werden per Skript gesetzt
 * (signal:setColor("rot"), signal:setBlink(true)). Mit E von Hand durchschalten.
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetSignal : public AFGBuildable
{
	GENERATED_BODY()

public:
	AScriptNetSignal(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsUseable_Implementation() const override { return true; }
	virtual void OnUse_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual FText GetLookAtDecription_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) const override;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocation = FVector(-15.f, 0.f, 10.f);

	/** Mitte der Leuchte (fuer den Lichtschein) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector LampLocation = FVector(0.f, 0.f, 196.f);

	void SetSignalColor(const FLinearColor& InColor);
	FLinearColor GetSignalColor() const { return Color; }
	void SetBlink(bool bInBlink);
	bool IsBlinking() const { return bBlink; }

protected:
	UPROPERTY(SaveGame)
	FLinearColor Color = FLinearColor(0.f, 0.f, 0.f);

	UPROPERTY(SaveGame)
	bool bBlink = false;

	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;

	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<class UPointLightComponent> Light;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> LampMID;

	float BlinkAccum = 0.f;
	bool bBlinkOn = true;
	void Refresh();
};
