using System.IO;
using UnrealBuildTool;

public class SnowboardCarve : ModuleRules
{
	public SnowboardCarve(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore" });

		// The board physics is shared with the tests and the browser test page.
		PublicIncludePaths.Add(Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", "BoardSim", "core")));
	}
}
