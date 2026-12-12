#include "map.h"
#include <fstream>
#include <string>
#include <cmath>

char tileMap[MAP_ROWS][MAP_MAX_COLS];
int mapCols = 0;

// Read the first MAP_ROWS lines of the level file into the 2D array map
// (the array is passed in as a pointer; cols receives the level width)
bool LoadMap(const char* filename, char map[][MAP_MAX_COLS], int* cols)
{
    std::ifstream fin(filename);
    if (!fin) return false;

    std::string line;
    *cols = 0;
    for (int r = 0; r < MAP_ROWS; r++) {
        if (!std::getline(fin, line)) return false;
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);

        int len = (int)line.size();
        if (len > MAP_MAX_COLS) len = MAP_MAX_COLS;
        for (int c = 0; c < MAP_MAX_COLS; c++)
            map[r][c] = (c < len) ? line[c] : '.';
        if (len > *cols) *cols = len;
    }
    return true;
}

char GetTile(int row, int col)
{
    if (col < 0 || col >= mapCols) return '#';   // left and right ends are walls
    if (row < 0 || row >= MAP_ROWS) return '.';  // above the map / inside a pit
    return tileMap[row][col];
}

void SetTile(int row, int col, char t)
{
    if (row < 0 || row >= MAP_ROWS || col < 0 || col >= mapCols) return;
    tileMap[row][col] = t;
}

bool IsSolid(int row, int col)
{
    char t = GetTile(row, col);
    return t == '#' || t == '=' || t == 'X' || t == 'x';   // X, x = cracked block
}

void MoveCamera(float* cameraX, float targetX, float maxStep, int screenW)
{
    float d = targetX - *cameraX;
    if (d > maxStep)  d = maxStep;
    if (d < -maxStep) d = -maxStep;
    *cameraX += d;

    float maxX = (float)(mapCols * TILE - screenW);
    if (*cameraX > maxX) *cameraX = maxX;
    if (*cameraX < 0) *cameraX = 0;
}

// DDA: step from one tile to the next along the ray. tMaxX / tMaxY are the
// distances to the next vertical / horizontal grid line; every step goes to
// whichever is closer, so each tile on the ray is visited exactly once.
float RayDistance(float x, float y, float dx, float dy, float maxDist)
{
    int col = (int)floorf(x / TILE);
    int row = (int)floorf(y / TILE);
    if (IsSolid(row, col)) return 0;

    int stepX = (dx > 0) ? 1 : -1;
    int stepY = (dy > 0) ? 1 : -1;
    const float BIG = 1e30f;
    float tDeltaX = (dx != 0) ? TILE / fabsf(dx) : BIG;   // ray length to cross one tile in x
    float tDeltaY = (dy != 0) ? TILE / fabsf(dy) : BIG;
    float tMaxX = BIG, tMaxY = BIG;
    if (dx > 0) tMaxX = ((col + 1) * TILE - x) / dx;
    if (dx < 0) tMaxX = (col * TILE - x) / dx;
    if (dy > 0) tMaxY = ((row + 1) * TILE - y) / dy;
    if (dy < 0) tMaxY = (row * TILE - y) / dy;

    while (true) {
        float t;
        if (tMaxX < tMaxY) { t = tMaxX; tMaxX += tDeltaX; col += stepX; }
        else               { t = tMaxY; tMaxY += tDeltaY; row += stepY; }
        if (t >= maxDist) return maxDist;
        if (IsSolid(row, col)) return t;
    }
}

bool LineOfSight(float x1, float y1, float x2, float y2)
{
    float dx = x2 - x1, dy = y2 - y1;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 1) return true;
    return RayDistance(x1, y1, dx / len, dy / len, len) >= len;
}
