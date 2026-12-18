#ifndef SHARED_MAP_BST_H
#define SHARED_MAP_BST_H

#include <cstdint>
#include <optional>
#include <vector>

#include <raylib.h>

namespace shared {

struct BstConfig {
    float minSize = 8.0;
    int maxDepth = 5;
    Vector2 skewRange {0.15, 0.85};
    float earlyStopChance = 0.2f;
    float emptyLeafChance = 0.15;
    float margin = 2;
    float minR = 0.32;
    float maxR = 0.48;
    float fillChance = 0.55;
};

namespace bsp {

inline constexpr uint16_t WALL = 0;
inline constexpr uint16_t FLOOR = 1;

struct Leaf {
    Rectangle rect{};        // tile units
    Vector2 center{};        // centre of rect, tile units
    Vector2 centerTile{};    // integer tile the corridors start from; always FLOOR when hasCave
    bool hasCave = false;
    bool touchesBorder = false;
};

struct Layout {
    int width = 0;
    int height = 0;
    std::vector<Leaf> leaves;
};

struct Result {
    std::vector<uint16_t> grid;  // row-major, WALL / FLOOR
    Layout layout;
};

// Without a seed a random one is drawn and printed, so a map can be reproduced.
[[nodiscard]] Result generate(int width, int height, const BstConfig& conf = {},
                              std::optional<uint32_t> seed = std::nullopt);

} // namespace bsp

} // namespace shared

#endif
