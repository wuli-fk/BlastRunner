#include "player.h"
#include "map.h"
#include <cmath>

Player player;

// Find 'P' in the map, put the player there and erase the mark
void InitPlayer(Player* p)
{
    float sx = 2 * TILE, sy = 12 * TILE;
    for (int r = 0; r < MAP_ROWS; r++)
        for (int c = 0; c < mapCols; c++)
            if (GetTile(r, c) == 'P') {
                sx = (float)(c * TILE + (TILE - PLAYER_W) / 2);
                sy = (float)(r * TILE + TILE - PLAYER_H);
                SetTile(r, c, '.');
            }
    p->x = p->safeX = sx;
    p->y = p->safeY = sy;
    p->vx = p->vy = 0;
    p->facing = 1;
    p->onGround = false;
    p->jumpHeld = false;
    p->hp = START_HP;
    p->invincible = 0;
}

// true if the box (x, y, w, h) overlaps any solid tile
bool HitSolid(float x, float y, int w, int h)
{
    int left = (int)floorf(x / TILE);
    int right = (int)floorf((x + w - 1) / TILE);
    int top = (int)floorf(y / TILE);
    int bottom = (int)floorf((y + h - 1) / TILE);
    for (int r = top; r <= bottom; r++)
        for (int c = left; c <= right; c++)
            if (IsSolid(r, c)) return true;
    return false;
}

void DamagePlayer(Player* p, int damage)
{
    if (p->invincible > 0 || p->hp <= 0) return;
    p->hp -= damage;
    if (p->hp < 0) p->hp = 0;
    p->invincible = INVINCIBLE_TIME;
}

void HealPlayer(Player* p, int amount)
{
    p->hp += amount;
    if (p->hp > MAX_HP) p->hp = MAX_HP;
}

void UpdatePlayer(Player* p, bool left, bool right, bool jump)
{
    if (p->invincible > 0) p->invincible -= DT;

    // 1. horizontal speed from the keys
    p->vx = 0;
    if (left) { p->vx = -MOVE_SPEED; p->facing = -1; }
    if (right) { p->vx = MOVE_SPEED; p->facing = 1; }

    // 2. jump only when standing and Space was released before
    if (jump && !p->jumpHeld && p->onGround) {
        p->vy = -JUMP_SPEED;
        p->onGround = false;
    }
    p->jumpHeld = jump;

    // 3. move along X, then push back out of walls
    p->x += p->vx * DT;
    if (HitSolid(p->x, p->y, PLAYER_W, PLAYER_H)) {
        if (p->vx > 0) {
            int c = (int)floorf((p->x + PLAYER_W - 1) / TILE);
            p->x = (float)(c * TILE - PLAYER_W);
        }
        else if (p->vx < 0) {
            int c = (int)floorf(p->x / TILE);
            p->x = (float)((c + 1) * TILE);
        }
        p->vx = 0;
    }

    // 4. gravity, move along Y, then land on the floor or hit the ceiling
    p->vy += GRAVITY * DT;
    if (p->vy > MAX_FALL) p->vy = MAX_FALL;
    p->y += p->vy * DT;
    p->onGround = false;
    if (HitSolid(p->x, p->y, PLAYER_W, PLAYER_H)) {
        if (p->vy > 0) {
            int r = (int)floorf((p->y + PLAYER_H - 1) / TILE);
            p->y = (float)(r * TILE - PLAYER_H);
            p->onGround = true;
        }
        else if (p->vy < 0) {
            int r = (int)floorf(p->y / TILE);
            p->y = (float)((r + 1) * TILE);
        }
        p->vy = 0;
    }
    if (p->onGround) { p->safeX = p->x; p->safeY = p->y; }

    // 5. fell into a pit: lose 1 HP and go back to the last safe place
    if (p->y > MAP_ROWS * TILE) {
        p->hp -= 1;
        if (p->hp < 0) p->hp = 0;
        p->x = p->safeX - 16 * p->facing;   // step back from the edge
        p->y = p->safeY;
        p->vx = p->vy = 0;
        p->invincible = INVINCIBLE_TIME;
        if (HitSolid(p->x, p->y, PLAYER_W, PLAYER_H)) p->x = p->safeX;
    }
}