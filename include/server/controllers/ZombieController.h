#ifndef SERVER_CONTROLLERS_ZOMBIE_CONTROLLER_H
#define SERVER_CONTROLLERS_ZOMBIE_CONTROLLER_H

#include <optional>

#include <raylib.h>

#include "server/controllers/WanderController.h"
#include "shared/types/Ids.h"

namespace shared { class Entity; }

namespace server {

class ZombieController final : public WanderController {
public:
    ZombieController(Vector2 home, float leash, float playerDistance,
                     shared::EntityId goal = shared::NULL_ENTITY)
      : WanderController{home, leash},
        playerDistanceSqr_{playerDistance * playerDistance},
        goal_{goal} {}

    [[nodiscard]] shared::Intent decide(const shared::WorldView& ctx) override;

private:
    std::optional<shared::EntityId> tryFindPlayer(const shared::WorldView& ctx);
    [[nodiscard]] shared::Intent moveAndAttack(const shared::WorldView& ctx, const shared::Entity& target) const;

    std::optional<shared::EntityId> targetId_;
    float playerDistanceSqr_;
    shared::EntityId goal_;
};

}

#endif
