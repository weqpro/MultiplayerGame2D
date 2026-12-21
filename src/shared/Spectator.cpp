#include "shared/Spectator.h"

#include <algorithm>

#include <raymath.h>

namespace shared {

std::vector<const Player*> Spectator::candidates(const EntityRegistry& entities, EntityId self) {
    std::vector<const Player*> players;
    for (const Player& player : entities.all<Player>()) {
        if (player.id() != self) players.push_back(&player);
    }
    std::ranges::sort(players, {}, &Player::id);
    return players;
}

const Player* Spectator::follow(const EntityRegistry& entities, EntityId self, Vector2 near) {
    if (target_ != self) {
        if (const Player* current = entities.find<Player>(target_)) return current;
    }
    const auto players = candidates(entities, self);
    if (players.empty()) {
        target_ = NULL_ENTITY;
        return nullptr;
    }
    const Player* nearest = *std::ranges::min_element(
        players, {}, [near](const Player* p) { return Vector2DistanceSqr(p->body().pos, near); });
    target_ = nearest->id();
    return nearest;
}

void Spectator::step(const EntityRegistry& entities, EntityId self, int direction) {
    if (direction == 0) return;
    const auto players = candidates(entities, self);
    if (players.empty()) return;

    const auto it = std::ranges::find(players, target_, &Player::id);
    const auto n = static_cast<long>(players.size());
    const long current = it == players.end() ? 0 : it - players.begin();
    target_ = players[static_cast<size_t>(((current + direction) % n + n) % n)]->id();
}

}
