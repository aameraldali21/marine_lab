#pragma once

#include "Collision.h"
#include <glm/glm.hpp>
struct GLFWwindow;

enum class CameraMode
{
    FreeRoam,
    Orbit,
    DriverSeat
};
 
class Camera
{
public:
    void update(GLFWwindow* window, float dt, const Collision& collision, float groundY);
    glm::mat4 view() const;
    glm::vec3 position() const;

    void setMode(CameraMode newMode);
    void setPosition(const glm::vec3& position);
    void setSeat(const glm::vec3& seat);
    void setOrbitTarget(const glm::vec3& target);
    void setOrbitDistance(float distance);

private:
    CameraMode mode = CameraMode::FreeRoam;

    glm::vec3 pos = glm::vec3(0, 3, 12);
    glm::vec3 seatPos = glm::vec3(0, 2, 0);
    glm::vec3 orbitTarget = glm::vec3(0, 2, 0);
    
    float yaw = 0.0f;
    float pitch = 0.0f;
    float orbitDistance = 15.0f;
    float moveSpeed = 5.0f;
    float mouseSensitivity = 0.0025f;
    float collisionRadius = 0.35f;

    double lastX = 0.0;
    double lastY = 0.0;
    bool firstMouse = true;

    glm::vec3 forward() const;

    void look(GLFWwindow* window);

    void move(
        GLFWwindow* window,
        float dt,
        const Collision& collision,
        float groundY
    );

    void updateOrbitPosition();
};

