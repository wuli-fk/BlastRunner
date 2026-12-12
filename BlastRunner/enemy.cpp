#include "enemy.h"
#include "weapon.h"
#include "map.h"
#include <cmath>

Enemy enemies[MAX_ENEMIES];
EnemyBullet enemyBullets[MAX_ENEMY_BULLETS];

// The enemy functions get the enemy array as a pointer (list) and its size (count),
// so they work on any array and do not depend on a global variable.
void ClearEnemies(Enemy* list, int count)
{
    for (int i = 0; i < count; i++) list[i].alive = false;
}

void ClearEnemyBullets(EnemyBullet* list, int count)
{
    for (int i = 0; i < count; i++) list[i].active = false;
}

Enemy* SpawnEnemy(Enemy* list, int count, int type, float x, float y, int zone)
{
    for (int i = 0; i < count; i++) {
        Enemy* e = &list[i];
        if (e->alive) continue;
        e->x = x; e->y = y; e->vx = 0; e->vy = 0;
        e->w = (type == BOSS) ? BOSS_SIZE : ENEMY_SIZE;
        e->h = e->w;
        e->type = type;
        switch (type) {
        case PATROLLER: e->maxHp = 2; break;
        case CHASER:    e->maxHp = 3; break;
        case BOSS:      e->maxHp = BOSS_HP; break;
        default:        e->maxHp = 2; break;
        }
        e->hp = e->maxHp;
        e->dir = -1;
        e->onGround = false;
        e->hitFlash = 0;
        e->zone = zone;
        e->state = E_NORMAL;
        e->stateTimer = 0;
        e->cooldown = 1.0f;
        e->fireTimer = SHOOT_INTERVAL;
        e->canSee = false;
        e->planTimer = 0;
        e->planRow = e->planCol = -1;
        e->nextRow = e->nextCol = -1;
        e->nextMove = MOVE_WALK;
        e->pathLen = 0;
        e->hopCol = 0;
        e->hopTopY = 0;
        e->floatTime = 0;
        e->minX = 0;
        e->maxX = (float)(mapCols * TILE);
        e->alive = true;
        return e;
    }
    return 0;   // no free slot
}

// 'p' and 'c' in the map become enemies
void SpawnMapEnemies(Enemy* list, int count)
{
    for (int r = 0; r < MAP_ROWS; r++)
        for (int c = 0; c < mapCols; c++) {
            char t = GetTile(r, c);
            float x = (float)(c * TILE + (TILE - ENEMY_SIZE) / 2);
            float y = (float)(r * TILE + TILE - ENEMY_SIZE);
            if (t == 'p') { SpawnEnemy(list, count, PATROLLER, x, y, -1); SetTile(r, c, '.'); }
            if (t == 's') { SpawnEnemy(list, count, SHOOTER, x, y, -1);   SetTile(r, c, '.'); }
            if (t == 'c') {                     // chasers on the map hide and wait
                Enemy* e = SpawnEnemy(list, count, CHASER, x, y, -1);
                if (e) e->state = E_SLEEP;
                SetTile(r, c, '.');
            }
        }
}

// is there ground just in front of the enemy's feet?
static bool GroundAhead(Enemy* e, int dir)
{
    float fx = (dir > 0) ? e->x + e->w + 1 : e->x - 1;
    int col = (int)floorf(fx / TILE);
    int row = (int)floorf((e->y + e->h + 1) / TILE);
    return IsSolid(row, col);
}

static int Sign(float v) { return (v > 0) ? 1 : -1; }

// fire one enemy bullet from (x, y) toward the player, turned by deg degrees
static void FireAtPlayer(float x, float y, Player* p, float deg, float speed)
{
    float tx = p->x + PLAYER_W / 2 - x;
    float ty = p->y + PLAYER_H / 2 - y;
    float a = atan2f(ty, tx) + deg * 3.14159265f / 180.0f;
    for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
        EnemyBullet* b = &enemyBullets[i];
        if (b->active) continue;
        b->x = x - ENEMY_BULLET_SIZE / 2;
        b->y = y - ENEMY_BULLET_SIZE / 2;
        b->vx = speed * cosf(a);
        b->vy = speed * sinf(a);
        b->life = 4.0f;
        b->active = true;
        return;
    }
}

// =====================================================
// BFS path finding on the tile map (used by the Chaser)
// =====================================================
// Graph: a node is a cell where an enemy can stand (an empty tile with a solid
// tile under it). Edges are the moves an enemy can make:
//   WALK  to the next cell on the same floor,
//   DROP  off an edge onto the floor below (never into a pit),
//   JUMP  up to MAX_JUMP_UP tiles and MAX_JUMP_SIDE tiles to the side,
//         if the space above and beside the jump is free.
// BFS visits cells in order of the number of moves, so the first time it
// reaches the player's cell the path has the fewest moves.

struct Move { int r, c, type; };

static bool Standable(int r, int c)
{
    if (r < 0 || r >= MAP_ROWS - 1 || c < 0 || c >= mapCols) return false;
    return !IsSolid(r, c) && IsSolid(r + 1, c);
}

static bool Free(int r, int c) { return !IsSolid(r, c); }

// all moves from (r, c); returns how many were written to out
static int Neighbors(int r, int c, int minCol, int maxCol, Move out[])
{
    int n = 0;
    for (int s = -1; s <= 1; s += 2) {
        int c2 = c + s;
        if (c2 < minCol || c2 > maxCol) continue;
        if (Standable(r, c2)) {
            out[n].r = r; out[n].c = c2; out[n].type = MOVE_WALK; n++;
        } else if (Free(r, c2)) {
            // walk off the edge: where does it land?
            for (int r2 = r + 1; r2 < MAP_ROWS - 1; r2++) {
                if (IsSolid(r2, c2)) break;
                if (Standable(r2, c2)) { out[n].r = r2; out[n].c = c2; out[n].type = MOVE_DROP; n++; break; }
            }
            // no floor below = a pit: no edge, the Chaser stops at the cliff
        }
    }
    for (int k = 1; k <= MAX_JUMP_UP; k++) {
        // the column above the start must be free up to the top of the jump
        bool up = true;
        for (int h = 1; h <= k + 1; h++)
            if (!Free(r - h, c)) { up = false; break; }
        if (!up) break;   // higher jumps are blocked as well
        int rt = r - k;
        for (int d = -MAX_JUMP_SIDE; d <= MAX_JUMP_SIDE; d++) {
            int c2 = c + d;
            if (d == 0 || c2 < minCol || c2 > maxCol || !Standable(rt, c2)) continue;
            // the way to the side at the top of the jump must be free
            int s = (d > 0) ? 1 : -1;
            bool side = true;
            for (int cc = c + s; cc != c2 + s; cc += s)
                if (!Free(rt, cc) || !Free(rt - 1, cc)) { side = false; break; }
            if (side) { out[n].r = rt; out[n].c = c2; out[n].type = MOVE_JUMP; n++; }
        }
    }
    return n;
}

const int CELLS = MAP_ROWS * MAP_MAX_COLS;
static int visitStamp[CELLS];   // == searchStamp: visited in this search (no clearing needed)
static int searchStamp = 0;
static int prevCell[CELLS];     // the cell we came from
static int prevMove[CELLS];     // the move used to get here
static int bfsQueue[CELLS];

int FindPath(Enemy* e, int sr, int sc, int tr, int tc, int minCol, int maxCol)
{
    e->pathLen = 0;
    if (sr == tr && sc == tc) return 0;

    searchStamp++;
    int start = sr * MAP_MAX_COLS + sc;
    int target = tr * MAP_MAX_COLS + tc;
    int head = 0, tail = 0;
    visitStamp[start] = searchStamp;
    prevCell[start] = -1;
    bfsQueue[tail++] = start;

    Move nb[2 + MAX_JUMP_UP * 2 * MAX_JUMP_SIDE];
    bool found = false;
    while (head < tail) {
        int id = bfsQueue[head++];
        if (id == target) { found = true; break; }
        int n = Neighbors(id / MAP_MAX_COLS, id % MAP_MAX_COLS, minCol, maxCol, nb);
        for (int i = 0; i < n; i++) {
            int nid = nb[i].r * MAP_MAX_COLS + nb[i].c;
            if (visitStamp[nid] == searchStamp) continue;
            visitStamp[nid] = searchStamp;
            prevCell[nid] = id;
            prevMove[nid] = nb[i].type;
            bfsQueue[tail++] = nid;
        }
    }
    if (!found) return -1;

    // walk back from the target to the start
    int moves = 0;
    int first = target;
    for (int id = target; prevCell[id] != -1; id = prevCell[id]) {
        moves++;
        first = id;
    }
    e->nextRow = first / MAP_MAX_COLS;
    e->nextCol = first % MAP_MAX_COLS;
    e->nextMove = prevMove[first];

    // keep the path (start -> target) for drawing
    int len = (moves < MAX_PATH) ? moves : MAX_PATH;
    int id = target;
    for (int k = moves; k > len; k--) id = prevCell[id];    // skip the far end if too long
    for (int k = len - 1; k >= 0; k--) {
        e->pathRow[k] = (short)(id / MAP_MAX_COLS);
        e->pathCol[k] = (short)(id % MAP_MAX_COLS);
        id = prevCell[id];
    }
    e->pathLen = len;
    return moves;
}

// cell where the enemy stands (it may hang over an edge, so try both feet)
static bool EnemyCell(Enemy* e, int* row, int* col)
{
    int r = (int)floorf((e->y + e->h - 1) / TILE);
    int cs[3] = { (int)floorf((e->x + e->w / 2) / TILE),
                  (int)floorf((e->x + 2) / TILE),
                  (int)floorf((e->x + e->w - 3) / TILE) };
    for (int i = 0; i < 3; i++)
        if (Standable(r, cs[i])) { *row = r; *col = cs[i]; return true; }
    return false;
}

// cell under the player (if the player is in the air, the floor below)
static bool PlayerCell(Player* p, int* row, int* col)
{
    int c = (int)floorf((p->x + PLAYER_W / 2) / TILE);
    for (int r = (int)floorf((p->y + PLAYER_H - 1) / TILE); r < MAP_ROWS - 1; r++) {
        if (r < 0) continue;
        if (IsSolid(r, c)) return false;
        if (Standable(r, c)) { *row = r; *col = c; return true; }
    }
    return false;   // above a pit
}

// run BFS from the Chaser to the player
static void PlanPath(Enemy* e, Player* p, int r, int c)
{
    int pr, pc;
    e->pathLen = 0;
    if (!PlayerCell(p, &pr, &pc)) return;
    int minCol = (int)(e->minX / TILE);
    int maxCol = (int)((e->maxX - 1) / TILE);
    if (minCol < c - SEARCH_COLS) minCol = c - SEARCH_COLS;
    if (maxCol > c + SEARCH_COLS) maxCol = c + SEARCH_COLS;
    if (pc < minCol || pc > maxCol) return;
    FindPath(e, r, c, pr, pc, minCol, maxCol);
}

// is there a floor somewhere below the next column? (false = a pit)
static bool LandingBelow(Enemy* e, int dir)
{
    float fx = (dir > 0) ? e->x + e->w + 1 : e->x - 1;
    int col = (int)floorf(fx / TILE);
    for (int r = (int)floorf((e->y + e->h + 1) / TILE); r < MAP_ROWS; r++)
        if (IsSolid(r, col)) return true;
    return false;
}

static float Clamp(float v, float lo, float hi) { return (v < lo) ? lo : (v > hi) ? hi : v; }

// The boss floats (no gravity, it passes through platforms) inside its room.
//  phase 1 (HP > 15): floats up and down, keeps its distance, fires a 3-bullet fan every 3 s
//  phase 2 (HP <= 15): floats faster and also dashes: it moves to the player's height,
//                      flashes "!", then dashes straight across the room
static void UpdateBoss(Enemy* e, Player* p)
{
    bool phase2 = e->hp <= BOSS_PHASE2_HP;
    float period = phase2 ? BOSS_FLOAT_PERIOD_2 : BOSS_FLOAT_PERIOD;
    float pcx = p->x + PLAYER_W / 2, pcy = p->y + PLAYER_H / 2;
    float cx = e->x + e->w / 2;
    float vx = 0, vy = 0;
    e->floatTime += DT;

    switch (e->state) {
    case E_NORMAL: {
        e->dir = Sign(pcx - cx);
        // up and down: k goes 0 -> 1 -> 0 smoothly
        float k = 0.5f - 0.5f * cosf(e->floatTime * 2 * 3.14159265f / period);
        float targetY = BOSS_LOW_Y + (BOSS_HIGH_Y - BOSS_LOW_Y) * k;
        float targetX = pcx - e->dir * BOSS_KEEP_DISTANCE - e->w / 2;
        vx = Clamp((targetX - e->x) * 2, -BOSS_FLOAT_SPEED, BOSS_FLOAT_SPEED);
        vy = Clamp((targetY - e->y) * 4, -BOSS_FLOAT_SPEED * 2, BOSS_FLOAT_SPEED * 2);

        // 3 bullets in a fan every 3 s
        e->fireTimer -= DT;
        if (e->fireTimer <= 0) {
            float mx = cx, my = e->y + 38;
            FireAtPlayer(mx, my, p, -15, BOSS_BULLET_SPEED);
            FireAtPlayer(mx, my, p, 0, BOSS_BULLET_SPEED);
            FireAtPlayer(mx, my, p, 15, BOSS_BULLET_SPEED);
            e->fireTimer = BOSS_FIRE_INTERVAL;
        }
        // phase 2: also dashes at the player (not right before a fan)
        if (phase2 && e->cooldown <= 0 && e->fireTimer > 1.0f) {
            e->state = E_WINDUP;
            e->stateTimer = BOSS_DASH_WINDUP;
        }
        break;
    }
    case E_WINDUP: {
        // move to the player's height while flashing "!"
        e->dir = Sign(pcx - cx);
        float targetY = Clamp(pcy - e->h / 2, BOSS_HIGH_Y, BOSS_LOW_Y);
        vy = Clamp((targetY - e->y) * 8, -400, 400);
        e->stateTimer -= DT;
        if (e->stateTimer <= 0) { e->state = E_DASH; e->stateTimer = BOSS_DASH_TIME; }
        break;
    }
    case E_DASH:
        vx = e->dir * BOSS_DASH_SPEED;
        e->stateTimer -= DT;
        if (e->stateTimer <= 0) { e->state = E_NORMAL; e->cooldown = BOSS_DASH_COOLDOWN; }
        break;
    }

    // move, and stay inside the boss room
    e->x += vx * DT;
    e->y += vy * DT;
    if (e->x < e->minX || e->x + e->w > e->maxX) {
        e->x = Clamp(e->x, e->minX, e->maxX - e->w);
        if (e->state == E_DASH) { e->state = E_NORMAL; e->cooldown = BOSS_DASH_COOLDOWN; }
    }
    e->y = Clamp(e->y, BOSS_HIGH_Y - 20, BOSS_LOW_Y);
    e->onGround = false;
}

static void UpdateEnemy(Enemy* e, Player* p)
{
    if (e->hitFlash > 0) e->hitFlash -= DT;
    if (e->cooldown > 0) e->cooldown -= DT;
    if (e->type == BOSS) { UpdateBoss(e, p); return; }

    // where is the player? (center to center)
    float dx = (p->x + PLAYER_W / 2) - (e->x + e->w / 2);
    float dy = (p->y + PLAYER_H / 2) - (e->y + e->h / 2);
    bool playerInFront = (dx > 0) == (e->dir > 0);

    // 1. decide what to do; walk = horizontal speed on the ground
    float walk = 0;
    switch (e->type) {
    case PATROLLER:
        switch (e->state) {
        case E_NORMAL:
            walk = e->dir * PATROL_SPEED;
            // the player is close in front and at the same height: get ready to charge
            if (e->cooldown <= 0 && e->onGround && playerInFront &&
                fabsf(dx) < DASH_RANGE && fabsf(dy) < 40) {
                e->state = E_WINDUP;
                e->stateTimer = DASH_WINDUP;
            }
            break;
        case E_WINDUP:
            e->stateTimer -= DT;
            if (e->stateTimer <= 0) { e->state = E_DASH; e->stateTimer = DASH_TIME; }
            break;
        case E_DASH:
            walk = e->dir * DASH_SPEED;
            e->stateTimer -= DT;
            if (e->stateTimer <= 0) { e->state = E_NORMAL; e->cooldown = DASH_COOLDOWN; }
            break;
        }
        break;

    case CHASER:
        switch (e->state) {
        case E_SLEEP:
            // ambush: wakes up and jumps out when the player comes near
            if (fabsf(dx) < WAKE_RANGE && fabsf(dy) < 120) {
                e->dir = Sign(dx);
                e->state = E_WINDUP;
                e->stateTimer = LEAP_WINDUP;
            }
            break;
        case E_NORMAL: {
            // chasers in a battle zone always chase; others only within range
            bool active = (e->zone >= 0) || fabsf(dx) < CHASE_RANGE;
            if (!active) { e->pathLen = 0; break; }

            // BFS again when the Chaser reaches a new cell, or every PLAN_INTERVAL
            int r, c;
            if (e->onGround && EnemyCell(e, &r, &c)) {
                e->planTimer -= DT;
                if (e->planTimer <= 0 || r != e->planRow || c != e->planCol) {
                    PlanPath(e, p, r, c);
                    e->planRow = r;
                    e->planCol = c;
                    e->planTimer = PLAN_INTERVAL;
                }
            }

            if (e->pathLen > 0 && e->nextMove == MOVE_JUMP) {
                // stand in the middle of the start cell, then float straight up
                float cellX = e->planCol * TILE + (TILE - e->w) / 2.0f;
                if (fabsf(e->x - cellX) > 5) {
                    e->dir = Sign(cellX - e->x);
                    walk = e->dir * CHASE_SPEED;
                } else if (e->onGround) {
                    e->x = cellX;
                    int up = e->planRow - e->nextRow;
                    e->state = E_HOP;
                    e->hopCol = e->nextCol;
                    e->hopTopY = (float)((e->nextRow + 1) * TILE);
                    e->dir = Sign((float)(e->nextCol - e->planCol));
                    e->vy = -sqrtf(2 * GRAVITY * (up * TILE + HOP_EXTRA));
                    e->onGround = false;
                }
            } else if (e->pathLen > 0) {
                // WALK or DROP: walk toward the next cell
                e->dir = Sign((float)(e->nextCol - e->planCol));
                walk = e->dir * CHASE_SPEED;
            } else {
                // no path (or already in the player's cell): go straight at the player
                if (fabsf(dx) > 4) e->dir = Sign(dx);
                walk = e->dir * CHASE_SPEED;
            }

            // leap attack: the player is close and at about the same height
            if (e->state == E_NORMAL && e->onGround && e->cooldown <= 0 &&
                fabsf(dx) < LEAP_RANGE && fabsf(dx) > 20 && fabsf(dy) < 50) {
                e->state = E_WINDUP;
                e->stateTimer = LEAP_WINDUP;
            }
            break;
        }
        case E_WINDUP:
            e->dir = Sign(dx);
            e->stateTimer -= DT;
            if (e->stateTimer <= 0) {
                e->state = E_LEAP;
                e->vx = e->dir * LEAP_SPEED_X;
                e->vy = -LEAP_SPEED_Y;
                e->onGround = false;
            }
            break;
        }
        break;

    case SHOOTER:
        // stands still and fires 1 bullet toward the player every 2 s,
        // but only when it can see the player (DDA line of sight)
        {
        bool sawBefore = e->canSee;
        bool inRange = (e->zone >= 0) || fabsf(dx) < SHOOT_RANGE;   // zone Shooters always watch
        e->canSee = inRange &&
            LineOfSight(e->x + e->w / 2, e->y + 10, p->x + PLAYER_W / 2, p->y + PLAYER_H / 2);
        if (!e->canSee) {
            if (e->state == E_WINDUP) e->state = E_NORMAL;
            if (e->fireTimer < SHOOT_WINDUP + 0.1f) e->fireTimer = SHOOT_WINDUP + 0.1f;
        } else {
            // just spotted the player: shoot soon instead of waiting the full 2 s
            if (!sawBefore && e->fireTimer > SHOOT_REACTION) e->fireTimer = SHOOT_REACTION;
            e->dir = Sign(dx);
            e->fireTimer -= DT;
            if (e->fireTimer <= SHOOT_WINDUP) e->state = E_WINDUP;
            if (e->fireTimer <= 0) {
                FireAtPlayer(e->x + e->w / 2, e->y + 10, p, 0, ENEMY_BULLET_SPEED);
                e->fireTimer = SHOOT_INTERVAL;
                e->state = E_NORMAL;
            }
        }
        }
        break;

    }

    // 2. move along X: walls, cliffs and the battle zone limits
    float hv = (e->state == E_LEAP) ? e->vx : walk;
    if (!e->onGround && e->state != E_LEAP) hv = 0;   // no walking in the air (falling in)
    if (e->state == E_HOP) {
        // move sideways only while above the target platform, and stop over it
        float targetX = e->hopCol * TILE + (TILE - e->w) / 2.0f;
        float gap = targetX - e->x;
        if (e->y + e->h <= e->hopTopY && fabsf(gap) > 1) {
            hv = Sign(gap) * HOP_SPEED;
            if (fabsf(gap) < HOP_SPEED * DT) hv = gap / DT;
        }
    }
    if (hv != 0) {
        int moveDir = Sign(hv);
        float nx = e->x + hv * DT;
        bool blocked = HitSolid(nx, e->y, e->w, e->h);
        bool limit = nx < e->minX || nx + e->w > e->maxX;
        bool cliff = e->onGround && e->state != E_LEAP && !GroundAhead(e, moveDir);
        if (cliff && e->type == CHASER && LandingBelow(e, moveDir))
            cliff = false;                              // a drop is fine, a pit is not

        if (blocked || limit || cliff) {
            if (e->type == PATROLLER) {
                e->dir = -e->dir;                       // turn around
                if (e->state == E_DASH) { e->state = E_NORMAL; e->cooldown = DASH_COOLDOWN; }
            } else if (e->state == E_LEAP) {
                e->vx = 0;                              // hit a wall in the air
            }
        } else {
            e->x = nx;
        }
    }

    // 3. gravity
    e->vy += GRAVITY * DT;
    if (e->vy > MAX_FALL) e->vy = MAX_FALL;
    e->y += e->vy * DT;
    e->onGround = false;
    if (HitSolid(e->x, e->y, e->w, e->h)) {
        if (e->vy > 0) {
            int r = (int)floorf((e->y + e->h - 1) / TILE);
            e->y = (float)(r * TILE - e->h);
            e->onGround = true;
            if (e->state == E_LEAP) {                   // landed after a leap
                e->state = E_NORMAL;
                e->vx = 0;
                e->cooldown = LEAP_COOLDOWN;
            } else if (e->state == E_HOP) {             // landed after a hop: plan again
                e->state = E_NORMAL;
                e->planTimer = 0;
            }
        } else {
            int r = (int)floorf(e->y / TILE);
            e->y = (float)((r + 1) * TILE);
        }
        e->vy = 0;
    }
    if (e->y > MAP_ROWS * TILE) e->alive = false;   // fell into a pit
}

void UpdateEnemies(Enemy* list, int count, Player* p)
{
    for (int i = 0; i < count; i++)
        if (list[i].alive) UpdateEnemy(&list[i], p);
}

static bool Overlap(float ax, float ay, int aw, int ah, float bx, float by, int bw, int bh)
{
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

void BulletsHitEnemies(Bullet* shots, int shotCount, Enemy* list, int count)
{
    for (int i = 0; i < shotCount; i++) {
        Bullet* b = &shots[i];
        if (!b->active) continue;
        for (int j = 0; j < count; j++) {
            Enemy* e = &list[j];
            if (!e->alive) continue;
            if (Overlap(b->x, b->y, BULLET_SIZE, BULLET_SIZE, e->x, e->y, e->w, e->h)) {
                e->hp -= b->damage;
                e->hitFlash = 0.1f;
                // a Shooter that is hit fires back soon (if it can see the player)
                if (e->type == SHOOTER && e->fireTimer > SHOOT_WINDUP) e->fireTimer = SHOOT_WINDUP;
                if (e->hp <= 0) e->alive = false;
                b->active = false;
                break;
            }
        }
    }
}

void EnemiesTouchPlayer(Enemy* list, int count, Player* p)
{
    for (int i = 0; i < count; i++) {
        Enemy* e = &list[i];
        if (!e->alive) continue;
        if (Overlap(p->x, p->y, PLAYER_W, PLAYER_H, e->x, e->y, e->w, e->h))
            DamagePlayer(p, 1);
    }
}

void UpdateEnemyBullets(EnemyBullet* list, int count, Player* p, float cameraX, int screenW)
{
    for (int i = 0; i < count; i++) {
        EnemyBullet* b = &list[i];
        if (!b->active) continue;
        b->x += b->vx * DT;
        b->y += b->vy * DT;
        b->life -= DT;

        int row = (int)floorf((b->y + ENEMY_BULLET_SIZE / 2) / TILE);
        int col = (int)floorf((b->x + ENEMY_BULLET_SIZE / 2) / TILE);
        if (b->life <= 0 || IsSolid(row, col) ||
            b->x < cameraX - 50 || b->x > cameraX + screenW + 50) {
            b->active = false;
            continue;
        }
        if (Overlap(b->x, b->y, ENEMY_BULLET_SIZE, ENEMY_BULLET_SIZE, p->x, p->y, PLAYER_W, PLAYER_H)) {
            DamagePlayer(p, 1);
            b->active = false;
        }
    }
}

Enemy* FindBoss(Enemy* list, int count)
{
    for (int i = 0; i < count; i++)
        if (list[i].alive && list[i].type == BOSS) return &list[i];
    return 0;
}

int CountZoneEnemies(Enemy* list, int count, int zone)
{
    int n = 0;
    for (int i = 0; i < count; i++)
        if (list[i].alive && list[i].zone == zone) n++;
    return n;
}
