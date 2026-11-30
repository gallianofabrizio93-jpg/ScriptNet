#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "ScriptNetNetwork.h"
#include "ScriptNetScreen.generated.h"

class UMaterialInterface;

class UScriptNetConnector;
class UScriptNetTextGrid;
struct FScriptNetTextBuffer;

/**
 * Grosser Bildschirm (3 m breit). Mehrere Bildschirme direkt nebeneinander
 * verbinden sich zu einer breiten Wand; der linke steuert dann die ganze Flaeche.
 *
 * Zwei Betriebsarten (mit E umschalten):
 *  - Auto-Uebersicht: zeigt alle Maschinen und Lager im Netzwerk mit Status,
 *    Produktivitaet, Ist/Soll pro Minute, gesamt produziert und Puffer/Lagerbestand.
 *  - Skript: ein Lua-Skript schreibt farbigen Text in Spalten (screen:print).
 */
UCLASS(Blueprintable)
class SCRIPTNET_API AScriptNetScreen : public AFGBuildable
{
	GENERATED_BODY()

public:
	AScriptNetScreen(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	virtual bool IsUseable_Implementation() const override { return true; }
	virtual void OnUse_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual FText GetLookAtDecription_Implementation(class AFGCharacterPlayer* byCharacter, const FUseState& state) const override;

	// ---------- Masse (lokal, Bildflaeche zeigt nach +X) ----------
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float ScreenWidth = 300.f;

	/** Breite des ganzen Geraets (Abstand zum Nachbarn in einer Bildschirmwand) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float ChainWidth = 300.f;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float ScreenHeight = 169.f;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float ScreenBottomZ = 80.f;

	/** Vorderseite des Glases */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float GlassX = 6.f;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 Rows = 24;

	/** Spaltenbreite in cm */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	float CharWidth = 3.7f;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector ConnectorLocation = FVector(-6.f, 0.f, 40.f);

	/** Leuchtendes Material fuer den Text (unbeleuchtet) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	TObjectPtr<UMaterialInterface> TextMaterial;

	// ---------- Skript-Schnittstelle (wird an den linken Bildschirm der Wand weitergereicht) ----------
	enum class EAlign : uint8 { Left, Right, Center };

	void ScriptClear();
	void ScriptPrint(int32 Col, int32 Row, const FString& Text, const FLinearColor& Color, EAlign Align, const FLinearColor& Back = FLinearColor::Transparent);
	void ScriptFill(int32 Col, int32 Row, int32 W, int32 H, const FLinearColor& Back);
	void ScriptSetBackground(const FLinearColor& Back);
	/** Puffer der ganzen Wand fuer Lua (schaltet auf Skript-Anzeige) */
	FScriptNetTextBuffer* GetScriptBuffer();
	void GetSize(int32& OutCols, int32& OutRows);
	/** Schriftgroesse der ganzen Bildschirmwand (1 = normal, 2 = doppelt so gross ...) */
	void SetTextScale(float InScale);
	void SetAuto(bool bInAuto);
	bool IsAuto();

	UScriptNetConnector* GetConnector() const { return Connector; }
	AScriptNetScreen* GetMaster();
	const FScriptNetNetworkView& GetNetwork(bool bForce = false);

protected:
	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetConnector> Connector;

	UPROPERTY(SaveGame)
	bool bAuto = true;

	UPROPERTY(VisibleAnywhere, Category = "ScriptNet")
	TObjectPtr<UScriptNetTextGrid> Grid;

	/** Zeichenpuffer der ganzen Wand (nur beim linken Bildschirm) */
	TSharedPtr<FScriptNetTextBuffer> WallBuffer;
	float BaseCharWidth = 0.f;
	int32 BaseRows = 0;
	FString ChainSig;

	TArray<TWeakObjectPtr<AScriptNetScreen>> Chain;
	TWeakObjectPtr<AScriptNetScreen> Master;
	double ChainBuiltAt = -1000.0;
	FScriptNetNetworkView Net;
	float AutoAccum = 10.f;

	void LinkNeighbours();
	void UpdateChain();
	int32 GetChainCount();
	int32 ColsPerScreen() const;
	void EnsureWall();
	void BuildAuto();
	void ShowIdle();
	void Put(int32 Col, int32 Row, const FString& Text, const FLinearColor& Color, EAlign Align = EAlign::Left, const FLinearColor& Back = FLinearColor::Transparent);
};
