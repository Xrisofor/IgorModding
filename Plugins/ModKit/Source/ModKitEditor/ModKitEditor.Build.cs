// (C) Xrisofor

using UnrealBuildTool;

public class ModKitEditor : ModuleRules
{
	public ModKitEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"Json",
				"ModKit"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Projects",
				"InputCore",
				"Slate",
				"SlateCore",
				"EditorStyle",
				"ToolMenus",
				"DesktopPlatform",
				"Settings",
				"JsonUtilities",
				"SharedSettingsWidgets",
				"UnrealEd",
				"PluginBrowser",
				"PropertyEditor",
				"MainFrame",
				"UATHelper",
				"SourceControl",
				"AssetRegistry",
				"AssetTools"
			}
		);

		// Для ПК добавляем Steamworks для выгрузки модов
		if (Target.Platform == UnrealTargetPlatform.Win64 || 
		    Target.Platform == UnrealTargetPlatform.Win32 || 
		    Target.Platform == UnrealTargetPlatform.Mac || 
		    Target.Platform == UnrealTargetPlatform.Linux)
			PublicDependencyModuleNames.Add("Steamworks");
	}
}