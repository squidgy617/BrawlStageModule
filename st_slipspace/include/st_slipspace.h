#pragma once

#include <StaticAssert.h>
#include <st/st_data_container.h>
#include <st/st_melee.h>
#include <ft/ft_manager.h>
#include <types.h>
#include <gr/gr_poke_trainer.h>
#include <mt/mt_vector.h>
#include "gr_final.h"
#include "gr_targetsmash_target.h"
#include "gr_targetsmash_disk.h"
#include "gr_platform.h"
#include "gr_barrel_cannon.h"
#include "gr_spring.h"
#include "gr_ladder.h"
#include "gr_elevator.h"
#include "gr_punch_slider.h"
#include "gr_warpzone.h"
#include "gr_catapult.h"
#include "gr_item.h"
#include "gr_area.h"
#include "gr_tour_object.h"
#include <vector.h>
#include <gf/gf_module.h>

const float BGM_PLAY_OFFSET_FRAME = 0.0f;
const float BGM_VOLUME = 1.0f;
const float SCROLL_DIR = 0.0f;
const float POKETRAINER_Z = 0.0f;
const float UNK_FLOAT1 = 0.0f;

enum EnemyListType
{
    None = 0,
    Whitelist = 1,
    Blacklist = 2,
    ExclusiveList = 3
};

struct EnemySpawner
{
    int timer;
    int startStatus;
    Vec2f pos;
    char* nodeName;
    int motionPathIndex;
    int groupIndex;
    int respawnTimerLength;
    grTourObject* motionPath;
    int listSize;
    Vector<u32>* listedEnemies;
    EnemyListType listType;
};

class EnemyType
{
    public:
        int index;
        int enemyId;
        int startStatus;
        int size;
        int assetSize;
        bool loading;
        bool loaded;
        int resourceMemory;
        int frequency;
        bool blacklisted;
        bool queueBlacklisted;
        int maxInQueue;
        HeapType heapType;
        int soundbankHeapLevel;
};

struct EnemyGroupItem
{
    int enemyId;
    int sharedResourceSize;
};

struct EnemyItem
{
    int enemyId;
    int itemId;
    int variantId;
    int itemResourceSize;
};

struct EnemyGroup
{
    Vector<EnemyGroupItem*>* enemies;
};

struct EnemyDrops
{
    int gold;
    int silver;
    int bronze;
    int bills;
};

class SlipspaceEnemy
{
    public:
        EnemyType* enemyType;
        int enemyCreateId;
        int killTimer;
        int groupIndex;
        HeapType heapType;
};

struct SpawnerGroup
{
    int timerLength;
    int maxTotalSpawns;
    int maxSimultaneousSpawns;
    int timer;
    int totalSpawns;
};

struct RespawnPoint
{
    Vec2f position;
    char* nodeName;
    int motionPathIndex;
    grTourObject* motionPath;
};

struct StateObject
{
    int objectIndex;
    int animationIndex;
    float animSpeed;
};

struct StateEnemy
{
    int enemyIndex;
    int blacklisted;
    int queueBlacklisted;
    int frequency;
};

struct TourState
{
    Vector<StateObject*>* stateObjects;
    Vector<int>* destinations;
    Vector<StateEnemy*>* stateEnemies;
    int frames;
    int targetState;
    int checkpointFlag;
    bool hasBeenHit;
    int index;
    bool enemyTransitionBlock;
};

struct Tour
{
    int currentState;
    int currentFrame;
};

struct EnemyPac
{
    int enemyPacId;
    gfArchive* enemyPac;
};

struct EnemyModule
{
    const char* enemyName;
    gfModule* enemyModule;
};

class stSlipspace : public stMelee, public ftOutsideEventObserver {
protected:
    gfArchive* itemPacs[NUM_ITEM_PACS];
    char _476[848 - 728];
    // gfArchive* enemyPacs[NUM_ENEMY_TYPES*2];
    u32 level; // 848 (Required offset for stOperatorRuleTargetBreak!)
    u32 targetsHit; // 852 (Required offset for stOperatorRuleTargetBreak!)
    u32 targetsLeft; // 856 (Required offset for stOperatorRuleTargetBreak!)
    bool isItemsInitialized;
    bool isEnemiesInitialized;
    bool isAssistInitialized;
    bool isRespawnsInitialized;
    bool isTourInitialized;
    bool isEndProcessed;
    bool isVectorsCleared;
    gfArchive* enemyCommonPac;
    gfArchive* primFacePac;
    char _860[892 - 872];
    gfFileIOHandle handle;
    grPokeTrainer* pokeTrainerGround;
    float totalDamage; // 912 (Required offset for stOperatorRuleTargetBreak!)
    u32 numTargetsHitPerPlayer[NUM_PLAYERS]; // 916 (Required offset for stOperatorRuleTargetBreak!)
    u32 playerCoinsQueued[NUM_PLAYERS]; // Coins queued to spawn from player on respawn

    bool cameraStopped;
    bool cameraStoppedOut;
    bool gameIsStarting;
    int cameraFrames;
    int cameraFramesOut;

public:
    stSlipspace() : stMelee("stSlipspace", Stages::TBreak), ftOutsideEventObserver(0)
    {
        cameraStopped = true;
        cameraStoppedOut = true;
        gameIsStarting = true;
        cameraFrames = 0;
        cameraFramesOut = 0;
        addObserver(-1, -1);
        if (m_sendID < 0) 
        {
            setupObserver(g_ftManager->m_eventManageModule.getManageId());
        }
        __memfill(&itemPacs, 0, sizeof(itemPacs));
        __memfill(&playerCoinsQueued, 0, sizeof(playerCoinsQueued));
        enemyCommonPac = NULL;
        primFacePac = NULL;
        isItemsInitialized = false;
        isEnemiesInitialized = false;
        isAssistInitialized = true;
        isRespawnsInitialized = false;
        isTourInitialized = false;
        isEndProcessed = false;
        isVectorsCleared = false;
        targetsLeft = 0;
        targetsHit = 0;
        totalDamage = 0.0;
        __memfill(&numTargetsHitPerPlayer, 0, sizeof(numTargetsHitPerPlayer));

    };
    static stSlipspace* create();

    virtual void createObj();
    virtual bool loading();
    virtual void update(float deltaFrame);
    virtual void processFixCamera();
    virtual GXColor getFinalTechniqColor();
    virtual bool isBamperVector();
    virtual void getItemPac(gfArchive** brres, gfArchive** param, itKind itemID, int variantID, gfArchive** commonParam, itCustomizerInterface** customizer);
    virtual void getEnemyPac(gfArchive **brres, gfArchive **param, gfArchive **enmCommon, gfArchive **primFaceBrres, EnemyKind enemyID);
    virtual void notifyEventInfoGo();
    virtual void getFighterReStartPos(Vec3f* startPos, int fighterIndex);
    virtual ~stSlipspace() {
        this->clearHeap();
        this->releaseArchive();
    };

    virtual void notifyEventDead(int entryId, int deadCount, Fighter::Dead::Reason deadReason, int respawnFrames);
    virtual void notifyEventBeat(int entryId1, int entryId2);
    virtual void notifyEventSuicide(int entryId);
    virtual void notifyEventOnDamage(int entryId, u32 hp, soDamage* damage);
    virtual void notifyEventInfoReady();
    virtual void moveCamera();
    virtual void addCameraFrames(int frames);
    virtual void getKirifudaPos(Vec3f* posData, int type);

    void patchInstructions();
    void createObjAshiba(int mdlIndex, int collIndex);
    void createObjTarget(int mdlIndex, Vec2f* pos, Vec3f* scale, int motionPathIndex, int effectIndex, int collIndex);
    void createObjDisk(int mdlIndex, Vec2f* pos, float rot, float scaleX, float scaleZ, int motionPathIndex, int collIndex, int mode);
    void createObjPlatform(int mdlIndex, Vec2f* pos, float rot, float scale, int motionPathIndex, int collIndex);
    void createObjBreak(int mdlIndex, Vec2f* pos, float rot, int motionPathIndex, int collIndex, float maxDamage, float respawnTime);
    void createObjLand(int mdlIndex, Vec2f* pos, float rot, int motionPathIndex, int collIndex, float maxLandings, float respawnTime);
    void createObjPunchSlider(int mdlIndex, int sliderPathIndex, int motionPathIndex, float, float, float, float, float, float);
    void createObjElevator(int mdlIndex, Vec2f* pos, Vec2f* range, int collIndex, int posIndex, float speed, float deltaSpeed);
    void createObjSpring(int mdlIndex, int collIndex, Vec2f* pos, float rot, Vec2f* range, float bounce, int motionPathIndex);
    void createObjCannon(int mdlIndex, Vec2f* pos, float rot, float rotSpeed, float maxRot, int motionPathIndex, bool alwaysRotate, bool fullRotate, float autoFireFrames);
    void createObjLadder(int mdlIndex, Vec2f* pos, int motionPathIndex, bool restrictUpExit, bool);
    void createObjCatapult(int mdlIndex, float vector, float motionRatio, int motionPathIndex, float framesBeforeStartMove, float unk1, float unk2);
    void createObjWarpZone(int mdlIndex, Vec2f* pos, float rot, float scale, Vec2f* range, int motionPathIndex, float deactivateFrames, Vec2f* dest, u8 warpType, bool isNotAuto, int connectedMdlIndex, int connectedMotionPathIndex);
    void createTriggerHitPointEffect(Vec2f* posSW, Vec2f* posNE, float damage, short detectionRate, int mdlIndex = 0, float rot = 0, Vec3f* scale = NULL, int motionPathIndex = 0, int collIndex = 0);
    void createTriggerConveyor(Vec2f* posSW, Vec2f* posNE, float speed, bool isRightDirection, int mdlIndex = 0, float rot = 0, Vec3f* scale = NULL, int motionPathIndex = 0, int collIndex = 0);
    void createTriggerWater(Vec2f* posSW, Vec2f* posNE, float speed, bool canDrown, int mdlIndex = 0, float rot = 0, Vec3f* scale = NULL, int motionPathIndex = 0, int collIndex = 0);
    void createTriggerWind(Vec2f* posSW, Vec2f* posNE, float strength, float angle, int mdlIndex = 0, float rot = 0, Vec3f* scale = NULL, int motionPathIndex = 0, int collIndex = 0);
    grTourObject* createObjTourObject(int mdlIndex, int collIndex);
    void createItemPac(u32 index);
    void createEnemyPac(u32 index);
    void putItem(int itemID, u32 variantID, int startStatus, Vec2f* pos, int motionPathIndex);
    void putEnemy(EnemyType* enemyToSpawn, int startStatus, Vec2f* pos, int motionPathIndex, int groupIndex, EnemySpawner* spawner, HeapType heapType);
    grTourObject* getTourObject(int mdlIndex);
    grTourObject* findOrCreateTourObject(int mdlIndex);
    void clearHeap();
    bool calcHighScore();
    void startGhost();
    void initializeGhost();
    void applyNameCheatsStart();
    void applyNameCheats();
    void applySeed();
    bool inCameraRange(Vec2f position);
    bool inEnemyDeleteRange(Vec2f position);
    Vec2f getStgPositionOffset();
    bool inBlastZone(Vec2f position);
    int getGroupEnemyCount(int groupIndex);
    bool canSpawnEnemyInGroup(int groupIndex);
    int percentOf(int value, int percent);
    int getRandomEnemy();
    EnemyGroup* getEnemyGroup(int enemyId);
    EnemyType* getEnemyTypeByIndex(int enemyIndex);
    EnemyGroupItem* getEnemyGroupItem(EnemyGroup* enemyGroup, int enemyId);
    bool isEnemyInGroup(EnemyGroup* enemyGroup, int enemyId);
    SlipspaceEnemy* getSpawnedEnemy(int enemyCreateId);
    virtual stDestroyBossParamCommon getDestroyBossParamCommon(u32, int enemyCreateId = -1, int enemyMessageKind = -1);
    gfArchive* getEnemyArchive(int index);
    gfModule* loadEnemyModule(char* moduleName, HeapType heapType);
    bool unloadEnemyModule(gfModule* module); 
    bool isEnemyModuleOverrideEnabled(EnemyKind enemyKind);
    int getEnemyFrequencyOverride(EnemyType* enemyType);
    bool isEnemyAllowedToQueue(EnemyType* enemyType);
    bool isEnemyAllowedToSpawn(EnemyType* enemyType);
    bool removeItemArchive(itKind itemKind, int variant);
    bool isEnemyItemPendingRemoval(EnemyType* enemyType);
    bool isEnemyItemsLoaded(EnemyType* enemyType);
    int getTotalItemMemory(EnemyType* enemyType);
    void loadEnemyItems(EnemyType* enemyType);
    void unloadEnemyItems(EnemyType* enemyType);

    //STATIC_CHECK(sizeof(stSlipspace) == 916 + NUM_PLAYERS*4 + sizeof(enemyPacs))
};