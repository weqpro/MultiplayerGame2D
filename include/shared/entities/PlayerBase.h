#ifndef SHARED_ENTITIES_PLAYER_BASE_H
#define SHARED_ENTITIES_PLAYER_BASE_H

#include <string_view>

#include "shared/entities/Agent.h"

namespace shared {

class PlayerBase final : public Agent {
public:
    static constexpr EntityKind KIND = EntityKind::PLAYER_BASE;
    static constexpr Locomotion LOCOMOTION{.speed = 0.0f};
    static constexpr Combat COMBAT{.damage = 0_hp, .reach = 0.0f, .cooldown = 0.0f};
    static constexpr Light LIGHT{.color = {1.0f, 1.0f, 1.0f}};

    PlayerBase(EntityId id, const Body& body, const Appearance& look)
        : Agent{id, body, look, LOCOMOTION, COMBAT} {}

    [[nodiscard]] EntityKind kind() const noexcept override { return KIND; }
    [[nodiscard]] std::string_view label() const noexcept override { return "Base"; }
    [[nodiscard]] std::optional<Light> light() const noexcept override { return LIGHT; }
};

}

#endif
