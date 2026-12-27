using UnrealBuildTool;
using System.Collections.Generic;

public class BlechfussballEditorTarget : TargetRules
{
	public BlechfussballEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		// Feste Einzeluebersetzung statt Unity/Adaptive (gleichnamige lokale
		// Helper in Test-/Adapterdateien; adaptive Exclusions gingen verloren).
		bUseUnityBuild = false;
		ExtraModuleNames.Add("Blechfussball");
	}
}
