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

// Stage 8 of the arena, the last part: what the gangs and the guard of the town do for it (ArenaWatch.h).

#include "doctest.h"
#include "HeadlessTestGame.h"
#include "ScreenTestGame.h"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "Admirers.h"
#include "ArenaBusiness.h"
#include "ArenaWatch.h"
#include "BuildingLinks.h"
#include "Factions.h"
#include "Gladiators.h"
#include "Household.h"
#include "IGame.h"
#include "League.h"
#include "Poaching.h"
#include "TournamentWeek.h"
#include "Transfers.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "cTariff.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include "screens/cMissionPicker.h"

extern cRng g_Dice;

namespace {
    using factions::EFaction;

    league::cLeague& the_league() { return g_Game->league(); }
    cGangManager& gangs() { return g_Game->gang_manager(); }
    int gold_now() { return g_Game->gold().ival(); }
    int guard_now() { return g_Game->factions().standing(EFaction::GUARD); }
    void set_guard(int points) { g_Game->factions().change_tenths(EFaction::GUARD, points * 10 - g_Game->factions().tenths(EFaction::GUARD), "test"); }

    std::shared_ptr<sGirl> hire(cBuilding& building, const std::string& name, int level, JOBS job = JOB_FIGHTARENAGIRLS) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE, STAT_INTELLIGENCE,
                           STAT_CHARISMA, STAT_BEAUTY, STAT_REFINEMENT}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_FAME, 0);
        girl->m_OnboardingWeeks = household::ONBOARDED;
        girl->m_Gladiator.Style = gladiators::SWORD;
        girl->m_Gladiator.Experience = 60;
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    /// Changes the record of a woman of the league, by way of the save.
    template<class F> void rewrite(int id, F&& change) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("League");
        doc.InsertEndChild(el);
        the_league().save(*el);
        for (auto* node = el->FirstChildElement("Fighter"); node; node = node->NextSiblingElement("Fighter")) {
            if (node->IntAttribute("Id") == id) change(*node);
        }
        the_league().load(el);
    }

    /// An arena with four fighters: Runa of the gold league, Mira and Sela of the silver one and Cora of the qualification.
    struct sWatchGame {
        sWatchGame() {
            g_Dice.seed(31);
            the_league().seed(31);
            while (gangs().GetNumGangs() > 0) gangs().FireGang(0);
            g_Game->gold().misc_credit(200000);
            arena = &g_Game->buildings().AddBuilding(BrothelCreationData{30, "The Pit", BuildingType::ARENA});
            cora = hire(*arena, "Cora", 95);
            mira = hire(*arena, "Mira", 80);
            sela = hire(*arena, "Sela", 60);
            runa = hire(*arena, "Runa", 50);
            the_league().fighters();
            the_league().sign_up();
            put(*runa, league::GOLD);
            put(*mira, league::SILVER);
            put(*sela, league::SILVER);
        }
        static void put(const sGirl& girl, int league) {
            rewrite(the_league().find(girl)->Id, [&](tinyxml2::XMLElement& node) { node.SetAttribute("League", league); });
        }
        /// A gang of the player; all it can is at `level`.
        static sGang& gang(int mission, int men = 15, int level = 60) {
            auto gang = std::make_unique<sGang>("The Wolves");
            gang->m_Num = men;
            for (int& skill : gang->m_Skills) skill = level;
            for (int& stat : gang->m_Stats) stat = level;
            gang->m_MissionID = mission;
            sGang& ref = *gang;
            gangs().AddGang(std::move(gang));
            return ref;
        }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
        cBuilding* arena = nullptr;
        std::shared_ptr<sGirl> cora, mira, sela, runa;
    };

    using Girls = std::vector<sGirl*>;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The gangs
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena watch: the gangs look after the best fighters, the best league first") {
    sWatchGame game;
    CHECK(arena_watch::escorted().empty());
    CHECK(arena_watch::scouted().empty());
    CHECK(arena_watch::status().empty());

    sGang& escort = game.gang(MISS_ESCORT, 6);
    CHECK(arena_watch::escorted() == Girls{game.runa.get()});       // six men are enough for one
    escort.m_Num = 10;
    CHECK(arena_watch::escorted() == Girls{game.runa.get(), game.mira.get()});
    escort.m_Num = 15;
    CHECK(arena_watch::escorted() == Girls{game.runa.get(), game.mira.get(), game.sela.get()});
    CHECK(arena_watch::is_escorted(*game.sela));
    CHECK_FALSE(arena_watch::is_escorted(*game.cora));              // the best of all, but she is new

    sGang& scouts = game.gang(MISS_SCOUT, 6, 39);
    CHECK(arena_watch::scouted() == Girls{game.runa.get()});
    scouts.m_Stats[STAT_INTELLIGENCE] = 40;
    CHECK(arena_watch::scouted() == Girls{game.runa.get(), game.mira.get()});
    scouts.m_Stats[STAT_INTELLIGENCE] = 100;
    CHECK(arena_watch::scouted().size() == 3);
    CHECK(arena_watch::status() == "Your gangs escort 3 of your fighters and watch the next opponents of 3.");
    CHECK(links::last_week(*game.arena).find(arena_watch::status()) != std::string::npos);

    // a second gang looks after others, and who fights no more needs nobody
    game.gang(MISS_ESCORT, 15);
    CHECK(arena_watch::escorted().size() == 4);
    game.runa->m_Gladiator.Retired = true;
    game.mira->m_DayJob = game.mira->m_NightJob = JOB_CLEANING;
    CHECK(arena_watch::escorted() == Girls{game.sela.get(), game.cora.get()});
}

TEST_CASE("Arena watch: who knows her opponent is stronger against her") {
    sWatchGame game;
    for (SKILLS skill : {SKILL_COMBAT, SKILL_MAGIC}) game.runa->set_skill_direct(skill, 95);
    for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH}) game.runa->set_stat(stat, 95);
    game.runa->m_Gladiator.Experience = 80;
    const auto& opponent = gladiators::opponent(*game.runa);
    const double before = gladiators::strength(*game.runa, opponent).total();
    const double chance = gladiators::win_chance(*game.runa, opponent);
    game.gang(MISS_SCOUT, 10, 30);
    const auto known = gladiators::strength(*game.runa, opponent);
    CHECK(known.total() == doctest::Approx(before + arena_watch::KNOWN));
    CHECK(known.text().find("+ 6 scouts") != std::string::npos);
    CHECK(gladiators::win_chance(*game.runa, opponent) > chance + 0.02);
    CHECK(gladiators::win_chance(*game.runa, opponent) < chance + 0.1);
    CHECK(gladiators::strength(*game.mira).Scouts == 0);
    // nobody can watch a beast
    CHECK(gladiators::strength(*game.runa, gladiators::draw_beast()).Scouts == 0);
    // and it is in the fight, too
    for (auto& girl : {game.runa, game.mira}) girl->set_stat(STAT_HEALTH, 100);
    g_Game->NextWeek();
    std::string told;
    for (int i = 0; i < game.runa->GetEvents().GetNumEvents(); ++i) told += game.runa->GetEvents().GetMessage(i).GetMessage();
    CHECK(told.find("+ 6 scouts") != std::string::npos);
}

TEST_CASE("Arena watch: what the scouts tell") {
    sWatchGame game;
    sGang& scouts = game.gang(MISS_SCOUT);
    auto secrets = [] {
        int count = 0;
        for (const auto& [id, fighter] : the_league().fighters()) count += !the_league().transfers().knows(fighter);
        return count;
    };
    const int before = secrets(), gold = gold_now();
    REQUIRE(before > 10);
    const std::string news = arena_watch::scouts_tell();
    CHECK(news.rfind("They found out all about ", 0) == 0);
    CHECK(news.find(": she wants ") != std::string::npos);
    CHECK(secrets() == before - 1);
    CHECK(gold_now() == gold);                                      // the town's scout costs 50 gold, they do not
    for (int i = 1; i < before; ++i) arena_watch::scouts_tell();
    CHECK(secrets() == 0);
    // then they only look for a woman who would come
    const std::string later = arena_watch::scouts_tell();
    CHECK(later.find("found out") == std::string::npos);
    REQUIRE(later.rfind("They hear that ", 0) == 0);
    const auto name = later.substr(15, later.find(", ") - 15);
    const auto& all = the_league().fighters();
    const auto her = std::find_if(all.begin(), all.end(), [&](const auto& entry) { return entry.second.Name == name; });
    REQUIRE(her != all.end());
    CHECK(the_league().owner(her->second) == league::EOwner::FREE);
    CHECK(the_league().transfers().known_chance(her->second) >= arena_watch::WOULD_COME);
    CHECK(the_league().transfers().why_not(her->second).empty());
    // the gang tells it at the end of the week
    g_Game->NextWeek();
    REQUIRE(scouts.GetEvents().GetNumEvents() >= 1);
    std::string told;
    for (int i = 0; i < scouts.GetEvents().GetNumEvents(); ++i) told += scouts.GetEvents().GetMessage(i).GetMessage();
    CHECK(told.find("The Wolves watched the women of the league at their training. They watch the next opponents of Runa Hale, Mira Hale.") !=
          std::string::npos);
    // without gold nobody would come
    g_Game->gold().misc_debit(gold_now());
    CHECK(arena_watch::scouts_tell().empty());
}

TEST_CASE("Arena watch: the men of a rival have to beat the escort of a fighter") {
    for (const bool guarded : {false, true}) {
        CAPTURE(guarded);
        sWatchGame game;
        auto& rivals = g_Game->rivals();
        while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
        gangs().set_businesses(districts::Counts{});
        cRival& rival = rivals.CreateRival(establishment::EClass::DIVE, "brothel_2", 50000, 0, 0, 0);
        rival.m_Character = diplomacy::ECharacter::VENGEFUL;
        // the player's gang took one of its girls
        auto lost = hire(*game.game.brothel, "Lena", 30, JOB_RESTING);
        const auto id = lost->GetID();
        rivals.give_girl(rival, game.game.brothel->remove_girl(lost.get()));
        REQUIRE(rivals.girl_captured(rival, *rival.m_Girls.find_by_id(id)));
        game.runa->set_slave();                                     // the only slave of the player
        if (guarded) game.gang(MISS_ESCORT, 15, 100).give_potions(10);
        rival.m_NumGangs = 1;
        rival.m_Power = 1;
        rivals.Update(gangs().businesses());
        std::string told;
        for (int i = 0; i < rivals.GetEvents().GetNumEvents(); ++i) told += rivals.GetEvents().GetMessage(i).GetMessage() + "\n";
        CHECK((told.find("They wanted Runa Hale, and her escort stood in their way. She is safe.") != std::string::npos) == guarded);
        CAPTURE(told);
        CHECK((told.find("They took Runa Hale from " + game.arena->name() + ".") != std::string::npos) == !guarded);
        CHECK((the_league().owner(*the_league().find(*game.runa)) == league::EOwner::PLAYER) == guarded);
    }
}

TEST_CASE("Arena watch: the envoys of the rivals do not get near an escorted fighter") {
    auto offers = [](bool guarded) {
        sWatchGame game;
        auto& rivals = g_Game->rivals();
        while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
        cRival& rival = rivals.CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 20000, 0, 12, 5);
        rival.m_Stance = diplomacy::EStance::REVENGE;               // or it leaves him alone in the first weeks
        for (auto& girl : {game.cora, game.mira, game.sela}) girl->set_slave();
        const int id = the_league().find(*game.runa)->Id;
        rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("Wish", "gear"); });
        if (guarded) game.gang(MISS_ESCORT, 6);
        int count = 0;
        for (int week = 0; week < 150; ++week) {
            tinyxml2::XMLDocument doc;
            auto* el = doc.NewElement("League");
            the_league().transfers().save(*el);                     // the offers so far
            the_league().transfers().week(static_cast<int>(g_Game->get_weeks_played()));
            count += the_league().transfers().text(*the_league().find(id)).find("has made her an offer") != std::string::npos;
            the_league().transfers().load(*el);
        }
        return count;
    };
    CHECK(offers(false) >= 5);
    CHECK(offers(true) == 0);
}

TEST_CASE("Arena watch: with an escort she is home in time from her admirers") {
    for (const bool guarded : {false, true}) {
        CAPTURE(guarded);
        sWatchGame game;
        arena::of(*game.arena)->Admirers = admirers::ALL;
        hire(*game.game.brothel, "Rosa", 60, JOB_WHOREBROTHEL);
        for (auto& girl : {game.runa, game.mira}) {
            rewrite(the_league().find(*girl)->Id, [](tinyxml2::XMLElement& node) { node.SetAttribute("Wish", "half"); });
        }
        if (guarded) game.gang(MISS_ESCORT, 6);                     // for Runa only
        for (auto& girl : {game.runa, game.mira}) girl->m_Gladiator.Kit.WornWeek = static_cast<int>(g_Game->get_weeks_played());
        const double runa = gladiators::strength(*game.runa).total(), mira = gladiators::strength(*game.mira).total();
        admirers::week();
        g_Game->advance_date();
        CHECK(gladiators::strength(*game.runa).total() == doctest::Approx(runa - (guarded ? arena_watch::HOME_IN_TIME : admirers::TIRED)));
        CHECK(gladiators::strength(*game.mira).total() == doctest::Approx(mira - admirers::TIRED));
        // it is in the save
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("Girl");
        doc.InsertEndChild(el);
        game.runa->m_Gladiator.save(*el);
        sGladiator loaded;
        loaded.load(*el);
        CHECK(loaded.InTime == guarded);
    }
}

TEST_CASE("Arena watch: the two orders are in the list only with an arena") {
    auto offered = [](int mission) {
        const auto rows = make_mission_picker_rows({});
        return std::any_of(rows.begin(), rows.end(), [&](const auto& row) { return !row.heading && row.mission == mission; });
    };
    {
        test_game::sHeadlessGame game;
        CHECK_FALSE(offered(MISS_ESCORT));
        CHECK_FALSE(offered(MISS_SCOUT));
        CHECK(offered(MISS_GUARDING));
    }
    sWatchGame game;
    for (const int mission : {MISS_ESCORT, MISS_SCOUT}) {
        CHECK(offered(mission));
        CHECK(g_Game->tariff().goon_mission_cost(mission) > 0);
        CHECK(gang_mission_notes(mission).find("The order stands until you give another one.") != std::string::npos);
        CHECK(gang_mission_description(mission).find("Error") == std::string::npos);
        CHECK(gang_mission_short_name(mission).find("Error") == std::string::npos);
        sGang& gang = game.gang(mission, 6, 30);
        CHECK(gang_mission_notes(mission) == (mission == MISS_ESCORT ? "They look after Runa Hale." : "They watch the next opponents of Runa Hale."));
        // a gang goes on with it week after week, and the save keeps it
        gang.m_Num = 15;
        g_Game->NextWeek();
        CHECK(gang.m_MissionID == mission);
        tinyxml2::XMLDocument doc;
        auto& el = gang.SaveGangXML(*doc.InsertEndChild(doc.NewElement("Gangs"))->ToElement());
        sGang loaded;
        loaded.LoadGangXML(el);
        CHECK(loaded.m_MissionID == mission);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  The guard of the town
// ---------------------------------------------------------------------------------------------------------------------
TEST_CASE("Arena watch: a veteran counts as two in the guard of the town") {
    sWatchGame game;
    CHECK(arena_watch::guards() == 0);
    for (auto& girl : {game.sela, game.cora}) girl->m_DayJob = girl->m_NightJob = JOB_CITYGUARD;
    CHECK(arena_watch::guards() == 2);
    game.cora->m_Gladiator.Retired = true;
    CHECK(arena_watch::guards() == 3);
    CHECK(arena_watch::guards(*game.arena) == 3);
    CHECK(arena_watch::guards(*game.game.brothel) == 0);
    CHECK(links::last_week(*game.arena).find("2 girls on patrol with the city guard: +3 points a week with the captain") != std::string::npos);
    game.sela->m_Gladiator.Retired = true;
    CHECK(arena_watch::guards() == 4);
    CHECK(arena_watch::stewards() == arena_watch::STEWARDS_MOST);
}

TEST_CASE("Arena watch: the stewards of the big tournament") {
    sWatchGame game;
    set_guard(0);
    const int gold = gold_now();
    arena_watch::thank_stewards();
    CHECK(gold_now() == gold);
    CHECK(guard_now() == 0);
    game.sela->m_NightJob = JOB_CITYGUARD;
    game.cora->m_DayJob = game.cora->m_NightJob = JOB_CITYGUARD;
    const auto before = game.game.sink->messages.size();
    arena_watch::thank_stewards();
    CHECK(gold_now() == gold + 2 * arena_watch::STEWARD_PAY);
    CHECK(guard_now() == 2 * arena_watch::STEWARD_FAVOUR);
    REQUIRE(game.game.sink->messages.size() == before + 1);
    CHECK(game.game.sink->messages.back().first == "Your women in the city guard kept order at the big tournament. The captain paid 300 gold for it "
                                                   "and thanks you.");
}

TEST_CASE("Arena watch: fewer thieves come when the guard has stewards, and they are paid in that week only") {
    sWatchGame game;
    for (int week = 0; week < 40 && !tournament::just_held(); ++week) {
        the_league().play_out();
        the_league().week_end();
        if (!tournament::just_held()) g_Game->advance_date();
    }
    REQUIRE(tournament::just_held());
    auto thieves = [&](int standing) {
        int came = 0;
        for (int i = 0; i < 1000; ++i) {
            set_guard(standing);
            game.game.sink->messages.clear();
            tournament::week();
            for (const auto& message : game.game.sink->messages) came += message.first.find("thieves came to you") != std::string::npos;
        }
        return came / 10.0;
    };
    CHECK(thieves(0) == doctest::Approx(60).epsilon(0.08));
    CHECK(thieves(40) == doctest::Approx(30).epsilon(0.15));
    game.sela->m_DayJob = JOB_CITYGUARD;
    CHECK(thieves(0) == doctest::Approx(50).epsilon(0.1));
    game.mira->m_DayJob = game.runa->m_DayJob = game.cora->m_DayJob = JOB_CITYGUARD;
    CHECK(thieves(0) == doctest::Approx(30).epsilon(0.15));         // three count
    CHECK(thieves(40) == doctest::Approx(5).epsilon(0.5));
    // in another week nothing of it happens
    for (int week = 0; week < 2; ++week) {
        g_Game->advance_date();
        the_league().play_out();
        the_league().week_end();
    }
    REQUIRE_FALSE(tournament::just_held());
    const int gold = gold_now();
    tournament::week();
    CHECK(gold_now() == gold);
}
