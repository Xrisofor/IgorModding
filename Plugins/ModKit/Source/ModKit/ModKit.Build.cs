// (C) Xrisofor

using UnrealBuildTool;

public class ModKit : ModuleRules
{
	public ModKit(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"PakFile",
				"AssetRegistry"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Projects",
				"Slate",
				"SlateCore"
			}
		);
		
		// Для ПК добавляем Steamworks для списка установленных модов
		if (Target.Platform == UnrealTargetPlatform.Win64 || 
		    Target.Platform == UnrealTargetPlatform.Win32 || 
		    Target.Platform == UnrealTargetPlatform.Mac || 
		    Target.Platform == UnrealTargetPlatform.Linux)
			PublicDependencyModuleNames.AddRange(
				new string[] 
				{ 
					"Steamworks",
					"OnlineSubsystem",
					"OnlineSubsystemSteam" 
				}
			);
	}
}