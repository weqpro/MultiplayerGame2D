#ifndef SERVER_MATCH_MATCH_SETTINGS_H
#define SERVER_MATCH_MATCH_SETTINGS_H

#include <raylib.h>

#include "shared/types/Units.h"

namespace server {

struct WaveSettings {
    int firstWaveSize = 8;
    int waveSizeGrowth = 4;

    float healthGrowth = 0.20f;
    float damageGrowth = 0.10f;
    float speedGrowth = 0.03f;
    float maxSpeedFactor = 1.5f;
    float cooldownStep = 0.03f;
    float minCooldown = 0.5f;

    float spawnInterval = 0.4f;
    float firstWaveDelay = 5.0f;
    float breakBetweenWaves = 10.0f;
    float maxWaveDuration = 120.0f;
};

struct MatchSettings {
    int mapWidth = 50;
    int mapHeight = 50;

    // In tiles of walking distance.
    int playerSpawnRadius = 4;
    int zombieSpawnRadius = 5;

    int spawnerCount = 4;
    float minSpawnerSpacing = 15.0f;          // tiles
    float minSpawnerDistanceFromBase = 0.4f;  // share of the farthest walking distance from the base

    int baseClearingRadius = 3;
    int spawnerClearingRadius = 2;

    float torchSpacing = 9.8f;                // tiles
    float torchDistanceFromSpawner = 8.0f;    // tiles, so spawners glow in the dark

    shared::HealthPoint baseHealth = 1000.0f;
    Vector2 baseSize{24.0f, 24.0f};

    int maxAliveZombies = 40;
    int maxZombiesNearSpawner = 6;
    float minPlayerDistanceForSpawn = 3.0f;   // tiles

    float zombieLeash = 120.0f;               // px
    float zombieSightRange = 120.0f;          // px

    WaveSettings waves{};
};

}

#endif
