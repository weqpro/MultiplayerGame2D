#include "client/World.h"

#include <algorithm>
#include <iostream>
#include <utility>

#include "shared/Protocol.h"
#include "shared/entities/Agent.h"
#include "shared/entities/EntityFactory.h"
#include "shared/WorldMap.h"
#include "shared/entities/Player.h"

namespace client {

void World::apply(const shared::PossessMessage& message) {
    pawn_ = message.pawn;
}

void World::apply(const shared::SpawnMessage& message) {
    for (const shared::SpawnInfo& info : message.entities) {
        auto entity = shared::makeEntity(info);
        if (!entity) {
            std::cerr << "Cannot spawn entity " << info.id << " of kind "
                      << static_cast<int>(info.kind) << std::endl;
            continue;
        }
        registry_.insert(std::move(entity));
    }

}

void World::apply(const shared::DespawnMessage& message) {
    for (const shared::EntityId id : message.ids) {
        registry_.erase(id);
    }
}

void World::apply(const shared::MapMessage& message) {
    auto mapRes = shared::WorldMap::fromNetwork(message);
    if (mapRes) {
        worldMap_ = std::move(*mapRes);
    } else {
        std::cerr << "Something is wrong with mapMessage" << std::endl;
    }
}

void World::apply(const shared::SnapshotMessage& message) {
    if (lastTick_ && message.tick <= *lastTick_) {
        return;
    }
    lastTick_ = message.tick;
    for (const shared::EntityState& state : message.entities) {
        if (auto* player = registry_.find<shared::Player>(state.id)) {
            player->savePrevPos();
            player->setBody(state.body);
        } else if (auto* entity = registry_.find(state.id)) {
            entity->setBody(state.body);
        }
    }
}

void World::apply(const shared::AttackEventMessage& message) {
    for (const auto& info : message.attacks) {
        float radius = 10.0f;
        if (const auto* agent = registry_.find<shared::Agent>(info.attacker)) {
            radius = agent->combat().reach + agent->appearance().size.x / 2.0f;
        }
        activeAttacks_.push_back({info.attacker, info.origin, info.dir, 0.15f, radius});
    }
}

void World::apply(const shared::MatchStatusMessage& message) {
    matchStatus_ = message;
}

void World::tickVisuals(float dt) {
    matchStatus_.nextWaveIn = std::max(0.0f, matchStatus_.nextWaveIn - dt);
    for (auto& a : activeAttacks_) a.timeLeft -= dt;
    std::erase_if(activeAttacks_, [](const shared::ActiveAttack& a) { return a.timeLeft <= 0.0f; });
}

std::optional<std::pair<shared::InputSeq, shared::Intent>> World::sampleIntent(float dt) {
    auto* pawn = registry_.find<shared::Agent>(pawn_);
    if (!pawn) {
        return std::nullopt;
    }
    shared::WorldView ctx{*pawn, registry_, mapView_, cam_.camera, dt};
    return std::pair{nextSeq_++, input_.decide(ctx)};
}

void World::apply(const shared::MatchResetMessage& /*message*/) {
    registry_ = decltype(registry_){};
    pawn_ = shared::NULL_ENTITY;
    worldMap_ = decltype(worldMap_){};
    activeAttacks_.clear();
    matchStatus_ = {};
    cam_ = decltype(cam_){};
}

void World::reset() {
    apply(shared::MatchResetMessage{});
    nextSeq_ = 1;
    lastTick_.reset();
}

}
