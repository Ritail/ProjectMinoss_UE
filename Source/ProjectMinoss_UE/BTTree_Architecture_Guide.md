# BTTree: Enemy AI and Puzzle-Zone System Guide

Project ProjectMinoss_UE · Unreal Engine 5.6 · Written for new contributors.

---

## 1. What the system does

The project has one enemy that moves through a level, guards a set of puzzle zones, and reacts to what it sees and hears. While the enemy patrols, it walks between patrol points that belong to zones the player has not finished yet. If it sees the player, it chases. If it loses sight, it searches the last place it saw the player. If it hears a noise, it goes to investigate where the noise came from. If it hears enough noise in a short window, it hunts whatever made the noise for a few seconds, even without seeing anyone. Footsteps, objects that are dropped, thrown or shoved, and puzzle failures all make noise. Level scripts can also force a noise that the enemy hears wherever it is. While it patrols, the enemy also senses roughly where the player is: if the player is near one of the major patrol areas, the enemy loops inside that area instead of following its normal route. Once enough zones are completed, the enemy enters a permanent Rage state that makes it faster and gives it better sight. The enemy can also be stunned or blinded by status effects. If it gets within kill range of the player, it kills them. When the player dies, the whole world resets: the enemy goes home, zones are cleared, and the behavior tree restarts.

The code is split between a small amount of Unreal Engine plumbing (components, delegates, a game mode, a world subsystem) and the behavior tree itself, which is built partly from custom nodes and partly from data assets that are authored in the editor.

---

## 2. Architecture at a glance

Think of the system as layers. Each layer mostly talks to the layers directly below it.

```
  GAME FLOW        AMinossGameMode ──resets──► AEnemyAIController, UPuzzleZoneSubsystem, player pawn
                   ▲ death event
                   │
  PLAYER CONTRACT  UHealthComponent (on player), IKillable (implemented by player)
                   ▲ Kill() called by enemy
                   │
  BRAIN            AEnemyAIController  (perception, status and noise listeners, Blackboard writes)
                   │ runs
                   ▼
  BEHAVIOR TREE    Decorators (gate branches) · Services (per-tick writes) · Tasks (actions)
                   │ read / write
                   ▼
  BLACKBOARD       Keys named in AIBlackboardKeys.h; StateTag uses the custom GameplayTag key type

  BODY & MEMORY    AEnemyCharacter ── StatusEffectComponent, PatrolRouteComponent (route + player focus)
                   AEnemyAIController ── AIPerceptionComponent (sight, hearing), NoiseQueueComponent
  NOISE SOURCES    Player footsteps · UNoiseMakerComponent on any prop (impact, scrape, manual)
                   AGeneratorPuzzleActor (failed skill check) · forced noises from scripts
  WORLD STATE      UPuzzleZoneSubsystem (completed zones) · APatrolPoint actors (placed in the level)
  DATA             UEnemyGameSettings (tuning and zone list) · EnemyGameplayTags (native tags)
```

The enemy is an AEnemyCharacter pawn controlled by an AEnemyAIController. The controller is the hub: it owns the perception component and the noise queue, it writes the Blackboard, and it reacts to status changes. The behavior tree makes the decisions, but its nodes are thin. Most real logic lives in the controller and the components it coordinates.

---

## 3. Core concepts

Before reading individual files, it helps to understand the five ideas the rest of the code is built on.

**Gameplay tags as state.** The enemy's behavior mode is a single gameplay tag: `AI.State.Patrol`, `AI.State.Chase`, `AI.State.Search`, or `AI.State.Investigate`. The tag is stored in the Blackboard under the key `StateTag`. Status effects such as `State.Debuff.Stunned` or `State.Buff.Rage` are also gameplay tags, but they live in a separate component and are not part of the state key. The tags are declared as native C++ tags in EnemyGameplayTags.cpp, so no tag ini entries are needed for them.

**Blackboard keys as shared memory.** The behavior tree and the C++ code communicate through named Blackboard keys: `TargetActor` (who the enemy is currently tracking), `LastKnownLocation` (where the target was last seen or heard), `InvestigateLocation` (the latest noise), `CurrentPatrolPoint`, `HomeLocation`, and `StateTag`. The names are constants in AIBlackboardKeys.h. The source warns that these strings must match the Blackboard asset exactly, and they are case-sensitive.

**Status effects with stack policies.** A status is a tag with an optional duration. When a status is applied, the caller chooses one of three policies. Extend adds the new duration to the remaining time. Refresh resets the timer to the full duration. Ignore does nothing if the status is already active. Every application gets a generation number, so an expiry timer from an older application cannot remove a newer one. A duration of zero means the status lasts until it is removed, which is how Rage works.

**Noise as a sliding window.** Each heard noise is pushed into a queue, and the newest noise becomes the place to investigate. Records older than the window (4 seconds by default) are purged. When the number of records in the window reaches the threshold (3 by default), the queue fires an overload event. If the source of the last noise can be killed (the player), overload applies the SoundOverload status for 6 seconds, which lets the enemy chase it even without sight. If the source is an object, the enemy investigates the spot instead. A third path, the forced noise, skips hearing and the queue entirely and is meant for scripted scenes.

**Noise is emitted, then heard.** A noise only exists for the enemy if something reports it to Unreal's hearing sense with `UAISense_Hearing::ReportNoiseEvent` (or `AActor::MakeNoise`, which ends up there). Each report has a location, a loudness, an instigator (the actor the enemy will blame) and an optional maximum range. The enemy hears it if it is within its hearing range multiplied by the loudness. Walls do not block hearing.

**Zones and patrol routes.** A puzzle zone is identified by a gameplay tag. The subsystem records which zones are completed. Patrol points are placed in the level, and each one carries a zone tag. A patrol route is an ordered list of major points, and each major point can have minor points. The enemy skips any point whose zone is already completed. When every point is skipped, patrol is exhausted and the enemy idles at home. On top of the route, the patrol component can focus on one major's area (the major and its minors) when the player is near it. The enemy then loops inside that area until the player moves away.

---

## 4. File-by-file reference

This section describes every source file in the project. Each .h and .cpp pair is covered once, grouped by responsibility.

### 4.1 Settings, tags and keys

**EnemyGameSettings.h / .cpp.** A UDeveloperSettings subclass. Its values appear in the Project Settings editor and are saved to the project's ini files under the Game section. It holds every tunable number for the system: the zone ID list (`ZoneIds`, which is the source of truth for how many zones exist), the Rage threshold ratio (default 0.6667), the Rage speed and sight multipliers (1.4 and 1.3), the noise threshold (3), the noise window (4 seconds), the overload duration (6 seconds), walk and chase speeds (200 and 500), sight radius (1500), field of view (70 degrees), and hearing range (2500). It also holds the player-aware patrol settings: an on/off switch (`bPlayerAwarePatrol`), the attract radius (1500), the release radius (2000), whether the enemy interrupts its current patrol move when the player enters an area (`bInterruptPatrolForPlayerArea`, off by default) and how often that check runs (0.5 seconds). Other code reads these through the static accessor `UEnemyGameSettings::Get()`. Edit values here, not in constructors. The controller constructor sets default sight and hearing values, but `OnPossess` overwrites them from these settings.

**EnemyGameplayTags.h / .cpp.** Declares the native gameplay tags in the `EnemyTags` namespace. There are four state tags (Patrol, Chase, Search, Investigate), two debuff tags (Stunned, Blinded), and two buff tags (Rage, SoundOverload). The state tags are mirrored into the Blackboard. The debuff and buff tags are used by the status effect component and the controller.

**AIBlackboardKeys.h.** A header-only namespace of inline `FName` constants, one per Blackboard key. Using constants prevents typos in string literals across the codebase.

**BlackboardKeyType_GameplayTag.h / .cpp.** A custom Blackboard key type that stores an `FGameplayTag` directly in Blackboard memory. Without it, the Blackboard could not hold tags. The class implements memory initialization and cleanup, equality comparison, and the template helpers `GetValue` and `SetValue` that the Blackboard component uses. Any Blackboard key of this type must be created as a Gameplay Tag key in the Blackboard editor, so this file has to compile before the Blackboard asset can be authored.

### 4.2 World state

**PuzzleZoneSubsystem.h / .cpp.** A UWorldSubsystem, so there is one instance per game world. It is created only in game worlds, not in the editor. At initialization it reads the zone count from the settings. It keeps a set of completed zone tags. `MarkZoneCompleted` adds a tag to the set and broadcasts `OnZoneCompleted`. The method is idempotent, so marking the same zone twice does nothing. `IsZoneCompleted`, `GetCompletedCount`, and `GetTotalZoneCount` are read-only queries used by the patrol logic and the Rage calculation. `Reset` clears the set and broadcasts `OnZonesReset`. Only the game mode calls `Reset`. `OnZoneCompleted` is a dynamic delegate, so Blueprints can bind to it. `OnZonesReset` is a C++-only delegate with no listeners in this code.

### 4.3 The enemy body

**EnemyCharacter.h / .cpp.** The enemy pawn, derived from ACharacter. Its constructor creates a StatusEffectComponent and a PatrolRouteComponent. At BeginPlay it caches its spawn location as `HomeLocation`, which is where it returns on reset and where it idles when patrol is exhausted. It also subscribes to its status component's add and remove events. The character owns movement speed. `RecalculateMovementStats` computes `MaxWalkSpeed` from scratch each time: it starts from the walk or chase speed depending on the Blackboard's StateTag, then multiplies by the Rage multiplier if Rage is active. It never multiplies the existing value, so repeated calls cannot compound. It is called at possession, on status add and remove, and by the BT service that updates the state tag.

### 4.4 The brain

**EnemyAIController.h / .cpp.** The most important file in the system. It connects everything else.

At construction, it creates the AIPerceptionComponent, the NoiseQueueComponent, and two sense configurations. Sight is the dominant sense, detects enemies and neutrals, and ignores friendlies. Hearing has its own range. Both values are overwritten later from settings.

In `OnPossess`, it runs a fixed initialization sequence. It starts the Blackboard and the behavior tree, then writes the default Blackboard values: home location, state Patrol, and the other keys cleared. The order matters, because the defaults are written after the tree starts. It then subscribes to the status component, the noise component, the zone subsystem, and the perception component, and finally tells the character it has been possessed.

For perception, `HandleTargetPerceptionUpdated` handles two cases. A successful sight stimulus sets `TargetActor` and marks the controller as able to see the target, but only if the actor can be killed. The check is `IsKillable`, which works whether `IKillable` is implemented in C++ or in Blueprint. A lost sight stimulus writes the target's current location into `LastKnownLocation` and then clears `TargetActor`, so the Search state has a destination. A successful hearing stimulus is pushed into the noise queue. The controller remembers that noise's location first, in `LastHeardNoiseLocation`, because pushing can trigger an overload immediately.

For statuses, `HandleStatusAdded` and `HandleStatusRemoved` implement what each status means. Stunned stops the behavior tree and movement. When the stun ends, the tree restarts, unless the removal reason is Reset, because the game mode owns the restart during a reset. Blinded saves the last known location, clears the target, and disables sight, except when SoundOverload is active, which lets the enemy keep tracking. Removing Blinded re-enables sight. Rage recalculates the sight radius. SoundOverload points `TargetActor` at the noise instigator when applied, and clears the target on removal if the enemy cannot currently see it.

For noise, `HandleNoiseOverload` applies SoundOverload using the settings duration when the noise's instigator can be killed. When it cannot (a bottle, a crate, a generator with no repairer), there is nothing to hunt, so the controller clears the overload flag and writes the last heard location into `InvestigateLocation` instead. Without this, the overload would empty the queue and erase the investigate point, and the noise would be lost. `HandleInvestigateLocationChanged` mirrors the noise queue's latest location into the `InvestigateLocation` key.

For scripted scenes, `HearForcedNoise(Location, Mode)` is a BlueprintCallable function that sets `InvestigateLocation` directly, without perception or the queue. In Summon mode it first removes SoundOverload, forgets and clears the current target, clears `LastKnownLocation` and empties the noise queue, so nothing outranks Investigate. A forced point is protected by the `bForcedInvestigation` flag: while it is set, the noise queue can neither move the point nor clear it when its records expire. The controller registers a Blackboard observer on `InvestigateLocation` in `BindPawnDelegates`. When anything clears the key (the Investigate branch, a reset), the observer drops the flag. Usually this function is called through `UNoiseMakerComponent::ForceNoiseOnAllEnemies` rather than directly.

For patrol, when `bInterruptPatrolForPlayerArea` is on, `BindPawnDelegates` also starts a looping timer that calls `CheckPlayerArea`. It does nothing unless the enemy is plainly patrolling (no pursuit, no search point, no investigate point). If the player has just entered a new major area, it asks the patrol component for the next point and writes it into `CurrentPatrolPoint`, so the patrol Move To can re-path. When the setting is off, there is no timer, and the redirect happens the next time the tree asks for a patrol point.

For zones, `HandleZoneCompleted` calls `ApplyRageIfThresholdMet`. That function computes the required count as the ceiling of total zones times the ratio, and applies Rage with infinite duration and the Ignore policy once the completed count reaches it.

For reset, `PrepareForReset` runs the first half of the reset sequence, and `ResumeAfterReset` runs the last step. Both are covered in section 5.10.

The controller also exposes `CanSeeTarget()`, a cached boolean that decorators and services read every tick. This avoids repeated perception queries from inside the behavior tree.

### 4.5 Noise

**NoiseQueue.h / .cpp.** A plain C++ struct with no UObjects, timers, or world access, so it can be unit tested. It holds noise records, each with a location, an instigator, and a timestamp. `Push` adds a record and purges expired ones. `ShouldTrigger` is true when the record count reaches the threshold. The file also contains an automation test named `ProjectMinoss.NoiseQueue`, which checks the threshold and expiry behavior. It runs from the Session Frontend or the editor test window.

**NoiseQueueComponent.h / .cpp.** The Unreal wrapper around the pure queue. It lives on the controller, is created in the controller's constructor, and ticks every 0.25 seconds to purge expired noise. When a noise is pushed, it broadcasts the new investigate location. If the threshold is reached, it clears the queue, marks itself overloaded, and broadcasts `OnNoiseOverload`. When the last record expires, it broadcasts an invalid investigate location so stale noise cannot pull the enemy. `Clear` is used by the reset sequence and by Summon forced noises. Every noise counts as one record, whatever its loudness. `bOverloaded` is informational only: noises keep being queued during an overload, so continuous noise can re-trigger and refresh it.

**NoiseTypes.h.** Declares `EForcedNoiseMode`, shared by the controller and the noise component. Investigate sets the investigate point and lets any chase or search in progress finish first. Summon drops the chase, the search and SoundOverload, and sends the enemy to the point at once.

**NoiseMakerComponent.h / .cpp.** A component that gives any actor the ability to make noise the enemy can hear. It reports noise with `UAISense_Hearing::ReportNoiseEvent`, optionally plays a sound for the player, and broadcasts `OnNoiseMade` for VFX or UI. It makes noise in three ways:

- Impact. It binds to the root primitive's `OnComponentHit` and turns on hit events for it. The hit impulse divided by the body's mass gives the change in speed, so the same thresholds work for a light bottle and a heavy crate. Below `MinImpactSpeed` (150 cm/s) nothing is heard, which keeps resting contacts silent. Between that and `LoudImpactSpeed` (800 cm/s), loudness rises from `QuietImpactLoudness` (0.2) to `LoudImpactLoudness` (1.0).
- Scrape. A tick every 0.1 seconds checks whether the body is sliding (horizontal speed above `MinScrapeSpeed`, 60 cm/s) while touching a surface, either through a recent hit or a short trace below it. While it slides, it makes a noise of `ScrapeLoudness` (0.35) every `ScrapeInterval` (0.5 seconds). An object flying through the air is not scraping.
- Manual. `MakeNoiseHere` and `MakeNoiseAt` are BlueprintCallable, with a loudness and an optional sound.

A shared `NoiseCooldown` (0.25 seconds) turns a crash with many contact points into one noise. `MaxRange` adds an extra range cap (0 means none). `bDrawDebug` draws a sphere showing how far each noise carries. `Attribution` decides who the enemy blames: Self reports the object as the instigator, so an overload never hunts the player because of it, which suits distractions. LastHandler reports the last player who held or bumped the object within `HandlerMemorySeconds` (5 seconds), which suits clumsiness. The instigator is never null, because the perception system keys stimuli by source actor.

The component also hosts the forced noise entry points. `ForceNoiseOnAllEnemies(WorldContext, Location, Mode, Sound)` is a static BlueprintCallable function that plays the optional sound once, calls `HearForcedNoise` on every `AEnemyAIController` in the world, and returns how many enemies were told. `ForceNoiseHere(Mode, Sound)` does the same at the component's owner. The console variable `ai.Noise.DebugForced 1` draws a marker where forced noises land.

### 4.6 Status effects

**StatusEffectComponent.h / .cpp.** A generic status container that lives on the enemy character. It stores active statuses in a map from tag to instance. Each instance holds its duration, its generation number, and its timer handle. `ApplyStatus` implements the stack policies from section 3. A timer is set for finite durations and calls `HandleExpiry` when it fires. `HandleExpiry` checks the generation before removing anything. `RemoveStatus` removes one tag and broadcasts the removal with a reason: Expired, Cleared, Reset, or Superseded. `ClearAll` removes every status with a given reason. The component broadcasts `OnStatusAdded` and `OnStatusRemoved`, which the character and the controller both subscribe to. The component does not know what any status does. The meaning of each status lives in its listeners.

### 4.7 Patrol

**PatrolPoint.h / .cpp.** An actor placed in the level. Each point has a zone tag and a type, Major or Minor. Major points carry an editable array of minor points, which are visited in order before the route moves on to the next major. The actor has a scene root and does not tick.

**PatrolRouteComponent.h / .cpp.** A component on the enemy that holds the ordered list of major points and tracks the current position. `GetNextPoint` takes the zone subsystem and returns the next point whose zone is not completed. It first tries the remaining minors of the current major. If none remain, it advances to the next major that is not completed, wrapping around the list, and takes that major's first valid minor if it has one. It returns null when no valid point remains. `ResetIndex` clears the position and the player focus, and is called during reset. The component does not tick.

The component also implements player-aware patrol. A major's area is its minors whose zone is not completed, or the major itself if it has no usable minors. `UpdatePlayerFocus` finds the player pawn and measures its distance to each area (the closest point of the area, the major included). The closest area within `PlayerAttractRadius` becomes `FocusMajor`. The focus is kept until the player is further than `PlayerReleaseRadius`, so a player standing on the edge does not make the enemy flip back and forth. `GetNextPoint` calls it first. While there is a focus, `AdvanceFocusLoop` returns the area's points in a loop, starting with the point closest to the player, and keeps the normal route's indices in sync so that the regular route resumes from that area when the focus ends. Focus changes are written to the Output Log as `<enemy> patrol focus: <major>`.

### 4.8 Behavior tree nodes

The behavior tree asset is authored in the editor, not in code. The nodes below are the custom building blocks it is made from.

**BTDecorator_ChaseGate.h / .cpp.** Allows a branch to run only while the enemy is in pursuit. The condition is: a TargetActor exists, and either the controller can see the target or SoundOverload is active. It is a Blackboard decorator that observes `TargetActor`, so the engine re-evaluates the gate the moment a target is acquired or lost. Abort must be set to Both or Lower Priority on the node, or the gate cannot interrupt Patrol or Investigate. The check itself calls `AEnemyAIController::IsPursuing()`.

**BTDecorator_HasStatusTag.h / .cpp.** A generic decorator that passes if the enemy has a given status tag. A checkbox inverts the result. Use it to gate a branch on Stunned, Blinded, or any other status.

**BTDecorator_ZoneNotCompleted.h / .cpp.** Passes while a zone is not yet completed. It uses its own override tag if one is set. Otherwise it reads the zone from the actor in `CurrentPatrolPoint`. If the zone cannot be determined, it passes, so an unknown zone can never trap the enemy.

**BTService_UpdateStateTag.h / .cpp.** A service, a node that runs alongside its branch, that asks the controller to write a configured tag into `StateTag` when its branch becomes relevant. The controller's `SetAIState` writes the key and recalculates movement speed. It has no interval, so it runs only on activation, not every tick. This is how the enemy switches between Patrol, Chase, Search, and Investigate.

**BTS_UpdateLastKnownLocation.h / .cpp.** A service that runs every tick while its branch is active. If a TargetActor exists and the controller can see the target, or SoundOverload is active, it writes the target's current position into `LastKnownLocation`. The Search state relies on this key to know where to go.

**BTTask_ClearBlackboardKey.h / .cpp.** A generic task that clears whichever Blackboard key is selected in the editor. It succeeds when a key is set.

**BTTask_GetNextPatrolPoint.h / .cpp.** Asks the enemy's patrol component for the next valid point and writes it into `CurrentPatrolPoint`. It fails when no valid point remains. The patrol branch treats that failure as a signal to fall through to the home-idle sequence.

**BTTask_LookAround.h / .cpp.** A latent task that sweeps the enemy's yaw back and forth in a sine wave around its starting rotation. The amplitude and duration are editable. The start rotation and elapsed time are stored in per-node memory, so several instances can run safely. It is used when the enemy reaches a point and needs to scan its surroundings.

**BTTask_TryKillPlayer.h / .cpp.** A latent task that kills the target if it is within kill range when the task starts. Range is checked first. With no kill montage set, the kill lands immediately. With a montage, the montage plays and the kill is applied when it ends. An option re-checks range after the montage, so a player who steps away during the wind-up is not killed. The task keeps its own per-node instance, because it stores the owner component and the montage delegate. Abort unbinds the delegate. The kill itself is delivered through the `IKillable` interface.

### 4.9 Game flow and the player contract

**MinossGameMode.h / .cpp.** The single game mode for the whole project. It merges the former `AEnemyGameMode` (enemy, zones, death and reset) and `ALoanGameModeBase` (player classes and run start). Its constructor sets the project's C++ classes as defaults: `APlayerCharacterHandler` as the pawn, `APlayerControllerHandler`, `APlayerStateHandler` and `ALoanGameStateBase`. The Blueprint subclass swaps in the Blueprint versions of the pawn and controller. At StartPlay it starts the run on the game state and logs an error if the game state is not `ALoanGameStateBase`. Every time a player pawn is spawned or restarted, `SetPlayerDefaults` binds that pawn's HealthComponent death event and, the first time, remembers its spawn location and rotation. When the player dies, `HandlePlayerDied` calls `ResetGame`, the single place where a full reset happens. It runs its steps in a fixed order, documented in the file. The enemy controller is stopped and cleared first. The player is teleported home and the Blueprint hook `ResetPlayerAndWorld` runs, where a project can reset inventory and world items. The zone subsystem is cleared. If `bRestartRunOnReset` is on (the default), the run starts over on the game state. The behavior tree restarts last, so patrol sees fresh zone state. Finally `OnGameReset` is broadcast so UI, audio, and effects can respond. `FinishRun` and `IsRunFinished` are BlueprintCallable wrappers around the game state, and `Debug_CompleteZone` is a console command.

The old `AEnemyGameMode` and `ALoanGameModeBase` files are empty stubs that can be deleted. `[CoreRedirects]` in DefaultEngine.ini maps both old class names to `AMinossGameMode`, so Blueprints that were parented to either class still load.

**LoanGameStateBase.h / .cpp.** The game state. It holds `bRunFinished`. `StartRun` clears it and `FinishRun` sets it once. The game mode calls `StartRun` at StartPlay and after each reset.

**PlayerStateHandler.h / .cpp and InventoryActorComponent.h / .cpp.** The player state owns the inventory component, which holds the keys the player has picked up as gameplay tags and broadcasts `OnKeyAdded` and `OnKeyUsed`. The reset does not clear the inventory.

**PlayerControllerHandler.h / .cpp.** The player controller. It adds the input mapping context, binds pause, and shows debug messages when keys are added or used.

**HealthComponent.h / .cpp.** A simple component for the player that tracks whether it is dead. `Die` marks the component dead and broadcasts `OnDied` with the killer. Repeated calls are ignored. It is the bridge between the player's gameplay and the game mode's reset. The component defines a `MaxHealth` value, but nothing in the code uses it, so it is not a damage system yet. See section 7.

**Killable.h / .cpp.** Defines the `IKillable` interface with one function, `Kill(AActor* Instigator)`, declared as a Blueprint-implementable native event. The enemy calls it on any actor it can kill. The player's class must implement it, typically by calling `Die` on its HealthComponent. The .cpp file is an unchanged template stub. The enemy's own checks go through `AEnemyAIController::IsKillable`, which accepts a Blueprint implementation, but `BTTask_TryKillPlayer` still uses `Cast<IKillable>`, which only sees a C++ implementation. Implement it in C++ to be safe.

**PlayerCharacterHandler.h / .cpp.** The player character used by the game: movement, sprint, crouch, grabbing and throwing physics objects, and generator interaction. For noise, it marks itself as the last handler on an object's `UNoiseMakerComponent` when it grabs, releases or throws the object, through the local helper `MarkNoiseHandler`. It does not emit footstep noise yet. See section 7.

**TestCharacter.h / .cpp.** A minimal test player that implements `IKillable` and the team interface (team 1, the player team) and emits footstep noise on a timer while it moves. Its footsteps use `UPawnNoiseEmitterComponent::MakeNoise`, which feeds the old PawnSensing system, not AI Perception. See section 7.

**PressurePlateControllerActor.h / .cpp.** Groups pressure plates into one puzzle. It listens to each plate's `OnStateChanged`, and the first time all plates are pressed together it completes its `ZoneId`. Plates expose `IsPressed` and `OnStateChanged` for it. It does not save anything itself: once the zone is completed, the zone subsystem and the save file hold that fact.

**ButtonDoorControllerActor.h / .cpp.** Opens its door and completes its `ZoneId` when all its buttons are pressed.

**GeneratorPuzzleActor.h / .cpp.** A puzzle actor with a repair skill check. When the repair reaches 100% it completes its `ZoneId`. A failed check reports a noise at the generator with `FailNoiseLoudness` (1.0) and `FailNoiseRange` (3000), blaming the repairing player as the instigator.

### 4.10 Module and build files

**ProjectMinoss_UE.Build.cs.** The module rules. It lists public dependencies on Core, CoreUObject, Engine, InputCore, and GameplayTags. Section 6.2 describes a required addition.

**ProjectMinoss_UE.h / .cpp.** The standard primary game module boilerplate. It contains no game logic.

---

## 5. How the pieces interact

This section walks through the main runtime flows. Reading it alongside section 4 should make the call paths clear.

### 5.1 Startup and possession

When the level loads, the world creates the PuzzleZoneSubsystem, which reads the zone count from settings. When the player pawn is spawned, the game mode's `SetPlayerDefaults` caches its spawn pose and subscribes to its HealthComponent. At StartPlay the game mode starts the run on the game state. The enemy character is spawned. Its constructor creates the status and patrol components, and BeginPlay records its home location and subscribes to status events. The enemy controller then possesses the character and runs `OnPossess`. That function applies the perception settings, starts the Blackboard and behavior tree, writes the default Blackboard values, subscribes the controller to the status, noise, zone, and perception events, and calls `OnAIPossessed` on the character to set its initial movement speed.

### 5.2 Seeing the player

The AIPerceptionComponent fires a sight stimulus when the player enters the view cone. `HandleTargetPerceptionUpdated` sets `TargetActor` and marks `CanSeeTarget` as true. The Chase branch's ChaseGate decorator now passes. Its state service writes `AI.State.Chase` into `StateTag`, which recalculates movement speed to the chase value. The location service writes `LastKnownLocation` every tick while sight holds. When sight is lost, the controller writes the last known location, clears `TargetActor`, and sets `CanSeeTarget` to false. ChaseGate fails and the tree falls through to Search.

### 5.3 Hearing noise and overload

A noise source reports a noise to the hearing sense. If the enemy is within its hearing range times the loudness (and within the noise's maximum range, if set), the perception component fires a hearing stimulus whose actor is the noise's instigator. The controller pushes a record into the NoiseQueueComponent, and the latest location is written to `InvestigateLocation`. The Investigate branch moves the enemy there. If the queue's records all expire before the enemy arrives, the point is cleared and the investigation is abandoned (see section 7).

If the number of noises in the window reaches the threshold, the queue clears itself, marks itself overloaded, and fires the overload event. When the instigator can be killed, the controller applies SoundOverload for the configured duration, using the Refresh policy so repeated overloads extend it, and points `TargetActor` at the noise instigator. ChaseGate passes on overload even without sight, and the Update Last Known Location service tracks the target's real position while it lasts. When SoundOverload expires, the controller clears `TargetActor` if the enemy cannot currently see anything. When the instigator cannot be killed, the controller sends the enemy to investigate the last heard location instead.

### 5.4 Objects making noise

A prop with a `UNoiseMakerComponent` is dropped. The physics hit reaches the component, which computes the change in speed from the impulse and the mass. If that is above `MinImpactSpeed`, it maps it to a loudness, plays the impact sound if one is set, and reports the noise at the impact point. With Self attribution the prop is the instigator: the enemy hears a neutral actor, queues it and investigates. Three loud impacts in the window would reach the overload threshold, but because a prop cannot be killed, the enemy investigates rather than hunting. With LastHandler attribution, a noise made within five seconds of the player grabbing, releasing, throwing or bumping the prop is blamed on the player, so enough of them can start a SoundOverload hunt on the player.

### 5.5 Forced noise

A level script or puzzle calls `ForceNoiseOnAllEnemies`. Every enemy controller gets `HearForcedNoise`, whatever the distance. In Investigate mode, the point is written and protected, and the enemy goes there as soon as Investigate is its best branch. In Summon mode, the controller first drops SoundOverload, the target and the search point. If the player is still in view, sight reports them again on its next update, because the target was forgotten, and the chase resumes. Otherwise the tree falls to Investigate and the enemy heads to the point. Ordinary noises heard on the way do not move the point. When the Investigate branch clears the key after Look Around, the observer releases the protection and ordinary noises work again.

### 5.6 Player-aware patrol

Each time the Patrol branch runs Get Next Patrol Point, the patrol component checks where the player is. If the player is within the attract radius of a major's area, that area becomes the focus and the enemy's next point is the area point closest to the player. After that it loops through the area. When the player moves beyond the release radius, the focus ends and the normal route continues from that area. Because the check happens when a new point is picked, the enemy finishes walking to its current point before it changes direction. With `bInterruptPatrolForPlayerArea` on, the controller also checks on a timer and rewrites `CurrentPatrolPoint` as soon as the player enters an area. Leaving an area never interrupts.

### 5.7 Stun and blindness

Stunned stops the behavior tree in Safe mode and stops movement, so the enemy freezes where it is. Removing Stunned restarts the tree, unless the removal reason is Reset. Blinded saves the last known location and clears the target, unless overload is active, in which case the target is kept so the enemy can keep chasing by sound. Blinded also disables the sight sense. Removing it re-enables sight.

### 5.8 Zone completion and Rage

`MarkZoneCompleted` records the zone and broadcasts `OnZoneCompleted`. The controller computes the Rage threshold as the ceiling of total zones times the ratio. When the completed count meets it, Rage is applied with no duration and the Ignore policy, so it is applied at most once. Rage multiplies movement speed and sight radius, and it persists until a reset.

### 5.9 Kill sequence

The Try Kill Player task checks kill range. With no montage it kills immediately through `IKillable`. With a montage, it waits for the montage to end, optionally re-checks range, and then calls `Kill` on the target. The player's `Kill` typically calls `Die` on its HealthComponent, which broadcasts `OnDied` to the game mode.

### 5.10 Full reset

The game mode's `ResetGame` runs in this order. First, the controller's `PrepareForReset` stops the tree in Safe mode, stops movement, clears Blackboard keys except home location, sets the state to Patrol (which also recalculates speed), clears statuses with the Reset reason, drops any forced investigation, clears the noise queue, forgets perception, teleports the enemy home, and resets the patrol index and the player focus. Second, the player is teleported to the spawn pose and `ResetPlayerAndWorld` runs. Third, the zone subsystem's `Reset` clears completed zones, and the run starts over on the game state. Fourth, the controller's `ResumeAfterReset` restarts the tree. Last, `OnGameReset` is broadcast. The tree restarts after zones are cleared so patrol sees a fresh state, and the broadcast comes last so UI and effects see a finished reset.

---

## 6. Building this on a new project

This section walks through reproducing the system in a fresh Unreal project. The steps are in the order they are needed. The code steps come first, followed by the editor steps that wire the code into a working enemy.

### 6.1 Prerequisites

Use Unreal Engine 5.6. The code uses `UE_DECLARE_GAMEPLAY_TAG_EXTERN` and the 5.6 Blackboard key type API, so earlier versions will not compile without changes. Enable the Gameplay Tags and AI plugins, which are on by default in most templates. A blank C++ project works as the starting point.

### 6.2 Module dependencies

Add the AI module to the module's dependencies. The AI headers used across the code, including AIController, BehaviorTree, Blackboard, and Perception, live in AIModule. The current Build.cs does not list it. Add it to `PublicDependencyModuleNames` alongside GameplayTags, or the build will fail to find those headers. Depending on engine configuration, GameplayTasks may also need to be listed, because the behavior tree depends on it.

### 6.3 Copy the source and compile

Copy all .h and .cpp files into the module's Source folder under the project name. Keep the file names exactly as they are, because Unreal Header Tool generates headers from them. Regenerate project files and build. The gameplay tags, the custom Blackboard key type, and the settings class must compile before the editor steps below will work. The `Gameplay Tag` key type only appears in the Blackboard editor once the module has loaded, so compile and restart the editor if it is missing.

### 6.4 Project settings

Open Project Settings and find the Enemy Game Settings section under Game. Add one gameplay tag to Zone IDs for each puzzle zone, using tags in the `Zone` category, such as `Zone.Hall` or `Zone.Vault`. The count of these tags drives the Rage threshold. Set the Rage ratio, noise threshold, noise window, overload duration, speeds, sight and hearing values, and the Patrol settings for player-aware patrol here. They are saved to DefaultGame.ini under the Game section, so they can be version controlled.

### 6.5 Create the Blackboard asset

The Blackboard is a data asset that defines the schema the behavior tree and the AI controller share. It holds the keys and their types, and nothing else.

1. In the Content Drawer, create an `AI` folder under `Content/` if one does not exist.
2. Right-click inside the folder and choose **Artificial Intelligence → Blackboard**.
3. Name the asset `BB_Enemy`.
4. Double-click `BB_Enemy` to open the Blackboard Editor. The Blackboard panel on the left is where keys are added. The Blackboard Details panel on the right is where a selected key's type and properties are set.

### 6.6 Add the six keys

The C++ code refers to these keys by the `FName` constants in AIBlackboardKeys.h. The names must match exactly, character for character, because the code finds keys by name. Click **New Key** six times and configure each key as shown below.

| Key Name (exact) | Key Type | Base Class / Extra | Purpose |
|---|---|---|---|
| `TargetActor` | Object | Base Class = Actor | The player pawn the enemy is chasing. |
| `LastKnownLocation` | Vector | none | Where the player was last seen, or tracked during overload. |
| `InvestigateLocation` | Vector | none | The most recent noise location, or a forced noise location. |
| `CurrentPatrolPoint` | Object | Base Class = PatrolPoint | The patrol waypoint the enemy is moving toward. |
| `HomeLocation` | Vector | none | Fallback destination when no patrol points remain. |
| `StateTag` | Gameplay Tag | the custom key type from this project | Mirrors the current AI state. |

Two of these types need extra care. For `TargetActor`, the base class must be `Actor`, not `Pawn`. The perception system delivers `AActor*` stimuli, and a `Pawn` base class causes silent type mismatches when the Blackboard tries to store the value. For `CurrentPatrolPoint`, the base class is the `APatrolPoint` C++ class. If it does not appear in the dropdown, confirm that the module compiles.

`StateTag` must use the custom `Gameplay Tag` key type. Do not substitute a Name or Enum key. The custom type exists so that `MatchesTagExact` works in the Chase and Investigate decorators, and a Name key would require string comparison and lose hierarchical tag matching.

### 6.7 Create the Behavior Tree asset

The behavior tree references the Blackboard, and without that link the tree cannot read or write any key.

1. In the same `AI` folder, right-click and choose **Artificial Intelligence → Behavior Tree**. Name it `BT_Enemy`.
2. Double-click `BT_Enemy` to open the Behavior Tree Editor.
3. In the toolbar, find the Blackboard Asset dropdown, which usually shows "None". Select `BB_Enemy`.
4. The Blackboard panel should now list all six keys. If it stays empty, the reference did not stick. Reopen the dropdown and select `BB_Enemy` again.

After assigning the Blackboard, the `StateTag` key should show `(None)`. If it shows a hex string instead, the `DescribeValue` override in the custom key type is not being used. Check that the override is declared in the header as `protected` and marked `override`.

The node layout is covered in 6.12, after the wiring is complete.

### 6.8 Assign the Blackboard and tree to the AI Controller

`AEnemyAIController` exposes two editable slots, `BehaviorTreeAsset` and `BlackboardAsset`. Fill them on the Blueprint subclass that runs in the game, not on the C++ class itself.

1. If no Blueprint exists yet, go to the Content Drawer, right-click, choose **Blueprint Class**, search for `EnemyAIController`, and name the result `BP_EnemyAIController`.
2. Open `BP_EnemyAIController` and go to **Class Defaults**.
3. In the AI category, set **Behavior Tree Asset** to `BT_Enemy` and **Blackboard Asset** to `BB_Enemy`.
4. Compile and save.

### 6.9 Assign the AI Controller to the enemy character

The enemy character must be possessed by this controller and not the default AI controller. Possession is what triggers `OnPossess`, which starts the tree and writes the Blackboard defaults.

1. Open the enemy character Blueprint, the one derived from `AEnemyCharacter`.
2. Go to **Class Defaults**.
3. Under the Pawn category, set **AI Controller Class** to `BP_EnemyAIController`.
4. In the same category, set **Auto Possess AI** to **Placed in World or Spawned**. This makes the controller possess the pawn whether the enemy is placed in the level or spawned at runtime.

### 6.10 Set up the patrol route

The patrol component on the enemy needs its waypoints before it can patrol.

Place patrol point actors in the level. Give each one a zone tag that matches an entry in Zone IDs, and mark it as Major or Minor. Minor points belong to the Major above them in the route.

Select the enemy in the level and open its patrol component. Fill the Majors array with the Major patrol points in the order the enemy should visit them. For each Major that has minor points, set its MinorPoints array in the order they should be visited. The Majors list is the only place the route order is stored, so keep it in sync with the level layout.

Each major and its minors also form an area for player-aware patrol. Group minors under the major whose area they cover, because that grouping decides where the enemy loops when the player is nearby. A major with no minors gives an area of one point, and the enemy simply stands guard there while the player is close.

### 6.11 Set up the game mode and player

The project uses one game mode, `AMinossGameMode`, through one Blueprint: `BP_LoanGameModeBase`, which is set as the Default GameMode in **Project Settings → Maps & Modes**. Its class defaults point to `BP_PlayerCharacterHandler`, `BP_PlayerControllerHandler`, `APlayerStateHandler` and `ALoanGameStateBase`. Levels should not override the game mode, except the main menu, which uses its own menu mode. Override `ResetPlayerAndWorld` in that Blueprint to reset inventory and world items.

The player pawn must have a `UHealthComponent`, and its class must implement `IKillable`. In its Kill implementation, call Die on the health component and pass the killer. `APlayerCharacterHandler` does both in C++. The enemy will not reset the world unless this chain is in place. The game mode logs a warning if the player pawn has no health component.

For the enemy to hear the player move, the player must report footstep noise. Call `MakeNoise(Loudness, this, GetActorLocation(), MaxRange)` on the pawn on a timer or from footstep animation notifies, or `UAISense_Hearing::ReportNoiseEvent`. Do not rely on `UPawnNoiseEmitterComponent::MakeNoise` alone, because it does not reach AI Perception. Lower the loudness when crouching and raise it when sprinting, and keep the interval and threshold in mind: at one step every 0.4 seconds, three steps take 0.8 seconds, which reaches the default overload threshold.

### 6.12 Build the behavior tree structure

The diagram below is the reference layout for `BT_Enemy`. The prose after it explains what each branch does.

```
BT_Enemy   (Blackboard: BB_Enemy)

Root Selector   (runs top to bottom; the first branch that succeeds wins)
│
├── 1. CHASE
│      Decorators:  ChaseGate                              abort: Both
│      Services:    Update State Tag → Chase
│                   Update Last Known Location
│      Tasks:       Move To  (TargetActor, stop at kill range)
│                   Try Kill Player
│
├── 2. SEARCH
│      Decorators:  LastKnownLocation is set               abort: Both
│                   TargetActor is not set                 abort: Both
│      Services:    Update State Tag → Search
│      Tasks:       Move To  (LastKnownLocation)
│                   Look Around  (about 2 seconds)
│                   Search Nearby  (optional)
│                   Clear Blackboard Key  (LastKnownLocation)
│
├── 3. INVESTIGATE   (heard noises, object noises, forced noises)
│      Decorators:  InvestigateLocation is set             abort: Both
│                   StateTag equals Patrol  *              abort: Self
│      Services:    Update State Tag → Investigate
│      Tasks:       Move To  (InvestigateLocation, Observe Blackboard Value on)
│                   Look Around
│                   Clear Blackboard Key  (InvestigateLocation)   ← required: releases forced noises
│
└── 4. PATROL   (fallback, no decorator)
       Services:    Update State Tag → Patrol
       Selector   (stops the branch from looping without progress)
       ├── Move to patrol point
       │      Get Next Patrol Point   (fails when no valid points remain; applies player focus)
       │      Move To  (CurrentPatrolPoint, Observe Blackboard Value on if interrupting)
       │      Wait  (0.5 seconds, with random variation)
       └── Idle at home
              Move To  (HomeLocation, small acceptance radius)
              Wait  (10 seconds)

Key
  Decorator / Service    shown above the tasks in each branch
  abort: Both / Self     the decorator's Observer Abort setting
  *                      custom node, still to be built
```

![img.png](img.png)

Three parts of the diagram depend on nodes that the project may not yet contain, so check them before building the tree:

- **StateTagEquals** is marked as a custom node. The project has `BTDecorator_HasStatusTag`, but that checks status effects such as Stunned, not the `StateTag` key. You will need to write a decorator that compares the `StateTag` key against a tag, or use an equivalent check that reads the key through the Blackboard.
- **SearchNearby** is optional and is not in the project. Leave it out at first and add it later if the enemy should check the area around the last known location.
- **Wait** and **MoveTo** are built-in Behavior Tree nodes and need no custom code.

The branches below follow the diagram.

The first branch is Chase. It uses the ChaseGate decorator, Update State Tag set to Chase, the Update Last Known Location service, and a Try Kill Player task that runs when the enemy is close. It then moves to the last known location.

The second branch is Search. It runs when there is a last known location and no target. It sets the state to Search, moves to the location, and runs Look Around before clearing the key.

The third branch is Investigate. It is gated on the `InvestigateLocation` key and sets the state to Investigate. Every kind of noise ends up here: heard noises, object noises that do not start a hunt, and forced noises. Keep Observe Blackboard Value on for its Move To, so a newer noise re-paths the enemy. Keep the Clear Blackboard Key task at the end: clearing the key is what releases a forced noise's protection. If you build the planned "StateTag equals Patrol" decorator, be aware that it stops an Investigate-mode forced noise from interrupting a Search. Summon mode is not affected, because it clears the search point.

The fourth branch is Patrol. It uses the Zone Not Completed decorator on each patrol step, then Get Next Patrol Point to pick the target, a move to it, and a Look Around on arrival. When Get Next Patrol Point fails, a home-idle sequence moves the enemy back to `HomeLocation` and waits there. Player-aware patrol needs no extra nodes, because Get Next Patrol Point applies the focus. If `bInterruptPatrolForPlayerArea` is on, tick Observe Blackboard Value on the patrol Move To, or the new point is only used at the next step.

Every branch that changes state needs the Update State Tag service, because the state tag drives movement speed.

### 6.13 Complete zones during play

Each puzzle completes its zone itself by calling `MarkZoneCompleted` on the zone subsystem with its zone's tag. Set the tag per instance in the level, in the puzzle's **Zone Id** property, using one of the tags from the zone list in Enemy Game Settings (`Puzzle.Generator`, `Puzzle.PressurePlate`, `Puzzle.Switches`). The patrol points of that area must carry the same tag. Leaving Zone Id empty means the puzzle completes nothing.

- **Generator** (`AGeneratorPuzzleActor`): completes its zone when its repair reaches 100%. One generator is one zone.
- **Buttons** (`AButtonDoorControllerActor`): completes its zone when all its buttons are pressed. Buttons cannot be released, so this happens once. The door is optional.
- **Pressure plates** (`APressurePlateControllerActor`): place one controller per puzzle and add its plates to **Plates**. The zone is completed the first time every plate is pressed at the same time, and stays completed if crates are removed later. Each plate still opens and closes its own Target Door as before.

Completing a zone cannot be undone. Blueprints can call `MarkZoneCompleted` too, since it is BlueprintCallable. To test without solving a puzzle, use the console command `Debug_CompleteZone Puzzle.Generator`.

### 6.14 Make objects noisy

Any actor whose root component is a physics-simulating primitive can make noise when it is hit or shoved.

1. Open the actor's Blueprint, or select it in the level, and choose **Add → Noise Maker**.
2. Check that the root component is the mesh that simulates physics, as in `ACrateActor`. If the root is not a primitive, impact and scrape noise are turned off with a warning in the Output Log, and only manual noise works.
3. Pick the **Attribution**. Use Self for distractions the player throws on purpose, and LastHandler for objects the player should get blamed for knocking over.
4. Set an **Impact Sound** and a **Scrape Sound** if the actor does not already play its own. `ACrateActor` plays its own impact sound, so leave Impact Sound empty on crates or it will play twice.
5. Turn on **Draw Debug**, press Play, and drop, throw and push the object. Each noise draws a sphere showing how far it carries: cyan when the object is blamed, orange when the player is. Raise `MinImpactSpeed` if setting the object down gently makes noise, and lower it if a real drop is silent.

For noises that are not physics, such as a creaking door, a lever or an alarm, add the component and call **Make Noise Here** or **Make Noise At** from the actor's Blueprint with a loudness between 0 and 1 and an optional sound. A loudness of 1 carries the full hearing range (2500 by default), 0.5 carries half of it.

### 6.15 Trigger scripted noises

Use a forced noise when a puzzle or a scripted scene needs the enemy to go somewhere, whatever its distance.

1. From any Blueprint, such as the level script, a puzzle actor or a trigger volume, call **Force Noise On All Enemies**. It is static, so no component is needed. Pass the location, the mode and an optional sound.
2. Choose **Investigate** when the enemy may finish a chase or search first. Choose **Summon** when the scene needs the enemy to come now.
3. On an actor that has a Noise Maker component, **Force Noise Here** does the same at the actor's location.
4. Type `ai.Noise.DebugForced 1` in the console to see a magenta marker where each forced noise lands.

The enemy will not leave the forced point for ordinary noises until it has arrived and the Investigate branch has cleared the key. If the scene needs the enemy to leave sooner, clear `InvestigateLocation` from the script, or send another forced noise to replace the point.

### 6.16 Set up player-aware patrol

Player-aware patrol works once the patrol route from 6.10 is in place. In **Project Settings → Game → Enemy Game Settings → Patrol**, leave **Player Aware Patrol** on and set the two radii. **Player Attract Radius** is how close the player must be to a major or one of its minors for that area to take over. **Player Release Radius** is how far the player must go before the enemy returns to its normal route, and it should be larger than the attract radius. Turn on **Interrupt Patrol For Player Area** only if the enemy should break off mid-walk, and tick Observe Blackboard Value on the patrol Move To if you do. Watch the Output Log for `patrol focus` lines while walking around the level to see which area is chosen.

### 6.17 Verify the setup

Run the NoiseQueue automation test, `ProjectMinoss.NoiseQueue`, from the Session Frontend or the editor test window.

Then press Play and open the Gameplay Debugger by pressing the apostrophe key (`'`), switching to the Behavior Tree category. You should see the following:

- `HomeLocation` is set to the enemy's starting position. `OnPossess` writes it after the tree starts.
- `StateTag` shows `AI.State.Patrol`, not `(None)` and not a hex value.
- `TargetActor`, `LastKnownLocation`, `InvestigateLocation`, and `CurrentPatrolPoint` are empty. `OnPossess` clears them before the tree begins.

If `StateTag` shows `(None)`, the `SetValue` call in `OnPossess` likely failed. Check the Output Log for a `LogBlackboard` warning about a key type mismatch.

Then check the behavior in play. The enemy should patrol between points, chase when it sees the player, search the last known location when sight is lost, investigate a single noise, and hunt the player after three player noises heard within four seconds. Completing enough zones should trigger Rage with a visibly faster walk. Dying in the level should reset everything.

To check noise, switch the Gameplay Debugger to the Perception category. Hearing stimuli should appear when the player moves or a prop is dropped, and `InvestigateLocation` should be set in the Behavior Tree category. If footsteps never appear as hearing stimuli, the player is not reporting noise to AI Perception (see 6.11). Fire a forced noise and check that the enemy walks to it from anywhere in the level and ignores other noises until it arrives. Stand near a major patrol area and check that the enemy's next patrol point is in that area.

### 6.18 Common pitfalls

A few mistakes are specific to this architecture and easy to make.

Do not add a seventh Blackboard key for puzzle completion. Puzzle state lives in `UPuzzleZoneSubsystem`. A `CompletedZones` key would create a second source of truth that can drift out of sync. The Zone Not Completed decorator queries the subsystem directly.

If `CurrentPatrolPoint` shows None at runtime, check that `APatrolPoint` compiles and that Get Next Patrol Point returns Succeeded. The task writes the key only on success. On failure, the Patrol branch falls through to the home-idle sequence, which is the intended behavior.

Blackboard memory is not cleared by restarting the tree. `PrepareForReset` clears the keys explicitly, because starting the tree alone would leave stale `LastKnownLocation` values from the previous run. This code should not be removed.

Do not remove the Clear Blackboard Key task from the Investigate branch. A forced noise stays protected until `InvestigateLocation` is cleared, so without that task ordinary noises would be ignored until the next reset.

Do not give a noise a null instigator. Report the emitting object itself when nothing else should be blamed. `UNoiseMakerComponent` already does this.

## 7. Known issues and gotchas

These items come from reading the source. Each is a point where the code behaves differently from what a reader would expect, or does not yet do what its comments describe. None of them stops the system from building, but a new developer should know about them before relying on the affected behavior.

**Player death resets the world on every death.** `UHealthComponent::Die` sets `bDead`, and `Revive()` clears it. The game mode calls `Revive` from `ResetPlayerAndWorld_Implementation`, so each death triggers a reset. A Blueprint that overrides that function should call the parent or call `Revive` itself.

**The death binding follows the pawn.** AMinossGameMode subscribes to the player pawn's HealthComponent in `SetPlayerDefaults`, which runs whenever a player pawn is spawned or restarted, and again in StartPlay as a fallback. A pawn that is spawned and possessed by hand, outside `RestartPlayer`, is not bound. The reset position is the first pawn's spawn pose.

**A dodged, interrupted, or failed-to-start kill is handled.** `BTTask_TryKillPlayer` finishes with Failed when the target leaves range during the wind-up or the montage is interrupted. If the montage cannot start, the kill lands immediately and the task succeeds. The task finishes before it kills, because a kill can reset the world and stop this tree.

**The overload flag is cleared when overload ends, but nothing reads it.** `UNoiseQueueComponent` sets `bOverloaded` on trigger, and the controller calls `ClearOverloadFlag()` when SoundOverload is removed. `PushNoise` never checks it, so noises keep filling the queue during an overload. Continuous noise, such as footsteps, re-triggers the overload every three noises and refreshes its timer, so the hunt does not end while the player keeps moving within range. The trigger also invalidates the investigate point, so the enemy does not walk to the noise that caused an overload after the chase ends.

**Player footsteps do not reach AI Perception yet.** `ATestCharacter` emits footsteps through `UPawnNoiseEmitterComponent::MakeNoise`, which only feeds the old PawnSensing system, and its `FootstepMaxRange` property is unused. `APlayerCharacterHandler`, the real player, emits no footsteps at all. Until one of them reports noise as described in 6.11, the only player noise the enemy hears is a failed generator check and objects blamed on the player.

**Investigations can be abandoned before arrival.** The noise queue clears `InvestigateLocation` four seconds after the last noise, and the Investigate branch aborts when the key is cleared. At the 200 cm/s walk speed the enemy covers about 800 cm in that time, but it can hear 2500 cm away, so a single distant noise is often dropped mid-walk. Forced noises and noises that reach the overload threshold from an object are not affected, because the controller writes those points itself.

**Loudness only affects range.** The queue counts every noise as one record, so a quiet scrape and a generator failure weigh the same towards an overload. Loudness only changes how far the noise carries. `FailNoiseRange` on the generator (3000) has no effect with the default hearing range of 2500.

**Hearing goes through walls.** Unreal's hearing sense has no occlusion. A noise within range is heard even on the other side of a wall.

**Overload tracks the target itself.** During SoundOverload, the Update Last Known Location service writes the target's real position every tick, not the position of the noise. The enemy knows where the player is for the whole overload.

**Player-aware patrol is deliberate omniscience.** The patrol focus reads the player pawn's real position, not anything the enemy perceived. It is meant as instinct and only changes which patrol points are used. It never starts a chase.

**Rage needs more zones than a reader might expect.** The threshold is the ceiling of the total zone count times 0.6667. With three zones that is 3, so all zones must be completed. With six zones it is 5. If the design intends two-thirds, adjust the ratio or the rounding to match.

**Health has no damage model.** HealthComponent defines a `MaxHealth` property, but nothing reads it and no code applies damage. The only way to die is through Killable, so health is effectively a death flag. Plan for a damage system before relying on partial health.

**The reset runs inside a behavior tree task.** A kill can start inside a tree task. That task calls Kill, which calls Die, which notifies the game mode, which stops the same tree that is running the task. Stopping in Safe mode is meant to handle this, but the path is easy to break if the kill is moved or made asynchronous. Test resets thoroughly after changing the kill task.

**Stun restart is guarded.** The stun removal handler checks `BehaviorTreeAsset` before it restarts the tree.

**Enemy reset teleports.** `PrepareForReset` moves the enemy home with `TeleportTo`, which keeps movement state consistent. Check the home position if it sits in a tight space.

**Some file names do not match their classes.** The file BTS_UpdateLastKnownLocation.h declares UBTService_UpdateLastKnownLocation. Unreal accepts this, but searching for a class name will not find the file. Consider renaming files to match their classes, or document the convention for the team.

**Several hooks have no listeners yet.** OnGameReset, OnZonesReset, `UNoiseMakerComponent::OnNoiseMade`, and the controller's status and noise events are broadcast or handled, but OnGameReset, OnZonesReset and OnNoiseMade are not bound anywhere in this code. They are intended for UI, audio, and effects, and Blueprints can bind to the dynamic ones.

**Constructor values are not the real values.** The controller's constructor sets sight and hearing defaults, but OnPossess overwrites them from settings. If a value appears to have no effect, check the settings, not the constructor.

**Comments refer to a design document that is not part of the project.** Comments cite sections such as "doc §10.1" and "doc §4.3". If that document exists, keep it with the code. It explains the reset order and the Blackboard rules in more detail than the source does.

---

## 8. What lives outside the source code

Three kinds of content are needed to run the system and are not stored in the source code. First, the behavior tree and Blackboard assets, described in section 6 as an inferred layout. Second, the Blueprint classes for the enemy, the player, and the game mode, with their component setup and any overrides of `ResetPlayerAndWorld`. Third, the DefaultGame.ini or other config that holds the enemy game settings, the zone list and the patrol settings. The Noise Maker components placed on props, with their thresholds, sounds and attribution, also live in Blueprints and level instances rather than in code. Adding these three pieces to the team's repository closes most of the gaps a new developer would otherwise hit. The design document referenced in the comments would add the rationale behind the design choices.
