#ifndef SHARED_SPECTATOR_H
#define SHARED_SPECTATOR_H

#include <vector>

#include <raylib.h>

#include "shared/entities/EntityRegistry.h"
#include "shared/entities/Player.h"
#include "shared/types/Ids.h"

namespace shared {

class Spectator {
public:
    // When the target dies, switches to the living player nearest to `near`.
    const Player* follow(const EntityRegistry& entities, EntityId self, Vector2 near);
    void step(const EntityRegistry& entities, EntityId self, int direction);
    void reset() noexcept { target_ = NULL_ENTITY; }

private:
    static std::vector<const Player*> candidates(const EntityRegistry& entities, EntityId self);

    EntityId target_ = NULL_ENTITY;
};

}

#endif
