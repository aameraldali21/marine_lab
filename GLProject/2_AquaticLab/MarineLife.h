#pragma once

#include "../1_Core/GameObject.h"

class MarineLife : public GameObject
{
public:
    MarineLife();

    void update(float dt) override;

    void draw(const Shader &shader) const override;

private:
    Primitive body;
    Primitive tail;
    float time;
    unsigned int rockTexture;
    unsigned int rockTexture2;
};