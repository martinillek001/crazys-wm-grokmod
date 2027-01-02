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

#include "widgets/cRmlPage.h"
#include "interface/cRmlUi.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "interface/cWindowManager.h"
#include "interface/CGraphics.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <RmlUi/Core.h>
#include <SDL3/SDL.h>

namespace {
    bool is_enter(const sKeyPress& key) { return key.sym == SDLK_RETURN || key.sym == SDLK_KP_ENTER; }

    /// A slider or a part of it: a click gives the focus to its handle.
    bool is_slider(Rml::Element* element) {
        if(element && element->GetTagName() != "input") element = element->GetParentNode();
        return element && element->GetAttribute<Rml::String>("type", "") == "range";
    }

    bool is_disabled(Rml::Element* element) {
        for(; element; element = element->GetParentNode()) {
            if(element->IsClassSet("disabled")) return true;
        }
        return false;
    }
}

cRmlPage::cRmlPage(cWindowManager& manager, cInterfaceWindow* parent, int id, std::string file) :
    cUIWidget(id, 0, 0, manager.GetGraphics().GetWidth(), manager.GetGraphics().GetHeight(), parent),
    m_Manager(manager), m_File(std::move(file))
{
}

cRmlPage::~cRmlPage() {
    if(m_Context) m_Rml->RemoveContext(m_Context);
    for(const auto& name : m_Pictures) m_Rml->RemovePicture(name);
}

void cRmlPage::Open() {
    if(m_Document) return;
    m_Rml = m_Manager.GetRmlUi();
    m_Context = m_Rml->CreateContext();
    auto model = m_Context->CreateDataModel("page");
    if(m_Bind) m_Bind(model);
    for(const auto& action : m_Actions) {
        model.BindEventCallback(action.first, [this, name = action.first](Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
            if(is_disabled(event.GetCurrentElement())) return;
            // what is inside this element does not do its own thing as well, and neither does what is around it
            event.StopPropagation();
            m_Waiting.emplace_back(name, sAction{args, event.GetParameter("ctrl_key", false), event.GetParameter("shift_key", false)});
        });
    }
    m_Model = model.GetModelHandle();
    m_Document = m_Context->LoadDocument(cRmlUi::file(m_File));
    if(!m_Document) throw std::runtime_error("Could not load the screen " + m_File);
    m_Document->Show(Rml::ModalFlag::None, Rml::FocusFlag::Document);
}

void cRmlPage::Refresh() {
    // a field or a slider that shows another value now says that it has changed, but that was not the player
    const auto waiting = m_Waiting.size();
    Open();
    m_Model.DirtyAllVariables();
    m_Context->Update();
    m_Waiting.erase(m_Waiting.begin() + std::ptrdiff_t(waiting), m_Waiting.end());
}

void cRmlPage::Blur() {
    if(!m_Document) return;
    if(auto focus = m_Context->GetFocusElement()) focus->Blur();
    Settle();
}

void cRmlPage::Settle() {
    const auto focus = m_Context->GetFocusElement();
    const bool typing = focus && focus->GetTagName() == "input" && !is_slider(focus);
    if(typing != m_Typing) {
        m_Typing = typing;
        if(typing) m_Manager.EnableTextInput();
        else m_Manager.DisableTextInput();
    }
    // an action may lead to another one, e.g. by closing a list
    auto waiting = std::move(m_Waiting);
    m_Waiting.clear();
    for(const auto& [name, action] : waiting) m_Actions.at(name)(action);
}

bool cRmlPage::IsTyping() const { return m_Typing; }

bool cRmlPage::HandleKey(const sKeyPress& key) {
    if(!m_Document || IsHidden() || IsDisabled()) return false;
    const bool is_space = key.sym == SDLK_SPACE;
    if(m_Typing) {
        if(key.sym == SDLK_ESCAPE || is_enter(key)) {
            Blur();
            return true;
        }
        const int id = cRmlUi::key_identifier(key);
        // letters come as text
        if(id != Rml::Input::KI_UNKNOWN) m_Context->ProcessKeyDown(Rml::Input::KeyIdentifier(id), cRmlUi::key_modifiers(key));
        Settle();
        return id != Rml::Input::KI_UNKNOWN || (key.sym >= SDLK_SPACE && key.sym < SDLK_DELETE);
    }
    const auto focus = m_Context->GetFocusElement();
    if(is_slider(focus) && (key.sym == SDLK_LEFT || key.sym == SDLK_RIGHT)) {
        m_Context->ProcessKeyDown(key.sym == SDLK_LEFT ? Rml::Input::KI_LEFT : Rml::Input::KI_RIGHT, 0);
        Settle();
        return true;
    }
    // the document has the focus when the page opens; the key is for the screen then
    if(!(is_enter(key) || is_space) || !focus || focus == m_Document || !focus->IsPseudoClassSet("focus-visible")) return false;
    focus->Click();
    Settle();
    return true;
}

bool cRmlPage::HandleTab(bool backwards) {
    if(!m_Document || IsHidden() || IsDisabled()) return false;
    m_Context->ProcessKeyDown(Rml::Input::KI_TAB, backwards ? Rml::Input::KM_SHIFT : 0);
    m_Context->Update();
    Settle();
    return true;
}

void cRmlPage::HandleText(const char* text) {
    if(!m_Typing) return;
    m_Context->ProcessTextInput(text);
    Settle();
}

bool cRmlPage::GetTooltip(int x, int y, const void*& key, sTooltipContent& content) const {
    if(!m_Document || IsHidden()) return false;
    for(auto element = m_Context->GetElementAtPoint(Rml::Vector2f(float(x), float(y))); element; element = element->GetParentNode()) {
        content.title = element->GetAttribute<Rml::String>("tip-title", "");
        content.body = element->GetAttribute<Rml::String>("tip", "");
        content.shortcut = element->GetAttribute<Rml::String>("tip-key", "");
        if(content.title.empty() && content.body.empty()) continue;
        key = element;
        return true;
    }
    content = {};
    return false;
}

Rml::Element* cRmlPage::find(const std::string& id) { return m_Document ? m_Document->GetElementById(id) : nullptr; }

Rml::Element* cRmlPage::query(const std::string& selector) {
    return m_Document ? m_Document->QuerySelector(selector) : nullptr;
}

SDL_Rect cRmlPage::area(const std::string& selector) {
    const auto element = query(selector);
    if(!element || !element->IsVisible(true)) return {0, 0, 0, 0};
    m_Context->Update();
    const auto at = element->GetAbsoluteOffset(Rml::BoxArea::Padding);
    const auto size = element->GetBox().GetSize(Rml::BoxArea::Padding);
    return {int(std::lround(at.x)), int(std::lround(at.y)), int(std::lround(size.x)), int(std::lround(size.y))};
}

bool cRmlPage::Covers(int x, int y) const {
    if(!m_Document || IsHidden()) return false;
    const auto element = m_Context->GetElementAtPoint(Rml::Vector2f(float(x), float(y)));
    return element && element != m_Document && element != m_Context->GetRootElement();
}

void cRmlPage::ScrollTo(const std::string& selector) {
    if(auto element = query(selector)) {
        m_Context->Update();
        element->ScrollIntoView(Rml::ScrollIntoViewOptions(Rml::ScrollAlignment::Nearest, Rml::ScrollAlignment::Nearest));
    }
}

std::string cRmlPage::AddPicture(const std::string& file, const std::string& selector) {
    Open();
    const SDL_Rect at = area(selector);
    if(at.w <= 0 || at.h <= 0) return {};
    auto name = m_Rml->AddPicture(file, at.w, at.h);
    if(!name.empty()) m_Pictures.push_back(name);
    return name;
}

void cRmlPage::RemovePicture(const std::string& name) {
    const auto found = std::find(m_Pictures.begin(), m_Pictures.end(), name);
    if(found == m_Pictures.end()) return;
    m_Rml->RemovePicture(name);
    m_Pictures.erase(found);
}

void cRmlPage::DrawWidget(const CGraphics& gfx) {
    if(m_Document) m_Rml->Draw(*m_Context);
}

void cRmlPage::HandleMouseMove(bool over, int x, int y) {
    if(!m_Document || IsHidden()) return;
    if(over) m_Context->ProcessMouseMove(x, y, 0);
    else m_Context->ProcessMouseLeave();
    // a slider that is dragged
    if(!m_Waiting.empty()) Settle();
}

bool cRmlPage::HandleClick(int x, int y, bool press) {
    if(!m_Document) return false;
    int mod = SDL_GetModState();
    if(m_Manager.IsCtrlHeld()) mod |= SDL_KMOD_LCTRL;
    if(m_Manager.IsShiftHeld()) mod |= SDL_KMOD_LSHIFT;
    const int modifiers = cRmlUi::key_modifiers(sKeyPress{SDL_SCANCODE_UNKNOWN, SDLK_UNKNOWN, SDL_Keymod(mod)});
    m_Context->ProcessMouseMove(x, y, modifiers);
    if(press) {
        m_Context->ProcessMouseButtonDown(0, modifiers);
    } else {
        m_Context->ProcessMouseButtonUp(0, modifiers);
    }
    Settle();
    return true;
}

bool cRmlPage::HandleMouseWheel(bool down) {
    if(!m_Document) return false;
    m_Context->ProcessMouseWheel(Rml::Vector2f(0.f, down ? 1.f : -1.f), 0);
    return true;
}
