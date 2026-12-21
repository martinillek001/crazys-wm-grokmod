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

// Stage 3b of the rebuild: crimes in the dungeon. The law protects free girls and slaves without papers; the guard and
// the city hall learn at once of what cannot be hidden, and of the rest when a victim testifies.

#include <cstdlib>
#include <deque>
#include <map>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "Factions.h"
#include "Law.h"
#include "DungeonActions.h"
#include "cGirlTorture.h"
#include "cGold.h"
#include "cRng.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cTariff.h"
#include "gang_missions.h"
#include "events.h"
#include "cGirls.h"
#include "cLuaScript.h"
#include "scripting.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "traits/ids.h"
#include "traits/ITraitsCollection.h"
#include "traits/ITraitSpec.h"

extern cRng g_Dice;

using factions::EFaction;

namespace {
    factions::cFactions& town() { return g_Game->factions(); }
    int standing(EFaction faction) { return town().standing(faction); }
    cPlayer& player() { return g_Game->player(); }
    int suspicion() { return player().suspicion(); }
    void clear_suspicion() { player().suspicion(-player().suspicion()); }

    /// A girl in the dungeon: healthy, and too tired to fight back. A slave if an origin is given.
    sGirl& prisoner(int reason = DUNGEON_GIRLKIDNAPPED) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 100);
        girl->set_stat(STAT_FAME, 40);
        sGirl& ref = *girl;
        g_Game->dungeon().AddGirl(girl, reason);
        return ref;
    }

    sGirl& slave_prisoner(ESlaveOrigin origin) {
        sGirl& girl = prisoner(DUNGEON_NEWSLAVE);
        girl.set_slave();
        girl.m_SlaveOrigin = origin;
        return girl;
    }

    /// A girl in the brothel.
    std::shared_ptr<sGirl> employee(cBuilding& building) {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        building.add_girl(girl);
        return girl;
    }

    /// The player tortures her in the dungeon, as from the dungeon screen.
    void torture(sGirl& girl) {
        girl.m_Tort = false;
        cGirlTorture torture(&girl);
    }

    /// The disposition at 100, where an evil deed counts in full (`cPlayer::Scale200`).
    void saint() {
        for (int i = 0; i < 20 && player().disposition() < 100; ++i) player().disposition(100);
        REQUIRE(player().disposition() == 100);
    }

    /// How much evil `deed` adds, measured from a disposition of 100.
    template<class F>
    int evil_of(F&& deed) {
        saint();
        deed();
        return 100 - player().disposition();
    }

    int week() { return (int)g_Game->get_weeks_played(); }
}

TEST_CASE("crimes: torturing a free girl is talked about, goes into her record and the church minds it") {
    test_game::sHeadlessGame game;
    clear_suspicion();
    sGirl& girl = prisoner();
    torture(girl);
    REQUIRE(girl.m_TimesTortured == 1);
    CHECK(suspicion() == law::TORTURE_SUSPICION);
    CHECK(girl.m_Victim.Tortures == 1);
    CHECK(standing(EFaction::CHURCH) == -4);
    // the guard and the city hall learn of it only from her
    CHECK(standing(EFaction::GUARD) == 0);
    CHECK(standing(EFaction::CITY_HALL) == 0);
}

TEST_CASE("crimes: a lawful slave is her master's to punish; one without papers is not") {
    test_game::sHeadlessGame game;
    clear_suspicion();
    sGirl& lawful = slave_prisoner(ESlaveOrigin::MARKET);
    torture(lawful);
    REQUIRE(lawful.m_TimesTortured == 1);
    CHECK(suspicion() == 0);
    CHECK(standing(EFaction::CHURCH) == -2);
    CHECK_FALSE(lawful.m_Victim.any());

    sGirl& illegal = slave_prisoner(ESlaveOrigin::ILLEGAL);
    torture(illegal);
    CHECK(suspicion() == law::TORTURE_SUSPICION);
    CHECK(illegal.m_Victim.Tortures == 1);
    CHECK(standing(EFaction::CHURCH) == -6);
}

TEST_CASE("crimes: the violence of a week raises the suspicion by at most 12") {
    test_game::sHeadlessGame game;
    clear_suspicion();
    std::vector<sGirl*> girls;
    for (int i = 0; i < 5; ++i) girls.push_back(&prisoner());
    for (sGirl* girl : girls) torture(*girl);
    REQUIRE(5 * law::TORTURE_SUSPICION > law::VIOLENCE_SUSPICION_CAP);
    CHECK(suspicion() == law::VIOLENCE_SUSPICION_CAP);
    // each is still in her record, and the church still minds each
    for (sGirl* girl : girls) CHECK(girl->m_Victim.Tortures == 1);
    CHECK(standing(EFaction::CHURCH) == -20);
}

TEST_CASE("crimes: forced sex counts once a week for each girl") {
    test_game::sHeadlessGame game;
    clear_suspicion();
    sGirl& girl = prisoner();
    law::forced_sex(girl);
    CHECK(suspicion() == law::FORCED_SEX_SUSPICION);
    CHECK(girl.m_Victim.ForcedSex == 1);
    CHECK(standing(EFaction::CHURCH) == -4);
    law::forced_sex(girl);
    CHECK(suspicion() == law::FORCED_SEX_SUSPICION);
    CHECK(girl.m_Victim.ForcedSex == 1);
    CHECK(standing(EFaction::CHURCH) == -4);

    // the next week, it counts again
    g_Game->NextWeek();
    const int before = suspicion();
    law::forced_sex(girl);
    CHECK(suspicion() == before + law::FORCED_SEX_SUSPICION);
    CHECK(girl.m_Victim.ForcedSex == 2);

    // a lawful slave: only the church, at most 6 a week for all cruelty to slaves
    clear_suspicion();
    const int church = standing(EFaction::CHURCH);
    std::vector<sGirl*> slaves;
    for (int i = 0; i < 4; ++i) slaves.push_back(&slave_prisoner(ESlaveOrigin::DEBT));
    law::forced_sex(*slaves[0]);
    CHECK(standing(EFaction::CHURCH) == church - 2);
    for (sGirl* slave : slaves) law::forced_sex(*slave);
    CHECK(standing(EFaction::CHURCH) == church - law::SLAVE_CRUELTY_CAP);
    CHECK(suspicion() == 0);
    for (sGirl* slave : slaves) CHECK_FALSE(slave->m_Victim.any());
}

TEST_CASE("crimes: an unregistered brand shows at once") {
    test_game::sHeadlessGame game;
    g_Game->gold().misc_credit(1000 - g_Game->gold().ival());
    clear_suspicion();
    sGirl& girl = prisoner();
    dungeon::sSelection selection;
    selection.Girls = {&girl};
    dungeon::enslave(g_Game->dungeon(), selection);
    REQUIRE(girl.is_illegal_slave());
    // 6 and a tenth of her fame of 40
    CHECK(suspicion() == law::BRAND_SUSPICION + 4);
    CHECK(standing(EFaction::GUARD) == -8);
    CHECK(standing(EFaction::CITY_HALL) == -10);
    CHECK(standing(EFaction::CHURCH) == -5);
    CHECK(standing(EFaction::NOBILITY) == -3);
    CHECK(girl.m_Victim.Branded);
    CHECK(girl.has_active_trait(traits::UNREGISTERED_BRAND));
    CHECK(g_Game->gold().ival() == 1000 - law::BRAND_COST);
    CHECK(game.sink->has_message_containing("tracking spell"));

    // a torturer who knows the magic saves the fee, nothing else
    auto mage = employee(*game.brothel);
    mage->m_DayJob = mage->m_NightJob = JOB_TORTURER;
    mage->set_skill_direct(SKILL_MAGIC, 80);
    REQUIRE(law::has_own_tattoo_mage());
    sGirl& second = prisoner();
    second.set_stat(STAT_FAME, 0);
    selection.Girls = {&second};
    dungeon::enslave(g_Game->dungeon(), selection);
    REQUIRE(second.is_illegal_slave());
    CHECK(g_Game->gold().ival() == 1000 - law::BRAND_COST);
    CHECK(suspicion() == 2 * law::BRAND_SUSPICION + 4);
    CHECK(standing(EFaction::GUARD) == -16);
    CHECK(standing(EFaction::CITY_HALL) == -20);

    // the button's tooltip says so, in four lines at most
    CHECK(law::branding_cost_text(prisoner(), DUNGEON_GIRLKIDNAPPED).find("guard -8, city hall -10") !=
          std::string::npos);
    for (int reason : {DUNGEON_GIRLKIDNAPPED, DUNGEON_GIRLCAPTURED, DUNGEON_CUSTBEATGIRL}) {
        sGirl& next = prisoner(reason);
        next.set_stat(STAT_FAME, 100);
        CHECK(law::branding_cost_text(next, reason).size() <= 180);
    }
}

TEST_CASE("crimes: a free woman's death in the dungeon cannot be hidden") {
    test_game::sHeadlessGame game;
    clear_suspicion();
    sGirl& girl = prisoner();
    girl.set_stat(STAT_HEALTH, 0);
    REQUIRE(girl.is_dead());
    REQUIRE_FALSE(law::death_evidence());
    g_Game->dungeon().Update();
    CHECK(suspicion() == law::DEATH_SUSPICION + 4);
    CHECK(standing(EFaction::GUARD) == law::DEATH_GUARD);
    CHECK(standing(EFaction::CITY_HALL) == law::DEATH_CITY_HALL);
    CHECK(standing(EFaction::CHURCH) == -10);
    CHECK(player().crimes().MurderWeek == week());
    CHECK(law::death_evidence());
    CHECK(game.sink->has_message_containing("She was a free woman"));
    // the body goes the next week, and is not counted again
    g_Game->dungeon().Update();
    CHECK(suspicion() == law::DEATH_SUSPICION + 4);
    CHECK(g_Game->dungeon().GetNumGirls() == 0);

    // a lawful slave's death
    clear_suspicion();
    sGirl& slave = slave_prisoner(ESlaveOrigin::MARKET);
    slave.set_stat(STAT_HEALTH, 0);
    g_Game->dungeon().Update();
    CHECK(suspicion() == law::DEATH_SUSPICION_LEGAL);
    CHECK(standing(EFaction::GUARD) == law::DEATH_GUARD - 2);
    CHECK(standing(EFaction::CITY_HALL) == law::DEATH_CITY_HALL);
    CHECK(standing(EFaction::CHURCH) == -15);
}

TEST_CASE("crimes: a customer in the dungeon is a free man") {
    test_game::sHeadlessGame game;
    clear_suspicion();
    g_Game->dungeon().AddCust(DUNGEON_CUSTNOPAY, 0, false);
    sDungeonCust* cust = g_Game->dungeon().GetCust(0);
    REQUIRE(cust);
    dungeon::sSelection selection;
    selection.Customers = {cust};
    dungeon::torture(g_Game->dungeon(), selection);
    CHECK(suspicion() == law::CUSTOMER_TORTURE_SUSPICION);
    CHECK(standing(EFaction::CHURCH) == -2);
    CHECK(standing(EFaction::GUARD) == 0);

    // the cap of the week holds for customers too
    for (int i = 0; i < 4; ++i) law::forced_sex(prisoner());
    REQUIRE(law::CUSTOMER_TORTURE_SUSPICION + 4 * law::FORCED_SEX_SUSPICION > law::VIOLENCE_SUSPICION_CAP);
    CHECK(suspicion() == law::VIOLENCE_SUSPICION_CAP);

    // his death: always found out, counted once
    clear_suspicion();
    cust->m_Health = 0;
    g_Game->dungeon().Update();
    CHECK(suspicion() == law::CUSTOMER_DEATH_SUSPICION);
    CHECK(standing(EFaction::GUARD) == -10);
    CHECK(standing(EFaction::CITY_HALL) == -5);
    CHECK(standing(EFaction::CHURCH) == -2 - 16 - 5);
    CHECK(g_Game->dungeon().GetNumCusts() == 0);
    CHECK(g_Game->dungeon().GetNumDied() == 1);

    // a starving customer is warned of the week before
    g_Game->dungeon().AddCust(DUNGEON_CUSTSPY, 0, false);
    sDungeonCust* hungry = g_Game->dungeon().GetCust(0);
    hungry->m_Feeding = false;
    hungry->m_Health = 10;
    game.sink->messages.clear();
    g_Game->dungeon().Update();
    CHECK(game.sink->has_message_containing("will starve to death next week"));
}

TEST_CASE("crimes: a victim who gets away testifies, instead of the suspicion of an escape") {
    test_game::sHeadlessGame game;
    clear_suspicion();
    auto girl = employee(*game.brothel);
    law::kidnapped(*girl);
    girl->m_Victim.Tortures = 3;
    clear_suspicion();
    girl->run_away();
    CHECK(suspicion() == 18);
    CHECK(standing(EFaction::GUARD) == -14);
    CHECK(standing(EFaction::CITY_HALL) == -6);
    CHECK_FALSE(girl->m_Victim.any());
    CHECK(game.sink->has_message_containing("tells the guard"));
    CHECK(law::court_evidence());

    // a slave without papers who has something to tell gives you away only once
    clear_suspicion();
    auto illegal = employee(*game.brothel);
    illegal->set_slave();
    illegal->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
    illegal->m_Victim.Branded = true;
    illegal->run_away();
    const auto cost = law::testimony_cost(0, 0, false, true);
    CHECK(suspicion() == cost.Suspicion);
    CHECK(cost.Suspicion == 12);
    // ...and one with nothing to tell, as before
    clear_suspicion();
    auto quiet = employee(*game.brothel);
    quiet->set_slave();
    quiet->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
    quiet->run_away();
    CHECK(suspicion() == law::INFORMER_SUSPICION);

    // a lawful slave does not testify, whatever her record says
    auto lawful = employee(*game.brothel);
    lawful->set_slave();
    lawful->m_Victim.Tortures = 5;
    CHECK_FALSE(law::will_testify(*lawful));
}

TEST_CASE("crimes: killing a witness always costs more than her testimony") {
    for (int tortures = 0; tortures <= 20; ++tortures) {
        for (int forced = 0; forced <= 20; ++forced) {
            for (int flags = 0; flags < 4; ++flags) {
                const auto cost = law::testimony_cost(tortures, forced, flags & 1, flags & 2);
                CHECK(cost.Suspicion < law::DEATH_SUSPICION);
                CHECK(cost.Guard > law::DEATH_GUARD);
                CHECK(cost.CityHall > law::DEATH_CITY_HALL);
            }
        }
    }
    const auto worst = law::testimony_cost(100, 100, true, true);
    CHECK(worst.Suspicion == law::TESTIMONY_SUSPICION_MAX);
    CHECK(worst.Guard == law::TESTIMONY_GUARD_MAX);
    CHECK(worst.CityHall == law::TESTIMONY_CITY_HALL_MAX);
}

TEST_CASE("crimes: a raid frees the girls held against their will, and they testify") {
    test_game::sHeadlessGame game;
    g_Game->gold().cheat();
    g_Dice.seed(7);
    std::vector<sGirl*> kidnapped;
    for (int i = 0; i < 10; ++i) {
        sGirl& girl = prisoner();
        law::kidnapped(girl);
        kidnapped.push_back(&girl);
    }
    sGirl& punished = prisoner(DUNGEON_GIRLWHIM);       // your own girl, in the dungeon for a week
    sGirl& slave = slave_prisoner(ESlaveOrigin::MARKET);
    sGirl& captured = prisoner(DUNGEON_GIRLCAPTURED);   // from the catacombs
    captured.add_temporary_trait(traits::KIDNAPPED, 5);
    clear_suspicion();
    const long gold = g_Game->gold().ival();

    std::stringstream ss;
    const int taken = law::search(ss);
    MESSAGE("set free: ", taken, " of 10");
    CHECK(taken > 0);
    CHECK(taken < 10);
    CHECK(g_Game->dungeon().GetNumGirls() == 13 - taken);
    CHECK(g_Game->dungeon().GetGirlPos(&punished) >= 0);
    CHECK(g_Game->dungeon().GetGirlPos(&slave) >= 0);
    CHECK(g_Game->dungeon().GetGirlPos(&captured) >= 0);
    CHECK(g_Game->gold().ival() == gold - taken * law::CONFISCATION_FINE);
    CHECK(ss.str().find("held against") != std::string::npos);
    // each testifies: 12 suspicion, and 5 with the guard for the kidnapping besides the 5 for the find
    CHECK(game.sink->has_message_containing("tells the guard"));
    CHECK(suspicion() == std::min(100, 12 * taken));
    CHECK(standing(EFaction::GUARD) == std::max(-100, -10 * taken));
    CHECK(standing(EFaction::CITY_HALL) == 0);
    CHECK(law::court_evidence());
}

TEST_CASE("crimes: the court's evidence and its fine") {
    test_game::sHeadlessGame game;
    REQUIRE_FALSE(law::court_evidence());
    const long fine = law::court_fine();

    // a free woman's death is evidence for 8 weeks, and the fine is half again as much
    player().crimes().MurderWeek = week();
    CHECK(law::court_evidence());
    CHECK(law::court_fine() == fine * 3 / 2);
    player().crimes().MurderWeek = week() - 7;
    CHECK(law::death_evidence());
    player().crimes().MurderWeek = week() - 8;
    CHECK_FALSE(law::death_evidence());
    CHECK_FALSE(law::court_evidence());
    CHECK(law::court_fine() == fine);

    // a testimony is evidence
    auto girl = employee(*game.brothel);
    girl->m_Victim.ForcedSex = 1;
    REQUIRE(law::testify(*girl));
    CHECK(law::court_evidence());

    // the scapegoat without papers tells what was done to her, and goes free of her brand
    auto scapegoat = employee(*game.brothel);
    scapegoat->set_slave();
    scapegoat->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
    scapegoat->add_temporary_trait(traits::UNREGISTERED_BRAND, law::ILLEGAL_BRAND_WEEKS);
    scapegoat->m_Victim.Branded = true;
    REQUIRE(law::scapegoat() == scapegoat.get());
    const int guard = standing(EFaction::GUARD);
    law::sentence(law::GIVE_GIRL);
    CHECK_FALSE(scapegoat->is_slave());
    CHECK_FALSE(scapegoat->m_Victim.any());
    CHECK_FALSE(scapegoat->has_active_trait(traits::UNREGISTERED_BRAND));
    // her testimony (-5 for the brand) and the sentence (-10)
    CHECK(standing(EFaction::GUARD) == guard - 5 + factions::COURT_GUARD);
}

TEST_CASE("crimes: kidnapping and catching a runaway; nobody misses a girl from the catacombs") {
    test_game::sHeadlessGame game;
    clear_suspicion();
    auto free_girl = std::make_shared<sGirl>(false);
    law::kidnapped(*free_girl);
    CHECK(suspicion() == law::KIDNAP_SUSPICION);
    CHECK(free_girl->m_Victim.Kidnapped);
    auto slave = std::make_shared<sGirl>(false);
    slave->set_slave();
    law::kidnapped(*slave);
    CHECK(suspicion() == 4);
    CHECK_FALSE(slave->m_Victim.any());

    // the gang catches a free runaway: a kidnapping; a lawful slave: her master's right
    auto catch_runaway = [&](std::shared_ptr<sGirl> girl) {
        girl->set_stat(STAT_HEALTH, 100);
        girl->m_RunAway = 100;
        g_Game->AddGirlToRunaways(girl);
        sGang gang("Test Gang");
        gang.m_Num = 15;
        for (int& skill : gang.m_Skills) skill = 100;
        for (int& stat : gang.m_Stats) stat = 100;
        cMissionRecapture recapture;
        for (int i = 0; i < 30 && g_Game->GetNumRunaways() > 0; ++i) recapture.run(gang);
        REQUIRE(g_Game->GetNumRunaways() == 0);
    };
    clear_suspicion();
    auto runaway = std::make_shared<sGirl>(false);
    catch_runaway(runaway);
    CHECK(suspicion() == 4);
    CHECK(runaway->m_Victim.Kidnapped);
    clear_suspicion();
    auto slave_runaway = std::make_shared<sGirl>(false);
    slave_runaway->set_slave();
    catch_runaway(slave_runaway);
    CHECK(suspicion() == 0);
    CHECK_FALSE(slave_runaway->m_Victim.any());

    // a girl from the catacombs counts as a lawful slave in everything
    clear_suspicion();
    g_Game->gold().misc_credit(1000 - g_Game->gold().ival());
    sGirl& captured = prisoner(DUNGEON_GIRLCAPTURED);
    REQUIRE(captured.m_Victim.Catacombs);
    CHECK_FALSE(law::protected_by_law(captured));
    law::kidnapped(captured);
    torture(captured);
    law::forced_sex(captured);
    CHECK(suspicion() == 0);
    CHECK_FALSE(captured.m_Victim.any());
    CHECK(standing(EFaction::CHURCH) == -4);
    CHECK(evil_of([&]() { captured.m_Tort = false; torture(captured); }) == law::EVIL_TORTURE_LEGAL);
    // her brand is lawful, but the mage wants his fee
    dungeon::sSelection selection;
    selection.Girls = {&captured};
    dungeon::enslave(g_Game->dungeon(), selection);
    REQUIRE(captured.is_slave());
    CHECK(captured.m_SlaveOrigin == ESlaveOrigin::MARKET);
    CHECK_FALSE(captured.has_active_trait(traits::UNREGISTERED_BRAND));
    CHECK(g_Game->gold().ival() == 1000 - law::BRAND_COST);
    CHECK(suspicion() == 0);
    CHECK(standing(EFaction::GUARD) == 0);
    CHECK(standing(EFaction::CITY_HALL) == 0);
    // she sells for the full price, and a raid does not free her
    const int price = g_Game->tariff().slave_sell_price(captured);
    captured.m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
    CHECK(g_Game->tariff().slave_sell_price(captured) < price);
    captured.m_SlaveOrigin = ESlaveOrigin::MARKET;
    std::stringstream ss;
    for (int i = 0; i < 20; ++i) law::search(ss);
    CHECK(g_Game->dungeon().GetGirlPos(&captured) >= 0);
    // (the runaway caught above was free and kidnapped: the raids have set her free, and she testified)
    CHECK(runaway->m_Building == nullptr);
    CHECK(g_Game->dungeon().GetGirlPos(runaway.get()) < 0);
    // her death is a lawful slave's
    clear_suspicion();
    captured.set_stat(STAT_HEALTH, 0);
    g_Game->dungeon().Update();
    CHECK(suspicion() == law::DEATH_SUSPICION_LEGAL);
}

TEST_CASE("crimes: the record, where she came from, the brand and the last murder are saved") {
    test_game::sHeadlessGame game;
    auto girl = std::make_shared<sGirl>(false);
    girl->set_slave();
    girl->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
    girl->add_temporary_trait(traits::UNREGISTERED_BRAND, 10);
    girl->m_Victim.Kidnapped = true;
    girl->m_Victim.Tortures = 2;
    girl->m_Victim.ForcedSex = 3;
    girl->m_Victim.Branded = true;
    girl->m_Victim.Catacombs = true;
    girl->m_Victim.ForcedWeek = 5;
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertFirstChild(root);
    auto& el = girl->SaveGirlXML(*root);
    auto loaded = std::make_shared<sGirl>(false);
    REQUIRE(loaded->LoadGirlXML(&el));
    CHECK(loaded->m_Victim.Kidnapped);
    CHECK(loaded->m_Victim.Tortures == 2);
    CHECK(loaded->m_Victim.ForcedSex == 3);
    CHECK(loaded->m_Victim.Branded);
    CHECK(loaded->m_Victim.Catacombs);
    CHECK(loaded->m_Victim.ForcedWeek == 5);
    int remaining = 0;
    for (const auto& info : loaded->get_trait_info()) {
        if (std::string(info.trait->name()) == traits::UNREGISTERED_BRAND) remaining = info.remaining_time;
    }
    CHECK(remaining == 10);

    // a slave without papers from an older save gets the full time
    auto old = std::make_shared<sGirl>(false);
    old->set_slave();
    old->m_SlaveOrigin = ESlaveOrigin::ILLEGAL;
    auto& old_el = old->SaveGirlXML(*root);
    auto old_loaded = std::make_shared<sGirl>(false);
    REQUIRE(old_loaded->LoadGirlXML(&old_el));
    CHECK_FALSE(old_loaded->m_Victim.any());
    remaining = 0;
    for (const auto& info : old_loaded->get_trait_info()) {
        if (std::string(info.trait->name()) == traits::UNREGISTERED_BRAND) remaining = info.remaining_time;
    }
    CHECK(old_loaded->has_active_trait(traits::UNREGISTERED_BRAND));
    CHECK(remaining == law::ILLEGAL_BRAND_WEEKS);

    // the player's last murder and the crimes of the week
    player().crimes().MurderWeek = 12;
    player().crimes().Week = 13;
    player().crimes().Violence = 7;
    auto& player_el = player().SavePlayerXML(*root);
    player().crimes() = cPlayer::sCrimes{};
    REQUIRE(player().LoadPlayerXML(&player_el));
    CHECK(player().crimes().MurderWeek == 12);
    CHECK(player().crimes().Week == 13);
    CHECK(player().crimes().Violence == 7);
}

namespace {
    /// Answers the dialogs of the scripts: the choices from the list, in order, and closes the messages.
    class cScriptedUI : public scripting::IScriptUI {
    public:
        explicit cScriptedUI(std::deque<int> choices) : m_Choices(std::move(choices)) {}
        void ShowMessage(std::string, std::function<void()> on_closed) override {
            m_Pending.push_back(std::move(on_closed));
        }
        void ShowChoice(std::string, std::vector<std::string>, std::function<void(int)> on_choice) override {
            const int choice = m_Choices.empty() ? 0 : m_Choices.front();
            if (!m_Choices.empty()) m_Choices.pop_front();
            m_Pending.push_back([cb = std::move(on_choice), choice]() { cb(choice); });
        }
        void answer_all() {
            for (int guard = 0; !m_Pending.empty() && guard < 1000; ++guard) {
                auto next = std::move(m_Pending.front());
                m_Pending.pop_front();
                next();
            }
        }
    private:
        std::deque<int> m_Choices;
        std::deque<std::function<void()>> m_Pending;
    };

    struct sScopedUI {
        explicit sScopedUI(scripting::IScriptUI& ui) : m_Previous(scripting::set_script_ui(&ui)) {}
        ~sScopedUI() { scripting::set_script_ui(m_Previous); }
        scripting::IScriptUI* m_Previous;
    };
}

TEST_CASE("crimes: each Force choice in the dungeon counts as forced sex") {
    test_game::sHeadlessGame game;
    // 4 is Force; then 0: herself (through PlayerRapeGirl), 1: with another girl, 3: a bondage session
    for (int choice : {0, 1, 3}) {
        clear_suspicion();
        sGirl& girl = prisoner();
        cScriptedUI ui({4, choice});
        sScopedUI scoped(ui);
        girl.TriggerEvent(events::GIRL_INTERACT_DUNGEON);
        ui.answer_all();
        CAPTURE(choice);
        CHECK(girl.m_Victim.ForcedSex == 1);
        CHECK(suspicion() == law::FORCED_SEX_SUSPICION);
    }
    // talking to her is no crime
    clear_suspicion();
    sGirl& girl = prisoner();
    cScriptedUI ui({1});
    sScopedUI scoped(ui);
    girl.TriggerEvent(events::GIRL_INTERACT_DUNGEON);
    ui.answer_all();
    CHECK(girl.m_Victim.ForcedSex == 0);
    CHECK(suspicion() == 0);
}

TEST_CASE("crimes: the unregistered brand is forgotten after 26 weeks, or at once with papers") {
    test_game::sHeadlessGame game;
    g_Game->gold().cheat();
    auto girl = employee(*game.brothel);
    cGirls::SetSlaveStats(*girl);
    law::branded(*girl, ESlaveOrigin::ILLEGAL);
    law::kidnapped(*girl);
    REQUIRE(girl->has_active_trait(traits::UNREGISTERED_BRAND));
    for (int i = 0; i < law::ILLEGAL_BRAND_WEEKS - 1; ++i) {
        girl->DecayTemp();
        law::expire_brands();
    }
    CHECK(girl->is_illegal_slave());
    CHECK(girl->m_Victim.any());
    girl->DecayTemp();
    law::expire_brands();
    CHECK_FALSE(girl->is_illegal_slave());
    CHECK(girl->is_slave());
    CHECK(girl->m_SlaveOrigin == ESlaveOrigin::MARKET);
    CHECK_FALSE(girl->m_Victim.any());
    CHECK(game.sink->has_message_containing("Nobody remembers anymore"));

    // also in the dungeon, where the week of the dungeon wears the trait down
    sGirl& prisoner_girl = prisoner();
    cGirls::SetSlaveStats(prisoner_girl);
    law::branded(prisoner_girl, ESlaveOrigin::ILLEGAL);
    for (int i = 0; i < law::ILLEGAL_BRAND_WEEKS - 1; ++i) {
        g_Game->dungeon().Update();
        law::expire_brands();
    }
    REQUIRE(g_Game->dungeon().GetGirlPos(&prisoner_girl) >= 0);
    CHECK(prisoner_girl.is_illegal_slave());
    g_Game->dungeon().Update();
    law::expire_brands();
    CHECK(prisoner_girl.m_SlaveOrigin == ESlaveOrigin::MARKET);
    CHECK_FALSE(prisoner_girl.m_Victim.any());

    // papers end it at once
    auto bought = employee(*game.brothel);
    cGirls::SetSlaveStats(*bought);
    law::branded(*bought, ESlaveOrigin::ILLEGAL);
    REQUIRE(law::buy_papers(*bought));
    CHECK_FALSE(bought->has_active_trait(traits::UNREGISTERED_BRAND));
    CHECK_FALSE(bought->m_Victim.any());
    CHECK(bought->m_SlaveOrigin == ESlaveOrigin::MARKET);
}

TEST_CASE("crimes: setting a slave free forgets her brand and her record, and never hurts you") {
    test_game::sHeadlessGame game;
    auto hates = employee(*game.brothel);
    cGirls::SetSlaveStats(*hates);
    law::branded(*hates, ESlaveOrigin::ILLEGAL);
    hates->m_Victim.Tortures = 4;
    hates->set_stat(STAT_PCLOVE, -80);
    auto lawful = employee(*game.brothel);
    lawful->set_slave();
    lawful->m_Victim.ForcedSex = 2;
    clear_suspicion();
    const int guard = standing(EFaction::GUARD);
    game.sink->messages.clear();
    cGirls::FreeGirls({hates.get(), lawful.get()}, false);
    for (auto& girl : {hates, lawful}) {
        CHECK_FALSE(girl->is_slave());
        CHECK(girl->m_Building == game.brothel);
        CHECK_FALSE(girl->m_Victim.any());
        CHECK_FALSE(girl->has_active_trait(traits::UNREGISTERED_BRAND));
    }
    CHECK(suspicion() == 0);
    CHECK(standing(EFaction::GUARD) == guard);
    CHECK_FALSE(game.sink->has_message_containing("tells the guard"));
}

TEST_CASE("crimes: a city hall on your side buries the complaints, and the suspicion falls faster") {
    CHECK(factions::suspicion_fade_percent(0) == 10);
    CHECK(factions::suspicion_fade_percent(-100) == 10);
    CHECK(factions::suspicion_fade_percent(factions::FAVOURABLE_FROM) == 12);
    CHECK(factions::suspicion_fade_percent(factions::ALLY_FROM) == 17);
    CHECK(factions::suspicion_fade_percent(100) == 22);
    CHECK(law::weekly_decay(50, 17) == 8);
    CHECK(law::weekly_decay(10, 17) == 2);
    CHECK(law::weekly_decay(50) == 5);

    test_game::sHeadlessGame game;
    // at 20 there is no raid to lower it further
    auto week_from_20 = [&]() {
        clear_suspicion();
        player().suspicion(law::RAID_THRESHOLD, "testing");
        g_Game->NextWeek();
        return suspicion();
    };
    CHECK(week_from_20() == 18);
    CHECK(law::explain_now().find("falls by a tenth each week") != std::string::npos);

    // a hostile city hall does not slow it down
    town().change(EFaction::CITY_HALL, -100, "testing");
    CHECK(week_from_20() == 18);

    town().change(EFaction::CITY_HALL, 200, "testing");
    REQUIRE(standing(EFaction::CITY_HALL) >= 90);
    CHECK(week_from_20() == 16);
    CHECK(town().explain(EFaction::CITY_HALL).find("Its officials bury the complaints against you") !=
          std::string::npos);
    CHECK(law::explain_now().find("each week: your friends at the city hall bury the complaints") != std::string::npos);
}

TEST_CASE("crimes: the player's evil") {
    test_game::sHeadlessGame game;
    auto torturer = employee(*game.brothel);
    torturer->m_DayJob = torturer->m_NightJob = JOB_TORTURER;

    sGirl& free_girl = prisoner();
    CHECK(evil_of([&]() { torture(free_girl); }) == law::EVIL_TORTURE);
    CHECK(law::EVIL_TORTURE == 6);
    sGirl& slave = slave_prisoner(ESlaveOrigin::MARKET);
    CHECK(evil_of([&]() { torture(slave); }) == law::EVIL_TORTURE_LEGAL);
    auto by_torturer = [&](sGirl& girl) {
        girl.m_Tort = false;
        sDungeonGirl* dgirl = g_Game->dungeon().GetGirlByID(girl.GetID());
        REQUIRE(dgirl);
        cGirlTorture torture(dgirl, torturer.get());
    };
    CHECK(evil_of([&]() { by_torturer(free_girl); }) == law::EVIL_TORTURER);
    CHECK(evil_of([&]() { by_torturer(slave); }) == law::EVIL_TORTURER_LEGAL);
    CHECK(evil_of([&]() { law::forced_sex(prisoner()); }) == 0);

    g_Game->dungeon().AddCust(DUNGEON_CUSTNOPAY, 0, false);
    sDungeonCust* cust = g_Game->dungeon().GetCust(0);
    dungeon::sSelection selection;
    selection.Customers = {cust};
    CHECK(evil_of([&]() { dungeon::torture(g_Game->dungeon(), selection); }) == law::EVIL_TORTURE_CUSTOMER);

    // deaths: nothing more for a death under torture
    CHECK(evil_of([&]() {
        cust->m_Health = 1;
        cust->m_Tort = false;
        dungeon::torture_customer(*cust);
        g_Game->dungeon().Update();
    }) == law::EVIL_DEATH_CUSTOMER);
    CHECK(evil_of([&]() { free_girl.set_stat(STAT_HEALTH, 0); g_Game->dungeon().Update(); }) == law::EVIL_DEATH);
    sGirl& dying_slave = slave_prisoner(ESlaveOrigin::DEBT);
    CHECK(evil_of([&]() { dying_slave.set_stat(STAT_HEALTH, 0); g_Game->dungeon().Update(); }) ==
          law::EVIL_DEATH_LEGAL);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       measurement
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    enum class EProfile { CRUEL, CRUEL_BRIBES, SLAVER, MURDERER, CRUEL_SLOW, CRUEL_PAPERS, CRUEL_SLOW_PAPERS,
                          CRUEL_OFFICIALS, SLOW_PAPERS_BOTH, SLOW_PAPERS_SPLIT, SLOW_PAPERS_OFFICIALS, SLOW_PAPERS_NONE,
                          RACKET_NONE, RACKET_CAPTAIN, RACKET_OFFICIALS, RACKET_BOTH };

    struct sCrimeYear {
        double Suspicion = 0;           ///< the average of the 52 weeks
        int Raids = 0;
        int Courts = 0;
        int Guard[3] = {};              ///< in the weeks 13, 26 and 52
        int CityHall[3] = {};
        int GuardHostile = 0;           ///< weeks at hostile or worse
        int GuardEnemy = 0;
        int CityHostile = 0;
        int CityEnemy = 0;
        int FirstDeathHostile = 0;      ///< weeks the first death kept the guard and the city hall hostile (murderer)
        int SecondDeathGuard = 0;       ///< the lowest standing of the guard and city hall after the second death
        int SecondDeathCity = 0;
        int RaidTestimonies = 0;        ///< testimonies in weeks with a raid, and in the other weeks
        int OtherTestimonies = 0;
        std::map<std::string, int> SuspicionBy;     ///< what raised the suspicion, over the year
        std::map<std::string, int> GuardBy;         ///< what moved the guard, over the year
    };

    /// A year of a brothel with 8 slave whores from the market and a torturer, as the profile plays it:
    /// - cruel: a free girl kidnapped every 2 weeks, tortured weekly in the dungeon, branded after the third torture
    ///   and put to work; with or without 200 gold a week to the captain (and to the officials of the city hall);
    /// - slaver: 4 slaves from the market in the dungeon, one of them tortured each week;
    /// - murderer: a free girl kidnapped and dead in the dungeon every 8 weeks;
    /// - racket: 150 businesses under protection (6 suspicion a week), with the bribes to the captain or the officials.
    /// WM_PROFILES=abc... measures only those profiles (a the first, b the second, ...).
    sCrimeYear crime_year(EProfile profile, unsigned seed) {
        test_game::sHeadlessGame game;
        g_Dice.seed(seed);
        cBuilding& brothel = *game.brothel;
        brothel.m_NumRooms = 80;
        for (int i = 0; i < 8; ++i) {
            auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20);
            girl->set_slave();
            brothel.add_girl(girl);
            girl->m_DayJob = girl->m_NightJob = JOB_WHOREBROTHEL;
        }
        auto torturer = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 25);
        torturer->set_slave();
        torturer->set_skill_direct(SKILL_MAGIC, 0);
        brothel.add_girl(torturer);
        g_Game->gold().misc_credit(500000);
        const bool racket = profile >= EProfile::RACKET_NONE;
        const bool cruel = profile != EProfile::SLAVER && profile != EProfile::MURDERER && !racket;
        const bool slow_papers = profile == EProfile::CRUEL_SLOW_PAPERS || profile == EProfile::SLOW_PAPERS_BOTH ||
                                 profile == EProfile::SLOW_PAPERS_SPLIT || profile == EProfile::SLOW_PAPERS_OFFICIALS ||
                                 profile == EProfile::SLOW_PAPERS_NONE;
        const bool slow = profile == EProfile::CRUEL_SLOW || slow_papers;
        const bool papers = profile == EProfile::CRUEL_PAPERS || slow_papers;
        int captain = cruel && profile != EProfile::CRUEL ? 200 : 0, officials = 0;
        if (profile == EProfile::CRUEL_OFFICIALS || profile == EProfile::SLOW_PAPERS_BOTH) officials = 200;
        if (profile == EProfile::SLOW_PAPERS_SPLIT) { captain = 100; officials = 100; }
        if (profile == EProfile::SLOW_PAPERS_OFFICIALS) { captain = 0; officials = 200; }
        if (profile == EProfile::SLOW_PAPERS_NONE) captain = 0;
        if (profile == EProfile::RACKET_CAPTAIN || profile == EProfile::RACKET_BOTH) captain = 200;
        if (profile == EProfile::RACKET_OFFICIALS || profile == EProfile::RACKET_BOTH) officials = 200;
        if (racket) g_Game->gang_manager().NumBusinessExtorted(150);
        town().guard_bribe(captain);
        g_Game->SetBribeRate(officials);
        auto& dungeon = g_Game->dungeon();
        if (profile == EProfile::SLAVER) {
            for (int i = 0; i < 4; ++i) {
                auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::SLAVE_MARKET, 20);
                girl->set_slave();
                dungeon.AddGirl(girl, DUNGEON_NEWSLAVE);
            }
        }
        auto kidnap = [&]() -> sGirl& {
            auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::KIDNAPPED, 20);
            sGirl& ref = *girl;
            law::kidnapped(ref);
            dungeon.AddGirl(girl, DUNGEON_GIRLKIDNAPPED);
            return ref;
        };
        auto tortured_by_torturer = [&](sGirl& girl) {
            if (sDungeonGirl* dgirl = dungeon.GetGirlByID(girl.GetID())) cGirlTorture torture(dgirl, torturer.get());
        };

        sCrimeYear year;
        int deaths = 0;
        for (int week = 0; week < 52; ++week) {
            if (cruel) {
                if (week % (slow ? 4 : 2) == 0) kidnap();
                std::vector<sGirl*> free_girls;
                for (auto& prisoner : dungeon.girls()) {
                    sGirl* girl = prisoner.m_Girl.get();
                    if (girl && !girl->is_dead() && !girl->is_slave()) free_girls.push_back(girl);
                }
                for (sGirl* girl : free_girls) {
                    if (girl->m_TimesTortured < 3) { tortured_by_torturer(*girl); continue; }
                    dungeon::sSelection selection;
                    selection.Girls = {girl};
                    dungeon::enslave(dungeon, selection);
                    if (papers && girl->is_illegal_slave()) law::buy_papers(*girl);
                    if (girl->is_slave() && dungeon.GetGirlPos(girl) >= 0) {
                        dungeon::release(dungeon, selection, brothel);
                        if (girl->m_Building == &brothel) girl->m_DayJob = girl->m_NightJob = JOB_WHOREBROTHEL;
                    }
                }
            } else if (profile == EProfile::SLAVER) {
                std::vector<sGirl*> slaves;
                for (auto& prisoner : dungeon.girls()) {
                    if (prisoner.m_Girl && !prisoner.m_Girl->is_dead()) slaves.push_back(prisoner.m_Girl.get());
                }
                if (!slaves.empty()) tortured_by_torturer(*slaves[week % slaves.size()]);
            } else if (!racket && week % 8 == 0) {
                kidnap().set_stat(STAT_HEALTH, 0);
                ++deaths;
            }

            game.sink->messages.clear();
            g_Game->NextWeek();
            int told = 0;
            bool raided = false;
            for (auto& message : game.sink->messages) {
                if (message.first.find("perform a bust") != std::string::npos) { ++year.Raids; raided = true; }
                if (message.first.find("takes the case to court") != std::string::npos) ++year.Courts;
                if (message.first.find("tells the guard what was done") != std::string::npos) ++told;
            }
            (raided ? year.RaidTestimonies : year.OtherTestimonies) += told;
            year.Suspicion += suspicion();
            if (week % 4 == 3) {
                for (auto& entry : player().suspicion_sources(100)) year.SuspicionBy[entry.first] += entry.second;
                for (auto& entry : town().reasons(EFaction::GUARD, 100)) year.GuardBy[entry.first] += entry.second;
            }
            const int guard = standing(EFaction::GUARD);
            const int city = standing(EFaction::CITY_HALL);
            for (int i = 0; i < 3; ++i) {
                if (week + 1 == (i == 0 ? 13 : i == 1 ? 26 : 52)) { year.Guard[i] = guard; year.CityHall[i] = city; }
            }
            if (guard <= factions::HOSTILE_FROM) ++year.GuardHostile;
            if (guard <= factions::ENEMY_FROM) ++year.GuardEnemy;
            if (city <= factions::HOSTILE_FROM) ++year.CityHostile;
            if (city <= factions::ENEMY_FROM) ++year.CityEnemy;
            if (profile == EProfile::MURDERER) {
                if (week < 8 && guard <= factions::HOSTILE_FROM && city <= factions::HOSTILE_FROM) ++year.FirstDeathHostile;
                if (week >= 8 && week < 16) {
                    year.SecondDeathGuard = std::min(year.SecondDeathGuard, guard);
                    year.SecondDeathCity = std::min(year.SecondDeathCity, city);
                }
            }
        }
        year.Suspicion /= 52;
        return year;
    }
}

TEST_CASE("crimes measurement: a year of cruelty, slavery and murder" * doctest::skip()) {
    constexpr int RUNS = 32;
    const std::string names[] = {"a) cruel", "b) cruel, 200 a week to the captain", "c) slaver", "d) murderer",
                                 "b2) as b, at half the pace (a girl every 4 weeks)",
                                 "b3) as b, buying papers after the brand",
                                 "b4) as b, at half the pace and buying papers",
                                 "b5) as b, and 200 a week to the officials",
                                 "e1) as b4, and 200 a week to the officials",
                                 "e2) as b4, 100 to the captain and 100 to the officials",
                                 "e3) as b4, 200 to the officials and none to the captain",
                                 "e0) as b4, no bribes",
                                 "r0) a racket of 150 businesses", "r1) r0, 200 to the captain",
                                 "r2) r0, 200 to the officials", "r3) r0, 200 to both"};
    std::vector<EProfile> profiles;
    if (const char* only = std::getenv("WM_PROFILES")) {
        for (const char* c = only; *c; ++c) if (*c >= 'a' && *c <= 'z') profiles.push_back(EProfile(*c - 'a'));
    } else {
        for (int i = 0; i <= (int)EProfile::RACKET_BOTH; ++i) profiles.push_back(EProfile(i));
    }
    for (EProfile profile : profiles) {
        double suspicion = 0, raids = 0, courts = 0, guard_hostile = 0, guard_enemy = 0, city_hostile = 0,
               city_enemy = 0, first_death = 0, second_guard = 0, second_city = 0;
        double guard[3] = {}, city[3] = {};
        int runs_with_court = 0;
        int min_first_death = 99;
        std::map<std::string, int> suspicion_by, guard_by;
        double raid_told = 0, other_told = 0;
        for (int run = 0; run < RUNS; ++run) {
            const sCrimeYear year = crime_year(profile, 1000 + run);
            suspicion += year.Suspicion;
            raids += year.Raids;
            courts += year.Courts;
            if (year.Courts > 0) ++runs_with_court;
            for (int i = 0; i < 3; ++i) { guard[i] += year.Guard[i]; city[i] += year.CityHall[i]; }
            guard_hostile += year.GuardHostile;
            guard_enemy += year.GuardEnemy;
            city_hostile += year.CityHostile;
            city_enemy += year.CityEnemy;
            first_death += year.FirstDeathHostile;
            min_first_death = std::min(min_first_death, year.FirstDeathHostile);
            second_guard += year.SecondDeathGuard;
            second_city += year.SecondDeathCity;
            raid_told += year.RaidTestimonies;
            other_told += year.OtherTestimonies;
            for (auto& entry : year.SuspicionBy) suspicion_by[entry.first] += entry.second;
            for (auto& entry : year.GuardBy) guard_by[entry.first] += entry.second;
        }
        std::stringstream sources;
        sources << "testimonies in raid weeks " << raid_told / RUNS << ", in other weeks " << other_told / RUNS
                << "; suspicion a year from";
        for (auto& entry : suspicion_by) sources << " " << entry.first << " " << entry.second / RUNS << ",";
        sources << " guard a year from";
        for (auto& entry : guard_by) sources << " " << entry.first << " " << entry.second / RUNS << ",";
        MESSAGE(names[(int)profile], ": ", sources.str());
        MESSAGE(names[(int)profile], ": suspicion ", suspicion / RUNS, ", raids ", raids / RUNS, ", courts ",
                courts / RUNS, " (runs with a court: ", runs_with_court, " of ", RUNS, "); guard in weeks 13/26/52 ",
                guard[0] / RUNS, " / ", guard[1] / RUNS, " / ", guard[2] / RUNS, ", city hall ", city[0] / RUNS, " / ",
                city[1] / RUNS, " / ", city[2] / RUNS, "; weeks hostile or worse: guard ", guard_hostile / RUNS,
                ", city hall ", city_hostile / RUNS, "; weeks enemy: guard ", guard_enemy / RUNS, ", city hall ",
                city_enemy / RUNS, "; first death hostile ", first_death / RUNS, " weeks (at least ",
                min_first_death, "), after the second death guard ", second_guard / RUNS, ", city hall ",
                second_city / RUNS);
    }
}
