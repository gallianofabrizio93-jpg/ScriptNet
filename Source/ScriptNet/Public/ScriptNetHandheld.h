#pragma once

#include "CoreMinimal.h"
#include "Equipment/FGEquipment.h"
#include "ScriptNetHandheld.generated.h"

class UScriptNetTextGrid;

/**
 * Handcomputer (Tablet) fuer den Handplatz. Zeigt auf seinem Bildschirm, worauf der Spieler zielt:
 * Name, Adapter-Nummer, Netzwerk und Zustand des Geraets bzw. der Maschine.
 */
UCLASS()
class SCRIPTNET_API AScriptNetHandheld : public AFGEquipment
{
	GENERATED_BODY()

public:
	AScriptNetHandheld();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Alle Computer, in deren Netzwerk dieses Geraet bzw. der Adapter dieser Maschine haengt */
	static void FindComputers(AActor* Subject, TArray<class AScriptNetComputer*>& Out);

	/** Mitte der Bildflaeche im Modell (cm), Bild zeigt nach lokal +Z */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ScreenCenter = FVector(0.f, 0.f, 1.75f);

	/** Breite und Hoehe der Bildflaeche (cm) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector2D ScreenSize = FVector2D(23.f, 14.4f);

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 ScreenCols = 36;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 ScreenRows = 12;

	/** Lage des Modells in der Hand: Drehung (Roll, Pitch, Yaw in Grad), Versatz (cm) und Groesse */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FRotator MeshRotation = FRotator(0.f, -90.f, -72.f);   // Pitch, Yaw, Roll - im Spiel eingestellt

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector MeshOffset = FVector(-0.7f, -1.5f, 0.f);

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float MeshScale = 0.6f;

	/** Reichweite beim Zielen (cm) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float Range = 5000.f;

protected:
	/** Linksklick: Namensfenster fuer das anvisierte Geraet oeffnen */
	virtual void HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction action, EDefaultEquipmentActionEvent actionEvent) override;

	UPROPERTY(Transient)
	TObjectPtr<UScriptNetTextGrid> Grid;

	float Accum = 10.f;

	/** Lage aus <Saved>/ScriptNet/handheld.txt lesen (roll pitch yaw x y z groesse) - zum Einstellen ohne Neupacken */
	void ApplyPose();
	FDateTime PoseStamp = FDateTime(0);
	bool bPoseApplied = false;
	float PoseAccum = 10.f;

	void EnsureGrid();
	void Refresh();
	/** Gebaeude, auf das der Spieler zielt (oder nullptr) */
	class AFGBuildable* FindAimed(float& OutDistance) const;
	/** Maschine bzw. Geraet, um das es geht (bei einem Adapter: sein Ziel) */
	static AActor* SubjectOf(class AFGBuildable* Aim, class AScriptNetAdapter*& OutAdapter);
};
