#ifndef SHARED_TYPES_BODY_H
#define SHARED_TYPES_BODY_H

#include <raylib.h>
#include <tuple>

#include "shared/types/Units.h"
#include "shared/Sprites.h"

namespace shared {

struct Body {
    Vector2 pos{};
    HealthPoint health{100_hp};
    AnimationState animationState {AnimationState::IDLE};
    float animationTime_ = 0.0f;

    static constexpr auto fields(auto& self) { return std::tie(self.pos, self.health, self.animationState, self.animationTime_); }
};

}

#endif
