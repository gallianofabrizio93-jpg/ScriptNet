#pragma once

struct lua_State;

namespace ScriptNetLua
{
	/** Registriert die Tabellen `net`, `computer`, die Objekt-Metatable und print/sleep. */
	void RegisterAll(lua_State* L);
}
