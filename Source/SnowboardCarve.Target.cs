using UnrealBuildTool;

public class SnowboardCarveTarget : TargetRules
{
	public SnowboardCarveTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("SnowboardCarve");
	}
}
