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

#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "RmlScreenParts.h"
#include "cRmlScreen.h"

namespace slave_market { class cPurchase; }
struct sGirlSheet;

/// The slave market: who is for sale, what a buyer can see of her, and the purchase with the place where she goes.
class cScreenSlaveMarket : public cRmlScreen
{
public:
    cScreenSlaveMarket();
    ~cScreenSlaveMarket() override;

    void init(bool back) override;
    sGirl* get_image_girl() override { return m_Girl.get(); }

    /// Buys the chosen girls. False if that is not possible.
    bool buy();

    // for tests
    /// Where bought girls go; nullptr is the dungeon.
    const cBuilding* target() const { return m_Target; }
    const std::set<std::uint64_t>& chosen() const { return m_Chosen; }

private:
    using sChip = screen_parts::sChip;
    /// A girl who is for sale.
    struct sRow {
        int id = 0;                 ///< her place in the market
        Rml::String name, letters, about, price, job, letter;
        int face = 0;
        std::vector<sChip> chips;
        bool dear = false;          ///< you cannot pay for her
        bool chosen = false;

        std::uint64_t girl = 0;
        int cost = 0, age = 0;
        double value = 0;           ///< how well she does her best job
    };
    struct sTab { Rml::String label; int count = 0; };
    struct sPlace {
        Rml::String name, icon, free, tone;
        bool on = false, full = false;
    };
    /// A line of her sheet, see sSheetRow.
    struct sEntry {
        Rml::String kind, label, value, grade, tone, tip;
        int percent = 0, cap = -1;
    };
    struct sSection {
        Rml::String title, text, note;
        int columns = 1;
        std::vector<sChip> chips;
        std::vector<sEntry> entries;
    };
    struct sFact { Rml::String label, value, tone; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String about, sort, nobody;
        bool down = false;
        int tab = 0, page = 0, num_chosen = 0;
        std::vector<sTab> tabs;
        std::vector<sRow> rows;

        bool has_girl = false;
        Rml::String name, story;
        std::vector<sTab> pages;
        std::vector<sSection> sections;

        Rml::String title, target, target_icon, target_free, target_tone, arrives, buy, buy_not;
        std::vector<sFact> facts;
        std::vector<sPlace> places;
        bool open = false;          ///< the list of places
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    /// Looks at the market again and shows it.
    void refresh();
    void fill_rows();
    void fill_sheet();
    void fill_purchase();
    std::vector<sGirl*> chosen_girls() const;
    void click_row(const cRmlPage::sAction& action);
    void choose(int id, bool add = false);
    void step(int direction);
    void show_page(int page);

    sView m_View;
    std::vector<sRow> m_Rows;               ///< all who are for sale
    std::set<std::uint64_t> m_Chosen;
    std::uint64_t m_Cursor = 0;             ///< the girl from whom the arrow keys go on
    int m_Place = 0;                        ///< and her place in the table, in case she is gone
    std::shared_ptr<sGirl> m_Girl;          ///< the one whose picture and sheet are shown
    cBuilding* m_Target = nullptr;
    std::unique_ptr<slave_market::cPurchase> m_Purchase;
};
