using UnrealBuildTool;

public class Blechfussball : ModuleRules
{
	public Blechfussball(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.AddRange(new string[] { });
		PrivateIncludePaths.AddRange(new string[] { });
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "UMG", "Slate", "SlateCore", "AudioExtensions"
		});
		PrivateDependencyModuleNames.AddRange(new string[] { });
	}
}
