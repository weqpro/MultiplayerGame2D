#include "server/World.h"

#include <iostream>
#include <raylib.h>
#include <utility>

#include "shared/entities/Entity.h"
#include "shared/entities/NPC.h"
#include "shared/entities/Player.h"
#include "shared/Renderer.h"

namespace server {

namespace {
constexpr size_t LOAD_MAP_RETRY = 10; 
}

void World::despawn(shared::EntityId id) {
    possessions_.erase(id);
    if (registry_.erase(id)) {
        events_.despawned.push_back(id);
    }
}

void World::release(shared::EntityId pawn) {
    possessions_.erase(pawn);
}

void World::healPlayers() {
    for (const shared::Player& player : registry_.all<shared::Player>()) {
        shared::Body body = player.body();
        body.health = player.maxHealth();
        registry_.find(player.id())->setBody(body);
    }
}

void World::update(float dt) {
    occupancy_.clear();
    for (const shared::NPC& npc : registry_.all<shared::NPC>()) {
        int tx = int(npc.body().pos.x) / int(shared::Renderer::TILE);
        int ty = int(npc.body().pos.y) / int(shared::Renderer::TILE);
        occupancy_.mark(tx, ty);
    }
    flowFields_.update(registry_, mapView_, occupancy_, dt);

    decisions_.clear();
    for (auto& [id, possession] : possessions_) {
        shared::WorldView ctx{*possession.pawn, registry_, mapView_, cam_.camera, dt, nullptr, &flowFields_};
        decisions_.emplace_back(possession.pawn, possession.controller->decide(ctx));
    }
    for (auto& [pawn, intent] : decisions_) {
        shared::WorldView ctx{*pawn, registry_, mapView_, cam_.camera, dt, &events_.attacks, &flowFields_};
        pawn->act(intent, colQuery_, ctx);
        pawn->updateAnimation(dt);
    }
    despawnDead();
}

void World::despawnDead() {
    std::vector<shared::EntityId> dead;
    for (const shared::Agent& agent : registry_.all<shared::Agent>()) {
        if (agent.body().health <= 0.0f) {
            dead.push_back(agent.id());
        }
    }
    for (const shared::EntityId id : dead) {
        despawn(id);
    }
}

World::Events World::drainEvents() {
    return std::exchange(events_, {});
}

std::vector<shared::ActiveAttack> World::pendingActiveAttacks() const {
    std::vector<shared::ActiveAttack> result;
    for (const auto& info : events_.attacks) {
        float radius = 10.0f;
        if (const auto* agent = registry_.find<shared::Agent>(info.attacker)) {
            radius = agent->combat().reach + agent->appearance().size.x / 2.0f;
        }
        result.push_back({info.attacker, info.origin, info.dir, 0.15f, radius});
    }
    return result;
}

void World::loadMapFile(const std::filesystem::path& mapPath) {
    for (size_t i = 0; i < LOAD_MAP_RETRY; ++i) {
        auto map = shared::WorldMap::fromFile(mapPath);
        if (map) {
            setMap(std::move(*map));
            return;
        }
    }
    std::cerr << "Failed to load map " << mapPath << std::endl;
}

void World::setMap(shared::WorldMap map, shared::bsp::Layout layout) {
    worldMap_ = std::move(map);
    layout_ = std::move(layout);
    occupancy_ = OccupancyMap(worldMap_.width(), worldMap_.height());
    flowFields_ = FlowFieldManager(worldMap_.width(), worldMap_.height());
}

void World::addFixedGoal(shared::EntityId owner, int tileX, int tileY) {
    flowFields_.addFixedGoal(owner, tileX, tileY);
}

void World::reset() {
    possessions_.clear();
    registry_ = shared::EntityRegistry{};
    events_ = {};
    decisions_.clear();
    setMap(shared::WorldMap{});
    cam_ = CameraWrapper{};
}

}
