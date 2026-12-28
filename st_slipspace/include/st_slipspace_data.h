#pragma once

#include <types.h>
#include <StaticAssert.h>
#include <st/st_collision_attr_param.h>

#define NUM_PLAYERS 7
#define NUM_ITEM_PACS 0x40
#define NUM_ENEMY_TYPES 0x3D
#define NUM_PRIM_FACES 20
#define NUM_WEAPON_STAGE_OBJECTS 0xf; //0x1e;
#define NUM_SHADES 2
#define SHADE_FRAME_LENGTH 60
#define SHADE_SIZE_MULTIPLIER 0.5
#define GHOST_FRAME_LENGTH 1800

struct stSlipspaceData {
    grGimmick::AttackData sliderAttackData;
    grGimmick::AttackData cannonAttackData;
    bool isCannonInvincibility;
    bool isCannonShootStop;
    bool isCannonSingleRider;
    char _;
    float cannonActiveMinZ;
    float cannonActiveMaxZ;
    float cannonShootSpeed;
    float cannonShootTimerSpeed;
    float cannonShootStunTimerSpeed;
    grGimmickDamageFloor damageFloors[3];
    float minCamX;
    float maxCamX;
    float minCamY;
    float maxCamY;
    int stopFramesHit;
    int stopFramesDeath;
    float stopKBRatio;
    int minStop;
    int maxStop;
    bool useSlipspaceRules;
    bool displayDifficulty;
    bool _2;
    bool _3;
    int spawnTimer;
    bool dynamicBlastZones;
    bool cameraRangeSpawns;
    bool targetAreaDebug;
    bool soundbankDebug;
    float enemyDeleteOffsetRight;
    float enemyDeleteOffsetLeft;
    float enemyDeleteOffsetUp;
    float enemyDeleteOffsetDown;
    float reservedResourceMem;
    int p1maxSpawns;
    int p2maxSpawns;
    int p3maxSpawns;
    int p4maxSpawns;
    int deathKoPercent;
    int deathKoFixed;
    int deathCoinPercent;
    int deathCoinFixed;
    int killKoPercent;
    int killKoFixed;
    int deathKoMax;
    int deathCoinMax;
    int killKoMax;


    //STATIC_CHECK(sizeof(stSlipspaceData) == 500)
};
//static_assert(sizeof(stSlipspaceData) == 500, "Class is wrong size!");

struct stSlipspaceHiScore {
    union {
        struct {
            bool isAttempted : 1;
            bool isCompleted : 1;
            u32 numFrames : 30;
        };

        struct {
            bool : 1;
            bool : 1;
            u32 numTargetsBroken : 30;
        };
    };
    int totalDamage;
    u8 characterKinds[2];
    u8 colorNos[2];
    wchar_t names[5][2];
};
static_assert(sizeof(stSlipspaceHiScore) == 32, "Class is wrong size!");

extern stSlipspaceHiScore g_stSlipspaceHiScore;