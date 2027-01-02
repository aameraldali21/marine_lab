#pragma once
#include <glm/glm.hpp>

class Shader
{
public:
    Shader(const char *vertexCode, const char *fragmentCode);
    void use() const;
    void setMat4(const char *name, const glm::mat4 &value) const;
    void setVec3(const char *name, const glm::vec3 &value) const;
    void setFloat(const char *name, float value) const;
    void setInt(const char *name, int value) const;

private:
    unsigned int program;
    unsigned int compile(unsigned int type, const char *code) const;
    int find(const char *name) const;
};