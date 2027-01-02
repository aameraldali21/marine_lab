#include "MarineLife.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include "1_Core/Texture.h"
#include "glad/glad.h"

MarineLife::MarineLife()
    : body(makeBox()),
      tail(makeBox()),
      time(0.0f),
      rockTexture(loadTexture("Textures/rock1.jpg")),
      rockTexture2(loadTexture("Textures/rock2.jpg"))
{
}

void MarineLife::update(float dt)
{
    time += dt;
}

void MarineLife::draw(const Shader &shader) const
{
    shader.use();

    glm::mat4 model = glm::mat4(1.0f);

    shader.setFloat("alpha", 1.0f);

    // Fish 1 - Medium
    float x1 = -4.5f + sin(time) * 0.7f;

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x1, 0.3f, -3.2f));
    model = glm::scale(model, glm::vec3(0.45f, 0.2f, 0.15f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(1.0f, 0.5f, 0.1f));
    body.draw();

    // Fish 1 tail
    float tailAngle1 = sin(time * 8.0f) * 0.35f;

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x1 - 0.5f, 0.3f, -3.2f));
    model = glm::rotate(model, tailAngle1, glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::scale(model, glm::vec3(0.2f, 0.3f, 0.08f));

    shader.setMat4("model", model);
    tail.draw();

    // Fish 2 - Small
    float x2 = sin(time * 0.8f) * 0.7f;

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x2, 0.5f, -3.2f));
    model = glm::scale(model, glm::vec3(0.32f, 0.15f, 0.12f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(0.9f, 0.2f, 0.2f));
    body.draw();

    // Fish 2 tail
    float tailAngle2 = sin(time * 8.0f + 1.0f) * 0.35f;

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x2 - 0.36f, 0.5f, -3.2f));
    model = glm::rotate(model, tailAngle2, glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::scale(model, glm::vec3(0.15f, 0.22f, 0.07f));

    shader.setMat4("model", model);
    tail.draw();

    // Fish 3 - Large
    float x3 = 4.5f + sin(time * 1.2f) * 0.7f;

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x3, 0.3f, -3.2f));
    model = glm::scale(model, glm::vec3(0.5f, 0.23f, 0.17f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(0.2f, 0.9f, 0.5f));
    body.draw();

    // Fish 3 tail
    float tailAngle3 = sin(time * 8.0f + 2.0f) * 0.35f;

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x3 - 0.55f, 0.3f, -3.2f));
    model = glm::rotate(model, tailAngle3, glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::scale(model, glm::vec3(0.22f, 0.34f, 0.09f));

    shader.setMat4("model", model);
    tail.draw();

    // Fish eyes
    shader.setVec3("color", glm::vec3(0.02f, 0.02f, 0.02f));

    // Fish 1 eye
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x1 + 0.28f, 0.36f, -3.03f));
    model = glm::scale(model, glm::vec3(0.035f, 0.035f, 0.025f));
    shader.setMat4("model", model);
    body.draw();

    // Fish 2 eye
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x2 + 0.20f, 0.55f, -3.03f));
    model = glm::scale(model, glm::vec3(0.03f, 0.03f, 0.025f));
    shader.setMat4("model", model);
    body.draw();

    // Fish 3 eye
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x3 + 0.32f, 0.36f, -3.03f));
    model = glm::scale(model, glm::vec3(0.04f, 0.04f, 0.025f));
    shader.setMat4("model", model);
    body.draw();

    // Sea plants
    shader.setVec3("color", glm::vec3(0.1f, 0.65f, 0.2f));

    float plantX[] = {-5.2f, -4.0f, -0.7f, 0.7f, 3.8f, 5.2f};
    float plantZ[] = {-3.5f, -3.0f, -3.5f, -3.0f, -3.5f, -3.0f};

    for (int i = 0; i < 6; i++)
    {
        float sway = sin(time * 2.0f + i) * 0.12f;

        model = glm::mat4(1.0f);
        model = glm::translate(
            model,
            glm::vec3(plantX[i], -0.35f, plantZ[i]));

        model = glm::rotate(
            model,
            sway,
            glm::vec3(0.0f, 0.0f, 1.0f));

        model = glm::scale(model, glm::vec3(0.08f, 0.45f, 0.08f));

        shader.setMat4("model", model);
        body.draw();
    }

    // Air bubbles
    shader.setVec3("color", glm::vec3(0.35f, 0.85f, 1.0f));

    for (int i = 0; i < 9; i++)
    {
        int tank = i / 3;
        float x = (tank - 1) * 4.5f + (i % 3 - 1) * 0.5f;
        float y = -0.4f + fmod(time * 0.5f + i * 0.35f, 1.2f);

        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(x, y, -3.2f));
        model = glm::scale(model, glm::vec3(0.04f, 0.04f, 0.04f));

        shader.setMat4("model", model);
        body.draw();
    }

    // Underwater rocks - Rock texture
    shader.setVec3("color", glm::vec3(1.0f, 1.0f, 1.0f));
    shader.setInt("diffuseTexture", 0);
    shader.setInt("useTexture", 1);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, rockTexture);

    for (int tank = 0; tank < 3; tank++)
    {
        float centerX = (tank - 1) * 4.5f;

        for (int i = 0; i < 2; i++)
        {
            glm::mat4 model = glm::mat4(1.0f);

            model = glm::translate(
                model,
                glm::vec3(centerX + (i == 0 ? -0.4f : 0.4f), -0.85f, -3.2f));

            model = glm::scale(model, glm::vec3(0.25f, 0.12f, 0.2f));

            shader.setMat4("model", model);
            glBindTexture(GL_TEXTURE_2D, i == 0 ? rockTexture : rockTexture2);
            body.draw();
        }
    }

    shader.setInt("useTexture", 0);
    glBindTexture(GL_TEXTURE_2D, 0);
}