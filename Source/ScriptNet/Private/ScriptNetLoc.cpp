#include "ScriptNetLoc.h"

#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"
#include "UObject/TextProperty.h"
#include "UObject/UObjectGlobals.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	struct FPair
	{
		const TCHAR* De;
		const TCHAR* En;
	};

	// Anzeigenamen und Beschreibungen: links Deutsch (so stehen sie in den Assets), rechts Englisch
	const FPair Pairs[] = {
		{ TEXT("Programmierbarer Splitter mit Netzwerkbuchse. Per Skript: splitter:setOutput(\"links\", \"Eisenplatte\"). Ausgaenge von der Eingangsseite gesehen: links, mitte, rechts."),
		  TEXT("Programmable splitter with a network socket. By script: splitter:setOutput(\"links\", \"Iron Plate\"). Outputs seen from the input side: links (left), mitte (middle), rechts (right).") },
		{ TEXT("Merger mit Netzwerkbuchse. Per Skript: merger:setPriority(\"links\", 1) - 1 = dieser Eingang zuerst. Eingaenge in Flussrichtung gesehen: links, mitte, rechts."),
		  TEXT("Merger with a network socket. By script: merger:setPriority(\"links\", 1) - 1 = this input first. Inputs seen in flow direction: links (left), mitte (middle), rechts (right).") },
		{ TEXT("ScriptNet Netzwerkkabel"),
		  TEXT("ScriptNet Network Cable") },
		{ TEXT("Verbindet Computer, Gehaeuse, Schaltpulte, Adapter und Verteiler. Passt nur an Netzwerkbuchsen."),
		  TEXT("Connects computers, hardware cases, control panels, adapters and poles. Fits network sockets only.") },
		{ TEXT("ScriptNet Handcomputer"),
		  TEXT("ScriptNet Hand-held Computer") },
		{ TEXT("Tablet fuer den Handplatz. Zeigt, worauf du zielst: Name, Adapter-Nummer, Netzwerk und Zustand der Maschine."),
		  TEXT("Tablet for your hand slot. Shows what you aim at: name, adapter number, network and machine state.") },
		{ TEXT("Schaltet Computer, Hardware-Gehaeuse, Schaltpulte, Netzwerkkabel, Adapter, Verteiler und alle Bauteile frei."),
		  TEXT("Unlocks computers, hardware cases, control panels, network cables, adapters, poles and all parts.") },
		{ TEXT("ScriptNet Hardware-Gehaeuse"),
		  TEXT("ScriptNet Hardware Case") },
		{ TEXT("Server-Rack fuer CPU, RAM, Grafikkarte und SSD."),
		  TEXT("Server rack for CPU, RAM, graphics card and SSD.") },
		{ TEXT("ScriptNet Schaltpult"),
		  TEXT("ScriptNet Control Panel") },
		{ TEXT("Modulares Bedienpult fuer deine Skripte."),
		  TEXT("Modular control panel for your scripts.") },
		{ TEXT("ScriptNet Wand-Schaltpult"),
		  TEXT("ScriptNet Wall Control Panel") },
		{ TEXT("Hochkant stehendes Bedienpult mit 16 Plaetzen."),
		  TEXT("Upright control panel with 16 slots.") },
		{ TEXT("ScriptNet Netzwerk-Adapter"),
		  TEXT("ScriptNet Network Adapter") },
		{ TEXT("Koppelt eine Maschine an das ScriptNet-Netzwerk."),
		  TEXT("Connects a machine to the ScriptNet network.") },
		{ TEXT("ScriptNet Netzwerk-Verteiler"),
		  TEXT("ScriptNet Network Pole") },
		{ TEXT("Mast fuer Netzwerkkabel."),
		  TEXT("Pole for network cables.") },
		{ TEXT("ScriptNet WLAN-Antenne"),
		  TEXT("ScriptNet Wireless Antenna") },
		{ TEXT("Kabellose Verbindung zwischen ScriptNet-Netzwerken."),
		  TEXT("Wireless link between ScriptNet networks.") },
		{ TEXT("ScriptNet Netzwerk-Wandhalter"),
		  TEXT("ScriptNet Network Wall Mount") },
		{ TEXT("Halter zum Verlegen von Netzwerkkabeln an Waenden und Decken."),
		  TEXT("Mount for running network cables along walls and ceilings.") },
		{ TEXT("Verbindet zwei getrennte ScriptNet-Netzwerke fuer Nachrichten."),
		  TEXT("Links two separate ScriptNet networks for messages.") },
		{ TEXT("ScriptNet Lautsprecher"),
		  TEXT("ScriptNet Speaker") },
		{ TEXT("Lautsprecher fuer Signaltoene und Alarm."),
		  TEXT("Speaker for signal tones and alarms.") },
		{ TEXT("ScriptNet Kleinst-Computer"),
		  TEXT("ScriptNet Micro Computer") },
		{ TEXT("Kleiner Computer mit fest eingebauter Hardware."),
		  TEXT("Small computer with built-in hardware.") },
		{ TEXT("ScriptNet Signalmast"),
		  TEXT("ScriptNet Signal Tower") },
		{ TEXT("Farbige Signalleuchte fuer das ScriptNet-Netzwerk."),
		  TEXT("Coloured signal light for the ScriptNet network.") },
		{ TEXT("ScriptNet Fahrzeug-Scanner"),
		  TEXT("ScriptNet Vehicle Scanner") },
		{ TEXT("Erkennt Fahrzeuge in der Naehe."),
		  TEXT("Detects vehicles nearby.") },
		{ TEXT("ScriptNet Pult-Segment"),
		  TEXT("ScriptNet Panel Segment") },
		{ TEXT("Schraeges Pult-Segment (1 m) fuer frei platzierbare Bauteile."),
		  TEXT("Slanted panel segment (1 m) for freely placed panel parts.") },
		{ TEXT("ScriptNet Wand-Pult-Segment"),
		  TEXT("ScriptNet Wall Panel Segment") },
		{ TEXT("Senkrechtes Pult-Segment (1 m) fuer frei platzierbare Bauteile."),
		  TEXT("Upright panel segment (1 m) for freely placed panel parts.") },
		{ TEXT("ScriptNet Grosser Bildschirm"),
		  TEXT("ScriptNet Large Screen") },
		{ TEXT("Grosser Bildschirm fuer Produktionsuebersichten."),
		  TEXT("Large screen that shows what your scripts draw.") },
		{ TEXT("Programmierbarer Lua-Computer. Steuert Lager, Maschinen, Strom und Zuege per Skript."),
		  TEXT("Programmable Lua computer. Controls storage, machines, power and trains by script.") },
		{ TEXT("Schaltet den programmierbaren ScriptNet Computer frei."),
		  TEXT("Unlocks the programmable ScriptNet Computer.") },
		{ TEXT("Prozessor fuer das Hardware-Gehaeuse. Jede CPU laesst Skripte schneller laufen."),
		  TEXT("Processor for the hardware case. Every CPU makes scripts run faster.") },
		{ TEXT("ScriptNet RAM-Riegel"),
		  TEXT("ScriptNet RAM Module") },
		{ TEXT("Arbeitsspeicher: jeder Riegel gibt Skripten 16 MB mehr Speicher."),
		  TEXT("Memory: every module gives scripts 16 MB more memory.") },
		{ TEXT("ScriptNet Grafikkarte"),
		  TEXT("ScriptNet Graphics Card") },
		{ TEXT("Steuert Bildschirme: jede Grafikkarte versorgt 2 Schaltpulte."),
		  TEXT("Drives displays: every graphics card serves 2 control panels.") },
		{ TEXT("Speicher fuer Skriptdateien und dauerhafte Daten (200 Eintraege je SSD)."),
		  TEXT("Storage for script files and permanent data (200 entries per SSD).") },
		{ TEXT("Pult-Knopf"),
		  TEXT("Panel Button") },
		{ TEXT("Druckknopf fuer das Schaltpult."),
		  TEXT("Push button for the control panel.") },
		{ TEXT("Pult-Kippschalter"),
		  TEXT("Panel Switch") },
		{ TEXT("An/Aus-Schalter fuer das Schaltpult."),
		  TEXT("On/off switch for the control panel.") },
		{ TEXT("Pult-Drehregler"),
		  TEXT("Panel Knob") },
		{ TEXT("Stufenloser Regler fuer das Schaltpult."),
		  TEXT("Stepless knob for the control panel.") },
		{ TEXT("Pult-Mini-Bildschirm"),
		  TEXT("Panel Mini Screen") },
		{ TEXT("Kleiner Bildschirm fuer Werte und Temperaturen."),
		  TEXT("Small screen for values and temperatures.") },
		{ TEXT("Pult-Warnlampe"),
		  TEXT("Panel Warning Lamp") },
		{ TEXT("Farbige Signallampe fuer das Schaltpult."),
		  TEXT("Coloured signal lamp for the control panel.") },
		{ TEXT("Pult-Zahlenanzeige"),
		  TEXT("Panel Number Display") },
		{ TEXT("Pult-Zeigerinstrument"),
		  TEXT("Panel Gauge") },
		{ TEXT("Pult-Beschriftungsschild"),
		  TEXT("Panel Label") },
		{ TEXT("Pult-Mini-Bildschirm klein"),
		  TEXT("Panel Mini Screen (small)") },
		{ TEXT("Pult-Not-Aus"),
		  TEXT("Panel Emergency Stop") },
		{ TEXT("Pult-Summer"),
		  TEXT("Panel Buzzer") },
		{ TEXT("Bauteil fuer das ScriptNet-Pult."),
		  TEXT("Part for the ScriptNet control panel.") },
		{ TEXT("Computer & Hardware"),
		  TEXT("Computers & Hardware") },
		{ TEXT("Netzwerk"),
		  TEXT("Network") },
		{ TEXT("Pulte"),
		  TEXT("Control Panels") },
		{ TEXT("Pult-Bauteile"),
		  TEXT("Panel Parts") },
		{ TEXT("Bildschirme"),
		  TEXT("Screens") },
		{ TEXT("ScriptNet Grundlagen"),
		  TEXT("ScriptNet Basics") },
		{ TEXT("Schaltet Computer, Hardware-Gehaeuse, CPU, RAM, Netzwerkkabel, Adapter, Verteiler, Wandhalter und den Handcomputer frei."),
		  TEXT("Unlocks computer, hardware case, CPU, RAM, network cable, adapter, pole, wall mount and the hand-held computer.") },
		{ TEXT("ScriptNet Kontrollraum"),
		  TEXT("ScriptNet Control Room") },
		{ TEXT("Schaltet Schaltpulte mit allen Pult-Bauteilen, Signalmast und Lautsprecher frei."),
		  TEXT("Unlocks control panels with all panel parts, signal tower and speaker.") },
		{ TEXT("ScriptNet Logistik und Anzeige"),
		  TEXT("ScriptNet Logistics and Displays") },
		{ TEXT("Schaltet Splitter, Merger, grossen Bildschirm, Grafikkarte, SSD, Kleinst-Computer und Router frei."),
		  TEXT("Unlocks splitter, merger, large screen, graphics card, SSD, micro computer and router.") },
		{ TEXT("ScriptNet Fernverbindung"),
		  TEXT("ScriptNet Long Range") },
		{ TEXT("Schaltet WLAN-Antenne und Fahrzeug-Scanner frei."),
		  TEXT("Unlocks wireless antenna and vehicle scanner.") },
	};

	const TCHAR* const TextProps[] = { TEXT("mDisplayName"), TEXT("mDescription"), TEXT("mAbbreviatedDisplayName") };
}

bool ScriptNetLoc::IsGerman()
{
	const FCultureRef Culture = FInternationalization::Get().GetCurrentLanguage();
	return Culture->GetTwoLetterISOLanguageName().Equals(TEXT("de"), ESearchCase::IgnoreCase);
}

FString ScriptNetLoc::OtherLanguage(const FString& Text)
{
	for (const FPair& P : Pairs)
	{
		if (Text.Equals(P.De, ESearchCase::CaseSensitive)) return FString(P.En);
		if (Text.Equals(P.En, ESearchCase::CaseSensitive)) return FString(P.De);
	}
	return FString();
}

void ScriptNetLoc::ApplyToLoadedClasses()
{
	const bool bGerman = IsGerman();
	for (TObjectIterator<UClass> It; It; ++It)
	{
		UClass* Cls = *It;
		if (!Cls || !Cls->GetPathName().StartsWith(TEXT("/ScriptNet/"))) continue;
		const FString Name = Cls->GetName();
		if (Name.StartsWith(TEXT("SKEL_")) || Name.StartsWith(TEXT("REINST_"))) continue;
		UObject* CDO = Cls->GetDefaultObject(false);
		if (!CDO) continue;
		for (const TCHAR* PropName : TextProps)
		{
			FTextProperty* Prop = FindFProperty<FTextProperty>(Cls, PropName);
			if (!Prop) continue;
			const FString Cur = Prop->GetPropertyValue_InContainer(CDO).ToString();
			if (Cur.IsEmpty()) continue;
			for (const FPair& P : Pairs)
			{
				// von der einen in die andere Sprache (auch zurueck, falls die Spielsprache gewechselt wurde)
				const TCHAR* From = bGerman ? P.En : P.De;
				const TCHAR* To = bGerman ? P.De : P.En;
				if (Cur.Equals(From, ESearchCase::CaseSensitive))
				{
					Prop->SetPropertyValue_InContainer(CDO, FText::FromString(FString(To)));
					break;
				}
			}
		}
	}
}

void ScriptNetLoc::RegisterHooks()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddLambda([](UWorld* World)
	{
		ScriptNetLoc::ApplyToLoadedClasses();
		// Mod-Inhalte werden teils erst kurz nach dem Kartenstart geladen: spaeter noch zweimal anwenden
		if (World)
		{
			FTimerHandle A, B;
			World->GetTimerManager().SetTimer(A, FTimerDelegate::CreateStatic(&ScriptNetLoc::ApplyToLoadedClasses), 5.f, false);
			World->GetTimerManager().SetTimer(B, FTimerDelegate::CreateStatic(&ScriptNetLoc::ApplyToLoadedClasses), 30.f, false);
		}
	});
}
