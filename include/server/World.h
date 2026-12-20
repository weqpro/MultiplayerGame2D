#ifndef SERVER_WORLD_H
#define SERVER_WORLD_H

#include <cassert>
#include <concepts>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

#include "server/CollisionQuery.h"
#include "server/FlowFieldManager.h"
#include "server/OccupancyMap.h"
#include "shared/Bst.h"
#include "shared/WorldMap.h"
#include "shared/contracts/IController.h"
#include "shared/entities/Agent.h"
#include "shared/entities/EntityRegistry.h"
#include "shared/Protocol.h"
#include "shared/types/ActiveAttack.h"
#include "shared/types/Ids.h"
#include "shared/SmoothOperator.h"

namespace server {

class World {
public:
    struct Events {
        std::vector<shared::EntityId> spawned;
        std::vector<shared::EntityId> despawned;
        std::vector<shared::AttackEventInfo> attacks;
    };

    template <std::derived_from<shared::Entity> T, typename... Args>
    T& spawn(Args&&... args) {
        auto entity = std::make_unique<T>(nextId_++, std::forward<Args>(args)...);
        T& ref = *entity;
        registry_.insert(std::move(entity));
        events_.spawned.push_back(ref.id());
        return ref;
    }

    // Also drops the entity's controller, if it has one.
    void despawn(shared::EntityId id);

    template <std::derived_from<shared::IController> C, typename... Args>
    C& possess(shared::Agent& pawn, Args&&... args) {
        assert(registry_.find(pawn.id()) == &pawn);
        auto controller = std::make_unique<C>(std::forward<Args>(args)...);
        C& ref = *controller;
        possessions_[pawn.id()] = Possession{&pawn, std::move(controller)};
        return ref;
    }

    void release(shared::EntityId pawn);

    template <std::derived_from<shared::IController> C>
    [[nodiscard]] C* controllerOf(shared::EntityId pawn) noexcept {
        const auto it = possessions_.find(pawn);
        return it == possessions_.end() ? nullptr : dynamic_cast<C*>(it->second.controller.get());
    }

    void update(float dt);

    [[nodiscard]] Events drainEvents();
    [[nodiscard]] const std::vector<shared::AttackEventInfo>& pendingAttacks() const noexcept { return events_.attacks; }
    [[nodiscard]] std::vector<shared::ActiveAttack> pendingActiveAttacks() const;

    [[nodiscard]] const shared::EntityRegistry& entities() const noexcept { return registry_; }
    [[nodiscard]] const shared::WorldMap& worldMap() const noexcept { return worldMap_; }
    // BSP leaves of the generated map; empty when the map was loaded from a file.
    [[nodiscard]] const shared::bsp::Layout& mapLayout() const noexcept { return layout_; }
#ifdef ENABLE_DEBUG_DRAW
    [[nodiscard]] const FlowFieldManager& flowFields() const noexcept { return flowFields_; }
    [[nodiscard]] const OccupancyMap& occupancy() const noexcept { return occupancy_; }
#endif
    [[nodiscard]] CameraWrapper& camera() noexcept { return cam_; }
    [[nodiscard]] const CameraWrapper& camera() const noexcept { return cam_; }
    void loadMapFile(const std::filesystem::path& mapPath = "assets/test_map.json");
    void setMap(shared::WorldMap map, shared::bsp::Layout layout = {});
    void addFixedGoal(shared::EntityId owner, int tileX, int tileY);
    void healPlayers();
    // Keeps nextId_ growing so stale packets from the old world never match new entities.
    void reset();

private:
    // Despawns every agent at 0 health. Runs after all actions, so same-tick hits all land.
    void despawnDead();

    struct Possession {
        shared::Agent* pawn;
        std::unique_ptr<shared::IController> controller;
    };

    shared::EntityRegistry registry_;
    std::unordered_map<shared::EntityId, Possession> possessions_;
    shared::EntityId nextId_{1};
    Events events_;
    // Reused every tick so update() doesn't allocate once its capacity has grown.
    std::vector<std::pair<shared::Agent*, shared::Intent>> decisions_;
    shared::WorldMap worldMap_{};
    shared::MapView mapView_{worldMap_};
    shared::bsp::Layout layout_;
    CameraWrapper cam_;
    CollisionQuery colQuery_;
    OccupancyMap occupancy_;
    FlowFieldManager flowFields_;
};

}

#endif // SERVER_WORLD_H
