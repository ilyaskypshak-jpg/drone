using UnrealBuildTool;

public class DijkstraPathfindingEditorTarget : TargetRules
{
    public DijkstraPathfindingEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("DijkstraPathfinding");
    }
}
