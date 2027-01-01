#include "ControlRoom.h"
#include <glm/gtc/matrix_transform.hpp>

namespace
{
    void drawBox(const Primitive& cube, 
                 const Shader& shader,
                 const glm::vec3& center,
                 const glm::vec3& halfSize,
                 const glm::vec3& color)

    {
        glm::mat4 model(1.0f);
        model = glm::translate(model, center);
        model = glm::scale(model, halfSize);
        shader.setMat4("model", model);
        shader.setVec3("color", color);
        shader.setFloat("alpha", 1.0f);
        cube.draw();
    }
}

ControlRoom::ControlRoom()
    : cube(makeBox()) {}

void ControlRoom::draw(const Shader& shader) const
{
    const glm::vec3 floorColor(0.08f, 0.18f, 0.22f);
    const glm::vec3 wallColor(0.06f, 0.17f, 0.23f);
    drawBox(cube, shader, {0, -0.25f, 0},     //Floor
            {6, 0.25f, 8}, floorColor);       
    drawBox(cube, shader, {0, 5.25f, 0},      //Ceil
            {6, 0.25f, 8}, wallColor);        
    drawBox(cube, shader, {-6, 2.5f, 0},      //Left Wall
            {0.2f, 2.5f, 8}, wallColor);
    drawBox(cube, shader, {6, 2.5f, 0},       //Right Wall
            {0.2f, 2.5f, 8}, wallColor);
    drawBox(cube, shader, {0, 2.5f, -8},      //Back Wall
            {6, 2.5f, 0.2f}, wallColor);
    drawBox(cube, shader, {0, 3.65f, -7.70f},  //Monitoring Panel
            {4.6f, 1.15f, 0.06f},
            {0.025f, 0.07f, 0.10f});
    drawBox(cube, shader, {-3, 3.8f, -7.55f}, // 3 screens
            {0.85f, 0.7f, 0.06f},
            {0.015f, 0.025f, 0.035f});
    drawBox(cube, shader, {0, 3.8f, -7.55f},
            {0.85f, 0.7f, 0.06f},
            {0.015f, 0.025f, 0.035f});
    drawBox(cube, shader, {3, 3.8f, -7.55f},
            {0.85f, 0.7f, 0.06f},
            {0.015f, 0.025f, 0.035f});
            
    const glm::vec3 screenColor(0.05f, 0.65f, 0.80f);
    drawBox(cube, shader, {-3, 3.8f, -7.475f},        // 3 surfaces for screens
            {0.73f, 0.58f, 0.015f}, screenColor);
    drawBox(cube, shader, {0, 3.8f, -7.475f},
            {0.73f, 0.58f, 0.015f}, screenColor);
    drawBox(cube, shader, {3, 3.8f, -7.475f},
            {0.73f, 0.58f, 0.015f}, screenColor);

    drawBox(cube, shader, {0, 0.7f, -4.3f},   //Main Console
            {3.0f, 0.7f, 0.8f},
            {0.10f, 0.16f, 0.19f});
    drawBox(cube, shader, {0, 1.47f, -4.3f},
            {3.2f, 0.07f, 0.95f},
            {0.18f, 0.27f, 0.30f});
            
    const glm::vec3 controlColor(0.04f, 0.55f, 0.68f);
    drawBox(cube, shader, {-2, 1.9f, -5.05f},        //3 consoles
            {0.55f, 0.35f, 0.05f}, controlColor);
    drawBox(cube, shader, {0, 1.9f, -5.05f},
            {0.55f, 0.35f, 0.05f}, controlColor);
    drawBox(cube, shader, {2, 1.9f, -5.05f},
            {0.55f, 0.35f, 0.05f}, controlColor);
            
    const glm::vec3 equipmentColor(0.07f, 0.20f, 0.25f);
    drawBox(cube, shader, {-4.5f, 1.1f, -2.5f},        //2 Cabinets
            {0.65f, 1.1f, 0.65f}, equipmentColor);
    drawBox(cube, shader, {4.5f, 1.1f, -2.5f},
            {0.65f, 1.1f, 0.65f}, equipmentColor);
}        
            
            