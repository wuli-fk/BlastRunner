#pragma once
// enemy module: enemy behaviors, bullet hits and contact damage
#include "player.h"
#include "weapon.h"   // Bullet

enum { PATROLLER = 0, CHASER = 1, SHOOTER = 2, BOSS = 3, ENEMY_TYPES = 4 };

// what an enemy is doing now
enum {
    E_NORMAL = 0,   // walking (Patroller) or chasing (Chaser)
    E_SLEEP  = 1,   // Chaser hiding on the map, wakes up when the player comes near
    E_WINDUP = 2,   // getting ready to attack: flashes orange with "!"
    E_DASH   = 3,   // Patroller charges forward, faster than the player
    E_LEAP   = 4,   // Chaser jumps at the player
    E_HOP    = 5    // Chaser floats up to a platform, following its BFS path
};

// kinds of moves in the path-finding graph
enum { MOVE_WALK = 0, MOVE_DROP = 1, MOVE_JUMP = 2 };

const int MAX_PATH = 40;             // cells kept for drawing the path

struct Enemy {
    float x, y, vx, vy;
    int w, h;
    int type;
    int hp, maxHp;
    int dir;          // 1 = right, -1 = left
    bool onGround;
    bool alive;
    float hitFlash;   // seconds to draw the enemy white after a hit
    int zone;         // battle zone it belongs to, -1 = placed on the map
    float minX, maxX; // the enemy turns around at these limits
    int state;        // E_NORMAL, E_SLEEP, ...
    float stateTimer; // time left in E_WINDUP / E_DASH
    float cooldown;   // time until the next attack (dash / leap)
    float fireTimer;  // time until the next shot (Shooter, Boss)
    bool canSee;      // Shooter: the player is in its line of sight

    // path finding (Chaser)
    float planTimer;               // time until the next BFS
    int planRow, planCol;          // cell where the last BFS started
    int nextRow, nextCol, nextMove;// first step of the path
    int pathLen;                   // cells of the path (0 = no path)
    short pathRow[MAX_PATH], pathCol[MAX_PATH];
    int hopCol;                    // E_HOP: target column
    float hopTopY;                 // E_HOP: top of the target platform
    float floatTime;               // Boss: time used for floating up and down
};

// bullets fired by Shooters and the Boss
struct EnemyBullet {
    float x, y, vx, vy;
    float life;       // seconds before it disappears
    bool active;
};

const int MAX_ENEMIES = 50;
const int ENEMY_SIZE = 26;

// Patroller
const float PATROL_SPEED = 60.0f;
const float DASH_SPEED = 320.0f;     // faster than the player (200): jump over it
const float DASH_RANGE = 230.0f;     // starts a charge when the player is this close in front
const float DASH_TIME = 0.7f;
const float DASH_WINDUP = 0.5f;
const float DASH_COOLDOWN = 1.5f;

// Chaser
const float CHASE_SPEED = 120.0f;    // slower than the player (200)
const float CHASE_RANGE = 300.0f;    // chasers on the map follow within this range
const float WAKE_RANGE = 230.0f;     // a sleeping chaser wakes up within this range
const float LEAP_RANGE = 170.0f;
const float LEAP_SPEED_X = 265.0f;
const float LEAP_SPEED_Y = 520.0f;
const float LEAP_WINDUP = 0.35f;
const float LEAP_COOLDOWN = 2.0f;
const float PLAN_INTERVAL = 0.25f;   // BFS again at least this often
const int SEARCH_COLS = 24;          // BFS looks this many columns to each side
const int MAX_JUMP_UP = 3;           // a Chaser can float up 3 tiles ...
const int MAX_JUMP_SIDE = 3;         // ... and 3 tiles to the side
const float HOP_EXTRA = 30.0f;       // px above the platform at the top of a hop
const float HOP_SPEED = 300.0f;      // sideways speed at the top of a hop

// Shooter
const float SHOOT_RANGE = 600.0f;    // notices the player this far away (zone Shooters: always)
const float SHOOT_INTERVAL = 2.0f;
const float SHOOT_WINDUP = 0.4f;     // shows "!" this long before a shot
const float SHOOT_REACTION = 0.8f;   // first shot this soon after spotting the player or being hit

// Boss
const int BOSS_SIZE = 56;
const int BOSS_HP = 30;
const int BOSS_PHASE2_HP = 15;       // at 15 HP or below it also dashes
const float BOSS_FIRE_INTERVAL = 3.0f;
const float BOSS_FIRE_WINDUP = 0.6f;
const float BOSS_BULLET_SPEED = 340.0f;
// the boss floats: up and down between the floor and the high platforms,
// keeping some distance from the player, so the player has to jump to hit it
const float BOSS_LOW_Y = 13 * 32 - 56.0f;    // touching the floor
const float BOSS_HIGH_Y = 5 * 32.0f;         // as high as a jump from a platform reaches
const float BOSS_FLOAT_PERIOD = 4.0f;        // seconds for one up-and-down (phase 1)
const float BOSS_FLOAT_PERIOD_2 = 2.8f;      // phase 2 moves faster
const float BOSS_FLOAT_SPEED = 110.0f;
const float BOSS_KEEP_DISTANCE = 220.0f;
const float BOSS_DASH_SPEED = 460.0f;
const float BOSS_DASH_TIME = 0.8f;
const float BOSS_DASH_WINDUP = 0.5f;         // moves to the player's height, then dashes
const float BOSS_DASH_COOLDOWN = 1.6f;

// enemy bullets
const int MAX_ENEMY_BULLETS = 60;
const int ENEMY_BULLET_SIZE = 8;
const float ENEMY_BULLET_SPEED = 260.0f;

extern Enemy enemies[MAX_ENEMIES];
extern EnemyBullet enemyBullets[MAX_ENEMY_BULLETS];

// every function gets the array as a pointer and its size
void ClearEnemies(Enemy* list, int count);
void ClearEnemyBullets(EnemyBullet* list, int count);
Enemy* SpawnEnemy(Enemy* list, int count, int type, float x, float y, int zone);
void SpawnMapEnemies(Enemy* list, int count);
void UpdateEnemies(Enemy* list, int count, Player* p);
void BulletsHitEnemies(Bullet* shots, int shotCount, Enemy* list, int count);
void EnemiesTouchPlayer(Enemy* list, int count, Player* p);
void UpdateEnemyBullets(EnemyBullet* list, int count, Player* p, float cameraX, int screenW);
Enemy* FindBoss(Enemy* list, int count);

// BFS on the tile map: shortest path (fewest moves) from cell (sr, sc) to (tr, tc).
// Writes the path into e and returns the number of moves, or -1 if there is none.
int FindPath(Enemy* e, int sr, int sc, int tr, int tc, int minCol, int maxCol);
int CountZoneEnemies(Enemy* list, int count, int zone);
