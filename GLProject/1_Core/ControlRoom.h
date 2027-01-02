#pragma once

#include "GameObject.h"

class ControlRoom : public GameObject
{
public:
    ControlRoom();
    void draw(const Shader& shader) const override;
private:
    Primitive cube;
};