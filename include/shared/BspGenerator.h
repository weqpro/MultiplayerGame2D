#ifndef SHARED_BSP_GENERATOR_H
#define SHARED_BSP_GENERATOR_H

#include <array>
#include <cstdint>
#include <memory>
#include <random>
#include <utility>
#include <vector>

#include "shared/Bst.h"

namespace shared::bsp {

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

} // namespace shared::bsp

#endif
