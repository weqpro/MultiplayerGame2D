#ifndef CLIENT_WORLD_H
#define CLIENT_WORLD_H

#include <optional>
#include <utility>
#include <vector>

#include <raylib.h>

#include "shared/WorldMap.h"
#include "shared/Protocol.h"
#include "shared/SmoothOperator.h"
#include "shared/controllers/KeyboardController.h"
#include "shared/entities/EntityRegistry.h"
#include "shared/types/ActiveAttack.h"
#include "shared/types/Ids.h"
#include "shared/types/Intent.h"

namespace client {

class World {
public:
    void apply(const shared::PossessMessage& message);
    void apply(const shared::SpawnMessage& message);
    void apply(const shared::DespawnMessage& message);
    void apply(const shared::SnapshotMessage& message);
    void apply(const shared::MapMessage& message);
    void apply(const shared::AttackEventMessage& message);
    void apply(const shared::MatchStatusMessage& message);
    void apply(const shared::MatchResetMessage& message);

    void tickVisuals(float dt);

    [[nodiscard]] std::optional<std::pair<shared::InputSeq, shared::Intent>> sampleIntent(float dt);

    [[nodiscard]] const shared::EntityRegistry& entities() const noexcept { return registry_; }
    [[nodiscard]] shared::EntityId pawn() const noexcept { return pawn_; }
    [[nodiscard]] const shared::WorldMap& worldMap() const noexcept { return worldMap_; }
    [[nodiscard]] CameraWrapper& camera() noexcept { return cam_; }
    [[nodiscard]] const CameraWrapper& camera() const noexcept { return cam_; }
    [[nodiscard]] const std::vector<shared::ActiveAttack>& activeAttacks() const noexcept { return activeAttacks_; }
    [[nodiscard]] const shared::MatchStatusMessage& matchStatus() const noexcept { return matchStatus_; }
    [[nodiscard]] bool waitingForHost() const noexcept { return matchStatus_.phase == shared::MatchPhase::WAITING; }
    [[nodiscard]] bool gameOver() const noexcept { return matchStatus_.phase == shared::MatchPhase::OVER; }

    void reset();
private:
    shared::EntityRegistry registry_;
    shared::EntityId pawn_{shared::NULL_ENTITY};
    shared::KeyboardController input_;
    shared::InputSeq nextSeq_{1};
    std::optional<shared::Tick> lastTick_;
    shared::WorldMap worldMap_{};
    shared::MapView mapView_{worldMap_};
    CameraWrapper cam_;
    std::vector<shared::ActiveAttack> activeAttacks_;
    shared::MatchStatusMessage matchStatus_{};

};

}

#endif // CLIENT_WORLD_H
