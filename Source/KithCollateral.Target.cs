using UnrealBuildTool;

public class KithCollateralTarget : TargetRules
{
	public KithCollateralTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("KithCollateral");
	}
}
