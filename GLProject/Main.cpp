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
    gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);
    glViewport(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT);     // todo
    Shader shader(VERTEX_SHADER, FRAGMENT_SHADER);     // todo
    Aquarium aquarium;                                 // todo
    glEnable(GL_DEPTH_TEST);                           // todo
    glEnable(GL_BLEND);                                // todo
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); // todo
    glClearColor(0.0f, 0.2f, 0.35f, 1.0f);
    glfwSwapInterval(1);

    float lastFrame = glfwGetTime();

    while (!glfwWindowShouldClose(window))
    {
        float currentFrame = glfwGetTime();
        float dt = currentFrame - lastFrame;
        lastFrame = currentFrame;

        aquarium.update(dt);
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); // todo
        // Temporary camera
        glm::mat4 view = glm::lookAt( // todo
            glm::vec3(0.0f, 3.0f, 12.0f),
            glm::vec3(0.0f, 1.0f, 0.0f),
            glm::vec3(0.0f, 1.0f, 0.0f));

        glm::mat4 projection = glm::perspective(
            glm::radians(45.0f),
            (float)WINDOW_WIDTH / WINDOW_HEIGHT,
            0.1f,
            100.0f);

        shader.use();
        shader.setMat4("viewProjection", projection * view);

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