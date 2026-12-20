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

class Match {
public:
    explicit Match(MatchSettings settings = {});

    [[nodiscard]] bool start(World& world, std::optional<uint32_t> seed = std::nullopt);

    shared::Player& spawnPlayer(World& world, std::string name, shared::SpriteKind sprite);

    void begin();
    void update(World& world, float dt);
    void lose(shared::GameOver reason);

    [[nodiscard]] shared::MatchPhase phase() const noexcept { return phase_; }
    [[nodiscard]] bool acceptsNewPlayers() const noexcept {
        return phase_ == shared::MatchPhase::WAITING ||
               (phase_ == shared::MatchPhase::RUNNING && waves_ && waves_->betweenWaves());
    }
    [[nodiscard]] shared::MatchStatusMessage status() const;
    [[nodiscard]] bool takeStatusChanged() noexcept;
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
    shared::MatchPhase phase_ = shared::MatchPhase::WAITING;
    shared::GameOver gameOver_ = shared::GameOver::NONE;
    bool statusChanged_ = false;
    bool waveCleared_ = false;
};

}

#endif
