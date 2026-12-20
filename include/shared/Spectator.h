#ifndef SHARED_SPECTATOR_H
#define SHARED_SPECTATOR_H

#include <vector>

#include <raylib.h>

#include "shared/entities/EntityRegistry.h"
#include "shared/entities/Player.h"
#include "shared/types/Ids.h"

namespace shared {

// Picks which living player a dead player's camera follows.
class Spectator {
public:
    // Keeps the target a living player other than `self`. When it is gone, switches to the
    // player nearest to `near`. Returns nullptr when nobody else is alive.
    const Player* follow(const EntityRegistry& entities, EntityId self, Vector2 near);
    // Moves to the next (+1) or previous (-1) living player, wrapping around.
    void step(const EntityRegistry& entities, EntityId self, int direction);
    void reset() noexcept { target_ = NULL_ENTITY; }

private:
    static std::vector<const Player*> candidates(const EntityRegistry& entities, EntityId self);

    EntityId target_ = NULL_ENTITY;
};

}

#endif
