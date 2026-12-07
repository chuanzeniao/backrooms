#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "Config.h"
#include "Shader.h"
#include "Camera.h"
#include "Maze.h"
#include "TextureGen.h"

#include <vector>
#include <string>
#include <iostream>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <random>
#include <filesystem>
#include <chrono>

namespace fs = std::filesystem;

// ---------------------------------------------------------------------------
// GPU mesh wrapper (vertex layout: pos(3) + normal(3) + colour(3))
// ---------------------------------------------------------------------------
struct GLMesh {
    unsigned vao = 0, vbo = 0, ebo = 0, count = 0;

    void upload(const MeshData& m, bool dynamicColors = false) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glBindVertexArray(vao);

        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        GLenum usage = dynamicColors ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW;
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m.vertices.size() * sizeof(float)),
                     m.vertices.data(), usage);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(m.indices.size() * sizeof(unsigned)),
                     m.indices.data(), GL_STATIC_DRAW);

        const size_t stride = 9 * sizeof(float);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, (GLsizei)stride, (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, (GLsizei)stride, (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, (GLsizei)stride, (void*)(6 * sizeof(float)));

        count = (unsigned)m.indices.size();
        glBindVertexArray(0);
    }

    void reupload(const MeshData& m) {
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(m.vertices.size() * sizeof(float)),
                        m.vertices.data());
    }

    void draw() const {
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    void destroy() {
        if (vao) glDeleteVertexArrays(1, &vao);
        if (vbo) glDeleteBuffers(1, &vbo);
        if (ebo) glDeleteBuffers(1, &ebo);
    }
};

// ---------------------------------------------------------------------------
// Build a flat-coloured triangle-list mesh from 2D (x,z) vertex pairs.
// Reuses the 9-float layout (pos + normal + colour) of the main scene, so the
// minimap can be drawn with the SAME shader path (proven to work).
// ---------------------------------------------------------------------------
static MeshData makeFlatMesh(const std::vector<float>& xy, const glm::vec3& color)
{
    MeshData m;
    size_t n = xy.size() / 2;
    for (size_t i = 0; i < n; ++i) {
        float x = xy[i * 2], z = xy[i * 2 + 1];
        m.vertices.insert(m.vertices.end(),
                          { x, z, 0.0f, 0.0f, 1.0f, 0.0f, color.r, color.g, color.b });
        m.indices.push_back((unsigned)i);
    }
    return m;
}

// ---------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------
static std::vector<std::string> shaderBases;
static std::string exeDir;

static std::string findFile(const std::string& sub)
{
    for (const auto& base : shaderBases) {
        std::string p = base + "/" + sub;
        std::ifstream f(p, std::ios::binary);
        if (f.good()) return p;
    }
    return sub;
}

static unsigned uploadTexture(const TextureGen::Image& img, int w, int h)
{
    unsigned tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, img.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return tex;
}

static void saveScreenshot(const std::string& path, int w, int h)
{
    std::vector<unsigned char> pixels((size_t)w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    // flip vertically (GL origin is bottom-left)
    std::vector<unsigned char> flipped((size_t)w * h * 3);
    for (int y = 0; y < h; ++y)
        std::memcpy(&flipped[(size_t)y * w * 3], &pixels[(size_t)(h - 1 - y) * w * 3], (size_t)w * 3);

    stbi_write_png(path.c_str(), w, h, 3, flipped.data(), w * 3);
    std::cout << "saved " << path << "\n";
}

// ---------------------------------------------------------------------------
// input state
// ---------------------------------------------------------------------------
struct Input {
    bool fwd = false, back = false, left = false, right = false, sprint = false;
    bool toggleMinimap = false;
    bool shot = false;
};

static Input g_input;
static bool g_minimapOn = true;

static void keyCallback(GLFWwindow*, int key, int, int action, int)
{
    bool down = (action == GLFW_PRESS || action == GLFW_REPEAT);
    switch (key) {
        case GLFW_KEY_W: g_input.fwd = down; break;
        case GLFW_KEY_S: g_input.back = down; break;
        case GLFW_KEY_A: g_input.left = down; break;
        case GLFW_KEY_D: g_input.right = down; break;
        case GLFW_KEY_LEFT_SHIFT:
        case GLFW_KEY_RIGHT_SHIFT: g_input.sprint = down; break;
        case GLFW_KEY_M:
            if (action == GLFW_PRESS) g_input.toggleMinimap = true;
            break;
        case GLFW_KEY_F12:
            if (action == GLFW_PRESS) g_input.shot = true;
            break;
        default: break;
    }
}

// ---------------------------------------------------------------------------
// tour / capture mode
// ---------------------------------------------------------------------------
struct ViewPoint {
    glm::vec3 pos;
    float yaw, pitch;
    std::string label;
};

static std::vector<std::pair<int,int>> bfsOrder(const Maze& maze)
{
    std::vector<std::vector<bool>> seen(GRID_W, std::vector<bool>(GRID_D, false));
    std::vector<std::pair<int,int>> order;
    std::vector<std::pair<int,int>> queue;
    queue.push_back({0, 0}); seen[0][0] = true;

    for (size_t h = 0; h < queue.size(); ++h) {
        auto [cx, cz] = queue[h];
        order.push_back({cx, cz});
        for (auto d : maze.openDirections(cx, cz)) {
            int nx = cx + (int)std::round(d.x);
            int nz = cz + (int)std::round(d.y);
            if (!seen[nx][nz]) { seen[nx][nz] = true; queue.push_back({nx, nz}); }
        }
    }
    return order;
}

static std::vector<ViewPoint> buildTour(const Maze& maze)
{
    std::vector<ViewPoint> vps;
    auto add = [&](int cx, int cz, glm::vec2 dir, float pitch, const std::string& label) {
        float x = (cx + 0.5f) * CELL;
        float z = (cz + 0.5f) * CELL;
        float y = maze.heightAt(x, z) + EYE_HEIGHT;
        float yaw = glm::degrees(std::atan2(dir.y, dir.x));
        vps.push_back({ glm::vec3(x, y, z), yaw, pitch, label });
    };

    auto order = bfsOrder(maze);
    auto pick = [&](size_t frac) { // cell at fraction of BFS order
        size_t i = order.size() * frac / 4;
        if (i >= order.size()) i = order.size() - 1;
        return order[i];
    };

    // helper: look from a cell toward its first open neighbour
    auto lookOpen = [&](int cx, int cz) {
        auto d = maze.openDirections(cx, cz);
        return d.empty() ? glm::vec2(1, 0) : d[0];
    };

    // 1) start room
    {
        auto p = order[0];
        add(p.first, p.second, lookOpen(p.first, p.second), 0.0f, "start_room");
    }
    // 2-4) spread across the maze (different areas)
    for (size_t frac = 1; frac <= 3; ++frac) {
        auto p = pick(frac);
        add(p.first, p.second, lookOpen(p.first, p.second), 0.0f, "area_" + std::to_string(frac));
    }
    // 5) uphill ramp: stand near the ramp start, look +x (up the slope)
    {
        for (int cz = 0; cz < GRID_D; ++cz) {
            int cx = 4; // x = 13.5, just past the ramp start (x = 12)
            auto d = maze.openDirections(cx, cz);
            if (std::find(d.begin(), d.end(), glm::vec2(1, 0)) != d.end()) {
                add(cx, cz, glm::vec2(1, 0), 4.0f, "uphill");
                break;
            }
        }
    }
    // 6) downhill ramp: stand on the plateau, look -x (down the slope)
    {
        for (int cz = 0; cz < GRID_D; ++cz) {
            int cx = 8; // x = 25.5, on the plateau past the ramp end (x = 24)
            auto d = maze.openDirections(cx, cz);
            if (std::find(d.begin(), d.end(), glm::vec2(-1, 0)) != d.end()) {
                add(cx, cz, glm::vec2(-1, 0), -4.0f, "downhill");
                break;
            }
        }
    }
    // 7) dark corridor (broken light at cell (4,4))
    add(4, 4, lookOpen(4, 4), 0.0f, "dark_corridor");
    // 8) flickering light area (cell (8,2))
    add(8, 2, lookOpen(8, 2), 0.0f, "flicker_area");
    // 9) another corridor for a junction view
    {
        auto p = pick(2);
        add(p.first, p.second, lookOpen(p.first, p.second), 0.0f, "junction");
    }

    return vps;
}

// ---------------------------------------------------------------------------
// rendering
// ---------------------------------------------------------------------------
struct LightsUniforms {
    std::vector<float> pos, col, lin, quad, intensity;
    void build(const Maze& maze) {
        pos.clear(); col.clear(); lin.clear(); quad.clear(); intensity.clear();
        for (const auto& L : maze.lights) {
            pos.insert(pos.end(), { L.position.x, L.position.y, L.position.z });
            col.insert(col.end(), { L.color.x, L.color.y, L.color.z });
            lin.push_back(L.linear);
            quad.push_back(L.quadratic);
            intensity.push_back(L.intensity);
        }
    }
};

int main(int argc, char** argv)
{
    // ---- args ----
    bool captureMode = false;
    unsigned seed = 0;
    bool haveSeed = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--capture" || a == "--tour") captureMode = true;
        else if (a == "--seed" && i + 1 < argc) { seed = (unsigned)std::stoul(argv[++i]); haveSeed = true; }
        else { std::cout << "usage: " << argv[0] << " [--capture] [--seed N]\n"; return 0; }
    }

    // ---- shader search paths ----
    try {
        exeDir = fs::absolute(argv[0]).parent_path().string();
    } catch (...) { exeDir = "."; }
    shaderBases = { exeDir + "/shaders", "shaders", "../shaders" };

    // ---- GLFW ----
    glfwSetErrorCallback([](int, const char* d) { std::cerr << "GLFW: " << d << "\n"; });
    if (!glfwInit()) { std::cerr << "glfwInit failed\n"; return 1; }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (captureMode) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    const int W = 1280, H = 720;
    GLFWwindow* window = glfwCreateWindow(W, H, "Backrooms", nullptr, nullptr);
    if (!window) { std::cerr << "window creation failed\n"; glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress)) {
        std::cerr << "gladLoadGL failed\n"; return 1;
    }
    std::cout << "GL " << (const char*)glGetString(GL_VERSION)
              << " | " << (const char*)glGetString(GL_RENDERER) << "\n";

    glfwSetKeyCallback(window, keyCallback);
    if (!captureMode) glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);   // walls are viewed from both sides

    // ---- scene ----
    if (!haveSeed) {
        seed = (unsigned)std::chrono::high_resolution_clock::now().time_since_epoch().count();
        if (captureMode) seed = 2024003625u;   // reproducible for the report screenshots
    }
    Maze maze;
    maze.generate(seed);
    std::cout << "seed = " << seed << ", lights = " << maze.lights.size()
              << ", walls = " << maze.wallXZ.size() << "\n";

    // ---- shaders ----
    Shader shader(findFile("basic.vert"), findFile("basic.frag"));

    // ---- textures (procedural) ----
    const int TW = 256, TH = 256;
    unsigned texWall = uploadTexture(TextureGen::wallpaper(TW, TH), TW, TH);
    unsigned texFloor = uploadTexture(TextureGen::carpet(TW, TH), TW, TH);
    unsigned texCeil = uploadTexture(TextureGen::ceiling(TW, TH), TW, TH);

    shader.use();
    shader.setInt("uTexWall", 0);
    shader.setInt("uTexFloor", 1);
    shader.setInt("uTexCeil", 2);

    // ---- meshes ----
    GLMesh floorM, ceilM, wallM, lightM;
    floorM.upload(maze.floorMesh);
    ceilM.upload(maze.ceilMesh);
    wallM.upload(maze.wallMesh);
    lightM.upload(maze.lightMesh, true);

    // ---- minimap geometry (flat, drawn with the main shader) ----
    glm::vec2 size = maze.worldSize();
    std::vector<float> mmBg = {
        0,0, size.x,0, size.x,size.y,
        0,0, size.x,size.y, 0,size.y
    };

    std::vector<float> mmWalls;
    for (const auto& w : maze.wallXZ) {
        float x0 = w.x, z0 = w.y, x1 = w.z, z1 = w.w;
        mmWalls.insert(mmWalls.end(), { x0,z0, x1,z0, x1,z1,  x0,z0, x1,z1, x0,z1 });
    }

    GLMesh mmBgM, mmWallM, mmPlayerM;
    mmBgM.upload(makeFlatMesh(mmBg, glm::vec3(0.05f, 0.06f, 0.07f)));
    mmWallM.upload(makeFlatMesh(mmWalls, glm::vec3(0.52f, 0.50f, 0.45f)));
    mmPlayerM.upload(makeFlatMesh({ 0,0, 0,0, 0,0 }, glm::vec3(0.15f, 0.95f, 0.45f)), true);

    glm::mat4 mmProj = glm::ortho(0.0f, size.x, 0.0f, size.y, -1.0f, 1.0f);

    // ---- camera ----
    Camera cam;
    cam.position = maze.spawnPoint();
    cam.setPosition(cam.position, -90.0f, 0.0f);

    // ---- lights uniform scratch ----
    LightsUniforms lu;

    // ---- projection ----
    glm::mat4 proj = glm::perspective(glm::radians(cam.fov), (float)W / (float)H, 0.05f, 120.0f);

    // ---- screenshot dir ----
    if (captureMode) fs::create_directories("screenshots");

    // ---- main loop ----
    float lastFrame = (float)glfwGetTime();
    float lastTitle = lastFrame;
    int frames = 0, fps = 0;
    float tourTime = 0.0f;
    size_t tourIdx = 0;
    std::vector<ViewPoint> tour = captureMode ? buildTour(maze) : std::vector<ViewPoint>();

    while (!glfwWindowShouldClose(window)) {
        float now = (float)glfwGetTime();
        float dt = now - lastFrame;
        lastFrame = now;

        // ---- input / update ----
        if (captureMode) {
            if (tourIdx < tour.size()) {
                const ViewPoint& vp = tour[tourIdx];
                cam.setPosition(vp.pos, vp.yaw, vp.pitch);
            }
        } else {
            static double lastX = -1.0, lastY = -1.0;
            double mx, my;
            glfwGetCursorPos(window, &mx, &my);
            if (lastX < 0.0) { lastX = mx; lastY = my; }
            double dx = mx - lastX, dy = my - lastY;
            lastX = mx; lastY = my;
            cam.processMouse((float)dx, (float)dy);

            bool moving = g_input.fwd || g_input.back || g_input.left || g_input.right;
            cam.processKeyboard(g_input.fwd, g_input.back, g_input.left, g_input.right, dt, moving, g_input.sprint);

            // collision + snap to heightfield
            glm::vec2 xz(cam.position.x, cam.position.z);
            maze.collideCircle(xz, PLAYER_RADIUS);
            cam.position.x = xz.x;
            cam.position.z = xz.y;
            cam.position.y = maze.heightAt(cam.position.x, cam.position.z) + EYE_HEIGHT;

            if (g_input.toggleMinimap) { g_minimapOn = !g_minimapOn; g_input.toggleMinimap = false; }
        }

        // animate flickering lights
        maze.updateLights(tourTime);
        tourTime += dt;
        lu.build(maze);
        lightM.reupload(maze.lightMesh);

        // ---- render ----
        // bind textures to their units before drawing
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, texWall);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, texFloor);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, texCeil);

        glViewport(0, 0, W, H);
        glClearColor(0.03f, 0.03f, 0.03f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        shader.use();
        shader.setMat4("uView", cam.viewMatrix());
        shader.setMat4("uProj", proj);
        shader.setMat4("uModel", glm::mat4(1.0f));
        shader.setVec3("uViewPos", cam.position);
        shader.setVec3("uFogColor", glm::vec3(0.33f, 0.30f, 0.22f));
        shader.setFloat("uFogDensity", FOG_DENSITY);
        shader.setFloat("uAmbient", AMBIENT);
        shader.setFloat("uTexScale", TEX_SCALE);
        shader.setInt("uLightCount", (int)maze.lights.size());
        shader.setVec3Array("uLightPos", (int)maze.lights.size(), lu.pos.data());
        shader.setVec3Array("uLightColor", (int)maze.lights.size(), lu.col.data());
        shader.setFloatArray("uLightLinear", (int)maze.lights.size(), lu.lin.data());
        shader.setFloatArray("uLightQuad", (int)maze.lights.size(), lu.quad.data());
        shader.setFloatArray("uLightIntensity", (int)maze.lights.size(), lu.intensity.data());

        shader.setInt("uEmissive", 0);
        floorM.draw();
        ceilM.draw();
        wallM.draw();
        shader.setInt("uEmissive", 1);
        lightM.draw();

        // ---- minimap (top-right) ----
        if (g_minimapOn) {
            int mmSize = 240, margin = 12;
            int mmX = W - mmSize - margin;
            int mmY = H - mmSize - margin;

            glEnable(GL_SCISSOR_TEST);
            glScissor(mmX, mmY, mmSize, mmSize);
            glViewport(mmX, mmY, mmSize, mmSize);
            glClear(GL_DEPTH_BUFFER_BIT);
            glDisable(GL_DEPTH_TEST);

            shader.use();
            shader.setMat4("uModel", glm::mat4(1.0f));
            shader.setMat4("uView", glm::mat4(1.0f));
            shader.setMat4("uProj", mmProj);
            shader.setInt("uEmissive", 1);

            mmBgM.draw();
            mmWallM.draw();

            // player marker: triangle pointing along the facing direction
            {
                glm::vec2 p(cam.position.x, cam.position.z);
                glm::vec2 f(glm::cos(glm::radians(cam.yaw)), glm::sin(glm::radians(cam.yaw)));
                glm::vec2 r(-f.y, f.x);
                float s = 0.9f;
                glm::vec2 a = p + f * s * 1.4f;
                glm::vec2 b = p + r * s * 0.7f;
                glm::vec2 c = p - r * s * 0.7f;
                std::vector<float> tri = { a.x,a.y, b.x,b.y, c.x,c.y };
                mmPlayerM.reupload(makeFlatMesh(tri, glm::vec3(0.15f, 0.95f, 0.45f)));
            }
            mmPlayerM.draw();

            glEnable(GL_DEPTH_TEST);
            glDisable(GL_SCISSOR_TEST);
        }

        // ---- screenshot in capture mode ----
        if (captureMode && tourIdx < tour.size()) {
            char path[256];
            snprintf(path, sizeof(path), "screenshots/%02zu_%s.png", tourIdx, tour[tourIdx].label.c_str());
            saveScreenshot(path, W, H);
            ++tourIdx;
        }

        // ---- title (FPS + camera coords) ----
        ++frames;
        if (now - lastTitle >= 0.25f) {
            fps = (int)(frames / (now - lastTitle));
            frames = 0;
            lastTitle = now;
            char title[256];
            snprintf(title, sizeof(title), "Backrooms | FPS: %d | Pos: (%.1f, %.1f, %.1f)",
                     fps, cam.position.x, cam.position.y, cam.position.z);
            glfwSetWindowTitle(window, title);
        }

        if (g_input.shot) {
            char path[256];
            static int shotN = 0;
            snprintf(path, sizeof(path), "screenshots/manual_%03d.png", shotN++);
            saveScreenshot(path, W, H);
            g_input.shot = false;
        }

        glfwSwapBuffers(window);
        glfwPollEvents();

        if (captureMode && tourIdx >= tour.size()) {
            std::cout << "capture complete (" << tour.size() << " screenshots)\n";
            break;
        }

        if (!captureMode && glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);
    }

    // ---- cleanup ----
    floorM.destroy(); ceilM.destroy(); wallM.destroy(); lightM.destroy();
    mmBgM.destroy(); mmWallM.destroy(); mmPlayerM.destroy();
    glDeleteTextures(1, &texWall);
    glDeleteTextures(1, &texFloor);
    glDeleteTextures(1, &texCeil);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
