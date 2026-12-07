#pragma once

// ---- Global tuning constants shared by the whole project -------------------
constexpr int   MAX_LIGHTS   = 64;

constexpr int   GRID_W       = 12;       // maze cells along x
constexpr int   GRID_D       = 12;       // maze cells along z
constexpr float CELL         = 3.0f;     // world size of one cell (metres)
constexpr float WALL_T       = 0.30f;    // wall thickness
constexpr float CORRIDOR_H   = 3.0f;     // floor -> ceiling height
constexpr float EYE_HEIGHT   = 1.6f;     // camera eye height above floor
constexpr float PLAYER_RADIUS= 0.30f;    // collision radius in xz

constexpr float FOG_DENSITY  = 0.055f;   // exponential fog density
constexpr float AMBIENT      = 0.10f;
constexpr float TEX_SCALE    = 0.55f;    // world units per texture repeat
