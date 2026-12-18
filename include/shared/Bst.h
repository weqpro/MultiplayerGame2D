#ifndef SHARED_MAP_BST_H
#define SHARED_MAP_BST_H

#include <memory>
#include <raylib.h>
#include <vector>
#include <random>
#include <array>

namespace shared {

struct BstConfig {
    float minSize = 8.0;
    int maxDepth = 5;
    Vector2 skewRange {0.15, 0.85};
    float earlyStopChance = 0.2f;
    float emptyLeafChance = 0.15;
    float margin = 2;
    float minR = 0.32;
    float maxR = 0.48;
    float fillChance = 0.55;
};

class Node {
public:
    float x = 0;
    float y = 0;
    float h = 0;
    float w = 0;
    std::unique_ptr<Node> left;
    std::unique_ptr<Node> right;
    bool hasCave = false;

    Node(float x, float y, float h, float w, BstConfig& conf, std::mt19937& gen, int depth) : x{x}, y{y}, h{h}, w{w}, conf_{conf}, gen_{gen}, depth_{depth}{}
    bool isLeaf();
    void split();
    std::vector<Node*> getLeaves();
private:
    BstConfig& conf_;
    std::mt19937& gen_;
    std::uniform_real_distribution<float> realDist_{0, 1};
    std::bernoulli_distribution boolDist_;
    int depth_ = 0;
};

class Ellipse {
public:
    Vector2 center {};
    Vector2 radius {};

    Ellipse(float x, float y, float rx, float ry) : center{x, y}, radius{rx, ry} {}

    bool contains(float x, float y) {
        if (radius.x <= 0 or radius.y <= 0) {
            return false;
        }
        auto dx = (x - center.x) / radius.x;
        auto dy = (y - center.y) / radius.y;
        return (dx * dx + dy * dy) <= 1.0;
    }
};

class BstMap {
public:
    BstMap(float x, float y, int width, int height, BstConfig conf = {}) : 
        gen_(rd_()), width_{width}, height_{height}, conf_{conf}, root_(x, y, height, width, conf_, gen_, 0), radiusDist_{conf.minR, conf.maxR} {}
    void generateMap();
    std::vector<Ellipse> buildCave(Node& leaf);
    void connectCaves();
    static std::vector<std::pair<int, int>> buildMst(const std::vector<Vector2>& centers);
    std::vector<uint16_t> getGrid() { return grid_; }
    std::vector<Vector2>& getCenters() { return centers_;}
private:
    std::random_device rd_;
    std::mt19937 gen_;
    int width_;
    int height_;
    BstConfig conf_;
    Node root_;
    std::vector<Node*> leaves_;
    std::uniform_real_distribution<float> realDist_{0,1};
    std::uniform_real_distribution<float> radiusDist_;
    std::uniform_real_distribution<float> lobeOffsetDist_{0.4, 0.7};
    std::discrete_distribution<int> lobeDist_{0.3, 0.45, 0.25}; //TODO: remove magic numbers
    std::uniform_int_distribution<int> directionDist_{0, 3};
    std::array<int,3> numElipses_{0, 1, 2};
    std::vector<uint16_t> grid_;
    std::vector<Vector2> centers_;
};

}

#endif
