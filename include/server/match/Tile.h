#ifndef SERVER_MATCH_TILE_H
#define SERVER_MATCH_TILE_H

#include <raylib.h>

#include "shared/Renderer.h"

namespace server {

struct Tile {
    int x = 0;
    int y = 0;

    friend bool operator==(const Tile&, const Tile&) = default;
};

[[nodiscard]] inline Vector2 tileCenter(Tile t) {
    constexpr float T = static_cast<float>(shared::Renderer::TILE);
    return {(static_cast<float>(t.x) + 0.5f) * T, (static_cast<float>(t.y) + 0.5f) * T};
}

}

#endif
