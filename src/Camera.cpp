#include "Camera.h"

#include <cmath>

void Camera::processKeyboard(bool fwd, bool back, bool left, bool right, float dt, bool moving, bool sprint)
{
    float speed = moveSpeed * (sprint ? 1.8f : 1.0f) * dt;
    glm::vec3 dir(0.0f);

    if (fwd)   dir += front;
    if (back)  dir -= front;
    if (right) dir += right;
    if (left)  dir -= right;

    if (glm::length(dir) > 0.0f) {
        dir = glm::normalize(dir);
        // keep movement horizontal only (so we never fly / clip the ceiling)
        dir.y = 0.0f;
        if (glm::length(dir) > 0.0f) dir = glm::normalize(dir);
        position += dir * speed;
    }

    // subtle head bob while walking (atmosphere, not disorientation)
    if (moving) {
        bobPhase += dt * 9.0f;
    }
}

void Camera::processMouse(float dx, float dy)
{
    yaw   += dx * mouseSens;
    pitch -= dy * mouseSens;
    if (pitch >  89.0f) pitch =  89.0f;
    if (pitch < -89.0f) pitch = -89.0f;

    glm::vec3 f;
    f.x = cosf(glm::radians(yaw)) * cosf(glm::radians(pitch));
    f.y = sinf(glm::radians(pitch));
    f.z = sinf(glm::radians(yaw)) * cosf(glm::radians(pitch));
    front = glm::normalize(f);

    right = glm::normalize(glm::cross(front, glm::vec3(0.0f, 1.0f, 0.0f)));
    up    = glm::normalize(glm::cross(right, front));
}

void Camera::setPosition(const glm::vec3& p, float yawDeg, float pitchDeg)
{
    position = p;
    yaw   = yawDeg;
    pitch = pitchDeg;
    processMouse(0.0f, 0.0f);
}

glm::mat4 Camera::viewMatrix() const
{
    float bob = headBobAmp * sinf(bobPhase);
    glm::vec3 eye = position + glm::vec3(0.0f, bob, 0.0f);
    return glm::lookAt(eye, eye + front, up);
}
