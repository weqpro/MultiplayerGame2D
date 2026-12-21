#ifndef SHARED_SPRITE_LIBRARY
#define SHARED_SPRITE_LIBRARY

#include <string>
#include <unordered_map>
#include <utility>
#include <iostream>

#include <raylib.h>

#include "shared/Sprites.h"

namespace shared {

enum class SpriteKind : uint16_t {
    NONE,
    ZOMBIE_MICHAEL,
    WALKY_ZOMBIE,
    BARBARIAN,
    ENGINEER,
    KNIGHT,
    MAGE,
    MONK,
    RANGER,
    ROGUE,
    COUNT
};

inline constexpr size_t SPRITE_KIND_SIZE = static_cast<size_t>(SpriteKind::COUNT);

inline constexpr std::array<std::string_view, SPRITE_KIND_SIZE> SPRITE_NAMES {
    "",
    "zombieMichael",
    "walkyZombie",
    "barbarian",
    "engineer",
    "knight",
    "mage",
    "monk",
    "ranger",
    "rogue",
};

inline std::optional<SpriteKind> parseSpriteKind(std::string_view name) {
    for (std::size_t i = 1; i < SPRITE_KIND_SIZE ; ++i)
        if (SPRITE_NAMES [i] == name) return static_cast<SpriteKind>(i);
    return std::nullopt;
}

class SpriteLibrary {
public:
    struct Sprite {
        Texture2D          texture;
        shared::SpriteDef  def;
    };

    SpriteLibrary() = default;
    SpriteLibrary(const SpriteLibrary&)            = delete;
    SpriteLibrary& operator=(const SpriteLibrary&) = delete;

    // NOTE: must be destroyed before CloseWindow()
    ~SpriteLibrary() { unloadAll(); }

    // NOTE: call once after InitWindow
    void load(const std::string& jsonPath) {
        unloadAll();

        for (auto& [id, def] : shared::loadSpriteDefs(jsonPath)) {
            auto enumId = parseSpriteKind(id);
            Texture2D tex = LoadTexture(def.sheet.c_str());
            if (tex.id == 0) {
                TraceLog(LOG_WARNING, "Sprite '%s': cannot load %s",
                         id.c_str(), def.sheet.c_str());
                continue;   // entities using it fall back to the colored rectangle
            }

        for (std::size_t i = 0; i < def.animations.size(); ++i) {
            const auto& a = def.animations[i];
            if (!a) continue;
            if ((a->row + 1) * def.frameH > tex.height || a->frameCount * def.frameW > tex.width) {
                TraceLog(LOG_WARNING, "Sprite '%s' animation '%s' exceeds the sheet bounds",
                        id.c_str(), std::string(shared::ANIMATION_STATE_NAMES[i]).c_str());
            }
        }

            SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
            sprites_.emplace(enumId.has_value() ? enumId.value() : SpriteKind::NONE, Sprite{tex, std::move(def)});
        }
    }

    //TODO: optinal exists
    const Sprite* find(const SpriteKind id) const {
        if (id == SpriteKind::NONE) {
            return nullptr;
        }
        auto it = sprites_.find(id);
        return it == sprites_.end() ? nullptr : &it->second;
    }

    const shared::AnimationDef* findAnim(const Sprite& s, shared::AnimationState state) const {
        if (const auto* a = s.def.find(state)) return a;
        return s.def.find(shared::AnimationState::IDLE);
    }

private:
    void unloadAll() {
        for (auto& [_, s] : sprites_) UnloadTexture(s.texture);
        sprites_.clear();
    }

    std::unordered_map<SpriteKind, Sprite> sprites_;
};

}

#endif
