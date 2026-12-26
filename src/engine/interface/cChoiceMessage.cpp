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
#include <sstream>
#include "interface/cChoiceMessage.h"

#include <memory>
#include "interface/CGraphics.h"
#include "utils/DirPath.h"
#include "interface/sColor.h"
#include "interface/cTheme.h"
#include "widgets/theme_ids.h"
using namespace widgets_theme;

cChoice::cChoice(int x, int y, int width, int height, int ID, std::string question, std::vector<std::string> options, int fontsize, cInterfaceWindow* parent) :
        cUIWidget(ID, x, y, width, height, parent), m_Choices(options.size()), m_ChoicesSurface(options.size()), m_FontSize(fontsize),
        m_Font(GetGraphics().LoadFont(GetTheme().normal_font(), fontsize))
{
    m_Font.SetColor(GetTheme().get_color(ChoiceMessageTextColor, {0, 0, 0}));

    int question_width = 0, line_height = 0;
    // as wide as the longest line of the question
    std::istringstream lines(question.empty() ? "Select Choice" : question);
    for (std::string line; std::getline(lines, line);) {
        int line_width = 0;
        m_Font.GetSize(line, line_width, line_height);
        question_width = std::max(question_width, line_width);
    }
    int widest = 0;
    for(auto& opt : options) {
        int nw;
        m_Font.GetSize(opt, nw, line_height);
        widest = std::max(widest, nw);
    }

    // The entries have a little room to the right of the text, and the same width, no matter whether there is a scroll bar. The question is wrapped to that width.
    int text_width = choice_layout::text_width(widest + 4, question_width, GetGraphics().GetWidth());
    // (RenderMultilineText leaves 10 pixels of padding, and breaks a line that is exactly as wide as the limit)
    Question(std::move(question), text_width + 11);
    m_Layout = choice_layout::compute((int)options.size(), line_height, text_width, m_QuestionSurface.GetHeight(),
                                      GetGraphics().GetWidth(), GetGraphics().GetHeight());

    // the widget covers the list including the border
    m_CurrChoice = -1;
    m_XPos = m_Layout.border.x;
    m_YPos = m_Layout.border.y;
    m_Width = m_Layout.border.w;
    m_Height = m_Layout.border.h;
    m_FontSize = fontsize;

    auto background = GetTheme().get_color(ChoiceMessageBackgroundColor, {88, 163, 113});
    m_Border = GetGraphics().CreateSurface(m_Layout.border.w, m_Layout.border.h,
                                           GetTheme().get_color(ChoiceMessageBorderColor, {0, 0, 0}));
    m_Background = GetGraphics().CreateSurface(m_Layout.list.w, m_Layout.list.h, background);
    m_ElementBackground = GetGraphics().CreateSurface(m_Layout.text_width, m_Layout.line_height, background);
    m_ElementSelectedBackground = GetGraphics().CreateSurface(
            m_Layout.text_width, m_Layout.line_height, GetTheme().get_color(ChoiceMessageSelectedColor, {229, 227, 52}));
    m_HeaderBackground = GetGraphics().CreateSurface(
            m_Layout.header.w, m_Layout.header.h, GetTheme().get_color(ChoiceMessageHeaderColor, {229, 227, 52}));

    m_UpOn = LoadUIImage("Buttons", "UpOn.png", choice_layout::BUTTON_SIZE, choice_layout::BUTTON_SIZE);
    m_UpOff = LoadUIImage("Buttons", "UpOff.png", choice_layout::BUTTON_SIZE, choice_layout::BUTTON_SIZE);
    m_CurrUp = m_UpOff;

    m_DownOn = LoadUIImage("Buttons", "DownOn.png", choice_layout::BUTTON_SIZE, choice_layout::BUTTON_SIZE);
    m_DownOff = LoadUIImage("Buttons", "DownOff.png", choice_layout::BUTTON_SIZE, choice_layout::BUTTON_SIZE);
    m_CurrDown = m_DownOff;

    for(std::size_t i = 0; i < options.size(); ++i) {
        AddChoice(std::move(options[i]), i);
    }
}

int cChoice::num_choices() const
{
    return m_Choices.size();
}

void cChoice::DrawWidget(const CGraphics &gfx) {
    if (m_Background && m_Border)
    {
        // blit to the screen
        m_Border.DrawSurface(m_Layout.border.x, m_Layout.border.y);
        m_Background.DrawSurface(m_Layout.list.x, m_Layout.list.y);
    }

    // Draw the heading text
    if (m_HeaderBackground)
    {
        m_HeaderBackground.DrawSurface(m_Layout.header.x, m_Layout.header.y);
        m_QuestionSurface.DrawSurface(m_Layout.header.x, m_Layout.header.y);
    }

    for (int i = m_Position, j = 0; i < num_choices() && j < m_Layout.num_visible; i++, j++)
    {
        auto entry = m_Layout.entry(j);

        // blit to the screen
        if (i == m_CurrChoice)
            m_ElementSelectedBackground.DrawSurface(entry.x, entry.y);
        else
            m_ElementBackground.DrawSurface(entry.x, entry.y);

        // draw the text
        m_ChoicesSurface.at(i).DrawSurface(entry.x, entry.y);
    }

    // draw the up and down buttons
    if (m_Layout.scrollable())
    {
        auto up = m_Layout.up_button();
        auto down = m_Layout.down_button();
        m_CurrUp.DrawSurface(up.x, up.y);
        m_CurrDown.DrawSurface(down.x, down.y);
    }
}

void cChoice::Question(std::string text, int wrap_width) {
    m_QuestionSurface = m_Font.RenderMultilineText(text.empty() ? "Select Choice" : text, wrap_width);
    m_Question = std::move(text);
}

void cChoice::AddChoice(std::string text, int choiceID) {
    m_ChoicesSurface.at(choiceID) = m_Font.RenderText(text);
    m_Choices.at(choiceID) = std::move(text);
}

void cChoice::HandleMouseMove(bool over, int x, int y) {
    m_MouseOver = over;
    m_MouseX = x;
    m_MouseY = y;
    UpdateHover();
}

void cChoice::UpdateHover() {
    if(!m_MouseOver) {
        m_CurrUp = m_UpOff;
        m_CurrDown = m_DownOff;
        return;
    }
    // check if over the buttons
    if (m_Layout.scrollable())
    {
        m_CurrUp = m_Layout.up_button().contains(m_MouseX, m_MouseY) ? m_UpOn : m_UpOff;
        m_CurrDown = m_Layout.down_button().contains(m_MouseX, m_MouseY) ? m_DownOn : m_DownOff;
    }

    // now highlight the choice the mouse is over
    m_CurrChoice = FindActive(m_MouseX, m_MouseY);
}

int cChoice::FindActive(int x, int y) const {
    for (int i = m_Position, j = 0; i < num_choices() && j < m_Layout.num_visible; i++, j++)
    {
        // Check if over the item
        if (m_Layout.entry(j).contains(x, y))
            return i;
    }
    return -1;
}

void cChoice::Scroll(int amount) {
    m_Position = choice_layout::clamp_position(m_Position + amount, num_choices(), m_Layout.num_visible);
    // the entries moved, but the mouse did not
    UpdateHover();
}

bool cChoice::HandleClick(int x, int y, bool press) {
    if(press)  return false;
    // check for scroll buttons
    if(m_Layout.scrollable()) {
        if (m_Layout.up_button().contains(x, y)) {
            Scroll(-1);
            return true;
        }

        if (m_Layout.down_button().contains(x, y)) {
            Scroll(1);
            return true;
        }
    }

    m_CurrChoice = FindActive(x, y);
    // then select it and deactivate the choice box;
    if(m_CurrChoice == -1)
        return false;

    SetDisabled(true);
    SetHidden(true);
    if (m_Callback) {
        m_Callback(m_CurrChoice);
    }
    return true;
}

bool cChoice::HandleMouseWheel(bool down) {
    if(!m_Layout.scrollable())
        return false;
    Scroll(down ? 1 : -1);
    return true;
}

bool cChoice::HandleKeyPress(SDL_Keysym key) {
    if (key.sym == SDLK_RETURN || key.sym == SDLK_KP_ENTER)
    {
        // nothing is chosen yet: mark the first entry, so that a second Enter takes it. (The answer used to be -1, which
        // no script expects.)
        if (m_CurrChoice < 0) {
            if (num_choices() > 0) m_CurrChoice = 0;
            return false;
        }
        SetDisabled(true);
        SetHidden(true);
        if (m_Callback) {
            m_Callback(m_CurrChoice);
        }
    }
    if (key.sym == SDLK_UP)
    {
        m_CurrChoice--;
        if (m_CurrChoice < 0)
            m_CurrChoice = num_choices() - 1;
    } else if (key.sym == SDLK_DOWN)
    {
        m_CurrChoice++;
        if (m_CurrChoice > num_choices() - 1)
            m_CurrChoice = 0;
    }
    // make sure that the selection can be seen
    if (m_CurrChoice >= 0) {
        m_Position = choice_layout::scroll_to_show(m_Position, m_CurrChoice, num_choices(), m_Layout.num_visible);
    }
    return false;
}

void cChoice::SetCallback(std::function<void(int)> callback) {
    m_Callback = std::move(callback);
}
