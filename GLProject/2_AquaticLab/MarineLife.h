#pragma once

class MarineLife
{
public:
    MarineLife();

    void Draw();
    void Update(float deltaTime);

private:
    void DrawFish();
    void DrawCoral();
    void DrawSeaPlants();
};