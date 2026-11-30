#pragma once

// =====================================================================================
//  Feature-Schalter
//  Die Satisfactory-Header aendern sich zwischen Spielversionen. Wenn ein Bereich beim
//  Kompilieren Fehler wirft, setz ihn hier auf 0 – der Rest der Mod funktioniert weiter.
//  Dann die Fehlermeldung an Claude geben, damit die Stelle angepasst wird.
// =====================================================================================

#ifndef SN_WITH_POWER_STATS
#define SN_WITH_POWER_STATS 1      // :power(), :fuseBlown(), :resetFuse()
#endif

#ifndef SN_WITH_SWITCH
#define SN_WITH_SWITCH 1           // Stromschalter :isOn() / :setOn()
#endif

#ifndef SN_WITH_SPLITTER
#define SN_WITH_SPLITTER 1         // Smart-/Programmierbarer Splitter :rules() / :setRules()
#endif

#ifndef SN_WITH_TRAINS
#define SN_WITH_TRAINS 1           // Zuege, Bahnhoefe, Fahrplaene
#endif

#ifndef SN_WITH_CARGO
#define SN_WITH_CARGO 1            // Frachtplattform Lade-/Entlademodus
#endif

#ifndef SN_WITH_BUILDING_TAGS
#define SN_WITH_BUILDING_TAGS 1    // Vanilla-Gebaeudenamen (z.B. Name eines Stromschalters) als Nick nutzen
#endif

#ifndef SN_WITH_POTENTIAL
#define SN_WITH_POTENTIAL 1        // Uebertaktung :potential() / :setPotential()
#endif

#ifndef SN_WITH_CANPRODUCE
#define SN_WITH_CANPRODUCE 1       // Computer verbraucht nur Strom, wenn ein Skript laeuft
#endif
