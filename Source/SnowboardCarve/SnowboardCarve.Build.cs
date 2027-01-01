using System.IO;
using UnrealBuildTool;

public class SnowboardCarve : ModuleRules
{
	public SnowboardCarve(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false; // a handful of small files
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "DeveloperSettings", "ProceduralMeshComponent", "MeshDescription", "StaticMeshDescription", "AudioMixer", "SignalProcessing", "ImageCore", "RenderCore", "RHI", "MediaAssets", "Sockets", "Networking", "HTTP", "Slate", "SlateCore" });

		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.AddRange(new string[] { "hid.lib", "cfgmgr32.lib", "xinput.lib" }); // PS5 and Xbox controllers
			PublicSystemLibraries.AddRange(new string[] { "mfplat.lib", "mfreadwrite.lib", "mfuuid.lib" }); // clips
			PublicDelayLoadDLLs.AddRange(new string[] { "mfplat.dll", "mfreadwrite.dll" }); // some Windows editions lack them, and the game should still start there
			PrivateDependencyModuleNames.Add("SteamShared"); // riding with friends
			AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks");
		}

		// For an AI that a player points at the game's folder. The other half of it is Levels, see DefaultGame.ini.
		RuntimeDependencies.Add("$(ProjectDir)/AGENTS.md", StagedFileType.NonUFS);
		RuntimeDependencies.Add("$(ProjectDir)/CLAUDE.md", StagedFileType.NonUFS);

		// The board physics and courses are shared with the tests and the browser test page.
		string BoardSim = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", "BoardSim"));
		PublicIncludePaths.Add(Path.Combine(BoardSim, "core"));
		PrivateIncludePaths.Add(Path.Combine(BoardSim, "tests"));
	}
}
