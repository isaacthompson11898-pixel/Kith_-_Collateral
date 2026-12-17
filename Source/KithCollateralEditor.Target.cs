using UnrealBuildTool;

public class KithCollateralEditorTarget : TargetRules
{
	public KithCollateralEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("KithCollateral");
	}
}
