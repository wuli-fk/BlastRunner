#pragma once
// map module: tile map loaded from a level file

const int TILE = 32;           // one tile is 32 x 32 px
const int MAP_ROWS = 15;       // 15 rows = 480 px high
const int MAP_MAX_COLS = 300;  // longest level allowed

extern char tileMap[MAP_ROWS][MAP_MAX_COLS];
extern int mapCols;            // real width of the loaded level

bool LoadMap(const char* filename, char map[][MAP_MAX_COLS], int* cols);
char GetTile(int row, int col);
void SetTile(int row, int col, char t);
bool IsSolid(int row, int col);   // '#', '=', and cracked blocks 'X' / 'x'

// scrolling camera: move *cameraX toward targetX, at most maxStep px,
// and keep the screen inside the map
void MoveCamera(float* cameraX, float targetX, float maxStep, int screenW);

// DDA ray casting on the tile grid (Amanatides & Woo):
// distance from (x, y) along the unit direction (dx, dy) to the first solid tile,
// or maxDist if nothing is hit before that
float RayDistance(float x, float y, float dx, float dy, float maxDist);

// true if no solid tile lies on the straight line between the two points
bool LineOfSight(float x1, float y1, float x2, float y2);
