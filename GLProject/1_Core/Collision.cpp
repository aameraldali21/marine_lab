#include "Collision.h"

int Collision::addBox(const glm::vec3& center, const glm::vec3& halfSize)
{
    boxes.push_back({ center - halfSize, center + halfSize });
    return (int)boxes.size() - 1;
}


void Collision::setSolid(int id, bool solid)
{
    if (id >= 0 && id < (int)boxes.size())
    {
        boxes[id].solid = solid;
    }
}


bool Collision::isBlocked(const glm::vec3& point, float radius) const
{
    for (const Box& box : boxes)
    {
        if (!box.solid) continue;
        glm::vec3 low = box.min - radius;
        glm::vec3 high = box.max + radius;
        if (point.x > low.x && point.x < high.x &&
            point.y > low.y && point.y < high.y &&
            point.z > low.z && point.z < high.z) return true;
    }
    return false;
}