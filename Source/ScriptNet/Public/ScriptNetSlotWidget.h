#pragma once

#include "CoreMinimal.h"
#include "UI/FGInteractWidget.h"
#include "ScriptNetSlotWidget.generated.h"

class AScriptNetSlotBuilding;
class UScriptNetSlotWidget;
class UUniformGridPanel;
class UTextBlock;
class UButton;

/** Kleiner Helfer: verbindet ein UI-Element mit einem Steckplatz. */
UCLASS()
class SCRIPTNET_API UScriptNetCellHandler : public UObject
{
	GENERATED_BODY()
public:
	TWeakObjectPtr<UScriptNetSlotWidget> Owner;
	int32 Slot = 0;
	int32 Type = -1;

	UFUNCTION() void OnPress();
	UFUNCTION() void OnToggle(bool bChecked);
	UFUNCTION() void OnKnob(float Value);
	UFUNCTION() void OnInsert();
	UFUNCTION() void OnRemove();
	UFUNCTION() void OnPrevTarget();
	UFUNCTION() void OnNextTarget();
	UFUNCTION() void OnNextMode();
};

/**
 * Fenster fuer Rack und Schaltpult (baut sich selbst auf).
 *  - "Bestuecken": Bauteile aus dem Inventar einsetzen / ausbauen
 *  - "Bedienen" (nur Schaltpult): Knoepfe druecken, Schalter, Regler, Bildschirme, Lampen
 */
UCLASS(Blueprintable)
class SCRIPTNET_API UScriptNetSlotWidget : public UFGInteractWidget
{
	GENERATED_BODY()

public:
	UScriptNetSlotWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());


public:
	virtual bool Initialize() override;

	void HandlePress(int32 SlotIndex);
	void HandleToggle(int32 SlotIndex, bool bOn);
	void HandleKnob(int32 SlotIndex, float Value);
	void HandleInsert(int32 SlotIndex, int32 Type);
	void HandleRemove(int32 SlotIndex);
	void HandleCycleTarget(int32 SlotIndex, int32 Dir);
	void HandleNextMode(int32 SlotIndex);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION() void OnModeOperate();
	UFUNCTION() void OnModeAssemble();
	UFUNCTION() void OnModeConnect();
	UFUNCTION() void OnCloseClicked();

	void BuildLayout();
	void RebuildGrid();
	void UpdateLiveValues();
	class UFGInventoryComponent* GetPlayerInventory() const;
	void ShowMessage(const FString& Msg, bool bError);

	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(Transient) TObjectPtr<UButton> OperateButton;
	UPROPERTY(Transient) TObjectPtr<UButton> AssembleButton;
	UPROPERTY(Transient) TObjectPtr<UButton> ConnectButton;
	UPROPERTY(Transient) TObjectPtr<UButton> CloseButton;
	UPROPERTY(Transient) TObjectPtr<UUniformGridPanel> Grid;

	UPROPERTY(Transient) TArray<TObjectPtr<UScriptNetCellHandler>> Handlers;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> ScreenTexts;      // je Platz (oder null)
	UPROPERTY(Transient) TArray<TObjectPtr<class UBorder>> LampBorders;   // je Platz (oder null)

private:
	TWeakObjectPtr<AScriptNetSlotBuilding> Building;
	bool bAssembleMode = false;
	bool bConnectMode = false;
	int32 LastVersion = -1;
	float RefreshTimer = 0.f;
	bool bIsPanel = false;
};
