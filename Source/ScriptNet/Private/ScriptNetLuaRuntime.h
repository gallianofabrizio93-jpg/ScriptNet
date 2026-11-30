#pragma once

#include "CoreMinimal.h"
#include "ScriptNetComputer.h"

struct lua_State;
struct lua_Debug;
class AScriptNetComputer;

/** Kapselt eine Lua-VM fuer einen Computer. Das Skript laeuft als Coroutine und wird
 *  pro Tick nur ein begrenztes Stueck weit ausgefuehrt, damit das Spiel nie einfriert. */
class FScriptNetLuaRuntime
{
public:
	enum class EStep { Running, Finished, Error };

	FScriptNetLuaRuntime(AScriptNetComputer* InOwner, int64 InMemoryLimitBytes);
	~FScriptNetLuaRuntime();

	bool Start(const FString& Code, FString& OutError, const FString& ChunkName = TEXT("computer"));
	EStep Step(double Now, int32 InstructionBudget, FString& OutError);

	AScriptNetComputer* GetOwner() const { return Owner.Get(); }
	lua_State* GetScriptThread() const { return Thread; }
	double GetNow() const { return Now; }
	int64 GetMemoryUsed() const { return MemUsed; }

	void SleepUntil(double Time) { WakeTime = Time; }

	static FScriptNetLuaRuntime* FromState(lua_State* L);

	/** Ereignisse dieses Programms (jedes Programm hat seine eigene Warteschlange) */
	TArray<AScriptNetComputer::FEvent> Events;
	/** computer.stop() wurde aufgerufen */
	bool bStopRequested = false;

private:
	static void* Alloc(void* Ud, void* Ptr, size_t OldSize, size_t NewSize);
	static void Hook(lua_State* L, lua_Debug* Ar);

	static constexpr int HookInterval = 1000;

	TWeakObjectPtr<AScriptNetComputer> Owner;
	lua_State* L = nullptr;
	lua_State* Thread = nullptr;

	int64 MemUsed = 0;
	int64 MemLimit = 0;

	double Now = 0.0;
	double WakeTime = 0.0;
	int32 Budget = 0;
	int32 Used = 0;
};
