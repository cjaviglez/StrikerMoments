#include "render/ParticleSystem.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace soccer {

void ParticleSystem::clear() {
    particles_.clear();
}

void ParticleSystem::update(float dt) {
    for (auto& p : particles_) {
        p.life += dt;
        p.vel.y += p.gravity * dt;
        p.vel.x *= (1.0f - 0.65f * dt);
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.rotation += p.rotSpeed * dt;
    }

    particles_.erase(
        std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) {
            return p.life >= p.maxLife;
        }),
        particles_.end()
    );
}

void ParticleSystem::draw() const {
    for (const auto& p : particles_) {
        float t = 1.0f - (p.life / p.maxLife);
        Color c = p.color;
        c.a = static_cast<unsigned char>(std::clamp(t * 255.0f, 0.0f, 255.0f));
        if (p.isRect) {
            Rectangle r{p.pos.x, p.pos.y, p.size * 1.4f, p.size * 0.7f};
            DrawRectanglePro(r, {r.width * 0.5f, r.height * 0.5f}, p.rotation, c);
        } else {
            DrawCircleV(p.pos, p.size * (0.4f + 0.6f * t), c);
        }
    }
}

void ParticleSystem::spawnGoalConfetti(Vector2 origin, int count, std::mt19937& rng) {
    static const std::array<Color, 7> palette = {{
        {255, 214, 10, 255},  // Gold
        {255, 64, 129, 255},  // Hot pink
        {0, 230, 172, 255},   // Mint
        {52, 211, 255, 255},  // Cyan
        {179, 102, 255, 255}, // Violet
        {255, 118, 56, 255},  // Sunset orange
        {255, 255, 255, 255}  // White
    }};

    std::uniform_real_distribution<float> angDist(-3.14159f, 0.0f);
    std::uniform_real_distribution<float> spdDist(160.0f, 560.0f);
    std::uniform_real_distribution<float> sizeDist(6.0f, 12.0f);
    std::uniform_real_distribution<float> lifeDist(1.0f, 2.0f);
    std::uniform_real_distribution<float> rotDist(-360.0f, 360.0f);

    for (int i = 0; i < count; ++i) {
        float a = angDist(rng);
        float s = spdDist(rng);
        Particle p;
        p.pos = origin;
        p.vel = {std::cos(a) * s, std::sin(a) * s - 90.0f};
        p.color = palette[rng() % palette.size()];
        p.size = sizeDist(rng);
        p.maxLife = lifeDist(rng);
        p.rotation = rotDist(rng);
        p.rotSpeed = rotDist(rng);
        p.gravity = 380.0f;
        p.isRect = true;
        particles_.push_back(p);
    }
}

void ParticleSystem::spawnPostSparks(Vector2 origin, std::mt19937& rng) {
    std::uniform_real_distribution<float> angDist(0.0f, 6.28318f);
    std::uniform_real_distribution<float> spdDist(120.0f, 420.0f);
    std::uniform_real_distribution<float> lifeDist(0.30f, 0.65f);

    for (int i = 0; i < 28; ++i) {
        float a = angDist(rng);
        float s = spdDist(rng);
        Particle p;
        p.pos = origin;
        p.vel = {std::cos(a) * s, std::sin(a) * s};
        p.color = (i % 2 == 0) ? Color{255, 232, 110, 255} : Color{255, 145, 50, 255};
        p.size = 4.5f;
        p.maxLife = lifeDist(rng);
        p.gravity = 520.0f;
        p.isRect = false;
        particles_.push_back(p);
    }
}

void ParticleSystem::spawnTurfPuff(Vector2 origin, std::mt19937& rng) {
    std::uniform_real_distribution<float> vxDist(-110.0f, 110.0f);
    std::uniform_real_distribution<float> vyDist(-140.0f, -35.0f);
    std::uniform_real_distribution<float> lifeDist(0.28f, 0.55f);

    for (int i = 0; i < 14; ++i) {
        Particle p;
        p.pos = origin;
        p.vel = {vxDist(rng), vyDist(rng)};
        p.color = (i % 3 == 0) ? Color{240, 255, 240, 220} : Color{72, 214, 96, 230};
        p.size = 5.0f;
        p.maxLife = lifeDist(rng);
        p.gravity = 420.0f;
        p.isRect = false;
        particles_.push_back(p);
    }
}

void ParticleSystem::spawnSaveBurst(Vector2 origin, std::mt19937& rng) {
    std::uniform_real_distribution<float> angDist(0.0f, 6.28318f);
    std::uniform_real_distribution<float> spdDist(90.0f, 280.0f);
    std::uniform_real_distribution<float> lifeDist(0.35f, 0.70f);

    for (int i = 0; i < 20; ++i) {
        float a = angDist(rng);
        float s = spdDist(rng);
        Particle p;
        p.pos = origin;
        p.vel = {std::cos(a) * s, std::sin(a) * s};
        p.color = (i % 2 == 0) ? Color{70, 235, 255, 255} : Color{255, 255, 255, 255};
        p.size = 5.5f;
        p.maxLife = lifeDist(rng);
        p.gravity = 260.0f;
        p.isRect = false;
        particles_.push_back(p);
    }
}

} // namespace soccer
