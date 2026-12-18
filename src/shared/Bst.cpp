#include "shared/Bst.h"

#include <cstdlib>
#include <random>
#include <ranges>
#include <cmath>

namespace shared {

namespace {

static float distSq(Vector2 a, Vector2 b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return dx * dx + dy * dy;

}

constexpr float WIGGLE_PROBABILITY = 0.20;

}
bool Node::isLeaf() {
    return !left && !right;
}

std::vector<Node*> Node::getLeaves() {
    if (isLeaf()) return {this};
    auto leaves = left->getLeaves();
    std::ranges::copy(right->getLeaves(), std::back_inserter(leaves));
    return leaves;
}

void Node::split() {
    if (depth_ >= conf_.maxDepth) {
        return;
    }
    if (depth_ > 2 && realDist_(gen_) < conf_.earlyStopChance) {
        return;
    }
    bool splitVertical;
    if (w > 1.25 * h) {
        splitVertical = true;
    } else if (h > 1.25 * w) {
        splitVertical = false;
    } else {
        splitVertical = boolDist_(gen_);
    }

    auto length = splitVertical ? w : h; 
    auto low = std::max(conf_.minSize, length * conf_.skewRange.x);
    auto high= std::min(length - conf_.minSize, length * conf_.skewRange.y);

    if (low >= high) {
        return;
    }

    std::uniform_real_distribution<float> dist(low, high);
    auto cut = dist(gen_);

    if (splitVertical) {
        left = std::make_unique<Node>(x, y, h, cut, conf_, gen_,  depth_+1);
        right = std::make_unique<Node>(x + cut, y, h, w - cut, conf_, gen_, depth_+1);
    } else {
        left = std::make_unique<Node>(x, y, cut, w, conf_, gen_, depth_+1);
        right = std::make_unique<Node>(x, y + cut, h - cut, w, conf_, gen_, depth_+1);
    }

    left->split();
    right->split();
}

void BstMap::generateMap() {
    root_.split();
    leaves_ = root_.getLeaves();

    grid_.assign(width_ * height_, 0);

    for (auto* leaf : leaves_) {
        if (realDist_(gen_) >= conf_.emptyLeafChance) {
            leaf->hasCave = true;
            centers_.push_back({leaf->x + leaf->w * 0.5f, leaf->y + leaf->h * 0.5f});
        } else {
            continue;
        }

        auto ellipses = buildCave(*leaf);
        if (ellipses.empty()) {
            continue;
        }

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
                        grid_[rowOffset + x] = 1;
                    }
                }
            }
        }
    }
}

std::vector<Ellipse> BstMap::buildCave(Node& leaf) {
    auto innerWidth = leaf.w - conf_.margin * 2;
    auto innerHeight = leaf.h - conf_.margin * 2;

    if (innerWidth < 3 && innerHeight < 3) {
        //TODO: check if possible and handle
        return {};
    }

    std::vector<Ellipse> ellipses;
    ellipses.emplace_back(leaf.x + leaf.w/2, leaf.y + leaf.h/2, innerWidth * radiusDist_(gen_), innerHeight * radiusDist_(gen_));

    auto numEllipses = numElipses_[lobeDist_(gen_)];
    for (int i = 0; i < numEllipses; ++i) {
        auto lobe_rx = ellipses[0].radius.x * lobeOffsetDist_(gen_);
        auto lobe_ry = ellipses[0].radius.y * lobeOffsetDist_(gen_);

        auto max_ox = std::max(0.0, (innerWidth / 2.0) - lobe_rx);
        auto max_oy = std::max(0.0, (innerHeight / 2.0) - lobe_ry);
        auto random_for_ox = std::uniform_real_distribution<float>(-max_ox, max_ox);
        auto random_for_oy = std::uniform_real_distribution<float>(-max_oy, max_oy);
        auto ox = random_for_ox(gen_);
        auto oy = random_for_oy(gen_);

        ellipses.emplace_back(ellipses[0].center.x + ox, ellipses[0].center.y + oy, lobe_rx, lobe_ry);
    }
    return ellipses;
}

std::vector<std::pair<int, int>> BstMap::buildMst(const std::vector<Vector2>& centers) {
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

void BstMap::connectCaves() {
    if (width_ < 3 || height_ < 3) {
        return;
    }

    auto edges = buildMst(centers_);
    for (const auto& e : edges) {
        std::pair<int, int> pos = {
            std::clamp(static_cast<int>(centers_[e.first].x), 1, width_ - 2),
            std::clamp(static_cast<int>(centers_[e.first].y), 1, height_ - 2)
        };
        std::pair<int, int> target = {
            std::clamp(static_cast<int>(centers_[e.second].x), 1, width_ - 2),
            std::clamp(static_cast<int>(centers_[e.second].y), 1, height_ - 2)
        };

        grid_[pos.second * width_ + pos.first] = 1;

        int maxSteps = (width_ + height_) * 4;
        while ((pos.first != target.first || pos.second != target.second) && maxSteps-- > 0) {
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
            grid_[pos.second * width_ + pos.first] = 1;
        }
    }
}

}

