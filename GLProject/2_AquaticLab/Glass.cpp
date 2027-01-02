#include "Glass.h"
#include <glm/gtc/matrix_transform.hpp>

Glass::Glass() : glassPanel(makeBox())
{
}

void Glass::draw(const Shader &shader) const
{
}

void Glass::drawTransparent(const Shader &shader) const
{
    shader.use();
    shader.setVec3("color", glm::vec3(0.1f, 0.65f, 0.85f));
    shader.setFloat("alpha", 0.22f);

    for (int i = 0; i < 3; i++)
    {
        float x = (i - 1) * 4.5f;

        // Aquarium water
        glm::mat4 model(1.0f);

        model = glm::translate(model, glm::vec3(x, -0.05f, -3.2f));
        model = glm::scale(model, glm::vec3(1.32f, 0.85f, 1.12f));

        shader.setVec3("color", glm::vec3(0.05f, 0.35f, 0.65f));
        shader.setFloat("alpha", 0.16f);
        shader.setMat4("model", model);
        glassPanel.draw();

        shader.setVec3("color", glm::vec3(0.1f, 0.65f, 0.85f));
        shader.setFloat("alpha", 0.22f);

        // Front glass
        model = glm::translate(glm::mat4(1.0f), glm::vec3(x, 0.2f, -2.0f));
        model = glm::scale(model, glm::vec3(1.4f, 1.1f, 0.025f));
        shader.setMat4("model", model);
        glassPanel.draw();

        // Back glass
        model = glm::translate(glm::mat4(1.0f), glm::vec3(x, 0.2f, -4.4f));
        model = glm::scale(model, glm::vec3(1.4f, 1.1f, 0.025f));
        shader.setMat4("model", model);
        glassPanel.draw();

        // Left glass
        model = glm::translate(glm::mat4(1.0f), glm::vec3(x - 1.4f, 0.2f, -3.2f));
        model = glm::scale(model, glm::vec3(0.025f, 1.1f, 1.2f));
        shader.setMat4("model", model);
        glassPanel.draw();

        // Right glass
        model = glm::translate(glm::mat4(1.0f), glm::vec3(x + 1.4f, 0.2f, -3.2f));
        model = glm::scale(model, glm::vec3(0.025f, 1.1f, 1.2f));
        shader.setMat4("model", model);
        glassPanel.draw();
    }
}