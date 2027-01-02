#include "Aquarium.h"
#include <glm/gtc/matrix_transform.hpp>
#include "MarineLife.h"
#include "glad/glad.h"

Aquarium::Aquarium()
    : floor(makeBox()),
      floorTexture(loadTexture("Textures/concrete1.jpg")),
      metalTexture(loadTexture("Textures/metal.jpg")),
      rustTexture(loadTexture("Textures/rust.jpg")),
      sandTexture(loadTexture("Textures/sand.jpg")),
      diamondTexture(loadTexture("Textures/diamond.jpg")),
      concreteTexture(loadTexture("Textures/concrete2.jpg"))
{
}

void Aquarium::update(float dt)
{
    marineLife.update(dt);
}

void Aquarium::draw(const Shader &shader) const
{
    drawStructure(shader);
    drawResearchEquipment(shader);
    marineLife.draw(shader);
}

void Aquarium::drawTransparent(const Shader &shader) const
{
    drawWindows(shader);
    glass.drawTransparent(shader);
}

void Aquarium::drawStructure(const Shader &shader) const
{
    shader.use();

    glm::mat4 model = glm::mat4(1.0f);

    model = glm::translate(model, glm::vec3(0.0f, -2.0f, 0.0f));
    model = glm::scale(model, glm::vec3(8.0f, 0.15f, 6.0f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(1.0f, 1.0f, 1.0f));
    shader.setFloat("alpha", 1.0f);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, floorTexture);

    shader.setInt("diffuseTexture", 0);
    shader.setInt("useTexture", 1);

    floor.draw();

    shader.setInt("useTexture", 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    shader.setVec3("color", glm::vec3(1.0f));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, concreteTexture);
    shader.setInt("diffuseTexture", 0);
    shader.setInt("useTexture", 1);

    // Back wall
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(0.0f, 1.0f, -6.0f));
    model = glm::scale(model, glm::vec3(8.0f, 3.0f, 0.15f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(1.0f));

    floor.draw();

    shader.setInt("useTexture", 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    // Left wall
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-8.0f, 1.0f, 0.0f));
    model = glm::scale(model, glm::vec3(0.15f, 3.0f, 6.0f));

    shader.setMat4("model", model);
    floor.draw();

    // Right wall
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(8.0f, 1.0f, 0.0f));
    model = glm::scale(model, glm::vec3(0.15f, 3.0f, 6.0f));

    shader.setMat4("model", model);
    floor.draw();

    // Ceiling
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(0.0f, 4.0f, 0.0f));
    model = glm::scale(model, glm::vec3(8.0f, 0.15f, 6.0f));

    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(0.15f, 0.20f, 0.25f));
    floor.draw();

    // Front window frame - Rust texture
    shader.setVec3("color", glm::vec3(1.0f, 1.0f, 1.0f));

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, rustTexture);

    shader.setInt("diffuseTexture", 0);
    shader.setInt("useTexture", 1);

    // Left frame
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-6.5f, 1.0f, 5.85f));
    model = glm::scale(model, glm::vec3(0.15f, 2.7f, 0.15f));

    shader.setMat4("model", model);
    floor.draw();

    // Right frame
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(6.5f, 1.0f, 5.85f));
    model = glm::scale(model, glm::vec3(0.15f, 2.7f, 0.15f));

    shader.setMat4("model", model);
    floor.draw();

    // Top front frame
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(0.0f, 3.7f, 5.85f));
    model = glm::scale(model, glm::vec3(6.5f, 0.15f, 0.15f));

    shader.setMat4("model", model);
    floor.draw();

    // Bottom front frame
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(0.0f, -1.7f, 5.85f));
    model = glm::scale(model, glm::vec3(6.5f, 0.15f, 0.15f));

    shader.setMat4("model", model);
    floor.draw();

    // Entrance left frame
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-1.5f, 1.0f, 5.85f));
    model = glm::scale(model, glm::vec3(0.12f, 2.7f, 0.15f));

    shader.setMat4("model", model);
    floor.draw();

    // Entrance right frame
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(1.5f, 1.0f, 5.85f));
    model = glm::scale(model, glm::vec3(0.12f, 2.7f, 0.15f));

    shader.setMat4("model", model);
    floor.draw();
}

void Aquarium::drawWindows(const Shader &shader) const
{
    shader.use();

    shader.setInt("useTexture", 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    glm::mat4 model = glm::mat4(1.0f);

    shader.setVec3("color", glm::vec3(0.1f, 0.65f, 0.85f));
    shader.setFloat("alpha", 0.25f);

    // Left glass window
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-4.0f, 1.0f, 5.85f));
    model = glm::scale(model, glm::vec3(2.35f, 2.55f, 0.03f));

    shader.setMat4("model", model);
    floor.draw();

    // Right glass window
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(4.0f, 1.0f, 5.85f));
    model = glm::scale(model, glm::vec3(2.35f, 2.55f, 0.03f));

    shader.setMat4("model", model);
    floor.draw();

    shader.setInt("useTexture", 0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Aquarium::drawAquariums(const Shader &shader) const
{
    shader.use();

    glm::mat4 model = glm::mat4(1.0f);

    shader.setVec3("color", glm::vec3(0.1f, 0.65f, 0.85f));
    shader.setFloat("alpha", 0.18f);

    // First aquarium
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-4.5f, 0.2f, -3.2f));
    model = glm::scale(model, glm::vec3(1.4f, 1.1f, 1.2f));

    shader.setMat4("model", model);
    floor.draw();

    // Second aquarium
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(0.0f, 0.2f, -3.2f));
    model = glm::scale(model, glm::vec3(1.4f, 1.1f, 1.2f));

    shader.setMat4("model", model);
    floor.draw();

    // Third aquarium
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(4.5f, 0.2f, -3.2f));
    model = glm::scale(model, glm::vec3(1.4f, 1.1f, 1.2f));

    shader.setMat4("model", model);
    floor.draw();
}

void Aquarium::drawResearchEquipment(const Shader &shader) const
{
    shader.use();

    glm::mat4 model = glm::mat4(1.0f);

    // Sandy bottom inside aquariums
    shader.setVec3("color", glm::vec3(1.0f));
    shader.setFloat("alpha", 1.0f);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sandTexture);

    shader.setInt("diffuseTexture", 0);
    shader.setInt("useTexture", 1);

    for (int i = 0; i < 3; i++)
    {
        float x = (i - 1) * 4.5f;

        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(x, -0.91f, -3.2f));
        model = glm::scale(model, glm::vec3(1.3f, 0.06f, 1.1f));

        shader.setMat4("model", model);
        floor.draw();
    }

    shader.setInt("useTexture", 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    // Aquarium stands - Metal texture
    shader.setVec3("color", glm::vec3(1.0f, 1.0f, 1.0f));
    shader.setFloat("alpha", 1.0f);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, metalTexture);

    shader.setInt("diffuseTexture", 0);
    shader.setInt("useTexture", 1);
    shader.setFloat("alpha", 1.0f);

    // First aquarium stand
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-4.5f, -1.1f, -3.2f));
    model = glm::scale(model, glm::vec3(1.5f, 0.15f, 1.3f));
    shader.setMat4("model", model);
    floor.draw();

    // Second aquarium stand
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(0.0f, -1.1f, -3.2f));
    model = glm::scale(model, glm::vec3(1.5f, 0.15f, 1.3f));
    shader.setMat4("model", model);
    floor.draw();

    // Third aquarium stand
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(4.5f, -1.1f, -3.2f));
    model = glm::scale(model, glm::vec3(1.5f, 0.15f, 1.3f));
    shader.setMat4("model", model);
    floor.draw();

    shader.setInt("useTexture", 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    shader.setVec3("color", glm::vec3(1.0f));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, diamondTexture);
    shader.setInt("diffuseTexture", 0);
    shader.setInt("useTexture", 1);

    // Research tables
    shader.setVec3("color", glm::vec3(0.3f, 0.35f, 0.4f));

    // Left table
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.5f, -0.8f, 1.5f));
    model = glm::scale(model, glm::vec3(1.2f, 0.12f, 0.8f));
    shader.setMat4("model", model);
    floor.draw();

    // Right table
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(5.5f, -0.8f, 1.5f));
    model = glm::scale(model, glm::vec3(1.2f, 0.12f, 0.8f));
    shader.setMat4("model", model);
    floor.draw();

    shader.setInt("useTexture", 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    // Monitor screens
    shader.setVec3("color", glm::vec3(0.1f, 0.35f, 0.55f));

    // Left monitor
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.5f, -0.1f, 1.5f));
    model = glm::scale(model, glm::vec3(0.65f, 0.5f, 0.08f));
    shader.setMat4("model", model);
    floor.draw();

    // Right monitor
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(5.5f, -0.1f, 1.5f));
    model = glm::scale(model, glm::vec3(0.65f, 0.5f, 0.08f));
    shader.setMat4("model", model);
    floor.draw();

    // Monitor stands
    shader.setVec3("color", glm::vec3(0.2f, 0.22f, 0.25f));

    // Left monitor stand
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.5f, -0.55f, 1.5f));
    model = glm::scale(model, glm::vec3(0.12f, 0.2f, 0.12f));
    shader.setMat4("model", model);
    floor.draw();

    // Right monitor stand
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(5.5f, -0.55f, 1.5f));
    model = glm::scale(model, glm::vec3(0.12f, 0.2f, 0.12f));
    shader.setMat4("model", model);
    floor.draw();

    // Microscope base
    shader.setVec3("color", glm::vec3(0.25f, 0.28f, 0.32f));

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.5f, -0.58f, 2.0f));
    model = glm::scale(model, glm::vec3(0.45f, 0.08f, 0.3f));
    shader.setMat4("model", model);
    floor.draw();

    // Microscope support
    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.5f, -0.25f, 2.0f));
    model = glm::scale(model, glm::vec3(0.08f, 0.35f, 0.08f));
    shader.setMat4("model", model);
    floor.draw();

    // Microscope head
    shader.setVec3("color", glm::vec3(0.1f, 0.35f, 0.55f));

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.5f, 0.05f, 2.0f));
    model = glm::scale(model, glm::vec3(0.3f, 0.08f, 0.15f));
    shader.setMat4("model", model);
    floor.draw();

    // Microscope arm
    shader.setVec3("color", glm::vec3(0.18f, 0.20f, 0.24f));

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.5f, 0.0f, 2.0f));
    model = glm::rotate(model, glm::radians(-35.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, glm::vec3(0.12f, 0.55f, 0.12f));
    shader.setMat4("model", model);
    floor.draw();

    // Eyepiece
    shader.setVec3("color", glm::vec3(0.08f, 0.09f, 0.12f));

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.5f, 0.3f, 2.0f));
    model = glm::scale(model, glm::vec3(0.12f, 0.18f, 0.12f));
    shader.setMat4("model", model);
    floor.draw();

    // Microscope stage
    shader.setVec3("color", glm::vec3(0.12f, 0.14f, 0.17f));

    model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(-5.5f, -0.15f, 2.0f));
    model = glm::scale(model, glm::vec3(0.35f, 0.06f, 0.3f));
    shader.setMat4("model", model);
    floor.draw();

    // Aquarium lights
    shader.setVec3("color", glm::vec3(0.3f, 0.85f, 1.0f));

    for (int i = 0; i < 3; i++)
    {
        float x = (i - 1) * 4.5f;

        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(x, 1.55f, -3.2f));
        model = glm::scale(model, glm::vec3(0.9f, 0.06f, 0.12f));

        shader.setMat4("model", model);
        floor.draw();
    }
}