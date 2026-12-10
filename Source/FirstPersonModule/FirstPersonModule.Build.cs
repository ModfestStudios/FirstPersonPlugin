// Copyright (c) 2022 Pocket Sized Animations

using System.IO;
using UnrealBuildTool;

public class FirstPersonModule : ModuleRules
{
	public FirstPersonModule(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		
		// Match the plugin's Windows-host post-build hook. Keep each target/config separate.
		if (Target.ProjectFile != null && BuildHostPlatform.Current.Platform == UnrealTargetPlatform.Win64)
		{
			string BuildInfoPath = $"Binaries/{Target.Platform}/BuildInfo/{Target.Name}-{Target.Configuration}.ini";
			PrivateDefinitions.Add($"FIRST_PERSON_BUILD_INFO_PATH=\"{BuildInfoPath}\"");
			PrivateDefinitions.Add($"FIRST_PERSON_BUILD_TARGET=\"{Target.Name}\"");
			PrivateDefinitions.Add($"FIRST_PERSON_BUILD_CONFIGURATION=\"{Target.Configuration}\"");
			PrivateDefinitions.Add($"FIRST_PERSON_BUILD_PLATFORM=\"{Target.Platform}\"");
			RuntimeDependencies.Add(System.IO.Path.Combine(Target.ProjectFile.Directory.FullName, BuildInfoPath), StagedFileType.NonUFS);
			ExternalDependencies.Add(System.IO.Path.Combine(PluginDirectory, "Build", "Scripts", "WriteBuildInfo.ps1"));
		}
		
		PublicIncludePaths.AddRange(
			new string[] 
			{
                Path.Combine(ModuleDirectory, "Public")
			}
			);
				
		
		PrivateIncludePaths.AddRange(
			new string[] 
			{
				
			}
			);
			
		
		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"DeveloperSettings",
				"Engine",
				"AnimGraphRuntime",
				"EngineSettings",
				"InputCore",
                "OnlineSubsystem",
				"OnlineSubsystemUtils",
                "Niagara",
                "Networking",
                "NullDrv",
				"Settings",
                "RHI",
                "Sockets",
				"Voice"
            }
			);

		if(Target.bBuildEditor)
		{
			PublicDependencyModuleNames.Add("PropertyEditor");

		};
			
		
		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"AssetRegistry",
				"Core",
                "CoreUObject",
				"Engine",
                "EngineCameras",
                "EngineSettings",
                "EnhancedInput",
                "Slate",
                "SlateCore",
                "TemplateSequence",
                "UMG",				
				"AIModule",
                "NullDrv",
                "OnlineSubsystem",
                "OnlineSubsystemUtils"
            }
			);
		
		if(Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}
		
		DynamicallyLoadedModuleNames.AddRange(
			new string[]
			{
				
			}
			);
	}
}
