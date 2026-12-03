#include "render/PitchRenderer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

namespace soccer {

namespace {
Color lerpColor(Color a, Color b, float t) {
    t = clampf(t, 0.0f, 1.0f);
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t)
    };
}

Color darkenColor(Color c, float factor) {
    return Color{
        static_cast<unsigned char>(clampf(c.r * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(clampf(c.g * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(clampf(c.b * factor, 0.0f, 255.0f)),
        c.a
    };
}

Color lightenColor(Color c, float amount) {
    return Color{
        static_cast<unsigned char>(clampf(c.r + (255.0f - c.r) * amount, 0.0f, 255.0f)),
        static_cast<unsigned char>(clampf(c.g + (255.0f - c.g) * amount, 0.0f, 255.0f)),
        static_cast<unsigned char>(clampf(c.b + (255.0f - c.b) * amount, 0.0f, 255.0f)),
        c.a
    };
}
} // namespace

PitchRenderer::PitchRenderer() {
    std::mt19937 defaultRng(42);
    initCrowd(defaultRng);
}

void PitchRenderer::loadAssets() {
    const std::string appDir = GetApplicationDirectory();
    const std::array<std::string, 4> candidates = {
        appDir + "resources/ui_font.ttf",
        "resources/ui_font.ttf",
        "../resources/ui_font.ttf",
        appDir + "../resources/ui_font.ttf"
    };

    for (const auto& path : candidates) {
        if (FileExists(path.c_str())) {
            uiFont_ = LoadFontEx(path.c_str(), 64, nullptr, 0);
            if (uiFont_.texture.id != 0) {
                SetTextureFilter(uiFont_.texture, TEXTURE_FILTER_BILINEAR);
                hasCustomFont_ = true;
                return;
            }
        }
    }
    hasCustomFont_ = false;
}

void PitchRenderer::unloadAssets() {
    if (hasCustomFont_) {
        UnloadFont(uiFont_);
        hasCustomFont_ = false;
    }
}

void PitchRenderer::drawText(const char* text, float x, float y, float fontSize, Color color) const {
    if (hasCustomFont_) {
        DrawTextEx(uiFont_, text, {x, y}, fontSize, 1.0f, color);
    } else {
        DrawText(text, static_cast<int>(x), static_cast<int>(y), static_cast<int>(fontSize), color);
    }
}

void PitchRenderer::drawTextShadow(const char* text, float x, float y, float fontSize, Color color, float offset) const {
    drawText(text, x + offset, y + offset, fontSize, Color{8, 12, 24, 150});
    drawText(text, x, y, fontSize, color);
}

float PitchRenderer::measureText(const char* text, float fontSize) const {
    if (hasCustomFont_) {
        return MeasureTextEx(uiFont_, text, fontSize, 1.0f).x;
    }
    return static_cast<float>(MeasureText(text, static_cast<int>(fontSize)));
}

void PitchRenderer::drawTextCentered(const char* text, float centerX, float y, float fontSize, Color color, bool shadow) const {
    float w = measureText(text, fontSize);
    if (shadow) {
        drawTextShadow(text, centerX - w * 0.5f, y, fontSize, color);
    } else {
        drawText(text, centerX - w * 0.5f, y, fontSize, color);
    }
}

void PitchRenderer::initCrowd(std::mt19937& rng) {
    static const std::array<Color, 9> fanPalette = {{
        {255, 82, 82, 255},
        {255, 214, 10, 255},
        {64, 196, 255, 255},
        {105, 240, 174, 255},
        {255, 110, 199, 255},
        {255, 158, 64, 255},
        {179, 136, 255, 255},
        {245, 248, 255, 255},
        {46, 204, 113, 255}
    }};

    crowd_.clear();
    std::uniform_real_distribution<float> phaseDist(0.0f, 6.28318f);
    std::uniform_real_distribution<float> jitterDist(-5.0f, 5.0f);

    for (int row = 0; row < 7; ++row) {
        float y = 190.0f + row * 22.0f;
        int count = 58;
        for (int col = 0; col < count; ++col) {
            float x = 14.0f + col * (static_cast<float>(kScreenW - 28) / static_cast<float>(count - 1)) + jitterDist(rng);
            CrowdFan fan;
            fan.x = x;
            fan.baseY = y + jitterDist(rng) * 0.4f;
            fan.phase = phaseDist(rng);
            fan.radius = 5.5f + row * 0.45f;
            fan.shirtColor = fanPalette[rng() % fanPalette.size()];
            fan.hasFlag = (row >= 1 && row <= 5 && (rng() % 18 == 0));
            fan.flagColor = fanPalette[rng() % fanPalette.size()];
            crowd_.push_back(fan);
        }
    }
}

void PitchRenderer::update(float dt) {
    animTime_ += dt;
    if (netRippleTimer_ > 0.0f) {
        netRippleTimer_ = std::max(0.0f, netRippleTimer_ - dt);
    }
    if (crowdCheerTimer_ > 0.0f) {
        crowdCheerTimer_ = std::max(0.0f, crowdCheerTimer_ - dt);
    }
    if (shakeTimer_ > 0.0f) {
        shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    }
}

void PitchRenderer::resetForScenario() {
    ballTrail_.clear();
    netRippleTimer_ = 0.0f;
}

void PitchRenderer::triggerNetRipple(const Vec2& impactGoal) {
    netRippleImpact_ = impactGoal;
    netRippleTimer_ = 1.6f;
}

void PitchRenderer::triggerCrowdCheer(float duration) {
    crowdCheerTimer_ = std::max(crowdCheerTimer_, duration);
}

void PitchRenderer::triggerScreenShake(float intensity) {
    shakeIntensity_ = intensity;
    shakeTimer_ = 0.28f;
}

float PitchRenderer::projectScale(float z) {
    float zc = clampf(z, -0.15f, 1.30f);
    return lerpf(1.52f, 1.0f, clampf(zc, 0.0f, 1.25f));
}

float PitchRenderer::projectGroundY(float z) {
    float zc = clampf(z, -0.15f, 1.35f);
    float zp = (zc >= 0.0f) ? std::pow(zc, 0.86f) : zc;
    return lerpf(640.0f, kGoalBottomY, zp);
}

Vector2 PitchRenderer::project3D(float x, float y, float z) {
    float s = projectScale(z);
    float groundY = projectGroundY(z);
    float sx = kGoalCenterX + x * kGoalHalfW * s;
    float sy = groundY - y * kGoalHeight * s;
    return {sx, sy};
}

Vec2 PitchRenderer::screenToGoal(Vector2 mousePos) {
    return {
        (mousePos.x - kGoalCenterX) / kGoalHalfW,
        (kGoalBottomY - mousePos.y) / kGoalHeight
    };
}

void PitchRenderer::drawSkyAndFloodlights(float timeSec) const {
    // Rich golden-hour stadium sky gradient
    DrawRectangleGradientV(0, 0, kScreenW, 130, Color{16, 74, 186, 255}, Color{62, 178, 252, 255});
    DrawRectangleGradientV(0, 100, kScreenW, 85, Color{62, 178, 252, 0}, Color{255, 212, 128, 175});

    // Warm radiant sun halo above the center grandstand
    DrawCircleGradient(kScreenW / 2, 160, 220.0f, Color{255, 238, 170, 95}, Color{255, 220, 140, 0});

    // Layered soft sunlit clouds
    for (int i = 0; i < 6; ++i) {
        float cx = std::fmod(90.0f + i * 245.0f + timeSec * (7.0f + i * 2.0f), static_cast<float>(kScreenW + 220)) - 110.0f;
        float cy = 40.0f + (i % 3) * 28.0f;
        Color cloudBottom{225, 238, 255, 175};
        Color cloudTop{255, 255, 255, 220};
        DrawCircle(static_cast<int>(cx + 2), static_cast<int>(cy + 4), 25.0f, cloudBottom);
        DrawCircle(static_cast<int>(cx + 26), static_cast<int>(cy + 2), 30.0f, cloudBottom);
        DrawCircle(static_cast<int>(cx + 54), static_cast<int>(cy + 4), 23.0f, cloudBottom);
        DrawCircle(static_cast<int>(cx), static_cast<int>(cy), 24.0f, cloudTop);
        DrawCircle(static_cast<int>(cx + 24), static_cast<int>(cy - 8), 29.0f, cloudTop);
        DrawCircle(static_cast<int>(cx + 52), static_cast<int>(cy), 22.0f, cloudTop);
    }

    // Sleek stadium floodlight towers with volumetric glow beams
    auto drawTower = [](float x, bool rightSide) {
        // Volumetric light cone
        Vector2 apex{x, 48};
        Vector2 b1{rightSide ? x - 340.0f : x + 70.0f, 290.0f};
        Vector2 b2{rightSide ? x - 70.0f : x + 340.0f, 290.0f};
        DrawTriangle(apex, b1, b2, Color{255, 248, 200, 26});

        // Truss mast
        DrawRectangle(static_cast<int>(x - 7), 48, 14, 130, Color{36, 48, 76, 255});
        DrawRectangle(static_cast<int>(x - 7), 48, 4, 130, Color{62, 80, 118, 255});
        // Light bank frame
        DrawRectangleRounded({x - 38, 26, 76, 34}, 0.25f, 6, Color{24, 34, 58, 255});
        DrawRectangleRoundedLinesEx({x - 38, 26, 76, 34}, 0.25f, 6, 2.0f, Color{92, 118, 168, 220});
        for (int r = 0; r < 2; ++r) {
            for (int c = 0; c < 4; ++c) {
                float lx = x - 24 + c * 16;
                float ly = 36 + r * 14;
                DrawCircle(static_cast<int>(lx), static_cast<int>(ly), 7.0f, Color{255, 245, 190, 85});
                DrawCircle(static_cast<int>(lx), static_cast<int>(ly), 4.2f, Color{255, 253, 232, 255});
            }
        }
    };
    drawTower(296.0f, false);
    drawTower(kScreenW - 296.0f, true);

    // Architectural stadium canopy roof with diagonal steel trusses
    DrawRectangleGradientV(0, 148, kScreenW, 30, Color{20, 30, 56, 255}, Color{36, 52, 88, 255});
    for (int x = 0; x < kScreenW; x += 64) {
        DrawLineEx({static_cast<float>(x), 148}, {static_cast<float>(x + 32), 174}, 2.0f, Color{88, 112, 160, 110});
        DrawLineEx({static_cast<float>(x + 32), 174}, {static_cast<float>(x + 64), 148}, 2.0f, Color{88, 112, 160, 110});
    }
    DrawRectangle(0, 174, kScreenW, 5, Color{255, 214, 10, 235});
}

void PitchRenderer::drawCrowdAndBoards(const TeamPalette& team, float timeSec) const {
    // Tiered deep stadium grandstand
    DrawRectangleGradientV(0, 179, kScreenW, 177, Color{24, 32, 58, 255}, Color{42, 54, 88, 255});
    // Upper/lower deck divider railing
    DrawRectangle(0, 256, kScreenW, 6, Color{18, 24, 44, 240});
    DrawRectangle(0, 256, kScreenW, 2, Color{130, 155, 200, 140});
    for (int row = 0; row < 7; ++row) {
        DrawLine(0, 195 + row * 22, kScreenW, 195 + row * 22, Color{255, 255, 255, 16});
    }

    // Animated colorful crowd + waving supporter flags!
    bool cheering = (crowdCheerTimer_ > 0.0f);
    float bounceAmp = cheering ? 10.5f : 1.8f;
    float bounceFreq = cheering ? 15.0f : 3.2f;

    for (const auto& fan : crowd_) {
        float jump = std::abs(std::sin(timeSec * bounceFreq + fan.phase)) * bounceAmp;
        float fy = fan.baseY - jump;

        // Subtle shadow + vibrant supporter jersey + head
        DrawCircle(static_cast<int>(fan.x), static_cast<int>(fy + 5), fan.radius * 1.2f, Color{10, 14, 28, 100});
        DrawCircle(static_cast<int>(fan.x), static_cast<int>(fy + 3), fan.radius * 1.15f, fan.shirtColor);
        DrawCircle(static_cast<int>(fan.x - 1), static_cast<int>(fy + 2), fan.radius * 0.55f, lightenColor(fan.shirtColor, 0.25f));
        DrawCircle(static_cast<int>(fan.x), static_cast<int>(fy - fan.radius * 0.68f), fan.radius * 0.68f, Color{245, 212, 184, 255});

        if (fan.hasFlag) {
            float wave = std::sin(timeSec * (cheering ? 12.0f : 4.5f) + fan.phase) * (cheering ? 8.0f : 4.0f);
            Vector2 poleBase{fan.x + 6, fy};
            Vector2 poleTop{fan.x + 8 + wave * 0.3f, fy - 24};
            DrawLineEx(poleBase, poleTop, 2.0f, Color{230, 236, 248, 220});
            DrawTriangle(poleTop,
                         {poleTop.x, poleTop.y + 11},
                         {poleTop.x + 16, poleTop.y + 5 + wave * 0.4f},
                         fan.flagColor);
        }
    }

    // Glowing stadium LED perimeter ad-boards with glossy scanline highlight
    DrawRectangle(0, 353, kScreenW, 36, Color{14, 20, 38, 255});
    Color pCol = toRayColor(team.primary);
    Color sCol = toRayColor(team.secondary);
    int panelW = 190;
    float scrollOffset = std::fmod(timeSec * 38.0f, static_cast<float>(panelW * 2));
    for (int i = -2; i < 10; ++i) {
        float px = i * panelW - scrollOffset;
        Color bg = (i % 2 == 0) ? pCol : sCol;
        Color txt = (i % 2 == 0) ? Color{14, 20, 38, 255} : Color{255, 255, 255, 255};
        DrawRectangle(static_cast<int>(px), 356, panelW - 4, 30, bg);
        DrawRectangle(static_cast<int>(px), 356, panelW - 4, 8, Color{255, 255, 255, 42});
        const char* label = (i % 2 == 0) ? "STRIKER MOMENTS" : "GOALRUSH CUP";
        drawText(label, px + 14.0f, 364.0f, 14.0f, txt);
    }
    DrawLineEx({0, 389}, {static_cast<float>(kScreenW), 389}, 3.0f, Color{255, 255, 255, 235});
}

void PitchRenderer::drawPitchGrass(float timeSec) const {
    // Richer mowed alternating emerald & sunny-lime perspective grass stripes
    const int numStripes = 10;
    float topY = 388.0f;
    float botY = static_cast<float>(kScreenH);
    for (int i = 0; i < numStripes; ++i) {
        float t0 = std::pow(static_cast<float>(i) / numStripes, 1.32f);
        float t1 = std::pow(static_cast<float>(i + 1) / numStripes, 1.32f);
        float y0 = lerpf(topY, botY, t0);
        float y1 = lerpf(topY, botY, t1);
        Color stripe = (i % 2 == 0) ? Color{28, 174, 72, 255} : Color{44, 204, 88, 255};
        DrawRectangle(0, static_cast<int>(y0), kScreenW, static_cast<int>(y1 - y0 + 2), stripe);
    }

    // Subtle sunlit stadium spotlight glow over the penalty box
    DrawCircleGradient(kScreenW / 2, 505, 420.0f, Color{255, 255, 210, 24}, Color{255, 255, 210, 0});

    // Crisp white chalk pitch markings in perspective
    Color chalk{250, 254, 255, 232};
    DrawLineEx({0, kGoalBottomY}, {static_cast<float>(kScreenW), kGoalBottomY}, 4.5f, chalk);

    // 6-yard box
    Vector2 sixTL = project3D(-1.35f, 0.0f, 1.0f);
    Vector2 sixTR = project3D(1.35f, 0.0f, 1.0f);
    Vector2 sixBL = project3D(-1.35f, 0.0f, 0.65f);
    Vector2 sixBR = project3D(1.35f, 0.0f, 0.65f);
    DrawLineEx(sixTL, sixBL, 3.2f, chalk);
    DrawLineEx(sixTR, sixBR, 3.2f, chalk);
    DrawLineEx(sixBL, sixBR, 3.2f, chalk);

    // 18-yard penalty area
    Vector2 penTL = project3D(-2.3f, 0.0f, 1.0f);
    Vector2 penTR = project3D(2.3f, 0.0f, 1.0f);
    Vector2 penBL = project3D(-2.3f, 0.0f, 0.06f);
    Vector2 penBR = project3D(2.3f, 0.0f, 0.06f);
    DrawLineEx(penTL, penBL, 3.8f, chalk);
    DrawLineEx(penTR, penBR, 3.8f, chalk);
    DrawLineEx(penBL, penBR, 3.8f, chalk);

    // Penalty box D-arc at the bottom edge of the 18-yard box
    Vector2 arcCenter = project3D(0.0f, 0.0f, 0.06f);
    DrawRingLines(arcCenter, 136.0f, 140.0f, 14.0f, 166.0f, 28, Color{250, 254, 255, 195});

    // Crisp penalty spot
    Vector2 spot = project3D(0.0f, 0.0f, 0.0f);
    DrawEllipse(static_cast<int>(spot.x), static_cast<int>(spot.y), 12.0f, 5.5f, chalk);

    // Fluttering bright neon-orange corner flags at far left & right of goal line
    auto drawCornerFlag = [&](float fx, bool flip) {
        float wave = std::sin(timeSec * 6.0f + fx) * 4.5f;
        DrawEllipse(static_cast<int>(fx), static_cast<int>(kGoalBottomY + 2), 9.0f, 3.5f, Color{0, 0, 0, 75});
        DrawLineEx({fx, kGoalBottomY}, {fx, kGoalBottomY - 46}, 3.2f, WHITE);
        if (!flip) {
            // Counter-clockwise winding pointing right
            DrawTriangle(
                {fx, kGoalBottomY - 45},
                {fx, kGoalBottomY - 29},
                {fx + 24.0f, kGoalBottomY - 37.0f + wave},
                Color{255, 108, 28, 255}
            );
        } else {
            // Counter-clockwise winding pointing left
            DrawTriangle(
                {fx, kGoalBottomY - 45},
                {fx - 24.0f, kGoalBottomY - 37.0f + wave},
                {fx, kGoalBottomY - 29},
                Color{255, 108, 28, 255}
            );
        }
    };
    drawCornerFlag(32.0f, false);
    drawCornerFlag(static_cast<float>(kScreenW - 32), true);
}

void PitchRenderer::drawGoalAndNet(bool showTopBinsGlow, float timeSec) const {
    float leftX = kGoalCenterX - kGoalHalfW;
    float rightX = kGoalCenterX + kGoalHalfW;
    float topY = kGoalBottomY - kGoalHeight;
    float botY = kGoalBottomY;

    float backInsetX = 36.0f;
    float backDropY = 26.0f;
    float backLeft = leftX + backInsetX;
    float backRight = rightX - backInsetX;
    float backTop = topY + backDropY;
    float backBot = botY - 8.0f;

    // Shaded goal mouth interior for strong depth contrast
    DrawRectangleGradientV(static_cast<int>(backLeft), static_cast<int>(backTop),
                           static_cast<int>(backRight - backLeft), static_cast<int>(backBot - backTop),
                           Color{10, 24, 42, 105}, Color{10, 24, 42, 52});

    // Subtle pulsing golden TOP BINS bonus target arcs when aiming!
    if (showTopBinsGlow) {
        float pulse = 0.55f + 0.45f * std::sin(timeSec * 4.5f);
        Color glow{255, 224, 72, static_cast<unsigned char>(55 + 45 * pulse)};
        DrawCircleSector({leftX + 10, topY + 10}, 56.0f, 0.0f, 90.0f, 16, glow);
        DrawCircleSector({rightX - 10, topY + 10}, 56.0f, 90.0f, 180.0f, 16, glow);
    }

    // Dynamic rippling net mesh
    const int cols = 22;
    const int rows = 10;
    float rippleAmp = (netRippleTimer_ > 0.0f) ? (16.0f * (netRippleTimer_ / 1.6f)) : 0.0f;
    float impU = clampf((netRippleImpact_.x + 1.0f) * 0.5f, 0.0f, 1.0f);
    float impV = clampf(1.0f - netRippleImpact_.y, 0.0f, 1.0f);

    auto netPoint = [&](int c, int r) -> Vector2 {
        float u = static_cast<float>(c) / static_cast<float>(cols);
        float v = static_cast<float>(r) / static_cast<float>(rows);
        float px = lerpf(backLeft, backRight, u);
        float py = lerpf(backTop, backBot, v);
        if (rippleAmp > 0.1f) {
            float du = u - impU;
            float dv = v - impV;
            float d = std::sqrt(du * du + dv * dv);
            float wave = std::sin(d * 18.0f - animTime_ * 20.0f) * std::exp(-d * 3.0f) * rippleAmp;
            px += wave * (du >= 0.0f ? 0.65f : -0.65f);
            py += wave;
        }
        return {px, py};
    };

    Color netColor{245, 250, 255, 148};
    for (int c = 0; c <= cols; ++c) {
        for (int r = 0; r < rows; ++r) {
            DrawLineEx(netPoint(c, r), netPoint(c, r + 1), 1.4f, netColor);
        }
    }
    for (int r = 0; r <= rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            DrawLineEx(netPoint(c, r), netPoint(c + 1, r), 1.4f, netColor);
        }
    }

    // Side & top net panels
    for (int i = 1; i < 6; ++i) {
        float t = static_cast<float>(i) / 6.0f;
        DrawLineEx({leftX, lerpf(topY, botY, t)}, {backLeft, lerpf(backTop, backBot, t)}, 1.3f, netColor);
        DrawLineEx({rightX, lerpf(topY, botY, t)}, {backRight, lerpf(backTop, backBot, t)}, 1.3f, netColor);
        DrawLineEx({lerpf(leftX, rightX, t), topY}, {lerpf(backLeft, backRight, t), backTop}, 1.3f, netColor);
    }

    // Back steel stanchions
    DrawLineEx({leftX, topY}, {backLeft, backTop}, 4.5f, Color{192, 208, 226, 210});
    DrawLineEx({rightX, topY}, {backRight, backTop}, 4.5f, Color{192, 208, 226, 210});
    DrawLineEx({backLeft, backTop}, {backLeft, backBot}, 3.5f, Color{176, 192, 212, 185});
    DrawLineEx({backRight, backTop}, {backRight, backBot}, 3.5f, Color{176, 192, 212, 185});

    // Grass drop shadows under posts
    DrawEllipse(static_cast<int>(leftX), static_cast<int>(botY + 3), 14.0f, 5.0f, Color{0, 0, 0, 85});
    DrawEllipse(static_cast<int>(rightX), static_cast<int>(botY + 3), 14.0f, 5.0f, Color{0, 0, 0, 85});

    // 3D cylindrical shaded metallic goalposts & crossbar
    DrawRectangle(static_cast<int>(leftX - 8), static_cast<int>(topY - 6), 16, static_cast<int>(kGoalHeight + 10), Color{14, 28, 20, 85});
    DrawRectangle(static_cast<int>(rightX - 6), static_cast<int>(topY - 6), 16, static_cast<int>(kGoalHeight + 10), Color{14, 28, 20, 85});

    DrawRectangleRounded({leftX - 7, topY - 7, 14, kGoalHeight + 10}, 0.35f, 4, Color{216, 226, 238, 255});
    DrawRectangleRounded({rightX - 7, topY - 7, 14, kGoalHeight + 10}, 0.35f, 4, Color{216, 226, 238, 255});
    DrawRectangleRounded({leftX - 7, topY - 8, kGoalHalfW * 2.0f + 14, 15}, 0.35f, 4, Color{216, 226, 238, 255});

    // Specular metallic highlights
    DrawRectangle(static_cast<int>(leftX - 4), static_cast<int>(topY - 4), 5, static_cast<int>(kGoalHeight + 4), WHITE);
    DrawRectangle(static_cast<int>(rightX - 4), static_cast<int>(topY - 4), 5, static_cast<int>(kGoalHeight + 4), WHITE);
    DrawRectangle(static_cast<int>(leftX - 4), static_cast<int>(topY - 6), static_cast<int>(kGoalHalfW * 2.0f + 8), 5, WHITE);
}

void PitchRenderer::drawGoalkeeper(const GoalkeeperState& gk) const {
    Vector2 pos = project3D(gk.x, gk.y, gk.z);
    // Sleek 0.78x visual scale so corners look open and realistic
    float scale = projectScale(gk.z) * 0.78f;
    float groundY = projectGroundY(gk.z);

    // Shadow on the grass
    DrawEllipse(static_cast<int>(pos.x), static_cast<int>(groundY + 2), 27.0f * scale, 7.5f * scale, Color{0, 0, 0, 92});

    float rad = gk.diveAngle * 0.0174533f;
    float cosA = std::cos(rad);
    float sinA = std::sin(rad);

    auto rotOffset = [&](float lx, float ly) -> Vector2 {
        return {
            pos.x + (lx * cosA - ly * sinA) * scale,
            pos.y + (lx * sinA + ly * cosA) * scale
        };
    };

    Color jersey{255, 114, 22, 255};
    Color jerseyDark = darkenColor(jersey, 0.78f);
    Color trim{255, 232, 64, 255};
    Color shorts{22, 30, 48, 255};
    Color skin{246, 206, 174, 255};
    Color gloves{0, 240, 192, 255};

    // Legs, striped socks & cleats
    DrawLineEx(rotOffset(-9, 14), rotOffset(-12, 42), 9.0f * scale, shorts);
    DrawLineEx(rotOffset(9, 14), rotOffset(12, 42), 9.0f * scale, shorts);
    DrawLineEx(rotOffset(-12, 40), rotOffset(-13, 59), 7.0f * scale, jersey);
    DrawLineEx(rotOffset(12, 40), rotOffset(13, 59), 7.0f * scale, jersey);
    DrawCircleV(rotOffset(-13, 62), 5.5f * scale, Color{24, 30, 44, 255});
    DrawCircleV(rotOffset(13, 62), 5.5f * scale, Color{24, 30, 44, 255});

    // Shaded jersey torso with V-trim
    Rectangle torso{pos.x, pos.y, 34.0f * scale, 42.0f * scale};
    DrawRectanglePro(torso, {torso.width * 0.5f, torso.height * 0.5f}, gk.diveAngle, jersey);
    Rectangle torsoShade{rotOffset(7, 0).x, rotOffset(7, 0).y, 14.0f * scale, 40.0f * scale};
    DrawRectanglePro(torsoShade, {torsoShade.width * 0.5f, torsoShade.height * 0.5f}, gk.diveAngle, jerseyDark);
    Rectangle stripe{pos.x, pos.y, 10.0f * scale, 40.0f * scale};
    DrawRectanglePro(stripe, {stripe.width * 0.5f, stripe.height * 0.5f}, gk.diveAngle, trim);

    // Arms & detailed padded goalkeeper gloves
    float armReachX = gk.diving ? 39.0f : 27.0f;
    float armReachY = gk.diving ? -28.0f : -5.0f;
    Vector2 leftHand = rotOffset(-armReachX, armReachY);
    Vector2 rightHand = rotOffset(armReachX, armReachY);
    DrawLineEx(rotOffset(-15, -13), leftHand, 8.5f * scale, jersey);
    DrawLineEx(rotOffset(15, -13), rightHand, 8.5f * scale, jerseyDark);

    DrawCircleV(leftHand, 9.0f * scale, gloves);
    DrawCircleV(rightHand, 9.0f * scale, gloves);
    DrawCircleV(leftHand, 4.5f * scale, WHITE);
    DrawCircleV(rightHand, 4.5f * scale, WHITE);
    DrawCircleLines(static_cast<int>(leftHand.x), static_cast<int>(leftHand.y), 9.0f * scale, Color{14, 30, 46, 220});
    DrawCircleLines(static_cast<int>(rightHand.x), static_cast<int>(rightHand.y), 9.0f * scale, Color{14, 30, 46, 220});

    // Expressive head + hair + focused eyes
    Vector2 headPos = rotOffset(0, -31);
    DrawCircleV(headPos, 13.0f * scale, skin);
    DrawCircleSector(headPos, 13.2f * scale, 185.0f + gk.diveAngle, 355.0f + gk.diveAngle, 12, Color{42, 30, 24, 255});
    DrawCircleV(rotOffset(-4.5f, -31.0f), 2.0f * scale, Color{22, 26, 38, 255});
    DrawCircleV(rotOffset(4.5f, -31.0f), 2.0f * scale, Color{22, 26, 38, 255});
}

void PitchRenderer::drawDefensiveWall(const std::vector<WallDefender>& wall, float wallZ, const TeamPalette& /*team*/) const {
    if (wall.empty()) return;

    float scale = projectScale(wallZ);
    float groundY = projectGroundY(wallZ);

    Color wallJersey{118, 48, 232, 255};
    Color wallDark = darkenColor(wallJersey, 0.76f);
    Color wallStripe{255, 86, 166, 255};
    Color shorts{24, 24, 48, 255};
    Color skin{238, 198, 164, 255};

    for (const auto& def : wall) {
        Vector2 footPos = project3D(def.x, def.jumpHeight, wallZ);
        DrawEllipse(static_cast<int>(footPos.x), static_cast<int>(groundY + 2), 20.0f * scale, 6.0f * scale, Color{0, 0, 0, 86});

        float bodyH = 74.0f * scale;
        float topY = footPos.y - bodyH;

        // Shorts, socks & cleats
        DrawRectangle(static_cast<int>(footPos.x - 10 * scale), static_cast<int>(footPos.y - 29 * scale),
                      static_cast<int>(7 * scale), static_cast<int>(16 * scale), shorts);
        DrawRectangle(static_cast<int>(footPos.x + 3 * scale), static_cast<int>(footPos.y - 29 * scale),
                      static_cast<int>(7 * scale), static_cast<int>(16 * scale), shorts);
        DrawRectangle(static_cast<int>(footPos.x - 9 * scale), static_cast<int>(footPos.y - 14 * scale),
                      static_cast<int>(6 * scale), static_cast<int>(14 * scale), wallStripe);
        DrawRectangle(static_cast<int>(footPos.x + 3 * scale), static_cast<int>(footPos.y - 14 * scale),
                      static_cast<int>(6 * scale), static_cast<int>(14 * scale), wallStripe);

        // Shaded jersey torso + collar
        DrawRectangleRounded({footPos.x - 16 * scale, topY + 13 * scale, 32 * scale, 35 * scale}, 0.3f, 6, wallJersey);
        DrawRectangle(static_cast<int>(footPos.x + 2 * scale), static_cast<int>(topY + 14 * scale),
                      static_cast<int>(13 * scale), static_cast<int>(33 * scale), wallDark);
        DrawRectangle(static_cast<int>(footPos.x - 16 * scale), static_cast<int>(topY + 24 * scale),
                      static_cast<int>(32 * scale), static_cast<int>(7 * scale), wallStripe);

        // Protective clasped hands
        DrawCircle(static_cast<int>(footPos.x - 3 * scale), static_cast<int>(topY + 42 * scale), 4.5f * scale, skin);
        DrawCircle(static_cast<int>(footPos.x + 3 * scale), static_cast<int>(topY + 42 * scale), 4.5f * scale, skin);

        // Head + hair + focused eyes
        DrawCircle(static_cast<int>(footPos.x), static_cast<int>(topY + 3 * scale), 10.8f * scale, skin);
        DrawCircleSector({footPos.x, topY + 2 * scale}, 11.2f * scale, 185, 355, 10, Color{35, 25, 22, 255});
        DrawCircle(static_cast<int>(footPos.x - 3.5f * scale), static_cast<int>(topY + 3.5f * scale), 1.6f * scale, Color{20, 22, 34, 255});
        DrawCircle(static_cast<int>(footPos.x + 3.5f * scale), static_cast<int>(topY + 3.5f * scale), 1.6f * scale, Color{20, 22, 34, 255});
    }
}

void PitchRenderer::drawStriker(float startX, float kickSwing, const TeamPalette& team) const {
    Vector2 ballBase = project3D(startX, 0.0f, 0.0f);
    float sx = ballBase.x - 62.0f;
    float sy = ballBase.y + 18.0f;

    Color primary = toRayColor(team.primary);
    Color primaryDark = darkenColor(primary, 0.80f);
    Color secondary = toRayColor(team.secondary);
    Color shorts = toRayColor(team.shorts);
    Color skin{242, 204, 172, 255};

    // Ground shadow
    DrawEllipse(static_cast<int>(sx), static_cast<int>(sy + 11), 44.0f, 12.0f, Color{0, 0, 0, 92});

    // Planted left leg (shorts + white sock + dark cleat)
    DrawLineEx({sx - 12, sy - 46}, {sx - 18, sy - 16}, 14.5f, shorts);
    DrawLineEx({sx - 18, sy - 16}, {sx - 20, sy + 6}, 10.5f, Color{245, 248, 255, 255});
    DrawLineEx({sx - 18, sy - 10}, {sx - 19, sy - 4}, 10.5f, secondary);
    DrawCircleV({sx - 20, sy + 9}, 9.5f, Color{24, 30, 48, 255});

    // Articulated kicking right leg
    float swingRad = (-0.40f + kickSwing * 1.45f);
    Vector2 hip{sx + 12, sy - 44};
    Vector2 knee{hip.x + std::sin(swingRad) * 28.0f, hip.y + std::cos(swingRad) * 26.0f};
    Vector2 boot{hip.x + std::sin(swingRad) * 56.0f, hip.y + std::cos(swingRad) * 50.0f};
    DrawLineEx(hip, knee, 14.5f, shorts);
    DrawLineEx(knee, boot, 10.5f, Color{245, 248, 255, 255});
    DrawCircleV(boot, 10.5f, Color{255, 60, 92, 255});
    DrawCircleV({boot.x - 2, boot.y - 2}, 4.0f, Color{255, 180, 195, 200});

    // Shaded arms
    DrawLineEx({sx - 24, sy - 104}, {sx - 48, sy - 64 - kickSwing * 18.0f}, 12.5f, primary);
    DrawLineEx({sx + 24, sy - 104}, {sx + 48, sy - 68 + kickSwing * 10.0f}, 12.5f, primaryDark);
    DrawCircleV({sx - 49, sy - 62 - kickSwing * 18.0f}, 6.0f, skin);
    DrawCircleV({sx + 49, sy - 66 + kickSwing * 10.0f}, 6.0f, skin);

    // Rich shaded jersey torso with shoulder stripe & crisp #10
    DrawRectangleRounded({sx - 29, sy - 118, 58, 74}, 0.35f, 8, primary);
    DrawRectangleRounded({sx + 2, sy - 116, 26, 70}, 0.30f, 6, primaryDark);
    DrawRectangle(static_cast<int>(sx - 29), static_cast<int>(sy - 110), 58, 12, secondary);
    DrawRectangleRoundedLinesEx({sx - 29, sy - 118, 58, 74}, 0.35f, 8, 2.0f, Color{16, 24, 42, 110});
    drawTextCentered("10", sx, sy - 92.0f, 30.0f, secondary, true);

    // Head + styled hair
    DrawCircle(static_cast<int>(sx), static_cast<int>(sy - 135), 19.5f, skin);
    DrawCircle(static_cast<int>(sx), static_cast<int>(sy - 140), 19.0f, Color{38, 28, 24, 255});
    DrawCircle(static_cast<int>(sx - 5), static_cast<int>(sy - 146), 7.0f, Color{72, 56, 48, 160});
}

void PitchRenderer::drawSoccerBall(Vector2 center, float radius, float spinDeg) {
    // Base leather sphere with ambient shading crescent
    DrawCircleV(center, radius, Color{252, 253, 255, 255});
    DrawCircleGradient(static_cast<int>(center.x + radius * 0.25f), static_cast<int>(center.y + radius * 0.25f),
                       radius * 0.95f, Color{180, 192, 212, 70}, Color{255, 255, 255, 0});

    // Rotating classic soccer pentagon & panel seams
    float rad = spinDeg * 0.0174533f;
    Color darkPanel{26, 32, 48, 255};
    DrawPoly(center, 5, radius * 0.42f, spinDeg, darkPanel);

    for (int i = 0; i < 5; ++i) {
        float a = rad + i * 1.256637f;
        Vector2 p1{center.x + std::cos(a) * radius * 0.40f, center.y + std::sin(a) * radius * 0.40f};
        Vector2 p2{center.x + std::cos(a) * radius * 0.92f, center.y + std::sin(a) * radius * 0.92f};
        DrawLineEx(p1, p2, std::max(1.2f, radius * 0.09f), darkPanel);
        DrawCircleV(p2, radius * 0.18f, darkPanel);
    }

    // Glossy specular shine & clean border
    DrawCircleV({center.x - radius * 0.30f, center.y - radius * 0.30f}, radius * 0.26f, Color{255, 255, 255, 165});
    DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), radius, Color{28, 36, 52, 215});
}

void PitchRenderer::drawCurvePreview(const Scenario& scenario) const {
    if (!scenario.supportsCurve()) return;
    if (scenario.getPhase() != ScenarioPhase::Aiming && scenario.getPhase() != ScenarioPhase::Charging) return;

    ShotParams preview;
    preview.aimTarget = scenario.getAimTarget();
    preview.power = scenario.getPower();
    preview.curve = scenario.getCurve();
    preview.startX = scenario.getBallState().x;
    preview.loftBonus = 0.14f;

    for (int i = 1; i <= 15; ++i) {
        float u = static_cast<float>(i) / 16.0f;
        Vec3 pt = BallPhysics::evaluateTrajectory(preview, preview.aimTarget, u);
        Vector2 sp = project3D(pt.x, pt.y, pt.z);
        float r = lerpf(6.0f, 3.0f, u);
        DrawCircleV(sp, r + 2.0f, Color{52, 232, 255, 70});
        DrawCircleV(sp, r, Color{140, 246, 255, 215});
    }
}

void PitchRenderer::drawAimAndErrorRing(const Scenario& scenario, float timeSec) const {
    if (!scenario.shouldShowAimReticle()) return;

    Vec2 aim = scenario.getAimTarget();
    Vector2 center = project3D(aim.x, aim.y, 1.0f);
    float errNorm = scenario.getErrorRadius();
    float rx = errNorm * kGoalHalfW;
    float ry = errNorm * kGoalHeight;

    float danger = clampf((errNorm - 0.10f) / 0.32f, 0.0f, 1.0f);
    Color ringColor = (danger < 0.5f)
                          ? lerpColor({0, 235, 140, 255}, {255, 206, 40, 255}, danger * 2.0f)
                          : lerpColor({255, 206, 40, 255}, {255, 68, 92, 255}, (danger - 0.5f) * 2.0f);

    float pulse = 1.0f + 0.035f * std::sin(timeSec * 8.0f);
    Color fillCol = ringColor;
    fillCol.a = 48;
    DrawEllipse(static_cast<int>(center.x), static_cast<int>(center.y), rx * pulse, ry * pulse, fillCol);
    DrawEllipseLines(static_cast<int>(center.x), static_cast<int>(center.y), rx * pulse, ry * pulse, ringColor);
    DrawEllipseLines(static_cast<int>(center.x), static_cast<int>(center.y), rx * pulse + 1.5f, ry * pulse + 1.5f, ringColor);

    DrawCircleV(center, 5.5f, WHITE);
    DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), 11.5f, ringColor);
    DrawLineEx({center.x - 16, center.y}, {center.x - 6, center.y}, 2.5f, WHITE);
    DrawLineEx({center.x + 6, center.y}, {center.x + 16, center.y}, 2.5f, WHITE);
    DrawLineEx({center.x, center.y - 16}, {center.x, center.y - 6}, 2.5f, WHITE);
    DrawLineEx({center.x, center.y + 6}, {center.x, center.y + 16}, 2.5f, WHITE);

    int errPct = static_cast<int>(std::round(clampf(errNorm * 100.0f, 5.0f, 99.0f)));
    char buf[32];
    std::snprintf(buf, sizeof(buf), "ERR +/-%d%%", errPct);
    DrawRectangleRounded({center.x + 18, center.y - 26, 94, 22}, 0.4f, 6, Color{14, 20, 38, 215});
    drawText(buf, center.x + 24.0f, center.y - 21.0f, 13.0f, ringColor);
}

void PitchRenderer::drawCornerZones(const Scenario& scenario, float timeSec) const {
    if (!scenario.hasCornerZones()) return;

    struct ZoneInfo {
        float x;
        const char* label;
    };
    const ZoneInfo zones[3] = {
        {-0.52f, "NEAR POST"},
        {0.00f,  "PENALTY SPOT"},
        {0.52f,  "FAR POST"}
    };

    int sel = scenario.getSelectedCornerZone();
    for (int i = 0; i < 3; ++i) {
        Vector2 p = project3D(zones[i].x, 0.0f, 0.36f);
        bool active = (i == sel);
        float pulse = active ? (1.0f + 0.08f * std::sin(timeSec * 8.0f)) : 1.0f;
        Color c = active ? Color{198, 120, 255, 255} : Color{255, 255, 255, 175};
        Color fill = c;
        fill.a = active ? 95 : 35;

        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), 68.0f * pulse, 24.0f * pulse, fill);
        DrawEllipseLines(static_cast<int>(p.x), static_cast<int>(p.y), 68.0f * pulse, 24.0f * pulse, c);
        float tw = measureText(zones[i].label, 15.0f);
        DrawRectangleRounded({p.x - tw * 0.5f - 14, p.y - 46, tw + 28, 28}, 0.38f, 6,
                             active ? Color{130, 52, 235, 242} : Color{18, 26, 48, 205});
        drawTextCentered(zones[i].label, p.x, p.y - 39.0f, 15.0f, WHITE);
    }
}

void PitchRenderer::drawVolleyStrikeZone(const Scenario& scenario, float timeSec) const {
    if (!scenario.hasIncomingCross()) return;

    Vec2 sz = scenario.getStrikeZonePos();
    Vector2 sp = project3D(sz.x, sz.y, 0.03f);
    float pulse = 1.0f + 0.07f * std::sin(timeSec * 10.0f);
    DrawCircleV(sp, 48.0f * pulse, Color{0, 240, 170, 55});
    DrawCircleLines(static_cast<int>(sp.x), static_cast<int>(sp.y), 48.0f * pulse, Color{0, 255, 185, 245});
    DrawCircleLines(static_cast<int>(sp.x), static_cast<int>(sp.y), 31.0f, Color{255, 255, 255, 220});
    drawTextCentered("STRIKE!", sp.x, sp.y + 52.0f, 15.0f, Color{0, 255, 185, 255}, true);
}

void PitchRenderer::drawPowerBar(const Scenario& scenario) const {
    if (!scenario.shouldShowPowerBar()) return;

    float barX = 1176.0f;
    float barY = 228.0f;
    float barW = 44.0f;
    float barH = 260.0f;

    DrawRectangleRounded({barX - 14, barY - 40, barW + 28, barH + 86}, 0.25f, 8, Color{14, 20, 42, 224});
    DrawRectangleRoundedLinesEx({barX - 14, barY - 40, barW + 28, barH + 86}, 0.25f, 8, 2.0f, Color{255, 255, 255, 70});
    drawTextCentered("POWER", barX + barW * 0.5f, barY - 28.0f, 14.0f, WHITE);

    DrawRectangleRounded({barX, barY, barW, barH}, 0.35f, 6, Color{30, 40, 68, 255});

    float p = clampf(scenario.getPower(), 0.0f, 1.0f);
    float fillH = barH * p;
    Color fillCol = (p < 0.65f)
                        ? lerpColor({0, 230, 130, 255}, {255, 212, 32, 255}, p / 0.65f)
                        : lerpColor({255, 212, 32, 255}, {255, 58, 86, 255}, (p - 0.65f) / 0.35f);

    DrawRectangleRounded({barX + 4, barY + barH - fillH, barW - 8, std::max(8.0f, fillH)}, 0.3f, 6, fillCol);
    // Glossy inner highlight strip
    DrawRectangle(static_cast<int>(barX + 7), static_cast<int>(barY + barH - fillH + 4), 6,
                  static_cast<int>(std::max(0.0f, fillH - 8)), Color{255, 255, 255, 70});

    float sweetY = barY + barH * (1.0f - 0.78f);
    DrawLineEx({barX - 4, sweetY}, {barX + barW + 4, sweetY}, 2.5f, WHITE);

    char pctBuf[16];
    std::snprintf(pctBuf, sizeof(pctBuf), "%d%%", static_cast<int>(std::round(p * 100.0f)));
    drawTextCentered(pctBuf, barX + barW * 0.5f, barY + barH + 12.0f, 18.0f, fillCol);
}

void PitchRenderer::drawCurveGauge(const Scenario& scenario) const {
    if (!scenario.supportsCurve()) return;
    if (scenario.getPhase() != ScenarioPhase::Aiming && scenario.getPhase() != ScenarioPhase::Charging) return;

    float x = 52.0f;
    float y = 310.0f;
    float w = 164.0f;
    float h = 24.0f;

    DrawRectangleRounded({x - 14, y - 36, w + 28, 94}, 0.25f, 8, Color{14, 20, 42, 224});
    DrawRectangleRoundedLinesEx({x - 14, y - 36, w + 28, 94}, 0.25f, 8, 2.0f, Color{52, 220, 255, 110});
    drawTextCentered("CURVE (Q / E)", x + w * 0.5f, y - 26.0f, 15.0f, Color{52, 220, 255, 255});

    DrawRectangleRounded({x, y, w, h}, 0.45f, 6, Color{30, 40, 68, 255});
    DrawLine(static_cast<int>(x + w * 0.5f), static_cast<int>(y), static_cast<int>(x + w * 0.5f), static_cast<int>(y + h), WHITE);

    float c = scenario.getCurve();
    float cx = x + w * 0.5f + c * (w * 0.44f);
    DrawCircle(static_cast<int>(cx), static_cast<int>(y + h * 0.5f), 11.5f, Color{52, 220, 255, 255});
    DrawCircleLines(static_cast<int>(cx), static_cast<int>(y + h * 0.5f), 11.5f, WHITE);
    drawText("L", x + 4.0f, y + 30.0f, 14.0f, Color{200, 215, 240, 230});
    drawText("R", x + w - 16.0f, y + 30.0f, 14.0f, Color{200, 215, 240, 230});
}

void PitchRenderer::drawTimingBar(const Scenario& scenario) const {
    if (!scenario.hasTimingBar()) return;

    float w = 430.0f;
    float h = 28.0f;
    float x = kGoalCenterX - w * 0.5f;
    float y = 602.0f;

    DrawRectangleRounded({x - 18, y - 32, w + 36, h + 48}, 0.3f, 8, Color{14, 20, 42, 232});
    DrawRectangleRoundedLinesEx({x - 18, y - 32, w + 36, h + 48}, 0.3f, 8, 2.0f, Color{255, 255, 255, 80});
    drawTextCentered("TIMING SWEET SPOT", kGoalCenterX, y - 24.0f, 15.0f, WHITE);

    DrawRectangleRounded({x, y, w, h}, 0.45f, 6, Color{36, 46, 76, 255});

    float sc = scenario.getTimingSweetCenter();
    float hw = scenario.getTimingSweetHalfWidth();
    float sweetX = x + (sc - hw) * w;
    float sweetW = (hw * 2.0f) * w;
    DrawRectangleRounded({sweetX, y + 2, sweetW, h - 4}, 0.35f, 6, Color{0, 226, 138, 240});
    float coreW = sweetW * 0.42f;
    DrawRectangleRounded({x + sc * w - coreW * 0.5f, y + 2, coreW, h - 4}, 0.35f, 6, Color{255, 220, 48, 255});

    float curX = x + clampf(scenario.getTimingCursor(), 0.0f, 1.0f) * w;
    DrawRectangleRounded({curX - 5, y - 6, 10, h + 12}, 0.4f, 4, WHITE);
}

void PitchRenderer::drawPressureBar(const Scenario& scenario) const {
    if (!scenario.hasPressureBar()) return;

    float w = 330.0f;
    float h = 18.0f;
    float x = kGoalCenterX - w * 0.5f;
    float y = 114.0f;

    float p = clampf(scenario.getPressureProgress(), 0.0f, 1.0f);
    Color col = lerpColor({255, 206, 42, 255}, {255, 52, 76, 255}, p);

    DrawRectangleRounded({x - 14, y - 26, w + 28, 54}, 0.35f, 6, Color{14, 20, 42, 226});
    drawTextCentered("KEEPER CLOSING IN!", kGoalCenterX, y - 20.0f, 15.0f, col);
    DrawRectangleRounded({x, y + 4, w, h}, 0.4f, 6, Color{36, 44, 72, 255});
    DrawRectangleRounded({x, y + 4, w * p, h}, 0.4f, 6, col);
}

void PitchRenderer::drawTopHUD(
    const Scenario& scenario,
    const TeamPalette& team,
    const MatchManager* matchMgr,
    bool isPracticeMode,
    const std::string& playerName
) const {
    if (!isPracticeMode && matchMgr != nullptr) {
        const auto& st = matchMgr->getStats();
        const auto& moment = matchMgr->currentMoment();

        DrawRectangleRounded({18, 14, 428, 66}, 0.25f, 8, Color{12, 18, 38, 236});
        DrawRectangleRoundedLinesEx({18, 14, 428, 66}, 0.25f, 8, 2.0f, Color{255, 255, 255, 65});
        DrawRectangleRounded({26, 22, 10, 50}, 0.4f, 4, toRayColor(team.primary));

        std::string shortName = playerName.empty() ? "YOU" : playerName.substr(0, 8);
        drawText(shortName.c_str(), 44.0f, 22.0f, 14.5f, Color{200, 222, 255, 255});
        char scoreBuf[32];
        std::snprintf(scoreBuf, sizeof(scoreBuf), "%d - %d", st.playerGoals, st.opponentGoals);
        drawText(scoreBuf, 128.0f, 18.0f, 25.0f, Color{255, 224, 66, 255});
        drawText(st.opponentName.c_str(), 212.0f, 22.0f, 14.5f, Color{255, 162, 178, 255});

        DrawRectangleRounded({360, 22, 76, 30}, 0.35f, 6, Color{0, 206, 134, 255});
        drawTextCentered(moment.minuteLabel.c_str(), 398.0f, 28.0f, 17.0f, Color{12, 22, 36, 255});

        char subBuf[64];
        std::snprintf(subBuf, sizeof(subBuf), "Moment %zu/%zu   |   PTS: %d",
                      matchMgr->currentMomentIndex() + 1, matchMgr->totalMoments(), st.totalPoints);
        drawText(subBuf, 44.0f, 54.0f, 13.5f, Color{185, 206, 238, 255});
    } else {
        DrawRectangleRounded({18, 14, 256, 60}, 0.25f, 8, Color{12, 18, 38, 232});
        DrawRectangleRoundedLinesEx({18, 14, 256, 60}, 0.25f, 8, 2.0f, Color{0, 230, 172, 110});
        DrawRectangleRounded({26, 22, 10, 44}, 0.4f, 4, Color{0, 230, 172, 255});
        drawText("PRACTICE MODE", 46.0f, 21.0f, 17.0f, Color{0, 235, 175, 255});
        drawText("ESC: Menu   |   R: Reset", 46.0f, 47.0f, 13.0f, Color{202, 218, 242, 228});
    }

    // Center Action Badge
    Color accent = toRayColor(scenario.getAccentColor());
    std::string title = scenario.getName();
    std::string sub = scenario.getSubtitle();
    float tw = measureText(title.c_str(), 23.0f);
    float sw = measureText(sub.c_str(), 13.5f);
    float boxW = std::max(tw, sw) + 56.0f;
    DrawRectangleRounded({kGoalCenterX - boxW * 0.5f, 14, boxW, 66}, 0.28f, 8, Color{12, 18, 38, 238});
    DrawRectangleRoundedLinesEx({kGoalCenterX - boxW * 0.5f, 14, boxW, 66}, 0.28f, 8, 2.5f, accent);
    drawTextCentered(title.c_str(), kGoalCenterX, 21.0f, 23.0f, accent, true);
    drawTextCentered(sub.c_str(), kGoalCenterX, 51.0f, 13.5f, Color{226, 236, 252, 240});

    // Bottom prompt bar
    std::string prompt = scenario.getHUDPrompt();
    if (!prompt.empty()) {
        float pw = measureText(prompt.c_str(), 16.5f);
        DrawRectangleRounded({kGoalCenterX - pw * 0.5f - 26, 666, pw + 52, 38}, 0.4f, 8, Color{12, 18, 38, 232});
        DrawRectangleRoundedLinesEx({kGoalCenterX - pw * 0.5f - 26, 666, pw + 52, 38}, 0.4f, 8, 1.5f, Color{255, 255, 255, 65});
        drawTextCentered(prompt.c_str(), kGoalCenterX, 676.0f, 16.5f, Color{255, 246, 204, 255});
    }
}

void PitchRenderer::drawOutcomeBanner(const Scenario& scenario) const {
    if (scenario.getPhase() != ScenarioPhase::PostImpact && scenario.getPhase() != ScenarioPhase::Finished) {
        return;
    }

    const auto& res = scenario.getResult();
    if (res.bannerText.empty()) return;

    float pop = clampf(scenario.getPostImpactTimer() * 5.0f, 0.0f, 1.0f);
    bool goal = isGoalOutcome(res.outcome);
    Color bg = goal ? Color{0, 174, 100, 246}
                    : (res.outcome == ShotOutcome::HitPost ? Color{234, 132, 20, 246} : Color{212, 44, 74, 246});
    Color border = goal ? Color{255, 232, 82, 255} : WHITE;

    float w = 590.0f * (0.90f + 0.10f * pop);
    float h = 114.0f * (0.90f + 0.10f * pop);
    float x = kGoalCenterX - w * 0.5f;
    float y = 248.0f - h * 0.5f;

    DrawRectangleRounded({x, y + 6, w, h}, 0.24f, 8, Color{0, 0, 0, 115});
    DrawRectangleRounded({x, y, w, h}, 0.24f, 8, bg);
    DrawRectangleRounded({x + 4, y + 3, w - 8, h * 0.38f}, 0.24f, 8, Color{255, 255, 255, 32});
    DrawRectangleRoundedLinesEx({x, y, w, h}, 0.24f, 8, 3.5f, border);

    drawTextCentered(res.bannerText.c_str(), kGoalCenterX, y + 18.0f, 34.0f, WHITE, true);
    drawTextCentered(res.commentary.c_str(), kGoalCenterX, y + 64.0f, 16.0f, Color{255, 250, 226, 248});
    drawTextCentered("Click or press SPACE to continue", kGoalCenterX, y + 89.0f, 12.5f, Color{255, 255, 255, 195});
}

void PitchRenderer::drawStadiumBackdrop(const TeamPalette& team, float timeSec, bool showGoal) const {
    drawSkyAndFloodlights(timeSec);
    drawCrowdAndBoards(team, timeSec);
    drawPitchGrass(timeSec);
    if (showGoal) {
        drawGoalAndNet(false, timeSec);
    }
}

void PitchRenderer::drawGameplayScene(
    const Scenario& scenario,
    const TeamPalette& team,
    const ParticleSystem& particles,
    const MatchManager* matchMgr,
    bool isPracticeMode,
    float timeSec,
    const std::string& playerName
) {
    Camera2D cam{};
    cam.zoom = 1.0f;
    if (shakeTimer_ > 0.0f) {
        float decay = shakeTimer_ / 0.28f;
        cam.offset = {
            std::sin(timeSec * 95.0f) * shakeIntensity_ * decay,
            std::cos(timeSec * 82.0f) * shakeIntensity_ * decay
        };
    }

    BeginMode2D(cam);

    drawSkyAndFloodlights(timeSec);
    drawCrowdAndBoards(team, timeSec);
    drawPitchGrass(timeSec);
    drawGoalAndNet(scenario.shouldShowAimReticle(), timeSec);

    drawCornerZones(scenario, timeSec);
    drawVolleyStrikeZone(scenario, timeSec);

    const auto& gk = scenario.getGoalkeeperState();
    const auto& ball = scenario.getBallState();
    const auto& wall = scenario.getWallDefenders();
    float wallZ = scenario.getShotParams().wallZ > 0.0f ? scenario.getShotParams().wallZ : 0.42f;
    bool ballBehindGK = (ball.z > gk.z);

    auto drawBallWithTrail = [&]() {
        if (!ball.visible) return;
        Vector2 bPos = project3D(ball.x, ball.y, ball.z);
        float bGroundY = projectGroundY(ball.z);
        float bScale = projectScale(ball.z);
        float bRadius = clampf(13.0f * bScale, 9.0f, 24.0f);

        if (scenario.getPhase() == ScenarioPhase::BallInFlight || scenario.hasIncomingCross()) {
            if (ballTrail_.empty() ||
                std::hypot(ballTrail_.back().x - bPos.x, ballTrail_.back().y - bPos.y) > 4.0f) {
                ballTrail_.push_back(bPos);
                if (ballTrail_.size() > 16) {
                    ballTrail_.pop_front();
                }
            }
        } else if (scenario.getPhase() == ScenarioPhase::Aiming && !scenario.hasIncomingCross()) {
            ballTrail_.clear();
        }

        float heightFade = clampf(1.0f - ball.y * 0.52f, 0.28f, 1.0f);
        DrawEllipse(static_cast<int>(bPos.x), static_cast<int>(bGroundY + 2),
                    bRadius * 1.15f * heightFade, bRadius * 0.40f * heightFade,
                    Color{0, 0, 0, static_cast<unsigned char>(110 * heightFade)});

        // Luminous layered comet trail
        for (size_t i = 0; i < ballTrail_.size(); ++i) {
            float t = static_cast<float>(i + 1) / static_cast<float>(ballTrail_.size());
            Color tc = toRayColor(scenario.getAccentColor());
            tc.a = static_cast<unsigned char>(t * 155.0f);
            DrawCircleV(ballTrail_[i], bRadius * 0.78f * t, tc);
            DrawCircleV(ballTrail_[i], bRadius * 0.36f * t, Color{255, 255, 255, static_cast<unsigned char>(t * 115.0f)});
        }

        drawSoccerBall(bPos, bRadius, ball.spinAngle);
    };

    if (ballBehindGK) {
        drawBallWithTrail();
        drawGoalkeeper(gk);
    } else {
        drawGoalkeeper(gk);
    }

    drawDefensiveWall(wall, wallZ, team);
    drawCurvePreview(scenario);
    drawAimAndErrorRing(scenario, timeSec);

    if (!ballBehindGK) {
        drawBallWithTrail();
    }

    if (!scenario.hasCornerZones()) {
        float strikerX = (scenario.getPhase() == ScenarioPhase::Aiming || scenario.getPhase() == ScenarioPhase::Charging)
                             ? (scenario.hasIncomingCross() ? scenario.getStrikeZonePos().x : ball.x)
                             : scenario.getShotParams().startX;
        drawStriker(strikerX, scenario.getKickerSwing(), team);
    }

    particles.draw();
    EndMode2D();

    drawTopHUD(scenario, team, matchMgr, isPracticeMode, playerName);
    drawPowerBar(scenario);
    drawCurveGauge(scenario);
    drawTimingBar(scenario);
    drawPressureBar(scenario);
    drawOutcomeBanner(scenario);
}

} // namespace soccer
