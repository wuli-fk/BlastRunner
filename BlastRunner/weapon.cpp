#include "weapon.h"
#include "map.h"
#include <cmath>

//                          damage bullets interval range maxAmmo
WeaponInfo weaponInfo[WEAPON_COUNT] = {
    { 1, 1, 0.4f, 800.0f, -1 },   // pistol
    { 1, 5, 0.9f, 250.0f, 12 },   // shotgun, 5 bullets 7.5 degrees apart
    { 2, 1, 0.1f, 800.0f, 60 },   // machine gun
};
WeaponState weapons;
Bullet bullets[MAX_BULLETS];

void ResetWeapons(WeaponState* w)
{
    for (int i = 0; i < WEAPON_COUNT; i++) {
        w->owned[i] = false;
        w->ammo[i] = 0;
    }
    w->owned[PISTOL] = true;
    w->ammo[PISTOL] = -1;
    w->current = PISTOL;
    w->cooldown = 0;
}

// picking up a weapon you already have only refills its ammunition
void GiveWeapon(WeaponState* w, int type)
{
    bool isNew = !w->owned[type];
    w->owned[type] = true;
    w->ammo[type] = weaponInfo[type].maxAmmo;
    if (isNew) w->current = type;
}

void SelectWeapon(WeaponState* w, int type)
{
    if (type < 0 || type >= WEAPON_COUNT) return;
    if (!w->owned[type]) return;
    if (w->ammo[type] == 0) return;
    w->current = type;
}

void RefillAmmo(WeaponState* w)
{
    if (w->owned[SHOTGUN])     w->ammo[SHOTGUN] = weaponInfo[SHOTGUN].maxAmmo;
    if (w->owned[MACHINE_GUN]) w->ammo[MACHINE_GUN] = weaponInfo[MACHINE_GUN].maxAmmo;
}

static void AddBullet(float x, float y, float vx, float vy, float range, int damage)
{
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!bullets[i].active) {
            bullets[i].x = x;  bullets[i].y = y;
            bullets[i].vx = vx; bullets[i].vy = vy;
            bullets[i].traveled = 0;
            bullets[i].range = range;
            bullets[i].damage = damage;
            bullets[i].active = true;
            return;
        }
    }
}

void UpdateWeapon(WeaponState* w, Player* p, bool shoot)
{
    if (w->cooldown > 0) w->cooldown -= DT;
    if (!shoot || w->cooldown > 0) return;

    WeaponInfo* info = &weaponInfo[w->current];
    // bullets start at the player's center, so an enemy touching the player is hit too
    float gx = p->x + (PLAYER_W - BULLET_SIZE) / 2.0f;
    float gy = p->y + 15;

    for (int i = 0; i < info->bullets; i++) {
        // fan: -15, -7.5, 0, 7.5, 15 degrees for the shotgun
        float deg = (i - (info->bullets - 1) / 2.0f) * 7.5f;
        float rad = deg * 3.14159265f / 180.0f;
        float vx = p->facing * BULLET_SPEED * cosf(rad);
        float vy = BULLET_SPEED * sinf(rad);
        AddBullet(gx, gy, vx, vy, info->range, info->damage);
    }
    w->cooldown = info->interval;

    if (info->maxAmmo > 0) {
        w->ammo[w->current]--;
        if (w->ammo[w->current] <= 0) {
            w->ammo[w->current] = 0;
            w->current = PISTOL;   // out of ammo: back to the pistol
        }
    }
}

void ClearBullets()
{
    for (int i = 0; i < MAX_BULLETS; i++) bullets[i].active = false;
}

void UpdateBullets(float cameraX, int screenW)
{
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet* b = &bullets[i];
        if (!b->active) continue;
        b->x += b->vx * DT;
        b->y += b->vy * DT;
        b->traveled += BULLET_SPEED * DT;

        int row = (int)floorf((b->y + BULLET_SIZE / 2) / TILE);
        int col = (int)floorf((b->x + BULLET_SIZE / 2) / TILE);
        if (IsSolid(row, col)) {                                  // hit a wall
            // a cracked block breaks after two hits: X -> x -> gone
            char t = GetTile(row, col);
            if (t == 'X') SetTile(row, col, 'x');
            if (t == 'x') SetTile(row, col, '.');
            b->active = false;
        }
        if (b->traveled > b->range) b->active = false;            // out of range
        if (b->x < cameraX - 20 || b->x > cameraX + screenW + 20) // left the screen
            b->active = false;
    }
}