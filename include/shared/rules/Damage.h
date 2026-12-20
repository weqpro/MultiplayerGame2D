#ifndef SHARED_RULES_DAMAGE_H
#define SHARED_RULES_DAMAGE_H

#include "shared/types/EntityKind.h"

namespace shared {

[[nodiscard]] constexpr bool canDamage(EntityKind attacker, EntityKind target) noexcept {
    switch (attacker) {
        case EntityKind::NPC:
            return target == EntityKind::PLAYER || target == EntityKind::PLAYER_BASE;
        case EntityKind::PLAYER:
            return target == EntityKind::PLAYER || target == EntityKind::NPC;
        default:
            return false;
    }
}

}

#endif
