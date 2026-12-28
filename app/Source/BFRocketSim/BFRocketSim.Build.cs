using System.IO;
using UnrealBuildTool;

public class BFRocketSim : ModuleRules
{
	public BFRocketSim(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bEnableExceptions = true;
		CppStandard = CppStandardVersion.Latest;

		// RocketSim-Header nur privat: Public-Header duerfen sie nicht
		// einbinden (Framework.h definiert global `typedef uint8_t byte`).
		PrivateIncludePaths.Add(Path.Combine(ModuleDirectory, "..", "ThirdParty", "RocketSim", "src"));

		// Bullet-Header pruefen #if BT_THREADSAFE ohne Definition (CMake baut
		// das auch nicht explizit) - in der UE-Build-Umgebung ist das ein
		// Fehler. 0 = kein Threadsafe-Bullet, wie im Spike-Build.
		PrivateDefinitions.Add("BT_THREADSAFE=0");

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core"
		});
		PrivateDependencyModuleNames.AddRange(new string[]
		{
		});

		// Vorkompilierte RocketSim-Bibliothek (CMake, Release, C++20).
		// Win64: RocketSim.lib (MSVC, /MD). Linux: libRocketSim.a, mit der
		// UE-Cross-Toolchain v26 (clang 20, rockylinux8-Sysroot, libc++)
		// aus demselben Commit + Patchstand gebaut.
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			// PublicAdditionalLibraries: UE 5.9-UBT kennt kein
			// PrivateAdditionalLibraries (nur Public, per DLL-Strings
			// geprüft) - die öffentliche Schnittstelle nutzt keine
			// RocketSim-Symbole, bleibt aber über Public verlinkt.
			PublicAdditionalLibraries.Add(Path.Combine(
				ModuleDirectory, "..", "ThirdParty", "RocketSim", "lib", "Win64", "Release", "RocketSim.lib"));
		}
		else if (Target.Platform == UnrealTargetPlatform.Linux)
		{
			PublicAdditionalLibraries.Add(Path.Combine(
				ModuleDirectory, "..", "ThirdParty", "RocketSim", "lib", "Linux", "Release", "libRocketSim.a"));
		}
	}
}
