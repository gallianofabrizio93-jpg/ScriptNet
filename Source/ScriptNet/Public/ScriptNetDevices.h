#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildableMergerPriority.h"
#include "ScriptNetDevices.generated.h"

class UScriptNetConnector;
class UAudioComponent;

/** Einfache Toene (Piepser) ohne Sounddateien: die Welle wird beim Abspielen berechnet. */
namespace ScriptNetSound
{
	/** Spielt einen Ton an der Stelle des Geraets. Comp wird beim ersten Mal angelegt. */
	SCRIPTNET_API void Beep(AActor* Owner, TObjectPtr<UAudioComponent>& Comp, float Hz, float Seconds, float Volume);
}

/**
 * Sammler: Prioritaets-Merger des Spiels mit Netzwerkbuchse.
 * Das Skript legt je Eingang eine Prioritaet fest (1 = zuerst). Eingaenge in Flussrichtung gesehen: links, mitte, rechts.
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetMerger : public AFGBuildableMergerPriority
{
	GENERATED_BODY()

public:
	AScriptNetMerger();
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocation = FVector(0.f, 0.f, 52.f);

	/** Eingang nach Seite: 0 = mitte (gegenueber vom Ausgang), 1 = rechts, 2 = links. -1 wenn es ihn nicht gibt. */
	int32 FindInputIndex(int32 Side) const;

protected:
	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;
};

/**
 * Router: zwei Buchsen (A und B). Die Netzwerke auf beiden Seiten bleiben getrennt,
 * nur Nachrichten (net.send) gehen durch - alle oder nur die erlaubten Kanaele.
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetRouter : public AFGBuildable
{
	GENERATED_BODY()

public:
	AScriptNetRouter();
	virtual void BeginPlay() override;
	virtual FText GetLookAtDecription_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) const override;
	virtual bool IsUseable_Implementation() const override { return true; }

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocation = FVector(-14.f, -10.f, 10.f);

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocationB = FVector(-14.f, 10.f, 10.f);

	/** leer = alle Kanaele */
	bool Allows(const FString& Channel) const;
	void SetChannels(const TArray<FString>& In) { Channels = In; }
	const TArray<FString>& GetChannels() const { return Channels; }

protected:
	UPROPERTY(SaveGame)
	TArray<FString> Channels;

	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;

	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> ConnectorB;
};

/** Lautsprecher: Piepton und Daueralarm per Skript. Mit E: Testton. */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetSpeaker : public AFGBuildable
{
	GENERATED_BODY()

public:
	AScriptNetSpeaker();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsUseable_Implementation() const override { return true; }
	virtual void OnUse_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual FText GetLookAtDecription_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) const override;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocation = FVector(-12.f, 0.f, 10.f);

	void Beep(float Hz, float Seconds, float Volume);
	void SetAlarm(bool bOn) { bAlarm = bOn; AlarmAccum = 10.f; }
	bool IsAlarm() const { return bAlarm; }

protected:
	UPROPERTY(SaveGame)
	bool bAlarm = false;

	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Audio;

	float AlarmAccum = 0.f;
	bool bAlarmHigh = false;
};
