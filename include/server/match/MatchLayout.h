#ifndef SERVER_MATCH_MATCH_LAYOUT_H
#define SERVER_MATCH_MATCH_LAYOUT_H

#include <cstdint>
#include <vector>

#include "server/match/MatchSettings.h"
#include "server/match/Tile.h"
#include "shared/Bst.h"

namespace server {

struct MatchLayout {
    Tile base;
    std::vector<Tile> spawners;
};

// Also carves floor clearings around the chosen tiles into `grid`.
[[nodiscard]] MatchLayout planMatchLayout(std::vector<uint16_t>& grid, int width, int height,
                                          const shared::bsp::Layout& layout, const MatchSettings& settings);

}

#endif
