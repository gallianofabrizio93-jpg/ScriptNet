#pragma once

#include "CoreMinimal.h"
#include "ScriptNetConfig.h"
#include "Buildables/FGBuildableFactory.h"
#include "ScriptNetNetwork.h"
#include "ScriptNetComputer.generated.h"

class UMaterialInterface;

class FScriptNetLuaRuntime;
class AScriptNetRack;
class UTextRenderComponent;
class UScriptNetTextGrid;
struct FScriptNetTextBuffer;
class UScriptNetConnector;

/** Eingebaute Hardware im naechsten Rack */
struct FScriptNetHardware
{
	int32 CPU = 0;
	int32 RAM = 0;
	int32 GPU = 0;
	int32 SSD = 0;
	TWeakObjectPtr<AScriptNetRack> Rack;

	int32 InstructionsPerTick() const { return 4000 * FMath::Min(CPU, 8); }
	int32 MemoryMB() const { return 16 * FMath::Min(RAM, 8); }
	int32 MaxPanels() const { return 2 * GPU; }
	int32 MaxStorageEntries() const { return 200 * SSD; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnScriptNetLog, const FString&, Line);

/** Ein Monitor am PC (Bildflaeche, lokal) */
USTRUCT(BlueprintType)
struct SCRIPTNET_API FScriptNetMonitorDef
{
	GENERATED_BODY()

	/** Mitte der Bildflaeche (lokal) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector Center = FVector::ZeroVector;

	/** Drehung um die Hochachse (0 = Bild zeigt nach +X) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float Yaw = 0.f;

	/** Breite, Hoehe in cm */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector2D Size = FVector2D(50.f, 30.f);

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 Cols = 32;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 Rows = 12;
};

/** Ein vom Skript vergebener Name fuer ein Gebaeude/Objekt. Wird im Spielstand gespeichert. */
USTRUCT(BlueprintType)
struct SCRIPTNET_API FScriptNetNick
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "ScriptNet")
	FString Nick;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "ScriptNet")
	TObjectPtr<AActor> Target = nullptr;
};

/** Ein Programm (Reiter im Computer-Fenster). Mehrere Programme laufen gleichzeitig. */
USTRUCT(BlueprintType)
struct SCRIPTNET_API FScriptNetProgram
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "ScriptNet")
	FString Name;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "ScriptNet")
	FString Code;

	/** Soll nach dem Laden des Spielstands automatisch wieder starten? */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "ScriptNet")
	bool bShouldRun = false;
};

/**
 * Programmierbarer Computer. Fuehrt ein Lua-Skript aus, das Gebaeude in der Welt
 * auslesen und steuern kann. Laeuft nur auf dem Host/Server.
 *
 * Im Editor: Blueprint "Build_ScriptComputer" von dieser Klasse ableiten,
 * Mesh + Stromanschluss (FGPowerConnectionComponent) hinzufuegen, mPowerConsumption setzen,
 * mInteractWidgetClass = dein Widget (abgeleitet von UScriptNetComputerWidget).
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetComputer : public AFGBuildableFactory
{
	GENERATED_BODY()

public:
	AScriptNetComputer();
	virtual ~AScriptNetComputer() override;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

#if SN_WITH_CANPRODUCE
	virtual bool CanProduce_Implementation() const override;
#endif

	// ---------- Steuerung (Blueprint / UI) ----------
	UFUNCTION(BlueprintCallable, Category = "ScriptNet")
	void StartScript();

	UFUNCTION(BlueprintCallable, Category = "ScriptNet")
	void StopScript();

	UFUNCTION(BlueprintCallable, Category = "ScriptNet")
	void SetCode(const FString& NewCode);

	UFUNCTION(BlueprintPure, Category = "ScriptNet")
	FString GetCode() const { return GetProgramCode(0); }

	// ---------- Programme (Reiter) ----------
	static constexpr int32 MaxPrograms = 6;
	int32 GetProgramCount() const { return Programs.Num(); }
	FString GetProgramName(int32 Index) const { return Programs.IsValidIndex(Index) ? Programs[Index].Name : FString(); }
	void SetProgramName(int32 Index, const FString& Name);
	FString GetProgramCode(int32 Index) const { return Programs.IsValidIndex(Index) ? Programs[Index].Code : FString(); }
	void SetProgramCode(int32 Index, const FString& NewCode) { if (Programs.IsValidIndex(Index)) Programs[Index].Code = NewCode; }
	/** Neues leeres Programm; liefert den Index oder -1, wenn schon alle Plaetze belegt sind */
	int32 AddProgram();
	void RemoveProgram(int32 Index);
	void StartProgram(int32 Index);
	void StopProgram(int32 Index);
	bool IsProgramRunning(int32 Index) const;
	FString GetProgramError(int32 Index) const { return ProgStates.IsValidIndex(Index) ? ProgStates[Index].LastError : FString(); }
	/** Zeile des letzten Fehlers (0 = keiner / unbekannt) */
	int32 GetProgramErrorLine(int32 Index) const { return ProgStates.IsValidIndex(Index) ? ProgStates[Index].ErrorLine : 0; }
	int32 CountRunning() const;

	// ---------- Geraete beobachten (event.listen) ----------
	void Watch(UObject* Obj);
	void Unwatch(UObject* Obj);
	const TArray<FScriptNetNick>& GetNicks() const { return Nicks; }

	UFUNCTION(BlueprintPure, Category = "ScriptNet")
	bool IsScriptRunning() const;

	/** Laedt <Saved>/ScriptNet/<ScriptName>.lua als Code (ersetzt den aktuellen Code). */
	UFUNCTION(BlueprintCallable, Category = "ScriptNet")
	bool LoadCodeFromFile(const FString& ScriptName, int32 ProgramIndex = 0);

	UFUNCTION(BlueprintPure, Category = "ScriptNet")
	static FString GetScriptFolder();

	UFUNCTION(BlueprintPure, Category = "ScriptNet")
	TArray<FString> GetLog() const { return Log; }

	UFUNCTION(BlueprintPure, Category = "ScriptNet")
	int32 GetLogVersion() const { return LogVersion; }

	UFUNCTION(BlueprintCallable, Category = "ScriptNet")
	void ClearLog();

	UPROPERTY(BlueprintAssignable, Category = "ScriptNet")
	FOnScriptNetLog OnLog;

	// ---------- Ereignisse (event.pull) ----------
	struct FEvent
	{
		FString Name;
		TWeakObjectPtr<UObject> Sender;
		bool bNumber = false;
		double Number = 0.0;
		FString Text;
		FString Extra;
		/** zweite Zahl (z. B. Zeile beim Antippen eines Bildschirms); ersetzt dann den Zusatz */
		bool bNumber2 = false;
		double Number2 = 0.0;
	};
	/** Ereignis einreihen (aelteste fallen weg, wenn das Skript nicht abholt) */
	void PushEvent(const FEvent& E);
	/** Internet-Anfragen: naechster erlaubter Zeitpunkt und laufende Nummer */
	double NextHttpTime = 0.0;
	int32 HttpCounter = 0;

	// ---------- Intern / fuer die Lua-API ----------
	void AppendLog(const FString& Line);

	void SetNick(AActor* Target, const FString& Nick);
	AActor* FindByNick(const FString& Nick) const;
	FString GetNickOf(const AActor* Target) const;

	bool ReadScriptFile(const FString& ScriptName, FString& OutContent, FString& OutError) const;

	/** Netzwerk dieses Computers (wird hoechstens einmal pro Sekunde neu aufgebaut) */
	const FScriptNetNetworkView& GetNetwork(bool bForce = false);
	/** Ist das Objekt ueber Netzwerkkabel (und Adapter) erreichbar? */
	bool IsReachable(const UObject* Obj);

	/** Sucht die Hardware-Gehaeuse im Netzwerk und zaehlt die Bauteile */
	FScriptNetHardware ScanHardware() const;
	/** Hardware beim Skriptstart (gilt bis zum naechsten Start) */
	const FScriptNetHardware& GetActiveHardware() const { return ActiveHardware; }

	/** Darf dieses Skript das Schaltpult steuern? (Grafikkarten-Limit) */
	bool UsePanel(AActor* Panel, FString& OutError);

	// Dauerhafter Datenspeicher (braucht SSD)
	bool StorageSet(const FString& Key, const FString& Value, FString& OutError);
	bool StorageGet(const FString& Key, FString& OutValue) const;
	void StorageRemove(const FString& Key) { Storage.Remove(Key); }
	TArray<FString> StorageKeys() const { TArray<FString> K; Storage.GetKeys(K); return K; }

	/** Lua-Befehle pro Tick, danach wird das Skript bis zum naechsten Frame pausiert. */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 InstructionsPerTick = 20000;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 MemoryLimitMB = 64;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 MaxLogLines = 200;

	/** Kleinst-Computer: Hardware ist fest eingebaut (1 CPU, 1 RAM, 1 GPU), kein Gehaeuse noetig, keine Monitore */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	bool bBuiltInHardware = false;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocationOverride = FVector::ZeroVector;

protected:
	/** Alter Einzel-Code (nur noch zum Uebernehmen alter Spielstaende) */
	UPROPERTY(SaveGame)
	FString Code;

	UPROPERTY(SaveGame)
	TArray<FScriptNetProgram> Programs;

	struct FProgState
	{
		TSharedPtr<FScriptNetLuaRuntime> Runtime;
		FString LastError;
		int32 ErrorLine = 0;
		double StartedAt = 0.0;
	};
	TArray<FProgState> ProgStates;
	void EnsurePrograms();

	struct FWatch
	{
		TWeakObjectPtr<UObject> Obj;
		FString Last;
	};
	TArray<FWatch> Watches;
	float WatchAccum = 0.f;
	void PollWatches();

	/** Soll nach dem Laden des Spielstands automatisch wieder starten? */
	UPROPERTY(SaveGame)
	bool bShouldRun = false;

	UPROPERTY(SaveGame)
	TArray<FScriptNetNick> Nicks;

	UPROPERTY(SaveGame)
	TMap<FString, FString> Storage;

	/** Netzwerkanschluss (hinten am PC-Tower) */
	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;

	FScriptNetNetworkView Network;

	/** Bildschirme in der Welt: 0 links (Netzwerk), 1 Mitte (Terminal), 2 rechts (System) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UScriptNetTextGrid>> MonitorGrids;

	bool bMonitorScript[3] = { false, false, false };
	float MonitorAccum = 10.f;
	double StartedAt = 0.0;
	FString LastError;
	void UpdateSideMonitors();

public:
	/** Leuchtendes Material fuer Bildschirmtext (unbeleuchtet) - nicht mehr benutzt */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	TObjectPtr<UMaterialInterface> TextMaterial;

	/** Lage der drei Monitore (links, Mitte, rechts) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	TArray<FScriptNetMonitorDef> Monitors;

	// Lua: computer.monitor(...)
	FScriptNetTextBuffer* GetMonitorScriptBuffer(int32 Side);
	void SetMonitorAuto(int32 Side, bool bAuto);
	bool IsMonitorAuto(int32 Side) const { return Side < 0 || Side > 2 || !bMonitorScript[Side]; }
protected:

	void UpdateMonitor();

	FScriptNetHardware ActiveHardware;
	TArray<TWeakObjectPtr<AActor>> UsedPanels;

	UPROPERTY()
	TArray<FString> Log;

	int32 LogVersion = 0;
};
