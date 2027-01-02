#pragma once

#include "../1_Core/GameObject.h"
#include "MarineLife.h"
#include "Glass.h"
#include "1_Core/Texture.h"

class Aquarium : public GameObject
{
public:
    Aquarium();

    void update(float dt) override;
    void draw(const Shader &shader) const override;
    void drawTransparent(const Shader &shader) const override;

private:
        void drawStructure(const Shader &shader) const;

    void drawAquariums(const Shader &shader) const;
    void drawResearchEquipment(const Shader &shader) const;
    void drawWindows(const Shader &shader) const;

    Primitive floor;
    MarineLife marineLife;
    Glass glass;
    unsigned int floorTexture;
    unsigned int metalTexture;
    unsigned int rustTexture;
    unsigned int sandTexture;
    unsigned int diamondTexture;
    unsigned int concreteTexture;
};