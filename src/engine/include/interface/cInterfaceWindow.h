/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Devloment Team are defined as the game's coders 
 * who meet on http://pinkpetal.org     // old site: http://pinkpetal .co.cc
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
#ifndef __CINTERFACEWINDOW_H
#define __CINTERFACEWINDOW_H

#include "interface/cInterfaceObject.h"
#include "interface/constants.h"
#include <vector>
#include <functional>
#include <map>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_video.h>
#include "interface/cSurface.h"
#include <stack>

class cImageItem;
class cButton;
class cWindowManager;
class sGirl;
class cBuilding;
struct sTooltipContent;

/// The order in which Tab visits widgets: rows from top to bottom, and left to right within a row. A widget is in the
/// row of the topmost widget of that row if its top edge is less than half the height of that widget below it.
std::vector<std::size_t> reading_order(const std::vector<SDL_Rect>& rects);

class cInterfaceWindow : public cInterfaceObject
{
public:
    explicit cInterfaceWindow(std::string name);
    ~cInterfaceWindow() override;

    const std::string& name() const { return m_Name; }
    /// sets the name of this window. only valid before it has been registered with the window manager
    void set_name(std::string new_name);

    virtual void UpdateWindow(int x, int y);
    virtual void MouseClick(int x, int y, bool down);
    virtual void MouseWheel(int x, int y, bool down = false);
    virtual void TextInput(const char* text);
    void Draw(const CGraphics& gfx) override;
    /// TODO make this non-virtual
    virtual void OnKeyPress(sKeyPress keysym);
    /// Whether the last call of OnKeyPress found a key callback or widget for the key. Screens that override
    /// OnKeyPress and handle a key themselves without calling the base version leave it false.
    bool WasKeyHandled() const { return m_KeyHandled; }
    void ResetKeyHandled() { m_KeyHandled = false; }
protected:
    /// For screens that handle a key in their own OnKeyPress: the key does not go on to the HUD.
    void MarkKeyHandled() { m_KeyHandled = true; }
    /// Does what the window itself does on this key; false if that is nothing.
    bool HandleKeyCallback(sKeyPress keysym);
public:

    /// Whether the HUD bar is shown above this window. Such a window is laid out below the bar. Set before loading.
    bool HasHud() const { return m_HasHud; }
    void SetHasHud(bool has_hud) { m_HasHud = has_hud; }

    /// For a window that is shown together with another one (the HUD): whether it takes the mouse at (x, y)
    /// instead of the window below. While it captures input (e.g. an open drop-down), it takes the mouse
    /// everywhere and gets the keys first.
    virtual bool WantsMouseAt(int x, int y) const { return false; }
    virtual bool IsCapturingInput() const { return false; }

    /// A tooltip for something that the window draws itself rather than as a widget, such as a building on the town
    /// map. Only asked where no widget has a tooltip. `key` names the thing under the mouse, so that the tooltip waits
    /// again when the mouse moves to another one. Returns false if there is nothing at (x, y).
    virtual bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const { return false; }

    /// For a window where Tab goes through things that it draws itself, such as the buildings on the town map,
    /// instead of moving the focus between its widgets. Returns true if it used the key.
    virtual bool OnTabKey(bool backwards) { return false; }

    void Reset();

    void HideWidget(int id, bool hide);
    void DisableWidget(int id, bool disable);
    void DisableWidget(int id){ DisableWidget(id, true);}
    void EnableWidget(int id){ DisableWidget(id, false);}
    void AddWidget(std::unique_ptr<cUIWidget> widget);

    cUIWidget* GetWidget(int id);
    std::size_t NumWidgets() const;

    // Tooltips
    /// Sets the tooltip of widget `id`. Does nothing if there is no such widget.
    void SetWidgetTooltip(int id, std::string title, std::string body = {});
    /// The topmost visible widget at (x, y) that has a tooltip, or nullptr.
    const cUIWidget* GetTooltipWidgetAt(int x, int y) const;

    // Buttons
    int AddButton(const std::string& OffImage, const std::string& DisabledImage, const std::string& OnImage,
                  int x, int y, int width, int height);
    void SetButtonCallback(int id, std::function<void()>);
    void SetButtonHotKey(int id, SDL_Keycode key);
    cButton* GetButton(int id);

    // Images
    int AddImage(const std::string& dir, const std::string& filename, int x, int y, int width, int height, int min_width, int min_height);
    cImageItem* GetImage(int id);

    bool SetFocusTo(cUIWidget* widget);
    /// Moves the keyboard focus to the next (or previous) visible, enabled widget that can take it, in reading order.
    void TabFocus(bool backwards = false);
    cUIWidget* GetFocusedWidget() const { return m_KeyboardFocusWidget; }
    /// Removes the focus from a widget that only gets it from the keyboard (see cUIWidget::IsKeyboardOnlyFocus).
    void ClearKeyboardOnlyFocus();

    void update();
    virtual void process() = 0;
    virtual void init(bool back) {};
    virtual bool IsTransparent() const { return false; }

    void AddKeyCallback(SDL_Keycode key, std::function<void()> callback);

    void push_message(std::string text, int color);
    void push_error(std::string text);
    /// Short feedback that needs no answer, shown as a toast. The first line is the title.
    void push_notice(const std::string& text, int color);

    // initialize the window
    virtual void load(cWindowManager* root);

    CGraphics& GetGraphics();

protected:
    std::vector<std::unique_ptr<cUIWidget>> m_Widgets;
    cUIWidget* m_KeyboardFocusWidget = nullptr;

    std::map<SDL_Keycode, std::function<void()>> m_KeyCallbacks;

    // For interacting with the window manager
    cWindowManager& window_manager() const;
    void push_window(const std::string& name) const;
    void replace_window(const std::string& name) const;
    void pop_window() const;
    void pop_to_window(const std::string& target) const;

    bool is_ctrl_held() const;

    // input handling
    void input_integer(std::function<void(int)> callback, int def_value=0, std::string prompt={});
    void input_confirm(std::function<void()> callback, std::string question={}, std::string yes={}, bool danger=false);
    void input_string(std::function<void(const std::string&)> callback, std::string def_value={}, std::string prompt={});
    void input_choice(std::string question, std::vector<std::string> options, std::function<void(int)> callback);
private:
    cWindowManager* m_WindowManager = nullptr;
    bool m_KeyHandled = false;
    bool m_HasHud = false;

    std::string m_Name;     // name of the window
};

class cModalWindow : public cInterfaceWindow {
public:
    cModalWindow();
    bool IsTransparent() const override { return true; }
    void process() override;
    void Draw(const CGraphics& gfx) override;
    /// Only the dialog on top gets the keys and the mouse. Those behind it are not drawn yet, and must not be answered.
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void OnKeyPress(sKeyPress keysym) override;
    void UpdateWindow(int x, int y) override;
    void TextInput(const char* text) override;
    bool OnTabKey(bool backwards) override;
    /// The first dialog that has not been answered yet, or nullptr.
    cUIWidget* GetTop() const;
    bool Contains(const cUIWidget& widget) const;
private:
    void on_top(const std::function<bool(cUIWidget&)>& handle);
};

#endif
