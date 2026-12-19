using UnrealBuildTool;

public class KernelQuestEditorTarget : TargetRules
{
	public KernelQuestEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("KernelQuest");
	}
}
