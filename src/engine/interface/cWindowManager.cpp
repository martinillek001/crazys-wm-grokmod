/*
* Copyright 2009, 2010, The Pink Petal Development Team.
* The Pink Petal Devloment Team are defined as the game's coders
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
#include <algorithm>
#include "interface/cInterfaceWindowXML.h"
#include "interface/cWindowManager.h"
#include "CLog.h"
#include "widgets/cDialog.h"
#include "interface/cRmlUi.h"
#include "interface/cInterfaceObject.h"
#include "interface/CGraphics.h"
#include <cassert>
#include <climits>
#include <cstdlib>
#include <utility>
#include "include/interface/cTheme.h"
#include "interface/cNineSlice.h"
#include <SDL3/SDL_timer.h>

cWindowManager::cWindowManager(CGraphics* g, std::unique_ptr<cTheme> theme) :
    m_GFX(g), m_Theme(std::move(theme)) {

}

cWindowManager::~cWindowManager()
{
    // open dialogs still use this
    m_WindowStack.clear();
    m_RmlUi.reset();
}

void cWindowManager::push(const std::string& window_name)
{
    g_LogFile.info("interface", "Push Window '", window_name, '\'');
    if (windows.find(window_name) == windows.end())                        //check the screen exists
    {
        g_LogFile.error("interface", "can't find window named '", window_name, "'");
        return;
    }

    m_TooltipTimer.Reset();
    m_FocusVisible = false;
    m_WindowStack.push_back(windows[window_name]);
    try {
        m_WindowStack.back()->init(false);
    } catch(...) {
        g_LogFile.error("interface", "An error occurred when trying to initialize '", window_name, "'");
        m_WindowStack.pop_back();
        throw;
    }
}

void cWindowManager::replace(const std::string& window_name)
{
    g_LogFile.info("interface", "Replace Window '", window_name, '\'');
    auto current = m_WindowStack.back();
    // remove old window, but to not re-initialize the window under it, since we immediately push a new window on top.
    m_WindowStack.pop_back();
    //try {
        push(window_name);
    /*} catch(...) {
        // in case of exception, roll back the pop
        m_WindowStack.push_back(current);
        throw;
    }*/
}


// remove function from the stack
void cWindowManager::Pop()
{
    g_LogFile.info("interface", "Pop Window. Current stack size: ", m_WindowStack.size() );
    m_TooltipTimer.Reset();
    m_FocusVisible = false;
    m_WindowStack.pop_back();
    if(!m_WindowStack.empty()) {
        g_LogFile.info("interface", "New window is '", m_WindowStack.back()->name(), "', calling init");
#ifndef FUZZ_TESTING
        try {
#endif
            m_WindowStack.back()->init(true);
#ifndef FUZZ_TESTING
        } catch (std::exception& exception) {
            g_LogFile.error("interface", "Error when popping to window ", m_WindowStack.back()->name(), ":", exception.what());
            m_WindowStack.pop_back();
            PushError(exception.what());
        }
#endif
    } else {
        g_LogFile.info("interface", "Popped last window");
    }
}

void cWindowManager::PopToWindow(const std::string& window_name)
{
    g_LogFile.info("screens", "Pop to window: ", window_name);
    if (windows.find(window_name) == windows.end())                        //check the screen exists
    {
        g_LogFile.error("interface", "cWindowManager::Push: can't find window named '", window_name, "'");
        return;
    }

    m_TooltipTimer.Reset();
    m_FocusVisible = false;
    while (!m_WindowStack.empty() && m_WindowStack.back() != windows[window_name]) {
        m_WindowStack.pop_back();
    }

    if(m_WindowStack.empty()) {
        g_LogFile.info("screens", "Removed all windows and pushed ", window_name);
        m_WindowStack.push_back(windows.at(window_name));
    }

    m_WindowStack.back()->init(true);
}

bool cWindowManager::PostponeToMainThread(std::function<void()> action)
{
    if (std::this_thread::get_id() == m_MainThread) return false;
    std::lock_guard<std::mutex> lock(m_PostponedMutex);
    m_Postponed.push_back(std::move(action));
    return true;
}

void cWindowManager::RunPostponed()
{
    std::vector<std::function<void()>> actions;
    {
        std::lock_guard<std::mutex> lock(m_PostponedMutex);
        actions.swap(m_Postponed);
    }
    for (auto& action : actions) action();
}

void cWindowManager::UpdateCurrent()
{
    RunPostponed();
    if (!m_WindowStack.empty()) {
        m_WindowStack.back()->update();
    }
    if (IsHudShown()) {
        m_Hud->update();
    }
}

cInterfaceWindow* cWindowManager::BaseWindow() const
{
    for(auto it = m_WindowStack.rbegin(); it != m_WindowStack.rend(); ++it) {
        if(!(*it)->IsTransparent()) return it->get();
    }
    return m_WindowStack.empty() ? nullptr : m_WindowStack.front().get();
}

bool cWindowManager::IsHudShown() const
{
    cInterfaceWindow* base = BaseWindow();
    return m_Hud && base && base->HasHud();
}

bool cWindowManager::IsHudActive() const
{
    return m_Hud && !m_WindowStack.empty() && m_WindowStack.back()->HasHud();
}

bool cWindowManager::HudTakesMouseAt(int x, int y) const
{
    return IsHudActive() && (m_Hud->IsCapturingInput() || m_Hud->WantsMouseAt(x, y));
}

void cWindowManager::SetHud(std::shared_ptr<cInterfaceWindow> hud)
{
    m_Hud = std::move(hud);
    if(m_Hud) m_Hud->load(this);
}

cTheme& cWindowManager::EditTheme() { return *m_Theme; }

void cWindowManager::UpdateMouseMovement(int x, int y)
{
    m_MouseX = x;
    m_MouseY = y;
    if(IsHudActive()) {
        m_Hud->UpdateWindow(x, y);
        // while the HUD has a drop-down open, the screen below shows no hover
        if(m_Hud->IsCapturingInput()) return;
    }
    if(!m_WindowStack.empty())
        m_WindowStack.back()->UpdateWindow(x, y);
}

void cWindowManager::OnMouseLeave()
{
    m_MouseX = -1;
    m_MouseY = -1;
}

void cWindowManager::OnMouseClick(int x, int y, bool down)
{
    m_TooltipTimer.Dismiss();
    // using the mouse hides the focus ring, and takes the focus from buttons so that Enter does not press them
    if(down) {
        m_FocusVisible = false;
        if(!m_WindowStack.empty()) m_WindowStack.back()->ClearKeyboardOnlyFocus();
    }
    // a click on a toast closes it, and does not reach the window below
    int toast = ToastAt(x, y);
    if(down) {
        m_ClickOnToast = toast >= 0;
        if(m_ClickOnToast) return;
    } else if(m_ClickOnToast) {
        m_ClickOnToast = false;
        if(toast >= 0) {
            m_Toasts.Close(toast, SDL_GetTicks());
            if(m_ToastView) m_ToastRects = m_ToastView->Layout(m_Toasts.visible(), IsRightTaken());
        }
        return;
    }
    if(down) {
        m_ClickOnHud = HudTakesMouseAt(x, y);
    }
    if(m_ClickOnHud) {
        if(!down) m_ClickOnHud = false;
        // keep the HUD alive: a button on it may replace it
        auto hud = m_Hud;
        hud->MouseClick(x, y, down);
        return;
    }
    if(m_WindowStack.empty()) return;
    // keep the window alive: this may close it
    auto window = m_WindowStack.back();
    window->MouseClick(x, y, down);
}

void cWindowManager::OnMouseWheel(int x, int y, bool mouseWheelDown)
{
    m_TooltipTimer.Dismiss();
    if(HudTakesMouseAt(x, y)) {
        m_Hud->MouseWheel(x, y, mouseWheelDown);
        return;
    }
    if(m_WindowStack.empty()) return;
    // keep the window alive: this may close it
    auto window = m_WindowStack.back();
    window->MouseWheel(x, y, mouseWheelDown);
}

void cWindowManager::OnTextInput(const char* text) {
    if(m_WindowStack.empty()) return;
    // keep the window alive: this may close it
    auto window = m_WindowStack.back();
    window->TextInput(text);
}

cInterfaceWindow* cWindowManager::GetWindow(bool allow_modal)
{
    if(m_WindowStack.empty())
        return nullptr;
    return allow_modal ? m_WindowStack.back().get() : BaseWindow();
}

void cWindowManager::Draw()
{
    // figure out which windows to draw
    if(!m_WindowStack.empty()) {
        auto found = std::find_if_not(m_WindowStack.rbegin(), m_WindowStack.rend(),
                                      [](auto &w) { return w->IsTransparent(); });
        if(found == m_WindowStack.rend())
            --found;

        bool hud_drawn = false;
        while(true) {
            (*found)->Draw(*m_GFX);
            // the HUD belongs to its screen: dialogs and menus above the screen also cover the HUD
            if(!hud_drawn && m_Hud && (*found)->HasHud()) {
                m_Hud->Draw(*m_GFX);
                hud_drawn = true;
            }
            if(found == m_WindowStack.rbegin())
                break;
            --found;
        }
    }

    DrawFocusRing();
    DrawToasts();
    DrawTooltip();
}

void cWindowManager::DrawFocusRing()
{
    if(!m_FocusVisible || m_WindowStack.empty()) return;
    cUIWidget* focus = m_WindowStack.back()->GetFocusedWidget();
    if(!focus || focus->IsHidden()) return;
    // buttons have rounded corners; lists and text fields are nearly square
    const cNineSlice& ring = GetUIKit().get(focus->IsKeyboardOnlyFocus() ? "focus_ring_r8" : "focus_ring_r4");
    if(!ring) return;
    ring.Draw(focus->GetXPos(), focus->GetYPos(), focus->GetWidth(), focus->GetHeight(), GetTheme().ui_scale());
}

bool cWindowManager::HandleFocusKey(const sKeyPress& key)
{
    if(m_WindowStack.empty()) return false;
    // keep the window alive: pressing a button may close it
    auto window = m_WindowStack.back();
    cUIWidget* focus = window->GetFocusedWidget();
    bool usable = focus && !focus->IsHidden() && !focus->IsDisabled();

    if(key.sym == SDLK_TAB) {
        if(window->OnTabKey((key.mod & SDL_KMOD_SHIFT) != 0)) {
            m_FocusVisible = false;
            return true;
        }
        // the first Tab shows where the focus is, e.g. on the list a screen opened with; the next ones move it
        if(!(usable && !m_FocusVisible)) {
            window->TabFocus((key.mod & SDL_KMOD_SHIFT) != 0);
        }
        // focusing a text field with fixed options opens a choice window; that one shows no ring
        m_FocusVisible = !m_WindowStack.empty() && m_WindowStack.back() == window && window->GetFocusedWidget();
        return true;
    }

    bool activate_key = key.sym == SDLK_RETURN || key.sym == SDLK_KP_ENTER || key.sym == SDLK_SPACE;
    if(activate_key && m_FocusVisible && usable) {
        try {
            return focus->Activate();
        } catch (std::exception& exception) {
            g_LogFile.error("interface", "Error when pressing the focused widget: ", exception.what());
            PushError(exception.what());
            return true;
        }
    }
    return false;
}

int cWindowManager::ToastAt(int x, int y) const
{
    for(std::size_t i = 0; i < m_ToastRects.size(); ++i) {
        const SDL_Rect& r = m_ToastRects[i];
        if(x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) return static_cast<int>(i);
    }
    return -1;
}

void cWindowManager::DrawToasts()
{
    m_Toasts.Update(SDL_GetTicks(), m_MouseX >= 0 ? ToastAt(m_MouseX, m_MouseY) : -1);
    if(m_Toasts.num_visible() == 0) {
        m_ToastRects.clear();
        return;
    }
    if(!m_ToastView) {
        m_ToastView = std::make_unique<cToastView>(*m_GFX, *m_Theme, GetUIKit());
    }
    m_ToastRects = m_ToastView->Draw(m_Toasts.visible(), IsRightTaken());
}

void cWindowManager::PushToast(EToastKind kind, std::string title, std::string text)
{
    if (PostponeToMainThread([=] { PushToast(kind, title, text); })) return;

    g_LogFile.info("interface", "Toast: ", title, (text.empty() ? "" : " - "), text);
    sToast toast{kind, std::move(title), std::move(text)};
    m_ToastLog.Add(toast, m_ToastStamp ? m_ToastStamp() : std::string{});
    m_Toasts.Push(std::move(toast), SDL_GetTicks());
    // place it right away, so that it can be clicked before the next frame is drawn
    if(m_ToastView) m_ToastRects = m_ToastView->Layout(m_Toasts.visible(), IsRightTaken());
}

void cWindowManager::PushNotice(const std::string& message, int color)
{
    sToast toast = make_toast(toast_kind_from_color(color), message);
    if(toast.title.empty()) return;
    PushToast(toast.kind, std::move(toast.title), std::move(toast.text));
}

void cWindowManager::DismissToasts()
{
    m_Toasts.Clear();
    m_ToastRects.clear();
    m_ClickOnToast = false;
}

std::vector<sToast> cWindowManager::GetVisibleToasts() const
{
    return m_Toasts.visible();
}

sTooltipContent cWindowManager::GetVisibleTooltip()
{
    // look up the widget every frame, since widgets can appear, vanish or move without the mouse moving
    const cUIWidget* widget = nullptr;
    // something the screen draws itself, e.g. a building on the town map
    const void* custom = nullptr;
    sTooltipContent custom_content;
    if(!m_WindowStack.empty() && m_MouseX >= 0 && m_MouseY >= 0 && ToastAt(m_MouseX, m_MouseY) < 0) {
        if(HudTakesMouseAt(m_MouseX, m_MouseY)) {
            widget = m_Hud->GetTooltipWidgetAt(m_MouseX, m_MouseY);
        } else {
            widget = m_WindowStack.back()->GetTooltipWidgetAt(m_MouseX, m_MouseY);
            if(!widget && !m_WindowStack.back()->GetCustomTooltip(m_MouseX, m_MouseY, custom, custom_content)) {
                custom = nullptr;
            }
        }
    }
    auto now = SDL_GetTicks();
    m_TooltipTimer.Hover(widget ? static_cast<const void*>(widget) : custom, m_MouseX, m_MouseY, now);
    if(!m_TooltipTimer.IsVisible(now))
        return {};
    if(!widget)
        return custom ? custom_content : sTooltipContent{};
    return sTooltipContent{widget->GetTooltipTitle(), widget->GetTooltipBody(), widget->GetShortcutName()};
}

void cWindowManager::DrawTooltip()
{
    sTooltipContent content = GetVisibleTooltip();
    if(content.empty())
        return;
    if(!m_TooltipView) {
        m_TooltipView = std::make_unique<cTooltipView>(*m_GFX, *m_Theme, GetUIKit());
    }
    m_TooltipView->Draw(content, m_TooltipTimer.anchor_x(), m_TooltipTimer.anchor_y());
}

void cWindowManager::SetTooltipDelay(std::uint32_t delay_ms)
{
    m_TooltipTimer.SetDelay(delay_ms);
}

cUIKit& cWindowManager::GetUIKit()
{
    if(!m_UIKit) {
        m_UIKit = std::make_unique<cUIKit>(*m_GFX, *m_Theme);
    }
    return *m_UIKit;
}

void cWindowManager::OnKeyEvent(sKeyPress key, bool down)
{
    bool modifier = false;
    if(key.scancode == SDL_SCANCODE_RCTRL || key.scancode == SDL_SCANCODE_LCTRL) {
        m_IsCtrlHeld = down;
        modifier = true;
    } else if(key.scancode == SDL_SCANCODE_RSHIFT || key.scancode == SDL_SCANCODE_LSHIFT) {
        m_IsShiftHeld = down;
        modifier = true;
    }

    if(down) {
        // holding Ctrl or Shift keeps the tooltip, e.g. while reading "hold Ctrl to skip the save"
        if(!modifier) m_TooltipTimer.Dismiss();
        if(IsHudActive() && m_Hud->IsCapturingInput()) {
            auto hud = m_Hud;
            hud->OnKeyPress(key);
            return;
        }
        if(HandleFocusKey(key)) return;
        // keep the window alive: a key may close it
        auto window = m_WindowStack.empty() ? nullptr : m_WindowStack.back();
        if(!window) return;
        window->ResetKeyHandled();
        window->OnKeyPress(key);
        // keys that the screen does not use go to the HUD, e.g. N for Next Week
        if(!window->WasKeyHandled() && IsHudActive() && !m_WindowStack.empty() && m_WindowStack.back() == window) {
            auto hud = m_Hud;
            hud->OnKeyPress(key);
        }
    }
}

void cWindowManager::add_window(std::shared_ptr<cInterfaceWindow> win)
{
    win->load(this);
    std::string name = win->name();
    windows[std::move(name)] = std::move(win);
}

cBuilding * cWindowManager::GetActiveBuilding() const
{
    return m_ActiveBuilding;
}

void cWindowManager::SetActiveBuilding(cBuilding * building)
{
    m_ActiveBuilding = building;
}

void cWindowManager::PushDialog(sDialog dialog, std::function<void(int, const std::string&)> on_answer)
{
    auto window = GetModalWindow();
    // one that follows another does not slide in again
    dialog.follows = window->NumWidgets() > 0;
    if(dialog.picture.file.empty()) dialog.title = dialog.picture.name;
    if(dialog.title.empty()) {
        if(const auto screen = GetWindow(false)) dialog.title = screen->name();
    }
    window->AddWidget(std::make_unique<cDialog>(*this, window.get(), std::move(dialog), std::move(on_answer)));
}

void cWindowManager::InputInteger(std::function<void(int)> callback, int def_value, std::string prompt)
{
    sDialog dialog;
    dialog.kind = sDialog::NUMBER;
    dialog.text = prompt.empty() ? "Enter a number" : std::move(prompt);
    dialog.value = std::to_string(def_value);
    PushDialog(std::move(dialog), [callback = std::move(callback)](int, const std::string& value) {
        const long long number = std::strtoll(value.c_str(), nullptr, 10);
        if(callback) callback(static_cast<int>(std::max<long long>(INT_MIN, std::min<long long>(INT_MAX, number))));
    });
}

void cWindowManager::InputConfirm(std::function<void()> callback, std::string question, std::string yes, bool danger)
{
    sDialog dialog;
    dialog.kind = sDialog::CONFIRM;
    dialog.text = question.empty() ? "Are you sure?" : std::move(question);
    if(!yes.empty()) dialog.yes = std::move(yes);
    dialog.danger = danger;
    PushDialog(std::move(dialog), [callback = std::move(callback)](int, const std::string&) { if(callback) callback(); });
}

void cWindowManager::InputString(std::function<void(const std::string&)> callback, std::string def_value,
                                 std::string prompt)
{
    sDialog dialog;
    dialog.kind = sDialog::TEXT;
    dialog.text = prompt.empty() ? "Enter a text" : std::move(prompt);
    dialog.value = std::move(def_value);
    PushDialog(std::move(dialog), [callback = std::move(callback)](int, const std::string& value) { if(callback) callback(value); });
}

void cWindowManager::PushMessage(std::string text, int color, std::function<void()> callback, sDialogPicture picture)
{
    if(text.empty()) {
        return;
    }
    if (PostponeToMainThread([=] { PushMessage(text, color, callback, picture); })) return;

    sDialog dialog;
    dialog.kind = sDialog::MESSAGE;
    dialog.before = std::move(m_LastLine);
    m_LastLine.clear();
    dialog.text = std::move(text);
    dialog.color = color;
    dialog.picture = std::move(picture);
    PushDialog(std::move(dialog), [callback = std::move(callback)](int, const std::string&) { if(callback) callback(); });
}

void cWindowManager::InputChoice(std::string question, std::vector<std::string> options, std::function<void(int)> callback,
                                 sDialogPicture picture, int way_back)
{
    sDialog dialog;
    dialog.kind = sDialog::CHOICE;
    dialog.way_back = way_back;
    if(question.empty()) question = "What do you do?";
    if(m_LastLine.empty()) {
        dialog.text = std::move(question);
    } else {
        // the story can still be read while choosing how it goes on
        dialog.text = std::move(m_LastLine);
        dialog.question = std::move(question);
        m_LastLine.clear();
    }
    dialog.options = std::move(options);
    dialog.picture = std::move(picture);
    PushDialog(std::move(dialog), [callback = std::move(callback)](int option, const std::string&) { if(callback) callback(option); });
}

bool cWindowManager::IsRightTaken() const
{
    const auto dialog = GetDialog();
    return dialog && (dialog->content().kind == sDialog::MESSAGE || dialog->content().kind == sDialog::CHOICE) &&
           !dialog->IsLeft();
}

cDialog* cWindowManager::GetDialog() const
{
    if(m_WindowStack.empty()) return nullptr;
    auto modal = dynamic_cast<cModalWindow*>(m_WindowStack.back().get());
    return modal ? dynamic_cast<cDialog*>(modal->GetTop()) : nullptr;
}

void cWindowManager::AnswerDialog(std::string line, const std::function<void()>& callback)
{
    // a message or choice that the answer opens goes on from there
    m_LastLine = std::move(line);
    try {
        callback();
    } catch(...) {
        m_LastLine.clear();
        throw;
    }
    m_LastLine.clear();
}

void cWindowManager::CloseDialog(const cDialog& dialog)
{
    if(m_WindowStack.empty()) return;
    auto modal = std::dynamic_pointer_cast<cModalWindow>(m_WindowStack.back());
    // if others wait behind it, they are next
    if(modal && !modal->GetTop() && modal->Contains(dialog)) Pop();
}

std::shared_ptr<cRmlUi> cWindowManager::GetRmlUi()
{
    if(!m_RmlUi) m_RmlUi = std::make_shared<cRmlUi>(*m_GFX, *m_Theme);
    return m_RmlUi;
}

std::shared_ptr<sGirl> cWindowManager::GetActiveGirl() const
{
    if(m_GirlCycleList.empty() || m_SelectedGirlIndex == -1)
        return nullptr;
    return m_GirlCycleList.at(m_SelectedGirlIndex);
}

void cWindowManager::AddToCycleList(std::shared_ptr<sGirl> girl) {
    assert(girl);
    m_GirlCycleList.push_back(std::move(girl));
    if(m_SelectedGirlIndex == -1)
        m_SelectedGirlIndex = 0;
}

void cWindowManager::ResetCycleList() {
    m_GirlCycleList.clear();
    m_SelectedGirlIndex = -1;
}

void cWindowManager::CycleGirlsForward() {
    m_SelectedGirlIndex = (m_SelectedGirlIndex + 1) % (int)m_GirlCycleList.size();
}

void cWindowManager::CycleGirlsBackward() {
    m_SelectedGirlIndex = m_SelectedGirlIndex - 1;
    if(m_SelectedGirlIndex < 0) {
        m_SelectedGirlIndex = (int)m_GirlCycleList.size() - 1;
    }
}

void cWindowManager::PopAll() {
    g_LogFile.info("screens", "Pop all");
    m_TooltipTimer.Reset();
    m_FocusVisible = false;
    m_WindowStack.clear();
}

CGraphics& cWindowManager::GetGraphics()
{
    return *m_GFX;
}

std::shared_ptr<cModalWindow> cWindowManager::GetModalWindow() {
    // the stack is empty if no screen has been opened yet
    std::shared_ptr<cModalWindow> choice_window;
    if(!m_WindowStack.empty())
        choice_window = std::dynamic_pointer_cast<cModalWindow>(m_WindowStack.back());
    bool is_new = false;
    if(!choice_window) {
        is_new = true;
        choice_window = std::make_shared<cModalWindow>();
    }

    if(is_new) {
        choice_window->load(this);
        m_WindowStack.push_back(choice_window);
        try {
            m_WindowStack.back()->init(false);
        } catch (...) {
            g_LogFile.info("screens", "Failed to initialize choice window!");
            m_WindowStack.pop_back();
            throw;
        }
    }

    assert(choice_window);
    return std::move(choice_window);
}

void cWindowManager::EnableTextInput() {
    if(m_TextInputEnabled == 0)
        SDL_StartTextInput(GetGraphics().GetSdlWindow());
    m_TextInputEnabled += 1;
}

void cWindowManager::DisableTextInput() {
    m_TextInputEnabled -= 1;
    if(m_TextInputEnabled == 0)
        SDL_StopTextInput(GetGraphics().GetSdlWindow());
}

bool cWindowManager::IsCtrlHeld() const {
    return m_IsCtrlHeld;
}

bool cWindowManager::IsShiftHeld() const {
    return m_IsShiftHeld;
}

void cWindowManager::PushError(std::string text) {
    PushMessage(std::move(text), COLOR_WARNING);
}

bool cWindowManager::RemoveActiveGirlFromCycle() {
    if(m_GirlCycleList.empty()) {
        return false;
    }

    m_GirlCycleList.erase(m_GirlCycleList.begin() + m_SelectedGirlIndex);
    if(m_GirlCycleList.empty()) {
        return false;
    }

    if(m_SelectedGirlIndex >= m_GirlCycleList.size()) {
        m_SelectedGirlIndex = static_cast<int>(m_GirlCycleList.size()) - 1;
    }

    return true;
}

const cTheme& cWindowManager::GetTheme() const { return *m_Theme; }

// ---------------------------------------------------------------------------------------------------------------------

static std::unique_ptr<cWindowManager> WindowManager;

cWindowManager& window_manager()
{
    assert(WindowManager);
    return *WindowManager;
}

bool has_window_manager()
{
    return static_cast<bool>(WindowManager);
}

void InitInterface(CGraphics* g, std::unique_ptr<cTheme> theme) {
    assert(!WindowManager);
    WindowManager = std::make_unique<cWindowManager>(g, std::move(theme));
}

void ShutdownInterface()
{
    g_LogFile.info("interface", "Releasing Interface");
    WindowManager.reset();
}

// TODO this does not belong here
CGraphics& cUIWidget::GetGraphics()
{
    return m_Parent->GetGraphics();
}

const cTheme& cUIWidget::GetTheme() const {
    return window_manager().GetTheme();
}

cSurface cUIWidget::LoadUIImage(const std::string& dir, const std::string& filename, int width, int height) {
    return GetGraphics().LoadImage(GetTheme().get_image(dir, filename), width, height, true);
}

cInterfaceObject::cInterfaceObject() {
    g_LogFile.verbose("interface", "Create interface object ", this);
}

cInterfaceObject::~cInterfaceObject() {
    g_LogFile.verbose("interface", "Delete interface object ", this);
}
