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

#include "include/widgets/cButton.h"
#include "interface/cSurface.h"
#include "interface/CGraphics.h"
#include "interface/cFont.h"
#include "interface/cTheme.h"
#include "interface/cNineSlice.h"
#include "interface/cWindowManager.h"
#include "interface/sColor.h"
#include <algorithm>
#include <cctype>

namespace {
    // sizes of the kit, in layout pixels (1920x1080)
    constexpr int FONT_SIZE[] = {14, 15, 16};      // S, M, L
    constexpr int MIN_FONT_SIZE = 11;
    constexpr int ICON_SIZE[] = {16, 20, 20};
    constexpr int ICON_ONLY_SIZE[] = {20, 24, 24};     // a button without a label shows a larger icon
    constexpr int PADDING[] = {10, 14, 16};
    constexpr int GAP = 6;

    const sColor LABEL_COLOR{0xF2, 0xEC, 0xE4};
    const sColor PRIMARY_LABEL_COLOR{0x14, 0x11, 0x1A};
    const sColor DISABLED_LABEL_COLOR{0x9A, 0x8F, 0xA5};
    const sColor NAV_LABEL_COLOR{0xB9, 0xAF, 0xC2};
    const sColor SELECTED_LABEL_COLOR{0xD9, 0xA4, 0x41};
    constexpr int HUD_HEIGHT = 56;      // nav items in the HUD bar fill its height

    int index(EButtonSize size) { return static_cast<int>(size); }
    const char* size_suffix(EButtonSize size) {
        switch (size) {
            case EButtonSize::S: return "s";
            case EButtonSize::M: return "m";
            default:             return "l";
        }
    }
}

EButtonStyle button_style_from_string(const std::string& name) {
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return std::tolower(c); });
    if (lower == "primary") return EButtonStyle::PRIMARY;
    if (lower == "danger")  return EButtonStyle::DANGER;
    if (lower == "ghost")   return EButtonStyle::GHOST;
    if (lower == "nav")     return EButtonStyle::NAV;
    return EButtonStyle::SECONDARY;
}

const char* button_style_name(EButtonStyle style) {
    switch (style) {
        case EButtonStyle::PRIMARY: return "primary";
        case EButtonStyle::DANGER:  return "danger";
        case EButtonStyle::GHOST:   return "ghost";
        case EButtonStyle::NAV:     return "nav";
        default:                    return "secondary";
    }
}

int button_height(EButtonSize size) {
    switch (size) {
        case EButtonSize::S: return 32;
        case EButtonSize::M: return 40;
        default:             return 48;
    }
}

EButtonSize button_size_for(int widget_height, float scale) {
    for (EButtonSize size : {EButtonSize::L, EButtonSize::M}) {
        if (static_cast<int>(button_height(size) * scale + 0.5f) <= widget_height) return size;
    }
    return EButtonSize::S;
}

cButton::~cButton() = default;

void cButton::DrawWidget(const CGraphics& gfx)
{
    if (IsKitButton()) {
        DrawKitButton();
        return;
    }
    if (m_CurrImage && *m_CurrImage)
    {
        m_CurrImage->DrawSurface(m_XPos, m_YPos);
    }
}

cButton::cButton(cInterfaceWindow* parent, const std::string& OffImage, const std::string& DisabledImage,
        const std::string& OnImage, int ID, int x, int y, int width, int height):
    cUIWidget(ID, x, y, width, height, parent)
{
    SetImages(OffImage, DisabledImage, OnImage);
    m_CurrImage = &m_OffImage;
}

void cButton::SetImages(const std::string& base_name) {
    std::string on = base_name + "On.png";
    std::string off = base_name + "Off.png";
    std::string disabled = base_name + "Disabled.png";
    SetImages(off, disabled, on);
}


void cButton::SetImages(const std::string& OffImage, const std::string& DisabledImage, const std::string& OnImage) {
    // images replace the look of the new interface
    m_Label.clear();
    m_Icon.clear();
    // a button of the new interface is created without images
    if (OffImage.empty()) return;
    m_OffImage = LoadUIImage("Buttons", OffImage, m_Width, m_Height);

    if (!DisabledImage.empty()) {
        m_DisabledImage = LoadUIImage("Buttons", DisabledImage, m_Width, m_Height);
    }

    if (!OnImage.empty()) {
        m_OnImage = LoadUIImage("Buttons", OnImage, m_Width, m_Height);
    } else {
        m_OnImage = m_OffImage;
    }
}

void cButton::SetDisabled(bool disable)
{
    cUIWidget::SetDisabled(disable);
    m_CurrImage = disable ? &m_DisabledImage : &m_OffImage;
    m_Pressed = false;
    if (disable) m_Hover = false;
}

void cButton::SetLabel(std::string label, std::string icon, EButtonStyle style)
{
    m_Label = std::move(label);
    m_Icon = std::move(icon);
    m_Style = style;
    m_LabelSurface = cSurface();
    m_LabelFontSize = -1;
}

const cSurface& cButton::RenderLabel(int font_size)
{
    if (font_size != m_LabelFontSize) {
        cFont font = GetGraphics().LoadFont(GetTheme().ui_font(EFontWeight::SEMIBOLD), font_size);
        font.SetColor(sColor(255, 255, 255));
        m_LabelSurface = font.RenderText(m_Label);
        m_LabelFontSize = font_size;
    }
    return m_LabelSurface;
}

void cButton::DrawKitButton()
{
    const cTheme& theme = GetTheme();
    cUIKit& kit = window_manager().GetUIKit();
    const float scale = theme.ui_scale();
    const EButtonSize size = button_size_for(m_Height, scale);

    // the box has the height of the kit size and the width of the widget, centred in the widget
    int box_h = std::min(m_Height, theme.ui_px(button_height(size)));
    int box_y = m_YPos + (m_Height - box_h) / 2;
    const char* state = IsDisabled() ? "disabled" : m_Pressed ? "pressed" : m_Hover ? "hover" : "normal";
    if (m_Style == EButtonStyle::NAV) {
        // nav items have a box only when hovered or selected; in the HUD it fills the bar's height
        bool hud = m_Height >= theme.ui_px(HUD_HEIGHT) - 1;
        if (hud) { box_h = m_Height; box_y = m_YPos; }
        const char* nav_state = m_Selected ? "active" : (!IsDisabled() && (m_Hover || m_Pressed)) ? "hover" : nullptr;
        if (nav_state) {
            std::string name = std::string("btn_nav_") + nav_state + (hud ? "_hud" : "_m");
            if (const cNineSlice& box = kit.get(name)) {
                box.Draw(m_XPos, box_y, m_Width, box_h, scale);
            }
        }
    } else {
        // a ghost button has no box of its own
        bool has_box = !(m_Style == EButtonStyle::GHOST && (state == std::string("normal") || state == std::string("disabled")));
        if (has_box) {
            std::string name = std::string("btn_") + button_style_name(m_Style) + "_" + state + "_" + size_suffix(size);
            if (const cNineSlice& box = kit.get(name)) {
                box.Draw(m_XPos, box_y, m_Width, box_h, scale);
            }
        }
    }

    sColor color = IsDisabled() ? theme.get_color("ButtonTextDisabled", DISABLED_LABEL_COLOR) :
                   m_Style == EButtonStyle::PRIMARY ? theme.get_color("ButtonTextPrimary", PRIMARY_LABEL_COLOR) :
                   m_Style == EButtonStyle::NAV && m_Selected ? theme.get_color("ButtonTextSelected", SELECTED_LABEL_COLOR) :
                   m_Style == EButtonStyle::NAV && !m_Hover ? theme.get_color("NavText", NAV_LABEL_COLOR) :
                   theme.get_color("ButtonText", LABEL_COLOR);

    // what fits: icon and label, then the label alone, then a smaller label. The content is centred; at least half
    // of the padding stays free on each side.
    const int padding = theme.ui_px(PADDING[index(size)]);
    const int available = m_Width - padding;
    const int gap = theme.ui_px(GAP);
    const cSurface* icon = nullptr;
    if (!m_Icon.empty()) {
        if (const cSurface& found = kit.icon(m_Icon)) icon = &found;
    }
    const int icon_size = theme.ui_px(m_Label.empty() ? ICON_ONLY_SIZE[index(size)] : ICON_SIZE[index(size)]);

    const cSurface* label = nullptr;
    int label_w = 0;
    if (!m_Label.empty()) {
        int font_size = theme.ui_px(FONT_SIZE[index(size)]);
        const int min_size = std::min(font_size, theme.ui_px(MIN_FONT_SIZE));
        label = &RenderLabel(font_size);
        int with_icon = icon ? icon_size + gap : 0;
        if (icon && label->GetWidth() + with_icon > available) icon = nullptr;
        while (label->GetWidth() > available && font_size > min_size) {
            label = &RenderLabel(--font_size);
        }
        label_w = std::min(label->GetWidth(), std::max(0, m_Width - 2));
    }

    const int content_w = label_w + (icon ? icon_size : 0) + (icon && label ? gap : 0);
    const int press_offset = m_Pressed ? std::max(1, theme.ui_px(1)) : 0;
    int x = m_XPos + (m_Width - content_w) / 2;
    const int centre_y = box_y + box_h / 2 + press_offset;

    auto draw_icon = [&]() {
        icon->DrawTinted(x, centre_y - icon_size / 2, icon_size, icon_size, color);
        x += icon_size + (label ? gap : 0);
    };
    if (icon && !m_IconAfterLabel) draw_icon();
    if (label && *label) {
        int label_y = centre_y - label->GetHeight() / 2;
        // a label that is still too wide at the smallest size is cut off rather than squeezed
        SDL_Rect part{0, 0, label_w, label->GetHeight()};
        label->DrawTinted(x, label_y, label_w, label->GetHeight(), color, &part);
        x += label_w + (icon ? gap : 0);
    }
    if (icon && m_IconAfterLabel) draw_icon();
}

void cButton::SetCallback(std::function<void()> cb)
{
    m_Callback = std::move(cb);
}

bool cButton::HandleKeyPress(SDL_Keysym key)
{
    if(key.sym != m_HotKey) return false;
    if(m_Callback)
        m_Callback();
    return true;
}

void cButton::SetHotKey(SDL_Keycode key)
{
    m_HotKey = key;
}

std::string cButton::GetShortcutName() const
{
    switch (m_HotKey) {
        case SDLK_UNKNOWN:  return cUIWidget::GetShortcutName();
        case SDLK_RETURN:   return "Enter";
        case SDLK_KP_ENTER: return "Enter";
        case SDLK_ESCAPE:   return "Esc";
        case SDLK_LEFT:     return "\xE2\x86\x90";   // left arrow
        case SDLK_RIGHT:    return "\xE2\x86\x92";   // right arrow
        case SDLK_UP:       return "\xE2\x86\x91";   // up arrow
        case SDLK_DOWN:     return "\xE2\x86\x93";   // down arrow
        default:            return SDL_GetKeyName(m_HotKey);
    }
}

bool cButton::Activate()
{
    if(m_Callback)   m_Callback();
    return true;
}

bool cButton::HandleClick(int x, int y, bool press)
{
    if(press) {
        m_Pressed = true;
        return false;
    }
    m_Pressed = false;
    if(m_Callback)   m_Callback();
    return true;
}

void cButton::HandleMouseMove(bool over, int x, int y)
{
    m_CurrImage = over ? &m_OnImage : &m_OffImage;
    m_Hover = over;
    if(!over) m_Pressed = false;
}

