/*
 * Copyright 2019-2026, The Pink Petal Development Team.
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
#include <set>
#include <string>
#include <vector>
#include "RmlScreenParts.h"
#include "cRmlScreen.h"

struct sInventoryItem;
struct sGirlSheet;
namespace item_transfer { class IItemHolder; }

/// Items: yours, those of the shop or those of a girl in a table, and at the right the girl and what the item does to her.
class cScreenItemManagement : public cRmlScreen
{
public:
    /// Whose items the table shows.
    enum ESource { YOU, SHOP, HER };

    cScreenItemManagement();
    ~cScreenItemManagement() override;

    void init(bool back) override;
    /// Opens with the shop the next time, for the way from the town.
    static void show_shop_next() { s_ShowShop = true; }

    // for tests
    ESource source() const { return m_Source; }
    const std::shared_ptr<sGirl>& girl() const { return m_Girl; }
    const std::set<const sInventoryItem*>& chosen() const { return m_Chosen; }
    void show(ESource source);
    void choose_girl(const std::shared_ptr<sGirl>& girl);

private:
    using sChip = screen_parts::sChip;
    struct sRow {
        int id = 0;                         ///< its place in m_Items
        Rml::String name, color, type, icon, tile, good, bad, count, worn, price;
        bool chosen = false;
    };
    /// An item of the chosen owner, with what the order needs.
    struct sItem {
        const sInventoryItem* item = nullptr;
        int count = 0, worn = 0, group = 0, price = 0;
        sRow row;
    };
    struct sTab { Rml::String label; int count = 0; };
    struct sOwner { Rml::String name, place; bool on = false; };
    struct sWorn { Rml::String name, type; };
    struct sFact { Rml::String label, value, tone, tip; };
    /// A group of lines about the item, see build_item_card.
    struct sSection {
        Rml::String title, text, note;
        bool wide = false;
        std::vector<sFact> facts;
    };
    enum EDeed { WEAR, TAKE_OFF, GIVE, BUY, BUY_10, TAKE_BACK, SELL, SELL_10, SELL_ALL };
    struct sDeed {
        int deed = WEAR;
        Rml::String label, icon, key, why_not;
        bool primary = false;
    };
    /// What the document shows; the names are the same there.
    struct sView {
        int source = 0, group = 0, num_chosen = 0;
        Rml::String search, sort, nobody, price_head;
        bool down = false;
        std::vector<sTab> sources, groups;
        std::vector<sRow> rows;

        bool has_girl = false, girls_open = false, dragging = false;
        Rml::String girl, girl_place, girl_about;
        std::vector<sOwner> girls;
        std::vector<sWorn> worn;

        Rml::String name, color;
        std::vector<sChip> chips;
        std::vector<sSection> sections;
        std::vector<sDeed> deeds;
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    /// Looks at everything again and shows it.
    void refresh();
    void read_items();
    void fill_rows();
    void fill_girl();
    void fill_card();
    void fill_deeds();
    void add_deed(EDeed deed, std::string label, const char* icon, const char* key, std::string why_not = "");
    std::vector<const sItem*> chosen_items() const;

    void click_row(const cRmlPage::sAction& action);
    void choose(int id, bool add = false);
    void step(int direction);
    void step_girl(int direction);
    /// Something was dragged to one of the tabs, or to the girl.
    void drop(ESource to);
    void press(const char* key);
    void act(EDeed deed);
    /// Moves up to `number` of each chosen item, and says why if it is fewer. With `wear` she puts it on, or uses it up.
    void move(ESource to, int number, bool wear = false);
    std::unique_ptr<item_transfer::IItemHolder> holder(ESource source) const;

    static bool s_ShowShop;

    sView m_View;
    ESource m_Source = YOU;
    std::vector<sItem> m_Items;
    std::set<const sInventoryItem*> m_Chosen;
    const sInventoryItem* m_Cursor = nullptr;       ///< where the arrow keys go on from
    int m_Place = 0;                                ///< and its place in the table, in case it is gone
    std::shared_ptr<sGirl> m_Girl;
    std::vector<std::shared_ptr<sGirl>> m_Girls;
};
