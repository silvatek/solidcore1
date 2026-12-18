using UnrealBuildTool;
using System.Collections.Generic;

public class SolidCore1Target : TargetRules
{
	public SolidCore1Target(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		bForceDisableAutomationTests = true;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("SolidCore1");
	}
}
