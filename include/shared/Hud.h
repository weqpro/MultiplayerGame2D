#ifndef SHARED_HUD_H
#define SHARED_HUD_H
#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

#include "shared/Renderer.h"   // brings in Entity, EntityRegistry, EntityId, EntityKind

namespace shared::hud {
namespace detail {

constexpr int MARGIN = 10;

// Local player's bar (top middle)
constexpr float SELF_BAR_W = 320.0f;
constexpr float SELF_BAR_H = 22.0f;
constexpr int SELF_FONT = 16;

// Other players (top right, below the Leave button)
constexpr float LIST_BAR_W = 120.0f;
constexpr float LIST_BAR_H = 10.0f;
constexpr float LIST_ROW_H = 22.0f;
constexpr int LIST_FONT = 14;
constexpr std::size_t LIST_MAX_ROWS = 12;

// Leave button (top right corner)
constexpr float LEAVE_W = 110.0f;
constexpr float LEAVE_H = 30.0f;
constexpr int LEAVE_FONT = 18;

inline Color healthColor(float ratio) {
    if (ratio > 0.6f) return Color{0, 228, 48, 255};
    if (ratio > 0.3f) return Color{253, 249, 0, 255};
    return Color{230, 41, 55, 255};
}

// Text with a 1px drop shadow so it stays readable on top of the map.
inline void shadowText(const char* text, int x, int y, int size, Color color) {
    DrawText(text, x + 1, y + 1, size, Color{0, 0, 0, 200});
    DrawText(text, x, y, size, color);
}

inline void bar(Rectangle r, float health, float maxHealth) {
    const float ratio = std::clamp(health / maxHealth, 0.0f, 1.0f);
    DrawRectangleRec(r, Color{40, 40, 40, 200});
    DrawRectangleRec(Rectangle{r.x, r.y, r.width * ratio, r.height}, healthColor(ratio));
    DrawRectangleLinesEx(r, 1.0f, Color{0, 0, 0, 150});
}

// Draws the button; returns true on the frame it is clicked.
inline bool leaveButton(float screenW) {
    const Rectangle r = {screenW - static_cast<float>(MARGIN) - LEAVE_W,
                         static_cast<float>(MARGIN), LEAVE_W, LEAVE_H};
    const bool hover = CheckCollisionPointRec(GetMousePosition(), r);
    const bool down = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);

    Color bg = Color{150, 40, 40, 230};
    if (down) bg = Color{120, 30, 30, 255};
    else if (hover) bg = Color{200, 50, 50, 255};

    DrawRectangleRec(r, bg);
    DrawRectangleLinesEx(r, 1.5f, RAYWHITE);

    const char* label = "Leave";
    DrawText(label,
             static_cast<int>(r.x + (r.width - static_cast<float>(MeasureText(label, LEAVE_FONT))) / 2.0f),
             static_cast<int>(r.y + (r.height - LEAVE_FONT) / 2.0f),
             LEAVE_FONT, RAYWHITE);

    SetMouseCursor(hover ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
    return hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

} // namespace detail

// Draws the HUD in screen space (call after EndMode2D()).
// Returns true if the Leave button was clicked this frame.
inline bool draw(const EntityRegistry& entities, EntityId localPawn, float maxHealth) {
    using namespace detail;
    const float w = static_cast<float>(GetScreenWidth());

    // --- Local player's health bar, top middle -------------------------------
    if (const Entity* local = entities.find(localPawn)) {
        const Rectangle r = {(w - SELF_BAR_W) / 2.0f, static_cast<float>(MARGIN), SELF_BAR_W, SELF_BAR_H};
        const float hp = std::max(0.0f, local->body().health);
        bar(r, hp, maxHealth);

        const char* text = TextFormat("%d / %d", static_cast<int>(std::ceil(hp)), static_cast<int>(maxHealth));
        shadowText(text,
                   static_cast<int>(r.x + (r.width - static_cast<float>(MeasureText(text, SELF_FONT))) / 2.0f),
                   static_cast<int>(r.y + (r.height - SELF_FONT) / 2.0f),
                   SELF_FONT, RAYWHITE);
    }

    // --- Other players' health bars, top right (below the Leave button) ------
    float y = static_cast<float>(MARGIN) + LEAVE_H + 10.0f;
    const float barX = w - static_cast<float>(MARGIN) - LIST_BAR_W;
    std::size_t shown = 0;
    int hidden = 0;

    for (const Entity& e : entities.all()) {
        if (e.kind() != EntityKind::PLAYER || e.id() == localPawn) continue;
        if (shown >= LIST_MAX_ROWS) { ++hidden; continue; }

        bar(Rectangle{barX, y + (LIST_ROW_H - LIST_BAR_H) / 2.0f, LIST_BAR_W, LIST_BAR_H},
            e.body().health, maxHealth);

        std::string name{e.label()};
        if (name.empty()) name = "player";
        const int nameW = MeasureText(name.c_str(), LIST_FONT);
        shadowText(name.c_str(), static_cast<int>(barX) - 8 - nameW,
                   static_cast<int>(y + (LIST_ROW_H - LIST_FONT) / 2.0f), LIST_FONT, RAYWHITE);

        y += LIST_ROW_H;
        ++shown;
    }
    if (hidden > 0) {
        const char* more = TextFormat("+%d more", hidden);
        shadowText(more, static_cast<int>(w) - MARGIN - MeasureText(more, LIST_FONT),
                   static_cast<int>(y), LIST_FONT, LIGHTGRAY);
    }

    // --- Leave button (drawn last so it sits on top) -------------------------
    return leaveButton(w);
}

} // namespace shared::hud

#endif
