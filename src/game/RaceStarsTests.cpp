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


// The famous racers, fourth stage of the races: the 12 stars, their contracts, and the stories and the hall of fame.

#include "doctest.h"
#include "HeadlessTestGame.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <numeric>
#include <set>
#include <tinyxml2.h>
#include "ArenaBusiness.h"
#include "Races.h"
#include "Transfers.h"
#include "Trophies.h"
#include "Patrons.h"
#include "images/ids.h"
#include "traits/ids.h"
#include "xml/util.h"
#include "League.h"
#include "Stable.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "ScreenTestGame.h"
#include "screens/cScreenLeague.h"

extern cRng g_Dice;

namespace {
    using league::EOwner;
    using races::sRacer;

    races::cRaces& the_races() { return g_Game->races(); }
    league::cLeague& the_league() { return g_Game->league(); }
    transfers::cTransfers& market() { return the_league().transfers(); }
    int week_now() { return static_cast<int>(g_Game->get_weeks_played()); }

    struct sRaceGame {
        explicit sRaceGame(bool stables = true) {
            g_Dice.seed(17);
            the_league().seed(17);
            g_Game->gold().misc_credit(500000);
            arena = &dynamic_cast<sArena&>(g_Game->buildings().AddBuilding(BrothelCreationData{30, "Sands", BuildingType::ARENA}));
            arena->business() = {arena::EClass::CITY, arena::STANDS | arena::INFIRMARY | (stables ? arena::STABLES : 0)};
            auto& rivals = g_Game->rivals();
            while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
            rival = &rivals.CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 20000, 0, 12, 5);
        }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
        sArena* arena = nullptr;
        cRival* rival = nullptr;
    };

    const sRacer& named(const std::string& name) {
        for (const auto& [id, racer] : the_races().racers()) if (racer.Name == name) return racer;
        FAIL("nobody has the name " << name);
        return the_races().racers().begin()->second;
    }

    void rewrite(const std::function<void(tinyxml2::XMLElement&)>& change) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("Races");
        doc.InsertEndChild(el);
        the_races().save(*el);
        change(*el);
        the_races().load(el);
    }

    void rewrite(int id, const std::function<void(tinyxml2::XMLElement&)>& change) {
        rewrite([&](tinyxml2::XMLElement& el) {
            for (auto* node = el.FirstChildElement("Racer"); node; node = node->NextSiblingElement("Racer")) if (node->IntAttribute("Id") == id) change(*node);
        });
    }

    void rewrite_league(const std::function<void(tinyxml2::XMLElement&)>& change) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("League");
        doc.InsertEndChild(el);
        the_league().save(*el);
        change(*el);
        the_league().load(el);
    }

    void forget_offers(int id) {
        rewrite_league([&](tinyxml2::XMLElement& el) {
            for (const char* week : {"OfferWeek", "NewWeek", "SaleWeek", "LureWeek"}) el.FirstChildElement("Transfers")->DeleteAttribute(week);
        });
        rewrite(id, [](tinyxml2::XMLElement& node) { node.DeleteAttribute("RefusedWeek"); });
    }

    /// Nobody in the gold league is one of the three best of the year, who are not to be had.
    void not_the_best(int id) {
        rewrite([&](tinyxml2::XMLElement& el) {
            int best = 0;
            for (auto* node = el.FirstChildElement("Racer"); node; node = node->NextSiblingElement("Racer")) {
                node->DeleteAttribute("Seasons");
                if (node->IntAttribute("Id") != id && best < transfers::UNTOUCHABLE) node->SetAttribute("Seasons", "900 0 0 0"), ++best;
            }
        });
    }

    /// She signs, however often he has to ask.
    sGirl& win_over(const std::string& name, transfers::sPromise promise = {}) {
        const int id = named(name).Id;
        not_the_best(id);
        transfers::sAnswer answer;
        for (int tries = 0; tries < 200 && !answer.Yes; ++tries) {
            answer = market().offer(-id, promise);
            if (answer.Yes) break;
            REQUIRE_MESSAGE(answer.Text.find("turned you down") != std::string::npos, answer.Text);
            forget_offers(id);
        }
        REQUIRE(answer.Yes);
        return *the_races().girl(*the_races().find(id));
    }

    void refresh(sGirl& girl) {
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
        girl.set_stat(STAT_HAPPINESS, 100);
        girl.set_stat(STAT_OBEDIENCE, 100);
        girl.m_DayJob = JOB_RACER;
        girl.m_NightJob = JOB_RESTING;
        girl.m_Gladiator.HealedWeek = 0;
    }

    void only_the_leagues() {
        the_races().week_end();
        the_league().week_end();
        g_Game->advance_date();
    }

    bool told(const std::string& text) {
        for (const auto* news : {&the_league().news(), &the_races().news()}) {
            for (const auto& line : *news) if (line.find(text) != std::string::npos) return true;
        }
        return false;
    }
}

TEST_CASE("Race stars: each of the 12 has her wish, what she can not stand and a rival among the others") {
    std::set<std::string> names, all;
    for (const auto& star : races::stars()) names.insert(star.Racer.Name);
    REQUIRE(names.size() == 12);
    all = names;
    for (const auto& star : league::stars()) CHECK_MESSAGE(all.insert(star.Fighter.Name).second, star.Fighter.Name);
    CHECK(names.count("Eowyn"));
    CHECK(league::star("Eowyn") == nullptr);
    REQUIRE(league::star("Drahomira"));
    CHECK(league::star("Drahomira")->Fighter.Skills == 90);
    int free_women = 0;
    std::map<int, int> ways;
    for (const auto& star : races::stars()) {
        CAPTURE(star.Racer.Name);
        const auto& terms = star.Racer.Terms;
        CHECK(terms.Wish != transfers::NO_WISH);
        CHECK(terms.Second != transfers::NO_WISH);
        CHECK(terms.Wish != terms.Second);
        CHECK(terms.Dislike != transfers::NO_DISLIKE);
        CHECK((terms.Wish == transfers::FRIEND || terms.Second == transfers::FRIEND) == (all.count(terms.Friend) == 1));
        CHECK((terms.Dislike == transfers::WOMAN) == (names.count(terms.Foe) == 1));
        CHECK(star.Traits.size() == 3);
        CHECK(star.Story.size() > 200);
        REQUIRE(races::star(star.Rival));
        CHECK(races::star(star.Rival)->Rival == star.Racer.Name);
        free_women += star.Racer.Owner.empty();
        ++ways[static_cast<int>(std::max_element(star.Racer.Parts.begin(), star.Racer.Parts.end()) - star.Racer.Parts.begin())];
    }
    CHECK(free_women == 6);
    for (int way = 0; way < races::NUM_WAYS; ++way) CHECK(ways[way] == 3);
    for (const auto& patron : patrons::all()) CHECK_MESSAGE(patron.Drivers.size() == 2, patron.Name);
    CHECK(get_image_id("race") == EImageBaseType::RACE);
}

TEST_CASE("Race stars: each has a girl file of her own that fits what the races know of her") {
    sRaceGame game;
    for (const auto& star : races::stars()) {
        CAPTURE(star.Racer.Name);
        const auto girl = transfers::star_from_file(star.Racer.Name);
        REQUIRE(girl);
        CHECK(girl->FullName() == star.Racer.Name);
        CHECK(girl->m_Desc == star.Story);
        CHECK(girl->age() >= 25);
        CHECK_FALSE(girl->IsUnique());
        for (const auto& trait : star.Traits) CHECK_MESSAGE(girl->has_active_trait(trait.c_str()), trait);
        const auto doc = LoadXMLDocument("Resources/Characters/Arena Stars/" + star.Racer.Name + ".girlsx");
        for (const auto& el : IterateChildElements(*doc->RootElement()->FirstChildElement("Girl"), "Trait")) CHECK_MESSAGE(girl->has_active_trait(el.Attribute("Name")), el.Attribute("Name"));
        CHECK(races::skills(*girl) == doctest::Approx(star.Racer.Skills).epsilon(0.025));
        CHECK(races::way(*girl) == the_races().way(star.Racer));
    }
}

TEST_CASE("Race stars: they are the first gold league, and they never leave the races") {
    const test_game::sNames names;
    test_game::sHeadlessGame game;
    for (const auto* racer : the_races().table(races::GOLD)) CHECK(racer->Star);
    std::map<std::string, int> won, gold;
    double strongest = 0, weakest = 100;
    for (const auto* racer : the_races().table(races::GOLD)) {
        const double hers = the_races().strength(*racer).total();
        strongest = std::max(strongest, hers);
        weakest = std::min(weakest, hers);
        MESSAGE(racer->Name << ": " << hers);
    }
    constexpr int SEASONS = 40;
    for (int week = 0; week < 13 * SEASONS; ++week) {
        const bool big = the_league().cup_week();
        for (const auto* racer : the_races().table(races::GOLD)) gold[racer->Name] += racer->Star;
        the_races().play_out();
        if (big) ++won[the_races().big_race().Champion];
        only_the_leagues();
    }
    int stars = 0, by_stars = 0, most = 0;
    for (const auto& [id, racer] : the_races().racers()) stars += racer.Star;
    for (const auto& star : races::stars()) {
        by_stars += won[star.Racer.Name];
        most = std::max(most, won[star.Racer.Name]);
        MESSAGE(star.Racer.Name << ": " << 100 * gold[star.Racer.Name] / (13 * SEASONS) << " % of the time in the gold league, big races won: " << won[star.Racer.Name]);
    }
    CHECK(stars == 12);
    CHECK(by_stars >= SEASONS / 2);
    CHECK(most <= SEASONS / 2);
}

TEST_CASE("Race stars: a free one signs, keeps her place and brings her horses") {
    sRaceGame game;
    const int id = named("Rhiannon").Id;
    const double gold = g_Game->gold().ival();
    not_the_best(id);
    CHECK(market().signing(named("Rhiannon")) == transfers::SIGNING[0] * transfers::RACER_PERCENT / 100);
    auto& girl = win_over("Rhiannon", {false, true});
    CHECK(gold - g_Game->gold().ival() == transfers::SIGNING[0] * transfers::RACER_PERCENT / 100);
    const auto& her = *the_races().find(id);
    CHECK(her.League == races::GOLD);
    CHECK(the_races().owner(her) == EOwner::PLAYER);
    CHECK(girl.m_DayJob == JOB_RACER);
    CHECK(girl.m_NightJob == JOB_RESTING);
    CHECK(girl.m_Racing.Experience == doctest::Approx(88));
    CHECK(races::skills(girl) == doctest::Approx(87).epsilon(0.02));
    CHECK(races::way(girl) == races::FOLLOWS);
    const auto drive = g_Game->stable().drive(girl);
    CHECK(drive.Horses.size() == 2);
    CHECK(drive.Quality == doctest::Approx(73));
    CHECK(drive.Harmony == doctest::Approx(stable::HARMONY));
    CHECK(her.Terms.OnlyFights);
    CHECK(market().fulfils(transfers::ONLY_FIGHTS, her));
    CHECK(market().fulfils(transfers::HORSE, her));
    CHECK(her.Rival == named("Epona").Id);
    // other work breaks his word, and after four weeks she goes on alone with her own horses
    for (int week = 0; week < 6 && the_races().owner(*the_races().find(id)) == EOwner::PLAYER; ++week) {
        refresh(girl);
        girl.m_NightJob = JOB_CLEANING;
        only_the_leagues();
    }
    CHECK(the_races().owner(*the_races().find(id)) == EOwner::FREE);
    CHECK(the_races().find(id)->Horses == doctest::Approx(73));
    CHECK(the_races().find(id)->Star);
    CHECK(market().mistrust() > 0);
}

TEST_CASE("Race stars: without stables her horses stay behind, and a slave is bought") {
    sRaceGame game(false);
    const int id = named("Medb").Id;
    not_the_best(id);
    const int price = market().price(named("Medb"));
    MESSAGE("Medb costs " << price);
    CHECK(price >= transfers::WORTH[0] * transfers::RACER_PERCENT / 100 * 3);
    CHECK_FALSE(market().offer(-id).Yes);
    const auto answer = market().buy(-id);
    REQUIRE_MESSAGE(answer.Yes, answer.Text);
    auto& girl = *the_races().girl(*the_races().find(id));
    CHECK(girl.is_slave());
    CHECK(girl.m_FileName == "Medb");
    CHECK(g_Game->stable().drive(girl).Horses.empty());
    CHECK(market().text(*the_races().find(id)).find("She wants half of what she earns") != std::string::npos);
    // she is sold for the price of her league after a quarter of a year, and then she is a star of the town again
    CHECK(market().sale_percent(girl) == 100);
    for (int week = 0; week < transfers::SALE_WEEKS; ++week) {
        refresh(girl);
        only_the_leagues();
    }
    CHECK(market().sale_percent(girl) == transfers::PRICE_PERCENT[the_races().find(id)->League]);
    market().sold(girl);
    CHECK(the_races().owner(*the_races().find(id)) == EOwner::TOWN);
}

TEST_CASE("Race stars: what the player has and does fulfils the wishes of a racer") {
    sRaceGame game;
    CHECK_FALSE(market().fulfils(transfers::GLORY, named("Eos")));
    CHECK_FALSE(market().stands(named("Eos")));         // a stable without a good racer
    CHECK_FALSE(market().fulfils(transfers::GEAR, named("Eos")));
    CHECK_FALSE(market().fulfils(transfers::TEACHER, named("Eos")));
    auto& amage = win_over("Amage");
    CHECK(market().fulfils(transfers::GLORY, named("Eos")));
    CHECK(market().stands(named("Eos")));
    CHECK(market().fulfils(transfers::TEACHER, named("Eos")));
    CHECK_FALSE(market().fulfils(transfers::TEACHER, named("Amage")));  // she is the only one
    CHECK_FALSE(market().fulfils(transfers::GEAR, named("Amage")));
    for (int i = 0; i < 2; ++i) REQUIRE(g_Game->stable().buy_gear(amage, stable::CHARIOT));
    CHECK(market().fulfils(transfers::GEAR, named("Amage")));
    for (int wish = 1; wish < transfers::NUM_WISHES; ++wish) CHECK_FALSE(market().wish_text(wish, named("Eos")).empty());
    CHECK(market().wish_text(transfers::GLORY, named("Eos")).find("racer") != std::string::npos);
    CHECK(market().wish_text(transfers::GLORY, *the_league().table(0).front()).find("fighter") != std::string::npos);
}

TEST_CASE("Race stars: a nickname, a patron, a rival and the end of a career") {
    sRaceGame game;
    auto& girl = win_over("Amage");
    const int id = named("Amage").Id;
    rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("Form", "1121"); });
    bool patron = false, rivals = false, paid = false;
    std::string nickname;
    for (int week = 0; week < 52; ++week) {
        refresh(girl);
        the_races().play_out();
        only_the_leagues();
        const auto& her = *the_races().find(id);
        if (her.League == races::GOLD) CHECK_FALSE(her.Nickname.empty());
        nickname = her.Nickname;
        rivals |= her.Rival != 0;
        if (her.Patron >= 0) {
            patron = true;
            const auto& likes = patrons::all()[her.Patron].Drivers;
            CHECK(std::count(likes.begin(), likes.end(), races::way(girl)) == 1);
            paid |= the_races().patrons_pay(*game.arena) == the_races().patron_pay(her) && the_races().patron_pay(her) > 0;
        }
        if (week % 4 == 0) rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("Form", "1121"); node.SetAttribute("League", 0); node.SetAttribute("ContractEnd", 500); });
    }
    CHECK(patron);
    CHECK(paid);
    CHECK(rivals);

    girl.m_Racing.Experience = 50;
    CHECK(the_races().why_not_retire(girl).find("80") != std::string::npos);
    girl.m_Racing.Experience = 90;
    girl.m_Gladiator.HealedWeek = 0;
    REQUIRE(the_races().why_not_retire(girl).empty());
    const int farewell = the_races().farewell(girl), legends = the_league().own_legends(), trophies = static_cast<int>(trophies::all().size());
    CHECK(farewell == 3 * races::PAY[the_races().find(id)->League][0]);
    const double gold = g_Game->gold().ival();
    the_races().retire(girl);
    CHECK(g_Game->gold().ival() - gold == farewell);
    CHECK(the_races().find(girl) == nullptr);
    CHECK(girl.has_active_trait(traits::ARENA_LEGEND));
    CHECK_FALSE(races::why_not_race(girl).empty());
    CHECK(girl.m_DayJob == JOB_RESTING);
    CHECK(g_Game->stable().horses(girl).empty());
    CHECK(g_Game->stable().free_horse());
    CHECK(the_league().own_legends() == legends + 1);
    CHECK(static_cast<int>(trophies::all().size()) == trophies + 1);
    const auto& hall = the_league().hall_of_fame();
    CHECK(std::any_of(hall.begin(), hall.end(), [&](const auto& entry) { return entry.Kind == league::sLegend::RACE_RETIRED && entry.Name.find(nickname) != std::string::npos; }));
}

TEST_CASE("Race stars: two racers make peace, and a rival lures one who does not get what she wants") {
    sRaceGame game;
    while (g_Game->rivals().player_safe_from(*game.rival)) g_Game->NextWeek();
    win_over("Rhiannon");
    const int id = named("Rhiannon").Id, other = named("Rhiannon").Rival;
    REQUIRE(the_races().find(other));
    CHECK(market().why_no_peace(named("Rhiannon")).empty());
    CHECK(market().make_peace(-id).find("Epona") != std::string::npos);
    CHECK(named("Rhiannon").Rival == 0);
    CHECK(named("Rhiannon").Terms.Friends == std::vector<int>{other});
    // without a contract somebody makes her an offer
    market().Keeps = false;
    auto& girl = *the_races().girl(named("Rhiannon"));
    bool offer = false, gone = false;
    for (int week = 0; week < 150 && !gone; ++week) {
        rewrite(id, [](tinyxml2::XMLElement& node) {
            node.SetAttribute("Wish", "faith");
            node.SetAttribute("League", 1);
            node.DeleteAttribute("ContractEnd");
        });
        refresh(girl);
        only_the_leagues();
        offer |= told("wants Rhiannon to race for it");
        gone = the_races().owner(*the_races().find(id)) == EOwner::RIVAL;
    }
    CHECK(offer);
    CHECK(gone);
}

TEST_CASE("Race stars: both big wins of a season are the double laurel, once") {
    sRaceGame game;
    the_league().fighters();
    const int season = the_league().season();
    const auto win = [&](bool cup, bool race) {
        rewrite_league([&](tinyxml2::XMLElement& el) {
            if (auto* old = el.FirstChildElement("Tournament")) el.DeleteChild(old);
            auto& node = PushNewElement(el, "Tournament");
            node.SetAttribute("Season", season);
            node.SetAttribute("Champion", "Runa Hale");
            node.SetAttribute("Own", cup);
            node.SetAttribute("Played", true);
        });
        rewrite([&](tinyxml2::XMLElement& el) {
            if (auto* old = el.FirstChildElement("BigRace")) el.DeleteChild(old);
            auto& node = PushNewElement(el, "BigRace");
            node.SetAttribute("Season", season);
            node.SetAttribute("Champion", "Mira Hale");
            node.SetAttribute("Own", race);
            PushNewElement(node, "Heat");
        });
        the_league().double_laurel();
        int count = 0;
        for (const auto& entry : the_league().hall_of_fame()) count += entry.Kind == league::sLegend::LAUREL;
        return count;
    };
    the_races().racers();
    CHECK(win(true, false) == 0);
    CHECK(win(false, true) == 0);
    CHECK(win(true, true) == 1);
    CHECK(win(true, true) == 1);
    CHECK(the_league().hall_of_fame().back().Name == "Runa Hale and Mira Hale");
    CHECK(trophies::all().back().find("double laurel") != std::string::npos);
}

TEST_CASE("Race stars: an older save gets them, and Drahomira instead of Eowyn") {
    sRaceGame game;
    only_the_leagues();
    const auto old_races = [&] {
        rewrite([](tinyxml2::XMLElement& el) {
            el.DeleteAttribute("Stars");
            int number = 0;
            for (auto* node = el.FirstChildElement("Racer"); node; node = node->NextSiblingElement("Racer")) {
                if (node->Attribute("Star")) node->SetAttribute("Name", ("Old " + std::to_string(++number)).c_str());
                for (const char* name : {"Star", "Wish", "Second", "Dislike", "Friend", "Foe"}) node->DeleteAttribute(name);
            }
        });
    };
    const auto stars = [] {
        int count = 0;
        for (const auto& [id, racer] : the_races().racers()) count += racer.Star;
        return count;
    };
    int points = 0;
    for (const auto* racer : the_races().table(races::GOLD)) points += racer->Points;
    old_races();
    CHECK(stars() == 12);
    for (const auto* racer : the_races().table(races::GOLD)) {
        CHECK(racer->Star);
        points -= racer->Points;
    }
    CHECK(points == 0);
    for (const auto& [id, racer] : the_races().racers()) CHECK(racer.Terms.Known);

    // the fighter of the old game, free or with the player
    const auto old_star = [](const char* girl) {
        rewrite_league([&](tinyxml2::XMLElement& el) {
            for (auto* node = el.FirstChildElement("Fighter"); node; node = node->NextSiblingElement("Fighter")) {
                if (std::string(node->Attribute("Name")) != "Drahomira") continue;
                node->SetAttribute("Name", "Eowyn");
                if (girl) node->SetAttribute("Kind", "girl"), node->SetAttribute("Girl", girl);
            }
        });
    };
    const auto fighter = [](const std::string& name) -> const league::sFighter* {
        for (const auto& [id, one] : the_league().fighters()) if (one.Name == name) return &one;
        return nullptr;
    };
    old_star(nullptr);
    REQUIRE(fighter("Drahomira"));
    CHECK(fighter("Drahomira")->League == league::GOLD);
    CHECK(fighter("Drahomira")->Terms.Dislike == transfers::CHURCH);
    CHECK(fighter("Eowyn") == nullptr);
    auto eowyn = std::make_shared<sGirl>(false);
    eowyn->SetName("Eowyn", "", "");
    eowyn->m_NightJob = JOB_FIGHTARENAGIRLS;
    game.arena->add_girl(eowyn);
    old_star(std::to_string(eowyn->GetID()).c_str());
    REQUIRE(fighter("Eowyn"));
    CHECK_FALSE(fighter("Eowyn")->Star);
    REQUIRE(fighter("Drahomira"));
    CHECK(fighter("Drahomira")->League == league::QUALIFICATION);
    // she is not in the races at the same time
    old_races();
    CHECK(stars() == 11);
}

TEST_CASE("Race stars: half a year with a star is worth more than her contract") {
    for (const std::string name : {"Rhiannon", "Amage"}) {
        double weekly = 0;
        constexpr int GAMES = 4;
        for (int run = 0; run < GAMES; ++run) {
            sRaceGame game;
            the_races().racers();
            auto& girl = win_over(name);
            const int id = named(name).Id;
            for (int week = 0; week < transfers::CONTRACT_WEEKS - 1; ++week) {
                refresh(girl);
                game.arena->m_Finance.zero();
                game.arena->BeginWeek();
                game.arena->RunShift(false);
                game.arena->RunShift(true);
                the_races().play_out();
                game.arena->EndWeek();
                weekly += game.arena->m_Finance.total_profit() / (transfers::CONTRACT_WEEKS - 1.0) / GAMES;
                only_the_leagues();
            }
            if (run == 0) CHECK(the_races().find(id)->League <= races::SILVER);
            g_Dice.seed(run + 50);
        }
        MESSAGE(name << " brings " << weekly << " gold a week, and her contract costs " << transfers::SIGNING[0] * transfers::RACER_PERCENT / 100 / double(transfers::CONTRACT_WEEKS));
        CHECK(weekly * transfers::CONTRACT_WEEKS > transfers::SIGNING[0] * transfers::RACER_PERCENT / 100);
    }
}

TEST_CASE("Race stars: the save keeps the contract and the stories") {
    sRaceGame game;
    auto& girl = win_over("Amage");
    for (int week = 0; week < 20; ++week) {
        refresh(girl);
        only_the_leagues();
    }
    const auto text = [] {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("Races");
        the_races().save(*el);
        tinyxml2::XMLPrinter printer;
        el->Accept(&printer);
        return std::string(printer.CStr());
    };
    const auto before = text();
    CHECK(before.find("ContractEnd") != std::string::npos);
    rewrite([](tinyxml2::XMLElement&) {});
    CHECK(before == text());
    girl.m_Racing = {};
    girl.m_Racing.Retired = true;
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Girl");
    girl.m_Racing.save(*el);
    sRacing loaded;
    loaded.load(*el);
    CHECK(loaded.Retired);
}
