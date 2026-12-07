#pragma once

#include "Config.h"

#include <glm/glm.hpp>
#include <vector>
#include <cstdint>

// A single fluorescent ceiling light (point light + emissive fixture quad).
struct Light {
    glm::vec3 position;
    glm::vec3 color;
    float linear    = 0.0f;
    float quadratic = 0.0f;
    float intensity = 1.0f;   // animated (flicker / broken) each frame
    int   kind      = 0;      // 0 = steady, 1 = flicker, 2 = broken(dark)
    float phase     = 0.0f;   // random phase for flicker
};

// CPU-side geometry: interleaved position(3)+normal(3) vertices + indices.
struct MeshData {
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
};

// Procedurally generated, randomly laid out backrooms maze.
//
// Layout: a perfect maze (randomised depth-first spanning tree) over a grid of
// cells. The floor is a continuous heightfield: flat, then a gentle uphill
// ramp, then a flat plateau — so there is both flat ground and a downhill /
// uphill. The whole map is enclosed by boundary walls and every corridor is
// walkable and connected.
class Maze
{
public:
    void generate(uint32_t seed);

    // world-space floor height at (x, z)
    float heightAt(float x, float z) const;

    // push a circle (player) out of any wall; mutates (x,z), keeps y separate
    void collideCircle(glm::vec2& p, float radius) const;

    // world size in the xz plane
    glm::vec2 worldSize() const { return glm::vec2(GRID_W * CELL, GRID_D * CELL); }

    // unit directions (in xz) toward open neighbours of a cell (no wall)
    std::vector<glm::vec2> openDirections(int cx, int cz) const;

    // spawn point (centre of cell (0,0) at eye height)
    glm::vec3 spawnPoint() const;

    // animate flicker / broken lights and refresh fixture emissive colours
    void updateLights(float time);

    // data
    std::vector<glm::vec4> wallXZ;   // wall footprints: (minX, minZ, maxX, maxZ)
    std::vector<Light>     lights;
    MeshData floorMesh, ceilMesh, wallMesh, lightMesh;
    uint32_t seed = 0;

    // heightfield parameters (computed in generate)
    float rampStart = 0.0f;
    float rampEnd   = 0.0f;
    float totalRise = 0.0f;

private:
    std::vector<std::vector<bool>> hwall; // [GRID_W][GRID_D+1]
    std::vector<std::vector<bool>> vwall; // [GRID_W+1][GRID_D]

    void carveMaze(uint32_t seed);
    void buildWalls();
    void buildFloorCeiling();
    void buildLights(uint32_t seed);

    void addBox(MeshData& m, const glm::vec3& mn, const glm::vec3& mx);
    void addQuad(MeshData& m, const glm::vec3& p0, const glm::vec3& p1,
                 const glm::vec3& p2, const glm::vec3& p3,
                 const glm::vec3& n, const glm::vec3& c);
};
