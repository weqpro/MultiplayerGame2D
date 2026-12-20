#include "shared/lighting/LightOverlay.h"

#include <cmath>

#include <raymath.h>

#include "shared/Tiles.h"

namespace shared {
namespace {

// Two detuned sines read as an irregular flame without the jitter of per-frame noise.
float wobble(float time, uint32_t seed) {
    const float phase = static_cast<float>(seed % 6283u) / 1000.0f;
    return 0.5f + 0.3f * std::sin(7.3f * time + phase) + 0.2f * std::sin(17.9f * time + 2.1f * phase);
}

unsigned char toByte(float v) {
    return static_cast<unsigned char>(std::lround(Clamp(v, 0.0f, 1.0f) * 255.0f));
}

} // namespace

LightOverlay::~LightOverlay() {
    if (IsTextureValid(texture_)) {
        UnloadTexture(texture_);
    }
}

void LightOverlay::update(const WorldMap& map, const EntityRegistry& entities, float time) {
    lightMap_.reset(map);

    for (size_t y = 0; y < map.height(); ++y) {
        for (size_t x = 0; x < map.width(); ++x) {
            if (map.tile(x, y) == tiles::TORCH) {
                emit(int(x), int(y), tiles::TORCH_LIGHT, tiles::hash(int(x), int(y)), time);
            }
        }
    }
    for (const Entity& entity : entities.all()) {
        if (const auto light = entity.light()) {
            const Vector2 pos = entity.body().pos;
            emit(int(std::floor(pos.x / tileSize_)), int(std::floor(pos.y / tileSize_)), *light, entity.id(), time);
        }
    }

    lightMap_.spread();
    upload();
}

void LightOverlay::emit(int x, int y, const Light& light, uint32_t seed, float time) {
    const float brightness = 1.0f - light.flicker * wobble(time, seed);
    lightMap_.emit(x, y, Vector3Scale(light.color, brightness));
}

void LightOverlay::upload() {
    const int w = static_cast<int>(lightMap_.width());
    const int h = static_cast<int>(lightMap_.height());
    if (texture_.width != w || texture_.height != h) {
        if (IsTextureValid(texture_)) {
            UnloadTexture(texture_);
            texture_ = {};
        }
        if (w == 0 || h == 0) return;
        const Image black = GenImageColor(w, h, BLACK);
        texture_ = LoadTextureFromImage(black);
        UnloadImage(black);
        SetTextureFilter(texture_, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(texture_, TEXTURE_WRAP_CLAMP);
    }
    if (!IsTextureValid(texture_)) return;

    const auto& cells = lightMap_.cells();
    pixels_.resize(cells.size());
    for (size_t i = 0; i < cells.size(); ++i) {
        pixels_[i] = {toByte(cells[i].x), toByte(cells[i].y), toByte(cells[i].z), 255};
    }
    UpdateTexture(texture_, pixels_.data());
}

void LightOverlay::draw() const {
    if (!IsTextureValid(texture_)) return;

    const auto w = static_cast<float>(texture_.width);
    const auto h = static_cast<float>(texture_.height);
    BeginBlendMode(BLEND_MULTIPLIED);
    DrawTexturePro(texture_, {0, 0, w, h}, {0, 0, w * tileSize_, h * tileSize_}, {0, 0}, 0.0f, WHITE);
    EndBlendMode();
}

}
