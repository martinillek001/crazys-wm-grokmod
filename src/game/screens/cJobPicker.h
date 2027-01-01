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

#ifndef WM_CJOBPICKER_H
#define WM_CJOBPICKER_H

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "interface/KeyPress.h"
#include <SDL3/SDL_rect.h>
#include "Constants.h"
#include "jobs/IGenericJob.h"
#include "interface/cFont.h"
#include "interface/cSurface.h"
#include "interface/sColor.h"

struct sGirl;
class cBuilding;

/// How well a girl does a job: a letter (I, S, A, B, C, D, E, or X if she cannot do it) and a rank to sort by.
struct sJobRating {
    std::string letter;
    int rank = -1;
};
sJobRating job_rating(const sGirl& girl, JOBS job);
/// The colour of a rating letter.
sColor job_rating_color(const std::string& letter);

/// A line of the job picker: a group heading or a job.
struct sJobPickerRow {
    bool heading = false;
    std::string text;               ///< the heading, or the name of the job
    JOBS job = JOB_UNSET;
    EJobFilter group = JOBFILTER_GENERAL;
    std::string rating;             ///< how well she does it; empty for several girls
    bool current = false;           ///< all the chosen girls have this job in this shift
    int here = 0;                   ///< girls of the building who have this job in this shift
    bool locked = false;            ///< the game would refuse it for all the chosen girls
    std::string reason;             ///< why it is locked
    std::string holder;             ///< who has it, for a job that only one girl may have
    /// how likely the job makes the chosen girls pregnant; NONE if all are protected or cannot get pregnant
    EPregnancyRisk pregnancy = EPregnancyRisk::NONE;
};

/*!
 * \brief The rows of the job picker.
 * \details For a single girl, her best jobs (C or better) come first. Then come the jobs of each group that can be
 * done in this shift. With a search text, only the jobs whose name contains it (in any case) are left, and the best
 * jobs are not repeated.
 */
std::vector<sJobPickerRow> make_job_picker_rows(const std::vector<EJobFilter>& groups,
                                                const std::vector<sGirl*>& girls, cBuilding& building,
                                                bool night, const std::string& search);

/*!
 * \brief The list that opens from a job cell of the girls table: pick a job for one or more girls in one click.
 * \details It shows how well she does each job (S to E), how many girls already do it, which jobs cannot be given and
 * why, and the description of the job under the mouse. Typing filters the list. It changes nothing itself: picking a
 * job calls back the screen, which assigns it the same way as before.
 */
class cJobPicker {
public:
    /// Called with the picked job; `both_shifts` if Shift was held.
    using pick_fn = std::function<void(JOBS job, bool both_shifts)>;
    /// Extra lines about a group of jobs, e.g. that a doctor is needed.
    using group_note_fn = std::function<std::string(EJobFilter group)>;

    cJobPicker();
    ~cJobPicker();

    /// Opens below `anchor` (the clicked cell, in screen pixels), or above it if there is no room below.
    void Open(std::vector<sGirl*> girls, cBuilding& building, bool night, std::vector<EJobFilter> groups,
              const SDL_Rect& anchor, pick_fn on_pick, group_note_fn group_note = {});
    void Close();
    bool IsOpen() const { return m_Open; }

    void Draw();
    /// Clicks inside are used. A press outside closes the picker and returns false, so that the screen can use it.
    bool HandleClick(int x, int y, bool down);
    void HandleMouseMove(int x, int y);
    void HandleWheel(int x, int y, bool down);
    void HandleKey(const sKeyPress& key);

    // for tests
    const SDL_Rect& Rect() const { return m_Rect; }
    const std::vector<sJobPickerRow>& Rows() const { return m_Rows; }
    /// The row that Enter picks, -1 for none.
    int Highlighted() const { return m_Highlight; }
    const std::string& Search() const { return m_Search; }
    bool IsNight() const { return m_Night; }
    /// Where the row is on the screen; w is 0 if it is scrolled out of view.
    SDL_Rect RowRect(int index) const;

private:
    struct sPiece {
        cSurface surface;
        int x;
        int y;
    };
    struct sRowView {
        cSurface name;
        cSurface note;
        cSurface rating;
        int height = 0;
    };

    void rebuild();
    void layout();
    void prepare_rows();
    void update_pane();
    void move_highlight(int steps);
    void highlight(int index);
    void scroll_to_highlight();
    void scroll_by(int pixels);
    void pick(int index, bool both_shifts);
    int row_at(int x, int y) const;
    int list_top() const;
    int list_bottom() const;
    int content_height() const;
    void draw_badge(const std::string& letter, int x, int y, int size, const cFont& font);

    bool m_Open = false;
    std::vector<sGirl*> m_Girls;
    cBuilding* m_Building = nullptr;
    bool m_Night = false;
    std::vector<EJobFilter> m_Groups;
    pick_fn m_OnPick;
    group_note_fn m_GroupNote;
    SDL_Rect m_Anchor{0, 0, 0, 0};

    std::string m_Search;
    std::vector<sJobPickerRow> m_Rows;
    std::vector<sRowView> m_Views;
    int m_Highlight = -1;
    int m_Scroll = 0;
    int m_Pressed = -1;
    SDL_Rect m_Rect{0, 0, 0, 0};

    // the parts that only change with the highlighted job or the search
    std::vector<sPiece> m_Pane;
    std::vector<sPiece> m_Fixed;        // footer and legend
    std::vector<SDL_Rect> m_Chips;      // key caps in the footer, relative to the picker
    std::map<std::string, cSurface> m_Letters;
    cSurface m_SearchText;
    cSurface m_ShiftText;
    std::string m_PaneRating;
    int m_PaneBadgeY = 0;

    std::unique_ptr<cFont> m_HeadingFont;
    std::unique_ptr<cFont> m_NameFont;
    std::unique_ptr<cFont> m_NoteFont;
    std::unique_ptr<cFont> m_TitleFont;
    std::unique_ptr<cFont> m_BodyFont;
    std::unique_ptr<cFont> m_BadgeFont;
    std::unique_ptr<cFont> m_BigBadgeFont;
};

#endif //WM_CJOBPICKER_H
