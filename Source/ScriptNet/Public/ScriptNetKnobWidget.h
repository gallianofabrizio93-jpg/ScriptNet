#pragma once

#include "CoreMinimal.h"
#include "UI/FGInteractWidget.h"
#include "ScriptNetKnobWidget.generated.h"

class AScriptNetModule;
class UTextBlock;
class USlider;
class UEditableTextBox;
class UButton;

/** Kleines Einstellfenster fuer einen Drehregler: Schieberegler, Feintasten, Zahlenfeld */
UCLASS(Blueprintable)
class SCRIPTNET_API UScriptNetKnobWidget : public UFGInteractWidget
{
	GENERATED_BODY()

public:
	UScriptNetKnobWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	virtual bool Initialize() override;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION() void OnSlider(float InValue);
	UFUNCTION() void OnMinus10();
	UFUNCTION() void OnMinus1();
	UFUNCTION() void OnPlus1();
	UFUNCTION() void OnPlus10();
	UFUNCTION() void OnTextCommitted(const FText& Text, ETextCommit::Type CommitMethod);
	UFUNCTION() void OnCloseClicked();

	void BuildLayout();
	void Step(float DisplayDelta);
	void Refresh(bool bUpdateText);

	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ValueText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RangeText;
	UPROPERTY(Transient) TObjectPtr<USlider> Slider;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> Entry;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnM10;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnM1;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnP1;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnP10;
	UPROPERTY(Transient) TObjectPtr<UButton> CloseButton;

private:
	TWeakObjectPtr<AScriptNetModule> Module;
	bool bUpdating = false;
};
