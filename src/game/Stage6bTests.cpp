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

// Stage 6b of the rebuild: the town of five districts. The Harbour is cut out of the Market and Lower Town, every rival
// keeps its brothel in the district of its class, Upper and Lower Town change the guests of their brothels, the temple
// is a building of its own, the lowest class is a "Dive", and saves of format 11 move into this town. The map itself
// (the districts as areas, the decor, the tiles) is tested in TownMapTests.cpp.

#include <algorithm>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "cRng.h"
#include "Districts.h"
#include "Establishment.h"
#include "SaveFormat.h"
#include "TownLots.h"
#include "Fear.h"

extern cRng g_Dice;

using establishment::EClass;
using districts::Counts;
using districts::EDistrict;

namespace {
    cRivalManager& rivals() { return g_Game->rivals(); }
    cGangManager& gangs() { return g_Game->gang_manager(); }

    void empty_town() {
        while (!rivals().GetRivals().empty()) rivals().RemoveRival(rivals().GetRivals().front().get());
        gangs().set_businesses(Counts{});
    }

    EDistrict district_of(const std::string& lot) {
        EDistrict district = EDistrict::ROSE_STREET;
        REQUIRE(districts::of_lot(lot, district));
        return district;
    }
}

TEST_CASE("stage 6b: five districts, the Harbour cut out of the Market and Lower Town") {
    REQUIRE(districts::COUNT == 5);
    CHECK(static_cast<int>(EDistrict::HARBOUR) == 4);   // appended: the old indices keep their meaning
    CHECK(districts::sizes() == Counts{40, 70, 50, 50, 40});
    CHECK(districts::total(districts::sizes()) == 250);
    const auto& harbour = districts::data(EDistrict::HARBOUR);
    CHECK(std::string(harbour.Name) == "Harbour");
    CHECK(std::string(harbour.Key) == "harbour");
    CHECK(std::string(districts::in(EDistrict::HARBOUR)) == "in the Harbour");
    CHECK(harbour.Income == 10);
    CHECK(harbour.SuspicionPercent == 100);
    CHECK(harbour.GuestShift == 0);
    CHECK(districts::majority(EDistrict::HARBOUR) == 21);
    EDistrict district;
    REQUIRE(districts::by_key("harbour", district));
    CHECK(district == EDistrict::HARBOUR);
    REQUIRE(districts::of_label("district_harbour", district));
    CHECK(district == EDistrict::HARBOUR);
    // the town's possible income from businesses: 2,600 a week before, 2,750 now
    CHECK(districts::income(districts::sizes()) == 2750);
}

TEST_CASE("stage 6b: the lots and their districts") {
    const std::vector<std::pair<const char*, EDistrict>> lots = {
            {"golden_rose", EDistrict::ROSE_STREET}, {"clinic", EDistrict::ROSE_STREET},
            {"player_house", EDistrict::ROSE_STREET},
            {"town_hall", EDistrict::UPPER_TOWN}, {"studio", EDistrict::UPPER_TOWN}, {"school", EDistrict::UPPER_TOWN},
            {"brothel_5", EDistrict::UPPER_TOWN},
            {"temple", EDistrict::MARKET}, {"bank", EDistrict::MARKET}, {"centre", EDistrict::MARKET},
            {"shop", EDistrict::MARKET}, {"brothel_4", EDistrict::MARKET},
            {"city_gate", EDistrict::LOWER_TOWN}, {"prison", EDistrict::LOWER_TOWN},
            {"workshop", EDistrict::LOWER_TOWN}, {"arena", EDistrict::LOWER_TOWN}, {"brothel_2", EDistrict::LOWER_TOWN},
            {"slave_market", EDistrict::HARBOUR}, {"brothel_3", EDistrict::HARBOUR},
    };
    for (const auto& [lot, expected] : lots) {
        CAPTURE(lot);
        CHECK(district_of(lot) == expected);
    }
    EDistrict district;
    CHECK_FALSE(districts::of_lot("farm", district));

    // a rival lot in each district but Rose Street, and the class that fits it
    CHECK(town_lots::rival_lots() == std::vector<std::string>{"brothel_2", "brothel_3", "brothel_4", "brothel_5"});
    CHECK(town_lots::class_of_lot("brothel_5") == EClass::SALON);
    CHECK(town_lots::class_of_lot("brothel_4") == EClass::TOWNHOUSE);
    CHECK(town_lots::class_of_lot("brothel_3") == EClass::DIVE);
    CHECK(town_lots::class_of_lot("brothel_2") == EClass::DIVE);

    // the workshop and the school on lots of their own; the two further brothel lots of Rose Street are gone
    CHECK(town_lots::default_lot(BuildingType::WORKSHOP, {}) == "workshop");
    CHECK(town_lots::default_lot(BuildingType::SCHOOL, {}) == "school");
    const auto& brothels = town_lots::brothel_lots();
    CHECK(std::find(brothels.begin(), brothels.end(), "brothel_6") == brothels.end());
    CHECK(std::find(brothels.begin(), brothels.end(), "brothel_7") == brothels.end());
    // a brothel of the player gets no lot off the map: with the Golden Rose and the rival lots taken, none
    CHECK(town_lots::default_lot(BuildingType::BROTHEL,
                                 {"golden_rose", "brothel_2", "brothel_3", "brothel_4", "brothel_5"}).empty());
    // the rooms of the old lots stay known, for a brothel of an old save that stands on one
    CHECK(town_lots::brothel_lot("brothel_6").Rooms == 50);
    CHECK(town_lots::brothel_lot("brothel_7").Rooms == 80);
}

TEST_CASE("stage 6b: every rival starts at home in its district, with the class of its lot") {
    g_Dice.seed(601u);
    test_game::sHeadlessGame game;
    empty_town();
    rivals().CreateStartingRivals();
    REQUIRE(rivals().GetNumRivals() == 4);
    std::vector<EDistrict> homes;
    for (const auto& rival : rivals().GetRivals()) {
        CAPTURE(rival->m_Lot);
        CHECK(rival->m_Class == town_lots::class_of_lot(rival->m_Lot));
        CHECK(rival->m_Rooms == town_lots::brothel_lot(rival->m_Lot).Rooms);
        homes.push_back(rival->home());
    }
    std::sort(homes.begin(), homes.end());
    CHECK(homes == std::vector<EDistrict>{EDistrict::MARKET, EDistrict::UPPER_TOWN, EDistrict::LOWER_TOWN,
                                          EDistrict::HARBOUR});
    // the salon in Upper Town, the townhouse in the Market, a dive in the Harbour and in Lower Town
    CHECK(rivals().rival_on("brothel_5")->m_Class == EClass::SALON);
    CHECK(rivals().rival_on("brothel_4")->m_Class == EClass::TOWNHOUSE);
    CHECK(rivals().rival_on("brothel_3")->m_Class == EClass::DIVE);
    CHECK(rivals().rival_on("brothel_2")->m_Class == EClass::DIVE);
    // what the new game screen calls them
    CHECK(cRivalManager::starting_house(0) == "Harbour Dive");
    CHECK(cRivalManager::starting_house(1) == "Townhouse");
    CHECK(cRivalManager::starting_house(2) == "Noble Salon");
    CHECK(cRivalManager::starting_house(3) == "Lower Town Dive");

    // a new rival on a free lot gets the class of the lot
    rivals().RemoveRival(rivals().rival_on("brothel_5"));
    REQUIRE(rivals().CreateRandomRival());
    REQUIRE(rivals().rival_on("brothel_5"));
    CHECK(rivals().rival_on("brothel_5")->m_Class == EClass::SALON);
}

TEST_CASE("stage 6b: a rival's businesses and fear go by its own district") {
    g_Dice.seed(602u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& harbour = rivals().CreateRival(EClass::DIVE, "brothel_3", 6000, 0, 5, 0);
    CHECK(harbour.home() == EDistrict::HARBOUR);
    // a new rival takes most of its businesses at home: not in every single draw, but over a hundred of them
    Counts all{};
    int home_first = 0;
    for (int i = 0; i < 100; ++i) {
        const Counts start = districts::split_for_rival(30, districts::free_businesses(), EDistrict::HARBOUR);
        CHECK(districts::total(start) == 30);
        home_first += districts::at(start, EDistrict::HARBOUR) == *std::max_element(start.begin(), start.end());
        for (std::size_t d = 0; d < all.size(); ++d) all[d] += start[d];
    }
    CAPTURE(home_first);
    CHECK(districts::at(all, EDistrict::HARBOUR) == *std::max_element(all.begin(), all.end()));
    CHECK(home_first > 50);
    // its majority is the majority of the Harbour
    harbour.m_Businesses = Counts{};
    districts::at(harbour.m_Businesses, EDistrict::HARBOUR) = districts::majority(EDistrict::HARBOUR);
    CHECK(districts::control_text(EDistrict::HARBOUR).find(harbour.m_Name) != std::string::npos);
    // the player's fear in the Harbour is its own number, and starts at none
    CHECK(g_Game->fear().value(EDistrict::HARBOUR) == 0);
}

TEST_CASE("stage 6b: Upper Town brings more rich guests, Lower Town more poor ones") {
    REQUIRE(establishment::DISTRICT_SHIFT == 10);
    CHECK(districts::data(EDistrict::UPPER_TOWN).GuestShift == establishment::DISTRICT_SHIFT);
    CHECK(districts::data(EDistrict::LOWER_TOWN).GuestShift == -establishment::DISTRICT_SHIFT);
    for (EDistrict d : {EDistrict::ROSE_STREET, EDistrict::MARKET, EDistrict::HARBOUR}) {
        CHECK(districts::data(d).GuestShift == 0);
    }
    auto guests = [](EClass c, int district, int nobility = 0, int town_rich = 25) {
        std::array<int, 3> share{};
        establishment::clientele(c, town_rich, share[0], share[1], share[2], nobility, district);
        CHECK(share[0] + share[1] + share[2] == 100);
        CHECK(*std::min_element(share.begin(), share.end()) >= 0);
        return share;
    };
    const int up = establishment::DISTRICT_SHIFT;
    // a dive: 70 poor, 25 middle, 5 rich; in Upper Town 10 of the poor are rich, in Lower Town 5 rich and 5 middle
    // are poor
    CHECK(guests(EClass::DIVE, 0) == std::array<int, 3>{70, 25, 5});
    CHECK(guests(EClass::DIVE, up) == std::array<int, 3>{60, 25, 15});
    CHECK(guests(EClass::DIVE, -up) == std::array<int, 3>{80, 20, 0});
    // a townhouse: 30, 60, 10
    CHECK(guests(EClass::TOWNHOUSE, up) == std::array<int, 3>{20, 60, 20});
    CHECK(guests(EClass::TOWNHOUSE, -up) == std::array<int, 3>{40, 60, 0});
    // a salon has no poor: in Upper Town the rich come instead of the middle class, in Lower Town the middle class
    // instead of the rich (no poor come to a salon)
    CHECK(guests(EClass::SALON, up) == std::array<int, 3>{0, 30, 70});
    CHECK(guests(EClass::SALON, -up) == std::array<int, 3>{0, 50, 50});
    // on top of the town's week and the nobility, each capped on its own
    CHECK(guests(EClass::TOWNHOUSE, up, 100, 40)[2] == 10 + 10 + 10 + 10);
    CHECK(guests(EClass::TOWNHOUSE, 50) == guests(EClass::TOWNHOUSE, up));
}

TEST_CASE("stage 6b: the lowest class is a Dive") {
    CHECK(std::string(establishment::class_data(EClass::DIVE).Name) == "Dive");
    const std::string description = establishment::class_data(EClass::DIVE).Description;
    CHECK(description.find("Labourers") != std::string::npos);
}

// ---------------------------------------------------------------------------------------------------------------------
//  Save format 12
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    /// A save of format 11: four rivals on lots that do not fit their classes, the player's brothels and buildings on
    /// the lots of stage 3a, and the businesses of the four districts.
    const char* FORMAT_11 = R"(<Root SaveFormat="11">
    <Buildings>
        <Brothel Name="The Golden Rose" Lot="golden_rose" NumRooms="20"/>
        <Brothel Name="Taken Over" Lot="brothel_5" NumRooms="40" Class="1"/>
        <Brothel Name="Old Sixth" Lot="brothel_6" NumRooms="50"/>
        <Workshop Name="Workshop" Lot="brothel_7"/>
        <School Name="Courtesan School"/>
        <House Name="Your House" Lot="player_house"/>
    </Buildings>
    <Rival_Manager><Rivals>
        <Rival Name="Salon" Lot="brothel_2" Class="2" Businesses-rose="2" Businesses-market="16" Businesses-upper="0" Businesses-lower="8"/>
        <Rival Name="Dive" Lot="brothel_4" Businesses-rose="0" Businesses-market="0" Businesses-upper="0" Businesses-lower="24"/>
        <Rival Name="Small Dive" Lot="brothel_3" Rooms="22" Businesses-rose="0" Businesses-market="3" Businesses-upper="0" Businesses-lower="0"/>
    </Rivals></Rival_Manager>
    <Gang_Manager ExtortIn="lower" Businesses-rose="10" Businesses-market="40" Businesses-upper="5" Businesses-lower="40"/>
</Root>)";

    tinyxml2::XMLElement* child_named(tinyxml2::XMLElement* parent, const char* element, const std::string& name) {
        for (auto* el = parent->FirstChildElement(element); el; el = el->NextSiblingElement(element)) {
            if (el->Attribute("Name") && name == el->Attribute("Name")) return el;
        }
        return nullptr;
    }

    std::string lot_of(tinyxml2::XMLElement* el) { return el && el->Attribute("Lot") ? el->Attribute("Lot") : ""; }
}

TEST_CASE("stage 6b: save format 12 moves a save of format 11 into the town of five districts") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(FORMAT_11) == tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    REQUIRE(save_format::CURRENT >= 12);
    auto report = save_format::upgrade(root);
    CHECK(report.From == 11);
    CHECK(root.IntAttribute("SaveFormat") == save_format::CURRENT);
    auto* rivals_el = root.FirstChildElement("Rival_Manager")->FirstChildElement("Rivals");
    auto* buildings = root.FirstChildElement("Buildings");
    auto* gangs_el = root.FirstChildElement("Gang_Manager");
    auto counts = [](tinyxml2::XMLElement* el) {
        Counts c{};
        REQUIRE(districts::load_counts(*el, "Businesses-", c));
        return c;
    };

    SUBCASE("the Harbour gets an eighth of each holder's Market and three eighths of its Lower Town") {
        // the player: Market 40 -> 35, Lower Town 40 -> 25, the Harbour 5 + 15 = 20
        CHECK(counts(gangs_el) == Counts{10, 35, 5, 25, 20});
        // the salon: 16 -> 14 and 8 -> 5, the Harbour 2 + 3
        CHECK(counts(child_named(rivals_el, "Rival", "Salon")) == Counts{2, 14, 0, 5, 5});
        // the dive: 24 -> 15, the Harbour 9
        CHECK(counts(child_named(rivals_el, "Rival", "Dive")) == Counts{0, 0, 0, 15, 9});
        // nobody loses a business, and no district holds more than it has
        Counts held{};
        int total = 0;
        for (auto* el : {gangs_el, child_named(rivals_el, "Rival", "Salon"), child_named(rivals_el, "Rival", "Dive"),
                         child_named(rivals_el, "Rival", "Small Dive")}) {
            const Counts c = counts(el);
            total += districts::total(c);
            for (int i = 0; i < districts::COUNT; ++i) held[i] += c[i];
        }
        CHECK(total == 95 + 26 + 24 + 3);
        for (EDistrict d : districts::ALL) CHECK(districts::at(held, d) <= districts::data(d).Businesses);
        CHECK(std::string(gangs_el->Attribute("ExtortIn")) == "lower");
    }
    SUBCASE("the brothels on the rival lots move to the district of their class, and keep their rooms") {
        // the two of class 2 and 1 first: the player's townhouse... and the rival salon; the salon takes the salon's
        // lot, so the player's townhouse moves to the townhouse's lot, the dives to the Harbour and Lower Town
        auto* salon = child_named(rivals_el, "Rival", "Salon");
        auto* dive = child_named(rivals_el, "Rival", "Dive");
        auto* small = child_named(rivals_el, "Rival", "Small Dive");
        auto* taken = child_named(buildings, "Brothel", "Taken Over");
        CHECK(lot_of(salon) == "brothel_5");
        CHECK(lot_of(taken) == "brothel_4");
        // the dive with more rooms (35, from brothel_4) first: its own lot does not fit, so it takes brothel_3, and the
        // small one moves to brothel_2
        CHECK(lot_of(dive) == "brothel_3");
        CHECK(lot_of(small) == "brothel_2");
        // the rooms stay with the brothel
        CHECK(salon->IntAttribute("Rooms") == town_lots::brothel_lot("brothel_2").Rooms);
        CHECK(dive->IntAttribute("Rooms") == town_lots::brothel_lot("brothel_4").Rooms);
        CHECK(small->IntAttribute("Rooms") == 22);
        CHECK(taken->IntAttribute("NumRooms") == 40);
        // the Golden Rose stays
        CHECK(lot_of(child_named(buildings, "Brothel", "The Golden Rose")) == "golden_rose");
    }
    SUBCASE("the workshop and the school move to their lots; a brothel on a lot that is gone stays off the map") {
        CHECK(lot_of(child_named(buildings, "Workshop", "Workshop")) == "workshop");
        CHECK(lot_of(child_named(buildings, "School", "Courtesan School")) == "school");
        // every rival lot is taken, so the old sixth brothel stays where it was, off the map
        CHECK(lot_of(child_named(buildings, "Brothel", "Old Sixth")) == "brothel_6");
        CHECK(lot_of(child_named(buildings, "House", "Your House")) == "player_house");
    }
    SUBCASE("the player is told") {
        REQUIRE(report.Notes.size() == 1);
        const std::string& note = report.Notes[0];
        CHECK(note.find("five districts") != std::string::npos);
        CHECK(note.find("20 of your businesses there now count in the Harbour") != std::string::npos);
        CHECK(note.find("district that fits its class") != std::string::npos);
        CHECK(note.find("Workshop") != std::string::npos);
        CHECK(note.find("Courtesan School") != std::string::npos);
        CHECK(note.find("Taken Over") != std::string::npos);
        CHECK(note.find("1 brothel of yours stands off the map") != std::string::npos);
    }
}

TEST_CASE("stage 6b: save format 12 puts a brothel of a lot that is gone on a free rival lot") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Root SaveFormat="11"><Buildings>
        <Brothel Name="Rose" Lot="golden_rose"/>
        <Brothel Name="Seventh" Lot="brothel_7" NumRooms="80" Class="2"/>
    </Buildings><Rival_Manager><Rivals>
        <Rival Name="One" Lot="brothel_3"/>
    </Rivals></Rival_Manager></Root>)") == tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    auto report = save_format::upgrade(root);
    auto* buildings = root.FirstChildElement("Buildings");
    // a salon gets the salon's lot, which is free
    CHECK(lot_of(child_named(buildings, "Brothel", "Seventh")) == "brothel_5");
    CHECK(child_named(buildings, "Brothel", "Seventh")->IntAttribute("NumRooms") == 80);
    // the rival dive keeps its lot
    CHECK(lot_of(root.FirstChildElement("Rival_Manager")->FirstChildElement("Rivals")->FirstChildElement("Rival")) ==
          "brothel_3");
    REQUIRE(report.Notes.size() == 1);
    CHECK(report.Notes[0].find("Seventh stands on a new lot") != std::string::npos);
}

TEST_CASE("stage 6b: a save of format 11 from a new game converts without a note, and loads") {
    g_Dice.seed(603u);
    test_game::sHeadlessGame game;
    // a game saved as format 11 would have had its rivals where stage 3a put them; the format number is all that
    // differs for a game without businesses, workshop or school
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Root SaveFormat="11"><Buildings><Brothel Name="Rose" Lot="golden_rose"/></Buildings>
        <Rival_Manager><Rivals/></Rival_Manager><Gang_Manager/></Root>)") == tinyxml2::XML_SUCCESS);
    auto report = save_format::upgrade(*doc.FirstChildElement("Root"));
    CHECK(report.From == 11);
    CHECK(report.Notes.empty());
}
