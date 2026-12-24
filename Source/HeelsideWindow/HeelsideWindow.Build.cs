using UnrealBuildTool;

/** Loaded long before the rest of the game, so that the game's window is ours from its first moment. */
public class HeelsideWindow : ModuleRules
{
	public HeelsideWindow(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.Add("Core");
	}
}
