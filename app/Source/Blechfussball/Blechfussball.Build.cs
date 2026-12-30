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
			// ApplicationCore: FDisplayMetrics (physische Bildschirmgroesse, L2 Aufloesung).
			// RHI: GDynamicRHI/GMaxRHIFeatureLevel fuer die Grafik-Probe (L4 SM6-Nachweis).
			"Core", "CoreUObject", "Engine", "InputCore", "UMG", "Slate", "SlateCore", "AudioExtensions", "ProceduralMeshComponent", "BFRocketSim", "ApplicationCore", "RHI"
		});
		PrivateDependencyModuleNames.AddRange(new string[] { "MeshDescription", "StaticMeshDescription", "RenderCore" });
	}
}
