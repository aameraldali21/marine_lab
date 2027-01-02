#define WINDOW_WIDTH 1280
#define WINDOW_HEIGHT 720

#include "libs/glad_loader_docs.h"
#include <GLFW/glfw3.h>
#include <iostream>
#include <vector>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "shaders.h"
#include "1_Core/Shader.h"         //todo
#include "2_AquaticLab/Aquarium.h" //todo
#include "1_Core/Camera.h"         //todo
#include "1_Core/Collision.h"      //todo

using namespace std;
using namespace glm;

int main()
{
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow *window = glfwCreateWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Marine Lab", NULL, NULL);
    if (window == NULL)
        return -1;
    glfwMakeContextCurrent(window);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED); // todo
    gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);
    glViewport(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT); // todo
    Shader shader(VERTEX_SHADER, FRAGMENT_SHADER); // todo
    Aquarium aquarium;                             // todo
    Camera camera;                                 // todo
    Collision collision;                           // todo
    // todo
    //  Back wall
    collision.addBox(
        glm::vec3(0.0f, 1.0f, -6.0f),
        glm::vec3(8.0f, 3.0f, 0.15f));

    // Left wall
    collision.addBox(
        glm::vec3(-8.0f, 1.0f, 0.0f),
        glm::vec3(0.15f, 3.0f, 6.0f));

    // Right wall
    collision.addBox(
        glm::vec3(8.0f, 1.0f, 0.0f),
        glm::vec3(0.15f, 3.0f, 6.0f));

    // Front glass panels
    collision.addBox(
        glm::vec3(-4.0f, 1.0f, 5.85f),
        glm::vec3(2.35f, 2.7f, 0.05f));

    collision.addBox(
        glm::vec3(4.0f, 1.0f, 5.85f),
        glm::vec3(2.35f, 2.7f, 0.05f));

    // Ceiling collision
    collision.addBox(
        glm::vec3(0.0f, 4.0f, 0.0f),
        glm::vec3(8.0f, 0.15f, 6.0f));
    // Floor collision
    collision.addBox(
        glm::vec3(0.0f, -2.0f, 0.0f),
        glm::vec3(8.0f, 0.15f, 6.0f));
    // Aquarium collision
    collision.addBox(
        glm::vec3(-4.5f, 0.2f, -3.2f),
        glm::vec3(1.4f, 1.1f, 1.2f));

    collision.addBox(
        glm::vec3(0.0f, 0.2f, -3.2f),
        glm::vec3(1.4f, 1.1f, 1.2f));

    collision.addBox(
        glm::vec3(4.5f, 0.2f, -3.2f),
        glm::vec3(1.4f, 1.1f, 1.2f));

    // Research tables collision
    collision.addBox(
        glm::vec3(-5.5f, -0.2f, 1.5f),
        glm::vec3(1.2f, 1.4f, 0.8f));

    collision.addBox(
        glm::vec3(5.5f, -0.2f, 1.5f),
        glm::vec3(1.2f, 1.4f, 0.8f));
    // todo
    glEnable(GL_DEPTH_TEST);                           // todo
    glEnable(GL_BLEND);                                // todo
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); // todo
    glClearColor(0.0f, 0.2f, 0.35f, 1.0f);
    glfwSwapInterval(1);

    float lastFrame = glfwGetTime();

    bool aquariumLightsOn = true;
    bool lKeyPressed = false;

    while (!glfwWindowShouldClose(window))
    {
        float currentFrame = glfwGetTime();
        float dt = currentFrame - lastFrame;
        lastFrame = currentFrame;
        camera.update(window, dt, collision, -1.85f);

        aquarium.update(dt);

        if (glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS) //todo
        {
            if (!lKeyPressed)
            {
                aquariumLightsOn = !aquariumLightsOn;
                lKeyPressed = true;
            }
        }
        else
        {
            lKeyPressed = false;
        } //todo

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); // todo

        // Active camera
        glm::mat4 view = camera.view(); // todo

        glm::mat4 projection = glm::perspective(
            glm::radians(45.0f),
            (float)WINDOW_WIDTH / WINDOW_HEIGHT,
            0.1f,
            100.0f);

        shader.use();
        shader.setMat4("viewProjection", projection * view);
        // Aquarium point lights
        shader.setVec3("lightPositions[0]", glm::vec3(-4.5f, 1.55f, -3.2f)); // todo
        shader.setVec3("lightPositions[1]", glm::vec3(0.0f, 1.55f, -3.2f));  // todo
        shader.setVec3("lightPositions[2]", glm::vec3(4.5f, 1.55f, -3.2f));  // todo

        shader.setVec3("lightColors[0]", glm::vec3(0.3f, 0.85f, 1.0f)); // todo
        shader.setVec3("lightColors[1]", glm::vec3(0.3f, 0.85f, 1.0f)); // todo
        shader.setVec3("lightColors[2]", glm::vec3(0.3f, 0.85f, 1.0f)); // todo

        shader.setFloat("lightStrength", aquariumLightsOn ? 0.8f : 0.0f); //todo

        aquarium.draw(shader);
        // Draw transparent objects
        glDepthMask(GL_FALSE);            // todo
        aquarium.drawTransparent(shader); // todo
        glDepthMask(GL_TRUE);             // todo

        glfwSwapBuffers(window);
        glfwPollEvents();
    }
    glfwTerminate();
    return 0;
}