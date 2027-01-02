#pragma once
#include <glm/glm.hpp>
#include <vector>

struct Box
{
    glm::vec3 min;
    glm::vec3 max;
    bool solid = true;
};

class Collision
{
public:
    int addBox(const glm::vec3 &center, const glm::vec3 &halfSize);
    void setSolid(int id, bool solid);
    bool isBlocked(const glm::vec3 &point, float radius) const;

private:
    std::vector<Box> boxes;
};