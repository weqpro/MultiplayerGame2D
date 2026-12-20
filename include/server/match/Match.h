#ifndef SERVER_MATCH_MATCH_H
#define SERVER_MATCH_MATCH_H

#include <cstdint>
#include <optional>
#include <random>
#include <string>

#include <raylib.h>

#include "server/match/MatchSettings.h"
#include "server/match/SpawnZone.h"
#include "server/match/WaveManager.h"
#include "shared/Protocol.h"
#include "shared/SpriteLibrary.h"
#include "shared/entities/Player.h"
#include "shared/types/Ids.h"

namespace server {

class World;

enum class MatchState { Running, Lost };

class Match {
public:
    explicit Match(MatchSettings settings = {});

    [[nodiscard]] bool start(World& world, std::optional<uint32_t> seed = std::nullopt);

    shared::Player& spawnPlayer(World& world, std::string name, shared::SpriteKind sprite);

    MatchState update(World& world, float dt);
    void lose(shared::GameOver reason);

    [[nodiscard]] MatchState state() const noexcept { return state_; }
    [[nodiscard]] shared::MatchStatusMessage status() const;
    [[nodiscard]] bool takeStatusChanged() noexcept;
    // True once after each cleared wave, once the surviving players are healed.
    [[nodiscard]] bool takeWaveCleared() noexcept;

    [[nodiscard]] const MatchSettings& settings() const noexcept { return settings_; }
    [[nodiscard]] const std::optional<SpawnZone>& playerZone() const noexcept { return playerZone_; }
    [[nodiscard]] const std::optional<WaveManager>& waves() const noexcept { return waves_; }

private:
    MatchSettings settings_;
    std::mt19937 rng_;
    shared::EntityId base_{shared::NULL_ENTITY};
    std::optional<SpawnZone> playerZone_;
    std::optional<WaveManager> waves_;
    MatchState state_ = MatchState::Running;
    shared::GameOver gameOver_ = shared::GameOver::NONE;
    bool statusChanged_ = false;
    bool waveCleared_ = false;
};

}

#endif
