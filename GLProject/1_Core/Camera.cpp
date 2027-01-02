#include "Camera.h"
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

static bool down(GLFWwindow *window, int key)
{
    return glfwGetKey(window, key) == GLFW_PRESS;
}

glm::vec3 Camera::forward() const
{
    const float cp = std::cos(pitch);
    return glm::vec3(cp * std::sin(yaw), std::sin(pitch), -cp * std::cos(yaw));
}

glm::vec3 Camera::position() const
{
    if (mode == CameraMode::DriverSeat)
        return seatPos;
    if (mode == CameraMode::Orbit)
        return orbitTarget - forward() * orbitDistance;
    return pos;
}

glm::mat4 Camera::view() const
{
    const glm::vec3 eye = position();
    return glm::lookAt(eye, eye + forward(), glm::vec3(0, 1, 0));
}

void Camera::setSeat(const glm::vec3 &seat) { seatPos = seat; }
void Camera::setOrbitTarget(const glm::vec3 &target) { orbitTarget = target; }

void Camera::look(GLFWwindow *window)
{
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    if (firstMouse)
    {
        lastX = x;
        lastY = y;
        firstMouse = false;
    }
    const double dx = x - lastX;
    const double dy = y - lastY;
    yaw += static_cast<float>(dx) * 0.002f;
    pitch -= static_cast<float>(dy) * 0.002f;
    pitch = glm::clamp(pitch, glm::radians(-89.0f), glm::radians(89.0f));
    lastX = x;
    lastY = y;
}

void Camera::update(GLFWwindow *window, float dt, const Collision &collision, float groundY)
{
    const CameraMode previousMode = mode;

    if (down(window, GLFW_KEY_1))
        mode = CameraMode::FreeRoam;
    if (down(window, GLFW_KEY_2))
        mode = CameraMode::Orbit;
    if (down(window, GLFW_KEY_3))
        mode = CameraMode::DriverSeat;

    if (mode != previousMode)
        firstMouse = true;

    dt = glm::clamp(dt, 0.0f, 0.05f);
    look(window);
    move(window, dt, collision, groundY);
}

void Camera::move(GLFWwindow *window, float dt, const Collision &collision, float groundY)
{
    const float ahead = float(down(window, GLFW_KEY_W)) - float(down(window, GLFW_KEY_S));
    const float side = float(down(window, GLFW_KEY_D)) - float(down(window, GLFW_KEY_A));

    if (mode == CameraMode::DriverSeat)
        return;
    if (mode == CameraMode::Orbit)
    {
        orbitDistance = glm::clamp(orbitDistance - ahead * 8.0f * dt, 4.0f, 40.0f);
        const float limit = (orbitTarget.y - groundY - 1.0f) / orbitDistance;
        const float safeSin = std::sin(glm::radians(89.0f));
        const float maxPitch = std::asin(glm::clamp(limit, -safeSin, safeSin));
        pitch = glm::min(pitch, maxPitch);
        return;
    }

    const glm::vec3 right(std::cos(yaw), 0.0f, std::sin(yaw));
    const glm::vec3 direction = forward() * ahead + right * side;
    if (glm::length(direction) > 0.0f)
    {
        const glm::vec3 step = glm::normalize(direction) * 8.0f * dt;
        for (int axis = 0; axis < 3; axis++)
        {
            glm::vec3 next = pos;
            next[axis] += step[axis];
            if (!collision.isBlocked(next, 0.3f))
                pos = next;
        }
    }
    pos.y = glm::max(pos.y, groundY + 1.0f);
}

void Camera::setMode(CameraMode newMode)
{
    mode = newMode;
    firstMouse = true;
}

void Camera::setPosition(const glm::vec3 &position)
{
    pos = position;
}

void Camera::setOrbitDistance(float distance)
{
    orbitDistance = glm::clamp(distance, 4.0f, 40.0f);
}

void Camera::updateOrbitPosition()
{
    pos = orbitTarget - forward() * orbitDistance;
}