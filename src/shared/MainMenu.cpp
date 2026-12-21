#include "shared/MainMenu.h"

#include <raylib.h>

#include <string>

namespace shared {

void MainMenu::setStatus(std::string text, bool isError) {
    status_ = std::move(text);
    statusError_ = isError;
}

MainMenu::Result MainMenu::frame() {
    ClearBackground(Color{20, 20, 30, 255});

    std::string typed;
    int ch;
    while ((ch = GetCharPressed()) > 0) {
        if (ch >= 32 && ch <= 125) typed.push_back(static_cast<char>(ch));
    }
    bool backspace = IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE);
    if (busy_) { typed.clear(); backspace = false; }

    if (askAddress_ && !busy_ && IsKeyPressed(KEY_TAB)) {
        const bool toAddress = name_.active;
        name_.active = !toAddress;
        address_.active = toAddress;
    }

    const float rows = askAddress_ ? 2.0f : 1.0f;
    const float contentH = 85.0f + rows * (BTN_H + GAP) + 10.0f + (BTN_H + GAP) + BTN_H + 35.0f;
    const float x = (static_cast<float>(GetScreenWidth()) - BTN_W) / 2.0f;
    float y = std::max(10.0f, (static_cast<float>(GetScreenHeight()) - contentH) / 2.0f);

    const char* title = "MY GAME";
    DrawText(title, (GetScreenWidth() - MeasureText(title, 60)) / 2, static_cast<int>(y), 60, RAYWHITE);
    y += 85.0f;

    cursor_ = MOUSE_CURSOR_DEFAULT;

    field({x, y, BTN_W, BTN_H}, name_, typed, backspace);
    y += BTN_H + GAP;
    if (askAddress_) {
        field({x, y, BTN_W, BTN_H}, address_, typed, backspace);
        y += BTN_H + GAP;
    }
    y += 10.0f;

    Result result = Result::None;
    const bool canStart = !busy_ && !name_.text.empty() && (!askAddress_ || !address_.text.empty());
    if (button({x, y, BTN_W, BTN_H}, actionLabel_.c_str(), canStart) ||
        (canStart && IsKeyPressed(KEY_ENTER))) {
        result = Result::Start;
    }
    y += BTN_H + GAP;
    if (button({x, y, BTN_W, BTN_H}, "Quit")) {
        result = Result::Quit;
    }
    y += BTN_H + 15.0f;

    if (!status_.empty()) {
        DrawText(status_.c_str(), (GetScreenWidth() - MeasureText(status_.c_str(), 20)) / 2,
                    static_cast<int>(y), 20, statusError_ ? Color{230, 80, 80, 255} : GRAY);
    }

    SetMouseCursor(cursor_);
    return result;
}

bool MainMenu::button(Rectangle r, const char* label, bool enabled) {
    const bool hover = enabled && CheckCollisionPointRec(GetMousePosition(), r);
    const bool down = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);

    Color bg = Color{50, 50, 70, 255};
    if (!enabled) bg = Color{35, 35, 45, 255};
    else if (down) bg = DARKBLUE;
    else if (hover) bg = BLUE;
    const Color fg = enabled ? RAYWHITE : GRAY;

    DrawRectangleRec(r, bg);
    DrawRectangleLinesEx(r, 2, fg);
    DrawText(label,
                static_cast<int>(r.x + (r.width - static_cast<float>(MeasureText(label, FONT))) / 2.0f),
                static_cast<int>(r.y + (r.height - FONT) / 2.0f),
                FONT, fg);

    if (hover) cursor_ = MOUSE_CURSOR_POINTING_HAND;
    return hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

void MainMenu::field(Rectangle r, Field& f, const std::string& typed, bool backspace) {
    const bool hover = CheckCollisionPointRec(GetMousePosition(), r);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) f.active = hover;

    if (f.active) {
        for (const char c : typed) {
            if (f.text.size() < f.maxLen) f.text.push_back(c);
        }
        if (backspace && !f.text.empty()) f.text.pop_back();
    }

    DrawRectangleRec(r, Color{30, 30, 45, 255});
    DrawRectangleLinesEx(r, 2, f.active ? SKYBLUE : GRAY);

    const int tx = static_cast<int>(r.x) + 12;
    const int ty = static_cast<int>(r.y + (r.height - FONT) / 2.0f);

    if (f.text.empty() && !f.active) {
        DrawText(f.placeholder, tx, ty, FONT, GRAY);
    } else {
        std::string shown = f.text;
        const int maxW = static_cast<int>(r.width) - 24;
        while (shown.size() > 1 && MeasureText(shown.c_str(), FONT) > maxW) shown.erase(0, 1);

        DrawText(shown.c_str(), tx, ty, FONT, RAYWHITE);
        if (f.active && static_cast<int>(GetTime() * 2.0) % 2 == 0) {
            DrawRectangle(tx + MeasureText(shown.c_str(), FONT) + 2, ty, 2, FONT, RAYWHITE);
        }
    }

    if (hover) cursor_ = MOUSE_CURSOR_IBEAM;
}

} // namespace shared

