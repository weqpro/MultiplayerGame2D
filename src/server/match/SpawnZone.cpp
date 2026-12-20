#include "server/match/SpawnZone.h"

#include <algorithm>
#include <cmath>
#include <deque>

#include "shared/entities/Agent.h"

namespace server {
namespace {

constexpr float TILE = static_cast<float>(shared::Renderer::TILE);
constexpr float AGENT_MARGIN = 2.0f;

struct Box {
    Vector2 min;
    Vector2 max;

    bool overlaps(const Box& o) const {
        return min.x < o.max.x && max.x > o.min.x && min.y < o.max.y && max.y > o.min.y;
    }
};

Box boxAround(Vector2 pos, Vector2 size, float margin = 0.0f) {
    return {{pos.x - size.x / 2 - margin, pos.y - size.y / 2 - margin},
            {pos.x + size.x / 2 + margin, pos.y + size.y / 2 + margin}};
}

bool fitsBetweenWalls(const shared::WorldMap& map, const Box& box) {
    const int x0 = static_cast<int>(std::floor(box.min.x / TILE));
    const int x1 = static_cast<int>(std::floor((box.max.x - 1e-3f) / TILE));
    const int y0 = static_cast<int>(std::floor(box.min.y / TILE));
    const int y1 = static_cast<int>(std::floor((box.max.y - 1e-3f) / TILE));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (map.solid(x, y)) return false;
        }
    }
    return true;
}

bool clearOfAgents(const shared::EntityRegistry& entities, const Box& box) {
    for (const shared::Agent& agent : entities.all<shared::Agent>()) {
        if (box.overlaps(boxAround(agent.body().pos, agent.appearance().size, AGENT_MARGIN))) return false;
    }
    return true;
}

bool farFromKinds(const shared::EntityRegistry& entities, Vector2 pos, const SpawnZone::Rules& rules) {
    if (rules.keepAwayFrom.empty() || rules.keepAwayDistance <= 0.0f) return true;
    const float minDist = rules.keepAwayDistance * TILE;
    for (const shared::Entity& e : entities.all()) {
        if (!std::ranges::contains(rules.keepAwayFrom, e.kind())) continue;
        const float dx = e.body().pos.x - pos.x;
        const float dy = e.body().pos.y - pos.y;
        if (dx * dx + dy * dy < minDist * minDist) return false;
    }
    return true;
}

} // namespace

SpawnZone::SpawnZone(const shared::WorldMap& map, Tile center, int radius, std::mt19937& rng)
    : center_{center}, radius_{radius} {
    if (map.solid(center.x, center.y)) return;

    const int w = static_cast<int>(map.width());
    const int h = static_cast<int>(map.height());
    std::vector<int> steps(static_cast<size_t>(w) * h, -1);
    std::deque<Tile> open{center};
    steps[center.y * w + center.x] = 0;

    constexpr int DX[] = {1, -1, 0, 0};
    constexpr int DY[] = {0, 0, 1, -1};
    while (!open.empty()) {
        const Tile cur = open.front();
        open.pop_front();
        candidates_.push_back(cur);
        const int curSteps = steps[cur.y * w + cur.x];
        if (curSteps == radius) continue;
        for (int d = 0; d < 4; ++d) {
            const int nx = cur.x + DX[d];
            const int ny = cur.y + DY[d];
            if (map.solid(nx, ny) || steps[ny * w + nx] != -1) continue;
            steps[ny * w + nx] = curSteps + 1;
            open.push_back({nx, ny});
        }
    }
    std::ranges::shuffle(candidates_, rng);
}

std::optional<Vector2> SpawnZone::findFreeSpot(const shared::EntityRegistry& entities,
                                               const shared::WorldMap& map, const Rules& rules) {
    const std::size_t n = candidates_.size();
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t idx = (cursor_ + i) % n;
        const Vector2 pos = tileCenter(candidates_[idx]);
        const Box box = boxAround(pos, rules.size);
        if (fitsBetweenWalls(map, box) && clearOfAgents(entities, box) && farFromKinds(entities, pos, rules)) {
            cursor_ = idx + 1;
            return pos;
        }
    }
    return std::nullopt;
}

int SpawnZone::countNearby(const shared::EntityRegistry& entities, shared::EntityKind kind) const {
    const Vector2 c = tileCenter(center_);
    const float range = (static_cast<float>(radius_) + 1.0f) * TILE;
    int count = 0;
    for (const shared::Entity& e : entities.all()) {
        if (e.kind() != kind) continue;
        const float dx = e.body().pos.x - c.x;
        const float dy = e.body().pos.y - c.y;
        if (dx * dx + dy * dy <= range * range) ++count;
    }
    return count;
}

}
