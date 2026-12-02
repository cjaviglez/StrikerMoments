#pragma once

#include "raylib.h"
#include <random>
#include <vector>

namespace soccer {

struct Particle {
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    Color color{WHITE};
    float size = 6.0f;
    float life = 0.0f;
    float maxLife = 1.0f;
    float rotation = 0.0f;
    float rotSpeed = 0.0f;
    float gravity = 300.0f;
    bool isRect = false; // Confetti rectangles vs glowing sparks/puffs
};

class ParticleSystem {
public:
    void clear();
    void update(float dt);
    void draw() const;

    void spawnGoalConfetti(Vector2 origin, int count, std::mt19937& rng);
    void spawnPostSparks(Vector2 origin, std::mt19937& rng);
    void spawnTurfPuff(Vector2 origin, std::mt19937& rng);
    void spawnSaveBurst(Vector2 origin, std::mt19937& rng);

private:
    std::vector<Particle> particles_;
};

} // namespace soccer
