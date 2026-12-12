#pragma once
// weapon module: weapons, ammunition and bullets
#include "player.h"

enum { PISTOL = 0, SHOTGUN = 1, MACHINE_GUN = 2, WEAPON_COUNT = 3 };

struct WeaponInfo {
    int damage;       // damage of one bullet
    int bullets;      // bullets per shot
    float interval;   // seconds between shots
    float range;      // px a bullet can fly
    int maxAmmo;      // -1 = unlimited
};

struct WeaponState {
    bool owned[WEAPON_COUNT];
    int ammo[WEAPON_COUNT];
    int current;
    float cooldown;   // seconds until the next shot
};

struct Bullet {
    float x, y, vx, vy;
    float traveled, range;
    int damage;
    bool active;
};

const int MAX_BULLETS = 100;
const float BULLET_SPEED = 500.0f;
const int BULLET_SIZE = 6;

extern WeaponInfo weaponInfo[WEAPON_COUNT];
extern WeaponState weapons;
extern Bullet bullets[MAX_BULLETS];

void ResetWeapons(WeaponState* w);
void GiveWeapon(WeaponState* w, int type);
void SelectWeapon(WeaponState* w, int type);
void RefillAmmo(WeaponState* w);
void UpdateWeapon(WeaponState* w, Player* p, bool shoot);
void ClearBullets();
void UpdateBullets(float cameraX, int screenW);