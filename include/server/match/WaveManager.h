#ifndef SERVER_MATCH_WAVE_MANAGER_H
#define SERVER_MATCH_WAVE_MANAGER_H

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

#include "server/match/MatchSettings.h"
#include "server/match/SpawnZone.h"
#include "shared/entities/Agent.h"
#include "shared/types/Ids.h"

namespace server {

class World;

class WaveManager {
public:
    WaveManager(const MatchSettings& settings, std::vector<SpawnZone> spawnerZones,
                shared::EntityId goal, uint32_t seed);

    void update(World& world, float dt);

    [[nodiscard]] int wave() const noexcept { return wave_; }
    // Zero while a wave is running.
    [[nodiscard]] float nextWaveIn() const noexcept { return phase_ == Phase::Break ? phaseTimer_ : 0.0f; }
    [[nodiscard]] int aliveZombies() const noexcept { return static_cast<int>(alive_.size()); }
    [[nodiscard]] const std::vector<SpawnZone>& spawnerZones() const noexcept { return zones_; }

    [[nodiscard]] bool takeWaveChanged() noexcept;
    // True once after every zombie of a wave is dead.
    [[nodiscard]] bool takeWaveCleared() noexcept;

private:
    enum class Phase { Break, Spawning, Fighting };

    struct ZombieStats {
        shared::HealthPoint health;
        shared::Locomotion locomotion;
        shared::Combat combat;
    };

    [[nodiscard]] ZombieStats statsForWave(int wave) const;
    [[nodiscard]] int sizeOfWave(int wave) const;
    void startWave();
    bool trySpawnZombie(World& world);
    void forgetDead(const World& world);

    MatchSettings settings_;
    std::vector<SpawnZone> zones_;
    shared::EntityId goal_;
    std::mt19937 rng_;

    Phase phase_ = Phase::Break;
    int wave_ = 0;
    int toSpawn_ = 0;
    float phaseTimer_;
    float spawnTimer_ = 0.0f;
    std::size_t nextZone_ = 0;
    bool waveChanged_ = false;
    bool waveCleared_ = false;
    std::vector<shared::EntityId> alive_;
};

}

#endif
