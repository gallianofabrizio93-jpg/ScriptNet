#include "ScriptNetComputerWidget.h"
#include "ScriptNetComputer.h"
#include "ScriptNetAdapter.h"
#include "ScriptNetNetwork.h"
#include "ScriptNetTemplates.h"
#include "ScriptNetLoc.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/MultiLineEditableText.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Text/SMultiLineEditableText.h"
#include "Framework/Text/TextLayout.h"
#include "Buildables/FGBuildable.h"

namespace
{
	const FLinearColor ColOrange(0.98f, 0.55f, 0.1f);
	const FLinearColor ColGreen(0.2f, 1.f, 0.3f);
	const FLinearColor ColRed(1.f, 0.25f, 0.15f);
	const FLinearColor ColGrey(0.35f, 0.38f, 0.4f);
	const FLinearColor ColTab(0.08f, 0.1f, 0.13f);
	const FLinearColor ColTabActive(0.75f, 0.4f, 0.05f);
	const FLinearColor ColLampOff(0.06f, 0.07f, 0.08f, 1.f);

	UButton* MakeButton(UWidgetTree* Tree, const FString& Label, const FLinearColor& Color, UTextBlock** OutText = nullptr, int32 FontSize = 0)
	{
		UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		Button->SetBackgroundColor(Color);
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(FText::FromString(Label));
		Text->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		if (FontSize > 0) Text->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", FontSize));
		Button->AddChild(Text);
		if (OutText) *OutText = Text;
		return Button;
	}

	void AddToRow(UHorizontalBox* Row, UWidget* Widget, bool bFill = false)
	{
		UHorizontalBoxSlot* HSlot = Row->AddChildToHorizontalBox(Widget);
		HSlot->SetPadding(FMargin(4.f, 0.f));
		HSlot->SetVerticalAlignment(VAlign_Center);
		if (bFill)
		{
			HSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
	}

	UTextBlock* MakeLabel(UWidgetTree* Tree, const FString& Label, const FLinearColor& Color, int32 FontSize = 12)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(Label));
		T->SetColorAndOpacity(FSlateColor(Color));
		T->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", FontSize));
		return T;
	}

	/** Eingabefeld gut lesbar: weisser Grund, schwarze Schrift */
	void StyleEntry(UEditableTextBox* Entry)
	{
		if (!Entry) return;
		FEditableTextBoxStyle St = Entry->WidgetStyle;
		St.SetForegroundColor(FSlateColor(FLinearColor::Black));
		St.SetFocusedForegroundColor(FSlateColor(FLinearColor::Black));
		St.SetBackgroundColor(FSlateColor(FLinearColor::White));
		St.TextStyle.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 14));
		Entry->WidgetStyle = St;
	}

	UBorder* MakeLamp(UWidgetTree* Tree, UHorizontalBox* Row)
	{
		USizeBox* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(16.f);
		Box->SetHeightOverride(16.f);
		UBorder* Lamp = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Lamp->SetBrushColor(ColLampOff);
		Box->AddChild(Lamp);
		AddToRow(Row, Box);
		return Lamp;
	}

	/** Das eigentliche Slate-Textfeld hinter dem Editor (fuer Einfuegen an der Schreibmarke und Zeilensprung) */
	TSharedPtr<SMultiLineEditableText> SlateOf(UMultiLineEditableText* Box)
	{
		TSharedPtr<SWidget> W = Box ? Box->GetCachedWidget() : TSharedPtr<SWidget>();
		if (!W.IsValid() || W->GetType() != FName(TEXT("SMultiLineEditableText"))) return TSharedPtr<SMultiLineEditableText>();
		return StaticCastSharedPtr<SMultiLineEditableText>(W);
	}

	void GoToLine(UMultiLineEditableText* Box, int32 Line)
	{
		TSharedPtr<SMultiLineEditableText> E = SlateOf(Box);
		if (!E.IsValid() || Line <= 0) return;
		const FTextLocation Loc(Line - 1, 0);
		E->GoTo(Loc);
		E->ScrollTo(Loc);
	}

	const TCHAR* const HelpText = TEXT(
		"ALLGEMEIN\n"
		"  print(text)                      Text ins Terminal\n"
		"  sleep(sekunden)                  warten\n"
		"  computer.time() / computer.clock()   Laufzeit / echte Uhrzeit\n"
		"  computer.stop()                  dieses Programm beenden\n"
		"\n"
		"NETZWERK\n"
		"  net.find([name])                 Geraete suchen (Liste)\n"
		"  net.adapters()                   alle Adapter: {nummer, name, ziel}\n"
		"  net.adapter(12)                  Gebaeude an Adapter A12\n"
		"  net.nick(\"name\")                 Geraet mit diesem Namen\n"
		"  net.group(\"kraftwerk nord\")      alle Geraete mit diesen Stichwoertern im Namen\n"
		"  net.send(wert, [kanal])          Nachricht an andere Computer\n"
		"\n"
		"GEBAEUDE\n"
		"  g:info()                         kind, name, product, status, rate, target, mw ...\n"
		"  g:items() / g:count(\"Ware\")      Inhalt / Anzahl einer Ware\n"
		"  g:slots()                        jedes belegte Fach einzeln {item, count}\n"
		"  g:setStandby(true)               Maschine anhalten\n"
		"  g:recipe() / g:setRecipe(name)   Rezept lesen / setzen\n"
		"  g:setPotential(150)              Uebertakten in Prozent\n"
		"  g:pos() / g:distance(anderes)    Ort / Abstand in Metern\n"
		"\n"
		"EREIGNISSE\n"
		"  event.pull([sekunden])           name, absender, wert, zusatz\n"
		"  event.listen(geraet, ...)        Zustandswechsel melden (Ereignis \"status\")\n"
		"  event.on(\"knopf\", function(name, absender, wert, zusatz) ... end)\n"
		"  event.every(2, function() ... end)   alle 2 Sekunden\n"
		"  event.loop()                     verteilt alles an event.on / event.every\n"
		"  Namen: knopf, schalter, regler, notaus, nachricht, fahrzeug, status, klick\n"
		"\n"
		"BILDSCHIRME\n"
		"  b:size()                         Spalten, Zeilen\n"
		"  b:hold() ... b:flush()           unsichtbar zeichnen, dann alles auf einmal zeigen\n"
		"  b:clear()\n"
		"  b:print(spalte, zeile, text, [farbe], [\"left\"/\"right\"/\"center\"], [hintergrund])\n"
		"  b:fillRect(spalte, zeile, breite, hoehe, farbe)\n"
		"  b:line(x1, y1, x2, y2, [farbe]) / b:box(x, y, b, h, [farbe], [gefuellt])\n"
		"  b:setScale(2)                    groessere Schrift\n"
		"  Antippen (E) meldet Ereignis \"klick\": wert = Spalte, zusatz = Zeile\n"
		"\n"
		"ZUEGE\n"
		"  net.trains() / net.stations() / net.tracks()\n"
		"  z:name() z:status() z:speed() z:pos() z:docked()\n"
		"  z:cargo() / z:wagons()           Ladung gesamt / je Fahrzeug\n"
		"  z:stops() z:setStops({...}) z:currentStop() z:setCurrentStop(n)\n"
		"  z:selfDriving() z:setSelfDriving(true)\n"
		"  signal:aspect() / signal:occupied()\n"
		"\n"
		"SPLITTER\n"
		"  w:setOutput(\"links\", \"Eisenplatte\")   Sonderwoerter: alles, nichts, rest, ueberlauf\n"
		"  w:outputs() / w:passed([ware])\n"
		"\n"
		"FARBEN\n"
		"  gruen gelb orange rot blau cyan weiss grau aus  oder  \"#rrggbb\"\n");

	const TCHAR* const HelpTextEn = TEXT(
		"GENERAL\n"
		"  print(text)                      write text to the terminal\n"
		"  sleep(seconds)                   wait\n"
		"  computer.time() / computer.clock()   run time / real clock\n"
		"  computer.stop()                  end this program\n"
		"\n"
		"NETWORK\n"
		"  net.find([name])                 find devices (list)\n"
		"  net.adapters()                   all adapters: {nummer, name, ziel}\n"
		"  net.adapter(12)                  building at adapter A12\n"
		"  net.nick(\"name\")                 device with this name\n"
		"  net.group(\"power north\")         all devices with these keywords in their name\n"
		"  net.send(value, [channel])       message to other computers\n"
		"\n"
		"BUILDINGS\n"
		"  g:info()                         kind, name, product, status, rate, target, mw ...\n"
		"  g:items() / g:count(\"item\")      contents / amount of one item\n"
		"  g:slots()                        every used slot {item, count}\n"
		"  g:setStandby(true)               pause the machine\n"
		"  g:recipe() / g:setRecipe(name)   read / set the recipe\n"
		"  g:setPotential(150)              overclock in percent\n"
		"  g:pos() / g:distance(other)      position / distance in meters\n"
		"\n"
		"EVENTS\n"
		"  event.pull([seconds])            name, sender, value, extra\n"
		"  event.listen(device, ...)        report state changes (event \"status\")\n"
		"  event.on(\"knopf\", function(name, sender, value, extra) ... end)\n"
		"  event.every(2, function() ... end)   every 2 seconds\n"
		"  event.loop()                     dispatches everything to event.on / event.every\n"
		"  Event names stay German:\n"
		"    knopf = button, schalter = switch, regler = knob, notaus = emergency stop,\n"
		"    nachricht = message, fahrzeug = vehicle, status = state change, klick = screen tap\n"
		"\n"
		"SCREENS\n"
		"  b:size()                         columns, rows\n"
		"  b:hold() ... b:flush()           draw hidden, then show everything at once\n"
		"  b:clear()\n"
		"  b:print(column, row, text, [color], [\"left\"/\"right\"/\"center\"], [background])\n"
		"  b:fillRect(column, row, width, height, color)\n"
		"  b:line(x1, y1, x2, y2, [color]) / b:box(x, y, w, h, [color], [filled])\n"
		"  b:setScale(2)                    larger text\n"
		"  Tapping (E) sends event \"klick\": value = column, extra = row\n"
		"\n"
		"TRAINS\n"
		"  net.trains() / net.stations() / net.tracks()\n"
		"  z:name() z:status() z:speed() z:pos() z:docked()\n"
		"  z:cargo() / z:wagons()           total cargo / per vehicle\n"
		"  z:stops() z:setStops({...}) z:currentStop() z:setCurrentStop(n)\n"
		"  z:selfDriving() z:setSelfDriving(true)\n"
		"  signal:aspect() / signal:occupied()\n"
		"  Status words: FAEHRT = driving, ANGEDOCKT = docked, GEPARKT = parked, ENTGLEIST = derailed\n"
		"\n"
		"SPLITTER\n"
		"  w:setOutput(\"links\", \"Iron Plate\")   sides: links = left, mitte = middle, rechts = right\n"
		"  special words: alles = everything, nichts = nothing, rest = the rest, ueberlauf = overflow\n"
		"  w:outputs() / w:passed([item])\n"
		"\n"
		"COLORS\n"
		"  gruen=green gelb=yellow orange rot=red blau=blue cyan weiss=white grau=grey aus=off\n"
		"  or \"#rrggbb\"\n");
}

// =========================================================== Helfer-Klassen

void UScriptNetPickHandler::OnTab()
{
	if (Owner.IsValid()) Owner->SelectTab(Index);
}

void UScriptNetPickHandler::OnDevice()
{
	if (Owner.IsValid()) Owner->InsertSnippet(Text);
}

// =========================================================== Aufbau

bool UScriptNetComputerWidget::Initialize()
{
	const bool bResult = Super::Initialize();
	// Fenster mittig statt bildschirmfuellend
	SetDesiredHorizontalAlignment(HAlign_Center);
	SetDesiredVerticalAlignment(VAlign_Center);
	// Nur wenn kein Widget-Blueprint mit eigenem Layout verwendet wird
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	return bResult;
}

void UScriptNetComputerWidget::BuildDefaultLayout()
{
	UWidgetTree* Tree = WidgetTree;

	USizeBox* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetWidthOverride(1380.f);
	Size->SetHeightOverride(820.f);
	Tree->RootWidget = Size;

	UBorder* Frame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetBrushColor(FLinearColor(0.02f, 0.025f, 0.03f, 0.97f));
	Frame->SetPadding(FMargin(14.f));
	Size->AddChild(Frame);

	UVerticalBox* Column = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Frame->AddChild(Column);

	// ---------- Kopfzeile: Titel, Lampen, Status, Schliessen
	UHorizontalBox* Header = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(Header, MakeLabel(Tree, TEXT("SCRIPTNET COMPUTER"), ColOrange, 16), true);
	RunLamp = MakeLamp(Tree, Header);
	StatusText = MakeLabel(Tree, SN_T("Gestoppt", "Stopped"), FLinearColor::White, 13);
	AddToRow(Header, StatusText);
	AddToRow(Header, Tree->ConstructWidget<USpacer>(USpacer::StaticClass()));
	ErrorLamp = MakeLamp(Tree, Header);
	UTextBlock* ErrLabel = nullptr;
	ErrorButton = MakeButton(Tree, SN_T("kein Fehler", "no error"), FLinearColor(0.1f, 0.1f, 0.1f), &ErrLabel, 12);
	ErrorText = ErrLabel;
	AddToRow(Header, ErrorButton);
	CloseButton = MakeButton(Tree, TEXT(" X "), FLinearColor(0.5f, 0.1f, 0.1f), nullptr, 14);
	AddToRow(Header, CloseButton);
	Column->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	// ---------- Reiter: Programme
	UHorizontalBox* Tabs = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	for (int32 i = 0; i < AScriptNetComputer::MaxPrograms; ++i)
	{
		UTextBlock* Label = nullptr;
		UButton* B = MakeButton(Tree, FString::Printf(TEXT("Programm %d"), i + 1), ColTab, &Label, 13);
		UScriptNetPickHandler* H = NewObject<UScriptNetPickHandler>(this);
		H->Owner = this;
		H->Index = i;
		B->OnClicked.AddDynamic(H, &UScriptNetPickHandler::OnTab);
		TabButtons.Add(B);
		TabLabels.Add(Label);
		TabHandlers.Add(H);
		UHorizontalBoxSlot* TSlot = Tabs->AddChildToHorizontalBox(B);
		TSlot->SetPadding(FMargin(0.f, 0.f, 3.f, 0.f));
	}
	AddTabButton = MakeButton(Tree, TEXT(" + "), FLinearColor(0.12f, 0.3f, 0.15f), nullptr, 13);
	AddToRow(Tabs, AddTabButton);
	AddToRow(Tabs, Tree->ConstructWidget<USpacer>(USpacer::StaticClass()), true);
	UTextBlock* LangLabel = nullptr;
	HelpLangButton = MakeButton(Tree, ScriptNetLoc::IsGerman() ? TEXT("English") : TEXT("Deutsch"), FLinearColor(0.15f, 0.25f, 0.4f), &LangLabel, 13);
	HelpLangLabel = LangLabel;
	HelpLangButton->SetVisibility(ESlateVisibility::Collapsed);
	AddToRow(Tabs, HelpLangButton);
	HelpButton = MakeButton(Tree, TEXT("Hilfe / Help"), FLinearColor(0.15f, 0.25f, 0.4f), nullptr, 13);
	AddToRow(Tabs, HelpButton);
	Column->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

	// ---------- Mitte: links Geraete, rechts Editor (oder Hilfe)
	UHorizontalBox* Middle = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	UBorder* DevFrame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	DevFrame->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	DevFrame->SetPadding(FMargin(6.f));
	USizeBox* DevSize = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	DevSize->SetWidthOverride(290.f);
	UVerticalBox* DevColumn = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	DevColumn->AddChildToVerticalBox(MakeLabel(Tree, SN_T("GERAETE  (Klick fuegt ein)", "DEVICES  (click to insert)"), ColOrange, 11))->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	UScrollBox* DevScroll = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	DeviceList = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	DevScroll->AddChild(DeviceList);
	DevColumn->AddChildToVerticalBox(DevScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	DevSize->AddChild(DevColumn);
	DevFrame->AddChild(DevSize);
	UHorizontalBoxSlot* DevSlot = Middle->AddChildToHorizontalBox(DevFrame);
	DevSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));

	// Code-Editor: dunkler Hintergrund, helle Festbreitenschrift
	UBorder* CodeFrame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	CodeFrame->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 1.f));
	CodeFrame->SetPadding(FMargin(10.f));
	UScrollBox* CodeScroll = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	CodeBox = Tree->ConstructWidget<UMultiLineEditableText>(UMultiLineEditableText::StaticClass());
	FSlateFontInfo CodeFont = FCoreStyle::GetDefaultFontStyle("Mono", 15);
	// Helle Schrift (Standard waere zu dunkel auf schwarzem Grund)
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	CodeBox->WidgetStyle.SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.95f, 0.88f)));
	CodeBox->WidgetStyle.SetFont(CodeFont);
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	CodeBox->SetFont(CodeFont);
	CodeBox->SetHintText(FText::FromString(SN_T("-- Lua-Code hier eingeben, z.B.\nprint(\"Hallo Fabrik\")", "-- Enter Lua code here, e.g.\nprint(\"Hello factory\")")));
	CodeScroll->AddChild(CodeBox);
	CodeFrame->AddChild(CodeScroll);
	CodeFrameWidget = CodeFrame;
	UHorizontalBoxSlot* CodeSlot = Middle->AddChildToHorizontalBox(CodeFrame);
	CodeSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Hilfe (liegt an derselben Stelle wie der Editor, anfangs unsichtbar)
	UBorder* HelpFrame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	HelpFrame->SetBrushColor(FLinearColor(0.01f, 0.03f, 0.06f, 1.f));
	HelpFrame->SetPadding(FMargin(10.f));
	UScrollBox* HelpScroll = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	UTextBlock* Help = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	bHelpEnglish = !ScriptNetLoc::IsGerman();
	Help->SetText(FText::FromString(bHelpEnglish ? HelpTextEn : HelpText));
	Help->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.9f, 1.f)));
	Help->SetFont(FCoreStyle::GetDefaultFontStyle("Mono", 13));
	HelpScroll->AddChild(Help);
	HelpBody = Help;
	HelpFrame->AddChild(HelpScroll);
	HelpFrame->SetVisibility(ESlateVisibility::Collapsed);
	HelpFrameWidget = HelpFrame;
	UHorizontalBoxSlot* HelpSlot = Middle->AddChildToHorizontalBox(HelpFrame);
	HelpSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UVerticalBoxSlot* MiddleSlot = Column->AddChildToVerticalBox(Middle);
	MiddleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	MiddleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	// ---------- Knopfleiste
	UHorizontalBox* Buttons = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(Buttons, MakeLabel(Tree, TEXT("Name:"), FLinearColor::White));
	NameBox = Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	StyleEntry(NameBox);
	USizeBox* NameSize = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	NameSize->SetWidthOverride(160.f);
	NameSize->AddChild(NameBox);
	AddToRow(Buttons, NameSize);
	RemoveTabButton = MakeButton(Tree, SN_T("Programm loeschen", "Delete program"), FLinearColor(0.3f, 0.1f, 0.1f), nullptr, 12);
	AddToRow(Buttons, RemoveTabButton);
	AddToRow(Buttons, Tree->ConstructWidget<USpacer>(USpacer::StaticClass()), true);
	AddToRow(Buttons, MakeLabel(Tree, SN_T("Datei:", "File:"), FLinearColor::White));
	FileNameBox = Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	FileNameBox->SetHintText(FText::FromString(SN_T("z.B. zentrallager (braucht SSD)", "e.g. mainstorage (needs SSD)")));
	StyleEntry(FileNameBox);
	USizeBox* FileSize = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	FileSize->SetWidthOverride(170.f);
	FileSize->AddChild(FileNameBox);
	AddToRow(Buttons, FileSize);
	LoadButton = MakeButton(Tree, SN_T("Laden", "Load"), FLinearColor(0.15f, 0.25f, 0.4f), nullptr, 14);
	AddToRow(Buttons, LoadButton);
	// Fertige Vorlagen
	TemplateBox = Tree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass());
	TemplateBox->AddOption(SN_T("Vorlage laden ...", "Load template ..."));
	for (const FScriptNetTemplate& T : ScriptNetTemplates::Get()) TemplateBox->AddOption(T.Title);
	TemplateBox->SetSelectedIndex(0);
	USizeBox* TplSize = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	TplSize->SetWidthOverride(250.f);
	TplSize->AddChild(TemplateBox);
	AddToRow(Buttons, TplSize);
	RunButton = MakeButton(Tree, TEXT("  Start  "), FLinearColor(0.1f, 0.4f, 0.15f), nullptr, 15);
	AddToRow(Buttons, RunButton);
	StopButton = MakeButton(Tree, SN_T("  Stopp  ", "  Stop  "), FLinearColor(0.45f, 0.12f, 0.1f), nullptr, 15);
	AddToRow(Buttons, StopButton);
	Column->AddChildToVerticalBox(Buttons)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	// ---------- Terminal
	UBorder* LogFrame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	LogFrame->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	LogFrame->SetPadding(FMargin(8.f));
	USizeBox* LogSize = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	LogSize->SetHeightOverride(190.f);
	LogScroll = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	LogText = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	LogText->SetColorAndOpacity(FSlateColor(FLinearColor(0.6f, 1.f, 0.6f)));
	LogText->SetFont(FCoreStyle::GetDefaultFontStyle("Mono", 12));
	LogText->SetAutoWrapText(true);
	LogScroll->AddChild(LogText);
	LogSize->AddChild(LogScroll);
	LogFrame->AddChild(LogSize);
	Column->AddChildToVerticalBox(LogFrame);
}

UScriptNetComputerWidget::UScriptNetComputerWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Maus und Tastatur an das Fenster geben (Mauszeiger sichtbar, Umsehen gesperrt)
	mUseKeyboard = true;
	mUseMouse = true;
	mHideCursorDuringCapture = false;
	mDisablePlayerActions = true;
	mDisableBuildGunActions = true;
}

void UScriptNetComputerWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (RunButton)   RunButton->OnClicked.AddUniqueDynamic(this, &UScriptNetComputerWidget::OnRunClicked);
	if (StopButton)  StopButton->OnClicked.AddUniqueDynamic(this, &UScriptNetComputerWidget::OnStopClicked);
	if (LoadButton)  LoadButton->OnClicked.AddUniqueDynamic(this, &UScriptNetComputerWidget::OnLoadClicked);
	if (CloseButton) CloseButton->OnClicked.AddUniqueDynamic(this, &UScriptNetComputerWidget::OnCloseClicked);
	if (AddTabButton)    AddTabButton->OnClicked.AddUniqueDynamic(this, &UScriptNetComputerWidget::OnAddTabClicked);
	if (RemoveTabButton) RemoveTabButton->OnClicked.AddUniqueDynamic(this, &UScriptNetComputerWidget::OnRemoveTabClicked);
	if (HelpButton)      HelpButton->OnClicked.AddUniqueDynamic(this, &UScriptNetComputerWidget::OnHelpClicked);
	if (HelpLangButton)  HelpLangButton->OnClicked.AddUniqueDynamic(this, &UScriptNetComputerWidget::OnHelpLangClicked);
	if (ErrorButton)     ErrorButton->OnClicked.AddUniqueDynamic(this, &UScriptNetComputerWidget::OnErrorClicked);
	if (TemplateBox) TemplateBox->OnSelectionChanged.AddUniqueDynamic(this, &UScriptNetComputerWidget::OnTemplateChosen);

	// Computer automatisch aus dem angeklickten Objekt holen
	if (!Computer.IsValid())
	{
		if (AScriptNetComputer* C = Cast<AScriptNetComputer>(mInteractObject))
		{
			SetComputer(C);
		}
	}
}

void UScriptNetComputerWidget::NativeDestruct()
{
	PushCodeToComputer(); // Code beim Schliessen behalten
	Super::NativeDestruct();
}

void UScriptNetComputerWidget::SetComputer(AScriptNetComputer* InComputer)
{
	Computer = InComputer;
	CurTab = 0;
	if (Computer.IsValid())
	{
		if (CodeBox) CodeBox->SetText(FText::FromString(Computer->GetProgramCode(CurTab)));
		if (NameBox) NameBox->SetText(FText::FromString(Computer->GetProgramName(CurTab)));
	}
	TabSig.Reset();
	RefreshTabs();
	RefreshDevices(true);
	RefreshLog(true);
}

void UScriptNetComputerWidget::PushCodeToComputer()
{
	if (!Computer.IsValid()) return;
	if (CodeBox) Computer->SetProgramCode(CurTab, CodeBox->GetText().ToString());
	if (NameBox) Computer->SetProgramName(CurTab, NameBox->GetText().ToString());
}

void UScriptNetComputerWidget::SelectTab(int32 Index)
{
	if (!Computer.IsValid() || Index < 0 || Index >= Computer->GetProgramCount()) return;
	PushCodeToComputer();
	CurTab = Index;
	if (CodeBox) CodeBox->SetText(FText::FromString(Computer->GetProgramCode(CurTab)));
	if (NameBox) NameBox->SetText(FText::FromString(Computer->GetProgramName(CurTab)));
	if (bHelp) OnHelpClicked();
	ShownErrorLine = 0;
	TabSig.Reset();
	RefreshTabs();
	RefreshStatus();
}

void UScriptNetComputerWidget::InsertSnippet(const FString& Text)
{
	if (bHelp) OnHelpClicked();
	if (!CodeBox) return;
	TSharedPtr<SMultiLineEditableText> E = SlateOf(CodeBox);
	if (E.IsValid())
	{
		E->InsertTextAtCursor(Text);
		CodeBox->SetKeyboardFocus();
	}
	else
	{
		CodeBox->SetText(FText::FromString(CodeBox->GetText().ToString() + Text));
	}
}

void UScriptNetComputerWidget::OnRunClicked()
{
	if (!Computer.IsValid()) return;
	PushCodeToComputer();
	Computer->StartProgram(CurTab);
	ShownErrorLine = 0;
	TabSig.Reset();
	RefreshLog(true);
}

void UScriptNetComputerWidget::OnStopClicked()
{
	if (!Computer.IsValid()) return;
	Computer->StopProgram(CurTab);
	TabSig.Reset();
	RefreshLog(true);
}

void UScriptNetComputerWidget::OnLoadClicked()
{
	if (!Computer.IsValid() || !FileNameBox) return;
	PushCodeToComputer();
	if (Computer->LoadCodeFromFile(FileNameBox->GetText().ToString(), CurTab) && CodeBox)
	{
		CodeBox->SetText(FText::FromString(Computer->GetProgramCode(CurTab)));
	}
	RefreshLog(true);
}

void UScriptNetComputerWidget::OnAddTabClicked()
{
	if (!Computer.IsValid()) return;
	PushCodeToComputer();
	const int32 New = Computer->AddProgram();
	if (New < 0)
	{
		Computer->AppendLog(ScriptNetLoc::IsGerman()
			? FString::Printf(TEXT("[Hinweis] Mehr als %d Programme gehen nicht."), AScriptNetComputer::MaxPrograms)
			: FString::Printf(TEXT("[Note] More than %d programs are not possible."), AScriptNetComputer::MaxPrograms));
		return;
	}
	CurTab = New;
	if (CodeBox) CodeBox->SetText(FText::GetEmpty());
	if (NameBox) NameBox->SetText(FText::FromString(Computer->GetProgramName(CurTab)));
	TabSig.Reset();
	RefreshTabs();
	RefreshStatus();
}

void UScriptNetComputerWidget::OnRemoveTabClicked()
{
	if (!Computer.IsValid()) return;
	if (Computer->GetProgramCount() <= 1)
	{
		Computer->AppendLog(SN_T("[Hinweis] Das letzte Programm bleibt. Zum Leeren einfach den Code loeschen.", "[Note] The last program stays. To empty it, just delete the code."));
		return;
	}
	Computer->RemoveProgram(CurTab);
	CurTab = FMath::Clamp(CurTab, 0, Computer->GetProgramCount() - 1);
	if (CodeBox) CodeBox->SetText(FText::FromString(Computer->GetProgramCode(CurTab)));
	if (NameBox) NameBox->SetText(FText::FromString(Computer->GetProgramName(CurTab)));
	TabSig.Reset();
	RefreshTabs();
	RefreshStatus();
}

void UScriptNetComputerWidget::OnHelpClicked()
{
	bHelp = !bHelp;
	if (CodeFrameWidget) CodeFrameWidget->SetVisibility(bHelp ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	if (HelpFrameWidget) HelpFrameWidget->SetVisibility(bHelp ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (HelpButton) HelpButton->SetBackgroundColor(bHelp ? ColTabActive : FLinearColor(0.15f, 0.25f, 0.4f));
	if (HelpLangButton) HelpLangButton->SetVisibility(bHelp ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UScriptNetComputerWidget::OnHelpLangClicked()
{
	bHelpEnglish = !bHelpEnglish;
	if (HelpBody) HelpBody->SetText(FText::FromString(bHelpEnglish ? HelpTextEn : HelpText));
	// der Knopf zeigt die Sprache, auf die man umschalten kann
	if (HelpLangLabel) HelpLangLabel->SetText(FText::FromString(bHelpEnglish ? TEXT("Deutsch") : TEXT("English")));
}

void UScriptNetComputerWidget::OnErrorClicked()
{
	if (!Computer.IsValid()) return;
	const int32 Line = Computer->GetProgramErrorLine(CurTab);
	if (Line <= 0) return;
	if (bHelp) OnHelpClicked();
	if (CodeBox)
	{
		CodeBox->SetKeyboardFocus();
		GoToLine(CodeBox, Line);
	}
}

void UScriptNetComputerWidget::OnCloseClicked()
{
	OnEscapePressed(); // schliesst das Fenster wie die Esc-Taste
}

void UScriptNetComputerWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	RefreshTimer += InDeltaTime;
	if (RefreshTimer >= 0.25f)
	{
		RefreshTimer = 0.f;
		RefreshLog(false);
		RefreshTabs();
	}
	DeviceTimer += InDeltaTime;
	if (DeviceTimer >= 2.f)
	{
		RefreshDevices(false);
	}
}

// =========================================================== Anzeige

void UScriptNetComputerWidget::RefreshTabs()
{
	if (!Computer.IsValid()) return;
	const int32 Count = Computer->GetProgramCount();
	FString Sig = FString::Printf(TEXT("%d|%d|"), Count, CurTab);
	for (int32 i = 0; i < Count; ++i)
	{
		Sig += Computer->GetProgramName(i);
		Sig += Computer->IsProgramRunning(i) ? TEXT("+") : (Computer->GetProgramError(i).IsEmpty() ? TEXT("-") : TEXT("!"));
	}
	if (Sig == TabSig) return;
	TabSig = Sig;

	for (int32 i = 0; i < TabButtons.Num(); ++i)
	{
		UButton* B = TabButtons[i];
		if (!B) continue;
		if (i >= Count)
		{
			B->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		B->SetVisibility(ESlateVisibility::Visible);
		B->SetBackgroundColor(i == CurTab ? ColTabActive : ColTab);
		const bool bRun = Computer->IsProgramRunning(i);
		const bool bErr = !bRun && !Computer->GetProgramError(i).IsEmpty();
		if (TabLabels.IsValidIndex(i) && TabLabels[i])
		{
			TabLabels[i]->SetText(FText::FromString(FString::Printf(TEXT(" %s %s "), *Computer->GetProgramName(i), bRun ? SN_T("[an]", "[on]") : (bErr ? TEXT("[!]") : TEXT("")))));
			TabLabels[i]->SetColorAndOpacity(FSlateColor(bRun ? ColGreen : (bErr ? ColRed : FLinearColor::White)));
		}
	}
	if (AddTabButton) AddTabButton->SetVisibility(Count < AScriptNetComputer::MaxPrograms ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	RefreshStatus();
}

void UScriptNetComputerWidget::RefreshStatus()
{
	if (!Computer.IsValid()) return;
	const bool bRunning = Computer->IsProgramRunning(CurTab);
	const FString Error = Computer->GetProgramError(CurTab);
	const int32 Line = Computer->GetProgramErrorLine(CurTab);
	if (StatusText)
	{
		const int32 All = Computer->CountRunning();
		StatusText->SetText(FText::FromString(ScriptNetLoc::IsGerman()
			? FString::Printf(TEXT("%s  (%d von %d Programmen laufen)"), bRunning ? TEXT("Laeuft") : TEXT("Gestoppt"), All, Computer->GetProgramCount())
			: FString::Printf(TEXT("%s  (%d of %d programs running)"), bRunning ? TEXT("Running") : TEXT("Stopped"), All, Computer->GetProgramCount())));
		StatusText->SetColorAndOpacity(FSlateColor(bRunning ? ColGreen : FLinearColor(0.8f, 0.8f, 0.8f)));
	}
	if (RunLamp) RunLamp->SetBrushColor(bRunning ? ColGreen : ColLampOff);
	const bool bError = !bRunning && !Error.IsEmpty();
	if (ErrorLamp) ErrorLamp->SetBrushColor(bError ? ColRed : ColLampOff);
	if (ErrorText)
	{
		ErrorText->SetText(FText::FromString(!bError ? FString(SN_T("kein Fehler", "no error"))
			: (Line > 0 ? (ScriptNetLoc::IsGerman() ? FString::Printf(TEXT("FEHLER in Zeile %d  (Klick springt hin)"), Line) : FString::Printf(TEXT("ERROR in line %d  (click to jump)"), Line)) : FString(SN_T("FEHLER (siehe Terminal)", "ERROR (see terminal)")))));
		ErrorText->SetColorAndOpacity(FSlateColor(bError ? ColRed : ColGrey));
	}
	// neue Fehlerzeile: einmal automatisch hinspringen
	if (bError && Line > 0 && Line != ShownErrorLine)
	{
		ShownErrorLine = Line;
		if (!bHelp)
		{
			GoToLine(CodeBox, Line);
		}
	}
}

void UScriptNetComputerWidget::RefreshDevices(bool bForce)
{
	DeviceTimer = 0.f;
	if (!Computer.IsValid() || !DeviceList) return;
	const FScriptNetNetworkView& N = Computer->GetNetwork();
	TArray<AScriptNetAdapter*> Adapters;
	N.GetDevices(Adapters);
	Adapters.Sort([](const AScriptNetAdapter& A, const AScriptNetAdapter& B) { return A.GetNumber() < B.GetNumber(); });

	struct FEntry { FString Label; FString Snippet; bool bNamed = false; };
	TArray<FEntry> Entries;
	for (AScriptNetAdapter* A : Adapters)
	{
		if (!A) continue;
		AFGBuildable* T = A->GetTarget();
		FScriptNetInfo I;
		if (T) ScriptNetStats::GetInfo(T, I, 0.f);
		const FString Nick = T ? Computer->GetNickOf(T) : FString();
		FEntry E;
		const FString What = !T ? FString(SN_T("(frei)", "(free)")) : ((I.Product.IsEmpty() || I.Product == TEXT("MW")) ? I.Name : I.Product);
		E.bNamed = !Nick.IsEmpty();
		E.Label = E.bNamed ? FString::Printf(TEXT("A%d  %s  \"%s\""), A->GetNumber(), *What.Left(16), *Nick.Left(18))
			: FString::Printf(TEXT("A%d  %s"), A->GetNumber(), *What.Left(30));
		E.Snippet = E.bNamed ? FString::Printf(TEXT("net.nick(\"%s\")"), *Nick) : FString::Printf(TEXT("net.adapter(%d)"), A->GetNumber());
		Entries.Add(E);
	}
	FString Sig;
	for (const FEntry& E : Entries) { Sig += E.Label; Sig += TEXT(";"); }
	if (!bForce && Sig == DeviceSig) return;
	DeviceSig = Sig;

	DeviceList->ClearChildren();
	DeviceHandlers.Reset();
	if (Entries.Num() == 0)
	{
		DeviceList->AddChildToVerticalBox(MakeLabel(WidgetTree, SN_T("Keine Adapter im Netzwerk", "No adapters in the network"), ColGrey, 11));
		return;
	}
	for (int32 i = 0; i < Entries.Num() && i < 300; ++i)
	{
		UTextBlock* Label = nullptr;
		UButton* B = MakeButton(WidgetTree, Entries[i].Label, FLinearColor(0.05f, 0.06f, 0.08f), &Label, 10);
		if (Label) Label->SetColorAndOpacity(FSlateColor(Entries[i].bNamed ? FLinearColor(1.f, 0.85f, 0.2f) : FLinearColor(0.85f, 0.88f, 0.9f)));
		UScriptNetPickHandler* H = NewObject<UScriptNetPickHandler>(this);
		H->Owner = this;
		H->Index = i;
		H->Text = Entries[i].Snippet;
		B->OnClicked.AddDynamic(H, &UScriptNetPickHandler::OnDevice);
		DeviceHandlers.Add(H);
		DeviceList->AddChildToVerticalBox(B)->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
	}
}

void UScriptNetComputerWidget::RefreshLog(bool bForce)
{
	if (!Computer.IsValid()) return;
	RefreshStatus();

	const int32 Version = Computer->GetLogVersion();
	if (!bForce && Version == LastLogVersion) return;
	LastLogVersion = Version;

	if (LogText)
	{
		const TArray<FString> Lines = Computer->GetLog();
		const int32 Start = FMath::Max(0, Lines.Num() - VisibleLogLines);
		FString Joined;
		for (int32 i = Start; i < Lines.Num(); ++i)
		{
			Joined += Lines[i];
			Joined += TEXT("\n");
		}
		LogText->SetText(FText::FromString(Joined));
		if (LogScroll)
		{
			LogScroll->ScrollToEnd();
		}
	}
}

void UScriptNetComputerWidget::OnTemplateChosen(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	for (const FScriptNetTemplate& T : ScriptNetTemplates::Get())
	{
		if (T.Title == SelectedItem && CodeBox)
		{
			CodeBox->SetText(FText::FromString(T.Code));
			PushCodeToComputer();
			if (Computer.IsValid()) Computer->AppendLog(FString(SN_T("[Vorlage geladen] ", "[Template loaded] ")) + T.Title);
			break;
		}
	}
	if (TemplateBox) TemplateBox->SetSelectedIndex(0);
}
