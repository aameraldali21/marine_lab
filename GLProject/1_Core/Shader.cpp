#include "Shader.h"
#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>

unsigned int Shader::compile(unsigned int type, const char* code) const
{
    unsigned int shader = glCreateShader(type);
    glShaderSource(shader, 1, &code, nullptr);
    glCompileShader(shader);
    int ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[512];
        glGetShaderInfoLog(shader, 512, nullptr, log);
        std::cout << "Compilation error(shader error):\n" << log << std::endl;
    }
    return shader;
}

Shader::Shader(const char* vertexCode, const char* fragmentCode)
{
    unsigned int vertex = compile(GL_VERTEX_SHADER, vertexCode);
    unsigned int fragment = compile(GL_FRAGMENT_SHADER, fragmentCode);
    program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    int ok;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[512];
        glGetProgramInfoLog(program, 512, nullptr, log);
        std::cout << "Shader linking error:\n" << log << std::endl;
    }
    glDeleteShader(vertex);
    glDeleteShader(fragment);
}

void Shader::use() const
{
    glUseProgram(program);
}

int Shader::find(const char* name) const
{
    return glGetUniformLocation(program, name);
}

void Shader::setMat4(const char* name, const glm::mat4& value) const
{
    glUniformMatrix4fv(find(name), 1, GL_FALSE, glm::value_ptr(value));
}

void Shader::setVec3(const char* name, const glm::vec3& value) const
{
    glUniform3fv(find(name), 1, glm::value_ptr(value));
}

void Shader::setFloat(const char* name, float value) const
{
    glUniform1f(find(name), value);
}

void Shader::setInt(const char* name, int value) const
{
    glUniform1i(find(name), value);
}