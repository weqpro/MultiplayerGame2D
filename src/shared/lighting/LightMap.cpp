#include "shared/lighting/LightMap.h"

#include <raymath.h>

namespace shared {

void LightMap::reset(const WorldMap& map) {
    width_ = map.width();
    height_ = map.height();
    cells_.assign(width_ * height_, Vector3{});
    decay_.resize(width_ * height_);
    for (size_t y = 0; y < height_; ++y) {
        for (size_t x = 0; x < width_; ++x) {
            decay_[y * width_ + x] = map.solid(int(x), int(y)) ? WALL_DECAY : AIR_DECAY;
        }
    }
}

void LightMap::emit(int x, int y, Vector3 color) {
    if (x < 0 || y < 0 || size_t(x) >= width_ || size_t(y) >= height_) return;
    Vector3& cell = cells_[size_t(y) * width_ + size_t(x)];
    cell = Vector3Max(cell, color);
}

void LightMap::spread() {
    const auto w = std::ptrdiff_t(width_);
    const auto h = std::ptrdiff_t(height_);
    for (int pass = 0; pass < SPREAD_PASSES; ++pass) {
        for (std::ptrdiff_t y = 0; y < h; ++y) {
            sweep(y * w, 1, width_);
            sweep(y * w + w - 1, -1, width_);
        }
        for (std::ptrdiff_t x = 0; x < w; ++x) {
            sweep(x, w, height_);
            sweep((h - 1) * w + x, -w, height_);
        }
    }
}

void LightMap::sweep(std::ptrdiff_t first, std::ptrdiff_t stride, size_t count) {
    Vector3 carry{};
    for (std::ptrdiff_t i = first; count > 0; --count, i += stride) {
        carry = Vector3Max(carry, cells_[i]);
        cells_[i] = carry;
        carry = Vector3Scale(carry, decay_[i]);
    }
}

}
