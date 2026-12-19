/*
 * Copyright 2009-2023, The Pink Petal Development Team.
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

#ifndef __CBUTTON_H
#define __CBUTTON_H

#include <string>
#include <memory>
#include <functional>

#include "interface/cInterfaceObject.h"
#include "interface/cSurface.h"

/// The look of a button of the new interface, from the UI kit (see Themes/Default/Kit/kit.xml).
enum class EButtonStyle {
    PRIMARY,      ///< the main action of a screen: brass, dark label
    SECONDARY,    ///< everything else
    DANGER,       ///< actions that hurt or cannot be undone: red
    GHOST,        ///< no box until the mouse is over it
    NAV           ///< a navigation item or toggle: no box until hovered; the selected one is underlined in brass
};

/// Reads "primary", "secondary", "danger", "ghost" or "nav" (any case). Anything else gives SECONDARY.
EButtonStyle button_style_from_string(const std::string& name);
const char* button_style_name(EButtonStyle style);

/// The three heights of the kit's buttons, in layout pixels: S 32, M 40, L 48.
enum class EButtonSize { S, M, L };
int button_height(EButtonSize size);
/// The largest kit size whose height, scaled by `scale`, fits into `widget_height` screen pixels; S if none fits.
EButtonSize button_size_for(int widget_height, float scale);

class cButton : public cUIWidget
{
public:
    cButton(cInterfaceWindow* parent, const std::string& OffImage, const std::string& DisabledImage, const std::string& OnImage, int ID,
            int x, int y, int width, int height);
    ~cButton() override;

    bool HandleClick(int x, int y, bool press) override;
    void HandleMouseMove(bool over, int x, int y) override;
    bool HandleKeyPress(SDL_Keysym key) override;

    void SetDisabled(bool disable) override;
    void DrawWidget(const CGraphics& gfx) override;

    void SetCallback(std::function<void()>);
    void SetHotKey(SDL_Keycode key);
    std::string GetShortcutName() const override;
    bool CanTakeFocus() const override { return true; }
    bool IsKeyboardOnlyFocus() const override { return true; }
    bool Activate() override;

    void SetImages(const std::string& OffImage, const std::string& DisabledImage, const std::string& OnImage);
    void SetImages(const std::string& base_name);

    /// Makes this a button of the new interface: a box from the UI kit with an icon (a name from KitIcons, may be
    /// empty) and a label drawn with the UI font. Replaces the images of the button.
    void SetLabel(std::string label, std::string icon = {}, EButtonStyle style = EButtonStyle::SECONDARY);
    /// Puts the icon after the label instead of before it, e.g. for "Next".
    void SetIconAfterLabel(bool after) { m_IconAfterLabel = after; }
    const std::string& GetLabel() const { return m_Label; }
    const std::string& GetIcon() const { return m_Icon; }
    EButtonStyle GetStyle() const { return m_Style; }
    /// True if the button is drawn from the UI kit, false if it uses images.
    bool IsKitButton() const { return !m_Label.empty() || !m_Icon.empty(); }
    bool IsPressed() const { return m_Pressed; }
    bool IsHovered() const { return m_Hover; }
    /// For NAV buttons: marks the current page or the active toggle.
    void SetSelected(bool selected) { m_Selected = selected; }
    bool IsSelected() const { return m_Selected; }

private:
    cSurface m_OffImage;
    cSurface m_DisabledImage;
    cSurface m_OnImage;
    std::function<void()> m_Callback;
    SDL_Keycode m_HotKey = SDLK_UNKNOWN;

    cSurface* m_CurrImage;

    // the new interface
    std::string m_Label;
    std::string m_Icon;
    EButtonStyle m_Style = EButtonStyle::SECONDARY;
    bool m_IconAfterLabel = false;
    bool m_Hover = false;
    bool m_Pressed = false;
    bool m_Selected = false;
    // the label, rendered in white and tinted when drawn; rendered again when the font size changes
    cSurface m_LabelSurface;
    int m_LabelFontSize = -1;
    void DrawKitButton();
    const cSurface& RenderLabel(int font_size);

    bool HandleSetFocus(bool focus) override { return true; }
};


#endif
