// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class LearningToCode : ModuleRules
{
	public LearningToCode(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		// UMG/Slate/SlateCore: needed because UWidgetComponent (world-space UI)
		// and UUserWidget live in the UMG modules.
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "Slate", "SlateCore" });

		// Text-to-speech plugin (enabled in the .uproject): voices the
		// dialogue lines through the Windows speech engine.
		PrivateDependencyModuleNames.Add("TextToSpeech");

		// LAN sessions for the main menu's Host/Join buttons (the default
		// "NULL" online subsystem provides LAN play with no accounts).
		PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// Editor-only modules: used by the CreateInteractPromptWidget commandlet
		// (it generates the WBP_InteractPrompt asset). bBuildEditor is false
		// for packaged game builds, so this code never ships with the game.
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "UMGEditor", "AssetRegistry" });
		}

		PrivateDependencyModuleNames.AddRange(new string[] {  });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
