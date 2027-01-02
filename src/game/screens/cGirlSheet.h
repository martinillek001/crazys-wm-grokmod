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

struct sGirl;

// ---------------------------------------------------------------------------------------------------------------------
//  What the sheet of a girl shows: pages of sections with bars, facts and job ratings. It is filled in from the same
//  data as the old detail texts; the screens only show it (RmlGirlSheet.h).
// ---------------------------------------------------------------------------------------------------------------------

/// The colour of a bar, a value, a chip or a rating.
enum class ESheetTone { NEUTRAL, GOOD, WARNING, DANGER, INFO, BRASS, MUTED };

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

#endif //WM_CGIRLSHEET_H
