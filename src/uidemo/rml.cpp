// The same windows with RmlUi 6.3, drawn by RmlUi's SDL_Renderer backend into the window of the game. The layout is in
// rml/*.rml and the look in rml/kit.rcss; this file only passes the texts, the keys and the answers on.
#include "demo.h"
#include <RmlUi/Core.h>
#include "RmlUi_Platform_SDL.h"
#include "RmlUi_Renderer_SDL.h"
#include "interface/cWindowManager.h"
#include "interface/cTheme.h"
#include "interface/CGraphics.h"

namespace {
    struct sOption { Rml::String text, price; };
    struct sLine { Rml::String icon, text; int mood; };
    const std::string ICONS = "../../../Resources/Themes/Default/KitIcons/";

    /// Text of the game as RML, with the speaker in bold.
    Rml::String to_rml(const std::string& text) {
        const std::string who = speaker(text);
        if (who.empty()) return Rml::StringUtilities::EncodeRml(text);
        return "<b>" + Rml::StringUtilities::EncodeRml(who) + "</b>" + Rml::StringUtilities::EncodeRml(text.substr(who.size()));
    }

    class cRmlUi : public iDemoUi {
    public:
        cRmlUi(SDL_Window* window, SDL_Renderer* renderer, int w, int h) : m_System(window), m_Render(renderer), m_Window(window) {
            Rml::SetSystemInterface(&m_System);
            Rml::SetRenderInterface(&m_Render);
            Rml::Initialise();
            for (const char* font : {"Inter-Regular", "Inter-SemiBold", "Cinzel-Bold"}) {
                Rml::LoadFontFace(std::string("Resources/Fonts/") + font + ".ttf");
            }
            m_Context = Rml::CreateContext("game", {w, h});
            m_Context->SetDensityIndependentPixelRatio(window_manager().GetTheme().ui_scale());
            auto talk = m_Context->CreateDataModel("talk");
            auto option = talk.RegisterStruct<sOption>();
            option.RegisterMember("text", &sOption::text);
            option.RegisterMember("price", &sOption::price);
            talk.RegisterArray<std::vector<sOption>>();
            talk.Bind("before", &m_Before);
            talk.Bind("text", &m_Text);
            talk.Bind("question", &m_Question);
            talk.Bind("asks", &m_Asks);
            talk.Bind("options", &m_Options);
            talk.Bind("picture", &m_Picture);
            talk.Bind("place", &place);
            talk.Bind("who", &who);
            talk.Bind("about", &about);
            auto answer = [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) { m_Answer = args[0].Get<int>(); };
            talk.BindEventCallback("answer", answer);
            m_Talk = talk.GetModelHandle();
            auto confirm = m_Context->CreateDataModel("confirm");
            auto line = confirm.RegisterStruct<sLine>();
            line.RegisterMember("icon", &sLine::icon);
            line.RegisterMember("text", &sLine::text);
            line.RegisterMember("mood", &sLine::mood);
            confirm.RegisterArray<std::vector<sLine>>();
            confirm.Bind("title", &m_Confirm.title);
            confirm.Bind("icon", &m_Confirm.icon);
            confirm.Bind("initials", &m_Confirm.initials);
            confirm.Bind("name", &m_Confirm.name);
            confirm.Bind("subtitle", &m_Confirm.subtitle);
            confirm.Bind("safe", &m_Confirm.safe);
            confirm.Bind("danger", &m_Confirm.danger);
            confirm.Bind("lines", &m_Lines);
            confirm.BindEventCallback("answer", answer);
            m_ConfirmModel = confirm.GetModelHandle();
            m_TalkDoc = m_Context->LoadDocument("src/uidemo/rml/event.rml");
            m_ConfirmDoc = m_Context->LoadDocument("src/uidemo/rml/confirm.rml");
        }
        ~cRmlUi() override { Rml::Shutdown(); }

    private:
        void ShowMessage(std::string text, std::function<void()> cb) override {
            m_Before = m_Last.empty() ? "" : to_rml(m_Last);
            m_Text = to_rml(text);
            m_Last = std::move(text);
            m_Asks = false;
            m_Options.clear();
            Open(m_TalkDoc, m_Talk, [cb = std::move(cb)](int) { cb(); });
        }
        void ShowChoice(std::string q, std::vector<std::string> o, std::function<void(int)> cb) override {
            m_Question = q.empty() ? "What do you do?" : q;
            m_Asks = true;
            m_Options.clear();
            for (auto& text : o) { auto price = take_price(text); m_Options.push_back({text, price}); }
            Open(m_TalkDoc, m_Talk, std::move(cb));
        }
        void ShowConfirm(const sConfirm& c, std::function<void(bool)> cb) override {
            m_Confirm = c;
            m_Confirm.icon = ICONS + c.icon + "@2x.png";
            m_Lines.clear();
            for (auto& l : c.lines) m_Lines.push_back({ICONS + l.icon + "@2x.png", l.text, (int)l.mood});
            Open(m_ConfirmDoc, m_ConfirmModel, [cb = std::move(cb)](int i) { cb(i == 1); });
        }
        void Open(Rml::ElementDocument* doc, Rml::DataModelHandle& model, std::function<void(int)> cb) {
            m_Picture = "image(../../../" + picture + " cover)";
            m_OnAnswer = std::move(cb);
            if (m_Shown && m_Shown != doc) m_Shown->Hide();
            m_Doc = m_Shown = doc;
            model.DirtyAllVariables();
            doc->Show();
            m_Context->Update();
            Rml::ElementList first;
            doc->QuerySelectorAll(first, m_Asks && doc == m_TalkDoc ? ".option" : doc == m_TalkDoc ? "#next" : "#safe");
            for (auto* el : first) if (el->IsVisible()) { el->Focus(true); break; }
        }
        void Settle() {     // an answer that came from a click or a key
            if (m_Answer < 0) return;
            const int answer = m_Answer;
            m_Answer = -1;
            auto cb = std::move(m_OnAnswer);
            auto* doc = m_Doc;
            m_Doc = nullptr;
            cb(answer);
            if (!m_Doc || m_Doc != doc) doc->Hide();
        }
        void Key(SDL_Keycode key) override {
            if (key == SDLK_ESCAPE && m_Doc == m_ConfirmDoc) m_Answer = 0;
            else if (m_Asks && key >= SDLK_1 && key < SDLK_1 + (int)m_Options.size()) m_Answer = key - SDLK_1;
            else if (key == SDLK_RETURN && m_Context->GetFocusElement()) m_Context->GetFocusElement()->Click();
            else m_Context->ProcessKeyDown(RmlSDL::ConvertKey(key), 0);
            Settle();
        }
        void Mouse(int x, int y) override { m_Context->ProcessMouseMove(x, y, 0); }
        void Click(int x, int y) override {
            m_Context->ProcessMouseMove(x, y, 0);
            m_Context->ProcessMouseButtonDown(0, 0);
            m_Context->ProcessMouseButtonUp(0, 0);
            Settle();
        }
        void Draw() override {
            if (!m_Doc) return;
            m_Context->Update();
            // the backend's own BeginFrame would clear the town away
            SDL_Renderer* renderer = window_manager().GetGraphics().GetRenderer();
            SDL_BlendMode mode;
            SDL_GetRenderDrawBlendMode(renderer, &mode);
            SDL_SetRenderDrawBlendMode(renderer, SDL_ComposeCustomBlendMode(
                    SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
                    SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD));
            m_Context->Render();
            SDL_SetRenderDrawBlendMode(renderer, mode);
            SDL_RenderSetClipRect(renderer, nullptr);
        }

        SystemInterface_SDL m_System;
        RenderInterface_SDL m_Render;
        SDL_Window* m_Window;
        Rml::Context* m_Context = nullptr;
        Rml::DataModelHandle m_Talk, m_ConfirmModel;
        Rml::ElementDocument *m_TalkDoc = nullptr, *m_ConfirmDoc = nullptr, *m_Doc = nullptr, *m_Shown = nullptr;
        Rml::String m_Before, m_Text, m_Question, m_Picture = "none";
        std::string m_Last;
        bool m_Asks = false;
        std::vector<sOption> m_Options;
        std::vector<sLine> m_Lines;
        sConfirm m_Confirm;
        std::function<void(int)> m_OnAnswer;
        int m_Answer = -1;
    };
}
std::unique_ptr<iDemoUi> make_rml_ui(SDL_Window* window, SDL_Renderer* renderer, int w, int h) {
    return std::make_unique<cRmlUi>(window, renderer, w, h);
}
