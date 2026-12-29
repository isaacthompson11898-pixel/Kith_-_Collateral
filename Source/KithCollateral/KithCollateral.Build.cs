using System.IO;
using UnrealBuildTool;

public class KithCollateral : ModuleRules
{
	public KithCollateral(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "Slate", "SlateCore" });

		// Morpheus, the world engine, is compiled into this module by KC/KCMorpheusSources.cpp (no extra module: Morpheus/PLAN.md D5).
		string MorpheusDir = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", "Morpheus"));
		PrivateIncludePaths.Add(Path.Combine(MorpheusDir, "include"));
	}
}
