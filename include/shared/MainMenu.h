#ifndef SHARED_MAIN_MENU_H
#define SHARED_MAIN_MENU_H
#include <raylib.h>

#include <cstddef>
#include <string>
#include <utility>

namespace shared {

class MainMenu {
public:
    enum class Result { None, Start, Quit };

    explicit MainMenu(std::string actionLabel = "Start", bool askAddress = false)
        : actionLabel_(std::move(actionLabel)), askAddress_(askAddress) {}

    [[nodiscard]] const std::string& username() const { return name_.text; }
    [[nodiscard]] const std::string& address() const { return address_.text; }

    void setAddress(std::string text) { address_.text = std::move(text); }
    void setStatus(std::string text, bool isError = false);
    void setBusy(bool busy) { busy_ = busy; }

    Result frame();

private:
    struct Field {
        std::string text;
        const char* placeholder;
        std::size_t maxLen;
        bool active = false;
    };

    static constexpr float BTN_W = 320.0f;
    static constexpr float BTN_H = 50.0f;
    static constexpr float GAP = 15.0f;
    static constexpr int FONT = 24;

    bool button(Rectangle r, const char* label, bool enabled = true);

    void field(Rectangle r, Field& f, const std::string& typed, bool backspace);

    std::string actionLabel_;
    bool askAddress_;

    Field name_{"", "Enter username", 16, true};
    Field address_{"", "Server address", 64, false};

    std::string status_;
    bool statusError_ = false;
    bool busy_ = false;
    int cursor_ = MOUSE_CURSOR_DEFAULT;
};

} // namespace shared

#endif
