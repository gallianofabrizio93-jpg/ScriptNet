#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "ScriptNetNetwork.h"
#include "ScriptNetConsole.generated.h"

class UMaterialInterface;

class UScriptNetConnector;
class UTextRenderComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UScriptNetTextGrid;
struct FScriptNetTextBuffer;
class AScriptNetAdapter;
class AScriptNetModule;
class AFGBuildableFactory;

/**
 * Pult-Segment: Bedienflaeche, auf die Bauteile (Knopf, Schalter, Regler, Bildschirm, Lampe)
 * frei mit der Bauwaffe gesetzt werden. Segmente, die nebeneinander stehen, verbinden sich
 * automatisch zu einem langen Pult. Ein Netzwerkkabel an einem Segment reicht fuer alle.
 *
 * Bauformen (Blueprint-Varianten): schraeg (Tisch) und senkrecht (Wand).
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetConsole : public AFGBuildable
{
	GENERATED_BODY()

public:
	AScriptNetConsole(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetChildDismantleActors_Implementation(TArray<AActor*>& out_ChildDismantleActors) const override;

	// ---------- Bedienflaeche (lokale Koordinaten) ----------
	/** Neigung der Flaeche: 0 = flach, 90 = senkrecht */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float TiltDeg = 35.f;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector FaceCenter = FVector(10.f, 0.f, 102.f);

	/** Breite (entlang Y) und Hoehe (entlang der Flaeche) in cm */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float FaceWidth = 100.f;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float FaceHeight = 76.f;

	/** Lage der Netzwerkbuchse (lokal) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocation = FVector(-29.f, 0.f, 135.f);

	FVector GetFaceNormalLocal() const;
	FVector GetFaceUpLocal() const;
	/** Drehung eines Bauteils auf der Flaeche (lokal +Z = Flaechennormale, lokal -X = oben) */
	FQuat GetModuleRotationLocal() const { return FRotator(-TiltDeg, 0.f, 0.f).Quaternion(); }
	/** Weltpunkt auf die Flaeche projizieren; liefert false, wenn ausserhalb */
	bool ProjectToFace(const FVector& WorldPoint, float Margin, float Grid, FTransform& OutWorldTransform) const;

	// ---------- Bauteile ----------
	void RegisterModule(AScriptNetModule* Module);
	void UnregisterModule(AScriptNetModule* Module);
	void GetModules(TArray<AScriptNetModule*>& Out) const;
	/** Alle Segmente, die (direkt oder ueber Nachbarn) an dieses Segment angebaut sind */
	void GetChain(TArray<AScriptNetConsole*>& Out);
	/** Alle Bauteile des ganzen Pults (alle Segmente), sortiert von links oben nach rechts unten */
	void GetChainModules(TArray<AScriptNetModule*>& Out);

	// ---------- Netzwerk ----------
	const FScriptNetNetworkView& GetNetwork(bool bForce = false);
	TArray<AScriptNetAdapter*> GetNetworkAdapters();

	UScriptNetConnector* GetConnector() const { return Connector; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;

	TArray<TWeakObjectPtr<AScriptNetModule>> Modules;
	FScriptNetNetworkView Net;

	void LinkNeighbours();
};

/**
 * Bauteil auf einem Pult-Segment. Typ wird im Blueprint gesetzt:
 *  0 Knopf, 1 Kippschalter, 2 Drehregler, 3 Mini-Bildschirm, 4 Warnlampe,
 *  5 Zahlenanzeige, 6 Zeigerinstrument, 7 Beschriftungsschild, 8 Pult-Monitor, 9 Einbaubildschirm
 *
 * Mit E bedienen (Knopf druecken, Schalter umlegen, Regler weiterdrehen).
 * Im Pult-Fenster mit einem Netzwerk-Adapter verknuepfen -> zeigt/steuert die Maschine automatisch.
 * Ohne Verknuepfung steuert ein Lua-Skript das Bauteil.
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetModule : public AFGBuildable
{
	GENERATED_BODY()

public:
	AScriptNetModule(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	virtual bool IsUseable_Implementation() const override;
	virtual void OnUse_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual FText GetLookAtDecription_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) const override;

	enum EType : int32 { Button = 0, Switch = 1, Knob = 2, Screen = 3, Lamp = 4, Display = 5, Gauge = 6, Label = 7, Monitor = 8, Flush = 9, NumTypes = 10 };

	/** Typ mit Bildschirm (Zeichenraster) */
	bool HasDisplay() const { return ModuleType == Screen || ModuleType == Display || ModuleType == Monitor || ModuleType == Flush; }
	/** Typ mit mehrzeiligem Bildschirm, den Lua frei beschreiben kann */
	bool IsTextScreen() const { return ModuleType == Screen || ModuleType == Monitor || ModuleType == Flush; }

	/** Bildflaeche (lokal, Mitte) und Groesse in cm (Breite entlang Y, Hoehe entlang -X). 0 = Standard des Typs */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ScreenCenter = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector2D ScreenSize = FVector2D::ZeroVector;

	/** Zeichen pro Zeile / Zeilen. 0 = Standard des Typs */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 ScreenCols = 0;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 ScreenRows = 0;

	/** Lua: Puffer zum freien Beschreiben (schaltet auf Skript-Anzeige) */
	FScriptNetTextBuffer* GetScriptBuffer();
	void ScriptClear();
	bool IsScriptDisplay() const { return bScriptDisplay; }

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 ModuleType = 0;

	/** Zeiger des Zeigerinstruments (dreht sich um die Flaechennormale) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	TObjectPtr<UStaticMesh> NeedleMesh;

	/** Lage des Zeigers (lokal) und Groesse */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector NeedleOffset = FVector(0.f, 0.f, 2.0f);

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float NeedleScale = 1.f;

	/** Textlage fuer andere Modelle (0,0,0 = Standard des Bauteil-Typs) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector TextOffset = FVector::ZeroVector;

	/** Textgroesse in cm (0 = Standard) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float TextSize = 0.f;

	/** Leuchtendes Material fuer den Text (unbeleuchtet), leer = Standard */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	TObjectPtr<UMaterialInterface> TextMaterial;

	/** Ganzes Modell bewegen (Schalter kippen / Regler drehen) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	bool bAnimateMesh = true;

	/** Variante eines Typs: "notaus" (Schalter-Typ, rastender Pilzknopf) oder "summer" (Lampen-Typ, piept statt zu leuchten) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FString Variant;

	bool IsEStop() const { return ModuleType == Switch && Variant == TEXT("notaus"); }
	bool IsBuzzer() const { return ModuleType == Lamp && Variant == TEXT("summer"); }

	int32 GetModuleType() const { return ModuleType; }
	FString GetTypeKey() const;
	FString GetTypeName() const;

	AScriptNetConsole* GetConsole() const { return Console; }
	void SetConsole(AScriptNetConsole* InConsole);

	// ---------- Zustand ----------
	FString GetText() const { return Text; }
	void SetText(const FString& InText);
	float GetValue() const { return Value; }
	void SetValue(float InValue);
	FLinearColor GetColor() const { return Color; }
	void SetColor(const FLinearColor& InColor);
	void AddPress() { ++Presses; }
	int32 ConsumePresses() { const int32 N = Presses; Presses = 0; return N; }
	int32 GetStateVersion() const { return StateVersion; }

	// ---------- Verknuepfung ----------
	AScriptNetAdapter* GetBinding() const;
	void SetBinding(AScriptNetAdapter* Adapter);
	int32 GetBindingMode() const { return BindingMode; }
	void SetBindingMode(int32 Mode);
	static TArray<FString> GetModeNames(int32 Type);

	/** Spieleraktion (E oder Fenster) */
	void UserPress();
	void UserSetValue(float InValue);

	// Drehregler-Fenster: Anzeige in Prozent (bei Verknuepfung mit Taktung: echte Taktung)
	/** Drehregler: E oeffnet ein Einstellfenster statt 10 % weiterzudrehen */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	bool bKnobWindow = false;

	FString GetKnobTitle() const;
	void GetKnobDisplayRange(float& OutLo, float& OutHi) const;
	float KnobValueToDisplay(float V) const;
	float KnobDisplayToValue(float D) const;
	FString DescribeKnobValue(float V) const;

protected:
	UPROPERTY(SaveGame)
	TObjectPtr<AScriptNetConsole> Console;

	UPROPERTY(SaveGame)
	FString Text;

	UPROPERTY(SaveGame)
	float Value = 0.f;

	UPROPERTY(SaveGame)
	FLinearColor Color = FLinearColor(0.15f, 1.f, 0.3f);

	UPROPERTY(SaveGame)
	TObjectPtr<AScriptNetAdapter> Binding;

	UPROPERTY(SaveGame)
	int32 BindingMode = 0;

	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UTextRenderComponent> TextComp;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> MeshComp;

	/** wird erst im Spiel angelegt (kein festes Unterobjekt, damit das Modell im Blueprint eindeutig bleibt) */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> NeedleComp;

	UPROPERTY(Transient)
	TObjectPtr<UScriptNetTextGrid> Grid;

	UPROPERTY(Transient)
	TObjectPtr<class UBoxComponent> UseBox;

	/** true = Lua schreibt direkt in den Bildschirm, false = Text/Verknuepfung wird angezeigt */
	bool bScriptDisplay = false;
	void SetupDisplay();
	void RenderScreenText();

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> BuzzerAudio;
	float BuzzerAccum = 10.f;

	int32 Presses = 0;
	int32 StateVersion = 0;
	float TickAccum = 0.f;

	void RefreshVisual();
	void UpdateBound();
	AFGBuildableFactory* GetBoundFactory();
};
