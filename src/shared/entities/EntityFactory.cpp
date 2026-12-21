#include "shared/entities/EntityFactory.h"

#include "shared/entities/NPC.h"
#include "shared/entities/Player.h"
#include "shared/entities/PlayerBase.h"
#include "shared/entities/ZombieSpawner.h"

namespace shared {
namespace {

std::unique_ptr<Entity> makeOfKind(const SpawnInfo& info) {
    switch (info.kind) {
        case EntityKind::PLAYER:
            return std::make_unique<Player>(info.id, info.body, info.look, info.name);
        case EntityKind::NPC:
            return std::make_unique<NPC>(info.id, info.body, info.look);
        case EntityKind::PLAYER_BASE:
            return std::make_unique<PlayerBase>(info.id, info.body, info.look);
        case EntityKind::ZOMBIE_SPAWNER:
            return std::make_unique<ZombieSpawner>(info.id, info.body, info.look);
        case EntityKind::COUNT:
            break;
    }
    return nullptr;
}

} // namespace

std::unique_ptr<Entity> makeEntity(const SpawnInfo& info) { // TODO: add attributes
    if (info.id == NULL_ENTITY) {
        return nullptr;
    }
    auto entity = makeOfKind(info);
    if (entity) {
        entity->setMaxHealth(info.maxHealth);
    }
    return entity;
}

}
