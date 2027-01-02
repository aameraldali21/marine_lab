#pragma once

#include "../1_Core/GameObject.h"

class Glass : public GameObject
{
public:
    Glass();

    void draw(const Shader& shader) const override;
    void drawTransparent(const Shader& shader) const override;

private:
    Primitive glassPanel;
};