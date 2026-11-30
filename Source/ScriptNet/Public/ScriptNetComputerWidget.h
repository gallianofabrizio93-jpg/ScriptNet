#pragma once

#include "CoreMinimal.h"
#include "UI/FGInteractWidget.h"
#include "Types/SlateEnums.h"
#include "ScriptNetComputerWidget.generated.h"

class AScriptNetComputer;
class UMultiLineEditableText;
class UWidget;
class UEditableTextBox;
class UTextBlock;
class UButton;
class UBorder;
class UScrollBox;
class UVerticalBox;
class UScriptNetComputerWidget;

/** Kleiner Helfer: verbindet einen Knopf (Reiter, Geraet in der Liste) mit dem Fenster. */
UCLASS()
class SCRIPTNET_API UScriptNetPickHandler : public UObject
{
	GENERATED_BODY()
public:
	TWeakObjectPtr<UScriptNetComputerWidget> Owner;
	int32 Index = 0;
	FString Text;

	UFUNCTION() void OnTab();
	UFUNCTION() void OnDevice();
};

/**
 * Oberflaeche des Computers. Baut sich komplett selbst in C++ auf.
 *  - Reiter: bis zu 6 Programme, die gleichzeitig laufen koennen
 *  - links die Geraete im Netzwerk (Klick fuegt den Zugriff in den Code ein)
 *  - Lampen fuer "laeuft" und "Fehler", Sprung zur Fehlerzeile
 *  - Hilfe mit allen Befehlen
 */
UCLASS(Blueprintable)
class SCRIPTNET_API UScriptNetComputerWidget : public UFGInteractWidget
{
	GENERATED_BODY()

public:
	UScriptNetComputerWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UFUNCTION(BlueprintCallable, Category = "ScriptNet")
	void SetComputer(AScriptNetComputer* InComputer);

	virtual bool Initialize() override;

	void SelectTab(int32 Index);
	void InsertSnippet(const FString& Text);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION() void OnRunClicked();
	UFUNCTION() void OnStopClicked();
	UFUNCTION() void OnLoadClicked();
	UFUNCTION() void OnCloseClicked();
	UFUNCTION() void OnAddTabClicked();
	UFUNCTION() void OnRemoveTabClicked();
	UFUNCTION() void OnHelpClicked();
	UFUNCTION() void OnHelpLangClicked();
	UFUNCTION() void OnErrorClicked();
	UFUNCTION() void OnTemplateChosen(FString SelectedItem, ESelectInfo::Type SelectionType);

	void BuildDefaultLayout();
	void PushCodeToComputer();
	void RefreshLog(bool bForce);
	void RefreshTabs();
	void RefreshDevices(bool bForce);
	void RefreshStatus();

	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UMultiLineEditableText> CodeBox = nullptr;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> LogText = nullptr;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> RunButton = nullptr;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> StopButton = nullptr;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> LoadButton = nullptr;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> CloseButton = nullptr;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UEditableTextBox> FileNameBox = nullptr;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> StatusText = nullptr;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UScrollBox> LogScroll = nullptr;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<class UComboBoxString> TemplateBox = nullptr;

	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> NameBox = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> AddTabButton = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> RemoveTabButton = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> HelpButton = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> HelpLangButton = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HelpLangLabel = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HelpBody = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> ErrorButton = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ErrorText = nullptr;
	UPROPERTY(Transient) TObjectPtr<UBorder> RunLamp = nullptr;
	UPROPERTY(Transient) TObjectPtr<UBorder> ErrorLamp = nullptr;
	UPROPERTY(Transient) TObjectPtr<UWidget> CodeFrameWidget = nullptr;
	UPROPERTY(Transient) TObjectPtr<UWidget> HelpFrameWidget = nullptr;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> DeviceList = nullptr;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> TabButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> TabLabels;
	UPROPERTY(Transient) TArray<TObjectPtr<UScriptNetPickHandler>> TabHandlers;
	UPROPERTY(Transient) TArray<TObjectPtr<UScriptNetPickHandler>> DeviceHandlers;

	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	int32 VisibleLogLines = 60;

private:
	TWeakObjectPtr<AScriptNetComputer> Computer;
	int32 LastLogVersion = -1;
	float RefreshTimer = 0.f;
	float DeviceTimer = 10.f;
	int32 CurTab = 0;
	bool bHelp = false;
	bool bHelpEnglish = false;
	FString DeviceSig;
	FString TabSig;
	int32 ShownErrorLine = 0;
};
