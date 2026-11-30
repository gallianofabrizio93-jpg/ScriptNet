#pragma once

#include "CoreMinimal.h"

/** Fertige Lua-Vorlage fuer das Computer-Fenster */
struct FScriptNetTemplate
{
	FString Title;
	FString Code;
};

namespace ScriptNetTemplates
{
	SCRIPTNET_API const TArray<FScriptNetTemplate>& Get();
}
