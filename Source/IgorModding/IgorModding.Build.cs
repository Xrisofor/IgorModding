// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class IgorModding : ModuleRules
{
	public IgorModding(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Projects", "PakFile" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		if(Target.Platform == UnrealTargetPlatform.Win64 || Target.Platform == UnrealTargetPlatform.Win32 ||  Target.Platform == UnrealTargetPlatform.Mac ||   Target.Platform == UnrealTargetPlatform.Linux)
		{
			PublicDependencyModuleNames.AddRange( new string[] { "Steamworks" } );
			PublicDependencyModuleNames.Add( "OnlineSubsystemSteam" );
		}
	}
}
