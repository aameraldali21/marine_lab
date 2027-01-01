#pragma once
#include <glm/glm.hpp>
#include <vector>

struct Vertex
{
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
};

class Primitive
{
public:
    Primitive(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices);
    void draw() const;

private:
    unsigned int vao = 0;
    int indexCount = 0;
};

Primitive makeBox();