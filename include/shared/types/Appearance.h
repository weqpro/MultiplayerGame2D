#ifndef SHARED_TYPES_APPEARANCE_H
#define SHARED_TYPES_APPEARANCE_H

#include <raylib.h>
#include <tuple>
#include "shared/SpriteLibrary.h"

namespace shared {

struct Appearance {
    Color color{BLACK};
    Vector2 size{12.0f, 12.0f};
    SpriteKind sprite = SpriteKind::NONE;

    static constexpr auto fields(auto& self) { return std::tie(self.color, self.size, self.sprite); }
};

}

#endif
