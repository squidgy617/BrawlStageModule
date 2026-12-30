
# Hazard Settings

Nodes must be in the first mdl0 of Model Data 0 with the following order and names: Targets, Disks, Platforms, Sliders, Springs, Cannons, Ladders, Catapults, Warps, Toxins, Conveyors, Waters, Winds, Items, Enemies, End 

## Target

**Scale** - Scale

**Rotation X** - ModelData Index

**Rotation Y** - Collision Index (turn off by setting "CollisionNode" to negative Pos Z) (set to negative index to use a hitbox instead)

**Rotation Z** - Effect Index

**Translation X,Y** - Position

**Translation Z** - Motion Path ModelData Index (overrides position) (node to follow must be called "MoveNode")

## Disk

**Scale X** - Scale X

**Scale Y** - Scale Z

**Scale Z** - Mode (2 - Allow items to activate, 3 - Require constant landing)

**Rotation X** - ModelData Index

**Rotation Y** - Collision Index (turn off by setting "CollisionNode" to negative Pos Z)

**Rotation Z** - Rotation

**Translation X,Y** - Position

**Translation Z** - Motion Path ModelData Index (overrides position) (node to follow must be called "MoveNode")

## Platform

**Scale Z** - Mode (Default - Normal, 2 - Break, 3 - Landing, < 0 - Elevator)

**Rotation X** - ModelData Index

**Rotation Y** - Collision Index (turn off by setting "CollisionNode" to negative Pos Z) (set to negative index to use a hitbox instead)

**Translation X,Y** - Position (can be overwritten with CHR0, see below)

### Normal

**Scale X** - Scale (applies to X, Y, Z)

**Rotation Z** - Rotation Z (set to 360 to have rotation be dictated by motion path)

**Translation Z** - Motion Path ModelData Index (overrides position, needs to be >= 10) (node to follow must be called "MovePlatformNode", this cannot be the root node). If this is a tour object, node should be named starting with "MoveNode" and the node to follow must have the same name.

### Break (requires two sets of anims: On, Off)

**Scale X** - Max Damage

**Scale Y** - Respawn Time

**Translation Z** - Motion Path ModelData Index (overrides position, needs to be >= 10) (node to follow must be called "MovePlatformNode", this cannot be the root node)

Hurtbox Parameters: In the target ModelData, node to follow must be called "HurtNode", start and end offset positions are called "HurtOffsetStart" and "HurtOffsetEnd"

### Landing (contains two sets of anims: On, Off)

**Scale X** - Max Landings

**Scale Y** - Respawn Time

**Translation Z** - Motion Path ModelData Index (overrides position) (needs to be >= 10) (node to follow must be called "MovePlatformNode")

### Elevator

**Scale X,Y** - Range

**Rotation Z** - Positions ModelData Index (Nodes are configured based on target positions excluding the first node)

**Translation Z** - Speed

**-Scale Z** - Acceleration

Rotation Y of the first node in the Positions ModelData is the index of the node the elevator starts at

## Punch Slider

**Rotation X** - ModelData Index

**Rotation Y** - Slider Path ModelData Index (node to follow must be called "MoveNode")

**Translation Z** - Motion Path ModelData Index (node to follow must be called "path_locator")

**Translation X** - Unk1 (Default: 0.9)

**Translation Y** - Unk2 (Default: 0.98)

**Rotation Z** - Unk3 (Default: 60.0)

**Scale X** - Unk4 (Default: 3.0)

**Scale Y** - Unk5 (Default: 0.1)

**Scale Z** - Unk6 (Default: 1.0)

## Spring

**Rotation X** - ModelData Index

**Rotation Y** - Collision Data Index (turn off by setting "CollisionNode" to negative Pos Z)

**Translation X,Y** - Position

**Translation Z** - Motion Path ModelData Index (overrides position) (node to follow must be called "MoveNode")

**Rotation Z** - Rotation Z (set to 360 to have rotation be dictated by motion path)

**Scale X,Y** - Range

**Scale Z** - Bounce

Turn off by setting "AreaNode" to negative Pos Z

## Cannon

**Rotation X** - ModelData Index

**Translation X,Y** - Position

**Translation Z** - Motion Path ModelData Index (overrides position) (needs to be >= 10) (node to follow must be called "MoveNode")

**Rotation Z** - Rotation Z (set to 360 to have rotation be dictated by motion path)

**Rotation Y** - Rotation Speed

**Scale Z** - Max Rotation

**Scale X** - Is Autofire (0 or 1) or number of frames before autofire

**Scale Y** - 1 - Always Rotate (as opposed to only rotate when in the barrel), 2 - Full Rotate (as in do a full rotation rather than stop at Max rotation and turn the other way, 3 - Always Rotate and Full Rotate

## Ladder

**Rotation X** - ModelData Index (must have nodes called "under" and "upper" to define start and end of ladder)

**Translation X,Y** - Position

**Translation Z** - Motion Path ModelData Index (overrides position) (node to follow must be called "MoveNode")

**Rotation Y** - 0 or 1, 1 being restrict being able to exit the ladder by holding up

**Rotation Z** - 0 or 1, unknown

Turn off by setting "AreaNode" to negative Pos Z

## Catapult

**Rotation X** - ModelData Index

**Translation Z** - Motion Path ModelData Index (node to follow must be called "path_locator")

**Translation X** - Vector

**Translation Y** - Motion Ratio

**Scale Z** - Frames Before Start Move

**Rotation Y** - Unk1 (Default: 60.0)

**Rotation Z** - Unk2 (Default: 1.0)

Turn off by setting "AreaNode" to negative Pos Z

## Warp

FROM **Rotation Y** - ModelData Index

FROM **Translation X, Y** - Position 

FROM **Translation Z** - Motion Path ModelData Index (overrides position) (needs to be >= 10) (node to follow must be called "MoveNode")

FROM **Rotation Z** - Rotation Z (set to 360 to have rotation be dictated by motion path)

FROM **Scale Z** - Scale

FROM **Scale X,Y** - Range

FROM **Rotation Y** - Deactivate Frames

TO **Rotation X** - ModelData Index (if warp is two-ways)

TO **Translation X, Y** - Warp Destination

TO **Translation Z** - Motion Path ModelData Index (if warp is two-ways) (needs to be >= 10) (overrides position) (node to follow must be called "MoveNode")

TO **Scale Z** - Warp Type (0 - Warp change status, 1 - keep status unless on ground used for if destination is in the air, 2 - keep status,  3 - horizontal wrap, 4 - vertical wrap, Note: Add 1 before to disable warp during hitstun)

TO **Rotation Z** - isNotAuto (0 or 1)

## Toxin

SW **Translation X, Y** - SW Corner Position

NE **Translation X, Y** - NE Corner Position

NE **Scale X** - damage

NE **Scale Y** - detectionRate

NE **Rotation X** - ModelData Index

NE **Rotation Y** - Collision Index (turn off by setting "CollisionNode" to negative Pos Z) (set to negative index to use a hitbox instead)

NE **Rotation Z** - Rotation Z (set to 360 to have rotation be dictated by motion path)

NE **Translation Z** - Motion Path ModelData Index (overrides position) (node to follow must be called "MoveNode")

SW **Scale** - Scale

Turn off by setting "AreaNode" to negative Pos Z

## Conveyor

SW **Translation X, Y** - SW Corner Position

NE **Translation X, Y** - NE Corner Position

NE **Scale X** - Speed

NE **Scale Y** - isRightDirection (0 or 1)

NE **Rotation X** - ModelData Index

NE **Rotation Y** - Collision Index (turn off by setting "CollisionNode" to negative Pos Z) (set to negative index to use a hitbox instead)

NE **Rotation Z** - Rotation Z (set to 360 to have rotation be dictated by motion path)

NE **Translation Z** - Motion Path ModelData Index (overrides position) (node to follow must be called "MoveNode")

SW **Scale** - Scale

Turn off by setting "AreaNode" to negative Pos Z

## Water

SW **Translation X, Y** - SW Corner Position

NE **Translation X, Y** - NE Corner Position

NE **Scale X** - Speed

NE **Scale Y** - canDrown (0 or 1)

NE **Rotation X** - ModelData Index

NE **Rotation Y** - Collision Index (turn off by setting "CollisionNode" to negative Pos Z) (set to negative index to use a hitbox instead)

NE **Rotation Z** - Rotation Z (set to 360 to have rotation be dictated by motion path)

NE **Translation Z** - Motion Path ModelData Index (overrides position) (node to follow must be called "MoveNode")

SW **Scale** - Scale

Turn off by setting "AreaNode" to negative Pos Z

## Wind

SW **Translation X, Y** - SW Corner Position

NE **Translation X, Y** - NE Corner Position

NE **Scale X** - Strength

NE **Scale Y** - Angle

NE **Rotation X** - ModelData Index

NE **Rotation Y** - Collision Index (turn off by setting "CollisionNode" to negative Pos Z) (set to negative index to use a hitbox instead)

NE **Rotation Z** - Rotation Z (set to 360 to have rotation be dictated by motion path)

NE **Translation Z** - Motion Path ModelData Index (overrides position) (node to follow must be called "MoveNode")

SW **Scale** - Scale

Turn off by setting "AreaNode" to negative Pos Z

## Item

Stage exclusive items must be preloaded using Group 1 of the ItmGen

**Scale X** - Item Id

**Scale Y** - Item Variant

**Scale Z** - Starting status/action

**Rotation X** - FileIndex of brres - 10000 (only for stage exclusive items)

**Rotation Y** - FileIndex of param - 10000 (only for stage exclusive items)

**Rotation Z** - FileIndex of itmparam - 10000 (only for stage exclusive items)

**Translation X,Y** - Position

**Translation Z** - Motion Path ModelData Index (overrides position) (node to follow must be called "MoveNode")

## Enemy

Enemies are stored in the first arc like in Subspace

Param file index = enemyID*2

Brres file index = enemyID*2 + 1

EnmCommon file index = 300

sora_enemy.rel file index = 301

**Scale X** - Enemy Id. To load an enemy variant instead, write the enemy ID in hex like XXXXYY, where XXXX is the variant ID and YY is the enemy ID. Convert this value to decimal and place it in this field to load that variant. Enemy variant PAC files are named EnmEnemyNameXX.pac and EnmEnemyNameXXBrres.pac.

**Scale Z** - Starting status/action

**Rotation X** - Blacklisting flags - 1: spawn blacklist - enemy will never spawn except at spawners where they are explicitly whitelisted. 2: queue blacklist - enemy will never even be queued or loaded unless a tour state overrides this. If set to 3, enemies are blacklisted from both spawning and queueing.

**Rotation Z** - Frequency of enemy spawns, 1 - 100, 0 means enemy will never spawn

**Translation X** - Max enemies in queue. This is the max number of this enemy type that can be in the spawn queue at any time. If set to 0, there is no limit.

**Translation Y** - Instance Memory

**Translation Z** - Resource Memory

## Enemy Groups

For enemies that share resources/BRRES files, you will want to create enemy groups. These are children of the "EnemyGroups" bone and are always named "EnemyGroup#", where # starts with 0 and is incremented for each group you create.

Child bones of the enemy group represent individual enemies that are grouped together. The last child should always be named "EnemyGroupEnd#", where # matches the # of the parent bone.

When enemies are grouped together, their memory footprint is reduced when any other enemy in the group is already loaded, allowing enemies to share resources and load in together when they otherwise might not be able to. For example, Primids share a main BRRES file, so you would create a group for them.

**Scale X** - Enemy ID

**Translation Z** - Resource memory used by enemy when other enemies in the group are already loaded

## Enemy Items

For enemies that might use items, you need to specify what item those enemies will use. You can do so by adding a child bone to the "EnemyItems" bone. Each child bone has the following properties.

**Scale X** - Enemy ID. The ID of the enemy that the item is for.

**Scale Y** - Item ID to load with the enemy. The item's files will be loaded along with the enemy when the enemy is loaded into the stage to prevent potential crashes if the enemy loads before their item files.

**Scale Z** - Item variant

**Translation Z** - Item resource memory, how much memory is used by the item itself.

## Spawner Groups

To create spawners you must create spawner groups. These are children of the "Spawners" bone and are always named "SpawnGroup#", where # starts with 0 and is incremented for each group you create.

Child bones of the spawner group represent individual spawners (see below). The last child should always be named "SpawnGroupEnd#", where # matches the # of the parent bone.

**Rotation X** - Group spawn timer. If max enemy spawns are hit (Rotation Y), no more enemies can spawn from the group until a number of frames equal to this timer have passed.

**Rotation Y** - Maximum number of enemies that can be spawned from grouped spawners before spawn timer is triggered. A value of 0 will not limit total spawns.

**Rotation Z** - Maximum number of enemies that can be spawned from grouped spawners at one time. A value of 0 will not limit enemy spawns.

## Spawner

Spawners are child bones of spawner groups (see above).

EnmCommon file index = 300

sora_enemy.rel file index = 301

**Scale X** - Number of frames before spawner can be used again after spawning an enemy

**Translation X,Y** - Position

**Translation Z** - Motion Path ModelData Index (name of node to follow must match this bone name). When Z position is set to something other than 0 by CHR0 animation, spawner will not spawn enemies. If the ModelData is a tour object, tour will control animations.

## Exclusive List

Exclusive lists are child bones of spawners. They allow you to make it so that only enemies in the list are allowed to appear at that spawner, including enemies with the blacklisted flag. Enemies not listed will never spawn. To create an exclusive list, add a child bone to your Spawner with a name starting with "ExclusiveList". Your spawner may only have a blacklist, whitelist, or exclusive list, no more than one.

Each child bone of the exclusive list represents an enemy that is allowed to spawn. The final bone in the list should always be named starting with "ExclusiveListEnd".

Note that bones shouldn't have identical names, so you should add a suffix after "ExclusiveList" or "ExclusiveListEnd", such as adding the parent bone name to the end.

The following values are used by each child of the exclusive list bone:

**Scale Z** - Index of enemy in "Enemy" bone, zero-indexed. Whatever index is specified here will be allowed to spawn at the spawner. For example, the first entry in your enemy list would have an index of 0.

## Blacklist

Blacklists are child bones of spawners. They allow you to make it so certain enemies are not allowed to appear at that spawner. To create a blacklist, add a child bone to your Spawner with a name starting with "Blacklist". Your spawner may only have a blacklist, whitelist, or exclusive list, no more than one.

Each child bone of the blacklist represents a blacklisted enemy. The final bone in the blacklist should always be named starting with "BlacklistEnd".

Note that bones shouldn't have identical names, so you should add a suffix after "Blacklist" or "BlacklistEnd", such as adding the parent bone name to the end.

The following values are used by each child of the blacklist bone:

**Scale Z** - Index of enemy in "Enemy" bone, zero-indexed. Whatever index is specified here will not be allowed to spawn at the spawner. For example, the first entry in your enemy list would have an index of 0.

## Whitelist

Whitelists are child bones of spawners. They allow you to make it so enemies with the blacklisted flag are allowed to appear at that spawner. Unlike exclusive lists, enemies not specified in the list can still spawn. To create a whitelist, add a child bone to your Spawner with a name starting with "Whitelist". Your spawner may only have a blacklist, whitelist, or exclusive list, no more than one.

Each child bone of the whitelist represents a whitelisted enemy. The final bone in the whitelist should always be named starting with "WhitelistEnd".

Note that bones shouldn't have identical names, so you should add a suffix after "Whitelist" or "WhitelistEnd", such as adding the parent bone name to the end.

The following values are used by each child of the whitelist bone:

**Scale Z** - Index of enemy in "Enemy" bone, zero-indexed. Whatever index is specified here will be allowed to spawn at the spawner. For example, the first entry in your enemy list would have an index of 0.

## Respawns

Spawn points for players, for use with dynamic blast zones. The game will attempt to respawn players at these positions if they are nearby.

**Translation X,Y** - Position

**Translation Z** - Motion Path ModelData Index (name of node to follow must match this bone name). When Z position is set to something other than 0 by CHR0 animation, respawn point will not be used. If the ModelData is a tour object, tour will control animations.

## Tour Objects

Tour objects are models that might move in touring stages.

If the tour object is bound to model data 95, StgPosition will automatically be bound to the first child of the root bone of the first model in the tour object.

**Rotation X** - Index of the model data used for the object

**Rotation Y** - Index of the collision data to use for the object. If set to 0, will not be used. You must create a corresponding collision node and bind it to a bone on the tour object for this to work.

## Tour States

Tour states are different "states" that a touring stage can be in at any given time. They control tour objects to ensure the stage moves as expected.

Each child bone of the TourStates bone represents a state.

**Rotation X** - Number of frames that state lasts for before shifting to another state.

**Rotation Y** - Target checkpoint. The index of the tour state in the "TourStates" parent-bone, zero-indexed, that the tour state eventually switches to. When the tour state changes, it tries to avoid switching to a state that targets a checkpoint that has already been traveled to. If all target checkpoints have been hit at least once, this logic resets.

**Rotation Z** - Checkpoint flag. If set to 1, this indicates the tour state is considered a checkpoint. The target checkpoint field is ignored for tour states that are considered checkpoints. If set to 0, the tour state is considered a "transition", and target checkpoint will not be ignored. If set to 2, the tour state is not considered a transition OR a checkpoint, so it will not be considered a valid option unless there are no valid checkpoint options.

**Translation X** - State change blocker flag. If set to 0, tour state can change as long as timer conditions are met. If set to 1, state change cannot occur until there are no enemies present.

## State Objects

Each tour state has a child bone named starting with `StateObjects`, which defines all of the objects modified by the tour state. To create a list of state objects, add a child bone with a name starting with `StateObjects` under the tour state bone. Each child bone of the `StateObjects` bone represents a single state object. At the end of the list, there should always be a bone named starting with `StateObjectsEnd`.

Note that bones shouldn't have identical names, so you should add a suffix after "StateObjects" or "StateObjectsEnd", such as adding the parent bone name to the end.

**Scale X** - Frame animation speed multiplier

**Rotation X** - Index of the tour object in the "TourObjects" bone, zero-indexed. Whatever index is specified here will determine what model is modified. For example, the first entry in your TourObjects list would have an index of 0.

**Rotation Y** - Index of animation that should play in the model data of your tour object. For instance, if set to 0, the first CHR0 animation for your model will play when this state is active. If set to 1, the second animation will play.

## Destinations

Each tour state has a child bone named starting with `Destinations`, which defines all of the states that the tour might transition to when this state ends. To create a list of destinations, add a child bone with a name starting with `Destinations` under the tour state bone. Each child bone of the `Destinations` bone represents a single state. At the end of the list, there should always be a bone named starting with `DestinationsEnd`.

Note that bones shouldn't have identical names, so you should add a suffix after "Destinations" or "DestinationsEnd", such as adding the parent bone name to the end.

When a state ends (it's frame limit is surpassed), the tour will transition to one of the destinations in this list, selected randomly.

**Rotation X** - Index of the state in the "TourStates" bone, zero-indexed. For instance, if this value is set to 0, then the destination represents the first state under `TourStates`.

## State Enemies

Each tour state can have a child bone named starting with `StateEnemies`, which allows you to override the frequency of enemy spawns when that state is active. To do so, add a child bone with a name starting with `StateEnemies` under the tour state. Each child bone of the `StateEnemies` bone represents a single enemy. At the end of the list, there should always be a bone named starting with `StateEnemiesEnd`.

Note that bones shouldn't have identical names, so you should add a suffix after "StateEnemies" or "StateEnemiesEnd", such as adding the parent bone name to the end.

Note that only enemies that have a frequency set *by default* in the `Enemies` bone can be overridden, because enemies with no frequency set in the `Enemies` bone are never loaded for the current stage. If you don't want an enemy to be allowed to queue at stage start, give them a default frequency but disable them in the first tour state.

**Scale X** - Index of enemy in "Enemy" bone, zero-indexed. Whatever index is specified here will be affected. For example, the first entry in your enemy list would have an index of 0.

**Rotation X** - The blacklisting flags to use for the chosen enemy as long as this tour state is active. For example, setting this value to 1 would make it so as long as this tour state is active, the enemy at the selected index is blacklisted from spawning.

**Rotation Z** - The frequency to use for the chosen enemy as long as this tour state is active. For example, setting this value to 45 would make it so as long as this tour state is active, the enemy at the selected index will have a spawn frequency of 45.