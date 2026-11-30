#pragma once

#include "CoreMinimal.h"
#include "UI/FGInteractWidget.h"
#include "ScriptNetConsoleWidget.generated.h"

class AScriptNetConsole;
class AScriptNetModule;
class UScriptNetConsoleWidget;
class UTextBlock;
class UButton;
class UScrollBox;

/** Verbindet eine Zeile im Fenster mit einem Bauteil */
UCLASS()
class SCRIPTNET_API UScriptNetModuleHandler : public UObject
{
	GENERATED_BODY()
public:
	TWeakObjectPtr<UScriptNetConsoleWidget> Owner;
	TWeakObjectPtr<AScriptNetModule> Module;

	UFUNCTION() void OnPrev();
	UFUNCTION() void OnNext();
	UFUNCTION() void OnMode();
	UFUNCTION() void OnPress();
	UFUNCTION() void OnToggle(bool bChecked);
	UFUNCTION() void OnKnob(float Value);
};

/** Fenster eines Pult-Segments: alle Bauteile des ganzen Pults verknuepfen und bedienen */
UCLASS(Blueprintable)
class SCRIPTNET_API UScriptNetConsoleWidget : public UFGInteractWidget
{
	GENERATED_BODY()

public:
	UScriptNetConsoleWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual bool Initialize() override;

	void CycleTarget(AScriptNetModule* Module, int32 Dir);
	void NextMode(AScriptNetModule* Module);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION() void OnCloseClicked();

	void BuildLayout();
	void RebuildList();
	void UpdateLive();

	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(Transient) TObjectPtr<UButton> CloseButton;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> List;

	UPROPERTY(Transient) TArray<TObjectPtr<UScriptNetModuleHandler>> Handlers;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> LiveTexts;
	TArray<TWeakObjectPtr<AScriptNetModule>> LiveModules;

private:
	TWeakObjectPtr<AScriptNetConsole> Console;
	float RefreshTimer = 0.f;
	int32 LastModuleCount = -1;
};
