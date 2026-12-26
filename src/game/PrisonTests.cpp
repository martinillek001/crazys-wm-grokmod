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

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "DungeonActions.h"
#include "Factions.h"
#include "Fear.h"
#include "Prison.h"
#include "SaveFormat.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGirls.h"
#include "cGold.h"
#include "cInventory.h"
#include "cRng.h"
#include "cTariff.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"

extern cRng g_Dice;

using namespace prison;

namespace {
    void set_gold(long amount) {
        g_Game->gold().misc_credit(amount - g_Game->gold().ival());
    }

    /// The guard's standing exactly at `points`.
    void set_guard(int points) {
        auto& f = g_Game->factions();
        f.change(factions::EFaction::GUARD, points - f.standing(factions::EFaction::GUARD), "test");
    }

    /// A prisoner from the town, with three weeks left.
    sGirl& plain_prisoner(EOffence offence = EOffence::THEFT) {
        sGirl* girl = nullptr;
        while (!girl) girl = add_from_town(offence);
        g_Game->prison().record(*girl).WeeksLeft = 3;
        return *girl;
    }

    std::shared_ptr<sGirl> player_girl(bool slave = false) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Ada", "", "Vane");
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_HAPPINESS, 100);
        if (slave) girl->set_slave();
        return girl;
    }

    int number_in(cBuilding& building) { return building.num_girls(); }

    bool in_market(const sGirl* girl) { return g_Game->GetSlaveMarket().get_index(girl) >= 0; }

    /// Lets the time of this prisoner run out, without new prisoners in the way.
    void serve_all(const sGirl& girl) {
        g_Game->prison().record(girl).WeeksLeft = 1;
        g_Game->prison().week_end();
    }
}

TEST_CASE("prison: a slave who has an owner can neither be bought nor offered anything") {
    test_game::sHeadlessGame game;
    set_gold(1000000);
    sGirl& girl = plain_prisoner(EOffence::HELD_SLAVE);
    CHECK(girl.is_slave());
    CHECK_FALSE(g_Game->prison().record(girl).Owner.empty());
    CHECK_FALSE(for_sale(girl));
    CHECK_FALSE(can_be_offered(girl));
    CHECK_FALSE(buy_slave(girl, *game.brothel));
    CHECK_FALSE(make_offer(girl, *game.brothel));
    CHECK_FALSE(buy_release(girl, *game.brothel));
    CHECK(why_not_buy(girl).find("belongs to") != std::string::npos);
    CHECK(g_Game->GetPrison().num() == 1);
    CHECK(g_Game->gold().ival() == 1000000);
    CHECK(g_Game->player().suspicion() == 0);
}

TEST_CASE("prison: every part of the chance moves it the right way, within 5 and 90") {
    test_game::sHeadlessGame game;
    auto& f = g_Game->factions();
    f.change(factions::EFaction::CHURCH, -f.standing(factions::EFaction::CHURCH), "test");
    g_Game->player().disposition(-g_Game->player().disposition());
    // a girl without traits, which would change her stats
    auto prisoner = player_girl();
    prisoner->set_stat(STAT_SPIRIT, 50);
    prisoner->set_stat(STAT_DIGNITY, 0);
    prisoner->set_stat(STAT_LIBIDO, 30);
    g_Game->GetPrison().AddGirl(prisoner);
    sGirl& girl = *prisoner;
    sRecord& record = g_Game->prison().record(girl);
    record.WeeksLeft = 3;
    auto chance = [&]() { return offer_chance(girl).Percent; };
    REQUIRE(chance() == START);

    record.Offence = EOffence::PROSTITUTION; CHECK(chance() == START + 20);
    record.Offence = EOffence::DEBT;         CHECK(chance() == START + 15);
    record.Offence = EOffence::BRAWL;        CHECK(chance() == START - 5);
    record.Offence = EOffence::THEFT;

    // the fear in her district, not elsewhere
    for (auto district : districts::ALL) if (district != record.Home) g_Game->fear().add(district, 100);
    CHECK(chance() == START);
    g_Game->fear().add(record.Home, 100);
    CHECK(chance() == START - 25);
    CHECK(offer_chance(girl).Reasons.front().first.find("fear") != std::string::npos);
    CHECK(offer_chance(girl).text().find("-25") != std::string::npos);
    g_Game->fear().reset();

    f.change(factions::EFaction::CHURCH, 80, "test");   CHECK(chance() == START + 10);
    f.change(factions::EFaction::CHURCH, -160, "test"); CHECK(chance() == START - 10);
    f.change(factions::EFaction::CHURCH, 80, "test");
    // his disposition moves less the further it is from 0, so it is read back
    for (int change : {80, -200}) {
        const int now = g_Game->player().disposition(change);
        CHECK(std::abs(now) >= 20);
        CHECK(chance() == START + (int)std::lround(now / 10.0));
    }
    while (const int now = g_Game->player().disposition()) g_Game->player().disposition(now > 0 ? -1 : 1);
    REQUIRE(chance() == START);

    game.brothel->set_brothel_class(establishment::EClass::SALON);    CHECK(chance() == START + 10);
    game.brothel->set_brothel_class(establishment::EClass::DIVE);

    auto worker = player_girl();
    game.brothel->add_girl(worker);
    worker->set_stat(STAT_HAPPINESS, 90); CHECK(chance() == START + 10);
    worker->set_stat(STAT_HAPPINESS, 30); CHECK(chance() == START - 10);
    worker->set_stat(STAT_HAPPINESS, 60);

    girl.set_stat(STAT_SPIRIT, 90);  CHECK(chance() == START - 10); girl.set_stat(STAT_SPIRIT, 50);
    girl.set_stat(STAT_DIGNITY, 50); CHECK(chance() == START - 10); girl.set_stat(STAT_DIGNITY, 0);
    girl.set_stat(STAT_LIBIDO, 80);  CHECK(chance() == START + 10); girl.set_stat(STAT_LIBIDO, 30);
    record.WeeksLeft = 8; CHECK(chance() == START + 15); record.WeeksLeft = 3;
    record.Refusals = 2;  CHECK(chance() == START - 20);

    record.Refusals = 20; CHECK(chance() == MIN_CHANCE); record.Refusals = 0;
    record.WeeksLeft = 100; CHECK(chance() == MAX_CHANCE);
}

TEST_CASE("prison: she agrees, or refuses and wants to hear nothing for two weeks") {
    test_game::sHeadlessGame game;
    int agreed = 0, refused = 0;
    for (int i = 0; i < 200 && (agreed == 0 || refused == 0); ++i) {
        set_gold(10000);
        sGirl& girl = plain_prisoner(EOffence::DEBT);
        const int before = offer_chance(girl).Percent;
        const int girls = number_in(*game.brothel);
        if (make_offer(girl, *game.brothel)) {
            ++agreed;
            CHECK(g_Game->gold().ival() == 10000 - 300);
            CHECK(girl.m_PrisonDebt == 450);
            CHECK(in_debt(girl));
            CHECK(girl.m_Building == game.brothel);
            CHECK_FALSE(girl.is_slave());
            CHECK(number_in(*game.brothel) == girls + 1);
            g_Game->girl_pool().GiveGirl(game.brothel->remove_girl(&girl));
        } else {
            ++refused;
            CHECK(g_Game->gold().ival() == 10000);
            CHECK(offer_chance(girl).Percent == before - REFUSAL_PENALTY);
            CHECK_FALSE(why_not_offer(girl, *game.brothel).empty());
            CHECK_FALSE(make_offer(girl, *game.brothel));
            sRecord& record = g_Game->prison().record(girl);
            CHECK(record.Refusals == 1);
            record.LastRefusal -= 1;    // a week later
            CHECK_FALSE(why_not_offer(girl, *game.brothel).empty());
            record.LastRefusal -= 1;    // and another
            CHECK(why_not_offer(girl, *game.brothel).empty());
            g_Game->GetPrison().TakeGirl(&girl);
        }
    }
    CHECK(agreed > 0);
    CHECK(refused > 0);
    CHECK(g_Game->player().suspicion() == 0);

    // without the gold or a room there is no offer
    sGirl& girl = plain_prisoner(EOffence::DEBT);
    set_gold(299);
    CHECK(why_not_offer(girl, *game.brothel).find("300 gold") != std::string::npos);
    set_gold(300);
    CHECK(why_not_offer(girl, *game.brothel).empty());
    game.brothel->m_NumRooms = number_in(*game.brothel);
    CHECK(why_not_offer(girl, *game.brothel).find("room") != std::string::npos);
}

TEST_CASE("prison: she works off her fine and stays only if she is happy") {
    for (int happiness : {60, 59}) {
        CAPTURE(happiness);
        test_game::sHeadlessGame game;
        auto girl = player_girl();
        game.brothel->add_girl(girl);
        girl->m_PrisonDebt = 450;
        CHECK(work_off(*girl, 400) == 400);
        settle_debts();
        CHECK(in_debt(*girl));
        CHECK(number_in(*game.brothel) == 1);
        CHECK(work_off(*girl, 400) == 50);
        CHECK_FALSE(in_debt(*girl));
        CHECK(work_off(*girl, 400) == 0);
        girl->set_stat(STAT_HAPPINESS, happiness);
        settle_debts();
        CHECK(number_in(*game.brothel) == (happiness >= 60 ? 1 : 0));
        CHECK(girl->m_PrisonDebt == 0);
    }
}

TEST_CASE("prison: a slave bought there and sold at once never earns anything") {
    test_game::sHeadlessGame game;
    for (int i = 0; i < 1000; ++i) {
        set_gold(1000000);
        sGirl& girl = plain_prisoner(i % 2 ? EOffence::RUNAWAY : EOffence::CONDEMNED);
        girl.set_stat(STAT_OBEDIENCE, g_Dice % 101);
        REQUIRE(for_sale(girl));
        const int market = g_Game->tariff().slave_buy_price(girl);
        const int worth = g_Game->tariff().slave_sell_price(girl);
        const int cost = price(girl);
        CHECK(cost <= market * BUY_PERCENT / 100);
        REQUIRE(buy_slave(girl, *game.brothel));
        CHECK(g_Game->gold().ival() == 1000000 - cost);
        CHECK_FALSE(girl.is_illegal_slave());
        const int resale = g_Game->tariff().slave_sell_price(girl);
        CHECK(resale <= worth);
        CHECK(std::abs(resale - worth * RESALE_PERCENT / 100) <= 2);
        CHECK(resale <= cost);
        g_Game->girl_pool().GiveGirl(game.brothel->remove_girl(&girl));
    }
    CHECK(g_Game->player().suspicion() == 0);
}

TEST_CASE("prison: when the time is over, everyone goes where she belongs") {
    test_game::sHeadlessGame game;
    SUBCASE("a runaway without an owner and a condemned slave go to the slave market") {
        for (auto offence : {EOffence::RUNAWAY, EOffence::CONDEMNED}) {
            sGirl& girl = plain_prisoner(offence);
            serve_all(girl);
            CHECK(in_market(&girl));
        }
    }
    SUBCASE("a free woman and a slave with an owner go home") {
        for (auto offence : {EOffence::DEBT, EOffence::HELD_SLAVE}) {
            auto kept = g_Game->GetPrison().get_ref_counted(&plain_prisoner(offence));
            serve_all(*kept);
            CHECK(g_Game->GetPrison().get_index(kept.get()) < 0);
            CHECK_FALSE(in_market(kept.get()));
        }
    }
    SUBCASE("a girl of the player comes back to her building") {
        auto girl = player_girl();
        lock_up(girl, EOffence::DRUGS, game.brothel->lot());
        CHECK(g_Game->prison().record(*girl).WeeksLeft == PLAYER_WEEKS);
        for (int week = 1; week < PLAYER_WEEKS; ++week) {
            g_Game->prison().week_end();
            CHECK(girl->m_Building == nullptr);
        }
        g_Game->prison().week_end();
        CHECK(girl->m_Building != nullptr);
        CHECK(game.sink->has_message_containing("has served her time"));
    }
    SUBCASE("or to the dungeon, if every building is full") {
        for (auto& building : g_Game->buildings().buildings()) building->m_NumRooms = 0;
        auto girl = player_girl(true);
        lock_up(girl, EOffence::COURT, game.brothel->lot());
        CHECK(g_Game->prison().record(*girl).WeeksLeft == COURT_WEEKS);
        serve_all(*girl);
        CHECK(girl->m_Building == nullptr);
        CHECK(g_Game->dungeon().GetGirlPos(girl.get()) >= 0);
    }
    SUBCASE("a slave without papers whom the court set free does not come back") {
        auto girl = player_girl();
        lock_up_by_court(girl, true, game.brothel->lot());
        CHECK_FALSE(g_Game->prison().record(*girl).players());
        CHECK(can_be_offered(*girl));
        serve_all(*girl);
        CHECK(girl->m_Building == nullptr);
        CHECK(g_Game->dungeon().GetGirlPos(girl.get()) < 0);
    }
}

TEST_CASE("prison: the town never puts more than twelve girls there, and everyone it brings has a record") {
    test_game::sHeadlessGame game;
    std::set<EOffence> seen;
    std::size_t most = 0;
    for (int week = 0; week < 300; ++week) {
        g_Game->prison().week_end();
        most = std::max(most, g_Game->GetPrison().num());
        CHECK(g_Game->prison().records() == g_Game->GetPrison().num());
        g_Game->GetPrison().apply([&](sGirl& girl) {
            CHECK(girl.age() >= 18);
            const auto& record = g_Game->prison().record(girl);
            seen.insert(record.Offence);
            CHECK(record.WeeksLeft > 0);
            CHECK(girl.is_slave() == (data(record.Offence).Fine == 0));
        });
    }
    CHECK(most > 4);
    CHECK((int)most <= CELLS);
    CHECK(seen.size() == 7);
    // the player's girls always find room
    while ((int)g_Game->GetPrison().num() < CELLS) plain_prisoner();
    lock_up(player_girl(), EOffence::DRUGS, "");
    CHECK((int)g_Game->GetPrison().num() == CELLS + 1);
    CHECK(game.sink->has_message_containing("cracking down"));
}

TEST_CASE("prison: the men of a gang come back, or leave if their gang is gone or full") {
    test_game::sHeadlessGame game;
    auto& gangs = g_Game->gang_manager();
    gangs.AddNewGang(false);
    gangs.HireGang(0);
    sGang& gang = *gangs.GetPlayerGangs().back();
    gang.m_Num = 10;
    auto& men = g_Game->prison().gang_men();

    arrest_men(gang, 5);
    CHECK(gang.m_Num == 5);
    REQUIRE(men.size() == 1);
    for (int week = 0; week < GANG_WEEKS; ++week) {
        CHECK(gang.m_Num == 5);
        g_Game->prison().week_end();
    }
    CHECK(gang.m_Num == 10);
    CHECK(men.empty());

    // for bail
    arrest_men(gang, 5);
    set_gold(199);
    CHECK_FALSE(buy_bail(0));
    set_gold(200);
    CHECK(buy_bail(0));
    CHECK(gang.m_Num == 10);
    CHECK(g_Game->gold().ival() == 0);
    CHECK_FALSE(buy_bail(0));

    // full: only those who fit
    arrest_men(gang, 5);
    gang.m_Num = sGang::max_members() - 2;
    set_gold(10000);
    CHECK_FALSE(buy_bail(0));
    for (int week = 0; week < GANG_WEEKS; ++week) g_Game->prison().week_end();
    CHECK(gang.m_Num == sGang::max_members());
    CHECK(game.sink->has_message_containing("no place for 3"));

    // gone
    arrest_men(gang, 5);
    gangs.RemoveGang(&gang);
    CHECK_FALSE(buy_bail(0));
    for (int week = 0; week < GANG_WEEKS; ++week) g_Game->prison().week_end();
    CHECK(men.empty());
    CHECK(game.sink->has_message_containing("does not work for you any more"));
}

TEST_CASE("prison: a raid finds the drugs of a dull girl, takes them away and locks her up") {
    test_game::sHeadlessGame game;
    auto girl = player_girl();
    girl->set_stat(STAT_INTELLIGENCE, 0);
    game.brothel->add_girl(girl);
    for (int i = 0; i < 50; ++i) CHECK(g_Game->GetDrugPossessor() == nullptr);

    const auto* drug = g_Game->inventory_manager().GetItem("Fairy Dust");
    REQUIRE(drug);
    girl->add_item(drug, 2);
    REQUIRE(g_Game->GetDrugPossessor() == girl.get());
    std::stringstream ss;
    for (int i = 0; i < 500 && girl->m_Building; ++i) g_Game->check_druggy_girl(ss);
    CHECK(girl->m_Building == nullptr);
    CHECK_FALSE(girl->has_item(drug));
    CHECK(g_Game->GetPrison().get_index(girl.get()) >= 0);
    CHECK(g_Game->prison().record(*girl).Offence == EOffence::DRUGS);
    CHECK(g_Game->prison().record(*girl).players());
    CHECK(ss.str().find("for possession of drugs") != std::string::npos);
}

TEST_CASE("prison: the guard's standing changes the fines, not the price of a slave") {
    test_game::sHeadlessGame game;
    set_gold(100000);
    sGirl& free = plain_prisoner(EOffence::THEFT);
    sGirl& slave = plain_prisoner(EOffence::RUNAWAY);
    auto own = player_girl(true);
    lock_up(own, EOffence::DRUGS, "");
    const int worth = price(slave);
    struct { int standing, fine, release, bail; } const expected[] = {
            {0, 400, 200, 80}, {-30, 500, 250, 100}, {-80, 600, 300, 120}, {30, 340, 170, 68}, {80, 300, 150, 60}};
    for (const auto& e : expected) {
        CAPTURE(e.standing);
        set_guard(e.standing);
        CHECK(fine(free) == e.fine);
        CHECK(release_cost(*own) == e.release);
        CHECK(bail({"Rats", 2, 4}) == e.bail);
        CHECK(price(slave) == worth);
        // an enemy does not let the player near the others, only his own
        CHECK(why_not_buy(slave).empty() == (e.standing > -60));
        CHECK(why_not_offer(free, *game.brothel).empty() == (e.standing > -60));
    }
    set_guard(-80);
    CHECK(buy_release(*own, *game.brothel));
    // after a sentence of the court it is three times as much a week, for twelve weeks
    set_guard(0);
    auto sentenced = player_girl(true);
    lock_up(sentenced, EOffence::COURT, "");
    CHECK(release_cost(*sentenced) == 12 * 150);
}

TEST_CASE("prison: the guard takes criminal customers out of the dungeon, but nobody who was tortured") {
    test_game::sHeadlessGame game;
    set_gold(1000);
    auto& dungeon = g_Game->dungeon();
    for (int reason : {DUNGEON_CUSTNOPAY, DUNGEON_CUSTBEATGIRL, DUNGEON_CUSTSPY, DUNGEON_CUSTBEATGIRL, DUNGEON_RIVAL}) {
        dungeon.AddCust(reason, 0, false);
    }
    dungeon::torture_customer(*dungeon.GetCust(3));
    dungeon.GetCust(3)->m_Tort = false;     // a week later
    const int disposition = g_Game->player().disposition(), suspicion = g_Game->player().suspicion();
    dungeon::sSelection all;
    for (int i = 0; i < 5; ++i) all.Customers.push_back(dungeon.GetCust(i));
    CHECK(dungeon::hand_over(dungeon, all) == 3);
    CHECK(dungeon.GetNumCusts() == 2);
    CHECK(g_Game->gold().ival() == 1150);
    CHECK(g_Game->factions().standing(factions::EFaction::GUARD) == THANKS_MAX);
    CHECK(g_Game->player().disposition() == disposition);
    CHECK(g_Game->player().suspicion() == suspicion);
}

TEST_CASE("prison: a save keeps the records, the mood, the men, the debts and where a slave comes from") {
    test_game::sHeadlessGame game;
    sGirl& held = plain_prisoner(EOffence::HELD_SLAVE);
    sGirl& debtor = plain_prisoner(EOffence::DEBT);
    sRecord& record = g_Game->prison().record(debtor);
    record.Refusals = 2;
    record.LastRefusal = 7;
    record.Home = districts::EDistrict::HARBOUR;
    const std::string owner = g_Game->prison().record(held).Owner;
    lock_up(player_girl(true), EOffence::COURT, "golden_rose");
    g_Game->prison().mood(EMood::CRACKDOWN);
    g_Game->prison().gang_men().push_back({"Rats", 4, 2});
    auto worker = player_girl();
    worker->m_PrisonDebt = 123;
    game.brothel->add_girl(worker);
    auto slave = player_girl(true);
    slave->m_FromPrison = true;
    game.brothel->add_girl(slave);
    const auto held_id = held.GetID(), debtor_id = debtor.GetID(), worker_id = worker->GetID(), slave_id = slave->GetID();

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);
    g_Game = IGame::CreateGame();
    g_Game->set_message_sink(game.sink);
    g_Game->LoadGame(*root, [](std::string) {});

    auto& prison = g_Game->prison();
    CHECK(prison.mood() == EMood::CRACKDOWN);
    REQUIRE(prison.gang_men().size() == 1);
    CHECK(prison.gang_men()[0].Gang == "Rats");
    CHECK(prison.gang_men()[0].Men == 4);
    CHECK(prison.gang_men()[0].WeeksLeft == 2);
    REQUIRE(g_Game->GetPrison().num() == 3);
    CHECK(prison.records() == 3);
    const auto& held_again = prison.record(*g_Game->GetPrison().find_by_id(held_id));
    CHECK(held_again.Offence == EOffence::HELD_SLAVE);
    CHECK(held_again.Owner == owner);
    const auto& debtor_again = prison.record(*g_Game->GetPrison().find_by_id(debtor_id));
    CHECK(debtor_again.Refusals == 2);
    CHECK(debtor_again.LastRefusal == 7);
    CHECK(debtor_again.WeeksLeft == 3);
    CHECK(debtor_again.Home == districts::EDistrict::HARBOUR);
    const auto& own = prison.record(*g_Game->GetPrison().get_girl(2));
    CHECK(own.players());
    CHECK(own.Offence == EOffence::COURT);
    CHECK(own.WeeksLeft == COURT_WEEKS);
    CHECK(own.Lot == "golden_rose");
    CHECK(g_Game->FindGirlByID(worker_id)->m_PrisonDebt == 123);
    CHECK(g_Game->FindGirlByID(slave_id)->m_FromPrison);
}

TEST_CASE("prison: an older save gets records for its prisoners") {
    test_game::sHeadlessGame game;
    auto slave = player_girl(true);
    auto free = player_girl();
    g_Game->GetPrison().AddGirl(slave);
    g_Game->GetPrison().AddGirl(free);
    const auto slave_id = slave->GetID(), free_id = free->GetID();
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);
    // as version 12 wrote it
    root->DeleteChild(root->FirstChildElement("Prison"));
    root->SetAttribute("SaveFormat", 12);
    const auto report = save_format::upgrade(*root);
    CHECK(root->IntAttribute("SaveFormat") == save_format::CURRENT);
    REQUIRE(report.Notes.size() == 1);
    CHECK(report.Notes[0].find("Ada") != std::string::npos);

    g_Game = IGame::CreateGame();
    g_Game->set_message_sink(game.sink);
    g_Game->LoadGame(*root, [](std::string) {});
    CHECK(g_Game->prison().records() == 2);
    const auto& a = g_Game->prison().record(*g_Game->GetPrison().find_by_id(slave_id));
    CHECK(a.players());
    CHECK(a.WeeksLeft == 4);
    const auto& b = g_Game->prison().record(*g_Game->GetPrison().find_by_id(free_id));
    CHECK_FALSE(b.players());
    CHECK(b.Offence == EOffence::THEFT);
    CHECK(b.WeeksLeft == 4);
}
