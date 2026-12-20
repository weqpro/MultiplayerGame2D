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
    Vector2 skewRange {0.25f, 0.75f}; // Wider than {0.35, 0.65} for varied room sizes
    float earlyStopChance = 0.22f;    // Up from 0.10: mixes big caverns with small rooms
    float emptyLeafChance = 0.10f;    // Up from 0.0: creates natural solid rock pockets
    float margin = 2.0f;
    float minR = 0.34f;               // Slightly smaller min so rooms have room to shift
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
