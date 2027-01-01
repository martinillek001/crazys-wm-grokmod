/*
 * Copyright 2026, The Pink Petal Development Team.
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
#ifndef WM_CGIRLSHEET_H
#define WM_CGIRLSHEET_H

#include <string>
#include <vector>
#include <SDL3/SDL_rect.h>
#include "cKitPainter.h"

struct sGirl;
struct sTooltipContent;
class cUIWidget;

// ---------------------------------------------------------------------------------------------------------------------
//  What the sheet of a girl shows: pages of sections with bars, facts and job ratings. It is filled in from the same
//  data as the old detail texts; the view only shows it.
// ---------------------------------------------------------------------------------------------------------------------

/// The colour of a bar, a value, a chip or a rating.
enum class ESheetTone { NEUTRAL, GOOD, WARNING, DANGER, INFO, BRASS, MUTED };
sColor sheet_tone_color(ESheetTone tone);

/// A small label in a rounded box, e.g. "Slave" or "Pregnant · 5 weeks".
struct sSheetChip {
    std::string label;
    ESheetTone tone = ESheetTone::MUTED;
    std::string tooltip;
};

/// A line of a section.
struct sSheetRow {
    enum EKind {
        BAR,        ///< a name and a value over a bar
        FACT,       ///< a name on the left and a value on the right
        GRADE,      ///< a job rating: a letter in a badge, the job and a note on the right
        TEXT        ///< a line of text
    };
    EKind kind = FACT;
    std::string label;
    std::string value;
    std::string grade;              ///< GRADE: the letter
    int change = 0;                 ///< the change since last week; 0 for none
    bool rising_is_bad = false;     ///< e.g. tiredness: a rise is shown in red
    float fraction = 0.f;           ///< BAR: how full, 0 to 1
    float cap = -1.f;               ///< BAR: where her cap is, 0 to 1; below 0 for none
    ESheetTone tone = ESheetTone::NEUTRAL;
    std::string tooltip;
};

/// A group of lines under a heading, e.g. "Skills". The lines go down the first column, then the next.
struct sSheetSection {
    std::string title;              ///< none: the lines start at the top, without a heading
    std::string icon;
    int columns = 1;
    std::vector<sSheetChip> chips;  ///< above the lines
    std::vector<sSheetRow> rows;
    std::string text;               ///< a paragraph under the lines, wrapped to the width; '\n' starts a new line
    std::string note;               ///< small text at the end, wrapped; '\n' starts a new line
};

struct sSheetPage {
    std::string name;               ///< the tab, e.g. "Overview"
    std::vector<sSheetSection> sections;
};

struct sGirlSheet {
    std::vector<sSheetPage> pages;
};

/// The pages of the sheet.
enum ESheetPage { SHEET_OVERVIEW = 0, SHEET_STATS = 1, SHEET_JOBS = 2 };

/*!
 * \brief The sheet of a girl: her condition, skills, stats, home, family, preferences and job ratings.
 * \details The same facts as the three pages of the old detail text, as bars, facts and ratings. Like the text it
 * updates her ask price. `purchase` is for a girl the player does not have yet (slave market, prison): like the old
 * text it leaves out what only her owner knows (condition, money, home, family, preferences), and it lists her
 * traits, as those screens have no list of their own for them.
 */
sGirlSheet build_girl_sheet(sGirl& girl, bool purchase = false);

/*!
 * \brief Shows a sheet: tabs for its pages, and the sections of the current page, which scroll with the wheel.
 * \details The view draws itself and handles the mouse; the screen decides when the sheet changes. Sizes are in
 * layout pixels and grow or shrink with the screen.
 */
class cGirlSheetView {
public:
    void SetArea(const SDL_Rect& area);
    const SDL_Rect& Area() const { return m_Area; }
    /// Takes the place of a widget of the screen (the old detail text), and hides it.
    void FollowWidget(cUIWidget* widget);

    /// What the view says when it has no sheet, e.g. "No girl selected".
    void SetEmptyText(std::string text) { m_EmptyText = std::move(text); }

    /// Replaces what is shown. The page stays; the scroll stays only for the same girl.
    void SetSheet(sGirlSheet sheet, bool same_girl);
    const sGirlSheet& Sheet() const { return m_Sheet; }

    int Page() const { return m_Page; }
    void SetPage(int page);
    /// The next page, after the last the first.
    void NextPage();

    int Scroll() const { return m_Scroll; }
    int MaxScroll() const;

    void Draw();

    // input; each returns true if the view used it
    bool MouseDown(int x, int y);
    bool MouseUp(int x, int y);
    void MouseMove(int x, int y);
    bool Wheel(int x, int y, bool down);
    bool TooltipAt(int x, int y, const void*& key, sTooltipContent& content) const;

    // the places of things on the screen (also for tests); empty if not shown
    SDL_Rect TabRect(int page) const;
    SDL_Rect ContentRect() const;
    /// A line of a section of the current page, scrolled; it may be outside ContentRect.
    SDL_Rect RowRect(int section, int row) const;
    SDL_Rect SectionRect(int section) const;

private:
    void layout();
    int tab_at(int x, int y) const;
    bool row_at(int x, int y, int& section, int& row) const;
    void draw_tabs();
    void draw_section(int index, const sSheetSection& section, int top);
    void draw_row(const sSheetRow& row, const SDL_Rect& r, bool hover);
    void draw_change(const sSheetRow& row, int right, int mid);
    int change_width() const;
    /// The lines of a text wrapped to `width` pixels in a font.
    std::vector<std::string> wrap(const std::string& text, cFont& font, int width) const;

    mutable cKitPainter m_Paint;
    SDL_Rect m_Area{0, 0, 0, 0};
    sGirlSheet m_Sheet;
    std::string m_EmptyText;
    int m_Page = 0;
    int m_Scroll = 0;
    int m_ContentHeight = 0;

    std::vector<SDL_Rect> m_Tabs;
    // the places of the current page, with y from the top of the content, not scrolled
    std::vector<SDL_Rect> m_Sections;
    std::vector<std::vector<SDL_Rect>> m_Rows;
    std::vector<std::vector<SDL_Rect>> m_Chips;

    int m_HoverTab = -1;
    int m_PressedTab = -1;
    int m_HoverSection = -1;
    int m_HoverRow = -1;
};

#endif //WM_CGIRLSHEET_H
