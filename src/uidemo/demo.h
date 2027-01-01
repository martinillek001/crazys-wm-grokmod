// Throw-away demo of two windows of the game in three techniques (not for merging). See src/uidemo/README.md.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <SDL.h>
#include "scripting/src/cLuaScript.h"

/// What a question says that cannot be taken back.
struct sConfirm {
    std::string title, icon, initials, name, subtitle;
    struct sLine { std::string icon, text; enum { GOOD, BAD, WARN } mood; };
    std::vector<sLine> lines;
    std::string safe, danger;
};

/// One technique. The Lua functions Dialog and ChoiceBox arrive in ShowMessage and ShowChoice, unchanged.
class iDemoUi : public scripting::IScriptUI {
public:
    virtual void ShowConfirm(const sConfirm& question, std::function<void(bool)> on_answer) = 0;
    virtual void Draw() = 0;
    virtual void Key(SDL_Keycode key) = 0;
    virtual void Mouse(int x, int y) = 0;
    virtual void Click(int x, int y) = 0;
    std::string picture, place, who, about;     // the picture on the left and the words under it
};

std::unique_ptr<iDemoUi> make_old_ui();
std::unique_ptr<iDemoUi> make_kit_ui();
std::unique_ptr<iDemoUi> make_rml_ui(SDL_Window* window, SDL_Renderer* renderer, int width, int height);

/// "Pay the guard. (500 gold)" -> "Pay the guard.", "500 gold"
inline std::string take_price(std::string& option) {
    const auto open = option.rfind(" (");
    if (open == std::string::npos || option.back() != ')' || option.find("gold", open) == std::string::npos) return {};
    std::string price = option.substr(open + 2, option.size() - open - 3);
    option.resize(open);
    return price;
}
/// "Guard: \"Hello\"" -> "Guard:"; empty if nobody speaks.
inline std::string speaker(const std::string& text) {
    const auto colon = text.find(": \"");
    return colon == std::string::npos || colon > 24 ? std::string() : text.substr(0, colon + 1);
}
