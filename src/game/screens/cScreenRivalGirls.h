/*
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
#include <string>
#include "ScreenBase.h"

class cGirlSheetView;
class cRival;
class sGirl;

/*!
 * \brief Stage 5b: the girls of a rival's house, opened from its card on the town map.
 * \details A list of its girls (her grade as a whore, slave or free, how happy she is and what she earns the rival a
 * week), the picture of the selected girl and her sheet, as in the prison. The player cannot do anything with them
 * yet.
 */
class cScreenRivalGirls : public screens::cRivalGirlsScreenBase
{
public:
    cScreenRivalGirls();
    ~cScreenRivalGirls() override;

    /// The rival whose girls the screen shows next: the one on this lot of the map.
    static void show(const std::string& lot);

    void init(bool back) override;

    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    void OnKeyPress(SDL_Keysym keysym) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;

    // for tests
    cGirlSheetView& sheet() { return *m_Sheet; }
    int list_id() const { return m_GirlList_id; }
    int image_id() const { return m_GirlImage_id; }
    const sGirl* sheet_girl() const { return m_SheetGirl; }
    void selection_change(int selection);

private:
    void setup_callbacks() override;
    cRival* rival() const;
    void update_details();

    static std::string s_Lot;
    int m_Selection = -1;
    /// the selected girl's sheet, in place of the detail text
    std::unique_ptr<cGirlSheetView> m_Sheet;
    const sGirl* m_SheetGirl = nullptr;
};
