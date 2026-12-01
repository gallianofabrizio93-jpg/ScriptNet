#pragma once

#include "CoreMinimal.h"

/**
 * Zweisprachigkeit: Laeuft das Spiel auf Deutsch, zeigt die Mod deutsche Texte, sonst englische.
 * Skript-Befehle bleiben unveraendert.
 */
namespace ScriptNetLoc
{
	/** Laeuft das Spiel gerade auf Deutsch? */
	SCRIPTNET_API bool IsGerman();

	/** Name in der jeweils anderen Sprache (leer, wenn unbekannt). Damit findet net.find beide Schreibweisen. */
	SCRIPTNET_API FString OtherLanguage(const FString& Text);

	/** Setzt Namen und Beschreibungen aller geladenen ScriptNet-Klassen auf die Spielsprache. */
	SCRIPTNET_API void ApplyToLoadedClasses();

	/** Beim Modulstart: sorgt dafuer, dass ApplyToLoadedClasses nach jedem Kartenwechsel laeuft. */
	void RegisterHooks();
}

/** Kurzer Text in der Spielsprache (liefert const TCHAR*; nicht als Format fuer FString::Printf verwenden). */
#define SN_T(De, En) (ScriptNetLoc::IsGerman() ? TEXT(De) : TEXT(En))
