#ifndef SHARED_HUD_H
#define SHARED_HUD_H
#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "shared/Protocol.h"
#include "shared/entities/Entity.h"
#include "shared/entities/EntityRegistry.h"
#include "shared/entities/Player.h"
#include "shared/entities/PlayerBase.h"

namespace shared {
namespace detail {

constexpr int MARGIN = 10;

constexpr float SELF_BAR_W = 320.0f;
constexpr float SELF_BAR_H = 22.0f;
constexpr int SELF_FONT = 16;

constexpr float LIST_BAR_W = 120.0f;
constexpr float LIST_BAR_H = 10.0f;
constexpr float LIST_ROW_H = 22.0f;
constexpr int LIST_FONT = 14;
constexpr std::size_t LIST_MAX_ROWS = 12;
constexpr float LIST_NAME_GAP = 8.0f;

constexpr float BASE_BAR_W = 520.0f;
constexpr float BASE_BAR_H = 24.0f;
constexpr float BASE_BOTTOM_GAP = 20.0f;
constexpr int WAVE_FONT = 20;
constexpr float WAVE_GAP = 6.0f;

constexpr int NET_FONT = 18;

constexpr float PLAY_W = 260.0f;
constexpr float PLAY_H = 48.0f;
constexpr int PLAY_FONT = 26;
constexpr int WAITING_FONT = 24;

constexpr int SPECTATE_FONT = 24;
constexpr float SPECTATE_BOX = 56.0f;
constexpr int SPECTATE_ARROW_FONT = 32;

constexpr float LEAVE_W = 110.0f;
constexpr float LEAVE_H = 30.0f;
constexpr int LEAVE_FONT = 18;

inline Color healthColor(float ratio) {
    if (ratio > 0.6f) return Color{0, 228, 48, 255};
    if (ratio > 0.3f) return Color{253, 249, 0, 255};
    return Color{230, 41, 55, 255};
}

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

inline void barWithNumbers(Rectangle r, float health, float maxHealth, int font) {
    const float hp = std::max(0.0f, health);
    bar(r, hp, maxHealth);
    const char* text = TextFormat("%d / %d", static_cast<int>(std::ceil(hp)), static_cast<int>(maxHealth));
    shadowText(text,
               static_cast<int>(r.x + (r.width - static_cast<float>(MeasureText(text, font))) / 2.0f),
               static_cast<int>(r.y + (r.height - static_cast<float>(font)) / 2.0f),
               font, RAYWHITE);
}

inline bool button(Rectangle r, const char* label, int font, Color base, Color hover, Color down) {
    const bool isHover = CheckCollisionPointRec(GetMousePosition(), r);
    const bool isDown = isHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);

    Color bg = base;
    if (isDown) bg = down;
    else if (isHover) bg = hover;

    DrawRectangleRec(r, bg);
    DrawRectangleLinesEx(r, 1.5f, RAYWHITE);
    DrawText(label,
             static_cast<int>(r.x + (r.width - static_cast<float>(MeasureText(label, font))) / 2.0f),
             static_cast<int>(r.y + (r.height - static_cast<float>(font)) / 2.0f),
             font, RAYWHITE);

    if (isHover) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    return isHover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

inline bool leaveButton(float screenW) {
    const Rectangle r = {screenW - static_cast<float>(MARGIN) - LEAVE_W,
                         static_cast<float>(MARGIN), LEAVE_W, LEAVE_H};
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    return button(r, "Leave", LEAVE_FONT,
                  Color{150, 40, 40, 230}, Color{200, 50, 50, 255}, Color{120, 30, 30, 255});
}

inline void drawSelf(const Entity& local) {
    const Rectangle r = {static_cast<float>(MARGIN), static_cast<float>(MARGIN), SELF_BAR_W, SELF_BAR_H};
    barWithNumbers(r, local.body().health, local.maxHealth(), SELF_FONT);
}

inline void drawOtherPlayers(const EntityRegistry& entities, EntityId localPawn, float top) {
    std::vector<const Player*> shown;
    for (const Player& player : entities.all<Player>()) {
        if (player.id() != localPawn) shown.push_back(&player);
    }
    std::ranges::sort(shown, {}, &Player::id);
    const int hidden = static_cast<int>(shown.size()) - static_cast<int>(std::min(shown.size(), LIST_MAX_ROWS));
    shown.resize(shown.size() - static_cast<std::size_t>(hidden));

    auto nameOf = [](const Player& p) { return p.username().empty() ? std::string{"player"} : p.username(); };
    int nameWidth = 0;
    for (const Player* p : shown) {
        nameWidth = std::max(nameWidth, MeasureText(nameOf(*p).c_str(), LIST_FONT));
    }

    const float barX = static_cast<float>(MARGIN + nameWidth) + LIST_NAME_GAP;
    float y = top;
    for (const Player* p : shown) {
        shadowText(nameOf(*p).c_str(), MARGIN, static_cast<int>(y + (LIST_ROW_H - LIST_FONT) / 2.0f),
                   LIST_FONT, RAYWHITE);
        bar(Rectangle{barX, y + (LIST_ROW_H - LIST_BAR_H) / 2.0f, LIST_BAR_W, LIST_BAR_H},
            p->body().health, p->maxHealth());
        y += LIST_ROW_H;
    }
    if (hidden > 0) {
        shadowText(TextFormat("+%d more", hidden), MARGIN, static_cast<int>(y), LIST_FONT, LIGHTGRAY);
    }
}

inline void drawBase(const EntityRegistry& entities, const MatchStatusMessage& status) {
    if (status.phase == MatchPhase::WAITING) return;
    auto bases = entities.all<PlayerBase>();
    if (bases.begin() == bases.end()) return;
    const PlayerBase& base = *bases.begin();

    const float w = static_cast<float>(GetScreenWidth());
    const float h = static_cast<float>(GetScreenHeight());
    const Rectangle r = {(w - BASE_BAR_W) / 2.0f, h - BASE_BOTTOM_GAP - BASE_BAR_H, BASE_BAR_W, BASE_BAR_H};
    barWithNumbers(r, base.body().health, base.maxHealth(), SELF_FONT);

    const int textY = static_cast<int>(r.y - WAVE_GAP) - WAVE_FONT;
    const char* wave = status.wave > 0 ? TextFormat("Wave %d", status.wave) : "Get ready";
    shadowText(wave, static_cast<int>(r.x), textY, WAVE_FONT, RAYWHITE);

    if (status.nextWaveIn > 0.0f) {
        const char* next = TextFormat("Next wave in %d s", static_cast<int>(std::ceil(status.nextWaveIn)));
        shadowText(next, static_cast<int>((w - static_cast<float>(MeasureText(next, WAVE_FONT))) / 2.0f), textY,
                   WAVE_FONT, RAYWHITE);
    }
}

inline void drawNetStats(float screenW, int pingMs) {
    int y = MARGIN + static_cast<int>(LEAVE_H) + 8;
    auto rightAligned = [&](const char* text, Color color) {
        shadowText(text, static_cast<int>(screenW) - MARGIN - MeasureText(text, NET_FONT), y, NET_FONT, color);
        y += NET_FONT + 4;
    };
    rightAligned(TextFormat("%d FPS", GetFPS()), LIME);
    if (pingMs >= 0) {
        rightAligned(TextFormat("Ping: %d ms", pingMs), RAYWHITE);
    }
}

} // namespace detail

inline bool draw(const EntityRegistry& entities, EntityId localPawn, const MatchStatusMessage& status, int pingMs) {
    using namespace detail;
    const float w = static_cast<float>(GetScreenWidth());

    float listTop = static_cast<float>(MARGIN);
    if (const Entity* local = entities.find(localPawn)) {
        drawSelf(*local);
        listTop += SELF_BAR_H + 10.0f;
    }
    drawOtherPlayers(entities, localPawn, listTop);
    drawBase(entities, status);
    drawNetStats(w, pingMs);
    return leaveButton(w);
}

inline bool drawPlayButton() {
    using namespace detail;
    const float w = static_cast<float>(GetScreenWidth());
    const float h = static_cast<float>(GetScreenHeight());
    const Rectangle r = {(w - PLAY_W) / 2.0f, h - BASE_BOTTOM_GAP - PLAY_H, PLAY_W, PLAY_H};
    return button(r, "Play", PLAY_FONT, Color{30, 140, 60, 230}, Color{40, 180, 80, 255}, Color{20, 110, 45, 255});
}

inline void drawWaitingForHost() {
    using namespace detail;
    const float w = static_cast<float>(GetScreenWidth());
    const float h = static_cast<float>(GetScreenHeight());
    const char* text = "Waiting for host to start the game";
    const float y = h - BASE_BOTTOM_GAP - (PLAY_H + static_cast<float>(WAITING_FONT)) / 2.0f;
    shadowText(text, static_cast<int>((w - static_cast<float>(MeasureText(text, WAITING_FONT))) / 2.0f),
               static_cast<int>(y), WAITING_FONT, RAYWHITE);
}

inline int drawSpectating(std::string_view name, bool waitingToJoin) {
    using namespace detail;
    const float w = static_cast<float>(GetScreenWidth());
    const float h = static_cast<float>(GetScreenHeight());

    const std::string text = (waitingToJoin ? "You will join after this wave, spectating " : "You are dead, spectating ")
                           + std::string{name};
    shadowText(text.c_str(), static_cast<int>((w - static_cast<float>(MeasureText(text.c_str(), SPECTATE_FONT))) / 2.0f),
               MARGIN + 4, SPECTATE_FONT, RED);

    const float y = (h - SPECTATE_BOX) / 2.0f;
    const Color base{40, 40, 55, 200};
    const Color hover{70, 70, 95, 230};
    const Color down{30, 30, 40, 255};
    const bool previous = button({static_cast<float>(MARGIN), y, SPECTATE_BOX, SPECTATE_BOX}, "<",
                                 SPECTATE_ARROW_FONT, base, hover, down);
    const bool next = button({w - static_cast<float>(MARGIN) - SPECTATE_BOX, y, SPECTATE_BOX, SPECTATE_BOX}, ">",
                             SPECTATE_ARROW_FONT, base, hover, down);
    return static_cast<int>(next) - static_cast<int>(previous);
}

} // namespace shared

#endif
