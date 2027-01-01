/*
 * Copyright 2019-2026, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
 * who meet on http://pinkpetal.org
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "widgets/cDialog.h"
#include "interface/cInterfaceWindow.h"
#include "interface/cRmlUi.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "interface/CGraphics.h"
#include "interface/sColor.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <RmlUi/Core.h>
#include <RmlUi/Core/Elements/ElementFormControlInput.h>
#include <SDL3/SDL.h>

namespace {
    // the size of the picture, as in talk.rml
    constexpr int PICTURE_W = 300;
    constexpr int PICTURE_H = 380;
    // what Tab goes through in a window with buttons
    enum EMark { MARK_FIELD = 0, MARK_CANCEL = 1, MARK_OK = 2 };

    // the width of the words in a dialog at the bottom, in dp
    constexpr float MIN_WORDS_W = 480;
    constexpr float MAX_WORDS_W = 1060;
    // from this many answers on, short ones are in two columns
    constexpr std::size_t MIN_FOR_COLUMNS = 7;
    constexpr std::size_t COLUMN_LETTERS = 52;

    struct sOption {
        Rml::String key, text, price;
        bool back = false;
    };

    /// "Pay the guard. (500 gold)" -> "Pay the guard." and "500 gold"
    sOption make_option(const std::string& text, std::size_t index) {
        sOption option;
        if(index < 9) option.key = std::to_string(index + 1);
        option.text = text;
        const auto open = text.rfind(" (");
        if(open == std::string::npos || open == 0) return option;
        const std::string end = " gold)";
        const auto digits = text.find_first_not_of("0123456789,", open + 2);
        if(digits != open + 2 && digits != std::string::npos && text.substr(digits) == end) {
            option.text = text.substr(0, open);
            option.price = text.substr(open + 2, text.size() - open - 3);
        }
        return option;
    }

    /// The number of letters (not bytes) of a text.
    std::size_t letters(const std::string& text) {
        return std::count_if(text.begin(), text.end(), [](char c) { return (c & 0xC0) != 0x80; });
    }

    /// "Guard: \"Hello\"" -> 6, the length of "Guard:"; 0 if nobody speaks.
    std::size_t speaker_length(const std::string& text) {
        const auto colon = text.find(": \"");
        return colon == std::string::npos || colon > 32 || text.find('\n') < colon ? 0 : colon + 1;
    }

    std::string trim(const std::string& text) {
        const auto first = text.find_first_not_of(" \n\r\t");
        if(first == std::string::npos) return {};
        return text.substr(first, text.find_last_not_of(" \n\r\t") - first + 1);
    }

    /// Keys that do not belong to the game alone: they must not close a message.
    bool is_idle_key(const sKeyPress& key) {
        switch(key.sym) {
            case SDLK_LSHIFT: case SDLK_RSHIFT: case SDLK_LCTRL: case SDLK_RCTRL: case SDLK_LALT: case SDLK_RALT:
            case SDLK_LGUI: case SDLK_RGUI: case SDLK_MODE: case SDLK_CAPSLOCK: case SDLK_NUMLOCKCLEAR:
            case SDLK_PRINTSCREEN: case SDLK_MUTE: case SDLK_VOLUMEUP: case SDLK_VOLUMEDOWN:
                return true;
            default:
                return false;
        }
    }

    bool is_enter(const sKeyPress& key) { return key.sym == SDLK_RETURN || key.sym == SDLK_KP_ENTER; }
}

/// The RmlUi side of a dialog, and what its document shows (see the names bound in cDialog::view).
struct cDialog::sView {
    Rml::Context* context = nullptr;
    Rml::ElementDocument* document = nullptr;
    Rml::DataModelHandle model;
    Rml::String speaker, text, before_speaker, before, question, picture, name, about, value, yes, title;
    bool columns = false;
    std::vector<sOption> options;
    int color = 0;
    int marked = -1;
    bool more = false;          // the text goes on below
    std::string picture_name;
    int clicked = -1;           // what a click answered, until it is handled
    bool canceled = false;
    bool pressed = false;       // the mouse button went down here
    bool on_scrollbar = false;

    Rml::Element* words() { return document->GetElementById("words"); }
    Rml::ElementFormControlInput* field() {
        return rmlui_dynamic_cast<Rml::ElementFormControlInput*>(document->GetElementById("field"));
    }
    static bool goes_on(Rml::Element* element) {
        return element && element->GetScrollTop() + element->GetClientHeight() < element->GetScrollHeight() - 2.f;
    }
};

cDialog::cDialog(cWindowManager& manager, cInterfaceWindow* parent, sDialog dialog, answer_t on_answer) :
    cUIWidget(0, 0, 0, manager.GetGraphics().GetWidth(), manager.GetGraphics().GetHeight(), parent),
    m_Manager(manager), m_Dialog(std::move(dialog)), m_OnAnswer(std::move(on_answer))
{
}

cDialog::~cDialog() {
    if(!m_View) return;
    if(m_Dialog.kind == sDialog::TEXT || m_Dialog.kind == sDialog::NUMBER) m_Manager.DisableTextInput();
    m_Rml->RemoveContext(m_View->context);
    if(!m_View->picture_name.empty()) m_Rml->RemovePicture(m_View->picture_name);
}

cDialog::sView& cDialog::view() {
    if(m_View) return *m_View;
    m_Rml = m_Manager.GetRmlUi();
    m_View = std::make_unique<sView>();
    auto& v = *m_View;
    const bool talks = m_Dialog.kind == sDialog::MESSAGE || m_Dialog.kind == sDialog::CHOICE;
    const bool has_field = m_Dialog.kind == sDialog::TEXT || m_Dialog.kind == sDialog::NUMBER;
    if(has_field) m_Manager.EnableTextInput();

    auto split = [](const std::string& text, Rml::String& speaker, Rml::String& words) {
        words = trim(text);
        const auto length = speaker_length(words);
        speaker = words.substr(0, length);
        words.erase(0, length);
    };
    split(m_Dialog.text, v.speaker, v.text);
    split(m_Dialog.before, v.before_speaker, v.before);
    v.question = trim(m_Dialog.question);
    v.color = m_Dialog.color;
    v.value = m_Dialog.value;
    v.yes = m_Dialog.yes;
    for(std::size_t i = 0; i < m_Dialog.options.size(); ++i) v.options.push_back(make_option(m_Dialog.options[i], i));
    if(m_Dialog.way_back >= 0 && m_Dialog.way_back < int(v.options.size())) {
        v.options[m_Dialog.way_back].back = true;
        v.options[m_Dialog.way_back].key = "Esc";
    }
    v.title = m_Dialog.title;
    if(!talks) {
        // a short question is the title
        v.title.clear();
        const auto end = v.text.find('?');
        if(end != std::string::npos && end < 40 && v.text.find('\n') > end && (end + 1 == v.text.size() || std::isspace((unsigned char)v.text[end + 1]))) {
            v.title = v.text.substr(0, end + 1);
            v.text = trim(v.text.substr(end + 1));
        }
    }
    if(m_Dialog.kind == sDialog::CONFIRM) v.marked = MARK_CANCEL;
    else if(has_field) v.marked = MARK_FIELD;

    if(!m_Dialog.picture.file.empty()) {
        const auto& theme = m_Manager.GetTheme();
        v.picture_name = m_Rml->AddPicture(m_Dialog.picture.file, theme.ui_px(PICTURE_W), theme.ui_px(PICTURE_H));
        if(!v.picture_name.empty()) {
            v.picture = v.picture_name;
            v.name = m_Dialog.picture.name;
            v.about = m_Dialog.picture.about;
        }
    }

    float width = 0;
    if(talks) {
        // as wide as the words need: a short text in one line, a long one in lines that are easy to read
        const float text_w = std::max(letters(m_Dialog.text), letters(m_Dialog.question)) * 9.4f;
        width = text_w <= 640 ? text_w : std::max(640.f, text_w / 3);
        width = std::max(width, std::min(640.f, letters(m_Dialog.before) * 7.6f));
        std::size_t longest = 0;
        for(const auto& o : v.options) longest = std::max(longest, letters(o.text) + (o.price.empty() ? 0 : letters(o.price) + 8));
        v.columns = v.options.size() >= MIN_FOR_COLUMNS && longest <= COLUMN_LETTERS;
        const float option_w = longest * 8.6f + 90;
        width = std::max(width, v.columns ? 2 * option_w + 12 : option_w);
        width = std::min(MAX_WORDS_W, std::max(MIN_WORDS_W, width));
        // within a story, the window does not get smaller again
        if(m_Dialog.follows) width = std::max(width, m_Manager.GetStoryWidth());
        m_Manager.SetStoryWidth(width);
        width += 56 + (v.picture.empty() ? 0 : PICTURE_W + 28);
    }

    v.context = m_Rml->CreateContext();
    auto model = v.context->CreateDataModel("dialog");
    auto option = model.RegisterStruct<sOption>();
    option.RegisterMember("key", &sOption::key);
    option.RegisterMember("text", &sOption::text);
    option.RegisterMember("price", &sOption::price);
    option.RegisterMember("back", &sOption::back);
    model.RegisterArray<std::vector<sOption>>();
    model.Bind("speaker", &v.speaker);
    model.Bind("text", &v.text);
    model.Bind("before_speaker", &v.before_speaker);
    model.Bind("before", &v.before);
    model.Bind("question", &v.question);
    model.Bind("options", &v.options);
    model.Bind("title", &v.title);
    model.Bind("columns", &v.columns);
    model.Bind("color", &v.color);
    model.Bind("marked", &v.marked);
    model.Bind("more", &v.more);
    model.Bind("picture", &v.picture);
    model.Bind("name", &v.name);
    model.Bind("about", &v.about);
    model.Bind("value", &v.value);
    model.Bind("yes", &v.yes);
    model.BindFunc("asks", [this](Rml::Variant& result) { result = m_Dialog.kind == sDialog::CHOICE; });
    model.BindFunc("has_field", [has_field](Rml::Variant& result) { result = has_field; });
    model.BindFunc("danger", [this](Rml::Variant& result) { result = m_Dialog.danger; });
    // a click may close the window, which RmlUi does not allow while it handles the click: see Settle()
    model.BindEventCallback("answer", [&v](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        v.clicked = args.empty() ? 0 : args[0].Get<int>();
    });
    model.BindEventCallback("cancel", [&v](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { v.canceled = true; });
    model.BindEventCallback("mark", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        if(!args.empty() && m_View->marked != args[0].Get<int>()) {
            m_View->marked = args[0].Get<int>();
            m_View->model.DirtyVariable("marked");
        }
    });
    v.model = model.GetModelHandle();

    const std::string file = cRmlUi::file(talks ? "talk.rml" : "input.rml");
    v.document = v.context->LoadDocument(file);
    if(!v.document) throw std::runtime_error("Could not load the window " + file);
    v.document->SetClass("animated", cRmlUi::is_animated() && !m_Dialog.follows);
    if(talks) v.document->GetElementById("box")->SetProperty(Rml::PropertyId::Width, Rml::Property(width, Rml::Unit::DP));
    v.document->Show();
    v.context->Update();
    if(has_field) {
        if(auto field = v.field()) {
            field->Focus();
            field->Select();
        }
    }
    return v;
}

int cDialog::marked() const { return m_View ? m_View->marked : -1; }

int cDialog::num_marks() const {
    switch(m_Dialog.kind) {
        case sDialog::MESSAGE: return 0;
        case sDialog::CHOICE:  return int(m_Dialog.options.size());
        default:               return MARK_OK + 1;
    }
}

void cDialog::mark(int index) {
    auto& v = view();
    v.marked = index;
    v.model.DirtyVariable("marked");
    if(m_Dialog.kind == sDialog::CHOICE) {
        v.context->Update();
        Rml::ElementList options;
        v.document->QuerySelectorAll(options, ".option");
        if(index >= 0 && index < int(options.size())) {
            options[index]->ScrollIntoView(Rml::ScrollIntoViewOptions(Rml::ScrollAlignment::Nearest, Rml::ScrollAlignment::Nearest));
        }
    } else if(auto field = v.field()) {
        if(index == MARK_FIELD) field->Focus();
        else field->Blur();
    }
}

bool cDialog::OnTab(bool backwards) {
    auto& v = view();
    const int count = num_marks();
    if(count == 0 || IsHidden()) return true;
    const int first = m_Dialog.kind == sDialog::CONFIRM ? MARK_CANCEL : 0;     // without a field
    int next = v.marked + (backwards ? -1 : 1);
    if(next < first) next = count - 1;
    if(next >= count) next = first;
    mark(next);
    return true;
}

void cDialog::SetValue(const std::string& value) {
    auto& v = view();
    v.value = value;
    v.model.DirtyVariable("value");
    v.context->Update();
}

void cDialog::Answer(int option) {
    if(IsDisabled()) return;
    const std::string value = view().value;
    // the answer may open the next dialog, or close this window with everything in it
    auto on_answer = std::move(m_OnAnswer);
    m_OnAnswer = nullptr;
    SetDisabled(true);
    SetHidden(true);
    if(m_Dialog.kind == sDialog::MESSAGE || m_Dialog.kind == sDialog::CHOICE) {
        // The window stays until the next frame: a story goes on in it, and the screen below is only told when
        // the story is over.
        m_Manager.AnswerDialog(m_Dialog.kind == sDialog::MESSAGE ? m_Dialog.text : std::string{},
                               [&] { if(on_answer) on_answer(option, value); });
    } else {
        m_Manager.CloseDialog(*this);
        if(on_answer) on_answer(option, value);
    }
}

void cDialog::Cancel() {
    if(IsDisabled()) return;
    SetDisabled(true);
    SetHidden(true);
    m_Manager.CloseDialog(*this);
}

void cDialog::Advance() {
    auto& v = view();
    v.context->Update();
    auto words = v.words();
    if(sView::goes_on(words)) {
        // the last line stays, so that the reader finds the place
        const float line = std::max(1.f, words->GetLineHeight());
        words->SetScrollTop(words->GetScrollTop() + std::max(line, words->GetClientHeight() - line));
        return;
    }
    Answer();
}

void cDialog::Settle() {
    auto& v = view();
    if(v.canceled) {
        Cancel();
    } else if(v.clicked >= 0) {
        const int option = v.clicked;
        v.clicked = -1;
        Answer(option);
    }
}

void cDialog::DrawWidget(const CGraphics& gfx) {
    auto& v = view();
    const bool more = sView::goes_on(v.words());
    if(more != v.more) {
        v.more = more;
        v.model.DirtyVariable("more");
    }
    m_Rml->Draw(*v.context);
}

void cDialog::HandleMouseMove(bool over, int x, int y) {
    if(!IsHidden()) view().context->ProcessMouseMove(x, y, 0);
}

bool cDialog::HandleClick(int x, int y, bool press) {
    auto& v = view();
    if(press) {
        v.pressed = true;
        if(IsHidden()) return true;
        v.context->ProcessMouseMove(x, y, 0);
        auto hover = v.context->GetHoverElement();
        v.on_scrollbar = hover && hover->GetTagName().rfind("slider", 0) == 0;
        v.context->ProcessMouseButtonDown(0, 0);
        return true;
    }
    // the button was pressed before this window was there
    if(!v.pressed) return true;
    v.pressed = false;
    if(IsHidden()) {
        SetHidden(false);
        return true;
    }
    v.context->ProcessMouseMove(x, y, 0);
    v.context->ProcessMouseButtonUp(0, 0);
    if(m_Dialog.kind == sDialog::MESSAGE) {
        if(!v.on_scrollbar) Advance();
    } else {
        Settle();
    }
    return true;
}

bool cDialog::HandleMouseWheel(bool down) {
    auto& v = view();
    if(IsHidden()) return true;
    if(m_Dialog.kind == sDialog::MESSAGE && down && !sView::goes_on(v.words())) {
        Answer();
        return true;
    }
    v.context->ProcessMouseWheel(Rml::Vector2f(0.f, down ? 1.f : -1.f), 0);
    return true;
}

void cDialog::HandleTextInput(const char* text) {
    auto& v = view();
    if(v.marked != MARK_FIELD || (m_Dialog.kind != sDialog::TEXT && m_Dialog.kind != sDialog::NUMBER)) return;
    std::string typed = text;
    if(m_Dialog.kind == sDialog::NUMBER) {
        typed.erase(std::remove_if(typed.begin(), typed.end(), [](char c) { return (c < '0' || c > '9') && c != '-'; }), typed.end());
    }
    if(!typed.empty()) v.context->ProcessTextInput(typed);
}

bool cDialog::HandleKeyPress(sKeyPress key) {
    if(is_idle_key(key)) return true;
    auto& v = view();
    if(IsHidden()) {
        SetHidden(false);
        return true;
    }

    const bool talks = m_Dialog.kind == sDialog::MESSAGE || m_Dialog.kind == sDialog::CHOICE;
    if(talks && (key.sym == SDLK_H || key.scancode == SDL_SCANCODE_H)) {
        // to see the picture behind it
        SetHidden(true);
        return true;
    }

    switch(m_Dialog.kind) {
        case sDialog::MESSAGE:
            Advance();
            break;
        case sDialog::CHOICE: {
            const int count = num_marks();
            if(count == 0) break;
            if(key.sym == SDLK_ESCAPE) {
                if(m_Dialog.way_back >= 0 && m_Dialog.way_back < count) Answer(m_Dialog.way_back);
            } else if(key.sym == SDLK_DOWN || key.sym == SDLK_UP || (v.columns && (key.sym == SDLK_LEFT || key.sym == SDLK_RIGHT))) {
                const int step = v.columns && (key.sym == SDLK_DOWN || key.sym == SDLK_UP) ? 2 : 1;
                const bool on = key.sym == SDLK_DOWN || key.sym == SDLK_RIGHT;
                if(v.marked < 0) mark(on ? 0 : count - 1);
                else if(on) mark(v.marked + step < count ? v.marked + step : (v.marked + 1) % step);
                else if(v.marked >= step) mark(v.marked - step);
                else {
                    // from the top of a column to the end of the one before it
                    int last = count - 1;
                    if(step == 2 && last % 2 == v.marked) --last;
                    mark(last);
                }
            }
            else if(is_enter(key)) {
                // the first Enter only marks an option, so that a player who reads fast does not take it by accident
                if(v.marked < 0) mark(0);
                else Answer(v.marked);
            } else {
                int digit = -1;
                if(key.sym >= SDLK_1 && key.sym <= SDLK_9) digit = int(key.sym - SDLK_1);
                if(key.sym >= SDLK_KP_1 && key.sym <= SDLK_KP_9) digit = int(key.sym - SDLK_KP_1);
                if(digit >= 0 && digit < count) Answer(digit);
            }
            break;
        }
        default:
            if(key.sym == SDLK_ESCAPE) Cancel();
            else if(is_enter(key)) {
                if(v.marked == MARK_CANCEL) Cancel();
                else Answer();
            } else if(v.marked != MARK_FIELD) {
                if(key.sym == SDLK_LEFT || key.sym == SDLK_RIGHT) mark(v.marked == MARK_OK ? MARK_CANCEL : MARK_OK);
            } else {
                v.context->ProcessKeyDown(static_cast<Rml::Input::KeyIdentifier>(cRmlUi::key_identifier(key)),
                                          cRmlUi::key_modifiers(key));
            }
            break;
    }
    return true;
}

std::vector<SDL_Rect> cDialog::Find(const std::string& selector) {
    auto& v = view();
    v.context->Update();
    Rml::ElementList found;
    v.document->QuerySelectorAll(found, selector);
    std::vector<SDL_Rect> result;
    for(auto element : found) {
        if(!element->IsVisible(true)) continue;
        const auto offset = element->GetAbsoluteOffset(Rml::BoxArea::Border);
        const auto size = element->GetBox().GetSize(Rml::BoxArea::Border);
        result.push_back({int(std::lround(offset.x)), int(std::lround(offset.y)), int(std::lround(size.x)), int(std::lround(size.y))});
    }
    return result;
}
