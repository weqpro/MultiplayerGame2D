#ifndef SHARED_LIGHTING_LIGHT_MAP_H
#define SHARED_LIGHTING_LIGHT_MAP_H

#include <cstddef>
#include <vector>

#include <raylib.h>

#include "shared/WorldMap.h"

namespace shared {

// One RGB light value per tile, spread Terraria-style: separable sweeps along rows and columns,
// where each tile keeps a share of the light passing through it. Sources combine by max, not sum.
class LightMap {
public:
    static constexpr float AIR_DECAY = 0.80f;
    static constexpr float WALL_DECAY = 0.56f;
    static constexpr int SPREAD_PASSES = 2;

    // Darkens every tile and takes the walls from `map`.
    void reset(const WorldMap& map);
    void emit(int x, int y, Vector3 color);
    void spread();

    [[nodiscard]] size_t width() const noexcept { return width_; }
    [[nodiscard]] size_t height() const noexcept { return height_; }
    [[nodiscard]] const std::vector<Vector3>& cells() const noexcept { return cells_; }

private:
    void sweep(std::ptrdiff_t first, std::ptrdiff_t stride, size_t count);

    size_t width_ = 0;
    size_t height_ = 0;
    std::vector<Vector3> cells_;
    std::vector<float> decay_;
};

}

#endif
