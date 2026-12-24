using UnrealBuildTool;

public class SnowboardCarveEditorTarget : TargetRules
{
	public SnowboardCarveEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "SnowboardCarve", "HeelsideWindow" });
	}
}
