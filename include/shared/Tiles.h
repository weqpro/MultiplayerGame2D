#ifndef SHARED_TILES_H
#define SHARED_TILES_H

#include <cstdint>

#include "shared/types/Light.h"

namespace shared::tiles {

inline constexpr uint16_t WALL = 0;
inline constexpr uint16_t FLOOR = 1;
inline constexpr uint16_t TORCH = 2;

inline constexpr Light TORCH_LIGHT{.color = {1.15f, 0.95f, 0.70f}, .flicker = 0.12f};

[[nodiscard]] inline uint32_t hash(int x, int y) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

}

#endif
