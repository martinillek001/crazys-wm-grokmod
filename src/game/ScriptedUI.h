/*
 * For the tests: answers the dialogs of the scripts as a player would, with the choices given, and remembers what the
 * scripts said and offered.
 */

#ifndef WM_SCRIPTEDUI_H
#define WM_SCRIPTEDUI_H

#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "cLuaScript.h"

namespace test_game {
    /// Answers the dialogs of the scripts: the choices from the list, in order (then the first), and closes the
    /// messages. Remembers the texts and the options it was shown.
    class cScriptedUI : public scripting::IScriptUI {
    public:
        explicit cScriptedUI(std::deque<int> choices = {}) : m_Choices(std::move(choices)) {}
        /// Answers every choice with what `chooser` picks from its options (for the measurements: a player's policy).
        explicit cScriptedUI(std::function<int(const std::vector<std::string>&)> chooser) : m_Chooser(std::move(chooser)) {}
        void ShowMessage(std::string text, std::function<void()> on_closed) override {
            texts.push_back(std::move(text));
            m_Pending.push_back(std::move(on_closed));
        }
        void ShowChoice(std::string, std::vector<std::string> options, std::function<void(int)> on_choice) override {
            int choice = m_Choices.empty() ? 0 : m_Choices.front();
            if (!m_Choices.empty()) m_Choices.pop_front();
            else if (m_Chooser) choice = m_Chooser(options);
            offered.push_back(std::move(options));
            m_Pending.push_back([cb = std::move(on_choice), choice]() { cb(choice); });
        }
        void answer_all() {
            for (int guard = 0; !m_Pending.empty() && guard < 1000; ++guard) {
                auto next = std::move(m_Pending.front());
                m_Pending.pop_front();
                next();
            }
        }
        bool said(const std::string& part) const {
            for (const auto& text : texts) if (text.find(part) != std::string::npos) return true;
            return false;
        }

        std::vector<std::string> texts;
        std::vector<std::vector<std::string>> offered;
    private:
        std::deque<int> m_Choices;
        std::function<int(const std::vector<std::string>&)> m_Chooser;
        std::deque<std::function<void()>> m_Pending;
    };

    /// Puts the scripted UI in place for as long as it lives.
    struct sScopedUI {
        explicit sScopedUI(scripting::IScriptUI& ui) : m_Previous(scripting::set_script_ui(&ui)) {}
        ~sScopedUI() { scripting::set_script_ui(m_Previous); }
        sScopedUI(const sScopedUI&) = delete;
        sScopedUI& operator=(const sScopedUI&) = delete;
        scripting::IScriptUI* m_Previous;
    };
}

#endif //WM_SCRIPTEDUI_H
