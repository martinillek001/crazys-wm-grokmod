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
#pragma once

#include <memory>
#include "ScreenBase.h"
#include "traits/ITraitsCollection.h"

class cGirlSheetView;

class cScreenGirlDetails : public screens::cGirlDetailsScreenBase
{
public:
    cScreenGirlDetails();
    ~cScreenGirlDetails() override;

    void init(bool back) override;
    void process() override;

    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    /// The sheet with her condition, skills, stats and job ratings, in place of the old detail text.
    cGirlSheetView& sheet() { return *m_Sheet; }

    void do_interaction();

    void send_to_dungeon();

    /// The list of what the clinic can do for her, or the way out of a treatment.
    void choose_treatment();
    /// Her style and her tactics in the arena.
    void choose_fight();
    void choose_style();
    void choose_second_style();
    void choose_tactics();

    void release_from_dungeon();

    void on_select_job(int selection, bool fulltime);

    void set_house_percentage(int value);
    void show_house_percentage();                       ///< her share in words, with the share he promised her
    void set_accomodation(int value);
    void update_accommodation_text();

    sGirl* get_image_girl() override;

private:
    void setup_callbacks() override;
    void RefreshJobList();
    void PrevGirl();
    void NextGirl();

    void take_gold(sGirl& girl);
    void set_shift(int shift);
    /// Fills the sheet in again from the girl; the scroll stays if she is the one it showed.
    void refresh_sheet();
    void update_sheet_area();

    std::shared_ptr<sGirl> m_SelectedGirl = nullptr;

    void OnKeyPress(SDL_Keysym keysym) override;

    bool m_Refresh = false;
    bool m_EditNightShift = false;

    std::vector<sTraitInfo> m_TraitInfoCache;
    std::unique_ptr<cGirlSheetView> m_Sheet;
    const sGirl* m_SheetGirl = nullptr;
};
