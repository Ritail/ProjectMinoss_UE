// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class ProjectMinoss_UE : ModuleRules
{
	public ProjectMinoss_UE(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"GameplayTags",
			"DeveloperSettings",
			// AI headers (AIController, BehaviorTree, Blackboard, Perception) and
			// the GameplayTasks module that the behavior tree depends on.
			"AIModule",
			"GameplayTasks",
			// Navmesh queries (noise points projected onto walkable ground)
			"NavigationSystem"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "EnhancedInput" });

		// Gameplay Debugger (the ' key). Adds the module only where the debugger exists
		// and defines WITH_GAMEPLAY_DEBUGGER to 1 or 0 accordingly.
		SetupGameplayDebuggerSupport(Target);

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");
		PublicDependencyModuleNames.AddRange(new string[] {

			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"GameplayTags", "Json", "JsonUtilities" // ajout

		});
		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
