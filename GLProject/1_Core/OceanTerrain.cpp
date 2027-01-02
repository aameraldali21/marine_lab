#include "OceanTerrain.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <vector>

namespace
{
    float terrainHeight(float x, float z)
    {
        float waves = 0.35f * std::sin(x * 0.35f) + 0.25f * std::cos(z * 0.4f);
        float trench = 1.8f * std::exp( -((x - 3.0f) * (x - 3.0f)) / 12.0f );
        float depth = 1.8f + trench;
        return -depth + waves;
    }

    Primitive makeTerrain()
    {
        const int divisions = 80;
        const float extent = 20.0f;   // x&z -20-->20
        const float spacing = (2.0f * extent) / divisions; //0.5 unit between adjacnet vertices
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;

        for (int z = 0; z <= divisions; z++)
        {
            for (int x = 0; x <= divisions; x++)
            {
                float px = -extent + x * spacing;
                float pz = -extent + z * spacing;
                float py = terrainHeight(px, pz);

                float left  = terrainHeight(px - spacing, pz);
                float right = terrainHeight(px + spacing, pz);
                float down  = terrainHeight(px, pz - spacing);
                float up    = terrainHeight(px, pz + spacing);
                glm::vec3 normal = glm::normalize(
                    glm::vec3(left - right, 2.0f * spacing, down - up)
                );

                vertices.push_back({
                    glm::vec3(px, py, pz),
                    normal,
                    glm::vec2(float(x) / divisions, float(z) / divisions)
                });
            }
        }

        const unsigned int rowSize = divisions + 1;
        for (int z = 0; z < divisions; z++)
        {
            for (int x = 0; x < divisions; x++)
            {
                unsigned int a = z * rowSize + x;
                unsigned int b = a + rowSize;
                unsigned int c = a + 1;                     // a c 
                unsigned int d = b + 1;                     // b d    //square grid
                                    
                indices.push_back(a);         // abc traingle
                indices.push_back(b);
                indices.push_back(c);

                indices.push_back(c);        // cbd traingle
                indices.push_back(b);
                indices.push_back(d);
            }
        }
        return Primitive(vertices, indices);
    }
}

OceanTerrain::OceanTerrain()
    : terrain(makeTerrain()),
      rock(makeBox())  {}  

void OceanTerrain::draw(const Shader& shader) const
{
    shader.use();
    glm::mat4 model(1.0f);
    shader.setMat4("model", model);
    shader.setVec3("color", glm::vec3(0.48f, 0.39f, 0.25f)); //sandy brown color
    shader.setFloat("alpha", 1.0f);
    terrain.draw();
    
    const glm::vec3 positions[] = {       //five rocks
        {-10.0f, 0.0f, -5.0f}, 
        {-6.0f,  0.0f,  4.0f},
        { 0.0f,  0.0f, -8.0f},
        { 7.0f,  0.0f,  5.0f},
        {12.0f,  0.0f, -3.0f}
    };
    const glm::vec3 sizes[] = {
        {1.5f, 0.8f, 1.2f},
        {0.9f, 0.6f, 1.0f},
        {2.0f, 1.0f, 1.5f},
        {1.2f, 0.7f, 1.1f},
        {1.7f, 0.9f, 1.3f}
    };

    shader.setVec3("color", glm::vec3(0.30f, 0.32f, 0.34f));
    for (int i = 0; i < 5; i++)
    {
        glm::vec3 center = positions[i];
        center.y = terrainHeight(center.x, center.z) + sizes[i].y;
        glm::mat4 rockModel(1.0f);
        rockModel = glm::translate(rockModel, center);
        rockModel = glm::scale(rockModel, sizes[i]);
        shader.setMat4("model", rockModel);
        rock.draw();
    }
}
             

                    