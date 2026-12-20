#ifndef SHARED_LIGHTING_LIGHT_OVERLAY_H
#define SHARED_LIGHTING_LIGHT_OVERLAY_H

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "shared/WorldMap.h"
#include "shared/entities/EntityRegistry.h"
#include "shared/lighting/LightMap.h"
#include "shared/types/Light.h"

namespace shared {

class LightOverlay {
public:
    explicit LightOverlay(float tileSize) : tileSize_{tileSize} {}
    ~LightOverlay();

    LightOverlay(const LightOverlay&) = delete;
    LightOverlay& operator=(const LightOverlay&) = delete;

    void update(const WorldMap& map, const EntityRegistry& entities, float time);
    // Call inside BeginMode2D, after the world and before anything that should stay unlit.
    void draw() const;

private:
    void emit(int x, int y, const Light& light, uint32_t seed, float time);
    void upload();

    float tileSize_;
    LightMap lightMap_;
    Texture2D texture_{};
    std::vector<Color> pixels_;
};

}

#endif
