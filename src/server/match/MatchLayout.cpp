#include "server/match/MatchLayout.h"

#include <algorithm>
#include <deque>
#include <iostream>
#include <limits>
#include <random>

#include "shared/Tiles.h"

namespace server {
namespace {

constexpr int UNREACHABLE = -1;

class Grid {
public:
    Grid(std::vector<uint16_t>& tiles, int width, int height) : tiles_{tiles}, w_{width}, h_{height} {}

    int width() const { return w_; }
    int height() const { return h_; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w_ && y < h_; }
    bool floor(int x, int y) const { return inside(x, y) && tiles_[index(x, y)] == shared::bsp::FLOOR; }
    bool wall(int x, int y) const { return inside(x, y) && tiles_[index(x, y)] == shared::bsp::WALL; }
    int index(int x, int y) const { return y * w_ + x; }
    void set(Tile t, uint16_t tile) { tiles_[index(t.x, t.y)] = tile; }

    void carveDisk(Tile c, int radius) {
        for (int dy = -radius; dy <= radius; ++dy) {
            for (int dx = -radius; dx <= radius; ++dx) {
                const int x = c.x + dx;
                const int y = c.y + dy;
                if (dx * dx + dy * dy > radius * radius) continue;
                if (x < 1 || y < 1 || x > w_ - 2 || y > h_ - 2) continue;
                tiles_[index(x, y)] = shared::bsp::FLOOR;
            }
        }
    }

    std::vector<int> walkingDistances(Tile start) const {
        std::vector<int> dist(static_cast<size_t>(w_) * h_, UNREACHABLE);
        if (!floor(start.x, start.y)) return dist;

        std::deque<Tile> open{start};
        dist[index(start.x, start.y)] = 0;
        constexpr int DX[] = {1, -1, 0, 0};
        constexpr int DY[] = {0, 0, 1, -1};
        while (!open.empty()) {
            const Tile cur = open.front();
            open.pop_front();
            for (int d = 0; d < 4; ++d) {
                const int nx = cur.x + DX[d];
                const int ny = cur.y + DY[d];
                if (!floor(nx, ny) || dist[index(nx, ny)] != UNREACHABLE) continue;
                dist[index(nx, ny)] = dist[index(cur.x, cur.y)] + 1;
                open.push_back({nx, ny});
            }
        }
        return dist;
    }

private:
    std::vector<uint16_t>& tiles_;
    int w_;
    int h_;
};

Tile toTile(Vector2 v) { return {static_cast<int>(v.x), static_cast<int>(v.y)}; }

float distSq(Tile a, Tile b) {
    const float dx = static_cast<float>(a.x - b.x);
    const float dy = static_cast<float>(a.y - b.y);
    return dx * dx + dy * dy;
}

Tile pickBaseTile(const Grid& grid, const shared::bsp::Layout& layout) {
    const Vector2 mid{static_cast<float>(grid.width()) / 2.0f, static_cast<float>(grid.height()) / 2.0f};
    auto distToMid = [mid](Vector2 p) {
        const float dx = p.x - mid.x;
        const float dy = p.y - mid.y;
        return dx * dx + dy * dy;
    };

    const shared::bsp::Leaf* best = nullptr;
    for (const auto& leaf : layout.leaves) {
        if (leaf.hasCave && (!best || distToMid(leaf.center) < distToMid(best->center))) {
            best = &leaf;
        }
    }
    if (best) {
        return toTile(best->centerTile);
    }

    Tile nearest = toTile(mid);
    float bestDist = std::numeric_limits<float>::max();
    for (int y = 0; y < grid.height(); ++y) {
        for (int x = 0; x < grid.width(); ++x) {
            const float d = distToMid({x + 0.5f, y + 0.5f});
            if (grid.floor(x, y) && d < bestDist) {
                bestDist = d;
                nearest = {x, y};
            }
        }
    }
    return nearest;
}

struct Candidate {
    Tile tile;
    int distance;
};

void pickSpread(std::vector<Candidate> candidates, std::vector<Tile>& chosen, const MatchSettings& settings,
                Tile base) {
    std::ranges::sort(candidates, std::greater{}, &Candidate::distance);
    const float spacingSq = settings.minSpawnerSpacing * settings.minSpawnerSpacing;
    for (const Candidate& c : candidates) {
        if (static_cast<int>(chosen.size()) >= settings.spawnerCount) return;
        if (c.tile == base) continue;
        const bool crowded = std::ranges::any_of(chosen, [&](Tile t) { return distSq(t, c.tile) < spacingSq; });
        if (!crowded) chosen.push_back(c.tile);
    }
}

bool nextToWall(const Grid& grid, Tile t) {
    return grid.wall(t.x + 1, t.y) || grid.wall(t.x - 1, t.y) || grid.wall(t.x, t.y + 1) || grid.wall(t.x, t.y - 1);
}

bool outsideClearing(Tile t, Tile center, int radius) {
    const float r = static_cast<float>(radius + 1);
    return distSq(t, center) > r * r;
}

void placeTorches(Grid& grid, const MatchLayout& layout, const MatchSettings& settings, std::mt19937& rng) {
    const float spacingSq = settings.torchSpacing * settings.torchSpacing;
    const float spawnerGapSq = settings.torchDistanceFromSpawner * settings.torchDistanceFromSpawner;
    auto allowed = [&](Tile t) {
        return outsideClearing(t, layout.base, settings.baseClearingRadius) &&
               std::ranges::none_of(layout.spawners, [&](Tile s) { return distSq(t, s) < spawnerGapSq; });
    };

    std::vector<Tile> candidates;
    for (int y = 0; y < grid.height(); ++y) {
        for (int x = 0; x < grid.width(); ++x) {
            const Tile t{x, y};
            if (grid.floor(x, y) && nextToWall(grid, t) && allowed(t)) candidates.push_back(t);
        }
    }
    std::ranges::shuffle(candidates, rng);

    std::vector<Tile> torches;
    for (const Tile& c : candidates) {
        const bool crowded = std::ranges::any_of(torches, [&](Tile t) { return distSq(t, c) < spacingSq; });
        if (!crowded) torches.push_back(c);
    }
    for (const Tile& t : torches) {
        grid.set(t, shared::tiles::TORCH);
    }
}

} // namespace

MatchLayout planMatchLayout(std::vector<uint16_t>& tiles, int width, int height,
                            const shared::bsp::Layout& layout, const MatchSettings& settings, std::mt19937& rng) {
    Grid grid{tiles, width, height};

    MatchLayout result;
    result.base = pickBaseTile(grid, layout);
    grid.carveDisk(result.base, settings.baseClearingRadius);

    const std::vector<int> dist = grid.walkingDistances(result.base);
    const int farthest = std::max(1, *std::ranges::max_element(dist));
    const int minDistance = static_cast<int>(settings.minSpawnerDistanceFromBase * static_cast<float>(farthest));
    auto distanceOf = [&](Tile t) { return grid.inside(t.x, t.y) ? dist[grid.index(t.x, t.y)] : UNREACHABLE; };

    std::vector<Candidate> borderCaves;
    std::vector<Candidate> anyCaves;
    for (const auto& leaf : layout.leaves) {
        if (!leaf.hasCave) continue;
        const Tile t = toTile(leaf.centerTile);
        const int d = distanceOf(t);
        if (d == UNREACHABLE) continue;
        anyCaves.push_back({t, d});
        if (leaf.touchesBorder && d >= minDistance) borderCaves.push_back({t, d});
    }
    pickSpread(std::move(borderCaves), result.spawners, settings, result.base);
    pickSpread(std::move(anyCaves), result.spawners, settings, result.base);

    if (static_cast<int>(result.spawners.size()) < settings.spawnerCount) {
        std::vector<Candidate> floorTiles;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                if (const int d = dist[grid.index(x, y)]; d != UNREACHABLE) floorTiles.push_back({{x, y}, d});
            }
        }
        pickSpread(std::move(floorTiles), result.spawners, settings, result.base);
    }

    if (static_cast<int>(result.spawners.size()) < settings.spawnerCount) {
        std::cerr << "Only " << result.spawners.size() << " of " << settings.spawnerCount
                  << " zombie spawners fit on this map" << std::endl;
    }

    for (const Tile& t : result.spawners) {
        grid.carveDisk(t, settings.spawnerClearingRadius);
    }
    placeTorches(grid, result, settings, rng);
    return result;
}

}
