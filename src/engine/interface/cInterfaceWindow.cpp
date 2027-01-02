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

#include "interface/cInterfaceWindow.h"
#include "interface/cWindowManager.h"
#include "CLog.h"

#include "widgets/cButton.h"
#include "widgets/cImageItem.h"
#include "widgets/cDialog.h"
#include "interface/CGraphics.h"
#include "interface/sColor.h"
#include <algorithm>
#include <cassert>
#include <utility>
#include "interface/cTheme.h"


cInterfaceWindow::~cInterfaceWindow() = default;

void cInterfaceWindow::load(cWindowManager* root) {
    assert(!m_WindowManager);
    m_WindowManager = root;
}

void cInterfaceWindow::set_name(std::string new_name) {
    if(m_WindowManager) {
        throw std::logic_error("Trying to change name of registered window.");
    }
    m_Name = std::move(new_name);
}

void cInterfaceWindow::UpdateWindow(int x, int y)
{
    for (auto & widget : m_Widgets) widget->OnMouseMove(x, y);
}

void cInterfaceWindow::MouseClick(int x, int y, bool down)
{
    // this method added to handle draggable objects
    /// If we are in fuzz-testing mode, don't do the try/catch, because we
    /// want the debugger to trigger in the original callstack, so we can
    /// pinpoint the problem
    #ifndef FUZZ_TESTING
    try {
    #endif
        for(auto& widget : m_Widgets)
            if(widget->OnMouseClick(x, y, down)) return;
        // nobody wanted to handle this click -> remove focus
        SetFocusTo(nullptr);
    #ifndef FUZZ_TESTING
    } catch (std::exception& exception) {
        g_LogFile.error("interface", "Error when handling MouseClick event at (", x, ", ", y,
                "): ", exception.what());
        push_error(exception.what());
    }
    #endif
}

void cInterfaceWindow::MouseWheel(int x, int y, bool down)
{
    try {
        for(auto& widget : m_Widgets)
            if(widget->OnMouseWheel(down, x, y, false)) return;

        // if nothing handles the mouse wheel, try the keyboard focused widget
        if(m_KeyboardFocusWidget && m_KeyboardFocusWidget->OnMouseWheel(down, x, y, true)) return;

    } catch (std::exception& exception) {
        g_LogFile.error("interface", "Error when handling MouseWheel event at (", x, ", ", y,
                "): ", exception.what());
        push_error(exception.what());
    }
}

void cInterfaceWindow::Reset()
{
    for (auto& widget : m_Widgets) {
        widget->Reset();
    }
}

void cInterfaceWindow::Draw(const CGraphics& gfx)
{
    for (auto& widget : m_Widgets) widget->Draw(gfx);
}

int
cInterfaceWindow::AddButton(const std::string& OffImage, const std::string& DisabledImage, const std::string& OnImage, int x, int y,
                            int width, int height)
{
    int ID = m_Widgets.size();

    // create button
    auto newButton = std::make_unique<cButton>(this, OffImage, DisabledImage, OnImage, ID, x + m_XPos, y + m_YPos,
            width, height);

    // Store button
    m_Widgets.push_back(std::move(newButton));
    return ID;
}

cUIWidget* cInterfaceWindow::GetWidget(int id)
{
    if (id == -1 || id >= m_Widgets.size()) return nullptr;
    return m_Widgets[id].get();
}

void cInterfaceWindow::SetWidgetTooltip(int id, std::string title, std::string body)
{
    if (auto widget = GetWidget(id)) {
        widget->SetTooltip(std::move(title), std::move(body));
    }
}

const cUIWidget* cInterfaceWindow::GetTooltipWidgetAt(int x, int y) const
{
    // widgets are drawn in order, so the last one is on top
    for (auto it = m_Widgets.rbegin(); it != m_Widgets.rend(); ++it) {
        const auto& widget = *it;
        if (widget->IsOver(x, y) && widget->HasTooltip()) {
            return widget.get();
        }
    }
    return nullptr;
}

cButton* cInterfaceWindow::GetButton(int id)
{
    if (id == -1) return nullptr;
    return dynamic_cast<cButton*>(m_Widgets.at(id).get());
}

void cInterfaceWindow::HideWidget(int id, bool hide)
{
    if (id == -1) return;
    m_Widgets.at(id)->SetHidden(hide);
}

int cInterfaceWindow::AddImage(const std::string& dir, const std::string& filename, int x, int y, int width, int height, int min_width, int min_height)
{
    // create image
    int id = m_Widgets.size();
    auto newImage = std::make_unique<cImageItem>(this, id, x + m_XPos, y + m_YPos, width, height,
                                                 min_width, min_height);
    newImage->SetThemeImage(dir, filename);

    // Store button
    m_Widgets.push_back(std::move(newImage));
    return id;
}

cImageItem* cInterfaceWindow::GetImage(int id)
{
    if (id == -1) return nullptr;
    return dynamic_cast<cImageItem*>(m_Widgets[id].get());
}


void cInterfaceWindow::DisableWidget(int id, bool disable)
{
    if (id>-1)
        m_Widgets.at(id)->SetDisabled(disable);
}

void cInterfaceWindow::SetButtonCallback(int id, std::function<void()> cb) {
    if (id > -1)
        GetButton(id)->SetCallback(std::move(cb));
}

void cInterfaceWindow::ClearKeyboardOnlyFocus()
{
    if(m_KeyboardFocusWidget && m_KeyboardFocusWidget->IsKeyboardOnlyFocus())
        SetFocusTo(nullptr);
}

bool cInterfaceWindow::SetFocusTo(cUIWidget* widget)
{
    // three scenarios: 1) widget is nullptr -- we reset the focus
    // 2) widget cannot be focused
    // 3) widget can be focused
    if(widget != m_KeyboardFocusWidget) {
        if(widget)
            if(!widget->SetFocus(true)) {
                // cannot be focused. In that case, nothing happens
                return false;
            }

        if(m_KeyboardFocusWidget)
            m_KeyboardFocusWidget->SetFocus(false);

        m_KeyboardFocusWidget = widget;
        return true;
    }
    return true;
}

cWindowManager& cInterfaceWindow::window_manager() const
{
    return *m_WindowManager;
}

void cInterfaceWindow::push_window(const std::string& name) const {
    window_manager().push(name);
}

void cInterfaceWindow::replace_window(const std::string& name) const {
    window_manager().replace(name);
}

void cInterfaceWindow::pop_window() const
{
    window_manager().Pop();
}

void cInterfaceWindow::update()
{
    process();
}

bool cInterfaceWindow::HandleKeyCallback(sKeyPress keysym)
{
    auto callback = m_KeyCallbacks.find(keysym.sym);
    if(callback == m_KeyCallbacks.end()) return false;
    m_KeyHandled = true;
    callback->second();
    return true;
}

void cInterfaceWindow::OnKeyPress(sKeyPress keysym)
{
    try {
        if(HandleKeyCallback(keysym)) return;

        if(m_KeyboardFocusWidget) {
            if(m_KeyboardFocusWidget->OnKeyPress(keysym)) { m_KeyHandled = true; return; }
        }

        for(auto& wdg : m_Widgets) {
            if(wdg->OnKeyPress(keysym)) { m_KeyHandled = true; return; }
        }
    } catch (std::exception& exception) {
        g_LogFile.error("interface", "Error when handling KeyPress event of key ", keysym.sym,
                ": ", exception.what());
        push_error(exception.what());
    }
}

void cInterfaceWindow::TextInput(const char* ip) {
    if(m_KeyboardFocusWidget) {
        m_KeyboardFocusWidget->OnTextInput(ip);
    }
}

void cInterfaceWindow::pop_to_window(const std::string& target) const
{
    window_manager().PopToWindow(target);
}

void cInterfaceWindow::input_integer(std::function<void(int)> callback, int def_value, std::string prompt)
{
    window_manager().InputInteger(std::move(callback), def_value, std::move(prompt));
}

void cInterfaceWindow::input_confirm(std::function<void()> callback, std::string question, std::string yes, bool danger)
{
    window_manager().InputConfirm(std::move(callback), std::move(question), std::move(yes), danger);
}

void cInterfaceWindow::input_string(std::function<void(const std::string&)> callback, std::string def_value, std::string prompt)
{
    window_manager().InputString(std::move(callback), std::move(def_value), std::move(prompt));
}

void cInterfaceWindow::input_choice(std::string question, std::vector<std::string> options, std::function<void(int)> callback)
{
    window_manager().InputChoice(std::move(question), std::move(options), std::move(callback));
}

void cInterfaceWindow::SetButtonHotKey(int id, SDL_Keycode key)
{
    if(id > -1) {
        GetButton(id)->SetHotKey(key);
    }
}

void cInterfaceWindow::push_message(std::string text, int color)
{
    window_manager().PushMessage(std::move(text), color);
}

void cInterfaceWindow::push_notice(const std::string& text, int color)
{
    window_manager().PushNotice(text, color);
}

void cInterfaceWindow::push_error(std::string text) {
    window_manager().PushError(std::move(text));
}

std::vector<std::size_t> reading_order(const std::vector<SDL_Rect>& rects)
{
    std::vector<std::size_t> by_top(rects.size());
    for(std::size_t i = 0; i < rects.size(); ++i) by_top[i] = i;
    std::stable_sort(by_top.begin(), by_top.end(), [&](std::size_t a, std::size_t b) {
        if(rects[a].y != rects[b].y) return rects[a].y < rects[b].y;
        return rects[a].x < rects[b].x;
    });

    std::vector<std::size_t> order;
    order.reserve(rects.size());
    std::size_t row_start = 0;
    while(row_start < by_top.size()) {
        const SDL_Rect& first = rects[by_top[row_start]];
        std::size_t row_end = row_start + 1;
        while(row_end < by_top.size() && rects[by_top[row_end]].y < first.y + std::max(1, first.h / 2)) {
            ++row_end;
        }
        std::stable_sort(by_top.begin() + row_start, by_top.begin() + row_end,
                         [&](std::size_t a, std::size_t b) { return rects[a].x < rects[b].x; });
        order.insert(order.end(), by_top.begin() + row_start, by_top.begin() + row_end);
        row_start = row_end;
    }
    return order;
}

void cInterfaceWindow::TabFocus(bool backwards)
{
    // only widgets that can take the focus count for the rows, so that a large picture does not make one row of
    // everything next to it
    std::vector<cUIWidget*> candidates;
    std::vector<SDL_Rect> rects;
    for(auto& widget : m_Widgets) {
        if(!widget->CanTakeFocus()) continue;
        candidates.push_back(widget.get());
        rects.push_back(SDL_Rect{widget->GetXPos(), widget->GetYPos(), widget->GetWidth(), widget->GetHeight()});
    }
    auto order = reading_order(rects);

    // where the focus is now. Without one, start before the first widget (or after the last one when going back).
    const std::size_t count = order.size();
    std::size_t current = count;
    for(std::size_t i = 0; i < count; ++i) {
        if(candidates[order[i]] == m_KeyboardFocusWidget) {
            current = i;
            break;
        }
    }

    for(std::size_t step = 1; step <= count; ++step) {
        std::size_t index;
        if(current == count) {
            index = backwards ? count - step : step - 1;
        } else {
            index = backwards ? (current + count - step) % count : (current + step) % count;
        }
        cUIWidget* widget = candidates[order[index]];
        if(widget->IsHidden() || widget->IsDisabled())
            continue;
        if(widget == m_KeyboardFocusWidget || SetFocusTo(widget))
            return;
    }
}

void cInterfaceWindow::AddKeyCallback(SDL_Keycode key, std::function<void()> callback)
{
    m_KeyCallbacks.emplace(key, std::move(callback));
}

void cInterfaceWindow::AddWidget(std::unique_ptr<cUIWidget> wdg) {
    m_Widgets.push_back(std::move(wdg));
}

CGraphics& cInterfaceWindow::GetGraphics() {
    return window_manager().GetGraphics();
}

cInterfaceWindow::cInterfaceWindow(std::string name) : m_Name(std::move(name)) {

}

bool cInterfaceWindow::is_ctrl_held() const {
    return window_manager().IsCtrlHeld();
}

std::size_t cInterfaceWindow::NumWidgets() const {
    return m_Widgets.size();
}

void cModalWindow::process() {
    if(!m_Widgets.empty()) {
        if(m_Widgets.front()->IsDisabled()) {
            m_Widgets.erase(m_Widgets.begin());
        }
    } else {
        pop_window();
    }
}

void cModalWindow::Draw(const CGraphics& gfx)
{
    // one that was just answered is still there, but the next one is shown at once
    if(auto top = GetTop()) top->Draw(gfx);
}

cUIWidget* cModalWindow::GetTop() const
{
    for(auto& widget : m_Widgets) if(!widget->IsDisabled()) return widget.get();
    return nullptr;
}

bool cModalWindow::Contains(const cUIWidget& widget) const
{
    return std::any_of(m_Widgets.begin(), m_Widgets.end(), [&](auto& w) { return w.get() == &widget; });
}

void cModalWindow::on_top(const std::function<bool(cUIWidget&)>& handle)
{
    auto top = GetTop();
    if(!top) return;
    try {
        // what it does may open another dialog here; the widget itself stays where it is
        if(handle(*top)) MarkKeyHandled();
    } catch (std::exception& exception) {
        g_LogFile.error("interface", "Error in a dialog: ", exception.what());
        push_error(exception.what());
    }
}

void cModalWindow::MouseClick(int x, int y, bool down)
{
    on_top([&](cUIWidget& widget) { widget.OnMouseClick(x, y, down); return false; });
}

void cModalWindow::MouseWheel(int x, int y, bool down)
{
    on_top([&](cUIWidget& widget) { widget.OnMouseWheel(down, x, y, false); return false; });
}

void cModalWindow::OnKeyPress(sKeyPress keysym)
{
    on_top([&](cUIWidget& widget) { return HandleKeyCallback(keysym) || widget.OnKeyPress(keysym); });
}

void cModalWindow::UpdateWindow(int x, int y)
{
    on_top([&](cUIWidget& widget) { widget.OnMouseMove(x, y); return false; });
}

void cModalWindow::TextInput(const char* text)
{
    on_top([&](cUIWidget& widget) { widget.OnTextInput(text); return false; });
}

bool cModalWindow::OnTabKey(bool backwards)
{
    auto dialog = dynamic_cast<cDialog*>(GetTop());
    return dialog && dialog->OnTab(backwards);
}

cModalWindow::cModalWindow() : cInterfaceWindow("ModalWindow") {

}
