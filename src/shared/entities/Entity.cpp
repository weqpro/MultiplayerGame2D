#include "shared/entities/Entity.h"

#include <string>

namespace shared {

SpawnInfo Entity::describe() const {
    return SpawnInfo {
        .id = id_,
        .kind = kind(),
        .body = body_,
        .look = look_,
        .name = std::string{label()},
        .maxHealth = maxHealth_,
    };
}

void Entity::setAnimationState(const AnimationState state) {
    if (state == body_.animationState) return;
    body_.animationState = state;
    body_.animationTime_  = 0.0f;
}
}
