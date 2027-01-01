#include "Primitive.h"
#include <glad/glad.h>
#include <cstddef>

Primitive::Primitive(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices)
{
    unsigned int vbo, ebo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    indexCount = (int)indices.size();
    int stride = sizeof(Vertex);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(Vertex, position));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(Vertex, uv));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
}


void Primitive::draw() const
{
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, 0);
}


Primitive makeBox()
{
    glm::vec3 faces[6][3] =   // ev.face: normal, right, up
    {
        { { 0, 0, 1}, { 1, 0, 0}, {0, 1, 0} },   // front face
        { { 0, 0,-1}, {-1, 0, 0}, {0, 1, 0} },   // back
        { { 1, 0, 0}, { 0, 0,-1}, {0, 1, 0} },   // right
        { {-1, 0, 0}, { 0, 0, 1}, {0, 1, 0} },   // left
        { { 0, 1, 0}, { 1, 0, 0}, {0, 0,-1} },   // top
        { { 0,-1, 0}, { 1, 0, 0}, {0, 0, 1} }    // bottom
    };
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    for (int f = 0; f < 6; f++)
    {
        glm::vec3 normal,right,up ;
        normal = faces[f][0];
        right = faces[f][1];
        up = faces[f][2];
        unsigned int first = (unsigned int)vertices.size();
        vertices.push_back({ normal - right - up, normal, {0, 0} });
        vertices.push_back({ normal + right - up, normal, {1, 0} });
        vertices.push_back({ normal + right + up, normal, {1, 1} });
        vertices.push_back({ normal - right + up, normal, {0, 1} });
        for (unsigned int i : { 0u, 1u, 2u, 2u, 3u, 0u })
        {
           indices.push_back(first + i);
        }
    }
    return Primitive(vertices, indices);
}