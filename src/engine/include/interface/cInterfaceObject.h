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
#ifndef __CINTERFACEOBJECT_H
#define __CINTERFACEOBJECT_H

#include "interface/KeyPress.h"
#include <string>
#include <memory>
#include <functional>
#include <SDL3/SDL_keyboard.h>
#include "interface/fwd.hpp"

class cInterfaceObject
{
public:
    cInterfaceObject();
    virtual ~cInterfaceObject();
    void SetPosition(int x, int y, int width, int height) {m_XPos = x; m_YPos = y; m_Width = width; m_Height = height;}
    virtual void Draw(const CGraphics& gfx) {};
    int GetXPos() const { return m_XPos; }
    int GetYPos() const { return m_YPos; }
    int GetWidth() const { return m_Width; }
    int GetHeight() const { return m_Height; }

protected:
    // a window that never gets a position (such as cModalWindow) adds its widgets at an offset of 0
    int m_XPos = 0;
    int m_YPos = 0;
    int m_Width = -1;
    int m_Height = -1;
};

/*
 * Common code for the different UI Widgets
 */
class cUIWidget: public cInterfaceObject
{
public:
    cUIWidget(int id, int x, int y, int width, int height, cInterfaceWindow* parent) : m_ID(id), m_Parent(parent) {
        SetPosition(x, y, width, height);
    }

    // Hiding
    void hide()        { SetHidden(true); }
    void unhide()    { SetHidden(false); }
    virtual void SetHidden(bool mode) { m_Hidden = mode; }
    bool IsHidden() const { return m_Hidden; }

    // Disabling
    virtual void SetDisabled(bool disabled) { m_Disabled = disabled; }
    bool IsDisabled() const { return m_Disabled; }

    // Focus
    bool SetFocus(bool focus) { if(HandleSetFocus(focus)) {m_HasFocus = focus; return true;} return false; }
    bool HasFocus() const { return m_HasFocus; }
    /// Whether the widget can take the keyboard focus at all, e.g. buttons and lists but not texts and images.
    virtual bool CanTakeFocus() const { return false; }
    /// Widgets such as buttons get the keyboard focus only from Tab: opening a window does not give it to them, and
    /// a mouse click takes it away. Lists, text fields and sliders keep it, because they take the arrow keys or text.
    virtual bool IsKeyboardOnlyFocus() const { return false; }
    /// Does what a click does, for Enter and Space on the focused widget. Returns false if the widget has no such action.
    virtual bool Activate() { return false; }

    // Tooltip
    /// Sets the text shown when the mouse rests on this widget: `title` is one short line, `body` may be longer.
    void SetTooltip(std::string title, std::string body = {}) {
        m_TooltipTitle = std::move(title);
        m_TooltipBody = std::move(body);
    }
    const std::string& GetTooltipTitle() const { return m_TooltipTitle; }
    const std::string& GetTooltipBody() const { return m_TooltipBody; }
    /// Name of the key that does the same as this widget, shown in its tooltip. Empty if there is no such key.
    virtual std::string GetShortcutName() const { return m_ShortcutHint; }
    /// Sets the key name shown in the tooltip, for keys that the window handles instead of the widget.
    void SetShortcutHint(std::string key) { m_ShortcutHint = std::move(key); }
    /// A widget has a tooltip if it has a text or a keyboard shortcut to show.
    bool HasTooltip() const {
        return !m_TooltipTitle.empty() || !m_TooltipBody.empty() || !GetShortcutName().empty();
    }

    const cTheme& GetTheme() const;

    cInterfaceWindow* GetParent() const { return m_Parent; }
    CGraphics& GetGraphics();

    void Draw(const CGraphics& gfx) final {
        if(!m_Hidden)
            DrawWidget(gfx);
    }

    int get_id() const { return m_ID; }

    virtual void Reset() { };

    // interactions
    virtual bool IsOver(int x, int y) const {
        if(m_Hidden) return false;
        return x > m_XPos && y > m_YPos && x < m_XPos + m_Width && y < m_YPos + m_Height;
    }

    bool OnMouseClick(int x, int y, bool press) {
        if(m_Disabled || !IsOver(x, y)) return false;
        return HandleClick(x, y, press);
    }

    void OnMouseMove(int x, int y) {
        if(!m_Disabled) {
            HandleMouseMove(IsOver(x, y), x, y);
        }
    }

    void OnTextInput(const char* ip) {
        if(!m_Disabled) {
            HandleTextInput(ip);
        }
    }

    /// force: This is true if the even should be handled even if the mouse is not over the widget
    bool OnMouseWheel(bool down, int x, int y, bool force)
    {
        if(m_Disabled|| (!IsOver(x, y) && !force)) return false;
        return HandleMouseWheel(down);
    }

    bool OnKeyPress(sKeyPress keysym) {
        if(m_Disabled) return false;
        return HandleKeyPress(keysym);
    }

protected:
    cSurface LoadUIImage(const std::string& dir, const std::string& filename, int width, int height);

private:
    int m_ID;
    bool m_Hidden = false;
    bool m_Disabled = false;
    bool m_HasFocus = false;
    cInterfaceWindow* m_Parent = nullptr;
    std::string m_TooltipTitle;
    std::string m_TooltipBody;
    std::string m_ShortcutHint;

    virtual void DrawWidget(const CGraphics& gfx) = 0;
    virtual bool HandleClick(int x, int y, bool press) { return false; }
    virtual void HandleMouseMove(bool over, int x, int y) { };
    virtual bool HandleKeyPress(sKeyPress sym) { return false; };
    virtual bool HandleMouseWheel(bool down)    { return false; }
    virtual bool HandleSetFocus(bool focus) { return false; }
    virtual void HandleTextInput(const char* t) { }
};

#endif
