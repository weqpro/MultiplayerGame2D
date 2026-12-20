#include "shared/Bst.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <utility>

namespace shared::bsp {

namespace {

constexpr float WIGGLE_PROBABILITY = 0.30;
constexpr float BORDER_EPS = 1e-3f;

float distSq(Vector2 a, Vector2 b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

std::pair<int, int> centerTile(Vector2 c, int width, int height) {
    return {
        std::clamp(static_cast<int>(c.x), 1, width - 2),
        std::clamp(static_cast<int>(c.y), 1, height - 2)
    };
}

struct Node {
    float x = 0;
    float y = 0;
    float w = 0;
    float h = 0;
    std::unique_ptr<Node> left;
    std::unique_ptr<Node> right;
    bool hasCave = false;

    bool isLeaf() const { return !left && !right; }
    Vector2 center() const { return {x + w * 0.5f, y + h * 0.5f}; }
};

struct Ellipse {
    Vector2 center{};
    Vector2 radius{};
};

std::vector<std::pair<int, int>> buildMst(const std::vector<Vector2>& centers) {
    const int n = static_cast<int>(centers.size());
    std::vector<std::pair<int, int>> edges;
    if (n < 2) {
        return edges;
    }

    edges.reserve(n - 1);

    std::vector<bool> inMst(n, false);
    std::vector<float> minDistSq(n, std::numeric_limits<float>::max());
    std::vector<int> parent(n, -1);

    minDistSq[0] = 0.0f;

    for (int step = 0; step < n; ++step) {
        int u = -1;
        float bestDist = std::numeric_limits<float>::max();
        for (int i = 0; i < n; ++i) {
            if (!inMst[i] && minDistSq[i] < bestDist) {
                bestDist = minDistSq[i];
                u = i;
            }
        }

        if (u == -1) break;
        inMst[u] = true;

        if (parent[u] != -1) {
            edges.emplace_back(parent[u], u);
        }

        for (int v = 0; v < n; ++v) {
            if (!inMst[v]) {
                const float d = distSq(centers[u], centers[v]);
                if (d < minDistSq[v]) {
                    minDistSq[v] = d;
                    parent[v] = u;
                }
            }
        }
    }

    return edges;
}

class Generator {
public:
    Generator(int width, int height, const BstConfig& conf, uint32_t seed)
        : width_{width}, height_{height}, conf_{conf}, gen_{seed},
          radiusDist_{conf.minR, conf.maxR},
          root_{.x = 0, .y = 0, .w = static_cast<float>(width), .h = static_cast<float>(height)} {}

    Result run() {
        split(root_, 0);
        collectLeaves(root_);
        carveCaves();
        connectCaves();
        smoothCaves(5);
        repairConnectivity(10);
        return {std::move(grid_), buildLayout()};
    }

private:
    void split(Node& node, int depth);
    void collectLeaves(Node& node);
    void carveCaves();
    std::vector<Ellipse> buildCave(const Node& leaf);
    void connectCaves();
    void smoothCaves(int steps);
    void repairConnectivity(int minPocketSize);
    Layout buildLayout() const;
    void carveDisk(int cx, int cy, int r);
    int width_;
    int height_;
    BstConfig conf_;
    std::mt19937 gen_;
    std::uniform_real_distribution<float> realDist_{0, 1};
    std::bernoulli_distribution boolDist_;
    std::uniform_real_distribution<float> radiusDist_;
    std::uniform_real_distribution<float> lobeOffsetDist_{0.4, 0.7};
    std::discrete_distribution<int> lobeDist_{0.3, 0.45, 0.25}; //TODO: remove magic numbers
    std::uniform_int_distribution<int> directionDist_{0, 3};
    std::array<int, 3> numEllipses_{ 1, 2, 3};

    Node root_;
    std::vector<Node*> leaves_;
    std::vector<Vector2> centers_;
    std::vector<uint16_t> grid_;
};

void Generator::carveDisk(int cx, int cy, int r) {
    for (int dy = -r; dy <= r; ++dy) {
        for (int dx = -r; dx <= r; ++dx) {
            if (dx * dx + dy * dy <= r * r + 1) { // +1 makes r=1 a 3x3 with rounded corners
                const int nx = std::clamp(cx + dx, 1, width_ - 2);
                const int ny = std::clamp(cy + dy, 1, height_ - 2);
                grid_[ny * width_ + nx] = FLOOR;
            }
        }
    }
}

void Generator::smoothCaves(int steps) {
    if (width_ < 3 || height_ < 3 || steps <= 0) {
        return;
    }
    std::vector<uint16_t> next(grid_.size(), 0);

    for (int s = 0; s < steps; ++s) {
        for (int y = 1; y < height_ - 1; ++y) {
            const uint16_t* up  = &grid_[(y - 1) * width_];
            const uint16_t* mid = &grid_[y * width_];
            const uint16_t* dn  = &grid_[(y + 1) * width_];
            uint16_t* out       = &next[y * width_];

            for (int x = 1; x < width_ - 1; ++x) {
                const uint16_t floorSum =
                    up[x - 1]  + up[x]  + up[x + 1] +
                    mid[x - 1] + mid[x] + mid[x + 1] +
                    dn[x - 1]  + dn[x]  + dn[x + 1];

                out[x] = static_cast<uint16_t>(floorSum >= 5);
            }
        }
        std::swap(grid_, next);
    }
}
void Generator::repairConnectivity(int minPocketSize) {
    if (width_ < 3 || height_ < 3) {
        return;
    }

    const int total = width_ * height_;
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};

    std::vector<int> regionId(total);
    std::vector<int> parent(total);
    std::vector<int> queue;
    queue.reserve(total);

    while (true) {
        std::fill(regionId.begin(), regionId.end(), -1);
        std::vector<std::vector<int>> regions;

        for (int y = 1; y < height_ - 1; ++y) {
            for (int x = 1; x < width_ - 1; ++x) {
                const int start = y * width_ + x;
                if (grid_[start] == 0 || regionId[start] != -1) {
                    continue;
                }

                const int id = static_cast<int>(regions.size());
                regions.emplace_back();
                auto& cells = regions.back();

                queue.clear();
                queue.push_back(start);
                regionId[start] = id;

                for (size_t head = 0; head < queue.size(); ++head) {
                    const int cur = queue[head];
                    cells.push_back(cur);

                    const int cx = cur % width_;
                    const int cy = cur / width_;

                    for (int d = 0; d < 4; ++d) {
                        const int nx = cx + dx[d];
                        const int ny = cy + dy[d];
                        if (nx <= 0 || nx >= width_ - 1 || ny <= 0 || ny >= height_ - 1) {
                            continue;
                        }
                        const int next = ny * width_ + nx;
                        if (grid_[next] != 0 && regionId[next] == -1) {
                            regionId[next] = id;
                            queue.push_back(next);
                        }
                    }
                }
            }
        }

        int mainRegion = -1;
        size_t maxSize = 0;
        int validRegionCount = 0;

        for (int id = 0; id < static_cast<int>(regions.size()); ++id) {
            if (static_cast<int>(regions[id].size()) < minPocketSize) {
                for (int idx : regions[id]) {
                    grid_[idx] = 0;
                    regionId[idx] = -1;
                }
            } else {
                ++validRegionCount;
                if (regions[id].size() > maxSize) {
                    maxSize = regions[id].size();
                    mainRegion = id;
                }
            }
        }

        if (validRegionCount <= 1) {
            break;
        }

        std::fill(parent.begin(), parent.end(), -1);
        queue.clear();

        for (int idx : regions[mainRegion]) {
            parent[idx] = idx;
            queue.push_back(idx);
        }

        int targetIdx = -1;
        for (size_t head = 0; head < queue.size() && targetIdx == -1; ++head) {
            const int cur = queue[head];
            const int cx = cur % width_;
            const int cy = cur / width_;

            for (int d = 0; d < 4; ++d) {
                const int nx = cx + dx[d];
                const int ny = cy + dy[d];
                if (nx <= 0 || nx >= width_ - 1 || ny <= 0 || ny >= height_ - 1) {
                    continue;
                }

                const int next = ny * width_ + nx;
                if (parent[next] != -1) {
                    continue;
                }

                parent[next] = cur;

                if (regionId[next] != -1 && regionId[next] != mainRegion) {
                    targetIdx = next;
                    break;
                }

                queue.push_back(next);
            }
        }

        if (targetIdx == -1) {
        }

        int cur = parent[targetIdx];
        while (cur != -1 && regionId[cur] != mainRegion) {
            carveDisk(cur % width_, cur / width_, 1);
            cur = parent[cur];
        }
    }
}

void Generator::split(Node& node, int depth) {
    if (depth >= conf_.maxDepth) {
        return;
    }
    if (depth > 2 && realDist_(gen_) < conf_.earlyStopChance) {
        return;
    }
    bool splitVertical;
    if (node.w > 1.25 * node.h) {
        splitVertical = true;
    } else if (node.h > 1.25 * node.w) {
        splitVertical = false;
    } else {
        splitVertical = boolDist_(gen_);
    }

    const float length = splitVertical ? node.w : node.h;
    const float low = std::max(conf_.minSize, length * conf_.skewRange.x);
    const float high = std::min(length - conf_.minSize, length * conf_.skewRange.y);

    if (low >= high) {
        return;
    }

    std::uniform_real_distribution<float> dist(low, high);
    const float cut = dist(gen_);

    if (splitVertical) {
        node.left = std::make_unique<Node>(Node{.x = node.x, .y = node.y, .w = cut, .h = node.h});
        node.right = std::make_unique<Node>(Node{.x = node.x + cut, .y = node.y, .w = node.w - cut, .h = node.h});
    } else {
        node.left = std::make_unique<Node>(Node{.x = node.x, .y = node.y, .w = node.w, .h = cut});
        node.right = std::make_unique<Node>(Node{.x = node.x, .y = node.y + cut, .w = node.w, .h = node.h - cut});
    }

    split(*node.left, depth + 1);
    split(*node.right, depth + 1);
}

void Generator::collectLeaves(Node& node) {
    if (node.isLeaf()) {
        leaves_.push_back(&node);
        return;
    }
    collectLeaves(*node.left);
    collectLeaves(*node.right);
}

void Generator::carveCaves() {
    grid_.assign(static_cast<size_t>(width_) * height_, WALL);

    for (auto* leaf : leaves_) {
        if (realDist_(gen_) >= conf_.emptyLeafChance) {
            leaf->hasCave = true;
            centers_.push_back(leaf->center());
        } else {
            continue;
        }

        auto ellipses = buildCave(*leaf);
        if (ellipses.empty()) {
            continue;
        }
        leaf->hasCave = true;
        centers_.push_back(ellipses[0].center);

        const int leafXStart = std::max(0, static_cast<int>(std::ceil(leaf->x + conf_.margin)));
        const int leafXEnd   = std::min(width_, static_cast<int>(std::floor(leaf->x + leaf->w - conf_.margin)));
        const int leafYStart = std::max(0, static_cast<int>(std::ceil(leaf->y + conf_.margin)));
        const int leafYEnd   = std::min(height_, static_cast<int>(std::floor(leaf->y + leaf->h - conf_.margin)));

        for (const auto& e : ellipses) {
            if (e.radius.x <= 0.0f || e.radius.y <= 0.0f) continue;

            const int y0 = std::max(leafYStart, static_cast<int>(std::ceil(e.center.y - e.radius.y)));
            const int y1 = std::min(leafYEnd,   static_cast<int>(std::floor(e.center.y + e.radius.y)) + 1);
            const float invRy = 1.0f / e.radius.y;

            for (int y = y0; y < y1; ++y) {
                const float dy = (static_cast<float>(y) - e.center.y) * invRy;
                const float rem = 1.0f - dy * dy;
                if (rem < 0.0f) continue;

                const float halfW = e.radius.x * std::sqrt(rem);
                const int x0 = std::max(leafXStart, static_cast<int>(std::ceil(e.center.x - halfW)));
                const int x1 = std::min(leafXEnd,   static_cast<int>(std::floor(e.center.x + halfW)) + 1);

                const int rowOffset = y * width_;
                for (int x = x0; x < x1; ++x) {
                    if (realDist_(gen_) < conf_.fillChance) {
                        grid_[rowOffset + x] = FLOOR;
                    }
                }
            }
        }
    }
}

std::vector<Ellipse> Generator::buildCave(const Node& leaf) {
    const float innerWidth = leaf.w - conf_.margin * 2;
    const float innerHeight = leaf.h - conf_.margin * 2;

    if (innerWidth < 3 && innerHeight < 3) {
        return {};
    }

    const float rx = innerWidth * radiusDist_(gen_);
    const float ry = innerHeight * radiusDist_(gen_);

    const float maxShiftX = std::max(0.0f, innerWidth * 0.5f - rx);
    const float maxShiftY = std::max(0.0f, innerHeight * 0.5f - ry);
    std::uniform_real_distribution<float> shiftX(-maxShiftX, maxShiftX);
    std::uniform_real_distribution<float> shiftY(-maxShiftY, maxShiftY);

    const Vector2 mainCenter{leaf.center().x + shiftX(gen_), leaf.center().y + shiftY(gen_)};

    std::vector<Ellipse> ellipses;
    ellipses.push_back({mainCenter, {rx, ry}});
    ellipses.push_back({leaf.center(), {innerWidth * radiusDist_(gen_), innerHeight * radiusDist_(gen_)}});

    const int lobes = numEllipses_[lobeDist_(gen_)];
    for (int i = 0; i < lobes; ++i) {
        const float lobeRx = ellipses[0].radius.x * lobeOffsetDist_(gen_);
        const float lobeRy = ellipses[0].radius.y * lobeOffsetDist_(gen_);

        const float maxOx = std::max(0.0f, innerWidth / 2.0f - lobeRx);
        const float maxOy = std::max(0.0f, innerHeight / 2.0f - lobeRy);
        std::uniform_real_distribution<float> oxDist(-maxOx, maxOx);
        std::uniform_real_distribution<float> oyDist(-maxOy, maxOy);
        const float ox = oxDist(gen_);
        const float oy = oyDist(gen_);

        ellipses.push_back({{ellipses[0].center.x + ox, ellipses[0].center.y + oy}, {lobeRx, lobeRy}});
    }
    return ellipses;
}

void Generator::connectCaves() {
    if (width_ < 3 || height_ < 3) {
        return;
    }

    auto edges = buildMst(centers_);

    auto hasEdge = [&](int a, int b) {
        for (const auto& [u, v] : edges) {
            if ((u == a && v == b) || (u == b && v == a)) return true;
        }
        return false;
    };

    struct Candidate { int a; int b; float dSq; };
    std::vector<Candidate> candidates;

    for (int i = 0; i < static_cast<int>(centers_.size()); ++i) {
        for (int j = i + 1; j < static_cast<int>(centers_.size()); ++j) {
            if (!hasEdge(i, j)) {
                candidates.push_back({i, j, distSq(centers_[i], centers_[j])});
            }
        }
    }

    std::sort(candidates.begin(), candidates.end(),
              [](const Candidate& x, const Candidate& y) { return x.dSq < y.dSq; });

    const int targetLoops = std::max(2, static_cast<int>(centers_.size()) / 2);
    int added = 0;
    for (const auto& c : candidates) {
        if (added >= targetLoops) break;
        if (realDist_(gen_) < 0.65f) {
            edges.emplace_back(c.a, c.b);
            ++added;
        }
    }

    for (const auto& [from, to] : edges) {
        auto pos = centerTile(centers_[from], width_, height_);
        const auto target = centerTile(centers_[to], width_, height_);

        carveDisk(pos.first, pos.second, 1);

        int maxSteps = (width_ + height_) * 4;
        while (pos != target && maxSteps-- > 0) {
            if (realDist_(gen_) < WIGGLE_PROBABILITY) {
                switch (directionDist_(gen_)) {
                    case 0: pos.first++;  break;
                    case 1: pos.first--;  break;
                    case 2: pos.second++; break;
                    case 3: pos.second--; break;
                    default: break;
                }
            } else {
                if (std::abs(pos.first - target.first) > std::abs(pos.second - target.second)) {
                    pos.first += (target.first > pos.first) ? 1 : -1;
                } else {
                    pos.second += (target.second > pos.second) ? 1 : -1;
                }
            }

            pos.first  = std::clamp(pos.first, 1, width_ - 2);
            pos.second = std::clamp(pos.second, 1, height_ - 2);
            carveDisk(pos.first, pos.second, 1);
        }
    }
}

Layout Generator::buildLayout() const {
    Layout layout{.width = width_, .height = height_};
    layout.leaves.reserve(leaves_.size());

    for (const Node* leaf : leaves_) {
        const auto [tx, ty] = centerTile(leaf->center(), width_, height_);
        const bool touchesBorder =
            leaf->x <= root_.x + BORDER_EPS ||
            leaf->y <= root_.y + BORDER_EPS ||
            leaf->x + leaf->w >= root_.x + root_.w - BORDER_EPS ||
            leaf->y + leaf->h >= root_.y + root_.h - BORDER_EPS;

        layout.leaves.push_back({
            .rect = {leaf->x, leaf->y, leaf->w, leaf->h},
            .center = leaf->center(),
            .centerTile = {static_cast<float>(tx), static_cast<float>(ty)},
            .hasCave = leaf->hasCave,
            .touchesBorder = touchesBorder,
        });
    }
    return layout;
}

} // namespace

Result generate(int width, int height, const BstConfig& conf, std::optional<uint32_t> seed) {
    const uint32_t actualSeed = seed.value_or(std::random_device{}());
    if (!seed) {
        std::cout << "BSP map seed: " << actualSeed << std::endl;
    }
    return Generator{width, height, conf, actualSeed}.run();
}

} // namespace shared::bsp
