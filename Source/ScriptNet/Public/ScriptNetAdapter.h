#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "ScriptNetAdapter.generated.h"

class UScriptNetConnector;
class UTextRenderComponent;
class AFGBuildableFactory;

/**
 * Netzwerk-Adapter: wird direkt neben ein Gebaeude gestellt (max. 3 m Abstand zur Gebaeudekante)
 * und koppelt sich beim Bauen automatisch an das naechste passende Gebaeude.
 * Ueber das Netzwerkkabel liefert er dessen Daten an Computer und Schaltpulte.
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetAdapter : public AFGBuildable
{
	GENERATED_BODY()

public:
	AScriptNetAdapter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual bool IsUseable_Implementation() const override { return IsSignTarget(); }
	virtual void OnUse_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual FText GetLookAtDecription_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) const override;

	// ---------- Schilder des Spiels als Monitor ----------
	/** Haengt der Adapter an einem Schild / einer Anzeigetafel des Spiels? */
	bool IsSignTarget() const;
	bool IsSignMonitor() const { return bSignMonitor; }
	/** Monitor-Betrieb ein/aus (aus = normales Schild mit seinem eigenen Text) */
	void SetSignMonitor(bool bOn);
	/** Zeichenpuffer fuer Skripte; schaltet das Schild auf Monitor-Betrieb */
	struct FScriptNetTextBuffer* GetSignScriptBuffer();
	bool IsSignScript() const { return bSignScript; }
	/** Schriftgroesse des Schild-Monitors (1 = normal, 2 = doppelt so gross ...) */
	void SetSignScale(float InScale);
	float GetSignScale() const { return SignScale; }
	/** Zurueck zur Hinweis-Anzeige */
	void ClearSignScript();

	AFGBuildable* GetTarget() const { return Target; }
	/** Wird beim Bauen gesetzt, wenn der Adapter direkt an eine Maschine geklebt wurde */
	void SetTarget(AFGBuildable* NewTarget);
	/** Kann ein Adapter an dieses Gebaeude gekoppelt werden? (keine Fundamente, Leitungen, Netzwerktechnik ...) */
	static bool IsBindable(const AFGBuildable* Building);
	int32 GetNumber() const { return Number; }
	/** z. B. "A3 Konstruktor" */
	FString GetLabel() const;
	/** Seit dem Bau des Adapters produzierte Stueckzahl (Hauptprodukt) */
	float GetProduced() const { return Produced; }
	void ResetProduced() { Produced = 0.f; }

	/** Maximaler Abstand zur Kante des Gebaeudes in cm */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float BindRange = 300.f;

	/** Lage der Netzwerkbuchse und der Nummer "A3" (lokal, je nach Modell) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocation = FVector(0.f, 0.f, 33.f);

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector LabelLocation = FVector(8.6f, 0.f, 14.f);

protected:
	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;

	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UTextRenderComponent> LabelText;

	UPROPERTY(SaveGame)
	TObjectPtr<AFGBuildable> Target;

	UPROPERTY(SaveGame)
	int32 Number = 0;

	UPROPERTY(SaveGame)
	bool bSignMonitor = false;

	UPROPERTY(SaveGame)
	float SignScale = 1.f;

	UPROPERTY(Transient)
	TObjectPtr<class UScriptNetTextGrid> SignGrid;

	bool bSignScript = false;
	void EnsureSignGrid();
	void DrawSignHint();

	UPROPERTY(SaveGame)
	float Produced = 0.f;

	FTimerHandle StatsTimer;
	void TickStats();

	void FindTarget();
	void AssignNumber();
	void UpdateLabel();
};

/** Netzwerk-Verteiler: Mast zum Verlegen und Verzweigen von Netzwerkkabeln */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetPole : public AFGBuildable
{
	GENERATED_BODY()

public:
	AScriptNetPole(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocation = FVector(0.f, 0.f, 197.f);

protected:
	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;
};

/** Eine Zeile Lager/Puffer: Gegenstand, Menge, Platz (Fluessigkeiten in m3) */
struct FScriptNetItemLine
{
	FString Name;
	float Count = 0.f;
	float Max = 0.f;
	/** pro Durchlauf benoetigt bzw. erzeugt (nur Maschinen) */
	float PerCycle = 0.f;
	bool bFluid = false;
};

/** Alles, was ein Adapter ueber sein Gebaeude weiss */
struct FScriptNetInfo
{
	FString Name;
	/** machine, extractor, generator, storage, tank, station, other */
	FString Kind = TEXT("other");
	bool bFactory = false;
	bool bProducing = false;
	bool bPaused = false;
	bool bPower = false;
	/** 0..100 */
	float Productivity = 0.f;
	/** 0..250 */
	float Potential = 100.f;
	float Heat = 0.f;
	float PowerMW = 0.f;
	FString Status;

	/** Hauptprodukt und Rate pro Minute */
	FString Product;
	float TargetPerMin = 0.f;
	float ActualPerMin = 0.f;
	float Produced = 0.f;

	TArray<FScriptNetItemLine> Inputs;
	TArray<FScriptNetItemLine> Outputs;
	/** Eingaenge, die fuer den naechsten Durchlauf nicht reichen */
	TArray<FString> Missing;
	/** 0..1 Fuellstand der Puffer */
	float InFill = 0.f;
	float OutFill = 0.f;

	/** Lager / Tank / Bahnhof */
	TArray<FScriptNetItemLine> Stock;
	float StockTotal = 0.f;
	float StockMax = 0.f;
	/** 0..1 */
	float Fill = 0.f;
	/** Netto-Zufluss pro Minute (Tank) */
	float NetPerMin = 0.f;
};

namespace ScriptNetStats
{
	/** Daten eines Gebaeudes auslesen (Produced kommt vom Adapter) */
	SCRIPTNET_API void GetInfo(AActor* Target, FScriptNetInfo& Out, float Produced = 0.f);
	/** Kurzform von Zahlen: 1234 -> "1234", 15300 -> "15.3k" */
	SCRIPTNET_API FString Num(float V, int32 MaxChars = 6);
	/** Anzeigename eines Gebaeudes (eigener Name/Schild > Bauteilname > Klassenname) */
	SCRIPTNET_API FString DisplayName(const AActor* Actor);
	/** Simulierte Temperatur in Grad C (ab 90 ueberhitzt) */
	SCRIPTNET_API float Heat(AFGBuildableFactory* Factory);
}
