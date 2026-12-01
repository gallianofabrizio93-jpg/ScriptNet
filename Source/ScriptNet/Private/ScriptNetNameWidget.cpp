#include "ScriptNetNameWidget.h"
#include "ScriptNetLoc.h"
#include "ScriptNetHandheld.h"
#include "ScriptNetComputer.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Buildables/FGBuildable.h"
#include "Resources/FGItemDescriptor.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FLinearColor NBg(0.015f, 0.018f, 0.022f, 0.97f);
	const FLinearColor NOrange(0.98f, 0.5f, 0.08f);
	const FLinearColor NGrey(0.5f, 0.53f, 0.56f);

	UTextBlock* NText(UWidgetTree* Tree, const FString& S, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(S));
		T->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		T->SetColorAndOpacity(FSlateColor(Color));
		return T;
	}

	UButton* NButton(UWidgetTree* Tree, const FString& Label, const FLinearColor& Color)
	{
		UButton* B = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		B->SetBackgroundColor(Color);
		UTextBlock* T = NText(Tree, Label, 16, FLinearColor::White);
		T->SetJustification(ETextJustify::Center);
		B->AddChild(T);
		return B;
	}
}

UScriptNetNameWidget::UScriptNetNameWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	mUseKeyboard = true;
	mUseMouse = true;
	mHideCursorDuringCapture = false;
	mDisablePlayerActions = true;
	mDisableBuildGunActions = true;
}

bool UScriptNetNameWidget::Initialize()
{
	const bool bResult = Super::Initialize();
	SetDesiredHorizontalAlignment(HAlign_Center);
	SetDesiredVerticalAlignment(VAlign_Center);
	if (WidgetTree && !WidgetTree->RootWidget) BuildLayout();
	return bResult;
}

void UScriptNetNameWidget::BuildLayout()
{
	UWidgetTree* Tree = WidgetTree;
	USizeBox* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetWidthOverride(520.f);
	Tree->RootWidget = Size;

	UBorder* Frame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetBrushColor(NBg);
	Frame->SetPadding(FMargin(20.f));
	Size->AddChild(Frame);

	UVerticalBox* Col = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Frame->AddChild(Col);
	auto AddV = [&](UWidget* W, float Pad)
	{
		UVerticalBoxSlot* S = Col->AddChildToVerticalBox(W);
		S->SetPadding(FMargin(0.f, 0.f, 0.f, Pad));
	};

	UHorizontalBox* Head = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TitleText = NText(Tree, SN_T("NAME VERGEBEN", "SET NAME"), 20, NOrange);
	{
		UHorizontalBoxSlot* S = Head->AddChildToHorizontalBox(TitleText);
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		S->SetVerticalAlignment(VAlign_Center);
	}
	CloseButton = NButton(Tree, TEXT("  X  "), FLinearColor(0.6f, 0.1f, 0.08f));
	Head->AddChildToHorizontalBox(CloseButton);
	AddV(Head, 12.f);

	InfoText = NText(Tree, TEXT(""), 13, NGrey);
	InfoText->SetAutoWrapText(true);
	AddV(InfoText, 12.f);

	UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Entry = Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	{
		// gut lesbar: weisses Feld, schwarze Schrift, groessere Buchstaben
		FEditableTextBoxStyle St = Entry->WidgetStyle;
		St.SetForegroundColor(FSlateColor(FLinearColor::Black));
		St.SetFocusedForegroundColor(FSlateColor(FLinearColor::Black));
		St.SetBackgroundColor(FSlateColor(FLinearColor::White));
		St.TextStyle.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 18));
		Entry->WidgetStyle = St;
	}
	Entry->SetHintText(FText::FromString(SN_T("Name eingeben", "Enter name")));
	{
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Entry);
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		S->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		S->SetVerticalAlignment(VAlign_Center);
	}
	OkButton = NButton(Tree, TEXT("  OK  "), FLinearColor(0.1f, 0.4f, 0.12f));
	Row->AddChildToHorizontalBox(OkButton);
	AddV(Row, 6.f);

	AddV(NText(Tree, SN_T("Enter speichert, ESC bricht ab. Leeres Feld loescht den Namen.", "Enter saves, ESC cancels. An empty field removes the name."), 11, NGrey), 0.f);
}

void UScriptNetNameWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Target = Cast<AActor>(mInteractObject);
	if (Entry) Entry->OnTextCommitted.AddUniqueDynamic(this, &UScriptNetNameWidget::OnTextCommitted);
	if (OkButton) OkButton->OnClicked.AddUniqueDynamic(this, &UScriptNetNameWidget::OnOkClicked);
	if (CloseButton) CloseButton->OnClicked.AddUniqueDynamic(this, &UScriptNetNameWidget::OnCloseClicked);

	AActor* A = Target.Get();
	if (!A) return;
	FString Name = A->GetClass()->GetName();
	if (const AFGBuildable* B = Cast<AFGBuildable>(A))
	{
		const FString N = UFGItemDescriptor::GetItemName(B->GetBuiltWithDescriptor()).ToString();
		if (!N.IsEmpty()) Name = N;
	}
	TArray<AScriptNetComputer*> Computers;
	AScriptNetHandheld::FindComputers(A, Computers);
	FString Current;
	for (AScriptNetComputer* C : Computers)
	{
		Current = C->GetNickOf(A);
		if (!Current.IsEmpty()) break;
	}
	if (TitleText) TitleText->SetText(FText::FromString(TEXT("NAME: ") + (Name.Len() > 22 ? Name.Left(21) + TEXT("...") : Name).ToUpper()));
	if (InfoText)
	{
		InfoText->SetText(FText::FromString(Computers.Num() > 0
			? (ScriptNetLoc::IsGerman() ? FString::Printf(TEXT("Der Name gilt fuer %d Computer in diesem Netzwerk. Im Skript: net.nick(\"Name\")"), Computers.Num())
				: FString::Printf(TEXT("The name applies to %d computer(s) in this network. In a script: net.nick(\"name\")"), Computers.Num()))
			: FString(SN_T("Dieses Geraet haengt an keinem Computer. Erst per Adapter und Netzwerkkabel verbinden - der Name kann sonst nicht gespeichert werden.", "This device is not connected to a computer. Connect it with an adapter and network cable first - otherwise the name cannot be saved."))));
	}
	if (Entry)
	{
		Entry->SetText(FText::FromString(Current));
		Entry->SetIsEnabled(Computers.Num() > 0);
		Entry->SetKeyboardFocus();
	}
}

void UScriptNetNameWidget::Save()
{
	AActor* A = Target.Get();
	if (!A || !Entry) return;
	const FString Nick = Entry->GetText().ToString().TrimStartAndEnd().Left(40);
	TArray<AScriptNetComputer*> Computers;
	AScriptNetHandheld::FindComputers(A, Computers);
	for (AScriptNetComputer* C : Computers) C->SetNick(A, Nick);
}

void UScriptNetNameWidget::OnTextCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod != ETextCommit::OnEnter) return;
	Save();
	OnEscapePressed();
}

void UScriptNetNameWidget::OnOkClicked()
{
	Save();
	OnEscapePressed();
}

void UScriptNetNameWidget::OnCloseClicked() { OnEscapePressed(); }
