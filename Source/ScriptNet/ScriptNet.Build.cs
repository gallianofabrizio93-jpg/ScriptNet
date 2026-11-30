using System.IO;
using UnrealBuildTool;

public class ScriptNet : ModuleRules
{
	public ScriptNet(ReadOnlyTargetRules Target) : base(Target)
	{
		// Wie SML/FactoryGame unter Satisfactory 1.2 (UE 5.6)
		CppStandard = CppStandardVersion.Cpp20;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Lua wird als C++ kompiliert und nutzt dann Exceptions statt longjmp.
		bEnableExceptions = true;
		// Lua-Quellen nicht mit Unreal-Code in Unity-Dateien mischen.
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore",
			"SlateCore", "Slate", "UMG",
			"NetCore", "EnhancedInput", "GameplayTags",
			"FactoryGame", "SML", "HTTP",
		});

		// Lua 5.4 Quellen liegen in <Plugin>/ThirdParty/Lua/src (bewusst ausserhalb von Source/,
		// damit UBT die .c-Dateien nicht selbst kompiliert – das macht LuaAmalgam.cpp).
		PrivateIncludePaths.Add(Path.Combine(PluginDirectory, "ThirdParty", "Lua", "src"));
	}
}
