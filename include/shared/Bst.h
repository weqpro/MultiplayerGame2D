#ifndef SHARED_MAP_BST_H
#define SHARED_MAP_BST_H

#include <cstdint>
#include <optional>
#include <vector>

#include <raylib.h>

#include "shared/Tiles.h"

namespace shared {

struct BstConfig {
    float minSize = 11.0f;
    int maxDepth = 5;
    Vector2 skewRange {0.25f, 0.75f};
    float earlyStopChance = 0.22f;
    float emptyLeafChance = 0.10f;
    float margin = 2.0f;
    float minR = 0.34f;
    float maxR = 0.45f;
    float fillChance = 0.68f;
};
namespace bsp {

inline constexpr uint16_t WALL = tiles::WALL;
inline constexpr uint16_t FLOOR = tiles::FLOOR;

struct Leaf {
    Rectangle rect{};
    Vector2 center{};
    Vector2 centerTile{};
    bool hasCave = false;
    bool touchesBorder = false;
};

struct Layout {
    int width = 0;
    int height = 0;
    std::vector<Leaf> leaves;
};

struct Result {
    std::vector<uint16_t> grid;
    Layout layout;
};

[[nodiscard]] Result generate(int width, int height, const BstConfig& conf = {},
                              std::optional<uint32_t> seed = std::nullopt);

} // namespace bsp

} // namespace shared

#endif
