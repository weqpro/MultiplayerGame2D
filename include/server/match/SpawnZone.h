#ifndef SERVER_MATCH_SPAWN_ZONE_H
#define SERVER_MATCH_SPAWN_ZONE_H

#include <cstddef>
#include <optional>
#include <random>
#include <span>
#include <vector>

#include <raylib.h>

#include "server/match/Tile.h"
#include "shared/WorldMap.h"
#include "shared/entities/EntityRegistry.h"
#include "shared/types/EntityKind.h"

namespace server {

class SpawnZone {
public:
    struct Rules {
        Vector2 size{12.0f, 12.0f};
        std::span<const shared::EntityKind> keepAwayFrom{};
        float keepAwayDistance = 0.0f;  // tiles
    };

    // Candidates are the floor tiles within `radius` walking steps of `center`.
    SpawnZone(const shared::WorldMap& map, Tile center, int radius, std::mt19937& rng);

    [[nodiscard]] std::optional<Vector2> findFreeSpot(const shared::EntityRegistry& entities,
                                                      const shared::WorldMap& map, const Rules& rules);

    [[nodiscard]] int countNearby(const shared::EntityRegistry& entities, shared::EntityKind kind) const;

    [[nodiscard]] Tile center() const noexcept { return center_; }
    [[nodiscard]] int radius() const noexcept { return radius_; }
    [[nodiscard]] const std::vector<Tile>& candidates() const noexcept { return candidates_; }

private:
    Tile center_;
    int radius_;
    std::vector<Tile> candidates_;
    std::size_t cursor_ = 0;
};

}

#endif
