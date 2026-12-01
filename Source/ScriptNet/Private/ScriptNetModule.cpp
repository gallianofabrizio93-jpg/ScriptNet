#include "ScriptNetModule.h"
#include "ScriptNetLoc.h"

void FScriptNetModule::StartupModule()
{
	ScriptNetLoc::RegisterHooks();
}

IMPLEMENT_MODULE(FScriptNetModule, ScriptNet)
