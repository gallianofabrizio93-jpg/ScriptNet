#include "ScriptNetLuaRuntime.h"
#include "ScriptNetComputer.h"
#include "ScriptNetLuaAPI.h"
#include "LuaHeaders.h"

namespace
{
	// Wird nach dem Registrieren der C-API ausgefuehrt. Reines Lua.
	const char* const Prelude = R"LUA(
local _load = load
-- Nur Text-Chunks erlauben (kein Bytecode)
load = function(chunk, name, mode, env) return _load(chunk, name, "t", env) end

-- Skript aus <Saved>/ScriptNet/<name>.lua laden und ausfuehren
function import(name)
  local src, err = computer.readFile(name)
  if not src then error(err, 2) end
  local f, e = load(src, "=" .. name)
  if not f then error(e, 2) end
  return f()
end

-- Komfort fuer das Schaltpult: pult:screen(1):set("Text"), pult:button(2):pressed() ...
local M = net._methods()
net._methods = nil
local function label(p, i) return function(_, t) p:setText(i, t) end end
function M.screen(p, i)
  return { set = function(_, t) p:setText(i, t) end, color = function(_, c) p:setColor(i, c) end }
end
function M.button(p, i)
  return { pressed = function() return p:pressed(i) > 0 end, label = label(p, i) }
end
function M.switch(p, i)
  return { on = function() return p:isOn(i) end, set = function(_, v) p:setValue(i, v) end, label = label(p, i) }
end
function M.knob(p, i)
  return { value = function(_, a, b) return p:value(i, a, b) end, set = function(_, v) p:setValue(i, v) end, label = label(p, i) }
end
function M.lamp(p, i)
  return { set = function(_, c) p:setColor(i, c) end, label = label(p, i) }
end

-- Ereignisse mit Funktionen verknuepfen: event.on("knopf", function(name, absender, wert, zusatz) ... end)
local handlers, timers = {}, {}
function event.on(name, fn, sender)
  if type(name) == "function" then name, fn, sender = nil, name, fn end
  handlers[#handlers + 1] = { name = name, fn = fn, sender = sender }
end
-- Regelmaessige Aufgabe: event.every(2, function() ... end)
function event.every(sekunden, fn)
  timers[#timers + 1] = { sec = sekunden, fn = fn, next = computer.time() }
end
-- Endlosschleife: verteilt Ereignisse an event.on und fuehrt event.every aus
function event.loop()
  while true do
    local now = computer.time()
    for _, t in ipairs(timers) do
      if now >= t.next then t.next = now + t.sec; t.fn() end
    end
    local n, s, a, b = event._poll()
    while n do
      for _, h in ipairs(handlers) do
        if (h.name == nil or h.name == "*" or h.name == n) and (h.sender == nil or h.sender == s) then
          h.fn(n, s, a, b)
        end
      end
      n, s, a, b = event._poll()
    end
    sleep(0.05)
  end
end

-- Summiert die Items mehrerer Objekte: net.sum(liste [, anzeigeNamen])
function net.sum(objs, display)
  local t = {}
  for _, o in ipairs(objs) do
    for k, v in pairs(o:items(display)) do t[k] = (t[k] or 0) + v end
  end
  return t
end
)LUA";

	int PanicHandler(lua_State* L)
	{
		const char* Msg = lua_tostring(L, -1);
		UE_LOG(LogTemp, Error, TEXT("[ScriptNet] Lua panic: %s"), Msg ? UTF8_TO_TCHAR(Msg) : TEXT("?"));
		return 0;
	}

	FString PopError(lua_State* L)
	{
		const char* Msg = lua_tostring(L, -1);
		FString Out = Msg ? FString(UTF8_TO_TCHAR(Msg)) : FString(TEXT("Unbekannter Fehler"));
		lua_pop(L, 1);
		return Out;
	}
}

FScriptNetLuaRuntime::FScriptNetLuaRuntime(AScriptNetComputer* InOwner, int64 InMemoryLimitBytes)
	: Owner(InOwner)
	, MemLimit(InMemoryLimitBytes)
{
}

FScriptNetLuaRuntime::~FScriptNetLuaRuntime()
{
	if (L)
	{
		lua_close(L);
		L = nullptr;
		Thread = nullptr;
	}
}

FScriptNetLuaRuntime* FScriptNetLuaRuntime::FromState(lua_State* State)
{
	return *static_cast<FScriptNetLuaRuntime**>(lua_getextraspace(State));
}

void* FScriptNetLuaRuntime::Alloc(void* Ud, void* Ptr, size_t OldSize, size_t NewSize)
{
	FScriptNetLuaRuntime* Self = static_cast<FScriptNetLuaRuntime*>(Ud);
	const int64 Old = Ptr ? static_cast<int64>(OldSize) : 0;

	if (NewSize == 0)
	{
		FMemory::Free(Ptr);
		Self->MemUsed -= Old;
		return nullptr;
	}

	if (Self->MemUsed - Old + static_cast<int64>(NewSize) > Self->MemLimit)
	{
		return nullptr; // Lua meldet "not enough memory"
	}

	void* NewPtr = FMemory::Realloc(Ptr, NewSize);
	if (NewPtr)
	{
		Self->MemUsed += static_cast<int64>(NewSize) - Old;
	}
	return NewPtr;
}

void FScriptNetLuaRuntime::Hook(lua_State* State, lua_Debug* /*Ar*/)
{
	FScriptNetLuaRuntime* Self = FromState(State);
	Self->Used += HookInterval;

	if (Self->Used < Self->Budget)
	{
		return;
	}

	// Nur das Hauptskript pausieren – eigene Coroutinen des Skripts nicht unterbrechen,
	// sonst bekaeme deren coroutine.resume() ploetzlich leere Rueckgaben.
	if (State == Self->Thread && lua_isyieldable(State))
	{
		lua_yield(State, 0);
		return;
	}

	if (Self->Used >= Self->Budget * 50)
	{
		luaL_error(State, "Skript laeuft zu lange ohne Pause (Endlosschleife? sleep() einbauen)");
	}
}

bool FScriptNetLuaRuntime::Start(const FString& Code, FString& OutError, const FString& ChunkName)
{
	L = lua_newstate(&FScriptNetLuaRuntime::Alloc, this);
	if (!L)
	{
		OutError = TEXT("Lua konnte nicht gestartet werden");
		return false;
	}
	lua_atpanic(L, &PanicHandler);
	*static_cast<FScriptNetLuaRuntime**>(lua_getextraspace(L)) = this;

	// Sichere Standardbibliotheken
	luaL_requiref(L, LUA_GNAME, luaopen_base, 1);         lua_pop(L, 1);
	luaL_requiref(L, LUA_COLIBNAME, luaopen_coroutine, 1); lua_pop(L, 1);
	luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);    lua_pop(L, 1);
	luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);   lua_pop(L, 1);
	luaL_requiref(L, LUA_MATHLIBNAME, luaopen_math, 1);    lua_pop(L, 1);
	luaL_requiref(L, LUA_UTF8LIBNAME, luaopen_utf8, 1);    lua_pop(L, 1);

	// Dateizugriff entfernen
	lua_pushnil(L); lua_setglobal(L, "dofile");
	lua_pushnil(L); lua_setglobal(L, "loadfile");

	ScriptNetLua::RegisterAll(L);

	if (luaL_dostring(L, Prelude) != LUA_OK)
	{
		OutError = TEXT("Prelude: ") + PopError(L);
		return false;
	}

	// Skript-Thread (erbt die extra space vom Hauptthread)
	Thread = lua_newthread(L);
	luaL_ref(L, LUA_REGISTRYINDEX); // Thread vor dem GC schuetzen
	lua_sethook(Thread, &FScriptNetLuaRuntime::Hook, LUA_MASKCOUNT, HookInterval);

	FTCHARToUTF8 Utf8(*Code);
	const FString Chunk = TEXT("=") + ChunkName;
	FTCHARToUTF8 ChunkUtf8(*Chunk);
	if (luaL_loadbufferx(Thread, Utf8.Get(), Utf8.Length(), ChunkUtf8.Get(), "t") != LUA_OK)
	{
		OutError = PopError(Thread);
		return false;
	}
	return true;
}

FScriptNetLuaRuntime::EStep FScriptNetLuaRuntime::Step(double InNow, int32 InstructionBudget, FString& OutError)
{
	Now = InNow;
	if (!Thread)
	{
		OutError = TEXT("Kein Skript geladen");
		return EStep::Error;
	}
	if (Now < WakeTime)
	{
		return EStep::Running;
	}

	Budget = FMath::Max(InstructionBudget, HookInterval);
	Used = 0;

	int NumResults = 0;
	const int Status = lua_resume(Thread, L, 0, &NumResults);

	if (Status == LUA_YIELD)
	{
		lua_pop(Thread, NumResults);
		return EStep::Running;
	}
	if (Status == LUA_OK)
	{
		return EStep::Finished;
	}

	const char* Msg = lua_tostring(Thread, -1);
	luaL_traceback(L, Thread, Msg ? Msg : "Fehler", 0);
	OutError = PopError(L);
	return EStep::Error;
}
