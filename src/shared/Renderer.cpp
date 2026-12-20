#include "shared/Renderer.h"
#include "shared/WorldMap.h"

#include <chrono>
#include <string>
#include <cmath>

#include <raylib.h>
#include <thread>

#include "shared/Hud.h"
#include "shared/Tiles.h"

namespace shared {
namespace {

constexpr int LABEL_FONT_SIZE = 10;

constexpr float LABEL_GAP = 2.0f;

constexpr float LOCAL_RING_GAP = 3.0f;

constexpr float HP_BAR_WIDTH  = 24.0f;
constexpr float HP_BAR_HEIGHT = 3.0f;
constexpr float HP_BAR_GAP    = 2.0f;

constexpr float ATTACK_ARC_HALF_ANGLE = 30.0f;
constexpr float ATTACK_ARC_DURATION = 0.15f;

constexpr size_t LOAD_TEXTURE_RETRY_COUNT = 10;

constexpr int ATLAS_STRIDE_X = 16;
constexpr int ATLAS_STRIDE_Y = 16;
constexpr int ATLAS_COLS = 43;

constexpr int WALL_ATLAS = 0;
constexpr int FLOOR_ATLAS[] = {1, 2, 3};
constexpr int TORCH_ATLAS = 4;

size_t clampIdx(float v) {
    return v < 0.0f ? 0 : static_cast<size_t>(v);
}

} // namespace

bool Renderer::render(const EntityRegistry& entities, const WorldMap& map, Camera2D cam,
                      const MatchStatusMessage& status, EntityId localPawn, std::span<const ActiveAttack> attacks, int pingMs) {
    if (!IsTextureValid(atlas_)) {
        DrawText("Failed to load textures! Try buying a new PC", 20, 20, 20, RED);
        return false;
    }

    cam.target.x = std::round(cam.target.x * cam.zoom) / cam.zoom;
    cam.target.y = std::round(cam.target.y * cam.zoom) / cam.zoom;
    Rectangle view = CameraWorldRect(cam);

    light_.update(map, entities, static_cast<float>(GetTime()));

    BeginMode2D(cam);
    renderMap(map, view);

    for (const Entity& entity : entities.all()) {
        drawEntityBody(entity);
    }
    for (const auto& attack : attacks) {
        drawAttackArc(attack, entities);
    }

    light_.draw();

    for (const Entity& entity : entities.all()) {
        drawEntityOverlay(entity);
    }
    EndMode2D();

    return draw(entities, localPawn, status, pingMs);
}

void Renderer::drawEntityBody(const Entity& entity) const {
    const Vector2 pos = entity.body().pos;
    const Appearance& look = entity.appearance();

    if (const auto* sprite = sprites_.find(look.sprite)) {
        if (const auto* anim = sprites_.findAnim(*sprite, entity.animationState())) {
            const int frame = shared::currentFrame(*anim, entity.animationTime());
            const float fw = static_cast<float>(sprite->def.frameW);
            const float fh = static_cast<float>(sprite->def.frameH);
            const Rectangle src = { frame * fw, anim->row * fh, fw, fh };

            const float w = look.size.x * sprite->def.scale;
            const float h = look.size.y * sprite->def.scale;
            const Rectangle dst = { pos.x - w / 2, pos.y - h / 2, w, h };

            DrawTexturePro(sprite->texture, src, dst, Vector2{0, 0}, 0.0f, WHITE);
            return;
        }
    }

    DrawRectangleRec({pos.x - look.size.x / 2, pos.y - look.size.y / 2, look.size.x, look.size.y}, look.color);
}

float Renderer::visualHeight(const Entity& entity) const {
    const Appearance& look = entity.appearance();
    const auto* sprite = sprites_.find(look.sprite);
    if (sprite && sprites_.findAnim(*sprite, entity.animationState())) {
        return look.size.y * sprite->def.scale;
    }
    return look.size.y;
}

void Renderer::drawEntityOverlay(const Entity& entity) const {
    const Vector2 pos = entity.body().pos;
    const Appearance& look = entity.appearance();
    const float height = visualHeight(entity);

    const bool showHpBar = (entity.kind() == EntityKind::PLAYER) ||
                           (entity.kind() == EntityKind::PLAYER_BASE) ||
                           (entity.body().health < entity.maxHealth());
    float barOffset = 0.0f;
    if (showHpBar) {
        const float ratio = entity.maxHealth() > 0.0f ? entity.body().health / entity.maxHealth() : 1.0f;
        drawHealthBar(pos, Vector2{look.size.x, height}, ratio);
        barOffset = HP_BAR_HEIGHT + HP_BAR_GAP;
    }

    const std::string label{entity.label()};
    if (!label.empty()) {
        const int width = MeasureText(label.c_str(), LABEL_FONT_SIZE);
        const float top = pos.y - height / 2 - LABEL_GAP - barOffset
                        - static_cast<float>(LABEL_FONT_SIZE);
        DrawText(label.c_str(), static_cast<int>(pos.x) - width / 2,
                 static_cast<int>(top), LABEL_FONT_SIZE,RAYWHITE);
    }
}

bool Renderer::drawPlayButton() const {
    return shared::drawPlayButton();
}

void Renderer::drawWaitingForHost() const {
    shared::drawWaitingForHost();
}

int Renderer::drawSpectating(std::string_view name, bool waitingToJoin) const {
    return shared::drawSpectating(name, waitingToJoin);
}

bool Renderer::drawGameOver(const MatchStatusMessage& status) const {
    constexpr int BANNER_FONT = 48;
    constexpr int SUB_FONT = 20;
    constexpr int BUTTON_FONT = 24;
    constexpr float BUTTON_W = 320.0f;
    constexpr float BUTTON_H = 50.0f;
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{0, 0, 0, 140});
    const char* title = "GAME OVER";
    const char* subtitle = status.gameOver == GameOver::ALL_PLAYERS_DEAD
                               ? TextFormat("Everyone died on wave %d", status.wave)
                               : TextFormat("The base fell on wave %d", status.wave);
    const int cx = GetScreenWidth() / 2;
    const int cy = GetScreenHeight() / 2;
    DrawText(title, cx - MeasureText(title, BANNER_FONT) / 2, cy - BANNER_FONT, BANNER_FONT, RED);
    DrawText(subtitle, cx - MeasureText(subtitle, SUB_FONT) / 2, cy + 8, SUB_FONT, RAYWHITE);

    const Rectangle r = {static_cast<float>(cx) - BUTTON_W / 2.0f, static_cast<float>(cy + 8 + SUB_FONT + 30),
                         BUTTON_W, BUTTON_H};
    return detail::button(r, "Back to main menu", BUTTON_FONT, Color{50, 50, 70, 255}, BLUE, DARKBLUE);
}

void Renderer::drawHealthBar(Vector2 entityPos, Vector2 entitySize, float healthRatio) const {
    const float ratio = std::clamp(healthRatio, 0.0f, 1.0f);

    Color barColor;
    if (ratio > 0.6f)      barColor = {0, 228, 48, 255};
    else if (ratio > 0.3f) barColor = {253, 249, 0, 255};
    else                   barColor = {230, 41, 55, 255};

    const float barX = entityPos.x - HP_BAR_WIDTH / 2;
    const float barY = entityPos.y - entitySize.y / 2 - HP_BAR_GAP - HP_BAR_HEIGHT;

    const Rectangle bg = {barX, barY, HP_BAR_WIDTH, HP_BAR_HEIGHT};
    DrawRectangleRec(bg, {40, 40, 40, 200});

    const Rectangle fg = {barX, barY, HP_BAR_WIDTH * ratio, HP_BAR_HEIGHT};
    DrawRectangleRec(fg, barColor);

    DrawRectangleLinesEx(bg, 0.5f, {0, 0, 0, 150});
}

void Renderer::drawAttackArc(const ActiveAttack& attack, const EntityRegistry& entities) const {
    Vector2 pos = attack.origin;
    if (const auto* entity = entities.find(attack.attacker)) {
        pos = entity->body().pos;
    }
    const float angleDeg = atan2f(attack.dir.y, attack.dir.x) * (180.0f / PI);
    const float startAngle = angleDeg - ATTACK_ARC_HALF_ANGLE;
    const float endAngle = angleDeg + ATTACK_ARC_HALF_ANGLE;
    const float alpha = std::clamp(attack.timeLeft / ATTACK_ARC_DURATION, 0.0f, 1.0f);
    const float radius = attack.radius;
    const Color color = {255, 255, 255, static_cast<unsigned char>(180.0f * alpha)};
    DrawCircleSector(pos, radius, startAngle, endAngle, 12, color);
}

void Renderer::renderMap(const WorldMap& map, const Rectangle& view) const {
    if (map.width() == 0 || map.height() == 0) return;

    size_t c0 = clampIdx(std::floor(view.x / TILE));
    size_t r0 = clampIdx(std::floor(view.y / TILE));
    size_t c1 = std::min(map.width()  - 1, clampIdx(std::floor((view.x + view.width)  / TILE)));
    size_t r1 = std::min(map.height() - 1, clampIdx(std::floor((view.y + view.height) / TILE)));

    for (size_t r = r0; r <= r1; ++r) {
        for (size_t c = c0; c <= c1; ++c) {
            const Vector2 at{static_cast<float>(c * TILE), static_cast<float>(r * TILE)};
            const uint16_t id = map.tile(c, r);
            if (id == tiles::WALL) {
                DrawTextureRec(atlas_, source(WALL_ATLAS), at, WHITE);
                continue;
            }
            if (id != tiles::FLOOR && id != tiles::TORCH) continue;

            const uint32_t roll = tiles::hash(int(c), int(r)) % 100;
            const int floor = roll < 75 ? FLOOR_ATLAS[0] : roll < 92 ? FLOOR_ATLAS[1] : FLOOR_ATLAS[2];
            DrawTextureRec(atlas_, source(floor), at, WHITE);
            if (id == tiles::TORCH) {
                DrawTextureRec(atlas_, source(TORCH_ATLAS), at, WHITE);
            }
        }
    }
}

Rectangle Renderer::source(int index) const {
    return { static_cast<float>((index % ATLAS_COLS) * ATLAS_STRIDE_X),
             static_cast<float>((index / ATLAS_COLS) * ATLAS_STRIDE_Y),
             static_cast<float>(TILE), static_cast<float>(TILE) };
}

void Renderer::loadAtlas(const std::filesystem::path& texturePath) {
    for (size_t i = 0; i < LOAD_TEXTURE_RETRY_COUNT; ++i) {
        atlas_ = LoadTexture(texturePath.c_str());
        if (IsTextureValid(atlas_)) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    TraceLog(LOG_ERROR, "Failed to load player texture!");
    DrawText("Failed to load textures! Try buying a new PC", 20, 20, 20, RED);
}

}
