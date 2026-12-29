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


// Stage 3 of the arena: the league, the qualification and the big tournament (League.h).

#include "doctest.h"
#include "HeadlessTestGame.h"
#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <tinyxml2.h>
#include "League.h"
#include "cGold.h"
#include "cInventory.h"
#include "cNameList.h"
#include "InterfaceProcesses.h"
#include "cRival.h"
#include "cRng.h"
#include "Factions.h"
#include "Establishment.h"
#include "IGame.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include <SDL.h>
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "widgets/cTextItem.h"
#include "screens/cHud.h"
#include "screens/cScreenLeague.h"

extern cRng g_Dice;
extern cNameList g_GirlNameList, g_BoysNameList, g_SurnameList;

namespace {
    using league::EOwner;
    using league::sFighter;

    league::cLeague& the_league() { return g_Game->league(); }

    /// All her skills and stats are `level`.
    std::shared_ptr<sGirl> fighter(int level, const std::string& name = "Mira", double experience = 0) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE,
                           STAT_INTELLIGENCE, STAT_CHARISMA, STAT_BEAUTY}) girl->set_stat(stat, level);
        girl->set_stat(STAT_FAME, 0);
        if (experience > 0) girl->m_Gladiator.Experience = experience;
        return girl;
    }

    /// Fit for the next fight, whatever the last week did to her.
    void refresh(sGirl& girl, bool heal = true) {
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
        girl.set_stat(STAT_HAPPINESS, 100);
        girl.set_stat(STAT_OBEDIENCE, 100);
        girl.m_DayJob = JOB_RESTING;
        girl.m_NightJob = JOB_FIGHTARENAGIRLS;
        if (heal) girl.m_Gladiator.HealedWeek = 0;
    }

    cBuilding& new_arena(int rooms = 20) {
        g_Game->gold().misc_credit(50000);
        return g_Game->buildings().AddBuilding(BrothelCreationData{rooms, "Sands", BuildingType::ARENA});
    }

    bool says(const sGirl& girl, const std::string& text) {
        for (int i = 0; i < girl.GetEvents().GetNumEvents(); ++i) {
            if (girl.GetEvents().GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }

    /// The names of the game, which the other tests go without.
    struct sNames {
        sNames() { LoadNames(); }
        ~sNames() {
            g_GirlNameList = girls;
            g_BoysNameList = boys;
            g_SurnameList = surnames;
        }
        const cNameList girls = g_GirlNameList, boys = g_BoysNameList, surnames = g_SurnameList;
    };

    std::size_t women_in(int league) { return the_league().table(league).size(); }

    void check_places() {
        for (int league = league::GOLD; league < league::QUALIFICATION; ++league) {
            CAPTURE(league);
            CHECK(women_in(league) == static_cast<std::size_t>(league::PLACES[league]));
        }
    }

    /// The end of a week for the league alone.
    void only_the_league() {
        the_league().week_end();
        g_Game->advance_date();
    }
}

TEST_CASE("League: it begins with the 24 stars in the gold league") {
    const sNames names_of_the_game;
    test_game::sHeadlessGame game;
    auto& league = the_league();
    check_places();
    CHECK(women_in(league::QUALIFICATION) >= 20);
    CHECK(league.season() == 1);
    CHECK(league.round() == 1);
    CHECK_FALSE(league.cup_week());
    int free = 0, slaves = 0;
    std::map<int, int> styles;
    for (const auto* star : league.table(league::GOLD)) {
        CAPTURE(star->Name);
        CHECK(star->Kind == league::EKind::STAR);
        CHECK(league.story(*star).size() > 80);
        CHECK(league.strength(*star) > 75);
        ++styles[star->Style];
        const auto owner = league.owner(*star);
        CHECK((owner == EOwner::FREE || owner == EOwner::TOWN));
        ++(owner == EOwner::FREE ? free : slaves);
    }
    CHECK(free == 12);
    CHECK(slaves == 12);
    REQUIRE(styles.size() == gladiators::NUM_STYLES);
    for (const auto& style : styles) CHECK(style.second == 3);
    // the ranking of the year knows them already
    const auto ranking = league.ranking();
    CHECK(ranking[0]->Name == "Diana");
    std::set<std::string> next = {ranking[1]->Name, ranking[2]->Name};
    CHECK(next == std::set<std::string>{"Xena", "Unohana Retsu"});
    // no two women have the same name
    std::set<std::string> names;
    for (const auto& [id, woman] : league.fighters()) names.insert(woman.Name);
    CHECK(names.size() == league.fighters().size());
}

TEST_CASE("League: seasons go by without the player, and nothing else in the game notices") {
    g_Dice.seed(12);
    test_game::sHeadlessGame game;
    auto& league = the_league();
    g_Dice.seed(99);
    const int expected = g_Dice.random(1000000);
    g_Dice.seed(99);
    int fights = 0, repeated = 0, star_wins = 0;
    std::set<std::string> champions;
    for (int week = 0; week < 8 * league::SEASON_WEEKS; ++week) {
        CAPTURE(week);
        const int round = week % league::SEASON_WEEKS + 1;
        REQUIRE(league.round() == round);
        REQUIRE(league.season() == week / league::SEASON_WEEKS + 1);
        const std::map<int, sFighter> before = league.fighters();
        only_the_league();
        check_places();
        CHECK(women_in(league::QUALIFICATION) > 5);
        CHECK(women_in(league::QUALIFICATION) < 90);
        int won = 0, lost = 0, fought = 0;
        for (const auto& [id, woman] : league.fighters()) {
            if (!before.count(id)) continue;
            const auto& was = before.at(id);
            const int wins = woman.Wins - was.Wins, losses = woman.Losses - was.Losses;
            won += wins;
            lost += losses;
            fought += wins + losses > 0;
            if (round <= league::ROUNDS) CHECK(wins + losses <= 1);
            // she met somebody again
            if (woman.Met.size() == was.Met.size() + 1) {
                ++fights;
                repeated += std::count(was.Met.begin(), was.Met.end(), woman.Met.back()) > 0;
            }
            CHECK(woman.Experience <= 100);
        }
        if (round <= league::ROUNDS) CHECK(fought > 95);
        else {
            CHECK(won <= 15);
            CHECK(won >= 14);           // one of them may have left the league
            CHECK(fought <= 16);
            REQUIRE(league.cup().Fights.size() == 15);
            CHECK(league.cup().Champion == league.cup().Fights.back().Winner);
            CHECK(league.cup().Organiser == (league.season() - 2) % league::NUM_ORGANISERS);
            champions.insert(league.cup().Champion);
            for (const auto& [id, woman] : league.fighters()) {
                CHECK(woman.Points == 0);
                CHECK(woman.Met.empty());
            }
        }
    }
    CHECK(fights > 8000);
    CHECK(repeated < fights / 40);
    CHECK(champions.size() > 2);
    for (const auto* woman : league.table(league::GOLD)) star_wins += woman->Kind == league::EKind::STAR;
    CHECK(star_wins >= 12);
    CHECK(star_wins < 24);
    CHECK(g_Dice.random(1000000) == expected);
}

TEST_CASE("League: a girl with the job starts in the qualification and meets whom the arena announced") {
    g_Dice.seed(31);
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto girl = fighter(60);
    arena.add_girl(girl);
    refresh(*girl);
    auto& league = the_league();
    int fights = 0;
    for (int week = 0; week < league::ROUNDS; ++week) {
        CAPTURE(week);
        refresh(*girl);
        const std::string next = gladiators::opponent(*girl).Name;
        REQUIRE_FALSE(next.empty());
        CHECK(gladiators::opponent(*girl).Name == next);
        CHECK(gladiators::opponent(*girl).Id > 0);
        g_Game->NextWeek();
        CHECK(says(*girl, "met " + next));
        CHECK(says(*girl, "first fight") == (week == 0));
        const auto* her = league.find(*girl);
        REQUIRE(her);
        CHECK(her->Wins + her->Losses == ++fights);
        CHECK(her->Wins == girl->m_Gladiator.Wins);
        CHECK(league.owner(*her) == EOwner::PLAYER);
        CHECK(league.owner_text(*her) == "yours");
    }
    // the week of the tournament
    REQUIRE(league.cup_week());
    refresh(*girl);
    CHECK(gladiators::opponent(*girl).Name.empty());
    CHECK(gladiators::outlook(*girl, JOB_FIGHTARENAGIRLS).Rests);
    g_Game->NextWeek();
    CHECK(says(*girl, "the big tournament"));
    CHECK(league.find(*girl)->Wins + league.find(*girl)->Losses == fights);
    CHECK(league.season() == 2);
    CHECK_FALSE(gladiators::opponent(*girl).Name.empty());

    // who leaves the player leaves the league, but for a while of other work she keeps her place
    girl->m_NightJob = JOB_RESTING;
    g_Game->NextWeek();
    CHECK(league.find(*girl));
    const auto taken = arena.remove_girl(girl.get());
    g_Game->NextWeek();
    CHECK_FALSE(league.find(*girl));
}

TEST_CASE("League: a girl as good as the stars fights her way up to the gold league and wins its tournament") {
    g_Dice.seed(8);
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto girl = fighter(100, "Mira", 100);
    girl->m_Gladiator.Style = gladiators::SWORD;
    for (const char* item : {"Long Sword", "Chain Mail"}) girl->add_item(g_Game->inventory_manager().GetItem(item));
    arena.add_girl(girl);
    auto& league = the_league();
    std::map<int, int> arrived;
    int champion = 0, week = 0, prizes = 0;
    // one of the best sixteen wins now and then, not every year
    for (; week < 6 * league::SEASON_WEEKS || (!champion && week < 40 * league::SEASON_WEEKS); ++week) {
        refresh(*girl);
        const bool cup = league.cup_week();
        g_Game->NextWeek();
        const auto* her = league.find(*girl);
        REQUIRE(her);
        if (!arrived.count(her->League)) arrived[her->League] = week + 1;
        if (cup && says(*girl, "one of the sixteen")) ++prizes;
        if (cup && says(*girl, "She has won the tournament!")) {
            ++champion;
            CHECK(league.cup().Own);
            CHECK(league.cup().Champion == "Mira Hale");
        }
        check_places();
    }
    REQUIRE(arrived.count(league::GOLD));
    CHECK(arrived[league::BRONZE] == 4);
    CHECK(arrived[league::SILVER] > 4);
    CHECK(arrived[league::SILVER] <= 26);
    CHECK(arrived[league::GOLD] > arrived[league::SILVER]);
    CHECK(arrived[league::GOLD] <= 52);
    CHECK(prizes >= 2);
    CHECK(champion >= 1);
    CHECK(league.place(*league.find(*girl)) <= 10);
}

TEST_CASE("League: 40 girls of the player do not break it") {
    g_Dice.seed(17);
    test_game::sHeadlessGame game;
    auto& arena = new_arena(60);
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 40; ++i) {
        girls.push_back(fighter(35 + i, "Girl" + std::to_string(i)));
        arena.add_girl(girls.back());
    }
    auto& league = the_league();
    int missed = 0, own_fights = 0, announced = 0;
    for (int week = 0; week < 2 * league::SEASON_WEEKS; ++week) {
        CAPTURE(week);
        std::map<sGirl*, int> before;
        std::map<sGirl*, std::string> next;
        const bool cup = league.cup_week();
        for (auto& girl : girls) {
            refresh(*girl);
            before[girl.get()] = girl->m_Gladiator.Wins + girl->m_Gladiator.Losses;
            if (!cup && week > 0) next[girl.get()] = gladiators::opponent(*girl).Name;
        }
        g_Game->NextWeek();
        check_places();
        int own_wins = 0, own_losses = 0;
        for (auto& girl : girls) {
            REQUIRE_FALSE(girl->is_dead());
            const int fought = girl->m_Gladiator.Wins + girl->m_Gladiator.Losses - before[girl.get()];
            if (cup) continue;
            CHECK(fought <= 1);
            if (!fought) {
                ++missed;
                continue;
            }
            if (next.count(girl.get())) announced += says(*girl, "met " + next[girl.get()]);
            if (says(*girl, "who is yours, too")) {
                ++own_fights;
                ++(says(*girl, "She has") ? own_wins : own_losses);
            }
        }
        CHECK((own_wins + own_losses) % 2 == 0);
        CHECK(women_in(league::QUALIFICATION) < 130);
    }
    CHECK(missed <= 24);                    // of 960
    CHECK(announced > 23 * 40 * 9 / 10);
    MESSAGE("two girls of the player met in ", own_fights / 2, " fights, ", missed, " had nobody to fight");
}

TEST_CASE("League: two girls of the player fight once, and one of them wins") {
    g_Dice.seed(5);
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto one = fighter(60, "Mira"), two = fighter(60, "Kara");
    arena.add_girl(one);
    arena.add_girl(two);
    auto& league = the_league();
    for (int week = 0; week < 10; ++week) {
        CAPTURE(week);
        refresh(*one);
        refresh(*two);
        league.sign_up();
        const auto *first = league.find(*one), *second = league.find(*two);
        // the arena would not do this while there are others
        one->m_Gladiator.Opponent = league.as_opponent(*second);
        two->m_Gladiator.Opponent = league.as_opponent(*first);
        one->m_Gladiator.Opponent.Week = two->m_Gladiator.Opponent.Week = static_cast<int>(g_Game->get_weeks_played());
        if (first->League != second->League) break;
        const int wins = one->m_Gladiator.Wins, others = two->m_Gladiator.Wins;
        g_Game->NextWeek();
        CHECK(one->m_Gladiator.Wins - wins + two->m_Gladiator.Wins - others == 1);
        CHECK(one->m_Gladiator.Wins + one->m_Gladiator.Losses == week + 1);
        CHECK(two->m_Gladiator.Wins + two->m_Gladiator.Losses == week + 1);
        CHECK(says(*one, "met Kara Hale"));
        CHECK(says(*two, "met Mira Hale"));
        CHECK(says(*one, "who is yours, too"));
        CHECK(says(*two, "drew in "));
    }
}

TEST_CASE("League: the organisers thank the owner of the winner") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto girl = fighter(80, "Mira", 90);
    girl->m_Gladiator.Style = gladiators::SWORD;
    arena.add_girl(girl);
    refresh(*girl);
    auto& league = the_league();
    auto standing = [](factions::EFaction faction) { return g_Game->factions().standing(faction); };

    auto& brothel = g_Game->buildings().AddBuilding(BrothelCreationData{10, "Rose", BuildingType::BROTHEL});
    int before = standing(factions::EFaction::CITY_HALL), price = establishment::licence_price(brothel);
    REQUIRE(price > 0);
    league.thank(league::CITY_HALL, *girl);
    CHECK(standing(factions::EFaction::CITY_HALL) > before);
    CHECK(establishment::licence_price(brothel) == price * 3 / 4);
    league.licence_bought();
    CHECK(establishment::licence_price(brothel) == price);

    const auto worn = gladiators::gear(*girl, gladiators::SWORD);
    league.thank(league::MERCHANTS, *girl);
    CHECK(gladiators::gear(*girl, gladiators::SWORD).WeaponPoints > worn.WeaponPoints);
    league.thank(league::MERCHANTS, *girl);
    CHECK(gladiators::gear(*girl, gladiators::SWORD).ArmorPoints > worn.ArmorPoints);

    before = standing(factions::EFaction::NOBILITY);
    league.thank(league::NOBILITY, *girl);
    CHECK(standing(factions::EFaction::NOBILITY) > before);

    before = standing(factions::EFaction::CHURCH);
    league.thank(league::CHURCH, *girl);
    CHECK(standing(factions::EFaction::CHURCH) > before);
    CHECK(league.blessings() == 1);
    // the next wound heals at once
    girl->m_Gladiator.Tactics = gladiators::ALL_OUT;
    gladiators::sResult result;
    for (int i = 0; i < 1000 && !result.Blessed; ++i) {
        result = {};
        gladiators::suffer(*girl, result);
        REQUIRE_FALSE(result.Wounded);
    }
    CHECK(result.Blessed);
    CHECK_FALSE(gladiators::wounded(*girl));
    CHECK(league.blessings() == 0);
}

TEST_CASE("League: the rivals send girls of their houses, who keep their places when they come to the player") {
    g_Dice.seed(23);
    test_game::sHeadlessGame game;
    auto& rivals = g_Game->rivals();
    while (rivals.GetRivals().size() < 2) rivals.CreateRandomRival();
    auto& league = the_league();
    std::map<const cRival*, int> count;
    const sFighter* lured = nullptr;
    for (const auto& [id, woman] : league.fighters()) {
        if (league.owner(woman) != EOwner::RIVAL) continue;
        auto* girl = league.girl(woman);
        REQUIRE(girl);
        CHECK(woman.League != league::GOLD);
        CHECK(gladiators::experience(*girl) >= 10);
        for (auto& rival : rivals.GetRivals()) count[rival.get()] += rival->m_Girls.find_by_id(girl->GetID()) != nullptr;
        if (woman.League == league::SILVER) lured = &woman;
    }
    for (auto& rival : rivals.GetRivals()) {
        CAPTURE(rival->num_girls());
        CHECK(count[rival.get()] >= std::min(2, rival->num_girls()));
        CHECK(count[rival.get()] <= 8);
    }
    REQUIRE(lured);
    const int id = lured->Id;
    auto* girl = league.girl(*lured);
    const std::uint64_t girl_id = girl->GetID();
    std::shared_ptr<sGirl> owned;
    for (auto& rival : rivals.GetRivals()) {
        if (rival->m_Girls.find_by_id(girl_id)) owned = rival->m_Girls.TakeGirl(girl);
    }
    REQUIRE(owned);
    auto& arena = new_arena();
    arena.add_girl(owned);
    refresh(*owned);
    CHECK(league.owner(*league.find(id)) == EOwner::PLAYER);
    g_Game->NextWeek();
    REQUIRE(league.find(*owned));
    CHECK(league.find(*owned)->Id == id);
    CHECK(league.find(*owned)->League == league::SILVER);
    CHECK(says(*owned, "points in the silver league"));
}

TEST_CASE("League: the save keeps it, and an older save starts with a new one") {
    g_Dice.seed(41);
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto girl = fighter(70);
    arena.add_girl(girl);
    for (int week = 0; week < 14; ++week) {
        refresh(*girl);
        g_Game->NextWeek();
    }
    auto& league = the_league();
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("League");
    doc.InsertEndChild(root);
    league.save(*root);
    const auto before = league.fighters();
    const auto cup = league.cup();
    const auto best = league.best_fight();
    const int round = league.round(), season = league.season();
    CHECK(season == 2);
    CHECK_FALSE(cup.Champion.empty());

    league.load(root);
    CHECK(league.round() == round);
    CHECK(league.season() == season);
    CHECK(league.best_fight().Winner == best.Winner);
    CHECK(league.cup().Champion == cup.Champion);
    CHECK(league.cup().Fights.size() == cup.Fights.size());
    REQUIRE(league.fighters().size() == before.size());
    for (const auto& [id, woman] : before) {
        const auto* same = league.find(id);
        REQUIRE(same);
        CHECK(same->Name == woman.Name);
        CHECK(same->Kind == woman.Kind);
        CHECK(same->League == woman.League);
        CHECK(same->Points == woman.Points);
        CHECK(same->Met == woman.Met);
        CHECK(same->Form == woman.Form);
        CHECK(same->Seasons == woman.Seasons);
        CHECK(same->Girl == woman.Girl);
        CHECK(same->Owner == woman.Owner);
        CHECK(same->FoughtWeek == woman.FoughtWeek);
        CHECK(same->HealedWeek == woman.HealedWeek);
        CHECK(same->Skills == doctest::Approx(woman.Skills));
        CHECK(same->Experience == doctest::Approx(woman.Experience));
    }
    CHECK(league.owner(*league.find(*girl)) == EOwner::PLAYER);

    league.load(nullptr);
    check_places();
    CHECK(league.season() == 1);
    CHECK(league.round() == 1);
    REQUIRE(league.find(*girl));            // her job signs her up
    CHECK(league.find(*girl)->League == league::QUALIFICATION);
}

TEST_CASE("League: a woman whom the player did not take at the try-outs tries it on her own") {
    test_game::sHeadlessGame game;
    auto& league = the_league();
    const auto before = women_in(league::QUALIFICATION);
    auto girl = fighter(55, "Tessa");
    league.add_candidate(*girl);
    REQUIRE(women_in(league::QUALIFICATION) == before + 1);
    const sFighter* tessa = nullptr;
    for (const auto* woman : league.table(league::QUALIFICATION)) if (woman->Name == "Tessa Hale") tessa = woman;
    REQUIRE(tessa);
    CHECK(tessa->Skills == doctest::Approx(55));
    CHECK(league.owner(*tessa) == EOwner::FREE);
    const int id = tessa->Id;
    league.leaves(id);
    CHECK_FALSE(league.find(id));
}

// ---------------------------------------------------------------------------------------------------------------------
//  The screen
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    /// An arena with five fighters in the 9th round of the second season, and the league on top.
    struct sLeagueUi {
        sLeagueUi(int width, int height) : width(width), height(height) {
            g_Dice.seed(63);
            arena = &new_arena();
            const char* names[] = {"Ilse", "Maren", "Odile", "Rosa", "Sabine"};
            for (int i = 0; i < 5; ++i) {
                girls.push_back(fighter(58 + 9 * i, names[i], 15 * i + 20));
                arena->add_girl(girls.back());
            }
            for (int week = 0; week < league::SEASON_WEEKS + 8; ++week) {
                for (auto& girl : girls) refresh(*girl, false);
                g_Game->NextWeek();
            }
            for (auto& girl : girls) refresh(*girl, false);

            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(arena);
            window_manager().SetHud(std::make_shared<cHud>());
            auto made = std::make_shared<cScreenLeague>();
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push(made->name());
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sLeagueUi() {
            if (ok) ShutdownInterface();
        }

        cUIWidget* widget(const std::string& name) { return screen->GetWidget(screen->get_id(name)); }
        std::string text(const std::string& name) { return dynamic_cast<cTextItem*>(widget(name))->GetText(); }
        void click(const std::string& name) {
            auto* w = widget(name);
            REQUIRE(w);
            const int x = w->GetXPos() + w->GetWidth() / 2, y = w->GetYPos() + w->GetHeight() / 2;
            window_manager().UpdateMouseMovement(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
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
        cBuilding* arena = nullptr;
        std::vector<std::shared_ptr<sGirl>> girls;
        cScreenLeague* screen = nullptr;
    };
}

TEST_CASE("League: the screen shows the girls of the player, the tables and the tournament") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        sLeagueUi ui(size.first, size.second);
        if (!ui.ok) return;
        for (const char* name : {"SeasonTxt", "OwnList", "WomanTxt", "GoldButton", "TournamentButton", "TableTxt", "TableList",
                                 "CupList", "BackButton"}) {
            auto* w = ui.widget(name);
            REQUIRE_MESSAGE(w, name);
            CHECK_MESSAGE(w->GetXPos() + w->GetWidth() <= size.first, name);
            CHECK_MESSAGE(w->GetYPos() + w->GetHeight() <= size.second, name);
        }
        CHECK(ui.screen->GetListBoxSize(ui.screen->get_id("OwnList")) == 5);
        CHECK(ui.text("OwnHeading") == "Your Fighters (5)");
        CHECK(ui.text("SeasonTxt").find("Season 2, round 9 of 12") != std::string::npos);
        CHECK(ui.text("SeasonTxt").find("the guild of the merchants comes in 4 weeks") != std::string::npos);
        CHECK(ui.text("SeasonTxt").find("The fight of the last week: ") != std::string::npos);
        ui.save("league_own");

        const auto table = ui.screen->get_id("TableList");
        ui.click("GoldButton");
        CHECK(ui.text("TableHeading") == "The Gold League (24)");
        CHECK(ui.screen->GetListBoxSize(table) == 24);
        const auto* star = the_league().table(league::GOLD)[1];
        while (star->Kind != league::EKind::STAR) star = the_league().find(star->Id + 1);
        ui.screen->SetSelectedItemInList(table, star->Id);
        CHECK(ui.text("WomanHeading") == star->Name);
        CHECK(ui.text("WomanTxt").find(the_league().story(*star)) != std::string::npos);
        ui.save("league_gold");

        ui.click("QualificationButton");
        CHECK(ui.text("TableHeading").find("The Qualification") == 0);
        ui.save("league_qualification");
        ui.click("YearButton");
        CHECK(ui.text("TableHeading") == "The Ranking of the Year");
        ui.save("league_year");
        CHECK(ui.widget("CupList")->IsHidden());
        ui.click("TournamentButton");
        CHECK(ui.widget("TableList")->IsHidden());
        CHECK_FALSE(ui.widget("CupList")->IsHidden());
        CHECK(ui.screen->GetListBoxSize(ui.screen->get_id("CupList")) == 15);
        CHECK(ui.text("TableTxt").find("the city hall") != std::string::npos);
        ui.save("league_tournament");

        // a click on a girl of the player shows where she stands
        const auto* her = the_league().find(*ui.girls[0]);
        REQUIRE(her);
        ui.screen->SetSelectedItemInList(ui.screen->get_id("OwnList"), her->Id);
        CHECK(ui.text("WomanHeading") == "Ilse Hale");
        CHECK_FALSE(ui.widget("TableList")->IsHidden());
        CHECK(ui.screen->GetSelectedItemFromList(table) == her->Id);
    }
}
