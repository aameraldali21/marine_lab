#include "MarineLife.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

MarineLife::MarineLife()
    : body(makeBox()), tail(makeBox()), time(0.0f)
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

    // Fish 1
    float x1 = -4.5f + sin(time) * 0.7f;

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x1, 0.3f, -3.2f));
    model = glm::scale(model, glm::vec3(0.45f, 0.2f, 0.15f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(1.0f, 0.5f, 0.1f));
    body.draw();

    // Fish 1 tail
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x1 - 0.5f, 0.3f, -3.2f));
    model = glm::scale(model, glm::vec3(0.2f, 0.3f, 0.08f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(1.0f, 0.5f, 0.1f));
    tail.draw();

    // Fish 2
    float x2 = sin(time * 0.8f) * 0.7f;

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x2, 0.5f, -3.2f));
    model = glm::scale(model, glm::vec3(0.4f, 0.18f, 0.15f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(0.9f, 0.2f, 0.2f));
    body.draw();

    // Fish 2 tail
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x2 - 0.45f, 0.5f, -3.2f));
    model = glm::scale(model, glm::vec3(0.2f, 0.28f, 0.08f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(0.9f, 0.2f, 0.2f));
    tail.draw();

    // Fish 3
    float x3 = 4.5f + sin(time * 1.2f) * 0.7f;

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x3, 0.3f, -3.2f));
    model = glm::scale(model, glm::vec3(0.45f, 0.2f, 0.15f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(0.2f, 0.9f, 0.5f));
    body.draw();

    // Fish 3 tail
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(x3 - 0.5f, 0.3f, -3.2f));
    model = glm::scale(model, glm::vec3(0.2f, 0.3f, 0.08f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(0.2f, 0.9f, 0.5f));
    tail.draw();

    // Sea plants

    shader.setVec3("color", glm::vec3(0.1f, 0.65f, 0.2f));

    // Plant 1
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.2f, -0.35f, -3.5f));
    model = glm::scale(model, glm::vec3(0.08f, 0.45f, 0.08f));
    shader.setMat4("model", model);
    body.draw();

    // Plant 2
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-4.0f, -0.35f, -3.0f));
    model = glm::scale(model, glm::vec3(0.08f, 0.45f, 0.08f));
    shader.setMat4("model", model);
    body.draw();

    // Plant 3
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-0.7f, -0.35f, -3.5f));
    model = glm::scale(model, glm::vec3(0.08f, 0.45f, 0.08f));
    shader.setMat4("model", model);
    body.draw();

    // Plant 4
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(0.7f, -0.35f, -3.0f));
    model = glm::scale(model, glm::vec3(0.08f, 0.45f, 0.08f));
    shader.setMat4("model", model);
    body.draw();

    // Plant 5
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(3.8f, -0.35f, -3.5f));
    model = glm::scale(model, glm::vec3(0.08f, 0.45f, 0.08f));
    shader.setMat4("model", model);
    body.draw();

    // Plant 6
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(5.2f, -0.35f, -3.0f));
    model = glm::scale(model, glm::vec3(0.08f, 0.45f, 0.08f));
    shader.setMat4("model", model);
    body.draw();
}