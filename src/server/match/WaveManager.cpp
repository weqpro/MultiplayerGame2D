#include "server/match/WaveManager.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <utility>

#include "server/World.h"
#include "server/controllers/ZombieController.h"
#include "shared/entities/NPC.h"
#include "shared/types/Appearance.h"

namespace server {
namespace {

constexpr shared::HealthPoint ZOMBIE_BASE_HEALTH = 100.0f;
constexpr Vector2 ZOMBIE_SIZE{12.0f, 12.0f};
constexpr std::array KEEP_AWAY_FROM{shared::EntityKind::PLAYER};
constexpr std::array ZOMBIE_SPRITES{"zombieMichael", "walkyZombie"};

} // namespace

WaveManager::WaveManager(const MatchSettings& settings, std::vector<SpawnZone> spawnerZones,
                         shared::EntityId goal, uint32_t seed)
    : settings_{settings},
      zones_{std::move(spawnerZones)},
      goal_{goal},
      rng_{seed},
      phaseTimer_{settings.waves.firstWaveDelay} {}

bool WaveManager::takeWaveChanged() noexcept {
    return std::exchange(waveChanged_, false);
}

void WaveManager::update(World& world, float dt) {
    forgetDead(world);

    switch (phase_) {
        case Phase::Break:
            phaseTimer_ -= dt;
            if (phaseTimer_ <= 0.0f) {
                startWave();
            }
            break;

        case Phase::Spawning:
            waveTimer_ -= dt;
            spawnTimer_ -= dt;
            if (spawnTimer_ <= 0.0f && aliveZombies() < settings_.maxAliveZombies) {
                spawnTimer_ = settings_.waves.spawnInterval;
                if (trySpawnZombie(world)) {
                    --toSpawn_;
                }
            }
            if (toSpawn_ <= 0) {
                phase_ = Phase::Fighting;
            }
            if (waveTimer_ <= 0.0f) {
                phase_ = Phase::Fighting;
            }
            break;

        case Phase::Fighting:
            waveTimer_ -= dt;
            if (alive_.empty() || waveTimer_ <= 0.0f) {
                phase_ = Phase::Break;
                phaseTimer_ = settings_.waves.breakBetweenWaves;
            }
            break;
    }
}

void WaveManager::startWave() {
    ++wave_;
    toSpawn_ = sizeOfWave(wave_);
    waveTimer_ = settings_.waves.maxWaveDuration;
    spawnTimer_ = 0.0f;
    phase_ = Phase::Spawning;
    waveChanged_ = true;

    const ZombieStats stats = statsForWave(wave_);
    std::cout << "Wave " << wave_ << ": " << toSpawn_ << " zombies, " << stats.health << " HP, "
              << stats.combat.damage << " damage, speed " << stats.locomotion.speed << std::endl;
}

int WaveManager::sizeOfWave(int wave) const {
    const int size = settings_.waves.firstWaveSize + settings_.waves.waveSizeGrowth * (wave - 1);
    return std::min(size, settings_.maxAliveZombies);
}

WaveManager::ZombieStats WaveManager::statsForWave(int wave) const {
    const WaveSettings& w = settings_.waves;
    const float n = static_cast<float>(wave - 1);
    const shared::Locomotion& baseMove = shared::NPC::LOCOMOTION;
    const shared::Combat& baseCombat = shared::NPC::COMBAT;

    return {
        .health = ZOMBIE_BASE_HEALTH * (1.0f + w.healthGrowth * n),
        .locomotion = {.speed = baseMove.speed * std::min(1.0f + w.speedGrowth * n, w.maxSpeedFactor)},
        .combat = {
            .damage = baseCombat.damage * (1.0f + w.damageGrowth * n),
            .reach = baseCombat.reach,
            .cooldown = std::max(baseCombat.cooldown - w.cooldownStep * n, w.minCooldown),
        },
    };
}

bool WaveManager::trySpawnZombie(World& world) {
    const SpawnZone::Rules rules{
        .size = ZOMBIE_SIZE,
        .keepAwayFrom = KEEP_AWAY_FROM,
        .keepAwayDistance = settings_.minPlayerDistanceForSpawn,
    };

    for (std::size_t i = 0; i < zones_.size(); ++i) {
        const std::size_t idx = (nextZone_ + i) % zones_.size();
        SpawnZone& zone = zones_[idx];
        if (zone.countNearby(world.entities(), shared::EntityKind::NPC) >= settings_.maxZombiesNearSpawner) {
            continue;
        }
        const auto pos = zone.findFreeSpot(world.entities(), world.worldMap(), rules);
        if (!pos) {
            continue;
        }

        const ZombieStats stats = statsForWave(wave_);
        std::uniform_int_distribution<std::size_t> pickSprite(0, ZOMBIE_SPRITES.size() - 1);
        const auto sprite = shared::parseSpriteKind(ZOMBIE_SPRITES[pickSprite(rng_)]);

        auto& zombie = world.spawn<shared::NPC>(
            shared::Body{.pos = *pos, .health = stats.health},
            shared::Appearance{.color = GRAY, .size = ZOMBIE_SIZE, .sprite = sprite.value_or(shared::SpriteKind::NONE)},
            stats.locomotion, stats.combat);
        world.possess<ZombieController>(zombie, tileCenter(zone.center()), settings_.zombieLeash,
                                        settings_.zombieSightRange, goal_);
        alive_.push_back(zombie.id());
        nextZone_ = idx + 1;
        return true;
    }
    return false;
}

void WaveManager::forgetDead(const World& world) {
    std::erase_if(alive_, [&world](shared::EntityId id) { return world.entities().find(id) == nullptr; });
}

}
