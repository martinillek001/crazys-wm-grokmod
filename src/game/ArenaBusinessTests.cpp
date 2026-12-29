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


// Stage 5 of the arena: the arena as a business (ArenaBusiness.h) and the stories of the fighters (League.h).

#include "doctest.h"
#include "HeadlessTestGame.h"
#include <algorithm>
#include <functional>
#include <initializer_list>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <SDL.h>
#include <tinyxml2.h>
#include "ArenaBusiness.h"
#include "ArenaKit.h"
#include "Establishment.h"
#include "Factions.h"
#include "Gladiators.h"
#include "IGame.h"
#include "InterfaceProcesses.h"
#include "League.h"
#include "Patrons.h"
#include "cGold.h"
#include "cNameList.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "character/sGirl.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "jobs/sGirlShiftData.h"
#include "screens/cGirlSheet.h"
#include "screens/cHud.h"
#include "screens/cScreenBuildingSetup.h"
#include "screens/cScreenLeague.h"
#include "traits/ids.h"
#include "widgets/cTextItem.h"

extern cRng g_Dice;
extern cNameList g_GirlNameList, g_BoysNameList, g_SurnameList;

namespace {
    using arena::EClass;
    using gladiators::EStyle;

    constexpr unsigned EVERYTHING = arena::STANDS | arena::INFIRMARY | arena::FENCE | arena::BOXES;

    league::cLeague& the_league() { return g_Game->league(); }

    sArena& new_arena(EClass c = EClass::CITY, unsigned equipment = arena::STANDS | arena::INFIRMARY) {
        g_Game->gold().misc_credit(100000);
        auto& building = g_Game->buildings().AddBuilding(BrothelCreationData{30, "Sands", BuildingType::ARENA});
        auto& result = dynamic_cast<sArena&>(building);
        result.business() = {c, equipment};
        return result;
    }

    std::shared_ptr<sGirl> fighter(int level, const std::string& name = "Mira", double experience = 40, int style = gladiators::ICE) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE,
                           STAT_INTELLIGENCE, STAT_CHARISMA, STAT_BEAUTY}) girl->set_stat(stat, level);
        girl->set_stat(STAT_FAME, 0);
        girl->set_stat(STAT_HEALTH, 100);
        girl->m_Gladiator.Experience = experience;
        girl->m_Gladiator.Style = style;
        return girl;
    }

    void refresh(sGirl& girl, JOBS night = JOB_FIGHTARENAGIRLS) {
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
        girl.set_stat(STAT_HAPPINESS, 100);
        girl.set_stat(STAT_OBEDIENCE, 100);
        girl.m_DayJob = JOB_RESTING;
        girl.m_NightJob = night;
        girl.m_Gladiator.HealedWeek = 0;
    }

    template<class Events> bool says(const Events& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }

    bool says_news(const std::string& text) {
        const auto& news = the_league().news();
        return std::any_of(news.begin(), news.end(), [&](const std::string& line) { return line.find(text) != std::string::npos; });
    }

    /// What her sheet says about a line of the arena.
    std::string sheet(sGirl& girl, const std::string& label) {
        for (const auto& page : build_girl_sheet(girl).pages) {
            for (const auto& section : page.sections) {
                if (section.title != "Arena") continue;
                for (const auto& row : section.rows) if (row.label == label) return row.value;
            }
        }
        return "";
    }

    bool valid(JOBS job, const sGirl& girl, bool night) { return g_Game->job_manager().get_job(job)->IsJobValid(girl, night).IsValid; }

    /// Changes what the league knows of a girl, by way of its save.
    void rewrite(const std::function<void(tinyxml2::XMLElement&)>& change) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("League");
        doc.InsertEndChild(el);
        the_league().save(*el);
        change(*el);
        the_league().load(el);
    }

    void rewrite(const sGirl& girl, const std::function<void(tinyxml2::XMLElement&)>& change) {
        const int id = the_league().find(girl)->Id;
        rewrite([&](tinyxml2::XMLElement& el) {
            for (auto* node = el.FirstChildElement("Fighter"); node; node = node->NextSiblingElement("Fighter")) {
                if (node->IntAttribute("Id") == id) change(*node);
            }
        });
    }

    /// What the arena pays for one fight of this style in this league, of 1000.
    int pays(sArena& arena, int style, int league, bool rivals = false, double announcer = 0) {
        auto girl = fighter(50, "Mira", 40, style);
        sGirlShiftData shift(girl.get(), nullptr, JOB_FIGHTARENAGIRLS);
        arena.record_fight(shift, 100, 1000, league, rivals);
        if (announcer > 0) arena.record_announcer(announcer);
        arena.OnEndShift(true);
        return shift.Earnings;
    }

    struct sNames {
        sNames() { LoadNames(); }
        ~sNames() {
            g_GirlNameList = girls;
            g_BoysNameList = boys;
            g_SurnameList = surnames;
        }
        const cNameList girls = g_GirlNameList, boys = g_BoysNameList, surnames = g_SurnameList;
    };
}

TEST_CASE("Business: a new arena is a courtyard, and one of an older save a city arena") {
    test_game::sHeadlessGame game;
    auto& building = g_Game->buildings().AddBuilding(BrothelCreationData{20, "Sands", BuildingType::ARENA});
    auto& arena = dynamic_cast<sArena&>(building);
    CHECK(arena.business().Class == EClass::COURTYARD);
    CHECK(arena.business().Equipment == 0);
    CHECK(arena.full_fights() == 3);

    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Building");
    doc.InsertEndChild(el);
    arena.save_xml(*el);
    sArena same;
    same.load_xml(*el);
    CHECK(same.business().Class == EClass::COURTYARD);
    CHECK(same.business().Equipment == 0);

    // from before the classes
    el->DeleteAttribute("ArenaClass");
    sArena old;
    old.load_xml(*el);
    CHECK(old.business().Class == EClass::CITY);
    CHECK(old.business().has(arena::STANDS | arena::INFIRMARY));
    CHECK_FALSE(old.business().has(arena::BOXES));
    CHECK(old.full_fights() == sArena::FULL_FIGHTS);

    arena.business() = {EClass::COLOSSEUM, EVERYTHING, 17};
    auto* rich = doc.NewElement("Building");
    doc.InsertEndChild(rich);
    arena.save_xml(*rich);
    sArena again;
    again.load_xml(*rich);
    CHECK(again.business().Class == EClass::COLOSSEUM);
    CHECK(again.business().Equipment == EVERYTHING);
    CHECK(again.business().InfirmaryFree == 17);
    CHECK(arena::of(*game.brothel) == nullptr);
}

TEST_CASE("Business: a class needs its equipment and a licence of the city hall") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena(EClass::COURTYARD, 0);
    CHECK(arena::why_not_upgrade(arena) == "A city arena needs stands and infirmary first.");
    CHECK_FALSE(arena::upgrade(arena));
    const int before = g_Game->gold().ival();
    REQUIRE(arena::buy(arena, arena::STANDS));
    CHECK(before - g_Game->gold().ival() == 3000);
    CHECK_FALSE(arena::buy(arena, arena::STANDS));
    CHECK(arena::why_not_upgrade(arena) == "A city arena needs infirmary first.");
    REQUIRE(arena::buy(arena, arena::INFIRMARY));
    CHECK(arena::why_not_upgrade(arena).empty());
    CHECK(arena::licence_price(arena) == 6000);

    // the thanks of the city hall for a won tournament hold for an arena, too, once
    auto champion = fighter(90);
    the_league().thank(league::CITY_HALL, *champion);
    CHECK(arena::licence_price(arena) == 4500);
    const int price = arena::licence_price(arena), gold = g_Game->gold().ival();
    REQUIRE(arena::upgrade(arena));
    CHECK(gold - g_Game->gold().ival() == price);
    CHECK(the_league().licence_discount() == 0);
    CHECK(arena.business().Class == EClass::CITY);

    CHECK(arena::why_not_upgrade(arena) == "A colosseum needs rune fence and boxes first.");
    REQUIRE(arena::buy(arena, arena::FENCE));
    REQUIRE(arena::buy(arena, arena::BOXES));
    g_Game->factions().change(factions::EFaction::CITY_HALL, -200, "test");
    CHECK(arena::why_not_upgrade(arena).find("will not license a colosseum") != std::string::npos);
    g_Game->factions().change(factions::EFaction::CITY_HALL, 100, "test");
    REQUIRE(arena::upgrade(arena));
    CHECK(arena.business().Class == EClass::COLOSSEUM);
    CHECK(arena::licence_price(arena) == 0);
    CHECK_FALSE(arena::upgrade(arena));

    // nothing without the gold, and nothing for a brothel
    auto& poor = new_arena(EClass::COURTYARD, arena::STANDS | arena::INFIRMARY);
    g_Game->gold().zero();
    CHECK_FALSE(arena::upgrade(poor));
    CHECK_FALSE(arena::buy(poor, arena::FENCE));
    CHECK(poor.business().Class == EClass::COURTYARD);
    CHECK_FALSE(arena::upgrade(*game.brothel));
}

TEST_CASE("Business: each crowd has its styles, and weapons and magic are equal in all of them") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    for (EClass c : {EClass::COURTYARD, EClass::CITY, EClass::COLOSSEUM}) {
        for (int budget : {0, 300, 2000}) {
            CAPTURE(static_cast<int>(c));
            CAPTURE(budget);
            arena.business().Class = c;
            arena.m_AdvertisingBudget = budget;
            const auto crowd = arena::crowd(arena);
            CHECK(crowd.Poor + crowd.Middle + crowd.Rich == 100);
            double weapons = 0, magic = 0;
            for (int style = 0; style < gladiators::NUM_STYLES; ++style) {
                const double factor = arena::style_factor(crowd, style);
                CHECK(factor >= 0.9);
                CHECK(factor <= 1.1);
                (gladiators::data(EStyle(style)).Magic ? magic : weapons) += factor;
            }
            CHECK(weapons == doctest::Approx(magic));
        }
    }
    arena.m_AdvertisingBudget = 0;
    arena.business().Class = EClass::CITY;
    // the amounts of the league hold for a city arena: on the average it neither adds nor takes
    double all = 0;
    for (int style = 0; style < gladiators::NUM_STYLES; ++style) all += arena::style_factor(arena::crowd(arena), style);
    CHECK(all / gladiators::NUM_STYLES == doctest::Approx(1));
    CHECK(arena::styles_text(arena::crowd(arena), true) == "berserkers and fire mages");
    CHECK(arena::styles_text(arena::crowd(arena), false) == "swordswomen and illusionists");
    arena.business().Class = EClass::COLOSSEUM;
    CHECK(arena::styles_text(arena::crowd(arena), true) == "swordswomen and illusionists");
    // the nobles like weapons as much as magic
    int weapons = 0, magic = 0;
    std::vector<int> fans(gladiators::NUM_STYLES);
    for (const auto& patron : patrons::all()) {
        CAPTURE(patron.Name);
        CHECK(patron.Fighters.size() == 2);
        for (const int style : patron.Fighters) {
            ++(gladiators::data(EStyle(style)).Magic ? magic : weapons);
            ++fans[style];
        }
    }
    CHECK(weapons == magic);
    CHECK(*std::min_element(fans.begin(), fans.end()) >= 3);
}

TEST_CASE("Business: what a fight brings in each class") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    using namespace gladiators;
    CHECK(pays(arena, ICE, league::BRONZE) == 1000);
    CHECK(pays(arena, ICE, league::SILVER) == 1000);
    CHECK(pays(arena, ICE, league::GOLD) == 850);
    CHECK(pays(arena, FIRE, league::BRONZE) == 1100);
    CHECK(pays(arena, ILLUSION, league::BRONZE) == 900);
    CHECK(pays(arena, ICE, league::BRONZE, true) == 1250);
    CHECK(pays(arena, ICE, league::NUM_LEAGUES) == 1000);

    arena.business() = {EClass::COURTYARD, 0};
    CHECK(pays(arena, BERSERKER, league::QUALIFICATION) == 1100);
    CHECK(pays(arena, BERSERKER, league::SILVER) == 935);

    arena.business() = {EClass::COLOSSEUM, EVERYTHING};
    CHECK(pays(arena, ICE, league::GOLD) == 1150);
    CHECK(pays(arena, SWORD, league::QUALIFICATION) == 1265);

    SUBCASE("the announcer wins the crowd over for what it does not like") {
        arena.business() = {EClass::CITY, 0};
        CHECK(arena::announcer_points(100) == doctest::Approx(0.05));
        CHECK(pays(arena, ILLUSION, league::BRONZE, false, 100) == 950);
        CHECK(pays(arena, ILLUSION, league::BRONZE, false, 400) == 1000);
        CHECK(pays(arena, ICE, league::BRONZE, false, 200) == 1100);
        CHECK(pays(arena, FIRE, league::BRONZE, false, 200) == 1100);        // she likes her anyway
        CHECK(says(arena.m_Events, "Your announcer won the crowd over for your fighters. It paid 50 gold more."));
        // she has to do it every night
        CHECK(pays(arena, ILLUSION, league::BRONZE) == 900);
    }
    SUBCASE("the posters bring richer guests") {
        arena.business() = {EClass::CITY, 0};
        CHECK(establishment::can_advertise(arena));
        arena.m_AdvertisingBudget = 300;
        CHECK(arena::crowd(arena).Posters == 10);
        CHECK(arena::crowd(arena).Rich == 25);
        CHECK(pays(arena, ICE, league::BRONZE) == 1075);
        CHECK(arena.m_AdvertisingGold == 75);
        const int costs = arena.m_Finance.total_upkeep();
        arena.OnEndWeek();
        CHECK(arena.m_Finance.total_upkeep() > costs);
        CHECK(says(arena.m_Events, "The rich guests they brought paid about 75 gold more."));
    }
    SUBCASE("without stands the crowd pays in full for three fights") {
        for (const unsigned equipment : {0u, unsigned(arena::STANDS)}) {
            arena.business() = {EClass::CITY, equipment};
            std::vector<std::shared_ptr<sGirl>> girls;
            std::vector<std::unique_ptr<sGirlShiftData>> shifts;
            for (int i = 0; i < 9; ++i) {
                girls.push_back(fighter(50));
                shifts.push_back(std::make_unique<sGirlShiftData>(girls.back().get(), nullptr, JOB_FIGHTARENAGIRLS));
                arena.record_fight(*shifts.back(), 100, 1000, league::BRONZE);
            }
            arena.OnEndShift(true);
            int full = 0, half = 0;
            for (const auto& shift : shifts) {
                full += shift->Earnings == 1000;
                half += shift->Earnings == 500;
            }
            CHECK(full == (equipment ? 4 : 3));
            CHECK(half == 4);
        }
    }
}

TEST_CASE("Business: the announcer is a job of the night, one in an arena") {
    g_Dice.seed(4);
    const sNames names_of_the_game;
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto runa = fighter(60, "Runa", 40, gladiators::ILLUSION), petra = fighter(80, "Petra"), wilma = fighter(80, "Wilma");
    for (auto& girl : {runa, petra, wilma}) arena.add_girl(girl);
    refresh(*runa);
    refresh(*petra, JOB_ANNOUNCER);
    refresh(*wilma, JOB_RESTING);
    CHECK(arena::has_announcer(arena));
    CHECK_FALSE(valid(JOB_ANNOUNCER, *petra, false));
    g_Game->NextWeek();
    CHECK(says(arena.m_Events, "Your announcer won the crowd over for your fighters."));
    // nobody fights
    refresh(*runa, JOB_RESTING);
    refresh(*petra, JOB_ANNOUNCER);
    g_Game->NextWeek();
    CHECK(says(petra->GetEvents(), "had nobody to announce"));
    CHECK(game.sink->errors.empty());
}

TEST_CASE("Business: the infirmary heals one wound in four weeks a week sooner") {
    g_Dice.seed(11);
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto girl = fighter(50, "Runa");
    arena.add_girl(girl);
    auto wound = [&] {
        for (int tries = 0; tries < 2000; ++tries) {
            refresh(*girl);
            gladiators::sResult result;
            gladiators::suffer(*girl, result);
            if (result.Wounded) return result;
        }
        return gladiators::sResult{};
    };
    auto first = wound();
    REQUIRE(first.Wounded);
    CHECK(first.Infirmary);
    CHECK(first.WeeksOut == gladiators::WOUND_WEEKS - 1);
    auto second = wound();
    CHECK_FALSE(second.Infirmary);
    CHECK(second.WeeksOut == gladiators::WOUND_WEEKS);
    for (int week = 0; week < arena::INFIRMARY_WEEKS; ++week) g_Game->advance_date();
    CHECK(wound().Infirmary);
    for (int week = 0; week < arena::INFIRMARY_WEEKS; ++week) g_Game->advance_date();
    arena.business().Equipment = arena::STANDS;
    CHECK_FALSE(wound().Infirmary);
}

TEST_CASE("Business: two women who have beaten each other are rivals") {
    g_Dice.seed(21);
    const sNames names_of_the_game;
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto runa = fighter(60, "Runa");
    arena.add_girl(runa);
    refresh(*runa);
    the_league().seed(3);
    // she is in the bronze league, and has beaten one of the women there and lost to her
    the_league().sign_up();
    const auto* first = the_league().table(league::BRONZE)[10];
    const int other = first->Id;
    const std::string name = first->Name;
    const int points = first->Points;
    rewrite(*runa, [&](tinyxml2::XMLElement& node) {
        node.SetAttribute("League", league::BRONZE);
        node.SetAttribute("Past", (std::to_string(other) + " 1 1").c_str());
        node.SetAttribute("Points", points + 6);
        node.SetAttribute("Rival", other);
    });
    runa->m_Gladiator.Opponent = {};
    const auto* her = the_league().find(*runa);
    REQUIRE(the_league().rival(*her));
    CHECK(the_league().rival(*her)->Name == name);
    // she would meet somebody with as many points, but the rival comes first
    CHECK(gladiators::opponent(*runa).Name == name);
    g_Game->NextWeek();
    CHECK(says(runa->GetEvents(), "The two are old rivals"));
    CHECK(says(runa->GetEvents(), "The two are rivals, and that brought a quarter more."));
    her = the_league().find(*runa);
    REQUIRE(her->Past.count(other));
    CHECK(her->Past.at(other).Wins + her->Past.at(other).Losses == 3);

    SUBCASE("once a season without an announcer") {
        int met = 0;
        for (int week = 0; week < 10; ++week) {
            refresh(*runa);
            met += gladiators::opponent(*runa).Name == name;
            g_Game->NextWeek();
        }
        CHECK(met == 0);
    }
    SUBCASE("every fourth week with one") {
        auto petra = fighter(80, "Petra");
        arena.add_girl(petra);
        int met = 0;
        for (int week = 0; week < 10; ++week) {
            refresh(*runa);
            refresh(*petra, JOB_ANNOUNCER);
            rewrite(*runa, [&](tinyxml2::XMLElement& node) {        // the quarrel goes on, whoever won
                node.SetAttribute("Rival", other);
                node.SetAttribute("Past", (std::to_string(other) + " 2 2").c_str());
            });
            met += gladiators::opponent(*runa).Name == name;
            g_Game->NextWeek();
        }
        CHECK(met >= 1);
        CHECK(met <= 3);
    }
    SUBCASE("until one of them is three wins ahead") {
        int weeks = 0;
        for (; weeks < 60 && the_league().find(*runa)->Rival == other; ++weeks) {
            rewrite(*runa, [&](tinyxml2::XMLElement& node) {
                node.SetAttribute("Past", (std::to_string(other) + " 4 2").c_str());
                node.SetAttribute("Met", "");
            });
            for (int i = 0; i < 8; ++i) runa->set_skill_direct(SKILL_MAGIC, 100);
            runa->m_Gladiator.Experience = 100;
            refresh(*runa);
            runa->m_Gladiator.Opponent = {};
            g_Game->NextWeek();
        }
        CHECK(weeks < 60);
    }
}

TEST_CASE("Business: a rivalry begins by itself") {
    g_Dice.seed(33);
    const sNames names_of_the_game;
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    // the last one is here only so that the two are never short of somebody to fight
    auto runa = fighter(60, "Runa"), odile = fighter(60, "Odile");
    arena.add_girl(runa);
    arena.add_girl(odile);
    int fights = 0;
    for (; fights < 60; ++fights) {
        for (auto& girl : {runa, odile}) refresh(*girl);
        the_league().sign_up();
        const int first = the_league().find(*runa)->Id, second = the_league().find(*odile)->Id;
        if (the_league().find(*runa)->Rival) break;
        // the arena sends the two against each other every week
        rewrite([&](tinyxml2::XMLElement& el) {
            for (auto* node = el.FirstChildElement("Fighter"); node; node = node->NextSiblingElement("Fighter")) node->SetAttribute("FoughtWeek", -1);
        });
        runa->m_Gladiator.Opponent = the_league().as_opponent(*the_league().find(second));
        odile->m_Gladiator.Opponent = the_league().as_opponent(*the_league().find(first));
        runa->m_Gladiator.Opponent.Week = odile->m_Gladiator.Opponent.Week = g_Game->get_weeks_played();
        const auto bout = the_league().fight(*runa, [](const sGirl&) { return true; });
        REQUIRE(bout);
        CHECK(bout->Opponent.Name == "Odile Hale");
        CHECK_FALSE(bout->Rivals);
        g_Game->advance_date();
    }
    CHECK(fights >= 3);
    CHECK(fights < 60);
    const auto* her = the_league().find(*runa);
    CHECK(the_league().rival(*her)->Girl == odile->GetID());
    CHECK(the_league().rival(*the_league().find(*odile))->Girl == runa->GetID());
}

TEST_CASE("Business: the gold league and a year in the silver one give her a nickname") {
    g_Dice.seed(5);
    const sNames names_of_the_game;
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto runa = fighter(60, "Runa"), petra = fighter(60, "Petra"), odile = fighter(60, "Odile");
    for (auto& girl : {runa, petra, odile}) {
        arena.add_girl(girl);
        refresh(*girl);
    }
    the_league().sign_up();
    rewrite(*runa, [](tinyxml2::XMLElement& node) { node.SetAttribute("League", league::GOLD); });
    rewrite(*petra, [](tinyxml2::XMLElement& node) {
        node.SetAttribute("League", league::SILVER);
        node.SetAttribute("HighWeeks", league::NICKNAME_WEEKS - 1);
    });
    rewrite(*odile, [](tinyxml2::XMLElement& node) { node.SetAttribute("League", league::SILVER); });
    the_league().week_end();
    const auto nickname = the_league().find(*runa)->Nickname;
    CHECK_FALSE(nickname.empty());
    CHECK(league::cLeague::full_name(*the_league().find(*runa)) == "Runa Hale, " + nickname);
    CHECK_FALSE(the_league().find(*petra)->Nickname.empty());
    CHECK(the_league().find(*odile)->Nickname.empty());
    CHECK(runa->fame() == league::NICKNAME_FAME);
    CHECK(says_news(nickname));
}

TEST_CASE("Business: a noble becomes the patron of a fighter whose style he likes") {
    g_Dice.seed(8);
    const sNames names_of_the_game;
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 4; ++i) {
        girls.push_back(fighter(70, "Runa" + std::to_string(i), 60, i % 2 ? gladiators::SWORD : gladiators::FIRE));
        arena.add_girl(girls.back());
        refresh(*girls.back());
    }
    the_league().sign_up();
    auto all_silver = [&](const char* form) {
        for (auto& girl : girls) {
            rewrite(*girl, [&](tinyxml2::XMLElement& node) {
                node.SetAttribute("League", league::SILVER);
                node.SetAttribute("Form", form);
            });
        }
    };
    auto with_patrons = [&] {
        std::vector<const league::sFighter*> result;
        for (auto& girl : girls) {
            if (const auto* her = the_league().find(*girl); her->Patron >= 0) result.push_back(her);
        }
        return result;
    };
    auto weeks = [&](int count, const char* form) {
        for (int week = 0; week < count; ++week) {
            all_silver(form);
            the_league().week_end();
            g_Game->advance_date();
        }
    };
    weeks(15, "WLLL");
    CHECK(with_patrons().empty());
    // one of them, and two with boxes. She may lose him when the league sends her down after rounds 6 and 12
    std::size_t most = 0;
    for (int week = 0; week < 26; ++week) {
        weeks(1, "LWLW");
        most = std::max(most, with_patrons().size());
    }
    CHECK(most == 1);
    arena.business().Equipment |= arena::BOXES;
    for (int week = 0; week < 40 && with_patrons().size() < 2; ++week) weeks(1, "LWLW");
    REQUIRE(with_patrons().size() == 2);
    const auto both = with_patrons();
    CHECK(both[0]->Patron != both[1]->Patron);
    int gold = 0;
    for (const auto* her : both) {
        const auto& likes = patrons::cPatrons::patron(her->Patron)->Fighters;
        const auto* girl = the_league().girl(*her);
        CHECK(std::count(likes.begin(), likes.end(), int(gladiators::style(*girl))) == 1);
        const int pay = the_league().patron_pay(*her);
        CHECK(pay >= 100);
        CHECK(pay <= 200);
        gold += pay;
    }
    const int income = arena.m_Finance.total_income();
    arena.OnEndWeek();
    CHECK(arena.m_Finance.total_income() - income == gold);

    // the gold league pays more: 100 to 300 gold in all
    for (int i = 0; i < static_cast<int>(patrons::all().size()); ++i) {
        league::sFighter her;
        her.Patron = i;
        her.League = league::GOLD;
        CHECK(the_league().patron_pay(her) >= 150);
        CHECK(the_league().patron_pay(her) <= 300);
        her.League = league::BRONZE;
        CHECK(the_league().patron_pay(her) == 0);
    }

    SUBCASE("four defeats in a row are too many") {
        weeks(1, "WLLLL");
        // he saw the fights of the week, too
        for (const auto* her : with_patrons()) {
            const auto& form = her->Form;
            CHECK(form.substr(form.size() - 4) != "LLLL");
        }
    }
    SUBCASE("he does not follow her into the bronze league") {
        for (auto& girl : girls) {
            rewrite(*girl, [](tinyxml2::XMLElement& node) {
                node.SetAttribute("League", league::BRONZE);
                node.SetAttribute("Form", "LWLW");
            });
        }
        the_league().week_end();
        CHECK(with_patrons().empty());
        CHECK(says_news("is no longer the patron of"));
    }
}

TEST_CASE("Business: a great career ends with honours") {
    g_Dice.seed(9);
    const sNames names_of_the_game;
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto runa = fighter(80, "Runa", 60), petra = fighter(50, "Petra", 20);
    for (auto& girl : {runa, petra}) {
        arena.add_girl(girl);
        refresh(*girl);
    }
    CHECK(the_league().why_not_retire(*runa) == "She does not fight in the league.");
    the_league().sign_up();
    rewrite(*runa, [](tinyxml2::XMLElement& node) {
        node.SetAttribute("League", league::SILVER);
        node.SetAttribute("Nickname", "the Frost");
        node.SetAttribute("Wins", 70);
        node.SetAttribute("Losses", 21);
    });
    CHECK(the_league().why_not_retire(*runa) == "A career ends with honours from an experience of 80. She has 60.");
    runa->m_Gladiator.Experience = 85;
    runa->m_Gladiator.HealedWeek = g_Game->get_weeks_played() + 2;
    CHECK(the_league().why_not_retire(*runa).find("wounded") != std::string::npos);
    runa->m_Gladiator.HealedWeek = 0;
    CHECK(the_league().why_not_retire(*runa).empty());
    CHECK(the_league().farewell(*runa) == 3 * league::PAY[league::SILVER].Win);
    CHECK(sheet(*runa, "Known as") == "The Frost");
    CHECK(sheet(*runa, "Career").empty());
    CHECK(arena::fame_factor() == doctest::Approx(1));

    const int gold = g_Game->gold().ival();
    const auto text = the_league().retire(*runa);
    CHECK(text.find("Runa Hale, the Frost fought for the last time") == 0);
    CHECK(g_Game->gold().ival() - gold == 3750);
    CHECK(runa->m_Gladiator.Retired);
    CHECK(runa->has_active_trait(traits::ARENA_LEGEND));
    CHECK(runa->m_NightJob == JOB_RESTING);
    CHECK(the_league().find(*runa) == nullptr);
    CHECK_FALSE(the_league().why_not_retire(*runa).empty());
    CHECK(sheet(*runa, "Career") == "Ended with honours");
    CHECK(sheet(*runa, "Known as").empty());
    REQUIRE(the_league().hall_of_fame().size() == 1);
    CHECK(the_league().hall_of_fame()[0].Name == "Runa Hale, the Frost");
    CHECK(the_league().hall_of_fame()[0].Text == "retired from the silver league, 70 won, 21 lost");
    CHECK(arena::fame_factor() == doctest::Approx(1.01));

    // she does not come back, not even by the job
    for (JOBS job : {JOB_FIGHTARENAGIRLS, JOB_FIGHTBEASTS}) CHECK_FALSE(valid(job, *runa, true));
    runa->m_NightJob = JOB_FIGHTARENAGIRLS;
    the_league().sign_up();
    CHECK(the_league().find(*runa) == nullptr);

    // the best Doctore
    auto learns = [&] {
        petra->m_Gladiator.Experience = 20;
        gladiators::learn(*petra, true, 0);
        return petra->m_Gladiator.Experience - 20;
    };
    runa->m_NightJob = JOB_RESTING;
    const double alone = learns();
    runa->m_DayJob = JOB_DOCTORE;
    CHECK(learns() / alone == doctest::Approx(1.40));
    runa->m_Gladiator.Retired = false;
    CHECK(learns() / alone == doctest::Approx(1.25));
    runa->m_Gladiator.Retired = true;

    // a better announcer and guard than before
    for (JOBS job : {JOB_ANNOUNCER, JOB_SECURITY, JOB_CITYGUARD, JOB_RECRUITER}) {
        CAPTURE(static_cast<int>(job));
        const double legend = g_Game->job_manager().get_job(job)->GetPerformance(*runa, true);
        runa->lose_trait(traits::ARENA_LEGEND);
        CHECK(legend > g_Game->job_manager().get_job(job)->GetPerformance(*runa, true));
        runa->gain_trait(traits::ARENA_LEGEND);
    }

    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Girl");
    doc.InsertEndChild(el);
    runa->m_Gladiator.save(*el);
    sGladiator copy;
    copy.load(*el);
    CHECK(copy.Retired);
}

TEST_CASE("Business: the hall of fame keeps the champions and the longest streaks") {
    g_Dice.seed(10);
    const sNames names_of_the_game;
    test_game::sHeadlessGame game;
    the_league().seed(7);
    for (int week = 0; week < 3 * league::SEASON_WEEKS; ++week) {
        the_league().week_end();
        g_Game->advance_date();
    }
    int champions = 0, streaks = 0, last = 1000;
    for (const auto& entry : the_league().hall_of_fame()) {
        CAPTURE(entry.Text);
        CHECK_FALSE(entry.Own);
        CHECK_FALSE(entry.Name.empty());
        if (entry.Kind == league::sLegend::CHAMPION) {
            ++champions;
            CHECK(streaks == 0);
            CHECK(entry.Season == champions);
        } else {
            ++streaks;
            CHECK(entry.Count >= league::STREAK_FROM);
            CHECK(entry.Count <= last);
            last = entry.Count;
        }
    }
    CHECK(champions == 3);
    CHECK(streaks == league::STREAKS);
    CHECK(the_league().own_legends() == 0);
}

TEST_CASE("Business: the big tournament is held in the colosseum of the player") {
    g_Dice.seed(12);
    const sNames names_of_the_game;
    test_game::sHeadlessGame game;
    auto& city = new_arena();
    CHECK(arena::host() == nullptr);
    auto& arena = new_arena(EClass::COLOSSEUM, EVERYTHING);
    CHECK(arena::host() == &arena);
    the_league().sign_up();
    int gates = 0;
    for (int week = 1; week <= league::SEASON_WEEKS; ++week) {
        const int nobility = g_Game->factions().standing(factions::EFaction::NOBILITY);
        g_Game->NextWeek();
        const bool held = says(arena.m_Events, "The big tournament was held in your colosseum. The gate brought 3000 gold");
        CHECK(held == (week == league::SEASON_WEEKS));
        if (held) CHECK(g_Game->factions().standing(factions::EFaction::NOBILITY) > nobility);
        gates += held;
        CHECK_FALSE(says(city.m_Events, "The big tournament was held"));
    }
    CHECK(gates == 1);
}

TEST_CASE("Business: the save keeps the stories") {
    g_Dice.seed(13);
    const sNames names_of_the_game;
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto runa = fighter(60, "Runa");
    arena.add_girl(runa);
    refresh(*runa);
    the_league().sign_up();
    const int other = the_league().table(league::GOLD)[3]->Id;
    rewrite([&](tinyxml2::XMLElement& el) {
        auto* legend = el.GetDocument()->NewElement("Legend");
        legend->SetAttribute("Kind", "retired");
        legend->SetAttribute("Id", 99);
        legend->SetAttribute("Season", 4);
        legend->SetAttribute("Name", "Petra Hale, the Tower");
        legend->SetAttribute("Text", "ended her career");
        legend->SetAttribute("Own", true);
        el.InsertEndChild(legend);
    });
    rewrite(*runa, [&](tinyxml2::XMLElement& node) {
        node.SetAttribute("League", league::GOLD);
        node.SetAttribute("Past", (std::to_string(other) + " 2 1 5 0 3").c_str());
        node.SetAttribute("Rival", other);
        node.SetAttribute("RivalWeek", 7);
        node.SetAttribute("Nickname", "the Frost");
        node.SetAttribute("HighWeeks", 31);
        node.SetAttribute("Streak", 4);
        node.SetAttribute("Patron", "Sir Gawen Holt");
    });
    for (int round = 0; round < 2; ++round) {
        const auto* her = the_league().find(*runa);
        REQUIRE(her);
        CHECK(her->Rival == other);
        CHECK(her->RivalWeek == 7);
        CHECK(her->Past.at(other).Wins == 2);
        CHECK(her->Past.at(5).Losses == 3);
        CHECK(her->Nickname == "the Frost");
        CHECK(her->HighWeeks == 31);
        CHECK(her->Streak == 4);
        REQUIRE(her->Patron >= 0);
        CHECK(patrons::all()[her->Patron].Name == "Sir Gawen Holt");
        CHECK(the_league().own_legends() == 1);
        rewrite([](tinyxml2::XMLElement&) {});
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The screens
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    struct sBusinessUi {
        sBusinessUi(int width, int height) : width(width), height(height) {
            g_Dice.seed(41);
            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetHud(std::make_shared<cHud>());
            ok = true;
        }
        ~sBusinessUi() {
            if (ok) ShutdownInterface();
        }

        void open(const std::shared_ptr<cGameWindow>& window, cBuilding& building) {
            window->SetHasHud(true);
            screen = window.get();
            window_manager().SetActiveBuilding(&building);
            if (known.insert(window->name()).second) window_manager().add_window(window);
            window_manager().PopAll();
            window_manager().push(window->name());
            window_manager().UpdateCurrent();
        }
        cUIWidget* widget(const std::string& name) {
            auto* w = screen->GetWidget(screen->get_id(name));
            REQUIRE_MESSAGE(w, name);
            return w;
        }
        std::string text(const std::string& name) { return dynamic_cast<cTextItem*>(widget(name))->GetText(); }
        void click(const std::string& name) {
            auto* w = widget(name);
            const int x = w->GetXPos() + w->GetWidth() / 2, y = w->GetYPos() + w->GetHeight() / 2;
            window_manager().UpdateMouseMovement(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
        }
        void press(SDL_Keycode key) {
            SDL_Keysym sym{SDL_GetScancodeFromKey(key), key, KMOD_NONE, 0};
            window_manager().OnKeyEvent(sym, true);
            window_manager().OnKeyEvent(sym, false);
        }
        void choose(int option) {
            window_manager().UpdateCurrent();
            for (int i = 0; i <= option; ++i) press(SDLK_DOWN);
            press(SDLK_RETURN);
            for (int i = 0; i < 2; ++i) window_manager().UpdateCurrent();
        }
        void read_message() {
            press(SDLK_RETURN);
            for (int i = 0; i < 2; ++i) window_manager().UpdateCurrent();
        }
        /// Every text fits its box and nothing is outside of the window.
        void check_texts(std::initializer_list<const char*> names) {
            for (const char* name : names) {
                CAPTURE(name);
                auto* w = widget(name);
                CHECK(w->GetXPos() + w->GetWidth() <= width);
                CHECK(w->GetYPos() + w->GetHeight() <= height);
                if (auto* item = dynamic_cast<cTextItem*>(w)) {
                    CAPTURE(item->GetText());
                    CHECK(item->HeightTotal() <= item->GetHeight());
                }
            }
        }
        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
            window_manager().UpdateCurrent();
            if (!folder) return;
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + "_" + std::to_string(width) + ".bmp").c_str());
            SDL_FreeSurface(shot);
        }

        const sNames names_of_the_game;
        test_game::sHeadlessGame game;
        int width;
        int height;
        CGraphics gfx;
        bool ok = false;
        std::set<std::string> known;
        cGameWindow* screen = nullptr;
    };
}

TEST_CASE("Business: the setup of the arena buys its equipment and its class") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        sBusinessUi ui(size.first, size.second);
        if (!ui.ok) return;
        auto& arena = new_arena(EClass::COURTYARD, 0);
        for (int i = 0; i < 4; ++i) arena.add_girl(fighter(60, "Girl" + std::to_string(i)));
        ui.open(std::make_shared<cScreenBuildingSetup>(), arena);
        const auto fits = {"ClassInfo", "EquipmentInfo", "AdvertisingResult", "UpgradeClassButton", "ArenaEquipmentButton"};
        ui.check_texts(fits);
        ui.save("arena_courtyard");
        CHECK(ui.text("AdvertisingHeading") == "Posters");
        CHECK(ui.widget("UpgradeClassButton")->IsDisabled());        // no stands and no infirmary

        ui.click("ArenaEquipmentButton");
        ui.save("arena_equipment");
        ui.choose(4);                                                // not now
        CHECK(arena.business().Equipment == 0);
        ui.click("ArenaEquipmentButton");
        ui.choose(0);
        ui.read_message();
        CHECK(arena.business().has(arena::STANDS));
        ui.click("ArenaEquipmentButton");
        ui.choose(0);                                                // what is left moves up
        ui.read_message();
        CHECK(arena.business().has(arena::INFIRMARY));
        CHECK_FALSE(ui.widget("UpgradeClassButton")->IsDisabled());
        ui.click("UpgradeClassButton");
        ui.read_message();
        CHECK(arena.business().Class == EClass::CITY);
        ui.check_texts(fits);
        ui.save("arena_city");

        for (int i = 0; i < 2; ++i) {
            ui.click("ArenaEquipmentButton");
            ui.choose(0);
            ui.read_message();
        }
        CHECK(arena.business().Equipment == EVERYTHING);
        CHECK(ui.widget("ArenaEquipmentButton")->IsDisabled());
        ui.click("UpgradeClassButton");
        ui.read_message();
        CHECK(arena.business().Class == EClass::COLOSSEUM);
        CHECK(ui.widget("UpgradeClassButton")->IsHidden());
        ui.check_texts(fits);
        ui.save("arena_colosseum");
    }
}

TEST_CASE("Business: the screen of the league ends a career and shows the hall of fame") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        sBusinessUi ui(size.first, size.second);
        if (!ui.ok) return;
        auto& arena = new_arena(EClass::COLOSSEUM, EVERYTHING);
        auto runa = fighter(85, "Runa", 85), mira = fighter(55, "Mira", 30);
        for (auto& girl : {runa, mira}) {
            arena.add_girl(girl);
            girl->m_NightJob = JOB_FIGHTARENAGIRLS;
        }
        for (int week = 0; week < 2 * league::SEASON_WEEKS + 1; ++week) {
            refresh(*runa);
            refresh(*mira);
            g_Game->NextWeek();
        }
        refresh(*runa);
        refresh(*mira);
        REQUIRE(the_league().find(*runa));
        REQUIRE(the_league().find(*mira));
        const int other = the_league().table(league::GOLD).front()->Id;
        rewrite(*runa, [&](tinyxml2::XMLElement& node) {
            node.SetAttribute("League", league::GOLD);
            node.SetAttribute("Past", (std::to_string(other) + " 2 1").c_str());
            node.SetAttribute("Rival", other);
            node.SetAttribute("Nickname", "the Frost");
            node.SetAttribute("Patron", "Sir Gawen Holt");
        });
        ui.open(std::make_shared<cScreenLeague>(), arena);
        const auto own = ui.screen->get_id("OwnList");

        ui.screen->SetSelectedItemInList(own, the_league().find(*mira)->Id);
        CHECK_FALSE(ui.widget("RetireButton")->IsHidden());
        CHECK(ui.widget("RetireButton")->IsDisabled());              // too little experience
        ui.screen->SetSelectedItemInList(own, the_league().find(*runa)->Id);
        CHECK(ui.text("WomanHeading") == "Runa Hale, the Frost");
        CHECK(ui.text("WomanTxt").find("Her rival is ") != std::string::npos);
        CHECK(ui.text("WomanTxt").find("Her patron Sir Gawen Holt pays you ") != std::string::npos);
        CHECK_FALSE(ui.widget("RetireButton")->IsDisabled());
        ui.check_texts({"WomanHeading", "RetireButton", "FameButton"});
        ui.save("fame_details");

        ui.click("RetireButton");
        ui.save("fame_ask");
        ui.choose(1);
        CHECK_FALSE(runa->m_Gladiator.Retired);
        ui.click("RetireButton");
        ui.choose(0);
        ui.read_message();
        CHECK(runa->m_Gladiator.Retired);
        CHECK(ui.screen->GetListBoxSize(own) == 1);
        CHECK(ui.text("TableHeading") == "The Hall of Fame");
        CHECK(ui.widget("TableList")->IsHidden());
        CHECK(ui.screen->GetListBoxSize(ui.screen->get_id("FameList")) == static_cast<int>(the_league().hall_of_fame().size()));
        CHECK(ui.text("TableTxt").find("1 percent more") != std::string::npos);
        ui.check_texts({"TableTxt"});
        ui.save("fame_hall");
    }
}
