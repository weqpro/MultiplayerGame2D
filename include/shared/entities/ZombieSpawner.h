#ifndef SHARED_ENTITIES_ZOMBIE_SPAWNER_H
#define SHARED_ENTITIES_ZOMBIE_SPAWNER_H

#include <string_view>

#include "shared/entities/Entity.h"

namespace shared {

// Not an Agent, so it is never collided with, hit or destroyed.
class ZombieSpawner final : public Entity {
public:
    static constexpr EntityKind KIND = EntityKind::ZOMBIE_SPAWNER;
    static constexpr Light LIGHT{.color = {0.72f, 0.10f, 0.07f}, .flicker = 0.25f};

    ZombieSpawner(EntityId id, const Body& body, const Appearance& look) : Entity{id, body, look} {}

    [[nodiscard]] EntityKind kind() const noexcept override { return KIND; }
    [[nodiscard]] std::string_view label() const noexcept override { return "Spawner"; }
    [[nodiscard]] std::optional<Light> light() const noexcept override { return LIGHT; }
};

}

#endif
