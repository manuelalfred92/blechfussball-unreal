using UnrealBuildTool;
using System.Collections.Generic;

public class BlechfussballTarget : TargetRules
{
	public BlechfussballTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		// Feste Einzeluebersetzung statt Unity/Adaptive: die Test- und Adapterdateien
		// definieren gleichnamige lokale Helper (z. B. MeshRoot, RSToBFVec) und
		// duerfen nicht in eine Unity-Datei gemischt werden.
		bUseUnityBuild = false;
		// Kein Logging in Shipping: die vorcompilierten Engine-Bibliotheken sind
		// ohne Logging gebaut, ein Override hier fuehrt zu LNK2001-Mismatches.
		// Auto-Test-Laeufe werden deshalb ueber die Probe-Datei verifiziert
		// (Saved/bf_client_probe.txt), nicht ueber Logs.
		ExtraModuleNames.Add("Blechfussball");
	}
}
