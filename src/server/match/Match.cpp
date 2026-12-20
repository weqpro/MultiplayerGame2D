#include "server/match/Match.h"

#include <array>
#include <iostream>
#include <utility>
#include <vector>

#include "server/World.h"
#include "server/match/MatchLayout.h"
#include "shared/Bst.h"
#include "shared/Tiles.h"
#include "shared/SpriteLibrary.h"
#include "shared/WorldMap.h"
#include "shared/entities/PlayerBase.h"
#include "shared/entities/ZombieSpawner.h"

namespace server {
namespace {

constexpr Color BASE_COLOR = GOLD;
constexpr Color SPAWNER_COLOR = {110, 20, 30, 255};
constexpr Vector2 SPAWNER_SIZE{14.0f, 14.0f};

} // namespace

Match::Match(MatchSettings settings) : settings_{std::move(settings)} {}

bool Match::start(World& world, std::optional<uint32_t> seed) {
    const uint32_t mapSeed = seed.value_or(std::random_device{}());
    std::cout << "Match seed: " << mapSeed << std::endl;
    rng_.seed(mapSeed);

    const int w = settings_.mapWidth;
    const int h = settings_.mapHeight;
    auto [grid, bspLayout] = shared::bsp::generate(w, h, {}, mapSeed);
    const MatchLayout layout = planMatchLayout(grid, w, h, bspLayout, settings_, rng_);

    constexpr std::array SOLID{shared::tiles::WALL};
    constexpr std::array NON_SOLID{shared::tiles::FLOOR, shared::tiles::TORCH};
    auto map = shared::WorldMap::fromGrid(w, h, std::move(grid), SOLID, NON_SOLID);
    if (!map) {
        std::cerr << "Failed to build the generated map" << std::endl;
        return false;
    }
    world.setMap(std::move(*map), std::move(bspLayout));

    auto& base = world.spawn<shared::PlayerBase>(
        shared::Body{.pos = tileCenter(layout.base), .health = settings_.baseHealth},
        shared::Appearance{.color = BASE_COLOR, .size = settings_.baseSize});
    base_ = base.id();
    world.addFixedGoal(base_, layout.base.x, layout.base.y);

    std::vector<SpawnZone> spawnerZones;
    for (const Tile& t : layout.spawners) {
        world.spawn<shared::ZombieSpawner>(shared::Body{.pos = tileCenter(t)},
                                           shared::Appearance{.color = SPAWNER_COLOR, .size = SPAWNER_SIZE});
        spawnerZones.emplace_back(world.worldMap(), t, settings_.zombieSpawnRadius, rng_);
    }

    playerZone_.emplace(world.worldMap(), layout.base, settings_.playerSpawnRadius, rng_);
    waves_.emplace(settings_, std::move(spawnerZones), base_, static_cast<uint32_t>(rng_()));
    phase_ = shared::MatchPhase::WAITING;
    gameOver_ = shared::GameOver::NONE;
    statusChanged_ = true;
    return true;
}

shared::Player& Match::spawnPlayer(World& world, std::string name, shared::SpriteKind sprite) {
    const SpawnZone::Rules rules{.size = shared::Appearance{}.size};

    std::optional<Vector2> pos;
    if (playerZone_) {
        pos = playerZone_->findFreeSpot(world.entities(), world.worldMap(), rules);
        if (!pos) {
            SpawnZone wider{world.worldMap(), playerZone_->center(), playerZone_->radius() * 2, rng_};
            pos = wider.findFreeSpot(world.entities(), world.worldMap(), rules);
        }
        if (!pos) {
            std::cerr << "No free spot near the base for " << name << "; spawning on the base tile" << std::endl;
            pos = tileCenter(playerZone_->center());
        }
    }

    return world.spawn<shared::Player>(shared::Body{.pos = pos.value_or(Vector2{0, 0})},
                                       shared::Appearance{.sprite = sprite}, std::move(name));
}

void Match::begin() {
    if (phase_ != shared::MatchPhase::WAITING) return;
    phase_ = shared::MatchPhase::RUNNING;
    statusChanged_ = true;
}

void Match::update(World& world, float dt) {
    if (phase_ != shared::MatchPhase::RUNNING) {
        return;
    }
    if (waves_) {
        waves_->update(world, dt);
        if (waves_->takeWaveChanged()) {
            statusChanged_ = true;
        }
        if (waves_->takeWaveCleared()) {
            world.healPlayers();
            waveCleared_ = true;
        }
    }
    if (world.entities().find(base_) == nullptr) {
        lose(shared::GameOver::BASE_DESTROYED);
    }
}

void Match::lose(shared::GameOver reason) {
    if (phase_ != shared::MatchPhase::RUNNING) return;
    phase_ = shared::MatchPhase::OVER;
    gameOver_ = reason;
    statusChanged_ = true;
    const char* why = reason == shared::GameOver::BASE_DESTROYED ? "The base was destroyed" : "Every player died";
    std::cout << why << " on wave " << (waves_ ? waves_->wave() : 0) << ". Game over." << std::endl;
}

shared::MatchStatusMessage Match::status() const {
    return {
        .phase = phase_,
        .wave = static_cast<std::uint16_t>(waves_ ? waves_->wave() : 0),
        .gameOver = gameOver_,
        .nextWaveIn = waves_ ? waves_->nextWaveIn() : 0.0f,
    };
}

bool Match::takeStatusChanged() noexcept {
    return std::exchange(statusChanged_, false);
}

bool Match::takeWaveCleared() noexcept {
    return std::exchange(waveCleared_, false);
}

}
