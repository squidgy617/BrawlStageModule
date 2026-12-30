#include "st_slipspace.h"
#include <st/st_class_info.h>
#include <it/it_manager.h>
#include <OS/OSError.h>
#include <OS/OSLink.h>
#include <gm/gm_global.h>
#include <gf/gf_module.h>
#include <gf/gf_heap_manager.h>
#include <em/em_manager.h>
#include <em/em_weapon_manager.h>
#include <mt/mt_prng.h>
#include <MetroTRK.h>
#include <math.h>
#include <ms/ms_message.h>
#include <wchar.h>
#include <ft/ft_manager.h>
#include <so/so_external_value_accesser.h>
#include <st/loader/st_loader_manager.h>
#include <ef/ef_screen.h>
#include <sc/sc_melee.h>
#include <st/operator/st_operator_info.h>
#include <st/operator/st_operator_rule_melee.h>
#include <so/so_world.h>
#include <gf/gf_application.h>
#include <gf/gf_slow_manager.h>
#include <mt/mt_trig.h>
#include <gf/gf_3d_scene.h>
#include <if/if_mngr.h>
#include <st/st_enemy_id_manager.h>
#include <so/damage/so_damage_util_actor.h>
#include <math.h>
#include <em/em_info.h>
#include <snd/snd_system.h>
#include <gf/gf_pad_system.h>

static stClassInfoImpl<Stages::TBreak, stSlipspace> classInfo = stClassInfoImpl<Stages::TBreak, stSlipspace>();

int KO_PLAYERINDEX = 6; // We store KOs on player index 6 (player 7) which is a multi-man slot, not a real player
EfID DIFFICULTY_GFX = ef_ptc_adv_cmn_cannon_3; // Hijack the cannon3 GFX from Subspace to use for difficulty display

int _enemyCount = 0; // Number of enemies currently spawned
int _spawnerCount = 0; // Number of spawners in stage
int _spawnGroupCount = 0; // Number of spawner groups in stage
int _enemyTypeCount = 0; // Number of different types of enemies that can spawn
int _maxFrequency = 0; // Highest enemy frequency in stage
int _respawnPointCount = 0; // Number of respawn points in stage;
int _difficulty = 5; // Difficulty, default normal
int _checkpointCount = 0; // Number of checkpoints in the stage tour
TourState* _lastCheckpoint = NULL; // The last checkpoint tour state that was hit
grTourObject* _stagePositionTourObject = NULL; // Stage position tour object
EnemyOverride* _enemyOverride = NULL;
int _maxSpawns = 0; // Maximum number of enemies that can spawn in this match

// TODO: Possibly change these vectors to use a different heap. ItemExtraResource might work? Only used for trophies spawned by Celebi(?), and we don't allow Pokemon
Vector<SpawnerGroup*> _spawnerGroups(Heaps::StageInstance); // List of spawner groups in stage
Vector<EnemySpawner*> _spawners(Heaps::StageInstance); // List of spawners in stage
Vector<u32> _spawnQueue(Heaps::StageInstance); // Holds queued spawns
Vector<EnemyType*> _enemyTypes(Heaps::StageInstance); // List of enemy types in stage
Vector<EnemyGroup*> _enemyGroups(Heaps::StageInstance); // List of enemy groups in stage
Vector<EnemyItem*> _enemyItems(Heaps::StageInstance); // List of enemey items in stage
Vector<SlipspaceEnemy*> _spawnedEnemyTypes(Heaps::StageInstance); // List of currently spawned enemies in the stage
GameRule _gameMode; // Selected game mode
Vector<RespawnPoint*> _respawnPoints(Heaps::StageInstance); // List of respawn points in stage
int _lastUsedSpawnerIndex = -1; // Last spawner index used
Vector<grTourObject*> _tourObjects(Heaps::StageInstance); // List of tour objects
Vector<TourState*> _tourStates(Heaps::StageInstance); // list of tour states
Vector<EnemyPac*> _enemyPacs(Heaps::StageInstance);
Tour _tour; // Tour
Vector<EnemyModule*> _loadedEnemyModules(Heaps::StageInstance); // List of loaded enemy modules

bool _effectShown = false; // Whether or not the difficulty effect has been displayed already

stSlipspace* stSlipspace::create()
{
    stSlipspace* stage = new (Heaps::StageInstance) stSlipspace();
    return stage;
}
bool stSlipspace::loading()
{
    return true;
}

void stSlipspace::update(float deltaFrame)
{
    // If time mode, force score display on
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(this->m_stageData);
    if (_gameMode == Game_Rule_Time && stageData->useSlipspaceRules)
    {
        if (g_IfMngr != NULL)
        {
            // Loop through players and enable score display
            for (int i = 0; i < (sizeof(g_IfMngr->m_ifPlayers) / sizeof(g_IfMngr->m_ifPlayers[0])); i++)
            {
                if (g_IfMngr->m_ifPlayers[i] != NULL)
                {
                    // Enable score display
                    g_IfMngr->m_ifPlayers[i]->m_scoreDisplay = true;
                    g_IfMngr->m_ifPlayers[i]->updateStockCoin(g_GameGlobal->m_resultInfo->m_playersResultInfo[i].m_koCount);
                    // Example snippet - force coin display on, in case you want to force coin mode behavior even outside of a coin battle
                    // g_IfMngr->m_ifPlayers[i]->updateCoinScoreSub(0);
                    // g_IfMngr->m_ifPlayers[i]->m_gameRule = Game_Rule_Coin;
                    // Update UI with score
                }
            }
        }
    }

    // Force our dummy fighter slot to team 5 so KO tracking works right
    if (g_ftManager->m_isTeams && stageData->useSlipspaceRules)
    {
        g_GameGlobal->m_resultInfo->m_playersResultInfo[KO_PLAYERINDEX].m_teamNo = 5;
    }

    // Handle difficulty select
    gfSceneManager* sceneManager = gfSceneManager::getInstance();
    if (sceneManager != NULL && sceneManager->m_currentScene != NULL)
    {
        scMelee* melee = static_cast<scMelee*>(sceneManager->m_currentScene);
        if (melee->m_operatorReadyGo != NULL && g_ftManager->m_entryManager != NULL)
        {
            stOperator* readyGo = static_cast<stOperator*>(melee->m_operatorReadyGo);

            // Allow selecting difficulty before countdown starts
            if (readyGo->m_state < 3)
            {
                static gfPadStatus status;
                g_gfPadSystem->getSysPadStatus(GF_PAD_SYSTEM_GET_ALL_PADS, &status);
                int mask = GF_PAD_BUTTON_BIT_DPAD_DOWN | GF_PAD_BUTTON_BIT_DPAD_LEFT | GF_PAD_BUTTON_BIT_DPAD_RIGHT | GF_PAD_BUTTON_BIT_DPAD_UP;
                switch (status.m_buttonsHeld.bits & mask)
                {
                    case GF_PAD_BUTTON_BIT_DPAD_DOWN:
                        _difficulty = 2; // Easy
                        break;
                    case GF_PAD_BUTTON_BIT_DPAD_LEFT:
                        _difficulty = 8; // Hard
                        break;
                    case GF_PAD_BUTTON_BIT_DPAD_RIGHT:
                        _difficulty = 11; // Very Hard
                        break;
                    case GF_PAD_BUTTON_BIT_DPAD_UP:
                        _difficulty = 14; // Intense
                        break;
                    default:
                        break;
                }
            }
            // Display difficulty when countdown starts (state 3 is start of countdown)
            else if (readyGo->m_state == 3 && !_effectShown)
            {
                // Disable player tags
                // for (int i = 0; i < g_ftManager->getEntryCount(); i++) 
                // {
                //     int entryId = g_ftManager->getEntryIdFromIndex(i);
                //     Fighter* fighter = g_ftManager->getFighter(entryId, -1);
                //     soWorkManageModule& work = fighter->m_moduleAccesser->getWorkManageModule();
                //     work.offFlag(Fighter::Instance::Work::Flag_Cursor);
                //     work.offFlag(Fighter::Instance::Work::Flag_Name_Cursor);
                //     fighter->setCursor(false);
                //     fighter->setNameCursor(false);
                // }
                // Set index of animation and SFX based on selected difficulty
                int effectIndex = 1;
                int difficultySfx = 0;
                int volume = 1;
                switch (_difficulty)
                {
                    case 2:
                        effectIndex = 0;
                        difficultySfx = 0x20;
                        volume = 2;
                        break;
                    case 5:
                        effectIndex = 1;
                        break;
                    case 8:
                        effectIndex = 2;
                        difficultySfx = 0x1D;
                        volume = 2;
                        break;
                    case 11:
                        effectIndex = 3;
                        difficultySfx = 0x1A;
                        volume = 2;
                        break;
                    case 14:
                        effectIndex = 4;
                        difficultySfx = 0x17;
                        volume = 3;
                        break;
                }
                // Draw 2D effect on screen
                if (stageData->displayDifficulty)
                {
                    Vec3f pos = Vec3f(0, -10, 0);
                    Vec3f rot = Vec3f(0, 0, 0);
                    Vec3f scale = Vec3f(0.25, 0.25, 0.25);
                    g_ecMgr->setDrawPrio(1);
                    g_ecMgr->preSet2dScene(true);
                    g_ecMgr->preSetAnmIdx(effectIndex, effectIndex, effectIndex, effectIndex, effectIndex, effectIndex);
                    g_ecMgr->setEffect(ef_ptc_adv_cmn_cannon_3, &pos, &rot, &scale);
                    g_ecMgr->preSetAnmIdx(0, 0, 0, 0, 0, 0);
                    g_ecMgr->preSet2dScene(false);
                    g_ecMgr->setDrawPrio(0xffffffff);
                    // Play SFX
                    if (difficultySfx > 0)
                    {
                        // Jank volume control
                        for (int i = 0; i < volume; i++)
                        {
                            playSeBasic((SndID)difficultySfx, 0);
                        }
                    }
                }
                _effectShown = true;
            }
        }
    }

    // Dynamic blast zone stuff
    if (this->gameIsStarting) {
        return;
    }
    if (this->cameraFrames > 0)
    {
        this->cameraFrames -= deltaFrame;
    } else
    {
        this->cameraStopped = false;
        this->cameraFrames = 0;
    }
    if (this->cameraFramesOut > 0)
    {
        this->cameraFramesOut -= deltaFrame;
    } else
    {
        this->cameraStoppedOut = false;
        this->cameraFramesOut = 0;
    }
    // End dynamic blast zone stuff

    itManager* itemManager = itManager::getInstance();
    if (!this->isItemsInitialized && itemManager->isCompItemKindArchive(Item_Hammer, 0, true)) {
        Ground* ground = this->getGround(0);
        u32 itemsIndex = ground->getNodeIndex(0, "Items");
        u32 endIndex = ground->getNodeIndex(0, "Enemies");
        for (int i = itemsIndex + 1; i < endIndex; i++) {
            nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            this->putItem(resNodeData->m_scale.m_x, resNodeData->m_scale.m_y, resNodeData->m_scale.m_z, resNodeData->m_translation.xy(), resNodeData->m_translation.m_z);
        }
        this->isItemsInitialized = true;
    }

    // Store spawners and enemies
    gfModuleManager* moduleManager = gfModuleManager::getInstance();
    if (moduleManager->isLoaded("sora_enemy.rel")) {
        emManager *enemyManager = emManager::getInstance();
        if (!this->isEnemiesInitialized && enemyManager->isCompArchiveAll()) {
            grArea* ground = static_cast<grArea*>(this->getGround(0));
            // Initialize spawners
            int spawnGroups = ground->getNumNodesWithFormat("SpawnGroup%d");
            // Iterate through spawner groups
            int currentSpawner = -1;
            for (int i = 0; i < spawnGroups; i++) {
                u32 itemsIndex;
                u32 endIndex;
                ground->getNodeIndexWithFormat(&itemsIndex, 0, "SpawnGroup%d", i);
                ground->getNodeIndexWithFormat(&endIndex, 0, "SpawnGroupEnd%d", i);
                // Get spawn group data
                nw4r::g3d::ResNodeData* spawnGroupData = ground->m_sceneModels[0]->m_resMdl.GetResNode(int(itemsIndex)).ptr();
                SpawnerGroup* newSpawnGroup = new (Heaps::StageInstance) SpawnerGroup();
                newSpawnGroup->timerLength = spawnGroupData->m_rotation.m_x;
                newSpawnGroup->maxTotalSpawns = spawnGroupData->m_rotation.m_y;
                newSpawnGroup->maxSimultaneousSpawns = spawnGroupData->m_rotation.m_z;
                newSpawnGroup->timer = 0;
                newSpawnGroup->totalSpawns = 0;
                _spawnerGroups.push(newSpawnGroup);
                // Iterate through spawners in group
                bool inList = false;
                for (int j = itemsIndex + 1; j < endIndex; j++)
                {
                    nw4r::g3d::ResNode resNode = ground->m_sceneModels[0]->m_resMdl.GetResNode(j);
                    char* nodeName = ground->getNodeName(resNode);
                    nw4r::g3d::ResNodeData* resNodeData = resNode.ptr();
                    // End list
                    if (strncmp(nodeName, "WhitelistEnd", strlen("WhitelistEnd")) == 0 || strncmp(nodeName, "BlacklistEnd", strlen("BlacklistEnd")) == 0 || strncmp(nodeName, "ExclusiveListEnd", strlen("ExclusiveListEnd")) == 0)
                    {
                        inList = false;
                    }
                    // Start whitelist
                    else if (strncmp(nodeName, "Whitelist", strlen("Whitelist")) == 0)
                    {
                        inList = true;
                        _spawners[currentSpawner]->listType = Whitelist;
                    }
                    // Start blacklist
                    else if (strncmp(nodeName, "Blacklist", strlen("Blacklist")) == 0)
                    {
                        inList = true;
                        _spawners[currentSpawner]->listType = Blacklist;
                    }
                    // Start exclusive list
                    else if (strncmp(nodeName, "ExclusiveList", strlen("ExclusiveList")) == 0)
                    {
                        inList = true;
                        _spawners[currentSpawner]->listType = ExclusiveList;
                    }
                    // If in list, add enemies to it
                    else if (inList)
                    {
                        _spawners[currentSpawner]->listedEnemies->push(resNodeData->m_scale.m_z);
                        _spawners[currentSpawner]->listSize++;
                    }
                    // Otherwise, add spawner
                    else
                    {
                        currentSpawner++;
                        EnemySpawner* newSpawner = new (Heaps::StageInstance) EnemySpawner();
                        newSpawner->startStatus = resNodeData->m_scale.m_z;
                        newSpawner->pos = *resNodeData->m_translation.xy();
                        newSpawner->nodeName = nodeName;
                        newSpawner->motionPathIndex = resNodeData->m_translation.m_z;
                        newSpawner->groupIndex = i;
                        newSpawner->respawnTimerLength = resNodeData->m_scale.m_x;
                        newSpawner->listSize = 0;
                        newSpawner->listedEnemies = new (Heaps::StageInstance) Vector<u32>(Heaps::StageInstance);
                        newSpawner->timer = 0;
                        newSpawner->motionPath = NULL;
                        newSpawner->listType = None;
                        _spawners.push(newSpawner);
                        _spawnerCount++;
                    }
                }
                _spawnGroupCount++;
            }
            // Initialize enemies
            int itemsIndex = ground->getNodeIndex(0, "Enemies");
            int endIndex = ground->getNodeIndex(0, "EnemyGroups");
            int maxEnemyIndex = 0;
            for (int i = itemsIndex + 1; i < endIndex; i++)
            {
                nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
                if (resNodeData->m_rotation.m_z > 0) // Only add enemies with frequency > 0
                {
                    EnemyType* newEnemyType = new (Heaps::StageInstance) EnemyType();
                    newEnemyType->index = maxEnemyIndex;
                    newEnemyType->enemyId = resNodeData->m_scale.m_x;
                    newEnemyType->startStatus = resNodeData->m_scale.m_z;
                    newEnemyType->size = resNodeData->m_translation.m_y;
                    newEnemyType->assetSize = resNodeData->m_translation.m_z;
                    newEnemyType->frequency = resNodeData->m_rotation.m_z;
                    newEnemyType->maxInQueue = resNodeData->m_translation.m_x;
                    int enemyFlags = static_cast<int>(resNodeData->m_rotation.m_x);
                    newEnemyType->blacklisted = (enemyFlags & (1 << 0)) != 0;
                    newEnemyType->queueBlacklisted = (enemyFlags & (1 << 1)) != 0;
                    newEnemyType->resourceMemory = 0;
                    newEnemyType->loading = false;
                    newEnemyType->loaded = false;
                    newEnemyType->soundbankHeapLevel = -1;
                    // Load module
                    emInfo* emInfo = emInfo::getInstance();
                    const char* name = NULL;
                    if (emInfo->isPrimKind((EnemyKind)newEnemyType->enemyId))
                    {
                        name = "Prim"; // Always load prim module even for variants
                    }
                    else 
                    {
                        name = emInfo->getNamePtr((EnemyKind)newEnemyType->enemyId) + 2; // Skip "em" prefix
                    }
                    if (name != NULL)
                    {
                        bool matchFound = false;
                        for (int i = 0; i < _loadedEnemyModules.size(); i++)
                        {
                            // Skip already loaded modules
                            if (strcmp(_loadedEnemyModules[i]->enemyName, name) == 0)
                            {
                                matchFound = true;
                                break;
                            }
                        }
                        if (!matchFound)
                        {
                            // Load enemy module
                            char modulePath[64];
                            // Load from override folder if applicable
                            char* folder = "Enemy";
                            if (isEnemyModuleOverrideEnabled((EnemyKind)newEnemyType->enemyId))
                            {
                                sprintf(modulePath, "Enemy/%s/%s/em_%s.rel", _enemyOverride->m_enmOverrideFolder, name, name);
                            }
                            else
                            {
                                sprintf(modulePath, "Enemy/%s/em_%s.rel", name, name);
                            }
                            EnemyModule* newEnemyModule = new (Heaps::StageInstance) EnemyModule();
                            newEnemyModule->enemyName = name;
                            newEnemyModule->enemyModule = loadEnemyModule(modulePath, Heaps::OverlayStage);
                            _loadedEnemyModules.push(newEnemyModule);
                        }
                    }
                    // Update max frequency so it matches highest in stage
                    if (newEnemyType->frequency > _maxFrequency)
                    {
                        _maxFrequency = newEnemyType->frequency;
                    }
                    // Test code for loading soundbanks in advance
                    if (stageData->soundbankDebug == true)
                    {
                        u32 groupId = emInfo->getSEId((EnemyKind)newEnemyType->enemyId);
                        int soundbankGroupLevel = g_sndSystem->loadSoundGroup((SndGroupID)groupId, 1, true);
                        // Code to capture soundbank heap levels so we can clear them later
                        // TODO: This can go away if we are able to dynamically unload soundbanks
                        if (soundbankGroupLevel >= 0 && newEnemyType->soundbankHeapLevel < 0)
                        {
                            newEnemyType->soundbankHeapLevel = soundbankGroupLevel;
                        }
                    }
                    _enemyTypes.push(newEnemyType);
                    _enemyTypeCount++;
                }
                maxEnemyIndex++;
            }
            // Initialize enemy groups
            int enemyGroups = ground->getNumNodesWithFormat("EnemyGroup%d");
            for (int i = 0; i < enemyGroups; i++) {
                u32 itemsIndex;
                u32 endIndex;
                ground->getNodeIndexWithFormat(&itemsIndex, 0, "EnemyGroup%d", i);
                ground->getNodeIndexWithFormat(&endIndex, 0, "EnemyGroupEnd%d", i);
                nw4r::g3d::ResNodeData* enemyGroupData = ground->m_sceneModels[0]->m_resMdl.GetResNode(int(itemsIndex)).ptr();
                EnemyGroup* enemyGroup = new (Heaps::StageInstance) EnemyGroup();
                enemyGroup->enemies = new (Heaps::StageInstance) Vector<EnemyGroupItem*>(Heaps::StageInstance);
                _enemyGroups.push(enemyGroup);
                for (int j = itemsIndex + 1; j < endIndex; j++)
                {
                    nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(j).ptr();
                    EnemyGroupItem* newEnemyGroupItem = new (Heaps::StageInstance) EnemyGroupItem();
                    newEnemyGroupItem->enemyId = resNodeData->m_scale.m_x;
                    newEnemyGroupItem->sharedResourceSize = resNodeData->m_translation.m_z;
                    _enemyGroups[i]->enemies->push(newEnemyGroupItem);
                }
            }
            // Initialize spawn queue - for testing specific enemy combinations
            // _spawnQueue.push(9);
            // _spawnQueue.push(9);
            // _spawnQueue.push(9);
            // _spawnQueue.push(13);
            // _spawnQueue.push(4);
            // _spawnQueue.push(8);
            // Initialize enemy items
            itemsIndex = ground->getNodeIndex(0, "EnemyItems");
            endIndex = ground->getNodeIndex(0, "Spawners");
            for (int i = itemsIndex + 1; i < endIndex; i++)
            {
                nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
                EnemyItem* newEnemyItem = new (Heaps::StageInstance) EnemyItem();
                newEnemyItem->enemyId = resNodeData->m_scale.m_x;
                newEnemyItem->itemId = resNodeData->m_scale.m_y;
                newEnemyItem->variantId = resNodeData->m_scale.m_z;
                newEnemyItem->itemResourceSize = resNodeData->m_translation.m_z;
                _enemyItems.push(newEnemyItem);
            }
            // Initialize spawner motion paths
            for (int i = 0; i < _spawnerCount; i++)
            {
                if (_spawners[i]->motionPathIndex != 0) 
                {
                    _spawners[i]->motionPath = findOrCreateTourObject(_spawners[i]->motionPathIndex);
                }
                else
                {
                    _spawners[i]->motionPath = NULL;
                }
            }
            this->isEnemiesInitialized = true;
        }
    }

    if (this->isEnemiesInitialized)
    {
        // Update spawner timers
        for (int i = 0; i < _spawnerCount; i++)
        {
            if (_spawners[i]->timer > 0)
            {
                _spawners[i]->timer -= deltaFrame;
            }
        }

        // Update group timers
        for (int i = 0; i < _spawnGroupCount; i++)
        {
            SpawnerGroup* spawnGroup = _spawnerGroups[i];
            if (spawnGroup->timer > 0)
            {
                spawnGroup->timer -= deltaFrame;
            }
        }

        // Remove enemies outside of blast zones
        emManager* enemyManager = emManager::getInstance();
        for(int i = 0; i < _spawnedEnemyTypes.size(); i++)
        {
            if (_spawnedEnemyTypes[i]->enemyCreateId > -1 && enemyManager->isEnemyExist(_spawnedEnemyTypes[i]->enemyCreateId))
            {
                Enemy* enemy = enemyManager->getEnemyPtrFromId(_spawnedEnemyTypes[i]->enemyCreateId);

                // Debug code to render enemy targeting areas
                if (stageData->targetAreaDebug == true)
                {
                    emInfo* emInfo = emInfo::getInstance();
                    int areaCount = emInfo->getAreaNum((EnemyKind)_spawnedEnemyTypes[i]->enemyType->enemyId);
                    for(int i = 0; i < areaCount; i++)
                    {
                        gfArea* area = enemy->m_moduleAccesser->getAreaModule().getAreaInstance(i);
                        area->debugDrawImp();
                    }
                }
                
                Vec3f pos = soExternalValueAccesser::getPos(enemy);
                Vec2f pos2;
                pos2.m_x = pos.m_x;
                pos2.m_y = pos.m_y;
                // Check if in enemy delete range
                bool result = inEnemyDeleteRange(pos2);
                if (!result)
                {
                    // If not in enemy delete range and timer is out, remove the enemy
                    if (_spawnedEnemyTypes[i]->killTimer <= 0)
                    {
                        OSReport("Removing enemy %d \n", _spawnedEnemyTypes[i]->enemyType->enemyId);
                        enemyManager->removeEnemy(_spawnedEnemyTypes[i]->enemyCreateId);
                        _spawnedEnemyTypes[i]->killTimer = 300;
                    }
                    // If timer is not out, decrement it
                    else
                    {
                        _spawnedEnemyTypes[i]->killTimer -= deltaFrame;
                    }
                }
                // If enemy is in enemy delete range, reset timer
                else
                {
                    _spawnedEnemyTypes[i]->killTimer = 300;
                }
            }
        }

        for (int i = 0; i < _maxSpawns; i++)
        {
            if (_spawnQueue.size() > i)
            {
                EnemyType* enemyToSpawn = _enemyTypes[_spawnQueue[i]];
                // If enemy assets are not yet loaded and there is enough space to load them, start loading them
                emManager *enemyManager = emManager::getInstance();
                int enemyCreateId = enemyManager->getPreloadArchiveCreateIdFromKind((EnemyKind)enemyToSpawn->enemyId);
                // Check if enemy archive is already loaded
                bool itemsLoaded = isEnemyItemsLoaded(enemyToSpawn);
                bool enemyLoaded = enemyManager->isCompArchive(enemyCreateId) && itemsLoaded;
                // Check if shared enemies are already loaded
                bool sharedEnemyLoaded = false;
                int sharedResourceSize = 0;
                HeapType sharedEnemyHeap = Heaps::StageResource;
                EnemyGroup* enemyGroup = getEnemyGroup(enemyToSpawn->enemyId);
                if (enemyGroup != NULL)
                {
                    for (int j = 0; j < _enemyTypes.size(); j++)
                    {
                        EnemyGroupItem* sharedEnemy = getEnemyGroupItem(enemyGroup, enemyToSpawn->enemyId);
                        if (_enemyTypes[j]->loaded && !_enemyTypes[j]->loading && isEnemyInGroup(enemyGroup, _enemyTypes[j]->enemyId))
                        {
                            sharedEnemyLoaded = true;
                            sharedResourceSize = sharedEnemy->sharedResourceSize;
                            sharedEnemyHeap = _enemyTypes[j]->heapType;
                            break;
                        }
                    }
                }
                int availableStageMemory = gfHeapManager::getMaxFreeSize(Heaps::StageResource);
                int myAvailableMemory = availableStageMemory;
                int availablePokemonMemory = gfHeapManager::getMaxFreeSize(Heaps::PokemonResource);
                enemyToSpawn->loaded = enemyLoaded;
                // If an enemy is still loading, break so we don't load multiple enemies at once
                if (!enemyLoaded && enemyToSpawn->loading)
                {
                    break;
                }
                // If an enemy's item is being removed, break so we don't run into a race condition where the item is removed after they load
                if (isEnemyItemPendingRemoval(enemyToSpawn))
                {
                    break;
                }
                if (!enemyLoaded && !enemyToSpawn->loading)
                {
                    // Only load enemy if there is space to do so
                    bool loadEnemy = false;
                    HeapType heap = Heaps::StageResource;
                    if (((sharedEnemyLoaded && sharedEnemyHeap == Heaps::StageResource && sharedResourceSize < availableStageMemory) 
                    || enemyToSpawn->assetSize < availableStageMemory) && (itemsLoaded || getTotalItemMemory(enemyToSpawn) < availableStageMemory))
                    {
                        // OSReport("Loading enemy %d into StageResource. Available memory: %d \n", enemyToSpawn->enemyId, availableStageMemory);
                        loadEnemy = true;

                    }
                    // Check PokemonResource if StageResource is full
                    else if (((sharedEnemyLoaded && sharedEnemyHeap == Heaps::PokemonResource && sharedResourceSize < availablePokemonMemory) 
                    || enemyToSpawn->assetSize < availablePokemonMemory) && (itemsLoaded || getTotalItemMemory(enemyToSpawn) < availableStageMemory)) // Items always load into StageResource, so even if we have room in PokemonResource we need to check there for the item
                    {
                        // OSReport("Loading enemy %d into PokemonResource. Available memory: %d \n", enemyToSpawn->enemyId, availablePokemonMemory);
                        loadEnemy = true;
                        heap = Heaps::PokemonResource;
                        myAvailableMemory = availablePokemonMemory;
                    }
                    if (loadEnemy == true)
                    {
                        gfArchive* brres;
                        gfArchive* param;
                        gfArchive* enmCommon;
                        gfArchive* primFaceBrres;
                        this->getEnemyPac(&brres, &param, &enmCommon, &primFaceBrres, (EnemyKind)enemyToSpawn->enemyId);
                        int result = enemyManager->preloadArchive(param, brres, enmCommon, primFaceBrres, (EnemyKind)enemyToSpawn->enemyId, true, heap);
                        // Code to capture soundbank heap levels so we can clear them later
                        // TODO: This can go away if we are able to dynamically unload soundbanks
                        if (result > 0)
                        {
                            void* entry = enemyManager->getEntryPreloadArchivePtrFromId(result);
                            if (entry != NULL)
                            {
                                int soundGroupLevel = *reinterpret_cast<const int*>(static_cast<const u8*>(entry) + 0x10); // hacky way to get the m_soundGroupOffset since it's not publicly accessible
                                if (soundGroupLevel >= 0 && enemyToSpawn->soundbankHeapLevel < 0)
                                {
                                    enemyToSpawn->soundbankHeapLevel = soundGroupLevel;
                                }
                            }
                        }
                        loadEnemyItems(enemyToSpawn);
                        enemyToSpawn->loading = true;
                        enemyToSpawn->resourceMemory = myAvailableMemory;
                        enemyToSpawn->heapType = heap;
                    }
                    // Break even if enemy can't load, to prevent enemies further back in the queue from loading
                    break;
                }
                else if (enemyLoaded && enemyToSpawn->loading)
                {
                    int availableMemory = availableStageMemory;
                    if (enemyToSpawn->heapType == Heaps::PokemonResource)
                    {
                        availableMemory = availablePokemonMemory;
                    }
                    enemyToSpawn->loading = false;
                    enemyToSpawn->resourceMemory = enemyToSpawn->resourceMemory - availableMemory;
                    OSReport("Loaded resources for enemy %d. Uses %d resource memory. \n", enemyToSpawn->enemyId, enemyToSpawn->resourceMemory);
                }
            }
        }

        // Shuffle spawners
        Vector<int> randomizedSpawnerIndexes;
        // Populate randomized queue in order
        int availableSpawnerCount = 0;
        for (int i = 0; i < _spawnerCount; i++)
        {
            // Only add spawners that are within the camera range and aren't part of an already maxed out group
            Vec2f pos = _spawners[i]->pos;
            bool nodeVisible = true;
            // If spawner has a motion path, use motion path position for spawning
            if (_spawners[i]->motionPath != NULL)
            {
                Vec3f motionPathPos;
                _spawners[i]->motionPath->getNodePosition(&motionPathPos, 0, _spawners[i]->nodeName);
                pos = Vec2f(motionPathPos.m_x, motionPathPos.m_y);
                nodeVisible = motionPathPos.m_z == 0;
            }
            if ((!stageData->cameraRangeSpawns || inCameraRange(pos)) && canSpawnEnemyInGroup(_spawners[i]->groupIndex) 
            && nodeVisible)
            {
                randomizedSpawnerIndexes.push(i);
                availableSpawnerCount++;
            }
            
        }
        for (int i = 0; i < availableSpawnerCount; i++)
        {
            // Get random spawner index
            int randSpawnerIndex = randi(availableSpawnerCount);
            // Swap randomly selected spawner with current index
            int temp = randomizedSpawnerIndexes[i];
            randomizedSpawnerIndexes[i] = randomizedSpawnerIndexes[randSpawnerIndex];
            randomizedSpawnerIndexes[randSpawnerIndex] = temp;
        }

        // Iterate through spawners and spawn enemies
        for (int i = 0; i < availableSpawnerCount && _enemyCount < _maxSpawns && _spawnQueue.size() > 0; i++)
        {
            int si = randomizedSpawnerIndexes[i];
            // Check if spawner is still available, and if not, skip it
            if (!canSpawnEnemyInGroup(_spawners[si]->groupIndex))
            {
                continue;
            }
            // Iterate through spawn queue to attempt to spawn each enemy at this spawn point
            for (int j = 0; j < _spawnQueue.size(); j++)
            {
                EnemyType* enemyToSpawn = _enemyTypes[_spawnQueue[j]];
                emManager *enemyManager = emManager::getInstance();
                // Only spawn enemies from available spawners and if enemy assets are loaded
                int availableStageInstance = gfHeapManager::getMaxFreeSize(Heaps::StageInstance);
                int availableItemExtraResource = gfHeapManager::getMaxFreeSize(Heaps::ItemExtraResource);
                // Check if enemy is in whitelist
                bool whitelisted = _spawners[si]->listType != ExclusiveList && isEnemyAllowedToSpawn(enemyToSpawn);
                for (int k = 0; k < _spawners[si]->listSize; k++)
                {
                    if (_spawners[si]->listedEnemies->get(k) == enemyToSpawn->index)
                    {
                        whitelisted = true;
                        break;
                    }
                }
                // Check if enemy is in blacklist
                bool blacklisted = false;
                if (_spawners[si]->listType == Blacklist)
                {
                    for (int k = 0; k < _spawners[si]->listSize; k++)
                    {
                        if (_spawners[si]->listedEnemies->get(k) == enemyToSpawn->index)
                        {
                            blacklisted = true;
                            break;
                        }
                    }
                }
                // Check if enemy can be spawned
                if (enemyToSpawn->loaded && _spawners[si]->timer <= 0 
                    && (enemyToSpawn->size < availableStageInstance
                    || enemyToSpawn->size < availableItemExtraResource)
                    && whitelisted && !blacklisted)
                {
                    // Select heap to use
                    HeapType heap = Heaps::StageInstance;
                    if (enemyToSpawn->size < availableStageInstance)
                    {
                        heap = Heaps::StageInstance;
                    }
                    else if (enemyToSpawn->size < availableItemExtraResource)
                    {
                        heap = Heaps::ItemExtraResource;
                    }
                    // Spawn enemy
                    this->putEnemy(enemyToSpawn, enemyToSpawn->startStatus, &_spawners[si]->pos, 0, _spawners[si]->groupIndex, _spawners[si], heap);
                    // Pop from current position in queue
                    for (int k = j; k < _spawnQueue.size() - 1; k++)
                    {
                        _spawnQueue[k] = _spawnQueue[k + 1];
                    }
                    _spawnQueue.pop();
                    // Reset timer
                    if (_spawners[si]->respawnTimerLength > stageData->spawnTimer)
                    {
                        _spawners[si]->timer = _spawners[si]->respawnTimerLength;
                    }
                    else
                    {
                        _spawners[si]->timer = stageData->spawnTimer;
                    }
                    // Increment group spawn count if there's a limit
                    SpawnerGroup* spawnGroup = _spawnerGroups[_spawners[si]->groupIndex];
                    if (spawnGroup->maxTotalSpawns > 0)
                    {
                        spawnGroup->totalSpawns++;
                    }
                    // If group spawn count limit is reached, set timer and reset count
                    if (spawnGroup->maxTotalSpawns > 0 && 
                        spawnGroup->totalSpawns >= spawnGroup->maxTotalSpawns)
                    {
                        spawnGroup->timer = spawnGroup->timerLength;
                        spawnGroup->totalSpawns = 0;
                    }
                    // If enemy spawned, spawner was used successfully, so break to go to next spawner
                    break;
                }
            }
        }

        // Queue spawns if there's room
        if (isEnemiesInitialized)
        {
            for (int i = 0; i < _maxSpawns; i++)
            {
                // TODO: Group enemies of the same type together in queue?
                if (_spawnQueue.size() < _maxSpawns)
                {
                    // Select random enemy
                    int randomIndex = getRandomEnemy();
                    if (randomIndex > -1)
                    {
                        _spawnQueue.push(randomIndex); // Spawn random enemy from enemy list
                    }
                }
            }
        }
        // OSReport("OverlayStage: %d \n", gfHeapManager::getMaxFreeSize(Heaps::OverlayStage));
        // OSReport("Queued spawns: %d, %d, %d, %d, %d \n", _enemyTypes[_spawnQueue[0]]->enemyId, _enemyTypes[_spawnQueue[1]]->enemyId, _enemyTypes[_spawnQueue[2]]->enemyId, _enemyTypes[_spawnQueue[3]]->enemyId, _enemyTypes[_spawnQueue[4]]->enemyId);
    }

    // Initialize respawns
    if (!this->isRespawnsInitialized) {
        grArea* ground = static_cast<grArea*>(this->getGround(0));
        u32 respawnsIndex = ground->getNodeIndex(0, "Respawns");
        u32 endIndex = ground->getNodeIndex(0, "TourObjects");
        for (int i = respawnsIndex + 1; i < endIndex; i++) {
            nw4r::g3d::ResNode resNode = ground->m_sceneModels[0]->m_resMdl.GetResNode(i);
            nw4r::g3d::ResNodeData* resNodeData = resNode.ptr();
            RespawnPoint* newRespawn = new (Heaps::StageInstance) RespawnPoint();
            newRespawn->position.m_x = resNodeData->m_translation.m_x;
            newRespawn->position.m_y = resNodeData->m_translation.m_y;
            newRespawn->nodeName = ground->getNodeName(resNode);
            newRespawn->motionPathIndex = resNodeData->m_translation.m_z;
            newRespawn->motionPath = NULL;
            // Initialize motion path
            if (newRespawn->motionPathIndex != 0)
            {
                newRespawn->motionPath = findOrCreateTourObject(newRespawn->motionPathIndex);
            }
            else
            {
                newRespawn->motionPath = NULL;
            }
            _respawnPoints.push(newRespawn);
            _respawnPointCount++;
        }
        this->isRespawnsInitialized = true;
    }

    if (!this->isAssistInitialized && itemManager->isCompItemKindArchive(itemManager->m_nextAssistInfo.m_kind, itemManager->m_nextAssistInfo.m_variation, true)) {
        Vec3f pos;
        this->m_stagePositions->getCameraCenter(&pos);
        BaseItem* item = itemManager->createItem(itemManager->m_nextAssistInfo.m_kind, itemManager->m_nextAssistInfo.m_variation);
        item->warp(&pos);
        item->setVanishMode(false);
        this->isAssistInitialized = true;
    }

    if (targetsLeft == 0) {
        if (this->pokeTrainerGround->m_modelAnims[0]->m_resFile.GetResAnmChrNumEntries() > 1) {
            this->pokeTrainerGround->changeNodeAnim(1, 0);
        }
        if (this->pokeTrainerGround->m_modelAnims[0]->m_resFile.GetResAnmVisNumEntries() > 1) {
            this->pokeTrainerGround->changeVisibleAnim(1, 0);
        }
        if (this->pokeTrainerGround->m_modelAnims[0]->m_resFile.GetResAnmTexPatNumEntries() > 1) {
            this->pokeTrainerGround->changeTexAnim(1, 0);
        }
        if (this->pokeTrainerGround->m_modelAnims[0]->m_resFile.GetResAnmTexSrtNumEntries() > 1) {
            this->pokeTrainerGround->changeTexSrtAnim(1, 0);
        }
        if (this->pokeTrainerGround->m_modelAnims[0]->m_resFile.GetResAnmClrNumEntries() > 1) {
            this->pokeTrainerGround->changeMatColAnim(1, 0);
        }
        if (this->pokeTrainerGround->m_modelAnims[0]->m_resFile.GetResAnmShpNumEntries() > 1) {
            this->pokeTrainerGround->changeShapeAnim(1, 0);
        }
    }

    if (!this->isEndProcessed) {
        if (g_GameGlobal->m_resultInfo->m_decisionKind == gmResultInfo::Decision_Complete) {

            this->isEndProcessed = true;
            nw4r::g3d::ResNodeData* resNodeData = this->getGround(0)->m_sceneModels[0]->m_resMdl.GetResNode("End").ptr();
            if (resNodeData->m_rotation.m_x > 0) {
                this->playSeBasic((SndID)resNodeData->m_rotation.m_x, 0);
            }
        }
        else if (g_GameGlobal->m_resultInfo->m_decisionKind == gmResultInfo::Decision_Failure) {
            this->isEndProcessed = true;
            nw4r::g3d::ResNodeData* resNodeData = this->getGround(0)->m_sceneModels[0]->m_resMdl.GetResNode("End").ptr();
            if (resNodeData->m_rotation.m_y > 0) {
                this->playSeBasic((SndID)resNodeData->m_rotation.m_y, 0);
            }
        }
    }

    // Do tour stuff
    if (isTourInitialized && _tourStates.size() > 0)
    {
        TourState* currentState = _tourStates[_tour.currentState];
        if (_tour.currentFrame >= currentState->frames && (currentState->enemyTransitionBlock == false || _spawnedEnemyTypes.size() <= 0))
        {
            // Get next state, avoiding repeats
            Vector<int> validStates;
            TourState* targetState;
            // Get checkpoint options
            for(int i = 0; i < currentState->destinations->size(); i++)
            {
                TourState* selectedState = _tourStates[currentState->destinations->get(i)];
                // If the tour state IS a checkpoint, compare directly to it
                if (selectedState->checkpointFlag == 1)
                {
                    targetState = selectedState;
                }
                // If the tour is a transition to a target state, compare against the target state
                else if (selectedState->checkpointFlag == 0)
                {
                    targetState = _tourStates[selectedState->targetState];
                }
                // If the target state has not already been hit, it's a valid option
                if (targetState != NULL && !targetState->hasBeenHit && targetState->checkpointFlag != 2 && (_lastCheckpoint == NULL || targetState->index != _lastCheckpoint->index))
                {
                    validStates.push(i);
                }
            }
            // If no checkpoint options were found, get a state that wasn't previously used instead
            if (validStates.size() < 1)
            {
                for(int i = 0; i < currentState->destinations->size(); i++)
                {
                    TourState* selectedState = _tourStates[currentState->destinations->get(i)];
                    // If the tour state IS a checkpoint, compare directly to it
                    if (selectedState->checkpointFlag == 1)
                    {
                        targetState = selectedState;
                    }
                    // If the tour is a transition to a target state, compare against the target state
                    else if (selectedState->checkpointFlag == 0)
                    {
                        targetState = _tourStates[selectedState->targetState];
                    }
                    // If the target state is not the last one we came from, it's a valid option
                    if (targetState != NULL && targetState->checkpointFlag != 2 && (_lastCheckpoint == NULL || targetState->index != _lastCheckpoint->index))
                    {
                        validStates.push(i);
                    }
                }
            }
            // If no valid states were found (all have been hit or only one option), just add them all
            if (validStates.size() < 1)
            {
                for(int i = 0; i < currentState->destinations->size(); i++)
                {
                    validStates.push(i);
                }
            }
            // Get new state
            int randIndex = randi(validStates.size()); // Randomly select from the valid indexes
            int destIndex = validStates[randIndex]; // Get the actual destination index
            TourState* newState = _tourStates[currentState->destinations->get(destIndex)]; // Get the state
            // Update objects in new state to use new animations
            for (int i = 0; i < newState->stateObjects->size(); i++)
            {
                grTourObject* tourObject = _tourObjects[newState->stateObjects->get(i)->objectIndex];
                if (tourObject != NULL)
                {
                    tourObject->setMotion(newState->stateObjects->get(i)->animationIndex);
                    tourObject->setMotionRatio(newState->stateObjects->get(i)->animSpeed);
                    _tour.currentFrame = 0;
                    _tour.currentState = currentState->destinations->get(destIndex);
                }
            }
            // Mark previous state as last checkpoint if it was a checkpoint
            if (currentState->checkpointFlag == 1)
            {
                _lastCheckpoint = currentState;
            }
            // Mark new state as hit
            if (newState->checkpointFlag == 1)
            {
                newState->hasBeenHit = true;
            }
            // If all states have been hit, reset the tour so we can hit any of them again (except new current)
            int hitStates = 0;
            for (int i = 0; i < _tourStates.size(); i++)
            {
                if (_tourStates[i]->hasBeenHit)
                {
                    hitStates++;
                }
            }
            if (hitStates >= _checkpointCount)
            {
                for (int i = 0; i < _tourStates.size(); i++)
                {
                    if (_tourStates[i] != newState)
                    {
                        _tourStates[i]->hasBeenHit = false;
                    }
                }
            }
        }
        else
        {
            _tour.currentFrame += deltaFrame;
        }
    }

    // Drop coins on respawn
    if (stageData->useSlipspaceRules)
    {
        // If coin mode, drop coins
        if (_gameMode == Game_Rule_Coin)
        {
            for (int i = 0; i < g_ftManager->getEntryCount(); i++)
            {
                int entryId = g_ftManager->getEntryIdFromIndex(i);
                ftEntry* entry = g_ftManager->m_entryManager->getEntity(entryId);
                Fighter* fighter = g_ftManager->getFighter(entryId, -1);
                if (fighter == NULL)
                {
                    continue;
                }
                if (fighter->m_moduleAccesser == NULL)
                {
                    continue;
                }
                soWorkManageModule& work = fighter->m_moduleAccesser->getWorkManageModule();
                // We'll only spawn coins if they are halfway through rebirth animation, like dragoon pieces
                int elapsedRebirthFrames = work.getInt(0x20000000);
                int rebirthFrameDuration = work.getInt(0x20000001);
                if (fighter->m_moduleAccesser->getStatusModule().getStatusKind() == Fighter::Status::Rebirth && playerCoinsQueued[entry->m_playerNo] > 0 && rebirthFrameDuration > 0 && elapsedRebirthFrames > rebirthFrameDuration / 2)
                {
                    itManager* itemManager = itManager::getInstance();
                    Vec3f pos = g_ftManager->getFighterCenterPos(entryId, -1);
                    Vec2f vel = Vec2f(0,1);
                    // Drop coins that were queued on death
                    itemManager->createMoney((char*)fighter->m_taskId, &pos, &vel, playerCoinsQueued[entry->m_playerNo], 1, 0);
                    // Clear queue
                    playerCoinsQueued[entry->m_playerNo] = 0;
                }
            }
        }
    }

    // OSReport("Resource memory %d \n", gfHeapManager::getMaxFreeSize(Heaps::StageResource));
    // OSReport("ItemExtra memory %d \n", gfHeapManager::getMaxFreeSize(Heaps::ItemExtraResource));

    // Debug code to display unloaded enemy soundbanks
    if (isEnemiesInitialized && stageData->soundbankDebug == true)
    {
        for (int i = 0; i < _enemyTypes.size(); i++)
        {
            emInfo* emInfo = emInfo::getInstance();
            u32 groupId = emInfo->getSEId((EnemyKind)_enemyTypes[i]->enemyId);
            bool groupLoaded = g_sndSystem->isSoundGroupLoaded((SndGroupID)groupId);
            if (!groupLoaded)
            {
                OSReport("Soundbank %d for enemy %d not loaded! \n", groupId, _enemyTypes[i]->enemyId);
            }
        }
    }
}
void stSlipspace::createObj()
{
    GameRule gameRule = g_ftManager->m_gameRule;
    // Store selected game mode for later
    _gameMode = gameRule;

    if (g_GameGlobal->m_modeMelee->m_meleeInitData.m_gameMode == Game_Mode_Target) {
        this->patchInstructions();
    }
    
    // TODO: Look into switching UI to stock icon and number left if more than certain amount of targets (check IfCenter createModel functions)

    this->level = 0; // TODO

    testStageParamInit(m_fileData, 0xA);
    testStageDataInit(m_fileData, 0x14, 1);

    gfModuleManager* moduleManager = gfModuleManager::getInstance();
    int size;
    gfModuleHeader* moduleHeader = static_cast<gfModuleHeader*>(m_secondaryFileData->getData(Data_Type_Misc, 301, &size, 0xfffe));
    if (moduleHeader != NULL) {
        moduleManager->loadModuleRequestOnImage("sora_enemy.rel", Heaps::OverlayStage, moduleHeader, &size);
        // Set up overrides
        int nodeSize;
        _enemyOverride = static_cast<EnemyOverride*>(this->m_fileData->getData(Data_Type_Misc, 30000, &nodeSize, 0xfffe));
        if (_enemyOverride != NULL)
        {
            // TODO: Fix issues with Bombed bombs breaking when override is set up, then we can actually restore this code
            // g_EnemyOverride = *enemyOverride;
            // // TODO: primid face index seems to get decremented by 1, so we are doing this since it's 0 in the file. Should remove after either changing it to -1 in the file or if sora_enemy behavior is changed
            // g_EnemyOverride.m_faceIndexPrimid = 1;
            // g_EnemyOverride.m_faceIndexPrimidSword = 1;
            // g_EnemyOverride.m_faceIndexPrimidBoom = 1;
            // g_EnemyOverride.m_faceIndexPrimidBig = 1;
            // g_EnemyOverride.m_faceIndexPrimidFire = 1;
            // g_EnemyOverride.m_faceIndexPrimidMetal = 1;
            // g_EnemyOverride.m_faceIndexPrimidScope = 1;
        }

        emManager::create(0x1e,0x14,0);
        //gfHeapManager::dumpList();
        emWeaponManager::create();
        emWeaponManager* weaponManager = emWeaponManager::getInstance();
        g_stEnemyIdManager->create();
        weaponManager->clean();
        // weaponManager->m_list1.m_last = NULL;
        // weaponManager->m_list1.m_first = NULL;
        // weaponManager->m_list1.m_length = 0;
        // weaponManager->m_list2.m_last = NULL;
        // weaponManager->m_list2.m_first = NULL;
        // weaponManager->m_list2.m_length = 0;
        weaponManager->m_numStageObjects = NUM_WEAPON_STAGE_OBJECTS
        weaponManager->m_stageObjects = new (Heaps::StageInstance) wnemSimple[weaponManager->m_numStageObjects];
        for (int i = 0; i < weaponManager->m_numStageObjects; i++) {
            weaponManager->m_list1.addTail(&weaponManager->m_stageObjects[i]);
        }
        weaponManager->m_32 = false;

        emManager *enemyManager = emManager::getInstance();
        for (u32 i = 0; i < NUM_ENEMY_TYPES; i++) {
            gfArchive* brres;
            gfArchive* param;
            gfArchive* enmCommon;
            gfArchive* primFaceBrres;
            this->getEnemyPac(&brres, &param, &enmCommon, &primFaceBrres, (EnemyKind)i);
            if (brres != NULL) {
                int result = enemyManager->preloadArchive(param, brres, enmCommon, primFaceBrres, (EnemyKind) i, true, Heaps::StageResource);
            }
        }

    }

    this->createObjAshiba(0, 2);

    initCameraParam();
    nw4r::g3d::ResFile posData(m_fileData->getData(Data_Type_Model, 0x64, 0xfffe));
    if (posData.ptr() == NULL)
    {
        // if no stgPos model in pac, use defaults
        createStagePositions();
    }
    else
    {
        createStagePositions(&posData);
    }
    createWind2ndOnly();
    loadStageAttrParam(m_fileData, 50);
    nw4r::g3d::ResFileData* scnData = static_cast<nw4r::g3d::ResFileData*>(m_fileData->getData(Data_Type_Scene, 0, 0xfffe));
    registScnAnim(scnData, 0);
    initPosPokeTrainer(1, 0);
    Vec3f vector = Vec3f(0,0,0);
    createObjPokeTrainer(m_fileData, 0x65, "PokeTrainer00", this->m_pokeTrainerPos, &vector);
    this->pokeTrainerGround = static_cast<grPokeTrainer*>(this->getGround(this->getGroundNum() - 1));

    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(this->m_stageData);
    this->setStageAttackData(&stageData->damageFloors[0], 0);
    this->setStageAttackData(&stageData->damageFloors[1], 1);
    this->setStageAttackData(&stageData->damageFloors[2], 2);

    // If coin, switch to time, so that players don't drop coins
    if (stageData->useSlipspaceRules)
    {
        if (_gameMode == Game_Rule_Coin) {
            g_ftManager->m_gameRule = Game_Rule_Time;
        }
        // Example snippet to force coin mode result screen instead of time result screen
        // else if (_gameMode == Game_Rule_Time) {
        //     g_GameGlobal->m_modeMelee->m_meleeInitData.m_gameRule = Game_Rule_Coin;
        //     g_GameGlobal->m_resultInfo->m_gameRule = Game_Rule_Coin;
        // }
    }

    // Set up max spawns
    switch (g_GameGlobal->m_modeMelee->m_meleeInitData.m_numPlayers)
    {
        case 1:
            _maxSpawns = stageData->p1maxSpawns;
            break;
        case 2:
            _maxSpawns = stageData->p2maxSpawns;
            break;
        case 3:
            _maxSpawns = stageData->p3maxSpawns;
            break;
        case 4:
            _maxSpawns = stageData->p4maxSpawns;
            break;
    }

    if (g_GameGlobal->m_modeMelee->m_meleeInitData.m_gameMode == Game_Mode_Target) {
        this->applySeed();
    }
}
void stSlipspace::createItemPac(u32 index) {
    int nodeSize;
    void* data = m_fileData->getData(Data_Type_Misc, 10001 + index, &nodeSize, 0xfffe);
    if (data != NULL) {
        gfArchive* archive = new(Heaps::StageInstance) gfArchive();
        archive->setFileImage(data, nodeSize, Heaps::StageResource);
        this->itemPacs[index] = archive;
    }
}

void stSlipspace::createEnemyPac(u32 index) {
    int nodeSize;
    void* data = m_secondaryFileData->getData(Data_Type_Misc, index, &nodeSize, 0xfffe);
    if (data != NULL) {
        gfArchive* archive = new(Heaps::StageInstance) gfArchive();
        archive->setFileImage(data, nodeSize, Heaps::StageResource);
        EnemyPac* enemyPac = new (Heaps::StageInstance) EnemyPac();
        enemyPac->enemyPacId = index;
        enemyPac->enemyPac = archive;
        _enemyPacs.push(enemyPac);
    }
}

void stSlipspace::getItemPac(gfArchive** brres, gfArchive** param, itKind itemID, int variantID, gfArchive** commonParam, itCustomizerInterface** customizer) {
    Ground* ground = this->getGround(0);
    u32 itemsIndex = ground->getNodeIndex(0, "Items");
    u32 endIndex = ground->getNodeIndex(0, "Enemies");
    for (int i = itemsIndex + 1; i < endIndex; i++) {
        nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
        if (itemID == resNodeData->m_scale.m_x && variantID == resNodeData->m_scale.m_y) {
            int index = resNodeData->m_rotation.m_x - 1;
            if (index >= 0) {
                if (this->itemPacs[index] == NULL) {
                    this->createItemPac(index);
                }
                *brres = this->itemPacs[index];
            }
            index = resNodeData->m_rotation.m_y - 1;
            if (index >= 0) {
                if (this->itemPacs[index] == NULL) {
                    this->createItemPac(index);
                }
                *param = this->itemPacs[index];
            }
            index = resNodeData->m_rotation.m_z - 1;
            if (index >= 0) {
                if (this->itemPacs[index] == NULL) {
                    this->createItemPac(index);
                }
                *commonParam = this->itemPacs[index];
            }
            return;
        }
    }
}

gfArchive* stSlipspace::getEnemyArchive(int index)
{
    for(int i = 0; i < _enemyPacs.size(); i++)
    {
        if (_enemyPacs[i]->enemyPacId == index)
        {
            return _enemyPacs[i]->enemyPac;
        }
    }
    return NULL;
}

void stSlipspace::getEnemyPac(gfArchive **brres, gfArchive **param, gfArchive **enmCommon, gfArchive **primFaceBrres, EnemyKind enemyID) {
    int fileIndex = enemyID * 2;
    int nodeSize;
    *primFaceBrres = NULL;

    if (this->getEnemyArchive(fileIndex + 1) == NULL) {
        this->createEnemyPac(fileIndex + 1);
    }
    *brres = this->getEnemyArchive(fileIndex + 1);

    if (this->getEnemyArchive(fileIndex) == NULL) {
        this->createEnemyPac(fileIndex);
    }
    *param = getEnemyArchive(fileIndex);

    if (this->enemyCommonPac == NULL) {
        void* enmCommonData = this->m_secondaryFileData->getData(Data_Type_Misc, 300, &nodeSize, (u32)0xfffe);
        *enmCommon = new (Heaps::StageInstance) gfArchive();
        (*enmCommon)->setFileImage(enmCommonData, nodeSize, Heaps::StageResource);
        this->enemyCommonPac = *enmCommon;
    }
    else {
        *enmCommon = this->enemyCommonPac;
    }

    if (*brres != NULL && (enemyID == Enemy_Prim || enemyID == Enemy_Prim_Metal || enemyID == Enemy_Prim_Big || enemyID == Enemy_Prim_Boomerang || enemyID == Enemy_Prim_SuperScope || enemyID == Enemy_Prim_Sword)) {
        if (this->primFacePac == NULL) {
            void* primFaceData = this->m_secondaryFileData->getData(Data_Type_Misc, 200 + randi(NUM_PRIM_FACES), &nodeSize, (u32)0xfffe);
            if (primFaceData == NULL) {
                primFaceData = this->m_secondaryFileData->getData(Data_Type_Misc, 200, &nodeSize, (u32)0xfffe);
            }
            *primFaceBrres = new (Heaps::StageInstance) gfArchive();
            (*primFaceBrres)->setFileImage(primFaceData, nodeSize, Heaps::StageResource);
            this->primFacePac = *primFaceBrres;
        }
        else {
            *primFaceBrres = this->primFacePac;
        }
    }
}

void stSlipspace::notifyEventInfoGo() {
    // Dynamic blast zones
    this->cameraStopped = false;
    this->gameIsStarting = false;
    if (g_GameGlobal->m_modeMelee->m_meleeInitData.m_gameMode == Game_Mode_Target) {
    }
}

void stSlipspace::notifyEventInfoReady()
{
    // Dynamic blast zones
    this->cameraStopped = true;
    this->gameIsStarting = true;
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(m_stageData);
}


// TODO: Potential effects: targets explode, beat block, reverse control, zoom in on player/other camera stuff like quake, warp back to spawn after every target, swap fighter every target, randomizer (could be switching the position of every object or could be randomly placing targets), switch targets with board platforms, Helirin, infinite jumps/single jump, targets grant jumps, rotate entire stage, pinball (have to hit with soccer ball/custom bouncy item), endless/get (versus between players -> increment coin score), random effect
// TODO: Signify cheat tag somehow (maybe with colour?)

// TODO: Setup alt itmparam with no bounce limit?

void stSlipspace::applySeed() {
    for (int i = 0; i < g_GameGlobal->m_modeMelee->m_meleeInitData.m_numPlayers; i++) {
        wchar_t *name = g_GameGlobal->m_modeMelee->m_playersInitData[i].m_name;
        if (name[0] == 0xFF1A) {
            srandi(((name[1] & 0xFF) << 24) + ((name[2] & 0xFF) << 16) + ((name[3] & 0xFF) << 8) + ((name[4] & 0xFF)));
        }
    }
}

void stSlipspace::clearHeap() {
    for (u32 i = 0; i < NUM_ITEM_PACS; i++) {
        if (this->itemPacs[i] != NULL) {
            delete this->itemPacs[i];
        }
    }

    // Clear enemy soundbanks from frameheap
    // TODO: This can go away if we can dynamically unload enemy soundbanks
    for (int i = 0; i < _enemyTypes.size(); i++)
    {
        if (_enemyTypes[i]->soundbankHeapLevel > -1)
        {
            g_sndSystem->freeGroup(_enemyTypes[i]->soundbankHeapLevel, 1);
        }
    }

    for (int i = 0; i < _spawnerGroups.size(); i++)
    {
        if (_spawnerGroups[i] != NULL)
        {
            delete _spawnerGroups[i];
            _spawnerGroups[i] = NULL;
        }
    }
    _spawnerGroups.~Vector<SpawnerGroup*>();

    for (int i = 0; i < _spawnedEnemyTypes.size(); i++)
    {
        if (_spawnedEnemyTypes[i] != NULL)
        {
            delete _spawnedEnemyTypes[i];
            _spawnedEnemyTypes[i] = NULL;
        }
    }
    _spawnedEnemyTypes.~Vector<SlipspaceEnemy*>();

    for (int i = 0; i < _enemyTypes.size(); i++)
    {
        if (_enemyTypes[i] != NULL)
        {
            delete _enemyTypes[i];
            _enemyTypes[i] = NULL;
        }
    }
    _enemyTypes.~Vector<EnemyType*>();

    for (int i = 0; i < _enemyGroups.size(); i++)
    {
        if (_enemyGroups[i] != NULL)
        {
            if (_enemyGroups[i]->enemies != NULL)
            {
                for (int j = 0; j < _enemyGroups[i]->enemies->size(); j++)
                {
                    delete _enemyGroups[i]->enemies->get(j);
                }
                delete _enemyGroups[i]->enemies;
                _enemyGroups[i]->enemies = NULL;
            }
            delete _enemyGroups[i];
            _enemyGroups[i] = NULL;
        }
    }
    _enemyGroups.~Vector<EnemyGroup*>();

    for (int i = 0; i < _enemyItems.size(); i++)
    {
        if (_enemyItems[i] != NULL)
        {
            delete _enemyItems[i];
            _enemyItems[i] = NULL;
        }
    }
    _enemyItems.~Vector<EnemyItem*>();

    for (int i = 0; i < _spawners.size(); i++)
    {
        if (_spawners[i]->listedEnemies != NULL)
        {
            delete _spawners[i]->listedEnemies;
            _spawners[i]->listedEnemies = NULL;
        }
        if (_spawners[i] != NULL)
        {
            delete _spawners[i];
            _spawners[i] = NULL;
        }
    }
    _spawners.~Vector<EnemySpawner*>();

    for (int i = 0; i < _respawnPoints.size(); i++)
    {
        if (_respawnPoints[i] != NULL)
        {
            delete _respawnPoints[i];
            _respawnPoints[i] = NULL;
        }
    }
    _respawnPoints.~Vector<RespawnPoint*>();

    for (int i = 0; i < _tourStates.size(); i++)
    {
        if (_tourStates[i]->stateObjects != NULL)
        {
            for (int j = 0; j < _tourStates[i]->stateObjects->size(); j++)
            {
                delete _tourStates[i]->stateObjects->get(j);
            }
            delete _tourStates[i]->stateObjects;
            _tourStates[i]->stateObjects = NULL;
        }
        if (_tourStates[i]->destinations != NULL)
        {
            delete _tourStates[i]->destinations;
            _tourStates[i]->destinations = NULL;
        }
        if (_tourStates[i]->stateEnemies != NULL)
        {
            for (int j = 0; j < _tourStates[i]->stateEnemies->size(); j++)
            {
                delete _tourStates[i]->stateEnemies->get(j);
            }
            delete _tourStates[i]->stateEnemies;
            _tourStates[i]->stateEnemies = NULL;
        }
        if (_tourStates[i] != NULL)
        {
            delete _tourStates[i];
            _tourStates[i] = NULL;
        }
    }
    _tourStates.~Vector<TourState*>();

    for (int i = 0; i < _tourObjects.size(); i++)
    {
        if (_tourObjects[i] != NULL)
        {
            // delete _tourObjects[i];
            _tourObjects[i] = NULL;
        }
    }
    _tourObjects.~Vector<grTourObject*>();

    _spawnQueue.~Vector<u32>();

    this->isVectorsCleared = true;

    if (g_stEnemyIdManager != NULL)
    {
        stEnemyIdManager::remove();
    }

   if (gfModuleManager::getInstance()->isLoaded("sora_enemy.rel")) {
       
       emManager* enemyManager = emManager::getInstance();
       if (enemyManager != NULL) {
           enemyManager->removeEnemyAll();
       }
       emWeaponManager* weaponManager = emWeaponManager::getInstance();
       if (weaponManager != NULL) {
           weaponManager->reset();
           weaponManager->m_32 = true;
           emWeaponManager::remove();
       }
       if (enemyManager != NULL) {
           enemyManager->removeArchiveAll();
           emManager::remove();
       }
   }

   for (int i = 0; i < _enemyPacs.size(); i++)
   {
        if (_enemyPacs[i] != NULL)
        {
            if (_enemyPacs[i]->enemyPac != NULL)
            {
                delete _enemyPacs[i]->enemyPac;
                _enemyPacs[i]->enemyPac = NULL;
            }
            delete _enemyPacs[i];
            _enemyPacs[i] = NULL;
        }
   }
   _enemyPacs.~Vector<EnemyPac*>();

    if (this->enemyCommonPac != NULL) {
        delete this->enemyCommonPac;
        this->enemyCommonPac = NULL;
    }
    if (this->primFacePac != NULL) {
        delete this->primFacePac;
        this->primFacePac = NULL;
    }

    for (int i = 0; i < _loadedEnemyModules.size(); i++)
    {
        unloadEnemyModule(_loadedEnemyModules[i]->enemyModule);
        delete _loadedEnemyModules[i];
        _loadedEnemyModules[i] = NULL;
    }
    _loadedEnemyModules.~Vector<EnemyModule*>();

    gfModuleManager::getInstance()->destroy("sora_enemy.rel");

    g_gfSceneRoot->m_transformFlag.m_reverseLr = false;
}

void stSlipspace::patchInstructions() {

}

void stSlipspace::createObjAshiba(int mdlIndex, int collIndex) {
    grFinal* ground = grFinal::create(mdlIndex, "", "grTargetSmashAshiba");
    if (ground != NULL)
    {
        addGround(ground);
        ground->startup(m_fileData, 0, gfSceneRoot::Layer_Ground);
        ground->setStageData(m_stageData);
        createCollision(m_fileData, collIndex, ground);
        u32 targetsIndex = ground->getNodeIndex(0, "Targets");
        u32 disksIndex = ground->getNodeIndex(0, "Disks");
        u32 platformsIndex = ground->getNodeIndex(0, "Platforms");
        u32 slidersIndex = ground->getNodeIndex(0, "Sliders");
        u32 springsIndex = ground->getNodeIndex(0, "Springs");
        u32 cannonsIndex = ground->getNodeIndex(0, "Cannons");
        u32 laddersIndex = ground->getNodeIndex(0, "Ladders");
        u32 catapultsIndex = ground->getNodeIndex(0, "Catapults");
        u32 warpsIndex = ground->getNodeIndex(0, "Warps");
        u32 toxinsIndex = ground->getNodeIndex(0, "Toxins");
        u32 conveyorsIndex = ground->getNodeIndex(0, "Conveyors");
        u32 watersIndex = ground->getNodeIndex(0, "Waters");
        u32 windsIndex = ground->getNodeIndex(0, "Winds");
        u32 itemsIndex = ground->getNodeIndex(0, "Items");
        u32 tourObjectIndex = ground->getNodeIndex(0, "TourObjects");
        u32 tourStatesIndex = ground->getNodeIndex(0, "TourStates");
        u32 endIndex = ground->getNodeIndex(0, "End");

        grArea* ground = static_cast<grArea*>(this->getGround(0));
        for (int i = tourObjectIndex + 1; i < tourStatesIndex; i++)
        {
            nw4r::g3d::ResNode resNode = ground->m_sceneModels[0]->m_resMdl.GetResNode(i);
            char* nodeName = ground->getNodeName(resNode);
            nw4r::g3d::ResNodeData* resNodeData = resNode.ptr();
            grTourObject* tourObject = createObjTourObject(resNodeData->m_rotation.m_x, resNodeData->m_rotation.m_y);
            _tourObjects.push(tourObject);
        }
        
        bool inStateObjects = false;
        bool inDestinations = false;
        bool inStateEnemies = false;
        for (int i = tourStatesIndex + 1; i < endIndex; i++)
        {
            nw4r::g3d::ResNode resNode = ground->m_sceneModels[0]->m_resMdl.GetResNode(i);
            char* nodeName = ground->getNodeName(resNode);
            nw4r::g3d::ResNodeData* resNodeData = resNode.ptr();

            // Check if we are looking at state objects
            if (strncmp(nodeName, "StateObjectsEnd", strlen("StateObjectsEnd")) == 0)
            {
                inStateObjects = false;
            }
            else if (strncmp(nodeName, "StateObjects", strlen("StateObjects")) == 0)
            {
                inStateObjects = true;
            }
            // Check if we are looking at destinations
            else if (strncmp(nodeName, "DestinationsEnd", strlen("DestinationsEnd")) == 0)
            {
                inDestinations = false;
            }
            else if (strncmp(nodeName, "Destinations", strlen("Destinations")) == 0)
            {
                inDestinations = true;
            }
            // Check if we are looking at StateEnemies
            else if (strncmp(nodeName, "StateEnemiesEnd", strlen("StateEnemiesEnd")) == 0)
            {
                inStateEnemies = false;
            }
            else if (strncmp(nodeName, "StateEnemies", strlen("StateEnemies")) == 0)
            {
                inStateEnemies = true;
            }
            // If we aren't in state objects or destinations, it's a state
            else if (!inStateObjects && !inDestinations && !inStateEnemies)
            {
                TourState* tourState = new (Heaps::StageInstance) TourState();
                tourState->frames = resNodeData->m_rotation.m_x;
                tourState->stateObjects = new (Heaps::StageInstance) Vector<StateObject*>(Heaps::StageInstance);
                tourState->destinations = new (Heaps::StageInstance) Vector<int>(Heaps::StageInstance);
                tourState->stateEnemies = new (Heaps::StageInstance) Vector<StateEnemy*>(Heaps::StageInstance);
                tourState->targetState = resNodeData->m_rotation.m_y;
                tourState->checkpointFlag = resNodeData->m_rotation.m_z;
                tourState->hasBeenHit = false;
                tourState->enemyTransitionBlock = resNodeData->m_translation.m_x;
                if (tourState->checkpointFlag == 1)
                {
                    tourState->index = _checkpointCount;
                    _checkpointCount++;
                }
                else
                {
                    tourState->index = -1;
                }
                _tourStates.push(tourState);
            }
            // Add state objects
            else if (inStateObjects)
            {
                StateObject* stateObject = new (Heaps::StageInstance) StateObject();
                stateObject->objectIndex = resNodeData->m_rotation.m_x;
                stateObject->animationIndex = resNodeData->m_rotation.m_y;
                stateObject->animSpeed = resNodeData->m_scale.m_x;
                _tourStates[_tourStates.size() - 1]->stateObjects->push(stateObject);
            }
            // Add destinations
            else if (inDestinations)
            {
                int destIndex = resNodeData->m_rotation.m_x;
                _tourStates[_tourStates.size() - 1]->destinations->push(destIndex);
            }
            // Add state enemies
            else if (inStateEnemies)
            {
                StateEnemy* stateEnemy = new (Heaps::StageInstance) StateEnemy();
                stateEnemy->enemyIndex = resNodeData->m_scale.m_x;
                int enemyFlags = static_cast<int>(resNodeData->m_rotation.m_x);
                stateEnemy->blacklisted = (enemyFlags & (1 << 0)) != 0;
                stateEnemy->queueBlacklisted = (enemyFlags & (1 << 1)) != 0;
                stateEnemy->frequency = resNodeData->m_rotation.m_z;
                _tourStates[_tourStates.size() - 1]->stateEnemies->push(stateEnemy);
            }
        }

        // TODO: Optional targets (can select max targets in STDT)
        for (int i = targetsIndex + 1; i < disksIndex; i++) {
            this->targetsLeft++;
            nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            this->createObjTarget(resNodeData->m_rotation.m_x, resNodeData->m_translation.xy(), &resNodeData->m_scale,
                                  resNodeData->m_translation.m_z, resNodeData->m_rotation.m_z, resNodeData->m_rotation.m_y);
        }
        for (int i = disksIndex + 1; i < platformsIndex; i++) {
            this->targetsLeft++;
            nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            this->createObjDisk(resNodeData->m_rotation.m_x, resNodeData->m_translation.xy(),
                                resNodeData->m_rotation.m_z, resNodeData->m_scale.m_x, resNodeData->m_scale.m_y,
                                resNodeData->m_translation.m_z, resNodeData->m_rotation.m_y, resNodeData->m_scale.m_z);
        }
        for (int i = platformsIndex + 1; i < slidersIndex; i++) {
            nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();

            switch (int(resNodeData->m_scale.m_z)) {
                case 2:
                    this->createObjBreak(resNodeData->m_rotation.m_x, resNodeData->m_translation.xy(),
                                         resNodeData->m_rotation.m_z, resNodeData->m_translation.m_z,
                                         resNodeData->m_rotation.m_y, resNodeData->m_scale.m_x,
                                         resNodeData->m_scale.m_y);
                    break;
                case 3:
                    this->createObjLand(resNodeData->m_rotation.m_x, resNodeData->m_translation.xy(),
                                        resNodeData->m_rotation.m_z, resNodeData->m_translation.m_z,
                                        resNodeData->m_rotation.m_y, resNodeData->m_scale.m_x,
                                        resNodeData->m_scale.m_y);
                    break;
                default:
                    if (resNodeData->m_scale.m_z < 0) {
                        this->createObjElevator(resNodeData->m_rotation.m_x, resNodeData->m_translation.xy(),
                                                resNodeData->m_scale.xy(), resNodeData->m_rotation.m_y,
                                                resNodeData->m_rotation.m_z, resNodeData->m_translation.m_z,
                                                -resNodeData->m_scale.m_z);
                    }
                    else {
                        this->createObjPlatform(resNodeData->m_rotation.m_x, resNodeData->m_translation.xy(),
                                                resNodeData->m_rotation.m_z, resNodeData->m_scale.m_x, resNodeData->m_translation.m_z,
                                                resNodeData->m_rotation.m_y);
                    }
                    break;
            }

        }
        for (int i = slidersIndex + 1; i < springsIndex; i++) {
            nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            this->createObjPunchSlider(resNodeData->m_rotation.m_x, resNodeData->m_rotation.m_y, resNodeData->m_translation.m_z,
                                       resNodeData->m_translation.m_x, resNodeData->m_translation.m_y, resNodeData->m_rotation.m_z,
                                       resNodeData->m_scale.m_x, resNodeData->m_scale.m_y, resNodeData->m_scale.m_z);
        }
        for (int i = springsIndex + 1; i < cannonsIndex; i++) {
            nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            this->createObjSpring(resNodeData->m_rotation.m_x, resNodeData->m_rotation.m_y, resNodeData->m_translation.xy(),
                                  resNodeData->m_rotation.m_z, resNodeData->m_scale.xy(), resNodeData->m_scale.m_z,
                                  resNodeData->m_translation.m_z);
        }
        for (int i = cannonsIndex + 1; i < laddersIndex; i++) {
            nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            u32 rotateFlags = resNodeData->m_scale.m_y;
            bool alwaysRotate = rotateFlags & 1;
            bool fullRotate = rotateFlags & 2;
            this->createObjCannon(resNodeData->m_rotation.m_x, resNodeData->m_translation.xy(),
                                  resNodeData->m_rotation.m_z, resNodeData->m_rotation.m_y, resNodeData->m_scale.m_z,
                                  resNodeData->m_translation.m_z, alwaysRotate, fullRotate, resNodeData->m_scale.m_x);
        }
        for (int i = laddersIndex + 1; i < catapultsIndex; i++) {
            nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            this->createObjLadder(resNodeData->m_rotation.m_x, resNodeData->m_translation.xy(), resNodeData->m_translation.m_z,
                                  resNodeData->m_rotation.m_y, resNodeData->m_rotation.m_z);
        }
        for (int i = catapultsIndex + 1; i < warpsIndex; i++) {
            nw4r::g3d::ResNodeData* resNodeData = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            this->createObjCatapult(resNodeData->m_rotation.m_x, resNodeData->m_translation.m_x,
                                    resNodeData->m_translation.m_y, resNodeData->m_translation.m_z, resNodeData->m_scale.m_z,
                                    resNodeData->m_rotation.m_y, resNodeData->m_rotation.m_z);
        }
        for (int i = warpsIndex + 1; i < toxinsIndex; i += 2) {
            nw4r::g3d::ResNodeData* resNodeDataFrom = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            nw4r::g3d::ResNodeData* resNodeDataTo = ground->m_sceneModels[0]->m_resMdl.GetResNode(i + 1).ptr();
            this->createObjWarpZone(resNodeDataFrom->m_rotation.m_x, resNodeDataFrom->m_translation.xy(),
                                    resNodeDataFrom->m_rotation.m_z, resNodeDataFrom->m_scale.m_z,
                                    resNodeDataFrom->m_scale.xy(), resNodeDataFrom->m_translation.m_z,
                                    resNodeDataFrom->m_rotation.m_y,
                                    resNodeDataTo->m_translation.xy(), resNodeDataTo->m_scale.m_z, resNodeDataTo->m_rotation.m_z,
                                    resNodeDataTo->m_rotation.m_x, resNodeDataTo->m_translation.m_z);
        }
        for (int i = toxinsIndex + 1; i < conveyorsIndex; i += 2) {
            nw4r::g3d::ResNodeData* resNodeDataSW = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            nw4r::g3d::ResNodeData* resNodeDataNE = ground->m_sceneModels[0]->m_resMdl.GetResNode(i + 1).ptr();
            this->createTriggerHitPointEffect(resNodeDataSW->m_translation.xy(), resNodeDataNE->m_translation.xy(),
                                              resNodeDataNE->m_scale.m_x, resNodeDataNE->m_scale.m_y,
                                              resNodeDataNE->m_rotation.m_x, resNodeDataNE->m_rotation.m_z, &resNodeDataSW->m_scale,
                                              resNodeDataNE->m_translation.m_z, resNodeDataNE->m_rotation.m_y);
        }

        for (int i = conveyorsIndex + 1; i < watersIndex; i += 2) {
            nw4r::g3d::ResNodeData* resNodeDataSW = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            nw4r::g3d::ResNodeData* resNodeDataNE = ground->m_sceneModels[0]->m_resMdl.GetResNode(i + 1).ptr();
            this->createTriggerConveyor(resNodeDataSW->m_translation.xy(), resNodeDataNE->m_translation.xy(),
                                        resNodeDataNE->m_scale.m_x, resNodeDataNE->m_scale.m_y,
                                        resNodeDataNE->m_rotation.m_x, resNodeDataNE->m_rotation.m_z, &resNodeDataSW->m_scale,
                                        resNodeDataNE->m_translation.m_z, resNodeDataNE->m_rotation.m_y);
        }
        for (int i = watersIndex + 1; i < windsIndex; i += 2) {
            nw4r::g3d::ResNodeData* resNodeDataSW = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            nw4r::g3d::ResNodeData* resNodeDataNE = ground->m_sceneModels[0]->m_resMdl.GetResNode(i + 1).ptr();
            this->createTriggerWater(resNodeDataSW->m_translation.xy(), resNodeDataNE->m_translation.xy(),
                                     resNodeDataNE->m_scale.m_x, resNodeDataNE->m_scale.m_y,
                                     resNodeDataNE->m_rotation.m_x, resNodeDataNE->m_rotation.m_z, &resNodeDataSW->m_scale,
                                     resNodeDataNE->m_translation.m_z, resNodeDataNE->m_rotation.m_y);
        }
        for (int i = windsIndex + 1; i < itemsIndex; i += 2) {
            nw4r::g3d::ResNodeData* resNodeDataSW = ground->m_sceneModels[0]->m_resMdl.GetResNode(i).ptr();
            nw4r::g3d::ResNodeData* resNodeDataNE = ground->m_sceneModels[0]->m_resMdl.GetResNode(i + 1).ptr();
            this->createTriggerWind(resNodeDataSW->m_translation.xy(), resNodeDataNE->m_translation.xy(),
                                    resNodeDataNE->m_scale.m_x, resNodeDataNE->m_scale.m_y,
                                    resNodeDataNE->m_rotation.m_x, resNodeDataNE->m_rotation.m_z, &resNodeDataSW->m_scale,
                                    resNodeDataNE->m_translation.m_z, resNodeDataNE->m_rotation.m_y);
        }

        // Initialize tour state
        _tour.currentFrame = 0;
        _tour.currentState = 0;
        if (_tourStates.size() > 0)
        {
            TourState* currentState = _tourStates[_tour.currentState];
            if (currentState->checkpointFlag == 1)
            {
                _lastCheckpoint = currentState;
                currentState->hasBeenHit = true;
            }
            isTourInitialized = true;
        }
    }
}

void stSlipspace::createObjTarget(int mdlIndex, Vec2f* pos, Vec3f* scale, int motionPathIndex, int effectIndex, int collIndex) {
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(this->m_stageData);
    grTargetSmashTarget* target = grTargetSmashTarget::create(mdlIndex, "", "grTargetSmashTarget");
    if(target != NULL) {
        addGround(target);
        target->setStageData(m_stageData);
        target->setTargetInfo(motionPathIndex, effectIndex, &this->targetsHit, &this->targetsLeft, this->numTargetsHitPerPlayer, &this->totalDamage, 0);
        if (collIndex < 0) {
            target->setupAttack(&stageData->damageFloors[(-collIndex) - 1].m_attackData);
        }
        target->startup(this->m_fileData,0, gfSceneRoot::Layer_Ground);
        target->setPos(pos->m_x, pos->m_y, 0);
        target->setScale(scale);
        if (collIndex > 0) {
            createCollision(m_fileData, collIndex, target);
        }
    }
}

// TODO: Maybe have target setting for item only hits?

void stSlipspace::createObjDisk(int mdlIndex, Vec2f* pos, float rot, float scaleX, float scaleZ, int motionPathIndex, int collIndex, int mode) {
    grTargetSmashDisk* disk = grTargetSmashDisk::create(mdlIndex, "", "grTargetSmashDisk");
    if(disk != NULL){
        addGround(disk);
        disk->setStageData(m_stageData);
        disk->setTargetInfo(motionPathIndex, 0, &this->targetsHit, &this->targetsLeft, this->numTargetsHitPerPlayer, &this->totalDamage, mode);
        disk->startup(this->m_fileData,0, gfSceneRoot::Layer_Ground);
        disk->setPos(pos->m_x, pos->m_y, 0.0);
        disk->setScale(scaleX, 1.0, scaleZ);
        disk->setRot(0.0, 0.0, rot);
        createCollision(m_fileData, collIndex, disk);
    }
}

void stSlipspace::createObjPlatform(int mdlIndex, Vec2f* pos, float rot, float scale, int motionPathIndex, int collIndex) {
    grPlatform* platform = grPlatform::create(mdlIndex, "", "grPlatform");
    if(platform != NULL){
        addGround(platform);
        platform->setStageData(m_stageData);
        grTourObject* tourObject = getTourObject(motionPathIndex);
        if (tourObject != NULL)
        {
            platform->setTourObject(tourObject);
        }
        else
        {
            platform->setMotionPathData(motionPathIndex, rot >= 360);
        }
        platform->startup(this->m_fileData,0,gfSceneRoot::Layer_Ground);
        platform->initializeEntity();
        platform->startEntity();
        platform->setPos(pos->m_x, pos->m_y, 0.0);
        if (scale >= 0) {
            platform->setScale(scale, scale, scale);
        }
        else {
            platform->setScale(-scale, 1.0, 1.0);
        }
        platform->setRot(0.0, 0.0, rot);
        platform->setMotion(0);
        if (collIndex > 0) {
            createCollision(m_fileData, collIndex, platform);
        }
    }
}

grTourObject* stSlipspace::createObjTourObject(int mdlIndex, int collIndex)
{
    grTourObject* tourobject = grTourObject::create(mdlIndex, "", "grTourObject");
    if (tourobject != NULL)
    {
        addGround(tourobject);
        tourobject->setStageData(m_stageData);
        tourobject->startup(this->m_fileData,0,gfSceneRoot::Layer_Ground);
        tourobject->initializeEntity();
        tourobject->startEntity();
        tourobject->setMotion(0);
        if (collIndex > 0) {
            createCollision(m_fileData, collIndex, tourobject);
        }
        if (mdlIndex == 95)
        {
            _stagePositionTourObject = tourobject;
        }
    }
    return tourobject;
}

void stSlipspace::createObjBreak(int mdlIndex, Vec2f* pos, float rot, int motionPathIndex, int collIndex, float maxDamage, float respawnTime) {
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(this->m_stageData);
    grPlatform* platform = grPlatform::create(mdlIndex, "", "grBreak");
    if(platform != NULL){
        addGround(platform);
        platform->setStageData(m_stageData);
        platform->setMotionPathData(motionPathIndex, rot >= 360);
        platform->startup(this->m_fileData,0,gfSceneRoot::Layer_Ground);
        platform->setupHitPoint(maxDamage, respawnTime);
        if (collIndex < 0) {
            platform->setupAttack(&stageData->damageFloors[(-collIndex) - 1].m_attackData);
        }
        platform->initializeEntity();
        platform->startEntity();
        platform->setPos(pos->m_x, pos->m_y, 0.0);
        platform->setRot(0.0, 0.0, rot);
        platform->setMotion(0);
        if (collIndex > 0) {
            createCollision(m_fileData, collIndex, platform);
        }
    }
}

void stSlipspace::createObjLand(int mdlIndex, Vec2f* pos, float rot, int motionPathIndex, int collIndex, float maxLandings, float respawnTime) {
    grPlatform* platform = grPlatform::create(mdlIndex, "", "grPlatform");
    if(platform != NULL){
        addGround(platform);
        platform->setStageData(m_stageData);
        platform->setMotionPathData(motionPathIndex, rot >= 360);
        platform->startup(this->m_fileData,0,gfSceneRoot::Layer_Ground);
        platform->initializeEntity();
        platform->startEntity();
        platform->setupLanding(maxLandings, respawnTime);
        platform->setPos(pos->m_x, pos->m_y, 0.0);
        platform->setRot(0.0, 0.0, rot);
        platform->setMotion(0);
        createCollision(m_fileData, collIndex, platform);
    }
}

void stSlipspace::createObjElevator(int mdlIndex, Vec2f* pos, Vec2f* range, int collIndex, int posIndex, float speed, float deltaSpeed) {
    grAdventureElevator* elevator = grAdventureElevator::create(mdlIndex, "grAdventureElevator");
    if (elevator != NULL)
    {
        addGround(elevator);
        elevator->prepareElevatorData(pos, range, speed, deltaSpeed, posIndex);
        elevator->startup(m_fileData, 0, gfSceneRoot::Layer_Ground);
        createCollision(m_fileData, collIndex, elevator);
    }
}

void stSlipspace::createObjPunchSlider(int mdlIndex, int sliderPathIndex, int motionPathIndex, float unk1, float unk2, float unk3, float unk4, float unk5, float unk6) {
    grPunchSlider* slider = grPunchSlider::create(mdlIndex, "grPunchSlider");
    if (slider != NULL) {
        addGround(slider);
        slider->setStageData(m_stageData);
        slider->prepareSliderData(motionPathIndex, sliderPathIndex, unk1, unk2, unk3, unk4, unk5, unk6);
        slider->startup(m_fileData, 0, gfSceneRoot::Layer_Ground);
    }
}

void stSlipspace::createObjSpring(int mdlIndex, int collIndex, Vec2f* pos, float rot, Vec2f* range, float bounce, int motionPathIndex) {
    grSpring* spring = grSpring::create(mdlIndex, "grSpring");
    if (spring != NULL) {
        addGround(spring);
        Vec2f areaPos = Vec2f(0.0, 0.0);
        grGimmickSpringData springData(
                pos,
                rot,
                bounce,
                mdlIndex,
                &areaPos,
                range);
        spring->setMotionPathData(motionPathIndex, rot >= 360);
        spring->setGimmickData(&springData); // Note: gimmickData will only apply in next function since was allocated on the stack
        spring->startup(this->m_fileData,0,gfSceneRoot::Layer_Ground);
        this->createGimmickCollision(collIndex, spring, this->m_fileData);
    }
}

void stSlipspace::createObjCannon(int mdlIndex, Vec2f* pos, float rot, float rotSpeed, float maxRot, int motionPathIndex, bool alwaysRotate, bool fullRotate, float autoFireFrames) {

    grAdventureBarrelCannon* cannon = grAdventureBarrelCannon::create(mdlIndex, BarrelCannon_Static, "grAdventureBarrelCannon");
    if (cannon != NULL)
    {
        addGround(cannon);
        cannon->setStageData(m_stageData);
        cannon->prepareCannonData(pos, rot, rotSpeed, maxRot, motionPathIndex, alwaysRotate, fullRotate, autoFireFrames);
        cannon->startup(m_fileData, 0, gfSceneRoot::Layer_Ground);
    }
}

void stSlipspace::createObjLadder(int mdlIndex, Vec2f* pos, int motionPathIndex, bool restrictUpExit, bool unk2) {

    grLadder* ladder = grLadder::create(mdlIndex, "grLadder");
    if (ladder != NULL) {
        addGround(ladder);
        Vec2f areaPos = Vec2f(0.0, 0.0);
        Vec2f araeRange = Vec2f(0.0, 0.0);
        grGimmickLadderData ladderData(
                mdlIndex, 0, restrictUpExit, unk2, "",
                &areaPos, &araeRange
                );
        ladder->setMotionPathData(motionPathIndex);
        ladder->startupLadder(this->m_fileData,0,gfSceneRoot::Layer_Ground,&ladderData);
        ladder->setPos(pos->m_x, pos->m_y, 0.0);
    }
}

void stSlipspace::createObjCatapult(int mdlIndex, float vector, float motionRatio, int motionPathIndex, float framesBeforeStartMove, float unk1, float unk2) {
    grCatapult* catapult = grCatapult::create(mdlIndex, "grCatapult");
    if (catapult != NULL) {
        addGround(catapult);
        catapult->prepareCatapultData(vector, motionRatio, motionPathIndex, framesBeforeStartMove, unk1, unk2);
        catapult->startup(m_fileData, 0, gfSceneRoot::Layer_Ground);
    }
}

void stSlipspace::createObjWarpZone(int mdlIndex, Vec2f* pos, float rot, float scale, Vec2f* range, int motionPathIndex, float deactivateFrames, Vec2f* warpDest, u8 warpType, bool isNotAuto, int connectedMdlIndex, int connectedMotionPathIndex) {
    grWarpZone* warpZone = grWarpZone::create(mdlIndex, "grWarpZone");
    if (warpZone != NULL) {
        addGround(warpZone);
        Vec2f areaPos = Vec2f(0.0, 0.0);
        grGimmickWarpData warpData(
                pos, mdlIndex, snd_se_ADVstage_common_FIGHTER_IN, snd_se_invalid,
                &areaPos, range
                );

        warpZone->setStageData(m_stageData);
        warpZone->prepareWarpData(motionPathIndex, deactivateFrames, rot >= 360);
        Vec3f warpDestPos = Vec3f(warpDest->m_x, warpDest->m_y, 0.0);
        warpZone->setWarpAttrData(&warpDestPos, warpType, isNotAuto);
        warpZone->setGimmickData(&warpData); // Note: gimmickData will only apply in next function since was allocated on the stack
        warpZone->startup(m_fileData, 0, gfSceneRoot::Layer_Ground);
        warpZone->setRot(0, 0, rot);
        warpZone->setScale(scale, scale, scale);
        if (connectedMdlIndex > 0) {
            grWarpZone* toWarpZone = grWarpZone::create(connectedMdlIndex, "grWarpZone");
            if (toWarpZone != NULL) {
                warpData.m_pos = *warpDest;
                addGround(toWarpZone);
                toWarpZone->setStageData(m_stageData);
                toWarpZone->prepareWarpData(connectedMotionPathIndex, deactivateFrames, rot >= 360);
                warpDestPos = Vec3f(pos->m_x, pos->m_y, 0.0);
                toWarpZone->setWarpAttrData(&warpDestPos, warpType, isNotAuto);
                toWarpZone->setGimmickData(&warpData); // Note: gimmickData will only apply in next function since was allocated on the stack
                toWarpZone->startup(m_fileData, 0, gfSceneRoot::Layer_Ground);
                toWarpZone->setRot(0, 0, rot);
                toWarpZone->setScale(scale, scale, scale);

                warpZone->setConnectedWarp(toWarpZone);
                toWarpZone->setConnectedWarp(warpZone);
            }
        }
    }
}

void stSlipspace::createTriggerHitPointEffect(Vec2f* posSW, Vec2f* posNE, float damage, short detectionRate, int mdlIndex, float rot, Vec3f* scale, int motionPathIndex, int collIndex) {
    Vec2f pos = Vec2f(0.5*(posSW->m_x + posNE->m_x), 0.5*(posSW->m_y + posNE->m_y));
    Vec2f areaRange = Vec2f(posNE->m_x - posSW->m_x, posNE->m_y - posSW->m_y);

    grGimmickHitPointEffectData hitPointEffectData(
            fabsf(damage),
            damage < 0,
            detectionRate,
            &pos,
            &areaRange
            );

    stTrigger* trigger = g_stTriggerMng->createTrigger(Gimmick::Area_HitPoint_Effect, -1);
    trigger->setHitPointEffectTrigger(&hitPointEffectData);

    if (mdlIndex > 0) {
        grArea* ground = grArea::create(mdlIndex, "", "grAreaHitPointEffect");
        if (ground != NULL) {
            addGround(ground);
            ground->setTrigger(trigger);
            ground->setMotionPathData(motionPathIndex, rot >= 360);
            ground->setStageData(m_stageData);
            ground->startup(this->m_fileData,0,gfSceneRoot::Layer_Ground);
            ground->setPos(pos.m_x, pos.m_y, 0.0);
            ground->setRot(0.0, 0.0, rot);
            ground->setScale(scale);
            if (collIndex > 0) {
                createCollision(m_fileData, collIndex, ground);
            }
        }
    }
}

void stSlipspace::createTriggerConveyor(Vec2f* posSW, Vec2f* posNE, float speed, bool isRightDirection, int mdlIndex, float rot, Vec3f* scale, int motionPathIndex, int collIndex) {
    Vec3f pos = Vec3f(0.5*(posSW->m_x + posNE->m_x), 0.5*(posSW->m_y + posNE->m_y), 0.0);
    Vec2f areaPos = Vec2f(0.0, 0.0);
    Vec2f areaRange = Vec2f(posNE->m_x - posSW->m_x, posNE->m_y - posSW->m_y);

    grGimmickBeltConveyorData beltConveyorAreaData(
            &pos,
            speed,
            isRightDirection,
            &areaPos,
            &areaRange,
            gfArea::Shape_Rectangle
            );

    stTrigger* trigger = g_stTriggerMng->createTrigger(Gimmick::Area_BeltConveyor, -1);
    trigger->setBeltConveyorTrigger(&beltConveyorAreaData);

    if (mdlIndex > 0) {
        grArea* ground = grArea::create(mdlIndex, "", "grAreaBeltConveyor");
        if (ground != NULL) {
            addGround(ground);
            ground->setTrigger(trigger);
            ground->setMotionPathData(motionPathIndex, rot >= 360);
            ground->setStageData(m_stageData);
            ground->startup(this->m_fileData,0,gfSceneRoot::Layer_Ground);
            ground->setPos(pos.m_x, pos.m_y, 0.0);
            ground->setRot(0.0, 0.0, rot);
            ground->setScale(scale);
            if (collIndex > 0) {
                createCollision(m_fileData, collIndex, ground);
            }
        }
    }
}

void stSlipspace::createTriggerWater(Vec2f* posSW, Vec2f* posNE, float speed, bool canDrown, int mdlIndex, float rot, Vec3f* scale, int motionPathIndex, int collIndex) {
    Vec2f pos = Vec2f(0.5*(posSW->m_x + posNE->m_x), 0.5*(posSW->m_y + posNE->m_y));
    Vec2f areaRange = Vec2f(posNE->m_x - posSW->m_x, posNE->m_y - posSW->m_y);

    grGimmickWaterData waterAreaData(
            posNE->m_y,
            canDrown,
            speed,
            &pos,
            &areaRange
            );

    stTrigger* trigger = g_stTriggerMng->createTrigger(Gimmick::Area_Water, -1);
    trigger->setWaterTrigger(&waterAreaData);

    if (mdlIndex > 0) {
        grArea* ground = grArea::create(mdlIndex, "", "grAreaWater");
        if (ground != NULL) {
            addGround(ground);
            ground->setTrigger(trigger);
            ground->setMotionPathData(motionPathIndex, rot >= 360);
            ground->setStageData(m_stageData);
            ground->startup(this->m_fileData,0,gfSceneRoot::Layer_Ground);
            ground->setPos(pos.m_x, pos.m_y, 0.0);
            ground->setRot(0.0, 0.0, rot);
            ground->setScale(scale);
            if (collIndex > 0) {
                createCollision(m_fileData, collIndex, ground);
            }
        }
    }
}

void stSlipspace::createTriggerWind(Vec2f* posSW, Vec2f* posNE, float strength, float angle, int mdlIndex, float rot, Vec3f* scale, int motionPathIndex, int collIndex) {
    Vec3f pos = Vec3f(0.5*(posSW->m_x + posNE->m_x), 0.5*(posSW->m_y + posNE->m_y), 0.0);
    Vec2f areaPos = Vec2f(0.0, 0.0);
    Vec2f areaRange = Vec2f(posNE->m_x - posSW->m_x, posNE->m_y - posSW->m_y);

    grGimmickWindData windAreaData(
                &pos,
                strength,
                angle,
                &areaPos,
                &areaRange
                );
    stTrigger* trigger = g_stTriggerMng->createTrigger(Gimmick::Area_Wind, -1);
    trigger->setWindTrigger(&windAreaData);

    if (mdlIndex > 0) {
        grArea* ground = grArea::create(mdlIndex, "", "grAreaWind");
        if (ground != NULL) {
            addGround(ground);
            ground->setTrigger(trigger);
            ground->setMotionPathData(motionPathIndex, rot >= 360);
            ground->setStageData(m_stageData);
            ground->startup(this->m_fileData,0,gfSceneRoot::Layer_Ground);
            ground->setPos(pos.m_x, pos.m_y, 0.0);
            ground->setRot(0.0, 0.0, rot);
            ground->setScale(scale);
            if (collIndex > 0) {
                createCollision(m_fileData, collIndex, ground);
            }
        }
    }
}

void stSlipspace::putItem(int itemID, u32 variantID, int startStatus, Vec2f* pos, int motionPathIndex) {
    itManager *itemManager = itManager::getInstance();
    BaseItem *item = itemManager->createItem((itKind) itemID, variantID, -1, 0, 0, 0xffff, 0, 0xffff);
    if (item != NULL) {
        Vec3f warpPos = Vec3f(pos->m_x, pos->m_y, 0.0);
        item->warp(&warpPos);
        item->setVanishMode(false);
        item->m_moduleAccesser->getCameraModule().setEnableCamera(0, -1);
        if (startStatus > 1) {
            item->changeStatus(startStatus);
        }
        if (motionPathIndex != 0) {
            grItem* ground = grItem::create(motionPathIndex, "MoveNode", "grItem", item->m_instanceId);
            if (ground != NULL) {
                addGround(ground);
                ground->startup(m_fileData, 0, gfSceneRoot::Layer_Ground);
                ground->startMove();
            }
        }
    }
}

void stSlipspace::putEnemy(EnemyType* enemyToSpawn, int startStatus, Vec2f* pos, int motionPathIndex, int groupIndex, EnemySpawner* spawner, HeapType heapType) {
    // TODO: MotionPath index investigate if can make every enemy follow it?
    int startingMem = gfHeapManager::getMaxFreeSize(heapType);
    emManager* enemyManager = emManager::getInstance();

    emCreate create;
    create.m_teamNo = 10000;
    create.m_difficulty = _difficulty;
    create.m_enemyKind = (EnemyKind)enemyToSpawn->enemyId;
    create.m_startStatusKind = startStatus;

    create.m_startPos = Vec3f(pos->m_x, pos->m_y, 0.0);

    // Calculate level
    int weights[] = {5, 4, 3, 2, 1};
    int totalWeights = 0;
    create.m_level = 1;
    for (int i = 0; i < 5; i++)
    {
        totalWeights += weights[i];
    }
    int randomSelection = randi(totalWeights);
    for (int i = 0; i < 5; i++)
    {
        if (randomSelection < weights[i])
        {
            create.m_level = i + 1;
            break;
        }
        randomSelection -= weights[i];
    }
    // OSReport("Level is %d \n", create.m_level);
    create.m_36 = 0.0;
    create.m_territoryRange = (Rect2D){0.0, 0.0, 0.0, 0.0};
    create.m_connectedTriggerId = heapType;

    create.m_motionPath = NULL;
    // Set enemy motion path
    // TODO: Enemy path needs to go on spawner somewhere? Only works for certain enemies probably
    if (motionPathIndex != 0) {
        grMotionPath* ground = grMotionPath::create(motionPathIndex, "MoveNode", "grMotionPath");
        if (ground != NULL) {
            addGround(ground);
            ground->startup(m_fileData, 0, gfSceneRoot::Layer_Ground);
        }
        create.m_motionPath = ground;
    }

    // Set starting position to spawner motion path
    if (spawner->motionPath != NULL)
    {
        Vec3f groundPos;
        spawner->motionPath->getNodePosition(&groundPos, 0, spawner->nodeName);
        create.m_startPos = Vec3f(groundPos.m_x, groundPos.m_y, 0.0);
    }
    // TODO: Maybe hardcode this for Koopa for now. For Koopa this is the item ID to spawn, apparently. Eventually could do proper epbm functionality.
    create.m_epbm = NULL;
    create.m_epsp = NULL;
    create.m_parentCreateId = 0xFFFF;
    //OSReport("Preload archive count result: %d \n", enemyManager->getPreloadArchiveCountFromKind(Enemy_Kuribo));

    // Calculate facing direction based on nearest player
    bool playersAlive = false;
    float shortestDistance = 0.0;
    Vec3f nearestPos = Vec3f(0,0,0);
    for (int i = 0; i < g_ftManager->getEntryCount(); i++) 
    {
        int entryId = g_ftManager->getEntryIdFromIndex(i);
        Fighter* fighter = g_ftManager->getFighter(entryId, -1);
        int status = fighter->m_moduleAccesser->getStatusModule().getStatusKind();
        // Skip dead players
        if (status != Fighter::Status::Dead)
        {
            // Get shortest distance
            Vec3f pos = soExternalValueAccesser::getPos(fighter);
            float distance = create.m_startPos.distance(&pos);
            if (!playersAlive || distance < shortestDistance)
            {
                shortestDistance = distance;
                nearestPos = pos;
            }
            playersAlive = true;
        }
    }
    // Face nearest player
    if (playersAlive)
    {
        if (nearestPos.m_x > create.m_startPos.m_x)
        {
            create.m_startLr = 1;
        }
        else
        {
            create.m_startLr = -1;
        }
    }
    // Otherwise, pick randomly
    else
    {
        int directions[2] = {-1, 1};
        int directionIndex = randi(2);
        create.m_startLr = directions[directionIndex];
    }

    int id = enemyManager->createEnemy(&create);
    Enemy* enemy = enemyManager->getEnemyPtrFromId(id);
    enemy->m_moduleAccesser->getCameraModule().setEnableCamera(true, -1);

    // Play spawn GFX
    // TODO: Allow this to be disabled for enemies with their own spawn animations (Puppit, Armight), also somehow make the position more accurate?
    g_ecMgr->setDrawPrio(1);
    g_ecMgr->setEffect(ef_ptc_adv_cmn_in_enem, &create.m_startPos);
    g_ecMgr->setDrawPrio(0xffffffff);

    // Increase enemy count
    _enemyCount++;

    // Add to spawned enemies list
    SlipspaceEnemy* newEnemy = new (heapType) SlipspaceEnemy();
    newEnemy->enemyType = enemyToSpawn;
    newEnemy->enemyCreateId = id;
    newEnemy->groupIndex = groupIndex;
    newEnemy->killTimer = 300;
    newEnemy->heapType = heapType;
    _spawnedEnemyTypes.push(newEnemy);

    // Add to CPU list
    if (g_stEnemyIdManager != NULL)
    {
        g_stEnemyIdManager->addEnemyId(id);
    }

    int enemyMem = startingMem - gfHeapManager::getMaxFreeSize(heapType);

    OSReport("Spawned enemy ID %d. Uses %d instance memory. \n", enemyToSpawn->enemyId, enemyMem);

    // TODO: Change death to use similar explosion as fighter ko
    // TODO: Fix death so that 2p doesn't get hit by it
}

bool stSlipspace::isBamperVector()
{
    return true;
}
GXColor stSlipspace::getFinalTechniqColor()
{
    return (GXColor){0x14000496};
}

void stSlipspace::notifyEventOnDamage(int entryId, u32 hp, soDamage* damage)
{
    // Dynamic blast zones
    this->cameraStopped = true;
    float reaction;
    float frames;
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(m_stageData);
    if (stageData != NULL && stageData->dynamicBlastZones == true) {
        reaction = stageData->stopKBRatio*damage->m_reaction;
        frames = static_cast<float>(stageData->stopFramesHit);
        this->addCameraFrames(static_cast<int>(frames*reaction));
    }
    // End dynamic blast zones

    // Commented out for future purposes, this code is a reimplementation of the code that generates coins in dropItemCheck. No longer used since players drop coins on rebirth instead.
    // if (stageData->useSlipspaceRules)
    // {
    //     // If coin mode, drop coins
    //     if (_gameMode == Game_Rule_Coin)
    //     {
    //         ftEntry* hitPlayer = g_ftManager->m_entryManager->getEntity(entryId);
    //         Fighter* fighter = g_ftManager->getFighter(entryId, hitPlayer->m_activeInstanceIndex);
    //         itManager* itemManager = itManager::getInstance();
    //         u32 coins = hitPlayer->m_owner->getCoin();
    //         if (coins > 0)
    //         {
    //             if (damage->m_damageAdd < coins)
    //             {
    //                 coins = damage->m_damageAdd;
    //             }
    //             hitPlayer->m_owner->addCoin(-1 * (coins));
    //             // TODO: getConstantFloat is done for the if condition where there is no knockback - replicate that here?
    //             // Reimplemented part from dropItemCheck
    //             float unk = soValueAccesser::getConstantFloat(fighter->m_moduleAccesser, 0xd20, 0);
    //             Vec2f directionalVelocity = Vec2f(0, 0);
    //             Vec2f velocity = Vec2f(damage->m_140, damage->m_144);
    //             double damageAngle = soDamageUtilActor::getDamageAngle(fighter->m_moduleAccesser, damage->m_reaction, damage->m_lr, damage->m_attackData.m_vector, &velocity);
    //             SituationKind situation = fighter->m_moduleAccesser->getSituationModule().getKind();
    //             // If grounded, prevent coins from firing directly sideways
    //             if (situation == Situation_Ground)
    //             {
    //                 if (damageAngle == 0.0)
    //                 {
    //                     damageAngle = M_PI / 2;
    //                 }
    //             }
    //             // If in the air and facing right, mirror so coins always launch away from hit
    //             else if (damage->m_lr > 0.0)
    //             {
    //                 if (damageAngle <= M_PI)
    //                 {
    //                     damageAngle = M_PI - damageAngle;
    //                 }
    //                 else
    //                 {
    //                     damageAngle = (3 * M_PI) - damageAngle;
    //                 }
    //             }
    //             Vec2f magnitude = Vec2f(damage->m_reaction * 0.01, 0);
    //             magnitude.rot(&directionalVelocity, damageAngle);
    //             // Vec2f::rot(damageAngle, &magnitude, &directionalVelocity);
    //             Vec3f position = Vec3f(damage->m_collisionLog.m_pos.m_x, damage->m_collisionLog.m_pos.m_y, 0.0);
    //             itemManager->createMoney((char*)fighter->m_taskId, &position, &directionalVelocity, coins, 1, 0);
    //         }
    //     }
    // }
}

void stSlipspace::notifyEventBeat(int entryId1, int entryId2)
{
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(m_stageData);
    if (stageData->useSlipspaceRules)
    {
        if (_gameMode == Game_Rule_Time)
        {
            // If a player is defeated, add KOs to their killer
            ftEntry* defeatedPlayer = g_ftManager->m_entryManager->getEntity(entryId2);
            if (defeatedPlayer != NULL && defeatedPlayer->m_playerNo < 4 && defeatedPlayer->m_owner != NULL)
            {
                int defeatedBeatCount = defeatedPlayer->m_owner->getBeatCount(KO_PLAYERINDEX);
                // If the player was defeated by another player, add KOs to the other player
                ftEntry* killerPlayer = g_ftManager->m_entryManager->getEntity(entryId1);
                if (killerPlayer != NULL && killerPlayer->m_playerNo < 4 && killerPlayer->m_owner != NULL)
                {
                    int killerBeatCount = killerPlayer->m_owner->getBeatCount(KO_PLAYERINDEX);
                    // Add percentage and fixed count based on settings
                    int addKOs = percentOf(defeatedBeatCount, stageData->killKoPercent);
                    addKOs = addKOs + stageData->killKoFixed;
                    if (stageData->killKoMax > 0 && addKOs > stageData->killKoMax)
                    {
                        addKOs = stageData->killKoMax;
                    }
                    // Give defeated player kills to killer
                    killerPlayer->m_owner->setBeatCount(KO_PLAYERINDEX, killerBeatCount + addKOs);
                    // Neutralize the player beat counts so killing players doesn't give points
                    defeatedPlayer->m_owner->setBeatCount(killerPlayer->m_playerNo, 0);
                    killerPlayer->m_owner->setBeatCount(defeatedPlayer->m_playerNo, 0);
                }
            }
        }
    }
}

void stSlipspace::notifyEventDead(int entryId, int deadCount, Fighter::Dead::Reason deadReason, int respawnFrames)
{
    // Dynamic blast zones
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(m_stageData);
    if (stageData->dynamicBlastZones)
    {
        this->cameraStopped = true;
        if (stageData != NULL) {
            this->addCameraFrames(stageData->stopFramesDeath);
        }
    }
    
    if (stageData->useSlipspaceRules)
    {
        if (_gameMode == Game_Rule_Time)
        {
            // If a player is dead, erase some of their KOs
            ftEntry* defeatedPlayer = g_ftManager->m_entryManager->getEntity(entryId);
            if (defeatedPlayer != NULL && defeatedPlayer->m_playerNo < 4 && defeatedPlayer->m_owner != NULL)
            {
                // Remove KOs
                int defeatedBeatCount = defeatedPlayer->m_owner->getBeatCount(KO_PLAYERINDEX);
                // Add percentage and fixed count based on settings
                int removeKOs = percentOf(defeatedBeatCount, stageData->deathKoPercent);
                removeKOs = removeKOs + stageData->deathKoFixed;
                if (stageData->deathKoMax > 0 && removeKOs > stageData->deathKoMax)
                {
                    removeKOs = stageData->deathKoMax;
                }
                defeatedPlayer->m_owner->setBeatCount(KO_PLAYERINDEX, defeatedBeatCount - removeKOs);
                // Set dead count to 0 so player doesn't lose an extra KO
                defeatedPlayer->m_owner->setDeadCount(0);
            }
        }
        else if (_gameMode == Game_Rule_Coin)
        {
            // If a player is dead, erase some of their coins
            ftEntry* defeatedPlayer = g_ftManager->m_entryManager->getEntity(entryId);
            if (defeatedPlayer != NULL && defeatedPlayer->m_playerNo < 4 && defeatedPlayer->m_owner != NULL)
            {
                int coins = defeatedPlayer->m_owner->getCoin();
                int removeCoins = percentOf(coins, stageData->deathCoinPercent);
                removeCoins = removeCoins + stageData->deathCoinFixed;
                if (stageData->deathCoinMax > 0 && removeCoins > stageData->deathCoinMax)
                {
                    removeCoins = stageData->deathCoinMax;
                }
                // Subtract % of coins from player
                defeatedPlayer->m_owner->addCoin(-1 * removeCoins);
                // Queue coins to drop on respawn
                playerCoinsQueued[defeatedPlayer->m_playerNo] = removeCoins;
            }
        }
    }
}

int stSlipspace::percentOf(int value, int percent)
{
    if (value <= 0 || percent <= 0)
    {
        return 0;
    }

    int result = (value * percent) / 100;
    return result == 0 ? 1 : result;
}

void stSlipspace::notifyEventSuicide(int entryId)
{
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(m_stageData);
    if (stageData->useSlipspaceRules)
    {
        if (_gameMode == Game_Rule_Time)
        {
            // If a player SDs, set suicide count to 0 so it matches death count
            ftEntry* defeatedPlayer = g_ftManager->m_entryManager->getEntity(entryId);
            if (defeatedPlayer != NULL && defeatedPlayer->m_playerNo < 4 && defeatedPlayer->m_owner != NULL)
            {
                // For some reason, if there aren't at least as many deaths as SDs, it shows -99999 on the result screen, so this fixes that
                defeatedPlayer->m_owner->setSuicideCount(0);
            }
        }
    }
}

SlipspaceEnemy* stSlipspace::getSpawnedEnemy(int enemyCreateId)
{
    SlipspaceEnemy* enemy = nullptr;
    for (int i = 0; i < _spawnedEnemyTypes.size(); i++)
    {
        if (_spawnedEnemyTypes[i]->enemyCreateId == enemyCreateId)
        {
            enemy = _spawnedEnemyTypes[i];
            break;
        }
    }
    return enemy;
}

EnemyGroup* stSlipspace::getEnemyGroup(int enemyId)
{
    for (int i = 0; i < _enemyGroups.size(); i++)
    {
        for (int j = 0; j < _enemyGroups[i]->enemies->size(); j++)
        {
            if (_enemyGroups[i]->enemies->get(j)->enemyId == enemyId)
            {
                return _enemyGroups[i];
            }
        }
    }
    return NULL;
}

EnemyType* stSlipspace::getEnemyTypeByIndex(int enemyIndex)
{
    for (int i = 0; i < _enemyTypes.size(); i++)
    {
        if (_enemyTypes[i]->index == enemyIndex)
        {
            return _enemyTypes[i];
        }
    }
    return NULL;
}

EnemyGroupItem* stSlipspace::getEnemyGroupItem(EnemyGroup* enemyGroup, int enemyId)
{
    for (int i = 0; i < enemyGroup->enemies->size(); i++)
    {
        if (enemyGroup->enemies->get(i)->enemyId == enemyId)
        {
            return enemyGroup->enemies->get(i);
        }
    }
    return NULL;
}

bool stSlipspace::isEnemyInGroup(EnemyGroup* enemyGroup, int enemyId)
{
    for (int i = 0; i < enemyGroup->enemies->size(); i++)
    {
        if (enemyGroup->enemies->get(i)->enemyId == enemyId)
        {
            return true;
        }
    }
    return false;
}

grTourObject* stSlipspace::getTourObject(int mdlIndex)
{
    for (int i = 0; i < _tourObjects.size(); i++)
    {
        if (_tourObjects[i]->getMdlIndex() == mdlIndex)
        {
            return _tourObjects[i];
        }
    }
    for (int i = 0; i < _spawners.size(); i++)
    {
        if (_spawners[i]->motionPath != NULL && _spawners[i]->motionPath->getMdlIndex() == mdlIndex)
        {
            return _spawners[i]->motionPath;
        }
    }
    for (int i = 0; i < _respawnPoints.size(); i++)
    {
        if (_respawnPoints[i]->motionPath != NULL && _respawnPoints[i]->motionPath->getMdlIndex() == mdlIndex)
        {
            return _respawnPoints[i]->motionPath;
        }
    }
    return NULL;
}

grTourObject* stSlipspace::findOrCreateTourObject(int mdlIndex)
{
    grTourObject* tourObject = getTourObject(mdlIndex);
    if (tourObject == NULL)
    {
        tourObject = createObjTourObject(mdlIndex, 0);
    }
    return tourObject;
}

bool stSlipspace::inBlastZone(Vec2f pos)
{
    Rect2D blastZone;
    this->m_stagePositions->getDeadRange(&blastZone);
    Vec3f center = this->m_stagePositions->m_centerPos;
    Vec2f offsets = getStgPositionOffset();
    return (pos.m_x < center.m_x - offsets.m_x + blastZone.m_right && pos.m_x > center.m_x - offsets.m_x + blastZone.m_left && pos.m_y < center.m_y - offsets.m_y + blastZone.m_up && pos.m_y > center.m_y - offsets.m_y + blastZone.m_down);
}

bool stSlipspace::inCameraRange(Vec2f pos)
{
    Rect2D cameraRange;
    this->m_stagePositions->getCameraRange(&cameraRange);
    Vec3f center = this->m_stagePositions->m_centerPos;
    Vec2f offsets = getStgPositionOffset();
    return (pos.m_x < center.m_x - offsets.m_x + cameraRange.m_right && pos.m_x > center.m_x - offsets.m_x + cameraRange.m_left && pos.m_y < center.m_y - offsets.m_y + cameraRange.m_up && pos.m_y > center.m_y - offsets.m_y + cameraRange.m_down);
}

bool stSlipspace::inEnemyDeleteRange(Vec2f pos)
{
    Rect2D blastZone;
    this->m_stagePositions->getDeadRange(&blastZone);
    Vec3f center = this->m_stagePositions->m_centerPos;
    Vec2f offsets = getStgPositionOffset();
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(m_stageData);
    return (pos.m_x < center.m_x - offsets.m_x + blastZone.m_right - stageData->enemyDeleteOffsetRight && pos.m_x > center.m_x - offsets.m_x + blastZone.m_left + stageData->enemyDeleteOffsetLeft && pos.m_y < center.m_y - offsets.m_y + blastZone.m_up - stageData->enemyDeleteOffsetUp && pos.m_y > center.m_y - offsets.m_y + blastZone.m_down + stageData->enemyDeleteOffsetDown);
}

int stSlipspace::getGroupEnemyCount(int groupIndex)
{
    int groupCount = 0;
    for (int i = 0; i < _spawnedEnemyTypes.size(); i++)
    {
        if (_spawnedEnemyTypes[i]->groupIndex == groupIndex)
        {
            groupCount++;
        }
    }
    return groupCount;
}

bool stSlipspace::canSpawnEnemyInGroup(int groupIndex)
{
    SpawnerGroup* spawnGroup = _spawnerGroups[groupIndex];
    return (spawnGroup->maxSimultaneousSpawns == 0 || getGroupEnemyCount(groupIndex) < spawnGroup->maxSimultaneousSpawns) &&
    (spawnGroup->timer <= 0);
}

int stSlipspace::getRandomEnemy()
{
    // Unused code to group enemies by frequency
    // // Gets random index from _enemyTypes, weighted by frequency
    // Vector<int> frequencyList;
    // int totalFrequencies = 0;
    // // Get list of frequencies
    // for (int i = 0; i < _enemyTypes.size(); i++)
    // {
    //     // Check if frequency already in list
    //     bool frequencyFound = false;
    //     for (int j = 0; j < frequencyList.size(); j++)
    //     {
    //         if (frequencyList[j] == _enemyTypes[i]->frequency)
    //         {
    //             frequencyFound = true;
    //             break;
    //         }
    //     }
    //     if (!frequencyFound)
    //     {
    //         frequencyList.push(_enemyTypes[i]->frequency);
    //     }
    // }
    // // Pick random frequency from list
    // for (int i = 0; i < frequencyList.size(); i++)
    // {
    //     totalFrequencies += frequencyList[i];
    // }
    // int randomSelection = randi(totalFrequencies);
    // int frequencyIndex = 0;
    // for (int i = 0; i < frequencyList.size(); i++)
    // {
    //     if (randomSelection < frequencyList[i])
    //     {
    //         frequencyIndex = i;
    //         break;
    //     }
    //     randomSelection -= frequencyList[i];
    // }
    // // OSReport("Random frequency %d \n", frequencyList[frequencyIndex]);
    // // Get enemies in range
    // Vector<int> availableEnemies;
    // for (int i = 0; i < _enemyTypes.size(); i++)
    // {
    //     if (_enemyTypes[i]->frequency == frequencyList[frequencyIndex])
    //     {
    //         availableEnemies.push(i);
    //     }
    // }
    // // Get random enemy
    // if (availableEnemies.size() > 0)
    // {
    //     int randomEnemyIndex = randi(availableEnemies.size());
    //     // OSReport("Random enemy %d \n", _enemyTypes[availableEnemies[randomEnemyIndex]]->enemyId);
    //     return availableEnemies[randomEnemyIndex];
    // }
    // return 0;
    
    // Gets random index from _enemyTypes, weighted by frequency
    int totalFrequencies = 0;
    for (int j = 0; j < _enemyTypes.size(); j++)
    {
        if (isEnemyAllowedToQueue(_enemyTypes[j]))
        {
            totalFrequencies += getEnemyFrequencyOverride(_enemyTypes[j]);
        }
    }
    int randomSelection = randi(totalFrequencies);
    for (int j = 0; j < _enemyTypes.size(); j++)
    {
        if (isEnemyAllowedToQueue(_enemyTypes[j]))
        {
            if (randomSelection < getEnemyFrequencyOverride(_enemyTypes[j]))
            {
                return j;
            }
            randomSelection -= getEnemyFrequencyOverride(_enemyTypes[j]);
        }
    }
    return -1;
}

stDestroyBossParamCommon stSlipspace::getDestroyBossParamCommon(u32 test, int enemyCreateId, int enemyMessageKind)
{   
    if (!isVectorsCleared)
    {
        emManager *enemyManager = emManager::getInstance();
        emWeaponManager *weaponManager = emWeaponManager::getInstance();
        itManager *itemManager = itManager::getInstance();
        SlipspaceEnemy* spawnedEnemy = getSpawnedEnemy(enemyCreateId);
        if (spawnedEnemy != NULL)
        {
            if (enemyMessageKind == Enemy::Message_Damage)
            {
                stSlipspaceData* stageData = static_cast<stSlipspaceData*>(m_stageData);
                if (stageData->useSlipspaceRules)
                {
                    // TODO: make this optional for builds that don't use FS meter... somehow
                    // If FS meter, enemies give FS meter
                    if (g_GameGlobal->m_setRule->m_spMeleeSetting8)
                    {
                        emManager* enemyManager = emManager::getInstance();
                        Enemy* enemy = enemyManager->getEnemyPtrFromId(enemyCreateId);
                        soDamageAttackerInfo* attackerInfo = enemy->m_moduleAccesser->getDamageModule().getAttackerInfo();
                        int playerEntryId = g_ftManager->getEntryIdFromTaskId(attackerInfo->m_indirectTaskId, (int*)0x0);
                        if (playerEntryId != -1)
                        {
                            ftEntry* playerEntry = g_ftManager->m_entryManager->getEntity(playerEntryId);
                            if (playerEntry != NULL)
                            {
                                playerEntry->m_finalSmashAmount += ((enemy->getScore() / 100) / 2);
                            }
                        }
                    }
                    // If coin mode, enemies drop coins 
                    if (_gameMode == Game_Rule_Coin)
                    {
                        emManager* enemyManager = emManager::getInstance();
                        Enemy* enemy = enemyManager->getEnemyPtrFromId(enemyCreateId);
                        Vec3f pos = soExternalValueAccesser::getPos(enemy);
                        // TODO: properly calculate this vector
                        Vec2f vec = Vec2f(0,0.5);

                        itemManager->createMoney((char*)enemy->m_taskId, &pos, &vec, enemy->getScore() / 100, 1, 0);
                    }
                    // If score mode, enemies give points
                    else if (_gameMode == Game_Rule_Time)
                    {
                        emManager* enemyManager = emManager::getInstance();
                        Enemy* enemy = enemyManager->getEnemyPtrFromId(enemyCreateId);
                        soDamageAttackerInfo* attackerInfo = enemy->m_moduleAccesser->getDamageModule().getAttackerInfo();
                        // TODO: Figure out how to handle Goomba stomps? Might require hardcoding...
                        int playerEntryId = g_ftManager->getEntryIdFromTaskId(attackerInfo->m_indirectTaskId, (int*)0x0);
                        if (playerEntryId != -1)
                        {
                            ftEntry* playerEntry = g_ftManager->m_entryManager->getEntity(playerEntryId);
                            if (playerEntry != NULL)
                            {
                                int playerIndex = playerEntry->m_playerNo;
                                ftOwner* playerOwner = playerEntry->m_owner;
                                if (playerOwner != NULL)
                                {
                                    int enemyBeats = ((enemy->getScore() / 100) / 2);
                                    int currentBeatCount = playerOwner->getBeatCount(KO_PLAYERINDEX);
                                    playerOwner->setBeatCount(KO_PLAYERINDEX, currentBeatCount + enemyBeats); // Increment KO count by 1
                                }
                            }
                        }
                    }
                    // TODO: If stock, at certain intervals, everyone but highest score loses stock, and scores reset?
                }
            }
            if (enemyMessageKind == Enemy::Message_Destruct || enemyMessageKind == Enemy::Message_Remove)
            {
                // Check if enemy has weapon before unloading
                // TODO: Check if ANY enemies who share a BRRES have weapons? Also, instead of immediately deleting enemy, queue them for deletion and check every frame that no enemies sharing the BRRES have weapons,
                // - so weapons can finish up before being deleted
                Enemy* enemy = enemyManager->getEnemyPtrFromId(spawnedEnemy->enemyCreateId);
                if (enemy != NULL)
                {
                    int taskId = enemy->m_moduleAccesser->m_stageObject->m_taskId;
                    if (taskId != NULL && taskId > 0)
                    {
                        wnemSimple* weapon = weaponManager->findWeapon(taskId, 0xFFFF, 0);
                        while (weapon != NULL)
                        {
                            // Remove weapon if it exists
                            weapon->remove();
                            weapon = weaponManager->findWeapon(taskId, 0xFFFF, 0);
                        }
                    }
                }
                // Unload enemy resources on defeat if it is the last enemy of that type and the next enemy in queue is not the same type
                if (enemyManager->getEnemyCountFromKind((EnemyKind) spawnedEnemy->enemyType->enemyId) < 1
                    && (_spawnQueue.size() <= 0 || _enemyTypes[_spawnQueue[0]]->enemyId != spawnedEnemy->enemyType->enemyId))
                {
                    OSReport("Unloading resources for enemy %d. \n", spawnedEnemy->enemyType->enemyId);
                    int enemyCreateId = enemyManager->getPreloadArchiveCreateIdFromKind((EnemyKind)spawnedEnemy->enemyType->enemyId);
                    enemyManager->removeArchive(enemyCreateId);
                    // Unload enemy items if there are no enemies queued or spawned that use it
                    unloadEnemyItems(spawnedEnemy->enemyType);
                    // Mark all enemies that share the enemy ID as unloaded
                    for (int i = 0; i < _enemyTypes.size(); i++)
                    {
                        if (_enemyTypes[i]->enemyId == spawnedEnemy->enemyType->enemyId)
                        {
                            _enemyTypes[i]->loaded = false;
                            _enemyTypes[i]->loading = false;
                        }
                    }
                }

                // Remove from CPU list
                if (g_stEnemyIdManager != NULL)
                {
                    g_stEnemyIdManager->removeEnemyId(spawnedEnemy->enemyCreateId);
                }

                // Remove from spawned enemy list and reduce enemy count
                int foundIndex = -1;
                for (int i = 0; i < _spawnedEnemyTypes.size(); i++)
                {
                    if (_spawnedEnemyTypes[i]->enemyCreateId == spawnedEnemy->enemyCreateId)
                    {
                        foundIndex = i;
                        break;
                    }
                }
                if (foundIndex > -1 && !enemyManager->isEnemyExist(spawnedEnemy->enemyCreateId))
                {
                    _enemyCount--;
                    _spawnedEnemyTypes.removeAt(foundIndex);
                    delete spawnedEnemy;
                }
            }        
        }
    }


    return stDestroyBossParamCommon();
}

struct RespawnerStruct
{
    int index;
    RespawnPoint* respawn;
    Vec2f currentPos;
};

void stSlipspace::getFighterReStartPos(Vec3f* startPos, int fighterIndex)
{
    // Get all valid respawn points
    int validRespawnerCount = 0;
    Vector<RespawnerStruct> validRespawners;
    for (int i = 0; i < _respawnPointCount; i++)
    {
        // Only add respawns that are within the camera range and are visible
        Vec2f respawnPos = Vec2f(_respawnPoints[i]->position.m_x, _respawnPoints[i]->position.m_y);
        bool nodeVisible = true;
        // If respawn point has a motion path, use motion path position for camera range
        if (_respawnPoints[i]->motionPath != NULL)
        {
            Vec3f motionPathPos;
            _respawnPoints[i]->motionPath->getNodePosition(&motionPathPos, 0, _respawnPoints[i]->nodeName);
            respawnPos = Vec2f(motionPathPos.m_x, motionPathPos.m_y);
            nodeVisible = motionPathPos.m_z == 0;
        }
        if (inCameraRange(respawnPos) && nodeVisible)
        {
            RespawnerStruct newRespawnerStruct;
            newRespawnerStruct.respawn = _respawnPoints[i];
            newRespawnerStruct.currentPos = respawnPos;
            newRespawnerStruct.index = i;
            validRespawners.push(newRespawnerStruct);
            validRespawnerCount++;
        }
    }
    // If there are any valid respawners, try to find the right one to use
    if (validRespawnerCount > 0)
    {
        int shortestIndex = 0;
        // If count is greater than 1, find nearest
        if (validRespawnerCount > 1)
        {
            // Get stage position
            Vec2f stagePos = Vec2f(this->m_stagePositions->m_centerPos.m_x, this->m_stagePositions->m_centerPos.m_y);
            Vec2f offsets = getStgPositionOffset();
            stagePos.m_x -= offsets.m_x;
            stagePos.m_y -= offsets.m_y;
            // Get shortest distance
            for (int i = 0; i < validRespawnerCount; i++)
            {
                // Calculate distance
                float newDistance = stagePos.distance(&validRespawners[i].respawn->position);
                float currentDistance = stagePos.distance(&validRespawners[shortestIndex].respawn->position);
                // Skip respawners that were already used
                if (newDistance < currentDistance && _lastUsedSpawnerIndex != validRespawners[i].index)
                {
                    shortestIndex = i;
                }
            }
        }
        // Set respawn position
        startPos->m_x = validRespawners[shortestIndex].currentPos.m_x;
        startPos->m_y = validRespawners[shortestIndex].currentPos.m_y;
        startPos->m_z = 0.0;
        // Set last used spawner
        _lastUsedSpawnerIndex = validRespawners[shortestIndex].index;
    }
    // Otherwise, use normal stgPosition respawn points
    else
    {
        Stage::getFighterReStartPos(startPos, fighterIndex);
    }
}

// Dynamic blast zone stuff

void stSlipspace::processFixCamera()
{
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(m_stageData);
    if (_stagePositionTourObject != NULL)
    {
        Vec3f stagePos;
        // Handle moving stage position for touring
        bool hasPos = _stagePositionTourObject->getNodePosition(&stagePos, (u32)0, (u32)1);
        if (hasPos)
        {
            CameraController* cameraController = CameraController::getInstance();

            this->m_stageParam->m_iceClimbersFinalPos.m_x = this->m_stagePositions->m_centerPos.m_x;
            // TODO, Find a way to change Pause Camera's Center
            this->m_stageParam->m_pauseCamCenterPos.m_x = this->m_stagePositions->m_centerPos.m_x;
            cameraController->m_stageCameraParamPaused.m_centerPos.m_x = this->m_stagePositions->m_centerPos.m_x;

            Vec2f offsets = getStgPositionOffset();
            this->m_stagePositions->m_centerPos.m_x = stagePos.m_x + offsets.m_x;
            this->m_stagePositions->m_centerPos.m_y = stagePos.m_y + offsets.m_y;
        }
        Stage::processFixCamera();
        this->updateStagePositions();
        return;
    }

    // Handle dynamic blast zones
    if (stageData->dynamicBlastZones == false)
    {
        Stage::processFixCamera();
        return;
    }
  
    stPositions* psVar4;
    
    if (this->m_stagePositions != (stPositions *)0x0)
    {
        this->moveCamera();
    }
    Stage::processFixCamera();
    this->updateStagePositions();
    return;
}

Vec2f stSlipspace::getStgPositionOffset()
{
    // Get offsets from actual position of StgPosition bone
    float offsetX = 0;
    float offsetY = 0;
    float camOffsetX = 0;
    float camOffsetY = 0;
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(m_stageData);
    // TODO: Make sure this doesn't break anything, this is for dynamic blast zones and static cameras
    nw4r::g3d::ResNodeData* resNodeData = m_stagePositions->m_scnMdl->m_resMdl.GetResNode(0).ptr();
    offsetX = 0 - resNodeData->m_translation.m_x;
    offsetY = 0 - resNodeData->m_translation.m_y;
    nw4r::g3d::ResNodeData* camCtrlData = m_stagePositions->m_scnMdl->m_resMdl.GetResNode(1).ptr();
    camOffsetX = camCtrlData->m_translation.m_x;
    camOffsetY = camCtrlData->m_translation.m_y;
    return Vec2f(offsetX + camOffsetX, offsetY + camOffsetY);
}

void stSlipspace::moveCamera()
{
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(m_stageData);

    gfCameraManager* cameraManager = gfCameraManager::getManager();
    CameraController* cameraController = CameraController::getInstance();
    int currentControllerKind = cameraController->m_currentControllerKind;

    this->m_stageParam->m_iceClimbersFinalPos.m_x = this->m_stagePositions->m_centerPos.m_x;
    // TODO, Find a way to change Pause Camera's Center
    this->m_stageParam->m_pauseCamCenterPos.m_x = this->m_stagePositions->m_centerPos.m_x;
    cameraController->m_stageCameraParamPaused.m_centerPos.m_x = this->m_stagePositions->m_centerPos.m_x;


    //Camera zoom-in kill fix
    //When doing final smashes, pausing in training or getting Tingle's effect
    //the blastzones would center on you, permitting cheeky kills
    if (currentControllerKind > 0x6) {
        this->cameraStoppedOut = true;
        this->cameraFramesOut = 30;
        return;
    }

    //Anti-Swoop
    //Camera snaps back and forth if you're near the edge of the screen facing the blastzone and turn around
    //the camera movement would kill everyone on the other side of the stage
    if (cameraManager->m_cameras[0].m_centerPos.m_z > 400.0) {
        this->cameraStoppedOut = true;
        this->cameraFramesOut = 30;
        return;
    }

    if (!this->cameraStopped && !this->cameraStoppedOut) {
        // Get average position of players
        float averageX = 0;
        float averageY = 0;
        int playerCount = 0;
        for (int i = 0; i < g_ftManager->getEntryCount(); i++) 
        {
            int entryId = g_ftManager->getEntryIdFromIndex(i);
            Fighter* fighter = g_ftManager->getFighter(entryId, -1);
            int status = fighter->m_moduleAccesser->getStatusModule().getStatusKind();
            // TODO: Make it so that when it's just one player alive, the camera position stays where it's at
            // Checking for solo play because otherwise every time they get screen/star KOed they go to a void
            if (g_ftManager->getEntryCount() == 1 || status != Fighter::Status::Dead)
            {
                Vec3f pos = soExternalValueAccesser::getPos(fighter);
                averageX += pos.m_x;
                averageY += pos.m_y;
                playerCount++;
            }
        }
        averageX = averageX / playerCount;
        averageY = averageY / playerCount;
        Vec2f offsets = getStgPositionOffset();
        this->m_stagePositions->m_centerPos.m_x = averageX + offsets.m_x;
        this->m_stagePositions->m_centerPos.m_y = averageY + offsets.m_y;
        // cameraController->m_stageCameraParam.m_centerPos = this->m_stagePositions->m_centerPos;
        // cameraController->m_stageCameraParam.m_centerPos.m_y += camOffsetY;
    }
    if (stageData != NULL) {
        if (this->m_stagePositions->m_centerPos.m_x < stageData->minCamX)
        {
            this->m_stagePositions->m_centerPos.m_x = stageData->minCamX;
        } else if (this->m_stagePositions->m_centerPos.m_x > stageData->maxCamX)
        {
            this->m_stagePositions->m_centerPos.m_x = stageData->maxCamX;
        }
        if (this->m_stagePositions->m_centerPos.m_y < stageData->minCamY)
        {
            this->m_stagePositions->m_centerPos.m_y = stageData->minCamY;
        } else if (this->m_stagePositions->m_centerPos.m_y > stageData->maxCamY)
        {
            this->m_stagePositions->m_centerPos.m_y = stageData->maxCamY;
        }
    }
    return;
}

void stSlipspace::addCameraFrames(int frames)
{
    if (frames == -1) {
        return;
    }
    stSlipspaceData* stageData = static_cast<stSlipspaceData*>(m_stageData);
    if (stageData != NULL) {
        if (frames < stageData->minStop)
        {
            frames = stageData->minStop;
        } else if (frames > stageData->maxStop)
        {
            frames = stageData->maxStop;
        }
    }
    if (frames > this->cameraFrames)
    {
        this->cameraFrames = frames;
    }
}

void stSlipspace::getKirifudaPos(Vec3f* posData,int type)
{
  posData->m_z = 0;
  posData->m_y = 0;
  posData->m_x = 0;
  if (type == 5) {
    if (this->m_stageParam == 0x0) {
      return;
    }
    posData->m_x = this->m_stageParam->m_iceClimbersFinalPos.m_x;
    posData->m_y = this->m_stageParam->m_iceClimbersFinalPos.m_y;
    posData->m_z = this->m_stageParam->m_iceClimbersFinalPos.m_z;
    return;
  }
  if (type == 6) {  //Pit's Final Smash - Palutena's position
    gfCameraManager* cameraManager = gfCameraManager::getManager();
    posData->m_x = cameraManager->m_cameras[0].m_targetPos.m_x;
    posData->m_y = cameraManager->m_cameras[0].m_targetPos.m_y;
    posData->m_z = -1700;
    return;
  }
  if (this->m_stagePositions == (stPositions *)0x0) {
    return;
  }
  this->m_stagePositions->getKirifudaPos(type, posData);
  return;
}

// End dynamic blast zone stuff

gfModule* stSlipspace::loadEnemyModule(char* moduleName, HeapType heapType)
{
    gfFileIOHandle handle;
    handle.read(moduleName, Heaps::StageResource, 0);

    void* buffer = handle.getBuffer();

    void* heap = gfHeapManager::getHeap(heapType);

    if (!buffer)
    {
        return NULL;
    }

    // Create module
    gfModule* module = gfModule::create(
        heap,
        buffer,
        handle.getSize()
    );

    // Release file handle
    handle.release();

    // Free the buffer allocated by the handle
    gfHeapManager::free(buffer);

    // Run module prolog
    reinterpret_cast<void (*)(void)>(module->m_header->prologOffset)();

    return module;
}

bool stSlipspace::unloadEnemyModule(gfModule* module)
{
    if (!module)
    {
        return false;
    }

    // Run module epilog
    reinterpret_cast<void (*)(void)>(module->m_header->epilogOffset)();

    // Unlink the module before deleting it
    OSUnlink(reinterpret_cast<OSModuleHeader*>(module->m_header));

    // Delete module
    delete module;

    module = NULL;

    return true;
}

bool stSlipspace::isEnemyModuleOverrideEnabled(EnemyKind enemyKind)
{
    if (_enemyOverride == NULL)
    {
        return false;
    }
    
    const int enemyId = (int)enemyKind & 0xFF;

    const u8* settings =
        reinterpret_cast<const u8*>(_enemyOverride) + 0x1D;

    return (settings[enemyId] & 0x04) != 0;
}

int stSlipspace::getEnemyFrequencyOverride(EnemyType* enemyType)
{
    int enemyIndex = enemyType->index;
    TourState* currentState = _tourStates[_tour.currentState];
    if (_tourStates.size() > 0)
    {
        for (int i = 0; i < currentState->stateEnemies->size(); i++)
        {
            if (currentState->stateEnemies->get(i)->enemyIndex == enemyIndex)
            {
                return currentState->stateEnemies->get(i)->frequency;
            }
        }
    }
    return enemyType->frequency;
}

bool stSlipspace::isEnemyAllowedToQueue(EnemyType* enemyType)
{
    // First check if the max number of this enemy type has been reached
    if (_spawnQueue.size() > 0 && enemyType->maxInQueue > 0)
    {
        int queueCount = 0;
        for (int i = 0; i < _spawnQueue.size(); i++)
        {
            if (_enemyTypes[_spawnQueue[i]]->index == enemyType->index)
            {
                queueCount++;
            }
        }
        if (queueCount >= enemyType->maxInQueue)
        {
            return false;
        }
    }
    // Then check if tour state overrides ability to queue
    int enemyIndex = enemyType->index;
    TourState* currentState = _tourStates[_tour.currentState];
    if (_tourStates.size() > 0)
    {
        for (int i = 0; i < currentState->stateEnemies->size(); i++)
        {
            if (currentState->stateEnemies->get(i)->enemyIndex == enemyIndex)
            {
                return !currentState->stateEnemies->get(i)->queueBlacklisted;
            }
        }
    }
    return !enemyType->queueBlacklisted;
}

bool stSlipspace::isEnemyAllowedToSpawn(EnemyType* enemyType)
{
    // Check if tour state overrides ability to spawn
    int enemyIndex = enemyType->index;
    TourState* currentState = _tourStates[_tour.currentState];
    if (_tourStates.size() > 0)
    {
        for (int i = 0; i < currentState->stateEnemies->size(); i++)
        {
            if (currentState->stateEnemies->get(i)->enemyIndex == enemyIndex)
            {
                return !currentState->stateEnemies->get(i)->blacklisted;
            }
        }
    }
    return !enemyType->blacklisted;
}

bool stSlipspace::removeItemArchive(itKind itemKind, int variant)
{
    if (itemKind == Item_Common)
    {
        return false;
    }

    itManager* itemManager = itManager::getInstance();

    bool queued = false;
    soArrayList<itArchive*, 128>& archives = itemManager->m_itArchiveArrayList;

    if (itemManager != NULL)
    {
        for (int i = 0; i < archives.size(); i++)
        {
            itArchive* archive = archives.at(i);
            // Find the archive
            if (archive != NULL && (archive->m_itKind == itemKind) && archive->m_itVariation == variant && archive->m_numItemsActive == 0)
            {
                archive->m_4 = 1; // m_4 is the flag to queue the archive to be removed by the game
                queued = true;
            }
        }
    }

    return queued;
}

bool stSlipspace::isEnemyItemPendingRemoval(EnemyType* enemyType)
{
    itManager* itemManager = itManager::getInstance();

    soArrayList<itArchive*, 128>& archives = itemManager->m_itArchiveArrayList;

    if (itemManager != NULL)
    {
        for (int i = 0; i < _enemyItems.size(); i++)
        {
            if (enemyType->enemyId == _enemyItems[i]->enemyId)
            {
                for (int j = 0; j < archives.size(); j++)
                {
                    itArchive* archive = archives.at(j);
                    // Find the archive
                    if (archive != NULL && archive->m_itKind == _enemyItems[i]->itemId && archive->m_itVariation == _enemyItems[i]->variantId)
                    {
                        if (archive->m_4 == 1) // m_4 is the flag to queue the archive to be removed by the game
                        {
                            return true;
                        }
                    }
                }
            }
        }
    }

    return false;
}

bool stSlipspace::isEnemyItemsLoaded(EnemyType* enemyType)
{
    itManager* itemManager = itManager::getInstance();
    for (int i = 0; i < _enemyItems.size(); i++)
    {
        if (enemyType->enemyId == _enemyItems[i]->enemyId)
        {
            // If any of the enemy's items aren't loaded, return false
            if (!itemManager->isCompItemKindArchive((itKind)_enemyItems[i]->itemId, _enemyItems[i]->variantId, true))
            {
                return false;
            }
        }
    }
    return true;
}

int stSlipspace::getTotalItemMemory(EnemyType* enemyType)
{
    int totalItemMemory = 0;
    for (int i = 0; i < _enemyItems.size(); i++)
    {
        if (enemyType->enemyId == _enemyItems[i]->enemyId)
        {
            totalItemMemory += _enemyItems[i]->itemResourceSize;
        }
    }
    return totalItemMemory;
}

void stSlipspace::loadEnemyItems(EnemyType* enemyType)
{
    itManager* itemManager = itManager::getInstance();
    for (int i = 0; i < _enemyItems.size(); i++)
    {
        if (enemyType->enemyId == _enemyItems[i]->enemyId)
        {
            itemManager->preloadItemKindArchive((itKind)_enemyItems[i]->itemId, _enemyItems[i]->variantId, itArchive::Temp, true);
        }
    }
}

void stSlipspace::unloadEnemyItems(EnemyType* enemyType)
{
    // Iterate through items
    for (int k = 0; k < _enemyItems.size(); k++)
    {
        // Check only items actually associated with this enemy
        if (_enemyItems[k]->enemyId == enemyType->enemyId)
        {
            // Get the item kind
            itKind itemKind = (itKind)_enemyItems[k]->itemId;
            int variant = _enemyItems[k]->variantId;
            bool itemInUse = false;
            // Check each spawned enemy
            for (int i = 0; i < _spawnedEnemyTypes.size(); i++)
            {
                // Get items for the spawned enemy
                for (int j = 0; j < _enemyItems.size(); j++)
                {
                    // If a spawned enemy item matches the itemKind for this enemy, and the spawned enemy is not the exact same enemy, item is in use
                    if (_enemyItems[j]->enemyId == _spawnedEnemyTypes[i]->enemyType->enemyId && _enemyItems[j]->itemId == itemKind 
                    && _enemyItems[j]->variantId == variant && _spawnedEnemyTypes[i]->enemyType->index != enemyType->index)
                    {
                        itemInUse = true;
                        break;
                    }
                }
            }
            // Check each queued enemy
            for (int i = 0; i < _spawnQueue.size(); i++)
            {
                // Get items for the queued enemy
                for (int j = 0; j < _enemyItems.size(); j++)
                {
                    // If a queued enemy item matches the itemKind for this enemy, item is in use
                    if (_enemyTypes.size() > _spawnQueue[i] && _enemyItems[j]->enemyId == _enemyTypes[_spawnQueue[i]]->enemyId 
                    && _enemyItems[j]->itemId == itemKind && _enemyItems[j]->variantId == variant)
                    {
                        itemInUse = true;
                        break;
                    }
                }
            }
            if (!itemInUse)
            {
                removeItemArchive(itemKind, variant);
            }
        }
    }
}

ST_CLASS_INFO;