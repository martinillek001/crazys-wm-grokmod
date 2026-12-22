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

// Stage 5d of the rebuild: fear by district (Fear.h), a church that judges the rivals as it judges the player
// (Church.h), the rule of the town in the office (Rule.h), and an end without new rivals.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cGold.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "cRng.h"
#include "Church.h"
#include "Districts.h"
#include "Establishment.h"
#include "Factions.h"
#include "Fear.h"
#include "Poaching.h"
#include "Rule.h"
#include "Takeover.h"
#include "gang_missions.h"
#include "buildings/cBuilding.h"
#include "character/sGirl.h"
#include "character/cPlayer.h"
#include "character/cCustomers.h"
#include "character/cGirlPool.h"
#include "cGirls.h"
#include "scripting.h"

extern cRng g_Dice;

using establishment::EClass;
using diplomacy::ECharacter;
using districts::EDistrict;

namespace {
    cRivalManager& rivals() { return g_Game->rivals(); }
    cGangManager& gangs() { return g_Game->gang_manager(); }
    fear::cFear& town_fear() { return g_Game->fear(); }

    void empty_town() {
        while (!rivals().GetRivals().empty()) rivals().RemoveRival(rivals().GetRivals().front().get());
        gangs().set_businesses(districts::Counts{});
    }

    void rivals_week() { rivals().Update(gangs().businesses()); }

    int messages_with(const std::string& text) {
        int count = 0;
        const auto& events = rivals().GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) ++count;
        }
        return count;
    }

    int game_messages_with(const test_game::sHeadlessGame& game, const std::string& text) {
        return static_cast<int>(std::count_if(game.sink->messages.begin(), game.sink->messages.end(),
                                              [&](auto& m) { return m.first.find(text) != std::string::npos; }));
    }

    cRival& quiet_rival(EClass c, ECharacter character, const char* lot = "brothel_2") {
        cRival& rival = rivals().CreateRival(c, lot, 50000, 0, 0, 0);
        rival.m_Character = character;
        return rival;
    }

    sGirl& player_slave(test_game::sHeadlessGame& game) {
        auto girl = g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET);
        REQUIRE(girl);
        girl->set_slave();
        girl->set_stat(STAT_HEALTH, 100);
        sGirl& ref = *girl;
        game.brothel->add_girl(std::move(girl));
        return ref;
    }

    bool in_brothel(test_game::sHeadlessGame& game, std::uint64_t id) {
        for (int i = 0; i < (int)game.brothel->girls().num(); ++i) {
            if (game.brothel->girls().get_girl(i)->GetID() == id) return true;
        }
        return false;
    }

    /// The share of rolls in which a feared district stops the rival, in percent.
    int deterred_percent(const cRival& rival, EDistrict district, bool revenge) {
        int stopped = 0;
        for (int i = 0; i < 400; ++i) if (fear::deters(rival, district, revenge)) ++stopped;
        return stopped / 4;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//  Fear
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("fear: each district has its own, from 0 to 100, and it fades by 5% a week") {
    test_game::sHeadlessGame game;
    town_fear().reset();
    fear::in(EDistrict::MARKET, 30);
    CHECK(town_fear().value(EDistrict::MARKET) == 30);
    CHECK(town_fear().value(EDistrict::ROSE_STREET) == 0);
    town_fear().week_end();
    CHECK(town_fear().tenths(EDistrict::MARKET) == 285);
    fear::in(EDistrict::MARKET, 200);
    CHECK(town_fear().value(EDistrict::MARKET) == fear::MAX_FEAR);
    fear::in(EDistrict::MARKET, -500);
    CHECK(town_fear().value(EDistrict::MARKET) == 0);

    // steady deeds settle: 3 points a week hold it at 60
    for (int week = 0; week < 200; ++week) {
        fear::in(EDistrict::UPPER_TOWN, 3);
        town_fear().week_end();
    }
    CHECK(town_fear().value(EDistrict::UPPER_TOWN) >= 55);
    CHECK(town_fear().value(EDistrict::UPPER_TOWN) <= 60);

    // feared from 50
    town_fear().reset();
    fear::in(EDistrict::LOWER_TOWN, fear::FEARED - 1);
    CHECK_FALSE(fear::feared(EDistrict::LOWER_TOWN));
    CHECK(fear::text(EDistrict::LOWER_TOWN) == "Fear 49");
    fear::in(EDistrict::LOWER_TOWN, 1);
    CHECK(fear::feared(EDistrict::LOWER_TOWN));
    CHECK(fear::text(EDistrict::LOWER_TOWN) == "Feared 50");
}

TEST_CASE("fear: the deeds that spread it, and where") {
    test_game::sHeadlessGame game;
    town_fear().reset();
    // the seat: the district with most of the player's businesses, Rose Street if he has none
    gangs().set_businesses(districts::Counts{});
    CHECK(fear::seat() == EDistrict::ROSE_STREET);
    districts::Counts held{};
    districts::at(held, EDistrict::MARKET) = 12;
    districts::at(held, EDistrict::UPPER_TOWN) = 5;
    gangs().set_businesses(held);
    CHECK(fear::seat() == EDistrict::MARKET);
    fear::in_seat(4);
    CHECK(town_fear().value(EDistrict::MARKET) == 4);

    // a building on a lot of the map spreads it in its district (the brothel street is in Rose Street)
    CHECK(fear::of_building(*game.brothel) == EDistrict::ROSE_STREET);
    fear::at_building(*game.brothel, fear::STORM);
    CHECK(town_fear().value(EDistrict::ROSE_STREET) == fear::STORM);

    // an execution: the whole town hears of it
    fear::everywhere(fear::EXECUTION);
    for (auto district : districts::ALL) CHECK(town_fear().value(district) >= fear::EXECUTION);
}

TEST_CASE("fear: the rival's character decides whether its men dare") {
    g_Dice.seed(501u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& cautious = quiet_rival(EClass::DIVE, ECharacter::CAUTIOUS, "brothel_2");
    cRival& vengeful = quiet_rival(EClass::DIVE, ECharacter::VENGEFUL, "brothel_3");
    cRival& predatory = quiet_rival(EClass::DIVE, ECharacter::PREDATORY, "brothel_4");
    town_fear().reset();
    // not feared: nobody turns back
    fear::in(EDistrict::MARKET, fear::FEARED - 1);
    for (cRival* rival : {&cautious, &vengeful, &predatory}) CHECK(deterred_percent(*rival, EDistrict::MARKET, false) == 0);

    fear::in(EDistrict::MARKET, 1);
    CHECK(deterred_percent(cautious, EDistrict::MARKET, false) == 100);
    CHECK(deterred_percent(cautious, EDistrict::MARKET, true) == 100);
    // a vengeful rival does not care in its revenge, otherwise it is like the others: half the time
    CHECK(deterred_percent(vengeful, EDistrict::MARKET, true) == 0);
    const int vengeful_otherwise = deterred_percent(vengeful, EDistrict::MARKET, false);
    const int predatory_any = deterred_percent(predatory, EDistrict::MARKET, true);
    CHECK(vengeful_otherwise >= 40);
    CHECK(vengeful_otherwise <= 60);
    CHECK(predatory_any >= 40);
    CHECK(predatory_any <= 60);
}

TEST_CASE("fear: a rival's men turn back from the player's slaves where he is feared, unless it is vengeful") {
    g_Dice.seed(502u);
    test_game::sHeadlessGame game;
    empty_town();
    town_fear().reset();
    fear::in(EDistrict::ROSE_STREET, fear::MAX_FEAR);
    sGirl& slave = player_slave(game);
    const std::uint64_t id = slave.GetID();

    SUBCASE("a cautious rival at war does not dare") {
        cRival& rival = quiet_rival(EClass::DIVE, ECharacter::CAUTIOUS);
        rival.m_Relation = ERivalRelation::WAR;
        rival.m_HitGirls = true;
        // stage 6c: its garrison stays at home, two gangs go out
        rival.m_NumGangs = takeover::GARRISON + 2;
        rivals_week();
        CHECK(in_brothel(game, id));
        CHECK(messages_with("came for your slaves in " + game.brothel->name() + ", but they fear you there and turn back") >= 1);
        CHECK(rival.m_ChurchTenths == 0);
    }
    SUBCASE("a vengeful one comes anyway, and the church judges it for it") {
        cRival& rival = quiet_rival(EClass::DIVE, ECharacter::VENGEFUL);
        rival.m_Relation = ERivalRelation::WAR;
        rival.m_HitGirls = true;
        // stage 6c: its garrison stays at home, one gang goes out
        rival.m_NumGangs = takeover::GARRISON + 1;
        rivals_week();
        CHECK_FALSE(in_brothel(game, id));
        CHECK(messages_with("came for your slaves, and you had no guard") == 1);
        // the kidnapping (the church's week of the rival came before its gangs went out)
        CHECK(rival.m_ChurchTenths == church::KIDNAPPING * 10);
    }
}

TEST_CASE("fear: a feared district keeps some middle-class guests away, gives way to extortion and costs the player") {
    test_game::sHeadlessGame game;
    town_fear().reset();
    CHECK(fear::guests_percent(EDistrict::ROSE_STREET) == 0);
    CHECK(fear::extortion_bonus(EDistrict::ROSE_STREET) == 0);
    CHECK(fear::faction_tenths() == 0);
    fear::in(EDistrict::ROSE_STREET, 60);
    fear::in(EDistrict::MARKET, 100);
    CHECK(fear::guests_percent(EDistrict::ROSE_STREET) == 12);
    CHECK(fear::guests_percent(EDistrict::MARKET) == 20);
    CHECK(fear::extortion_bonus(EDistrict::MARKET) == fear::EXTORTION_BONUS);
    CHECK(fear::faction_tenths() == 2 * fear::FACTION_TENTHS);

    // the guests: only the middle class, so far fewer than 12% of all
    for (int i = 0; i < 8; ++i) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20);
        REQUIRE(girl);
        game.brothel->add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = JOB_WHOREBROTHEL;
    }
    auto customers = [&]() {
        int total = 0;
        for (unsigned seed = 1; seed <= 40; ++seed) {
            g_Dice.seed(seed);
            g_Game->customers().GenerateCustomers(*game.brothel, true);
            total += g_Game->customers().GetNumCustomers();
        }
        return total;
    };
    const int feared = customers();
    bool told = false;
    for (int i = 0; i < game.brothel->m_Events.GetNumEvents(); ++i) {
        if (game.brothel->m_Events.GetMessage(i).GetMessage().find("The town fears you in Rose Street") != std::string::npos ||
            game.brothel->m_Events.GetMessage(i).GetMessage().find("The town fears you in Rose Street") != std::string::npos)
            told = true;
    }
    CHECK(told);
    town_fear().reset();
    const int calm = customers();
    MESSAGE("customers in 40 nights: ", calm, " in a calm district, ", feared, " where the player is feared (60)");
    CHECK(feared < calm);
    CHECK(feared > calm * 88 / 100);

    // the week: the church and the nobility hold it against the player, and the fear fades
    town_fear().reset();
    fear::in(EDistrict::ROSE_STREET, 60);
    fear::in(EDistrict::MARKET, 100);
    const int church = g_Game->factions().tenths(factions::EFaction::CHURCH);
    const int nobility = g_Game->factions().tenths(factions::EFaction::NOBILITY);
    g_Game->NextWeek();
    scripting::answer_headless_dialogs();
    CHECK(g_Game->factions().tenths(factions::EFaction::CHURCH) < church);
    CHECK(g_Game->factions().tenths(factions::EFaction::NOBILITY) < nobility);
    CHECK(town_fear().value(EDistrict::MARKET) < 100);
}

TEST_CASE("fear: it goes into the save and comes back") {
    test_game::sHeadlessGame game;
    town_fear().reset();
    fear::in(EDistrict::ROSE_STREET, 7);
    fear::in(EDistrict::LOWER_TOWN, 64);
    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Fear");
    doc.InsertEndChild(el);
    town_fear().save(*el);
    town_fear().reset();
    town_fear().load(el);
    CHECK(town_fear().value(EDistrict::ROSE_STREET) == 7);
    CHECK(town_fear().value(EDistrict::LOWER_TOWN) == 64);
    CHECK(town_fear().value(EDistrict::MARKET) == 0);
    // an older save without it: no fear anywhere
    town_fear().load(nullptr);
    for (auto district : districts::ALL) CHECK(town_fear().value(district) == 0);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The church
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("church: it judges a rival's deeds as it judges the player's, and preaches against its house") {
    g_Dice.seed(503u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE, ECharacter::PREDATORY);
    CHECK(church::text(rival) == "Neutral 0");
    for (int i = 0; i < 5; ++i) church::judge_rival(rival, church::KIDNAPPING);
    CHECK(church::standing(rival) == -20);
    // hostile: a tenth of the middle class stays away, and the townhouse's guests are half middle class
    const int middle = establishment::class_data(EClass::TOWNHOUSE).Middle;
    const int percent = church::sermon_percent(rival);
    CHECK(percent == 10 * middle / 100);
    const int lost = church::rival_week(rival, 1000);
    CHECK(lost == 1000 * percent / 100);
    CHECK(lost > 0);
    CHECK(messages_with("The priests preach against") == 1);
    // and it fades like the player's standing
    CHECK(rival.m_ChurchTenths == -200 + 10);
    CHECK(church::sermon_percent(rival) == 0);

    // the player's deeds go to his standing
    const int before = g_Game->factions().standing(factions::EFaction::CHURCH);
    church::judge_player(church::STORMING, "the brothels you stormed");
    CHECK(g_Game->factions().standing(factions::EFaction::CHURCH) == before + church::STORMING);
}

TEST_CASE("church: a cautious rival buys the temple's goodwill before the sermons start") {
    g_Dice.seed(504u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& cautious = quiet_rival(EClass::DIVE, ECharacter::CAUTIOUS, "brothel_2");
    cRival& predatory = quiet_rival(EClass::DIVE, ECharacter::PREDATORY, "brothel_3");
    for (cRival* rival : {&cautious, &predatory}) {
        church::judge_rival(*rival, church::GIFT_BELOW);
        church::rival_week(*rival, 0);
    }
    CHECK(cautious.m_Gold == 50000 - church::GIFT_GOLD);
    CHECK(cautious.m_ChurchGiftWeek == 0);
    CHECK(church::standing(cautious) > church::GIFT_BELOW);
    CHECK(predatory.m_Gold == 50000);
    CHECK(messages_with("gives the temple 200 gold") == 1);
    // not again within four weeks
    church::judge_rival(cautious, church::GIFT_BELOW);
    church::rival_week(cautious, 0);
    CHECK(cautious.m_Gold == 50000 - church::GIFT_GOLD);
}

TEST_CASE("church: what it thinks of a rival is saved") {
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::SALON, ECharacter::CAUTIOUS);
    rival.m_ChurchTenths = -237;
    rival.m_ChurchGiftWeek = 9;
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    rivals().SaveRivalsXML(*root);
    empty_town();
    REQUIRE(rivals().LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    cRival* loaded = rivals().rival_on("brothel_2");
    REQUIRE(loaded);
    CHECK(loaded->m_ChurchTenths == -237);
    CHECK(loaded->m_ChurchGiftWeek == 9);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The rule of the town
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("rule: how far the player is from ruling the town, by district") {
    g_Dice.seed(505u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& swords = quiet_rival(EClass::DIVE, ECharacter::PREDATORY, "brothel_2");
    swords.m_Name = "Severed Swords";
    quiet_rival(EClass::TOWNHOUSE, ECharacter::CAUTIOUS, "brothel_3").m_Relation = ERivalRelation::TRIBUTARY;
    quiet_rival(EClass::DIVE, ECharacter::VENGEFUL, "brothel_4").m_Relation = ERivalRelation::ALLIED;
    districts::at(swords.m_Businesses, EDistrict::MARKET) = 38;
    districts::Counts held{};
    districts::at(held, EDistrict::ROSE_STREET) = districts::majority(EDistrict::ROSE_STREET);
    districts::at(held, EDistrict::MARKET) = 31;
    gangs().set_businesses(held);

    CHECK(rule::districts_held() == 1);
    CHECK(rule::rivals_left() == 3);
    CHECK(rule::rivals_beaten() == 0);
    CHECK(rule::tributaries() == 1);
    CHECK(rule::allies() == 1);
    CHECK(rule::district_value(EDistrict::ROSE_STREET) == "yours");
    const int market = districts::data(EDistrict::MARKET).Businesses;
    const int need = districts::majority(EDistrict::MARKET);
    CHECK(rule::district_value(EDistrict::MARKET) == "need " + std::to_string(need - 31));
    CHECK(rule::district_text(EDistrict::MARKET) ==
          "Market: you hold 31 of " + std::to_string(market) + " businesses; a majority needs " + std::to_string(need) +
          ". Severed Swords holds the most (38).");

    // a rival's brothel the player takes counts as a rival beaten
    const rule::sSnapshot before = rule::snapshot();
    g_Game->gold().misc_credit(1000000);
    swords.m_Relation = ERivalRelation::NEUTRAL;
    cBuilding& bought = takeover::buy(swords);
    CHECK(rule::rivals_beaten() == 1);
    CHECK(rule::rivals_left() == 2);
    REQUIRE(rule::taken_brothels().size() == 1);
    CHECK(rule::taken_brothels().front() == &bought);

    // the news of the week: a district won, a rival beaten
    districts::at(held, EDistrict::MARKET) = need;
    gangs().set_businesses(held);
    const auto news = rule::news(before, rule::snapshot());
    REQUIRE(news.size() == 2);
    CHECK(news[0] == "You hold the majority in the Market now: 2 of 5 districts are yours.");
    CHECK(news[1] == "A rival is beaten: 2 rivals are left.");
    // and a district lost
    const rule::sSnapshot now = rule::snapshot();
    districts::at(held, EDistrict::ROSE_STREET) = 0;
    gangs().set_businesses(held);
    const auto lost = rule::news(now, rule::snapshot());
    REQUIRE(lost.size() == 1);
    CHECK(lost[0] == "You lost the majority in Rose Street: 1 of 5 districts is yours.");
    // nothing changed, no news
    CHECK(rule::news(rule::snapshot(), rule::snapshot()).empty());
}

TEST_CASE("rule: when the last rival falls the town is the player's, and no new rival comes") {
    g_Dice.seed(506u);
    test_game::sHeadlessGame game;
    empty_town();
    REQUIRE_FALSE(g_Game->player().m_WinGame);
    rivals().check_rivals();
    CHECK(g_Game->player().m_WinGame);
    CHECK(game_messages_with(game, "No rival brothel is left in Crossgate") == 1);
    CHECK(game_messages_with(game, "you hold 0 of 5 districts") == 1);
    for (int week = 0; week < 200; ++week) rivals().check_rivals();
    CHECK(rivals().GetNumRivals() == 0);
    CHECK(game_messages_with(game, "No rival brothel is left in Crossgate") == 1);

    // with every district, the text says so
    districts::Counts held{};
    for (auto district : districts::ALL) districts::at(held, district) = districts::majority(district);
    gangs().set_businesses(held);
    CHECK(cRivalManager::victory_text().find("Every district pays you") != std::string::npos);
}

// ---------------------------------------------------------------------------------------------------------------------
//  Measurements (skipped; run with --no-skip)
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    /// The player's first hireable gang, as a new game offers it, on guard.
    void hire_guard() {
        if (gangs().GetNumHireableGangs() == 0) gangs().AddNewGang();
        gangs().HireGang(0);
        gangs().GetPlayerGangs().back()->m_MissionID = MISS_GUARDING;
    }
}

TEST_CASE("stage 5d measurement: fear 50 against a guard, with the rivals at war" * doctest::skip()) {
    const char* runs_env = std::getenv("RUNS");
    const char* weeks_env = std::getenv("WEEKS");
    const char* war_env = std::getenv("WAR");       // how many rivals are at war with the player
    const int RUNS = runs_env ? std::atoi(runs_env) : 8, WEEKS = weeks_env ? std::atoi(weeks_env) : 26;
    const int WAR = war_env ? std::atoi(war_env) : 1;
    for (const char* mode : {"nothing", "one guard", "fear 50", "fear 50 and a guard"}) {
        const std::string m = mode;
        const bool with_guard = m.find("guard") != std::string::npos;
        const bool with_fear = m.find("fear") != std::string::npos;
        double lost = 0, turned = 0, held = 0, through = 0, church = 0;
        for (int run = 0; run < RUNS; ++run) {
            g_Dice.seed(6007u * (run + 1));
            test_game::sHeadlessGame game;
            g_Game->gold().misc_credit(500000);
            rivals().CreateStartingRivals();
            for (int i = 0; i < WAR && i < (int)rivals().GetRivals().size(); ++i)
                rivals().GetRivals()[i]->m_Relation = ERivalRelation::WAR;
            districts::Counts start{};
            for (auto district : districts::ALL) districts::at(start, district) = 15;
            gangs().set_businesses(start);
            if (with_guard) hire_guard();
            const int church_before = g_Game->factions().standing(factions::EFaction::CHURCH);
            for (int w = 1; w <= WEEKS; ++w) {
                if (with_fear) {
                    town_fear().reset();
                    fear::everywhere(fear::FEARED);
                }
                g_Game->NextWeek();
                scripting::answer_headless_dialogs();
                turned += messages_with("they fear you there and turn back") + messages_with("but they fear you and turn back");
                held += messages_with("But you maintain control") + messages_with("But they fail");
                through += messages_with("undefended territories") + messages_with("You have no guards so your rival") +
                           messages_with("You lose the territory") + messages_with("Your men are defeated");
            }
            lost += districts::total(start) - districts::total(gangs().businesses());
            church += g_Game->factions().standing(factions::EFaction::CHURCH) - church_before;
        }
        MESSAGE(m, " (", WEEKS, " weeks, ", WAR, " rival(s) at war): businesses lost ", lost / RUNS, "; attacks turned back by fear ",
                turned / RUNS, ", beaten off by the guard ", held / RUNS, ", got through ", through / RUNS,
                "; church ", church / RUNS);
    }
}

TEST_CASE("stage 5d measurement: fear and the church in a year of extortion" * doctest::skip()) {
    const char* runs_env = std::getenv("RUNS");
    const char* gangs_env = std::getenv("GANGS");   // gangs on extortion
    const char* raid_env = std::getenv("RAID");     // the player's gang takes a girl of the weakest rival every RAID weeks
    const int RUNS = runs_env ? std::atoi(runs_env) : 8, GANGS = gangs_env ? std::atoi(gangs_env) : 3;
    const int RAID = raid_env ? std::atoi(raid_env) : 0;
    std::array<double, districts::COUNT> fear13{}, fear26{}, fear52{};
    double feared_weeks = 0, sermons = 0, gifts = 0, hostile_rivals = 0, slaves_taken = 0, church = 0, nobility = 0;
    double raided_church = 0, raided_sermons = 0;
    for (int run = 0; run < RUNS; ++run) {
        g_Dice.seed(4243u * (run + 1));
        test_game::sHeadlessGame game;
        g_Game->gold().misc_credit(500000);
        rivals().CreateStartingRivals();
        for (int i = 0; i < GANGS + 1; ++i) {
            hire_guard();
            if (i > 0) gangs().GetPlayerGangs().back()->m_MissionID = MISS_EXTORTION;
        }
        // five slaves for a rival in revenge to take
        for (int i = 0; i < 5; ++i) player_slave(game);
        cRival* raided = nullptr;
        cMissionCaptureRivalGirl mission;
        for (int w = 1; w <= 52; ++w) {
            if (RAID > 0 && w % RAID == 0) {
                if (!raided || raided->is_defeated() || raided->num_girls() == 0) {
                    raided = nullptr;
                    for (auto& r : rivals().GetRivals()) {
                        if (!r->is_defeated() && r->num_girls() > 0 && (!raided || r->m_Power < raided->m_Power))
                            raided = r.get();
                    }
                }
                if (raided) {
                    sGang gang("Raiders");
                    gang.m_Num = 15;
                    for (int& skill : gang.m_Skills) skill = 100;
                    for (int& stat : gang.m_Stats) stat = 100;
                    sGirl* target = raided->m_Girls.get_girl(0);
                    gangs().SendForGirl(gang, raided->m_Lot, target->GetID(), target->FullName());
                    mission.run(gang);
                }
            }
            // the gangs stay strong enough to work: the player refills them
            for (auto& gang : gangs().GetPlayerGangs()) gang->m_Num = 15;
            g_Game->NextWeek();
            scripting::answer_headless_dialogs();
            sermons += messages_with("The priests preach against");
            slaves_taken += messages_with("They took ");
            if (raided) raided_sermons += messages_with("The priests preach against " + raided->m_BrothelName);
            gifts += messages_with("gives the temple");
            for (auto district : districts::ALL) {
                const int value = town_fear().value(district);
                if (w == 13) fear13[static_cast<int>(district)] += value;
                if (w == 26) fear26[static_cast<int>(district)] += value;
                if (w == 52) fear52[static_cast<int>(district)] += value;
                if (fear::feared(district)) feared_weeks += 1;
            }
        }
        for (auto& rival : rivals().GetRivals()) if (church::standing(*rival) <= factions::HOSTILE_FROM) hostile_rivals += 1;
        if (raided) raided_church += church::standing(*raided);
        church += g_Game->factions().standing(factions::EFaction::CHURCH);
        nobility += g_Game->factions().standing(factions::EFaction::NOBILITY);
    }
    auto show = [&](const std::array<double, districts::COUNT>& f) {
        std::string text;
        for (auto district : districts::ALL)
            text += std::string(districts::name(district)) + " " + std::to_string(static_cast<int>(f[static_cast<int>(district)] / RUNS)) + "  ";
        return text;
    };
    MESSAGE(GANGS, " gangs on extortion, one on guard: fear at week 13: ", show(fear13), "| week 26: ", show(fear26),
            "| week 52: ", show(fear52));
    MESSAGE("feared district-weeks ", feared_weeks / RUNS, " of ", 52 * districts::COUNT, "; sermons against rivals ", sermons / RUNS,
            ", their gifts to the temple ", gifts / RUNS, ", rivals hostile to the church at the end ", hostile_rivals / RUNS,
            "; the player's church ", church / RUNS, ", nobility ", nobility / RUNS);
    if (RAID > 0) {
        MESSAGE("raids every ", RAID, " weeks: slaves taken in revenge ", slaves_taken / RUNS, "; the raided rival's church at the end ",
                raided_church / RUNS, ", sermons against it ", raided_sermons / RUNS);
    }
}
