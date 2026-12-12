#pragma once
// level module: level file loading, battle zones, waves, rewards and items
#include "player.h"
#include "weapon.h"   // WeaponState

enum { STATE_PLAYING = 0, STATE_GAMEOVER = 1, STATE_CLEAR = 2 };
enum { ZONE_WAITING = 0, ZONE_ACTIVE = 1, ZONE_CLEARED = 2 };

const int MAX_ZONES = 5;
const int MAX_WAVES = 5;
const int MAX_SPAWNS = 20;
const float SPAWN_GAP = 0.5f;   // seconds between two enemies of a wave
const float MESSAGE_TIME = 3.0f;
const int MAX_LEVELS = 2;
const int TOP_TIMES = 5;        // leaderboard size per level

struct Zone {
    int trigger, left, right;   // tile columns
    float target;               // target clear time (s)
    int waveCount;
    int waves[MAX_WAVES][4];    // patrollers, chasers, shooters, boss
    int state;
    bool hasBoss;               // clearing this zone clears the level
};

struct LevelState {
    int state;                  // STATE_PLAYING / GAMEOVER / CLEAR
    int zoneCount;
    int activeZone;             // -1 = no battle now
    int wave;                   // current wave of the active zone
    float zoneTime;             // clear time of the active zone
    int spawnTypes[MAX_SPAWNS]; // enemies still to appear in this wave
    int spawnCount, spawnIndex;
    float spawnTimer;
    float levelTime;
    float messageTimer;         // > 0: show the result of the last zone
    float lastClearTime;
    float lastTarget;
    int lastReward;             // 2 = HP+2 and ammo, 1 = HP+1, 0 = nothing
};

// progress over the whole game, kept in save.dat
struct Progress {
    bool unlocked[MAX_LEVELS];
    float times[MAX_LEVELS][TOP_TIMES];      // fastest clear times, sorted; 0 = empty
    WeaponState startWeapons[MAX_LEVELS];    // weapons carried at the start of each level
};

extern Zone zones[MAX_ZONES];
extern LevelState level;
extern Progress progress;

// start a level with the given weapons (also used after game over)
bool StartLevel(const char* filename, const WeaponState* startWeapons);
void ResetProgress(Progress* pr);
// returns the rank of the new time (1 = new record), or 0 if it is not in the top
int RecordClear(Progress* pr, int levelIndex, float time, const WeaponState* w);
// insertion sort step: put t into the sorted list a[0..n-1]; returns its rank or 0
int InsertTime(float a[], int n, float t);
bool LoadProgress(Progress* pr, const char* filename);
bool SaveProgress(const Progress* pr, const char* filename);
void UpdateLevel(Player* p);
void ClampPlayerToZone(Player* p);
void CheckPickups(Player* p);
