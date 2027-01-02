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

#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "RmlGirlSheet.h"
#include "cRmlScreen.h"

class cRival;

/*!
 * \brief The girls of a rival's house, opened from its card on the town map and from the league of the arena.
 * \details All its girls (her grade as a whore, slave or free, how happy she is, what she earns the house a week and what
 * it asks for her), the picture and the sheet of the chosen one, and how the player takes her (Poaching.h): he buys a
 * slave at the rival's price, courts a free girl with gifts and a smaller share of her earnings, or sends one of his
 * gangs to break in for her. A girl he buys or courts goes to the building he chooses.
 */
class cScreenRivalGirls : public cRmlScreen
{
public:
    cScreenRivalGirls();

    /// The rival whose girls the screen shows next: the one on this lot of the map.
    static void show(const std::string& lot);

    void init(bool back) override;
    sGirl* get_image_girl() override { return m_Girl.get(); }

    /// Shows the girl at this place of the house.
    void choose(int place);

    // for tests
    const sGirl* girl() const { return m_Girl.get(); }
    /// What the rival asks, her chance, or why the player cannot have her.
    std::string deal_text() const;
    /// The question of the gang button about her: her guards, and what taking her costs.
    std::string gang_question() const;

private:
    using sChip = screen_parts::sChip;
    struct sRow {
        int id = 0;                 ///< her place in the house
        Rml::String name, letter, price;
        int grade = 0, happy = 0, earns = 0, cost = 0;
        std::vector<sChip> chips;
        bool chosen = false;
        std::uint64_t girl = 0;
    };
    struct sTab { Rml::String label; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String house, about, sort;
        bool down = false;
        std::vector<sRow> rows;

        bool has_girl = false;
        Rml::String name;
        int page = 0;
        std::vector<sTab> pages;
        std::vector<screen_parts::sSection> sections;

        Rml::String title, target, target_icon, target_free, target_tone, words, sent;
        Rml::String buy, buy_not, buy_tip, court, court_not, court_tip, gang_not, gang_tip;
        std::vector<screen_parts::sFact> facts;
        std::vector<screen_parts::sPlace> places;
        bool slave = false, blocked = false;
        bool open = false;          ///< the list of places
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    cRival* rival() const;
    /// Looks at the house again and shows it.
    void refresh();
    void fill_rows();
    void fill_sheet();
    void fill_deal();
    void step(int direction);
    void show_page(int page);

    void buy();
    /// Asks whether to court her, or to give up the one he courts.
    void court();
    void begin_courting();
    void send_gang();

    static std::string s_Lot;
    sView m_View;
    std::uint64_t m_Chosen = 0;
    int m_Place = 0;                        ///< the place of the chosen girl in the table, in case she is gone
    std::shared_ptr<sGirl> m_Girl;
    cBuilding* m_Target = nullptr;          ///< where a girl goes whom the player buys or courts
};
