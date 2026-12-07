#include "Maze.h"

#include <random>
#include <cmath>
#include <algorithm>
#include <cstring>

namespace {
// simple irregular flicker: two beating sine waves create a "buzzing" feel
float flickerIntensity(float time, float phase)
{
    float a = 0.5f + 0.5f * std::sin(time * 21.0f + phase);
    float b = 0.5f + 0.5f * std::sin(time * 9.0f  + phase * 2.1f);
    if (a < 0.34f) return 0.04f;
    if (b < 0.22f) return 0.30f;
    return 1.0f;
}
}

void Maze::generate(uint32_t s)
{
    seed = s;

    // ---- heightfield parameters: flat -> uphill ramp -> flat plateau --------
    // The ramp only depends on x, so corridors running +-x slope while
    // corridors running +-z stay level (they are the "flat ground").
    rampStart = CELL * 4.0f;                 // 12
    rampEnd   = CELL * 8.0f;                 // 24
    totalRise = 2.4f;

    carveMaze(s);
    buildWalls();
    buildFloorCeiling();
    buildLights(s);
}

float Maze::heightAt(float x, float z) const
{
    (void)z;
    if (x <= rampStart) return 0.0f;
    if (x >= rampEnd)   return totalRise;
    return totalRise * (x - rampStart) / (rampEnd - rampStart);
}

std::vector<glm::vec2> Maze::openDirections(int cx, int cz) const
{
    std::vector<glm::vec2> out;
    if (cx + 1 < GRID_W && !vwall[cx + 1][cz]) out.push_back(glm::vec2( 1, 0)); // east
    if (cx - 1 >= 0     && !vwall[cx][cz])     out.push_back(glm::vec2(-1, 0)); // west
    if (cz + 1 < GRID_D && !hwall[cx][cz + 1]) out.push_back(glm::vec2( 0, 1)); // north
    if (cz - 1 >= 0     && !hwall[cx][cz])     out.push_back(glm::vec2( 0,-1)); // south
    return out;
}

glm::vec3 Maze::spawnPoint() const
{
    float x = (0 + 0.5f) * CELL;
    float z = (0 + 0.5f) * CELL;
    return glm::vec3(x, heightAt(x, z) + EYE_HEIGHT, z);
}

// ---------------------------------------------------------------------------
// Perfect maze (randomised depth-first spanning tree) -> connected, branchy.
// ---------------------------------------------------------------------------
void Maze::carveMaze(uint32_t s)
{
    hwall.assign(GRID_W, std::vector<bool>(GRID_D + 1, true));
    vwall.assign(GRID_W + 1, std::vector<bool>(GRID_D, true));

    std::mt19937 rng(s);
    std::vector<std::vector<bool>> visited(GRID_W, std::vector<bool>(GRID_D, false));

    struct Cell { int x, z; };
    std::vector<Cell> stack;
    stack.reserve(GRID_W * GRID_D);

    auto push = [&](int x, int z) { visited[x][z] = true; stack.push_back({x, z}); };
    push(0, 0);

    const int dx[4] = {1, -1, 0, 0};
    const int dz[4] = {0, 0, 1, -1};

    while (!stack.empty()) {
        Cell c = stack.back();

        int options[4], n = 0;
        for (int d = 0; d < 4; ++d) {
            int nx = c.x + dx[d], nz = c.z + dz[d];
            if (nx >= 0 && nx < GRID_W && nz >= 0 && nz < GRID_D && !visited[nx][nz])
                options[n++] = d;
        }

        if (n == 0) { stack.pop_back(); continue; }

        int d = options[rng() % n];
        int nx = c.x + dx[d], nz = c.z + dz[d];

        // knock down the wall between current cell and the chosen neighbour
        if (d == 0)       vwall[c.x + 1][c.z] = false;   // east
        else if (d == 1)  vwall[c.x][c.z]     = false;   // west
        else if (d == 2)  hwall[c.x][c.z + 1] = false;   // north (+z)
        else              hwall[c.x][c.z]     = false;   // south (-z)

        push(nx, nz);
    }
}

// ---------------------------------------------------------------------------
// Wall AABBs (collision) + wall box geometry (render).
// ---------------------------------------------------------------------------
void Maze::buildWalls()
{
    wallXZ.clear();
    wallMesh.vertices.clear();
    wallMesh.indices.clear();

    const float hMin = -6.0f;
    const float hMax = totalRise + CORRIDOR_H + 6.0f;

    for (int j = 0; j < GRID_W; ++j) {
        for (int k = 0; k <= GRID_D; ++k) {
            if (!hwall[j][k]) continue;
            float x0 = j * CELL, x1 = (j + 1) * CELL;
            float z  = k * CELL;
            glm::vec4 aabb(x0, z - WALL_T * 0.5f, x1, z + WALL_T * 0.5f);
            wallXZ.push_back(aabb);
            addBox(wallMesh, glm::vec3(x0, hMin, aabb.y), glm::vec3(x1, hMax, aabb.w));
        }
    }

    for (int j = 0; j <= GRID_W; ++j) {
        for (int k = 0; k < GRID_D; ++k) {
            if (!vwall[j][k]) continue;
            float z0 = k * CELL, z1 = (k + 1) * CELL;
            float x  = j * CELL;
            glm::vec4 aabb(x - WALL_T * 0.5f, z0, x + WALL_T * 0.5f, z1);
            wallXZ.push_back(aabb);
            addBox(wallMesh, glm::vec3(aabb.x, hMin, z0), glm::vec3(aabb.z, hMax, z1));
        }
    }
}

// ---------------------------------------------------------------------------
// Floor / ceiling heightfield meshes.
// ---------------------------------------------------------------------------
void Maze::buildFloorCeiling()
{
    floorMesh.vertices.clear();
    floorMesh.indices.clear();
    ceilMesh.vertices.clear();
    ceilMesh.indices.clear();

    const float step = 1.0f;
    const glm::vec2 size = worldSize();
    const int nx = (int)(size.x / step) + 1;
    const int nz = (int)(size.y / step) + 1;

    auto slopeAt = [&](float x) {
        return (x >= rampStart && x <= rampEnd) ? totalRise / (rampEnd - rampStart) : 0.0f;
    };

    auto buildGrid = [&](MeshData& m, bool ceiling) {
        m.vertices.reserve((size_t)nx * nz * 9);
        m.indices.reserve((size_t)(nx - 1) * (nz - 1) * 6);

        for (int i = 0; i < nx; ++i) {
            for (int j = 0; j < nz; ++j) {
                float x = i * step, z = j * step;
                float h = heightAt(x, z);
                float s = slopeAt(x);
                glm::vec3 p(x, h, z);
                glm::vec3 n;
                if (ceiling) { p.y += CORRIDOR_H; n = glm::normalize(glm::vec3(s, -1.0f, 0.0f)); }
                else         { n = glm::normalize(glm::vec3(-s, 1.0f, 0.0f)); }

                m.vertices.insert(m.vertices.end(), { p.x, p.y, p.z, n.x, n.y, n.z, 1.0f, 1.0f, 1.0f });
            }
        }

        for (int i = 0; i < nx - 1; ++i) {
            for (int j = 0; j < nz - 1; ++j) {
                unsigned a = (unsigned)(i * nz + j);
                unsigned b = (unsigned)((i + 1) * nz + j);
                unsigned c = (unsigned)((i + 1) * nz + j + 1);
                unsigned d = (unsigned)(i * nz + j + 1);
                unsigned idx[6] = { a, b, c, a, c, d };
                m.indices.insert(m.indices.end(), idx, idx + 6);
            }
        }
    };

    buildGrid(floorMesh, false);
    buildGrid(ceilMesh, true);
}

// ---------------------------------------------------------------------------
// Fluorescent ceiling lights (regular grid) + emissive fixture quads.
// ---------------------------------------------------------------------------
void Maze::buildLights(uint32_t s)
{
    lights.clear();
    lightMesh.vertices.clear();
    lightMesh.indices.clear();

    std::mt19937 rng(s ^ 0x9E3779B9u);

    for (int cx = 0; cx < GRID_W; ++cx) {
        for (int cz = 0; cz < GRID_D; ++cz) {
            if (cx % 2 != 0 || cz % 2 != 0) continue; // every 2nd cell -> 6x6 = 36 lights

            float x = (cx + 0.5f) * CELL;
            float z = (cz + 0.5f) * CELL;
            float floorY = heightAt(x, z);

            Light L;
            L.position  = glm::vec3(x, floorY + CORRIDOR_H - 0.6f, z);
            L.color     = glm::vec3(1.0f, 0.96f, 0.82f);   // warm fluorescent white
            L.linear    = 0.28f;
            L.quadratic = 0.32f;
            L.intensity = 1.0f;
            L.kind      = 0;

            // low-horror: one dark/broken light + a few flickering lights
            if (cx == 4 && cz == 4)                                   L.kind = 2; // broken
            else if ((cx == 8 && cz == 2) || (cx == 2 && cz == 8) || (cx == 6 && cz == 6)) L.kind = 1; // flicker

            L.phase = (float)(rng() % 628) / 100.0f;
            lights.push_back(L);

            // fixture quad just under the ceiling (emissive, colour animated)
            float fy = floorY + CORRIDOR_H - 0.08f;
            float hx = 0.55f, hz = 0.22f;
            glm::vec3 n(0, -1, 0);
            glm::vec3 c = L.color; // base emissive colour (intensity applied per-frame)
            addQuad(lightMesh,
                    glm::vec3(x - hx, fy, z - hz), glm::vec3(x + hx, fy, z - hz),
                    glm::vec3(x + hx, fy, z + hz), glm::vec3(x - hx, fy, z + hz),
                    n, c);
        }
    }
}

// Animate flicker / broken lights and write the resulting colour into the
// light-mesh vertex colours (emissive fixtures dim together with their light).
void Maze::updateLights(float time)
{
    for (size_t i = 0; i < lights.size(); ++i) {
        Light& L = lights[i];

        float intensity = 1.0f;
        if      (L.kind == 2) intensity = 0.0f;                          // broken -> dark
        else if (L.kind == 1) intensity = flickerIntensity(time, L.phase);
        L.intensity = intensity;

        // fixture emissive colour follows the light intensity
        glm::vec3 c = L.color * intensity;
        if (L.kind == 2) c = glm::vec3(0.03f, 0.03f, 0.025f);

        size_t base = i * 4; // each light quad is exactly 4 vertices
        for (int v = 0; v < 4; ++v) {
            float* col = &lightMesh.vertices[(base + v) * 9 + 6];
            col[0] = c.x; col[1] = c.y; col[2] = c.z;
        }
    }
}

// ---------------------------------------------------------------------------
// Circle (player) vs wall AABB collision in the xz plane.
// ---------------------------------------------------------------------------
void Maze::collideCircle(glm::vec2& p, float radius) const
{
    const float rr = radius * radius;

    for (const glm::vec4& w : wallXZ) {
        float minX = w.x, minZ = w.y, maxX = w.z, maxZ = w.w;

        float cx = std::clamp(p.x, minX, maxX);
        float cz = std::clamp(p.y, minZ, maxZ);
        float dx = p.x - cx, dz = p.y - cz;
        float d2 = dx * dx + dz * dz;

        if (d2 >= rr) continue;

        if (d2 > 1e-9f) {
            float d = std::sqrt(d2);
            float nx = dx / d, nz = dz / d;
            p.x = cx + nx * (radius + 1e-4f);
            p.y = cz + nz * (radius + 1e-4f);
        } else {
            // centre ended up inside the wall footprint: push out along the
            // axis of least penetration
            float penX = std::min(p.x - minX, maxX - p.x);
            float penZ = std::min(p.y - minZ, maxZ - p.y);
            if (penX < penZ) p.x = (p.x - minX < maxX - p.x) ? (minX - radius) : (maxX + radius);
            else             p.y = (p.y - minZ < maxZ - p.y) ? (minZ - radius) : (maxZ + radius);
        }
    }

    // safety clamp inside the world bounds (boundary walls also enforce this)
    glm::vec2 sz = worldSize();
    p.x = std::clamp(p.x, radius, sz.x - radius);
    p.y = std::clamp(p.y, radius, sz.y - radius);
}

// ---------------------------------------------------------------------------
// Geometry helpers. Vertex layout: pos(3) + normal(3) + colour(3).
// ---------------------------------------------------------------------------
void Maze::addQuad(MeshData& m, const glm::vec3& p0, const glm::vec3& p1,
                   const glm::vec3& p2, const glm::vec3& p3,
                   const glm::vec3& n, const glm::vec3& c)
{
    unsigned base = (unsigned)(m.vertices.size() / 9);
    auto push = [&](const glm::vec3& p) {
        m.vertices.insert(m.vertices.end(),
                          { p.x, p.y, p.z, n.x, n.y, n.z, c.x, c.y, c.z });
    };
    push(p0); push(p1); push(p2); push(p3);
    unsigned idx[6] = { base, base + 1, base + 2, base, base + 2, base + 3 };
    m.indices.insert(m.indices.end(), idx, idx + 6);
}

void Maze::addBox(MeshData& m, const glm::vec3& mn, const glm::vec3& mx)
{
    const glm::vec3 c[8] = {
        {mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, {mn.x, mn.y, mx.z},
        {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z}
    };
    const glm::vec3 white(1.0f);

    addQuad(m, c[1], c[5], c[6], c[2], glm::vec3( 1, 0, 0), white); // +X
    addQuad(m, c[0], c[3], c[7], c[4], glm::vec3(-1, 0, 0), white); // -X
    addQuad(m, c[4], c[7], c[6], c[5], glm::vec3( 0, 1, 0), white); // +Y
    addQuad(m, c[0], c[1], c[2], c[3], glm::vec3( 0,-1, 0), white); // -Y
    addQuad(m, c[3], c[2], c[6], c[7], glm::vec3( 0, 0, 1), white); // +Z
    addQuad(m, c[1], c[0], c[4], c[5], glm::vec3( 0, 0,-1), white); // -Z
}
