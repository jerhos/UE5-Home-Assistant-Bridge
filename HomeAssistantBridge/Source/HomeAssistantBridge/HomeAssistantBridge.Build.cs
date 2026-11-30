using UnrealBuildTool;

public class HomeAssistantBridge : ModuleRules
{
    public HomeAssistantBridge(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "DeveloperSettings"
        });

        PrivateDependencyModuleNames.AddRange(new[]
        {
            "HTTP",
            "Json",
            "WebSockets"
        });
    }
}