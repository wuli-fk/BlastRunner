#include "level.h"
#include "map.h"
#include "weapon.h"
#include "enemy.h"
#include <fstream>
#include <sstream>
#include <string>

Zone zones[MAX_ZONES];
LevelState level;
Progress progress;

// Read "ZONE trigger left right target" and "WAVE p c s" lines after the map
static void LoadZones(const char* filename)
{
    level.zoneCount = 0;
    std::ifstream fin(filename);
    std::string line;
    for (int r = 0; r < MAP_ROWS; r++) std::getline(fin, line);   // skip the map

    while (std::getline(fin, line)) {
        std::istringstream ss(line);
        std::string word;
        ss >> word;
        if (word == "ZONE" && level.zoneCount < MAX_ZONES) {
            Zone* z = &zones[level.zoneCount];
            ss >> z->trigger >> z->left >> z->right >> z->target;
            z->waveCount = 0;
            z->hasBoss = false;
            z->state = ZONE_WAITING;
            level.zoneCount++;
        } else if (word == "WAVE" && level.zoneCount > 0) {
            Zone* z = &zones[level.zoneCount - 1];
            if (z->waveCount < MAX_WAVES) {
                int* w = z->waves[z->waveCount];
                ss >> w[0] >> w[1] >> w[2];
                if (!(ss >> w[3])) w[3] = 0;   // the boss number is optional
                if (w[3] > 0) z->hasBoss = true;
                z->waveCount++;
            }
        }
    }
}

bool StartLevel(const char* filename, const WeaponState* startWeapons)
{
    if (!LoadMap(filename, tileMap, &mapCols)) return false;
    LoadZones(filename);
    InitPlayer(&player);

    // the player keeps the weapons carried at the start of the level
    if (startWeapons) {
        weapons = *startWeapons;
        weapons.cooldown = 0;
        if (weapons.ammo[weapons.current] == 0) weapons.current = PISTOL;
    } else {
        ResetWeapons(&weapons);
    }

    ClearBullets();
    ClearEnemies(enemies, MAX_ENEMIES);
    ClearEnemyBullets(enemyBullets, MAX_ENEMY_BULLETS);
    SpawnMapEnemies(enemies, MAX_ENEMIES);

    level.state = STATE_PLAYING;
    level.activeZone = -1;
    level.wave = 0;
    level.zoneTime = 0;
    level.spawnCount = level.spawnIndex = 0;
    level.spawnTimer = 0;
    level.levelTime = 0;
    level.messageTimer = 0;
    level.lastClearTime = 0;
    level.lastTarget = 0;
    level.lastReward = 0;
    return true;
}

// put the enemies of wave number w into the spawn list
static void PrepareWave(Zone* z, int w)
{
    level.wave = w;
    level.spawnCount = 0;
    level.spawnIndex = 0;
    level.spawnTimer = 0;
    for (int type = 0; type < 4; type++)
        for (int k = 0; k < z->waves[w][type] && level.spawnCount < MAX_SPAWNS; k++)
            level.spawnTypes[level.spawnCount++] = type;
}

static void GiveReward(Player* p, Zone* z)
{
    float t = level.zoneTime;
    if (t <= z->target) {
        HealPlayer(p, 2);
        RefillAmmo(&weapons);
        level.lastReward = 2;
    } else if (t <= 2 * z->target) {
        HealPlayer(p, 1);
        level.lastReward = 1;
    } else {
        level.lastReward = 0;
    }
    level.lastClearTime = t;
    level.lastTarget = z->target;
    level.messageTimer = MESSAGE_TIME;
}

void UpdateLevel(Player* p)
{
    level.levelTime += DT;
    if (level.messageTimer > 0) level.messageTimer -= DT;

    // 1. enter a battle zone
    if (level.activeZone < 0) {
        for (int i = 0; i < level.zoneCount; i++) {
            if (zones[i].state == ZONE_WAITING && p->x >= zones[i].trigger * TILE) {
                zones[i].state = ZONE_ACTIVE;
                level.activeZone = i;
                level.zoneTime = 0;
                PrepareWave(&zones[i], 0);
                break;
            }
        }
    }

    // 2. inside a battle zone
    if (level.activeZone >= 0) {
        Zone* z = &zones[level.activeZone];
        level.zoneTime += DT;

        // enemies appear one by one, alternately from the left and the right
        if (level.spawnIndex < level.spawnCount) {
            level.spawnTimer -= DT;
            if (level.spawnTimer <= 0) {
                int type = level.spawnTypes[level.spawnIndex];
                bool fromLeft = (level.spawnIndex % 2 == 1);
                // Shooters drop onto the high platforms at the edges,
                // the others land on the ground a little inside, the boss on the right
                int col;
                if (type == SHOOTER)   col = fromLeft ? z->left + 1 : z->right - 1;
                else if (type == BOSS) col = z->right - 3;
                else                   col = fromLeft ? z->left + 4 : z->right - 4;
                Enemy* e = SpawnEnemy(enemies, MAX_ENEMIES, type, (float)(col * TILE), 3.0f * TILE, level.activeZone);
                if (e) {
                    e->minX = (float)(z->left * TILE);
                    e->maxX = (float)((z->right + 1) * TILE);
                    e->dir = fromLeft ? 1 : -1;     // walk toward the middle
                }
                level.spawnIndex++;
                level.spawnTimer = SPAWN_GAP;
            }
        }
        // all enemies of this wave are dead: next wave, or the zone is cleared
        else if (CountZoneEnemies(enemies, MAX_ENEMIES, level.activeZone) == 0) {
            if (level.wave + 1 < z->waveCount) {
                PrepareWave(z, level.wave + 1);
            } else {
                z->state = ZONE_CLEARED;
                level.activeZone = -1;   // unlock the screen
                if (z->hasBoss) level.state = STATE_CLEAR;   // boss defeated: level clear
                else GiveReward(p, z);
            }
        }
    }

    // 3. game over
    if (p->hp <= 0 && level.state == STATE_PLAYING) level.state = STATE_GAMEOVER;
}

// while a zone is active the player cannot leave the locked screen
void ClampPlayerToZone(Player* p)
{
    if (level.activeZone < 0) return;
    Zone* z = &zones[level.activeZone];
    float minX = (float)(z->left * TILE);
    float maxX = (float)((z->right + 1) * TILE - PLAYER_W);
    if (p->x < minX) p->x = minX;
    if (p->x > maxX) p->x = maxX;
}

// items, chests and the goal flag are picked up by walking over them
void CheckPickups(Player* p)
{
    int left = (int)(p->x / TILE);
    int right = (int)((p->x + PLAYER_W - 1) / TILE);
    int top = (int)(p->y / TILE);
    int bottom = (int)((p->y + PLAYER_H - 1) / TILE);
    if (p->y < 0) top = 0;

    for (int r = top; r <= bottom; r++) {
        for (int c = left; c <= right; c++) {
            switch (GetTile(r, c)) {
            case 'S': GiveWeapon(&weapons, SHOTGUN);     SetTile(r, c, '.'); break;
            case 'M': GiveWeapon(&weapons, MACHINE_GUN); SetTile(r, c, '.'); break;
            case 'H': HealPlayer(p, 1);                  SetTile(r, c, '.'); break;
            case 'A': RefillAmmo(&weapons);              SetTile(r, c, '.'); break;
            case '^':   // spikes: 1 damage and a small bounce
                DamagePlayer(p, 1);
                if (p->vy >= 0) p->vy = -450.0f;
                break;
            case 'F':
            case '|': level.state = STATE_CLEAR; break;
            }
        }
    }
}

// =====================================================
// progress: unlocked levels, best times, carried weapons
// =====================================================
void ResetProgress(Progress* pr)
{
    for (int i = 0; i < MAX_LEVELS; i++) {
        pr->unlocked[i] = (i == 0);          // only level 1 is open
        for (int k = 0; k < TOP_TIMES; k++) pr->times[i][k] = 0;
        ResetWeapons(&pr->startWeapons[i]);  // pistol only
    }
}

// Insertion sort: the list is already sorted (shortest first, empty slots = 0 at
// the end). Start at the first empty slot (or the last slot), and move t left,
// shifting every longer time one place to the right, until the slot on the
// left is not longer than t. O(n) for one insert.
int InsertTime(float a[], int n, float t)
{
    int used = 0;
    while (used < n && a[used] > 0) used++;
    int pos;
    if (used < n) pos = used;                 // there is an empty slot
    else if (t < a[n - 1]) pos = n - 1;       // full: drop the slowest time
    else return 0;                            // not fast enough for the list

    while (pos > 0 && a[pos - 1] > t) {
        a[pos] = a[pos - 1];
        pos--;
    }
    a[pos] = t;
    return pos + 1;
}

// called when level levelIndex is cleared in time seconds with weapons w
int RecordClear(Progress* pr, int levelIndex, float time, const WeaponState* w)
{
    int rank = InsertTime(pr->times[levelIndex], TOP_TIMES, time);

    int next = levelIndex + 1;
    if (next >= MAX_LEVELS) return rank;
    pr->unlocked[next] = true;

    // carry the weapons into the next level; keep the better of old and new
    WeaponState* s = &pr->startWeapons[next];
    for (int i = 0; i < WEAPON_COUNT; i++) {
        if (w->owned[i]) s->owned[i] = true;
        if (i != PISTOL && w->ammo[i] > s->ammo[i]) s->ammo[i] = w->ammo[i];
    }
    s->current = w->current;
    s->cooldown = 0;
    return rank;
}

// save.dat: two lines per level
// LEVEL index unlocked bestTime owned0 owned1 owned2 ammo0 ammo1 ammo2 current
// TIMES index t1 t2 t3 t4 t5
bool SaveProgress(const Progress* pr, const char* filename)
{
    std::ofstream fout(filename);
    if (!fout) return false;
    for (int i = 0; i < MAX_LEVELS; i++) {
        const WeaponState* w = &pr->startWeapons[i];
        fout << "LEVEL " << i << ' ' << (pr->unlocked[i] ? 1 : 0) << ' ' << pr->times[i][0];
        for (int k = 0; k < WEAPON_COUNT; k++) fout << ' ' << (w->owned[k] ? 1 : 0);
        for (int k = 0; k < WEAPON_COUNT; k++) fout << ' ' << w->ammo[k];
        fout << ' ' << w->current << '\n';
        fout << "TIMES " << i;
        for (int k = 0; k < TOP_TIMES; k++) fout << ' ' << pr->times[i][k];
        fout << '\n';
    }
    return true;
}

bool LoadProgress(Progress* pr, const char* filename)
{
    ResetProgress(pr);
    std::ifstream fin(filename);
    if (!fin) return false;                  // no save yet: start fresh

    std::string line;
    while (std::getline(fin, line)) {
        std::istringstream ss(line);
        std::string word;
        int i, unlocked, owned;
        float best;
        ss >> word >> i;
        if (i < 0 || i >= MAX_LEVELS) continue;
        if (word == "TIMES") {
            for (int k = 0; k < TOP_TIMES; k++) {
                float t = 0;
                ss >> t;
                pr->times[i][k] = (t > 0) ? t : 0;
            }
            continue;
        }
        if (word != "LEVEL") continue;
        WeaponState w;
        ss >> unlocked >> best;
        for (int k = 0; k < WEAPON_COUNT; k++) { ss >> owned; w.owned[k] = (owned != 0); }
        for (int k = 0; k < WEAPON_COUNT; k++) ss >> w.ammo[k];
        ss >> w.current;
        if (!ss) continue;                   // broken line: ignore it

        pr->unlocked[i] = pr->unlocked[i] || unlocked != 0;
        if (best > 0 && pr->times[i][0] == 0) pr->times[i][0] = best;   // older save files
        w.owned[PISTOL] = true;
        w.ammo[PISTOL] = -1;
        if (w.current < 0 || w.current >= WEAPON_COUNT || !w.owned[w.current]) w.current = PISTOL;
        w.cooldown = 0;
        pr->startWeapons[i] = w;
    }
    return true;
}
