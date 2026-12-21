#ifndef SHARED_RENDERER_H
#define SHARED_RENDERER_H

#include <span>

#include "shared/Protocol.h"
#include "shared/SpriteLibrary.h"
#include "shared/WorldMap.h"
#include "shared/entities/EntityRegistry.h"
#include "shared/lighting/LightOverlay.h"
#include "shared/types/ActiveAttack.h"
#include "shared/types/Ids.h"
#include <raylib.h>

namespace shared {

class Renderer {
public:
    static constexpr size_t TILE = 16;
    // Returns true when the Leave button was clicked.
    bool render(const EntityRegistry& entities, const WorldMap& map, Camera2D camera,
                const MatchStatusMessage& status,
                EntityId localPawn = NULL_ENTITY,
                std::span<const ActiveAttack> attacks = {},
                int pingMs = -1);
    void renderMap(const WorldMap& map, const Rectangle& view) const;
    void loadAtlas(const std::filesystem::path& texturePath = "assets/blocks.png");
    [[nodiscard]] bool drawGameOver(const MatchStatusMessage& status) const;
    [[nodiscard]] bool drawPlayButton() const;
    void drawWaitingForHost() const;
    // Returns -1 or +1 when the spectated player should switch, 0 otherwise.
    [[nodiscard]] int drawSpectating(std::string_view name, bool waitingToJoin) const;
    void loadSprites(const std::string& path) { sprites_.load(path); }
private:
    SpriteLibrary sprites_;
    LightOverlay light_{static_cast<float>(TILE)};
    void drawEntityBody(const Entity& entity) const;
    void drawEntityOverlay(const Entity& entity) const;
    float visualHeight(const Entity& entity) const;
    void drawHealthBar(Vector2 entityPos, Vector2 entitySize, float healthRatio) const;
    void drawAttackArc(const ActiveAttack& attack, const EntityRegistry& entities) const;
    Texture2D atlas_;
    Rectangle source(int index) const;
    static inline Rectangle CameraWorldRect(const Camera2D& cam) {
        Vector2 tl = GetScreenToWorld2D({0, 0}, cam);
        Vector2 br = GetScreenToWorld2D({(float)GetScreenWidth(), (float)GetScreenHeight()}, cam);
        return { tl.x, tl.y, br.x - tl.x, br.y - tl.y };
    }
};

}

#endif
