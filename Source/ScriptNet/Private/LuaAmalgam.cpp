// Kompiliert die Lua-5.4-Quellen (aus ThirdParty/Lua/src) als eine C++-Uebersetzungseinheit,
// nach dem Vorbild von Luas eigener onelua.c.
// Bewusst NICHT enthalten: lua.c, luac.c, linit.c, liolib.c, loslib.c, loadlib.c, ldblib.c
// (kein Datei-/Betriebssystemzugriff fuer Skripte).

#include "CoreMinimal.h"

// Unreal-Makros, die mit Lua-Bezeichnern kollidieren, voruebergehend entfernen.
#pragma push_macro("check")
#pragma push_macro("verify")
#pragma push_macro("PI")
#pragma push_macro("UNUSED")
#undef check
#undef verify
#undef PI
#undef UNUSED

THIRD_PARTY_INCLUDES_START
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4244 4267 4310 4324 4334 4701 4702 4703 4706 4996)
#endif

// Alle Standard-Header VOR den Lua-Dateien einbinden (wie onelua.c). Sonst kollidieren
// Lua-interne Makros wie `next` (llex.c) mit spaeter eingebundenen C++-Headern.
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Unreal 5.6 hat ein eigenes Alias-Template "TString". Luas internes struct TString
// fuer diese Uebersetzungseinheit umbenennen (betrifft nur Lua-interne Dateien).
#define TString ScriptNetLua_TString

#define LUA_CORE
#define LUA_LIB

#include "lzio.c"
#include "lctype.c"
#include "lopcodes.c"
#include "lmem.c"
#include "lundump.c"
#include "ldump.c"
#include "lstate.c"
#include "lgc.c"
#include "llex.c"
#include "lcode.c"
#include "lparser.c"
#include "ldebug.c"
#include "lfunc.c"
#include "lobject.c"
#include "ltm.c"
#include "lstring.c"
#include "ltable.c"
#include "ldo.c"
#include "lvm.c"
#include "lapi.c"

#include "lauxlib.c"
#include "lbaselib.c"
#include "lcorolib.c"
#include "lmathlib.c"
#include "lstrlib.c"
#include "ltablib.c"
#include "lutf8lib.c"

#ifdef _MSC_VER
#pragma warning(pop)
#endif
THIRD_PARTY_INCLUDES_END

#undef TString

#pragma pop_macro("UNUSED")
#pragma pop_macro("PI")
#pragma pop_macro("verify")
#pragma pop_macro("check")
