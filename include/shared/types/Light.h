#ifndef SHARED_TYPES_LIGHT_H
#define SHARED_TYPES_LIGHT_H

#include <raylib.h>

namespace shared {

struct Light {
    Vector3 color{};       // above 1 saturates near the source and reaches further
    float flicker = 0.0f;  // share of the brightness that wobbles over time
};

}

#endif
