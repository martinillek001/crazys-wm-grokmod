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

// Stage 3c of the rebuild: the districts. The 250 businesses belong to Rose Street, the Market, Upper Town and Lower
// Town, which differ in what a business pays, in how much the guard notices and in who minds; the player's gangs extort
// in the district picked on the town map; whoever holds more than half of a district gets the guests of its brothels,
// and of Lower Town its poor. A rival wants its home district, the one its brothel stands in, most of all.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "Constants.h"
#include "Districts.h"
#include "Factions.h"
#include "Law.h"
#include "SaveFormat.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "gang_missions.h"
#include "character/cCustomers.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "buildings/cBuilding.h"
#include "cGirls.h"
#include "scripting.h"

extern cRng g_Dice;

using districts::EDistrict;
using districts::Counts;

namespace {
    cGangManager& gangs() { return g_Game->gang_manager(); }
    cRivalManager& rivals() { return g_Game->rivals(); }

    sGang strong_gang() {
        sGang gang("Test Gang");
        gang.m_Num = 15;
        for (int& skill : gang.m_Skills) skill = 100;
        for (int& stat : gang.m_Stats) stat = 100;
        gang.m_Stats[STAT_HEALTH] = 100;
        gang.give_potions(10);
        return gang;
    }

    /// The town without rivals and without businesses of the player.
    void empty_town() {
        while (!rivals().GetRivals().empty()) rivals().RemoveRival(rivals().GetRivals().front().get());
        gangs().set_businesses(Counts{});
    }
}

TEST_CASE("districts: five districts make up the town's businesses") {
    int sum = 0;
    for (EDistrict d : districts::ALL) sum += districts::data(d).Businesses;
    CHECK(sum == TOWN_NUMBUSINESSES);
    CHECK(districts::majority(EDistrict::ROSE_STREET) == 21);
    CHECK(districts::majority(EDistrict::MARKET) == 36);
    CHECK(districts::majority(EDistrict::UPPER_TOWN) == 26);
    CHECK(districts::majority(EDistrict::LOWER_TOWN) == 26);
    CHECK(districts::majority(EDistrict::HARBOUR) == 21);

    // every lot inside the walls is in a district, only the farm outside them is not
    EDistrict district;
    for (const char* lot : {"golden_rose", "brothel_2", "centre", "bank", "shop", "clinic", "town_hall", "studio",
                            "prison", "slave_market", "city_gate", "arena", "temple", "workshop", "school",
                            "player_house"}) {
        CAPTURE(lot);
        CHECK(districts::of_lot(lot, district));
    }
    CHECK_FALSE(districts::of_lot("farm", district));
    REQUIRE(districts::of_lot("town_hall", district));
    CHECK(district == EDistrict::UPPER_TOWN);
    REQUIRE(districts::of_label("district_lower", district));
    CHECK(district == EDistrict::LOWER_TOWN);
    REQUIRE(districts::by_key("rose", district));
    CHECK(district == EDistrict::ROSE_STREET);

    // the home district of a brothel's owner, and Rose Street for a lot outside the districts
    CHECK(districts::home_of("brothel_2") == EDistrict::LOWER_TOWN);
    CHECK(districts::home_of("brothel_3") == EDistrict::HARBOUR);
    CHECK(districts::home_of("brothel_4") == EDistrict::MARKET);
    CHECK(districts::home_of("brothel_5") == EDistrict::UPPER_TOWN);
    CHECK(districts::home_of("golden_rose") == EDistrict::ROSE_STREET);
    CHECK(districts::home_of("centre") == EDistrict::MARKET);
    CHECK(districts::home_of("farm") == EDistrict::ROSE_STREET);
    CHECK(districts::home_of("") == EDistrict::ROSE_STREET);
}

TEST_CASE("districts: an old pool is split by the sizes, and nothing is lost") {
    for (int total : {0, 1, 7, 25, 100, 149, 250}) {
        CAPTURE(total);
        const Counts counts = districts::split(total);
        CHECK(districts::total(counts) == total);
        for (EDistrict d : districts::ALL) {
            CHECK(districts::at(counts, d) <= districts::data(d).Businesses);
            // within one of the exact share
            const double share = total * districts::data(d).Businesses / double(TOWN_NUMBUSINESSES);
            CHECK(districts::at(counts, d) >= (int)share);
            CHECK(districts::at(counts, d) <= (int)share + 1);
        }
    }
    CHECK(districts::split(100) == Counts{16, 28, 20, 20, 16});
    CHECK(districts::split(250) == Counts{40, 70, 50, 50, 40});

    // a district that two pools rounded over gets back to its size; the totals stay
    Counts rival{21, 0, 0, 0};
    Counts player{20, 5, 0, 0};
    districts::settle({&rival, &player});
    CHECK(rival[0] + player[0] == 40);
    CHECK(districts::total(rival) == 21);
    CHECK(districts::total(player) == 25);
}

TEST_CASE("districts: what the rackets pay, and how much the guard and the nobility mind") {
    const Counts all = districts::sizes();
    CHECK(all == Counts{40, 70, 50, 50, 40});
    // all of the town pays about as much as the one pool did (2,500), and is noticed about as much (10 a week); stage
    // 6b: the Harbour, which pays and is noticed as the Market, took more from Lower Town than from the Market, so
    // 2,750 and 11 (2,600 and 10 before)
    CHECK(districts::income(all) == 2750);
    CHECK(law::racket_suspicion(districts::suspicion_weight(all)) == 11);
    CHECK(districts::suspicion_weight(Counts{0, 0, 25, 0}) == 50);
    CHECK(districts::suspicion_weight(Counts{0, 0, 0, 50}) == 25);
    CHECK(districts::income(Counts{0, 0, 10, 0}) == 200);
    CHECK(districts::income(Counts{0, 0, 0, 10}) == 50);
    // the nobility: a point a week for each 25 businesses in Upper Town, nothing elsewhere
    CHECK(districts::nobility_tenths(Counts{40, 70, 0, 50, 40}) == 0);
    CHECK(districts::nobility_tenths(Counts{0, 0, 50, 0}) == -20);
    CHECK(districts::taking_income(EDistrict::UPPER_TOWN) == 40);
    CHECK(districts::taking_income(EDistrict::LOWER_TOWN) == 10);
    CHECK(districts::extortion_suspicion(EDistrict::UPPER_TOWN) == 2);
    CHECK(districts::extortion_suspicion(EDistrict::MARKET) == 1);
}

TEST_CASE("districts: the gangs extort in the district picked on the map") {
    g_Dice.seed(31u);
    test_game::sHeadlessGame game;
    empty_town();
    CHECK(gangs().extortion_target() == EDistrict::MARKET);
    gangs().extortion_target(EDistrict::UPPER_TOWN);
    cMissionExtortion extortion;

    const int income_before = g_Game->gold().total_income();
    const int suspicion_before = g_Game->player().suspicion();
    sGang gang = strong_gang();
    extortion.run(gang);
    const int taken = gangs().businesses(EDistrict::UPPER_TOWN);
    REQUIRE(taken > 0);
    CHECK(gangs().GetNumBusinessExtorted() == taken);
    // two weeks of what an Upper Town business pays, at once
    CHECK(g_Game->gold().total_income() - income_before == 40 * taken);
    CHECK(g_Game->player().suspicion() - suspicion_before == 2);

    SUBCASE("a full district leaves nothing to take") {
        gangs().set_businesses(Counts{0, 0, 50, 0});
        sGang other = strong_gang();
        extortion.run(other);
        CHECK(gangs().businesses(EDistrict::UPPER_TOWN) == 50);
        CHECK(gangs().GetNumBusinessExtorted() == 50);
    }
    SUBCASE("once the free ones are gone, the gangs take the rival's with the most there") {
        cRival& small = rivals().CreateRival(establishment::EClass::DIVE, "brothel_2", 6000, 0, 5, 0);
        cRival& big = rivals().CreateRival(establishment::EClass::DIVE, "brothel_3", 6000, 0, 5, 0);
        small.m_Businesses = Counts{5, 0, 5, 0};
        big.m_Businesses = Counts{0, 0, 15, 0};
        gangs().set_businesses(Counts{0, 0, 30, 0});
        REQUIRE(districts::free_businesses(EDistrict::UPPER_TOWN) == 0);
        sGang other = strong_gang();
        extortion.run(other);
        CHECK(big.m_Businesses[2] < 15);
        CHECK(small.m_Businesses == Counts{5, 0, 5, 0});
        CHECK(gangs().businesses(EDistrict::UPPER_TOWN) == 30 + 15 - big.m_Businesses[2]);
    }
}

TEST_CASE("districts: the week pays by district, and the nobility minds Upper Town") {
    g_Dice.seed(32u);
    test_game::sHeadlessGame game;
    empty_town();
    gangs().set_businesses(Counts{0, 0, 50, 0});
    const int nobility = g_Game->factions().tenths(factions::EFaction::NOBILITY);
    g_Game->NextWeek();
    // the rackets of Upper Town: 50 businesses count as 100 for the guard
    CHECK(g_Game->player().suspicion_this_week()["your rackets"] == 4);
    const auto reasons = g_Game->factions().reasons(factions::EFaction::NOBILITY, 5);
    bool upper = false;
    for (const auto& reason : reasons) {
        if (reason.first == "your rackets in Upper Town") upper = reason.second < 0;
    }
    CHECK(upper);
    CHECK(g_Game->factions().tenths(factions::EFaction::NOBILITY) < nobility);
}

TEST_CASE("districts: the majority of a district and of Lower Town") {
    g_Dice.seed(33u);
    test_game::sHeadlessGame game;
    empty_town();
    const auto rose = EDistrict::ROSE_STREET;
    CHECK(districts::guests_percent(rose, nullptr) == 0);
    gangs().set_businesses(Counts{21, 0, 0, 0});
    CHECK(districts::player_majority(rose));
    CHECK(districts::guests_percent(rose, nullptr) == 10);
    CHECK(districts::guests_percent(EDistrict::MARKET, nullptr) == 0);
    CHECK(districts::control_text(rose) == "Held by you \u00B7 21 of 40");

    gangs().set_businesses(Counts{20, 0, 0, 0});
    CHECK(districts::guests_percent(rose, nullptr) == 0);
    CHECK(districts::control_text(rose) == "Yours 20 of 40");
    cRival& rival = rivals().CreateRival(establishment::EClass::DIVE, "brothel_2", 6000, 0, 5, 0);
    cRival& other = rivals().CreateRival(establishment::EClass::DIVE, "brothel_3", 6000, 0, 5, 0);
    rival.m_Businesses = Counts{20, 0, 0, 0};
    CHECK(districts::rival_majority(rose) == nullptr);
    CHECK(districts::guests_percent(rose, &rival) == 0);
    rival.m_Businesses = Counts{21, 0, 0, 0};
    gangs().set_businesses(Counts{19, 0, 0, 0});
    CHECK(districts::rival_majority(rose) == &rival);
    // the holder's brothels get the guests, everyone else's lose them
    CHECK(districts::guests_percent(rose, &rival) == 10);
    CHECK(districts::guests_percent(rose, &other) == -10);
    CHECK(districts::guests_percent(rose, nullptr) == -10);
    CHECK(districts::control_text(rose) == "Held by " + rival.m_Name + " \u00B7 21 of 40");
    // and the player's majority costs the rivals there theirs
    rival.m_Businesses = Counts{};
    gangs().set_businesses(Counts{21, 0, 0, 0});
    CHECK(districts::guests_percent(rose, &rival) == -10);

    // Lower Town: the recruiting gangs find more men, and are told why
    cMissionRecruiting recruiting;
    auto told = [&]() {
        sGang gang = strong_gang();
        gang.m_Num = 1;
        recruiting.run(gang);
        const auto& events = gang.GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find("its poor come looking for work") != std::string::npos) return true;
        }
        return false;
    };
    CHECK_FALSE(told());
    gangs().set_businesses(Counts{0, 0, 0, 41});
    CHECK(told());
}

TEST_CASE("districts: the rivals extort the free businesses, their home district the hardest") {
    g_Dice.seed(34u);
    test_game::sHeadlessGame game;
    empty_town();
    auto pick = [](EDistrict home, int n) {
        Counts picked{};
        for (int i = 0; i < n; ++i) {
            EDistrict district;
            REQUIRE(districts::pick_for_rival(home, district));
            ++districts::at(picked, district);
        }
        return picked;
    };
    // at home in Rose Street: by weight times free businesses, 240, 140, 50, 100 and 80 of 610, so a business of
    // Rose Street is the most wanted, six times one of Upper Town
    Counts picked = pick(EDistrict::ROSE_STREET, 6100);
    CHECK(picked[0] == doctest::Approx(2400).epsilon(0.1));
    CHECK(picked[1] == doctest::Approx(1400).epsilon(0.1));
    CHECK(picked[2] == doctest::Approx(500).epsilon(0.15));
    CHECK(picked[3] == doctest::Approx(1000).epsilon(0.1));
    CHECK(picked[4] == doctest::Approx(800).epsilon(0.15));
    // at home in the Market: 80, 420, 50, 100 and 80 of 730
    picked = pick(EDistrict::MARKET, 7300);
    CHECK(picked[0] == doctest::Approx(800).epsilon(0.15));
    CHECK(picked[1] == doctest::Approx(4200).epsilon(0.1));
    CHECK(picked[2] == doctest::Approx(500).epsilon(0.15));
    CHECK(picked[3] == doctest::Approx(1000).epsilon(0.1));
    CHECK(picked[4] == doctest::Approx(800).epsilon(0.15));
    // at home in the Harbour, as the dive of a new game: 80, 140, 50, 100 and 240 of 610
    picked = pick(EDistrict::HARBOUR, 6100);
    CHECK(picked[1] == doctest::Approx(1400).epsilon(0.1));
    CHECK(picked[4] == doctest::Approx(2400).epsilon(0.1));
    // and a new rival takes most of its businesses at home (over ten rivals: one split of 30 can be unlucky)
    Counts market_rivals{};
    for (int i = 0; i < 10; ++i) {
        const Counts one = districts::split_for_rival(30, districts::free_businesses(), EDistrict::MARKET);
        CHECK(districts::total(one) == 30);
        for (int d = 0; d < districts::COUNT; ++d) market_rivals[d] += one[d];
    }
    CHECK(*std::max_element(market_rivals.begin(), market_rivals.end()) == market_rivals[1]);
    CHECK(market_rivals[1] > 2 * market_rivals[0]);
    gangs().set_businesses(districts::sizes());
    EDistrict district;
    CHECK_FALSE(districts::pick_for_rival(EDistrict::ROSE_STREET, district));

    // a new rival takes its businesses from the free ones of each district
    gangs().set_businesses(Counts{40, 0, 0, 0});
    cRival& rival = rivals().CreateRival(establishment::EClass::SALON, "brothel_2", 6000, 0, 5, 30);
    CHECK(rival.businesses() == 30);
    CHECK(rival.m_Businesses[0] == 0);
}

TEST_CASE("districts: whoever holds a brothel's district gets its guests") {
    test_game::sHeadlessGame game;
    empty_town();
    for (int i = 0; i < 8; ++i) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20);
        REQUIRE(girl);
        game.brothel->add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = JOB_WHOREBROTHEL;
    }
    auto night = [&]() {
        g_Dice.seed(36u);
        game.brothel->m_Events.Clear();
        g_Game->customers().GenerateCustomers(*game.brothel, true);
        return g_Game->customers().GetNumCustomers();
    };
    auto told = [&](const std::string& text) {
        for (int i = 0; i < game.brothel->m_Events.GetNumEvents(); ++i) {
            if (game.brothel->m_Events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    };
    REQUIRE(districts::home_of(game.brothel->lot()) == EDistrict::ROSE_STREET);
    const int neutral = night();
    REQUIRE(neutral >= 10);
    gangs().set_businesses(Counts{21, 0, 0, 0});
    CHECK(night() == neutral + neutral / 10);
    CHECK(told("You hold most of the businesses in Rose Street, and your men send"));

    // a brothel in the Market goes by the Market, not by Rose Street
    game.brothel->set_lot("centre");
    CHECK(night() == neutral);
    gangs().set_businesses(Counts{0, 41, 0, 0});
    CHECK(night() == neutral + neutral / 10);
    CHECK(told("in the Market"));
    gangs().set_businesses(Counts{});
    cRival& rival = rivals().CreateRival(establishment::EClass::DIVE, "brothel_2", 6000, 0, 5, 0);
    rival.m_Businesses = Counts{0, 41, 0, 0};
    CHECK(night() == neutral - neutral / 10);
    CHECK(told(rival.m_Name + " holds most of the businesses in the Market, and its men steer"));
}

TEST_CASE("districts: saved and loaded, and an old save is split") {
    g_Dice.seed(35u);
    test_game::sHeadlessGame game;
    empty_town();
    gangs().set_businesses(Counts{3, 4, 5, 6});
    gangs().extortion_target(EDistrict::LOWER_TOWN);
    cRival& rival = rivals().CreateRival(establishment::EClass::DIVE, "brothel_2", 6000, 0, 5, 0);
    rival.m_Businesses = Counts{7, 0, 1, 2};

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    gangs().SaveGangsXML(*root);
    rivals().SaveRivalsXML(*root);

    cGangManager loaded_gangs;
    REQUIRE(loaded_gangs.LoadGangsXML(root->FirstChildElement("Gang_Manager")));
    CHECK(loaded_gangs.businesses() == Counts{3, 4, 5, 6});
    CHECK(loaded_gangs.extortion_target() == EDistrict::LOWER_TOWN);
    cRivalManager loaded_rivals;
    REQUIRE(loaded_rivals.LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    REQUIRE(loaded_rivals.GetNumRivals() == 1);
    CHECK(loaded_rivals.GetRival(0)->m_Businesses == Counts{7, 0, 1, 2});
}

TEST_CASE("districts: save format 8 splits the businesses and tells the player") {
    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse(R"(<Root SaveFormat="7"><Rival_Manager><Rivals>
        <Rival Name="One" Lot="brothel_2" BusinessesExtort="30"/>
        <Rival Name="Two" Lot="brothel_3" BusinessesExtort="25"/>
    </Rivals></Rival_Manager><Gang_Manager BusinessesExtort="100"/></Root>)") == tinyxml2::XML_SUCCESS);
    auto& root = *doc.FirstChildElement("Root");
    auto report = save_format::upgrade(root);
    CHECK(report.From == 7);
    auto* gang_manager = root.FirstChildElement("Gang_Manager");
    Counts player;
    REQUIRE(districts::load_counts(*gang_manager, "Businesses-", player));
    // split by the four districts of stage 3c, 16, 32, 20 and 32; then format 12 cuts the Harbour out of the Market
    // (an eighth, 4) and Lower Town (three eighths, 12)
    CHECK(player == Counts{16, 28, 20, 20, 16});
    CHECK(std::string(gang_manager->Attribute("ExtortIn")) == "market");
    CHECK_FALSE(gang_manager->Attribute("BusinessesExtort"));
    Counts held = player;
    int rivals_total = 0;
    for (auto* rival = root.FirstChildElement("Rival_Manager")->FirstChildElement("Rivals")->FirstChildElement("Rival");
         rival; rival = rival->NextSiblingElement("Rival")) {
        Counts counts;
        REQUIRE(districts::load_counts(*rival, "Businesses-", counts));
        rivals_total += districts::total(counts);
        for (int i = 0; i < districts::COUNT; ++i) held[i] += counts[i];
    }
    CHECK(rivals_total == 55);
    for (EDistrict d : districts::ALL) CHECK(districts::at(held, d) <= districts::data(d).Businesses);
    // and the next format gives the rivals their characters (Stage3cDiplomacyTests), format 12 the Harbour
    REQUIRE(report.Notes.size() == 3);
    CHECK(report.Notes[0].find("100 businesses were spread over them") != std::string::npos);
    CHECK(report.Notes[0].find("32 in the Market") != std::string::npos);
    CHECK(report.Notes[2].find("16 of your businesses there now count in the Harbour") != std::string::npos);
    // two dives stay where they are: the dive's lots are brothel_3 and brothel_2
    CHECK(std::string(root.FirstChildElement("Rival_Manager")->FirstChildElement("Rivals")->FirstChildElement("Rival")
                              ->Attribute("Lot")) == "brothel_2");
}

// A measurement, not a test: a year of a passive player (no gangs) and the four rivals of a new game. How the rivals
// spread over the districts, and how often one of them takes Rose Street (the study's target: in 5 to 20 % of the
// years, a threat and not a certainty). WM_RUNS sets the number of runs (16).
TEST_CASE("districts measurement: the rivals of a passive year" * doctest::skip()) {
    int runs = 16;
    if (const char* env = std::getenv("WM_RUNS")) runs = std::atoi(env);
    // stage 6c: HOSTILE=n keeps every rival's attitude to the player at -n or below all year, as a player who keeps
    // offending them would (they go for the districts of his brothels, after their homes)
    const int hostile_to = std::getenv("HOSTILE") ? -std::atoi(std::getenv("HOSTILE")) : 0;
    int rose_taken = 0;
    int first_week_sum = 0;
    Counts start_sum{};
    Counts end_sum{};
    int max_rose_sum = 0;
    int attitude_sum = 0, rivals_count = 0, hostile = 0;    // stage 3c: what the rivals think of a passive player
    for (int run = 0; run < runs; ++run) {
        g_Dice.seed(1000u + run);
        test_game::sHeadlessGame game;
        // as the new game screen does
        rivals().CreateStartingRivals();
        for (const auto& rival : rivals().GetRivals()) {
            for (int i = 0; i < districts::COUNT; ++i) start_sum[i] += rival->m_Businesses[i];
        }
        int first = 0;
        int max_rose = 0;
        for (int week = 1; week <= 52; ++week) {
            if (hostile_to < 0) {
                for (auto& rival : rivals().GetRivals()) {
                    if (rival->m_Attitude.points() > hostile_to)
                        rival->m_Attitude.change(hostile_to - rival->m_Attitude.points(), "the test");
                }
            }
            g_Game->NextWeek();
            scripting::answer_headless_dialogs();
            for (const auto& rival : rivals().GetRivals()) max_rose = std::max(max_rose, rival->m_Businesses[0]);
            if (!first && districts::rival_majority(EDistrict::ROSE_STREET)) first = week;
        }
        for (const auto& rival : rivals().GetRivals()) {
            for (int i = 0; i < districts::COUNT; ++i) end_sum[i] += rival->m_Businesses[i];
            attitude_sum += rival->m_Attitude.points();
            ++rivals_count;
            if (rival->m_Attitude.points() < 0) ++hostile;
        }
        if (first) {
            ++rose_taken;
            first_week_sum += first;
        }
        max_rose_sum += max_rose;
        std::printf("run %2d: most of Rose Street held by one rival %2d%s\n", run, max_rose,
                    first ? (", majority from week " + std::to_string(first)).c_str() : "");
    }
    std::printf("\nRose Street taken by a rival within a year: %d of %d runs", rose_taken, runs);
    if (rose_taken) std::printf(" (on average from week %d)", first_week_sum / rose_taken);
    std::printf("\nmost of Rose Street held by one rival: %.1f on average\n", max_rose_sum / double(runs));
    // stage 6b: every district, the Harbour too
    std::string start_text, end_text, names;
    for (EDistrict d : districts::ALL) {
        char number[32];
        std::snprintf(number, sizeof(number), "%s%.1f", start_text.empty() ? "" : " / ",
                      districts::at(start_sum, d) / double(runs));
        start_text += number;
        std::snprintf(number, sizeof(number), "%s%.1f", end_text.empty() ? "" : " / ",
                      districts::at(end_sum, d) / double(runs));
        end_text += number;
        names += (names.empty() ? "" : " / ") + std::string(districts::name(d));
    }
    std::printf("the rivals' businesses (all rivals, average): start %s, after a year %s (%s)\n", start_text.c_str(),
                end_text.c_str(), names.c_str());
    std::printf("the rivals' attitude after a year: %.1f on average, %d of %d below 0\n",
                rivals_count ? attitude_sum / double(rivals_count) : 0.0, hostile, rivals_count);
}
