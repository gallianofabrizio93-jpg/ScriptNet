#include "ScriptNetConsoleWidget.h"
#include "ScriptNetConsole.h"
#include "ScriptNetAdapter.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScrollBoxSlot.h"
#include "Styling/CoreStyle.h"

// ------------------------------------------------------------------ Handler

void UScriptNetModuleHandler::OnPrev()   { if (Owner.IsValid() && Module.IsValid()) Owner->CycleTarget(Module.Get(), -1); }
void UScriptNetModuleHandler::OnNext()   { if (Owner.IsValid() && Module.IsValid()) Owner->CycleTarget(Module.Get(), +1); }
void UScriptNetModuleHandler::OnMode()   { if (Owner.IsValid() && Module.IsValid()) Owner->NextMode(Module.Get()); }
void UScriptNetModuleHandler::OnPress()  { if (Module.IsValid()) Module->UserPress(); }
void UScriptNetModuleHandler::OnToggle(bool bChecked) { if (Module.IsValid()) Module->UserSetValue(bChecked ? 1.f : 0.f); }
void UScriptNetModuleHandler::OnKnob(float Value)     { if (Module.IsValid()) Module->UserSetValue(Value); }

// ------------------------------------------------------------------ Hilfen

namespace
{
	UTextBlock* MakeText(UWidgetTree* Tree, const FString& S, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(S));
		T->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		T->SetColorAndOpacity(FSlateColor(Color));
		return T;
	}

	UButton* MakeButton(UWidgetTree* Tree, const FString& Label, const FLinearColor& Color, int32 Size = 13)
	{
		UButton* B = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		B->SetBackgroundColor(Color);
		UTextBlock* T = MakeText(Tree, Label, Size, FLinearColor::White);
		T->SetJustification(ETextJustify::Center);
		B->AddChild(T);
		return B;
	}

	UBorder* MakeBox(UWidgetTree* Tree, const FLinearColor& Color, float Pad)
	{
		UBorder* B = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		B->SetBrushColor(Color);
		B->SetPadding(FMargin(Pad));
		return B;
	}

	USizeBox* Fixed(UWidgetTree* Tree, UWidget* Child, float Width)
	{
		USizeBox* S = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		S->SetWidthOverride(Width);
		S->AddChild(Child);
		return S;
	}

	const FLinearColor ColBg(0.015f, 0.018f, 0.022f, 0.97f);
	const FLinearColor ColRow(0.06f, 0.065f, 0.075f, 1.f);
	const FLinearColor ColOrange(0.98f, 0.5f, 0.08f);
}

// ------------------------------------------------------------------ Aufbau

UScriptNetConsoleWidget::UScriptNetConsoleWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	mUseKeyboard = true;
	mUseMouse = true;
	mHideCursorDuringCapture = false;
	mDisablePlayerActions = true;
	mDisableBuildGunActions = true;
}

bool UScriptNetConsoleWidget::Initialize()
{
	const bool bResult = Super::Initialize();
	SetDesiredHorizontalAlignment(HAlign_Center);
	SetDesiredVerticalAlignment(VAlign_Center);
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return bResult;
}

void UScriptNetConsoleWidget::BuildLayout()
{
	UWidgetTree* Tree = WidgetTree;

	USizeBox* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetWidthOverride(1150.f);
	Size->SetHeightOverride(760.f);
	Tree->RootWidget = Size;

	UBorder* Frame = MakeBox(Tree, ColBg, 18.f);
	Size->AddChild(Frame);
	UVerticalBox* Column = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Frame->AddChild(Column);

	UHorizontalBox* Header = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TitleText = MakeText(Tree, TEXT("PULT"), 22, ColOrange);
	Header->AddChildToHorizontalBox(TitleText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	CloseButton = MakeButton(Tree, TEXT("  X  "), FLinearColor(0.5f, 0.1f, 0.1f), 14);
	Header->AddChildToHorizontalBox(CloseButton);
	Column->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	InfoText = MakeText(Tree, TEXT(""), 13, FLinearColor(0.75f, 0.75f, 0.75f));
	InfoText->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(InfoText)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	List = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	Column->AddChildToVerticalBox(List)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
}

void UScriptNetConsoleWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (CloseButton) CloseButton->OnClicked.AddUniqueDynamic(this, &UScriptNetConsoleWidget::OnCloseClicked);
	Console = Cast<AScriptNetConsole>(mInteractObject);
	RebuildList();
}

void UScriptNetConsoleWidget::OnCloseClicked() { OnEscapePressed(); }

void UScriptNetConsoleWidget::RebuildList()
{
	if (!List || !WidgetTree) return;
	List->ClearChildren();
	Handlers.Reset();
	LiveTexts.Reset();
	LiveModules.Reset();

	AScriptNetConsole* C = Console.Get();
	if (!C) return;
	UWidgetTree* Tree = WidgetTree;

	TArray<AScriptNetConsole*> Chain;
	C->GetChain(Chain);
	TArray<AScriptNetModule*> Mods;
	C->GetChainModules(Mods);
	LastModuleCount = Mods.Num();
	const TArray<AScriptNetAdapter*> Adapters = C->GetNetworkAdapters();
	const bool bComputer = C->GetNetwork().HasComputer();

	if (TitleText)
	{
		TitleText->SetText(FText::FromString(FString::Printf(TEXT("PULT  (%d Segment%s, %d Bauteile)"),
			Chain.Num(), Chain.Num() == 1 ? TEXT("") : TEXT("e"), Mods.Num())));
	}
	if (InfoText)
	{
		FString Info = TEXT("Bauteile mit der Bauwaffe frei auf die Pultflaeche setzen. Hier jedes Bauteil mit einem Netzwerk-Adapter verknuepfen (< >) "
			"- dann zeigt bzw. steuert es die Maschine automatisch. Ohne Verknuepfung steuert dein Skript das Bauteil.");
		Info += FString::Printf(TEXT("\n%d Adapter im Netzwerk."), Adapters.Num());
		if (!bComputer) Info += TEXT("  ACHTUNG: kein Computer im Netzwerk!");
		InfoText->SetText(FText::FromString(Info));
	}

	if (Mods.Num() == 0)
	{
		List->AddChild(MakeText(Tree, TEXT("Noch keine Bauteile auf dem Pult. Bau Knoepfe, Schalter, Regler, Bildschirme oder Lampen und setz sie auf die Flaeche."), 15, FLinearColor(0.6f, 0.6f, 0.6f)));
		return;
	}

	for (int32 i = 0; i < Mods.Num(); ++i)
	{
		AScriptNetModule* M = Mods[i];
		UScriptNetModuleHandler* H = NewObject<UScriptNetModuleHandler>(this);
		H->Owner = this;
		H->Module = M;
		Handlers.Add(H);

		UBorder* Row = MakeBox(Tree, ColRow, 6.f);
		UHorizontalBox* Box = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Row->AddChild(Box);

		// Typ
		Box->AddChildToHorizontalBox(Fixed(Tree, MakeText(Tree, FString::Printf(TEXT("%d  %s"), i + 1, *M->GetTypeName()), 14, FLinearColor::White), 190.f))
			->SetVerticalAlignment(VAlign_Center);

		// Ziel
		UButton* Prev = MakeButton(Tree, TEXT(" < "), FLinearColor(0.2f, 0.2f, 0.25f));
		Prev->OnClicked.AddDynamic(H, &UScriptNetModuleHandler::OnPrev);
		Box->AddChildToHorizontalBox(Prev)->SetPadding(FMargin(2.f, 0.f));
		AScriptNetAdapter* Bound = M->GetBinding();
		UTextBlock* Target = MakeText(Tree, Bound ? Bound->GetLabel() : FString(TEXT("(Skript)")), 13,
			Bound ? FLinearColor(0.4f, 1.f, 0.5f) : FLinearColor(0.75f, 0.75f, 0.75f));
		Box->AddChildToHorizontalBox(Fixed(Tree, Target, 250.f))->SetVerticalAlignment(VAlign_Center);
		UButton* Next = MakeButton(Tree, TEXT(" > "), FLinearColor(0.2f, 0.2f, 0.25f));
		Next->OnClicked.AddDynamic(H, &UScriptNetModuleHandler::OnNext);
		Box->AddChildToHorizontalBox(Next)->SetPadding(FMargin(2.f, 0.f));

		// Anzeigeart
		const TArray<FString> Modes = AScriptNetModule::GetModeNames(M->GetModuleType());
		if (Bound && Modes.Num() > 0)
		{
			UButton* ModeBtn = MakeButton(Tree, Modes[FMath::Clamp(M->GetBindingMode(), 0, Modes.Num() - 1)], FLinearColor(0.35f, 0.22f, 0.05f), 12);
			ModeBtn->SetIsEnabled(Modes.Num() > 1);
			ModeBtn->OnClicked.AddDynamic(H, &UScriptNetModuleHandler::OnMode);
			Box->AddChildToHorizontalBox(Fixed(Tree, ModeBtn, 170.f))->SetPadding(FMargin(6.f, 0.f));
		}
		else
		{
			Box->AddChildToHorizontalBox(Fixed(Tree, MakeText(Tree, TEXT(""), 12, FLinearColor::White), 170.f))->SetPadding(FMargin(6.f, 0.f));
		}

		// Bedienen / Anzeige
		UWidget* Control = nullptr;
		switch (M->GetModuleType())
		{
		case AScriptNetModule::Button:
		{
			UButton* Btn = MakeButton(Tree, TEXT("DRUECKEN"), FLinearColor(0.6f, 0.08f, 0.06f));
			Btn->OnClicked.AddDynamic(H, &UScriptNetModuleHandler::OnPress);
			Control = Btn;
			break;
		}
		case AScriptNetModule::Switch:
		{
			UCheckBox* Check = Tree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass());
			Check->SetIsChecked(M->GetValue() > 0.5f);
			Check->OnCheckStateChanged.AddDynamic(H, &UScriptNetModuleHandler::OnToggle);
			Control = Check;
			break;
		}
		case AScriptNetModule::Knob:
		{
			USlider* Slider = Tree->ConstructWidget<USlider>(USlider::StaticClass());
			Slider->SetMinValue(0.f);
			Slider->SetMaxValue(1.f);
			Slider->SetValue(M->GetValue());
			Slider->SetSliderHandleColor(ColOrange);
			Slider->OnValueChanged.AddDynamic(H, &UScriptNetModuleHandler::OnKnob);
			Control = Slider;
			break;
		}
		default:
		{
			UTextBlock* Live = MakeText(Tree, M->GetText().Replace(TEXT("\n"), TEXT("  ")), 13, M->GetColor());
			Live->SetFont(FCoreStyle::GetDefaultFontStyle("Mono", 13));
			LiveTexts.Add(Live);
			LiveModules.Add(M);
			Control = Live;
			break;
		}
		}
		UHorizontalBoxSlot* CS = Box->AddChildToHorizontalBox(Control);
		CS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CS->SetVerticalAlignment(VAlign_Center);

		List->AddChild(Row);
		if (UPanelSlot* PS = Row->Slot)
		{
			if (UScrollBoxSlot* SS = Cast<UScrollBoxSlot>(PS)) SS->SetPadding(FMargin(0.f, 2.f));
		}
	}
}

void UScriptNetConsoleWidget::UpdateLive()
{
	for (int32 i = 0; i < LiveTexts.Num(); ++i)
	{
		AScriptNetModule* M = LiveModules.IsValidIndex(i) ? LiveModules[i].Get() : nullptr;
		if (!M || !LiveTexts[i]) continue;
		LiveTexts[i]->SetText(FText::FromString(M->GetText().Replace(TEXT("\n"), TEXT("  "))));
		LiveTexts[i]->SetColorAndOpacity(FSlateColor(M->GetModuleType() == AScriptNetModule::Lamp ? M->GetColor() : M->GetColor()));
	}
}

void UScriptNetConsoleWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshTimer += InDeltaTime;
	if (RefreshTimer < 0.3f) return;
	RefreshTimer = 0.f;

	AScriptNetConsole* C = Console.Get();
	if (!C) return;
	TArray<AScriptNetModule*> Mods;
	C->GetChainModules(Mods);
	if (Mods.Num() != LastModuleCount) { RebuildList(); return; }
	UpdateLive();
}

void UScriptNetConsoleWidget::CycleTarget(AScriptNetModule* Module, int32 Dir)
{
	AScriptNetConsole* C = Console.Get();
	if (!C || !Module) return;
	const TArray<AScriptNetAdapter*> Adapters = C->GetNetworkAdapters();
	const int32 Index = Adapters.IndexOfByKey(Module->GetBinding()); // -1 = Skript
	const int32 Count = Adapters.Num() + 1;
	const int32 Pos = (Index + 1 + Dir + Count) % Count;
	Module->SetBinding(Pos == 0 ? nullptr : Adapters[Pos - 1]);
	RebuildList();
}

void UScriptNetConsoleWidget::NextMode(AScriptNetModule* Module)
{
	if (!Module) return;
	Module->SetBindingMode(Module->GetBindingMode() + 1);
	RebuildList();
}
