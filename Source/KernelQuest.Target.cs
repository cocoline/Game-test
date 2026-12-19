using UnrealBuildTool;

public class KernelQuestTarget : TargetRules
{
	public KernelQuestTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("KernelQuest");
	}
}
