#pragma once

#include "CoreMinimal.h"
#include "UI/FGInteractWidget.h"
#include "ScriptNetNameWidget.generated.h"

class UTextBlock;
class UEditableTextBox;
class UButton;

/** Kleines Fenster des Handcomputers: dem anvisierten Geraet einen Namen geben */
UCLASS(Blueprintable)
class SCRIPTNET_API UScriptNetNameWidget : public UFGInteractWidget
{
	GENERATED_BODY()

public:
	UScriptNetNameWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	virtual bool Initialize() override;

protected:
	virtual void NativeConstruct() override;

	UFUNCTION() void OnTextCommitted(const FText& Text, ETextCommit::Type CommitMethod);
	UFUNCTION() void OnOkClicked();
	UFUNCTION() void OnCloseClicked();

	void BuildLayout();
	void Save();

	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> Entry;
	UPROPERTY(Transient) TObjectPtr<UButton> OkButton;
	UPROPERTY(Transient) TObjectPtr<UButton> CloseButton;

private:
	TWeakObjectPtr<AActor> Target;
};
