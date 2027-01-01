#include "Aquarium.h"

Aquarium::Aquarium()
{
}

void Aquarium::update(float dt)
{
}

void Aquarium::draw(const Shader& shader) const
{
    drawStructure(shader);
    drawResearchEquipment(shader);
}

void Aquarium::drawTransparent(const Shader& shader) const
{
    drawAquariums(shader);
}

void Aquarium::drawStructure(const Shader& shader) const
{
}

void Aquarium::drawAquariums(const Shader& shader) const
{
}

void Aquarium::drawResearchEquipment(const Shader& shader) const
{
}