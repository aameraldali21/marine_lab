#pragma once
#include "Shader.h"
#include "Primitive.h"

class GameObject
{
public:
    virtual ~GameObject() {}
    virtual void update(float /*dt*/) {}
    virtual void draw(const Shader& shader) const = 0;
    virtual void drawTransparent(const Shader& /*shader*/) const {}
};