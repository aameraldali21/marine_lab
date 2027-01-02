#pragma once

#include "GameObject.h"

class OceanTerrain : public GameObject
{
public:
    OceanTerrain();
    void draw(const Shader& shader) const override;
private:
    Primitive terrain;
    Primitive rock;
};