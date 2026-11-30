#include "ScriptNetKnobWidget.h"
#include "ScriptNetConsole.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FLinearColor KBg(0.015f, 0.018f, 0.022f, 0.97f);
	const FLinearColor KOrange(0.98f, 0.5f, 0.08f);
	const FLinearColor KGrey(0.5f, 0.53f, 0.56f);

	UTextBlock* KText(UWidgetTree* Tree, const FString& S, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(S));
		T->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		T->SetColorAndOpacity(FSlateColor(Color));
		return T;
	}

	UButton* KButton(UWidgetTree* Tree, const FString& Label, const FLinearColor& Color)
	{
		UButton* B = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		B->SetBackgroundColor(Color);
		UTextBlock* T = KText(Tree, Label, 16, FLinearColor::White);
		T->SetJustification(ETextJustify::Center);
		B->AddChild(T);
		return B;
	}

	void AddH(UHorizontalBox* Row, UWidget* W, bool bFill = false, float PadRight = 8.f)
	{
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(W);
		S->SetPadding(FMargin(0.f, 0.f, PadRight, 0.f));
		S->SetVerticalAlignment(VAlign_Center);
		if (bFill) S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	void AddV(UVerticalBox* Col, UWidget* W, float PadBottom = 12.f)
	{
		UVerticalBoxSlot* S = Col->AddChildToVerticalBox(W);
		S->SetPadding(FMargin(0.f, 0.f, 0.f, PadBottom));
	}
}

UScriptNetKnobWidget::UScriptNetKnobWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	mUseKeyboard = true;
	mUseMouse = true;
	mHideCursorDuringCapture = false;
	mDisablePlayerActions = true;
	mDisableBuildGunActions = true;
}

bool UScriptNetKnobWidget::Initialize()
{
	const bool bResult = Super::Initialize();
	SetDesiredHorizontalAlignment(HAlign_Center);
	SetDesiredVerticalAlignment(VAlign_Center);
	if (WidgetTree && !WidgetTree->RootWidget) BuildLayout();
	return bResult;
}

void UScriptNetKnobWidget::BuildLayout()
{
	UWidgetTree* Tree = WidgetTree;
	USizeBox* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetWidthOverride(560.f);
	Tree->RootWidget = Size;

	UBorder* Frame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetBrushColor(KBg);
	Frame->SetPadding(FMargin(20.f));
	Size->AddChild(Frame);

	UVerticalBox* Col = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Frame->AddChild(Col);

	// Kopf: Titel + Schliessen
	UHorizontalBox* Head = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TitleText = KText(Tree, TEXT("DREHREGLER"), 20, KOrange);
	AddH(Head, TitleText, true);
	CloseButton = KButton(Tree, TEXT("  X  "), FLinearColor(0.6f, 0.1f, 0.08f));
	AddH(Head, CloseButton, false, 0.f);
	AddV(Col, Head);

	ValueText = KText(Tree, TEXT("0 %"), 34, FLinearColor::White);
	ValueText->SetJustification(ETextJustify::Center);
	AddV(Col, ValueText, 6.f);

	RangeText = KText(Tree, TEXT(""), 12, KGrey);
	RangeText->SetJustification(ETextJustify::Center);
	AddV(Col, RangeText);

	Slider = Tree->ConstructWidget<USlider>(USlider::StaticClass());
	Slider->SetMinValue(0.f);
	Slider->SetMaxValue(1.f);
	Slider->SetStepSize(0.001f);
	Slider->SetSliderBarColor(FLinearColor(0.25f, 0.25f, 0.28f));
	Slider->SetSliderHandleColor(KOrange);
	AddV(Col, Slider);

	// Feintasten + Zahlenfeld
	UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	BtnM10 = KButton(Tree, TEXT(" -10 "), FLinearColor(0.12f, 0.13f, 0.15f));
	BtnM1 = KButton(Tree, TEXT(" -1 "), FLinearColor(0.12f, 0.13f, 0.15f));
	AddH(Row, BtnM10);
	AddH(Row, BtnM1);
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
	Entry->SetHintText(FText::FromString(TEXT("Wert eingeben")));
	Entry->SetJustification(ETextJustify::Center);
	AddH(Row, Entry, true);
	BtnP1 = KButton(Tree, TEXT(" +1 "), FLinearColor(0.12f, 0.13f, 0.15f));
	BtnP10 = KButton(Tree, TEXT(" +10 "), FLinearColor(0.12f, 0.13f, 0.15f));
	AddH(Row, BtnP1);
	AddH(Row, BtnP10, false, 0.f);
	AddV(Col, Row, 4.f);

	AddV(Col, KText(Tree, TEXT("Zahl eingeben und Enter druecken. ESC schliesst das Fenster."), 11, KGrey), 0.f);
}

void UScriptNetKnobWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Module = Cast<AScriptNetModule>(mInteractObject);
	if (Slider) Slider->OnValueChanged.AddUniqueDynamic(this, &UScriptNetKnobWidget::OnSlider);
	if (BtnM10) BtnM10->OnClicked.AddUniqueDynamic(this, &UScriptNetKnobWidget::OnMinus10);
	if (BtnM1) BtnM1->OnClicked.AddUniqueDynamic(this, &UScriptNetKnobWidget::OnMinus1);
	if (BtnP1) BtnP1->OnClicked.AddUniqueDynamic(this, &UScriptNetKnobWidget::OnPlus1);
	if (BtnP10) BtnP10->OnClicked.AddUniqueDynamic(this, &UScriptNetKnobWidget::OnPlus10);
	if (Entry) Entry->OnTextCommitted.AddUniqueDynamic(this, &UScriptNetKnobWidget::OnTextCommitted);
	if (CloseButton) CloseButton->OnClicked.AddUniqueDynamic(this, &UScriptNetKnobWidget::OnCloseClicked);
	Refresh(true);
}

void UScriptNetKnobWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Skript kann den Wert ebenfalls aendern
	Refresh(false);
}

void UScriptNetKnobWidget::Refresh(bool bUpdateText)
{
	AScriptNetModule* M = Module.Get();
	if (!M) return;
	bUpdating = true;
	const float V = M->GetValue();
	if (Slider && !FMath::IsNearlyEqual(Slider->GetValue(), V, 0.0005f)) Slider->SetValue(V);
	if (TitleText) TitleText->SetText(FText::FromString(M->GetKnobTitle()));
	if (ValueText) ValueText->SetText(FText::FromString(M->DescribeKnobValue(V)));
	if (RangeText)
	{
		float Lo = 0.f, Hi = 100.f;
		M->GetKnobDisplayRange(Lo, Hi);
		RangeText->SetText(FText::FromString(FString::Printf(TEXT("Bereich %.0f - %.0f"), Lo, Hi)));
	}
	if (bUpdateText && Entry) Entry->SetText(FText::FromString(FString::Printf(TEXT("%.0f"), M->KnobValueToDisplay(V))));
	bUpdating = false;
}

void UScriptNetKnobWidget::OnSlider(float InValue)
{
	if (bUpdating) return;
	if (AScriptNetModule* M = Module.Get())
	{
		M->UserSetValue(InValue);
		Refresh(true);
	}
}

void UScriptNetKnobWidget::Step(float DisplayDelta)
{
	if (AScriptNetModule* M = Module.Get())
	{
		const float D = M->KnobValueToDisplay(M->GetValue()) + DisplayDelta;
		M->UserSetValue(M->KnobDisplayToValue(D));
		Refresh(true);
	}
}

void UScriptNetKnobWidget::OnMinus10() { Step(-10.f); }
void UScriptNetKnobWidget::OnMinus1()  { Step(-1.f); }
void UScriptNetKnobWidget::OnPlus1()   { Step(1.f); }
void UScriptNetKnobWidget::OnPlus10()  { Step(10.f); }

void UScriptNetKnobWidget::OnTextCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	AScriptNetModule* M = Module.Get();
	if (!M || CommitMethod == ETextCommit::OnCleared) return;
	FString S = Text.ToString().Replace(TEXT("%"), TEXT("")).Replace(TEXT(","), TEXT(".")).TrimStartAndEnd();
	if (S.IsNumeric())
	{
		M->UserSetValue(M->KnobDisplayToValue(FCString::Atof(*S)));
	}
	Refresh(true);
}

void UScriptNetKnobWidget::OnCloseClicked() { OnEscapePressed(); }
