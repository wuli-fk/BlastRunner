#pragma once
// player module: movement, gravity, jumping, tile collision and HP

const float DT = 0.033f;          // fixed time step (one timer tick)
const float GRAVITY = 1800.0f;    // px/s^2
const float JUMP_SPEED = 650.0f;  // px/s, jump height about 3.3 tiles
const float MOVE_SPEED = 200.0f;  // px/s
const float MAX_FALL = 900.0f;    // px/s
const int PLAYER_W = 24;
const int PLAYER_H = 30;
const int START_HP = 3;
const int MAX_HP = 5;
const float INVINCIBLE_TIME = 1.0f;

struct Player {
    float x, y;          // top-left corner in world pixels
    float vx, vy;        // velocity
    float safeX, safeY;  // last place the player stood on the ground
    int facing;          // 1 = right, -1 = left
    bool onGround;
    bool jumpHeld;       // Space must be released before the next jump
    int hp;
    float invincible;    // seconds left without taking damage
};

extern Player player;

void InitPlayer(Player* p);
void UpdatePlayer(Player* p, bool left, bool right, bool jump);
void DamagePlayer(Player* p, int damage);
void HealPlayer(Player* p, int amount);
bool HitSolid(float x, float y, int w, int h);