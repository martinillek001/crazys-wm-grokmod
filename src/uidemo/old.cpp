// The windows as the game draws them today: nothing of the demo's own.
#include "demo.h"
#include "interface/cWindowManager.h"

namespace {
    class cOldUi : public iDemoUi {
        void ShowMessage(std::string text, std::function<void()> cb) override {
            window_manager().PushMessage(std::move(text), 0, std::move(cb));
        }
        void ShowChoice(std::string q, std::vector<std::string> o, std::function<void(int)> cb) override {
            window_manager().InputChoice(std::move(q), std::move(o), std::move(cb));
        }
        void ShowConfirm(const sConfirm& c, std::function<void(bool)> cb) override {
            std::string text = c.title;
            for (auto& line : c.lines) text += "\n" + line.text;
            window_manager().InputChoice(text, {c.safe, c.danger}, [cb](int i) { cb(i == 1); });
        }
        void Draw() override {}
        void Key(SDL_Keycode key) override {
            SDL_Keysym sym{SDL_GetScancodeFromKey(key), key, KMOD_NONE, 0};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
        }
        void Mouse(int x, int y) override { window_manager().UpdateMouseMovement(x, y); }
        void Click(int x, int y) override {
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
        }
    };
}
std::unique_ptr<iDemoUi> make_old_ui() { return std::make_unique<cOldUi>(); }
