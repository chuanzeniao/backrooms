#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

// Classic first-person FPS camera (yaw / pitch, WASD movement, mouse look).
class Camera
{
public:
    glm::vec3 position = glm::vec3(0.0f, 1.6f, 0.0f);
    glm::vec3 front    = glm::vec3(0.0f, 0.0f, -1.0f);
    glm::vec3 up       = glm::vec3(0.0f, 1.0f, 0.0f);
    glm::vec3 right    = glm::vec3(1.0f, 0.0f, 0.0f);

    float yaw   = -90.0f;
    float pitch = 0.0f;
    float fov   = 72.0f;

    float moveSpeed  = 3.2f;
    float mouseSens  = 0.08f;
    float headBobAmp = 0.028f;   // subtle first-person sway (low-horror immersion)
    float bobPhase   = 0.0f;

    void processKeyboard(bool fwd, bool back, bool left, bool right, float dt, bool moving, bool sprint);
    void processMouse(float dx, float dy);
    void setPosition(const glm::vec3& p, float yawDeg, float pitchDeg);

    glm::mat4 viewMatrix() const;
};
