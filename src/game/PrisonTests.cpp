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
#include "Heist.h"
#include "Produce.h"
#include "sStorage.h"
#include "Poaching.h"
#include "Prison.h"
#include "RivalDiplomacy.h"
#include "RivalGirls.h"
#include "SaveFormat.h"
#include "cGangManager.hpp"
#include "cGangs.h"
#include "cGirls.h"
#include "cGold.h"
#include "cInventory.h"
#include "cRival.h"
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

    /// The end of the week, without the brawlers it may bring.
    void quiet_week() {
        g_Game->prison().week_end();
        auto& men = g_Game->prison().gang_men();
        men.erase(std::remove_if(men.begin(), men.end(), [](const sGangMen& m) { return m.Town; }), men.end());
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
    CHECK((int)most <= CELLS + 1);          // the one at auction has a cell of her own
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
        quiet_week();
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
    for (int week = 0; week < GANG_WEEKS; ++week) quiet_week();
    CHECK(gang.m_Num == sGang::max_members());
    CHECK(game.sink->has_message_containing("no place for 3"));

    // gone
    arrest_men(gang, 5);
    gangs.RemoveGang(&gang);
    CHECK_FALSE(buy_bail(0));
    for (int week = 0; week < GANG_WEEKS; ++week) quiet_week();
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

TEST_CASE("prison: a raid finds an addict too, though she has no drugs left, and one raid in four looks") {
    test_game::sHeadlessGame game;
    g_Dice.seed(6);
    auto girl = player_girl();
    girl->set_stat(STAT_INTELLIGENCE, 0);
    game.brothel->add_girl(girl);
    CHECK(g_Game->GetDrugPossessor() == nullptr);
    girl->gain_trait("Fairy Dust Addict");
    CHECK(g_Game->GetDrugPossessor() == girl.get());
    int arrests = 0;
    constexpr int RAIDS = 1000;
    for (int i = 0; i < RAIDS; ++i) {
        std::stringstream ss;
        g_Game->check_druggy_girl(ss);
        if (girl->m_Building) continue;
        ++arrests;
        g_Game->prison().forget(*girl);
        game.brothel->add_girl(g_Game->GetPrison().TakeGirl(girl.get()));
    }
    CHECK(arrests > RAIDS * (DRUG_SEARCH - 6) / 100);
    CHECK(arrests < RAIDS * (DRUG_SEARCH + 6) / 100);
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

// ---- the rivals' people and the rigged trials ---------------------------------------------------------------------------

namespace {
    /// The only rival in town, without gangs, with so many girls.
    cRival& lone_rival(diplomacy::ECharacter character = diplomacy::ECharacter::PREDATORY, int girls = 6) {
        auto& rivals = g_Game->rivals();
        while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
        cRival& rival = rivals.CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 50000, 0, girls, 0);
        rival.m_Character = character;
        return rival;
    }

    /// One of its girls, slave or free, in prison with three weeks left.
    sGirl& jailed(cRival& rival, bool slave) {
        auto girl = rival_girls::new_girl(rival.m_Class, slave);
        REQUIRE(girl);
        sGirl& ref = *girl;
        g_Game->rivals().give_girl(rival, std::move(girl));
        arrest_rival_girl(rival, ref);
        const int weeks = g_Game->prison().record(ref).WeeksLeft;
        CHECK(weeks >= RIVAL_MIN_WEEKS);
        CHECK(weeks <= RIVAL_MAX_WEEKS);
        g_Game->prison().record(ref).WeeksLeft = 3;
        return ref;
    }

    void set_standing(factions::EFaction faction, int points) {
        auto& f = g_Game->factions();
        f.change(faction, points - f.standing(faction), "test");
    }

    bool in_prison(const sGirl* girl) { return g_Game->GetPrison().get_index(girl) >= 0; }
}

TEST_CASE("prison: a rival's girl goes back to it, and its slave is not for sale") {
    test_game::sHeadlessGame game;
    cRival& rival = lone_rival();
    for (bool slave : {true, false}) {
        CAPTURE(slave);
        const int before = rival.num_girls();       // the guard may have taken another one last week
        sGirl& girl = jailed(rival, slave);
        const auto id = girl.GetID();
        CHECK(rival.num_girls() == before);
        CHECK(in_prison(&girl));
        CHECK(rival_of(girl) == &rival);
        CHECK_FALSE(for_sale(girl));
        CHECK(can_be_offered(girl) == !slave);
        CHECK(why_not_buy(girl).empty() == false);
        g_Game->prison().record(girl).WeeksLeft = 1;
        g_Game->prison().week_end();
        CHECK(rival.m_Girls.find_by_id(id) != nullptr);
        rival.m_Girls.TakeGirl(rival.m_Girls.find_by_id(id));
    }
}

TEST_CASE("prison: when a rival is gone, its people in prison belong to nobody") {
    test_game::sHeadlessGame game;
    cRival& rival = lone_rival();
    sGirl& slave = jailed(rival, true);
    sGirl& free = jailed(rival, false);
    rival.m_NumGangs = 5;
    arrest_rival_gang(rival);
    g_Game->rivals().RemoveRival(&rival);
    CHECK(g_Game->prison().gang_men().empty());
    CHECK(for_sale(slave));
    CHECK(rival_of(free) == nullptr);
    CHECK(can_be_offered(free));
    CHECK(offer_chance(free).Percent >= MIN_CHANCE);
}

TEST_CASE("prison: a rival's gang comes back after four weeks, and the player cannot bail it out") {
    test_game::sHeadlessGame game;
    g_Dice.seed(4);                         // the guard takes another gang in one week of fifty
    cRival& rival = lone_rival();
    rival.m_NumGangs = 5;
    arrest_rival_gang(rival);
    CHECK(rival.m_NumGangs == 4);
    auto& men = g_Game->prison().gang_men();
    REQUIRE(men.size() == 1);
    CHECK_FALSE(why_not_bail(men[0]).empty());
    CHECK_FALSE(buy_bail(0));
    // no other arrest in between
    rival.m_NumGangs = 3;
    for (int week = 0; week < GANG_WEEKS; ++week) {
        CHECK(rival.m_NumGangs == 3);
        quiet_week();
    }
    CHECK(rival.m_NumGangs == 4);
    CHECK(men.empty());

    // it has hired others in the meantime: there is no place for more than it can have
    arrest_rival_gang(rival);
    rival.m_NumGangs = cRival::MAX_GANGS;
    men[0].WeeksLeft = 1;
    quiet_week();
    CHECK(rival.m_NumGangs <= cRival::MAX_GANGS);
}

TEST_CASE("prison: the guard arrests the people of a rival that fights far more often") {
    test_game::sHeadlessGame game;
    g_Dice.seed(11);
    cRival& rival = lone_rival(diplomacy::ECharacter::PREDATORY, 10);
    rival.m_Stance = diplomacy::EStance::EXPANSION;
    CHECK(arrest_chance(rival) == RIVAL_ARREST);
    rival.m_Stance = diplomacy::EStance::RETREAT;
    CHECK(arrest_chance(rival) == RIVAL_ARREST);
    rival.m_Stance = diplomacy::EStance::REVENGE;
    CHECK(arrest_chance(rival) == RIVAL_ARREST_FIGHTING);
    rival.m_Stance = diplomacy::EStance::EXPANSION;
    rival.m_Relation = ERivalRelation::WAR;
    CHECK(arrest_chance(rival) == RIVAL_ARREST_FIGHTING);

    // counted: the weeks in which one more of its girls sits there
    auto arrests = [&](ERivalRelation relation) {
        rival.m_Relation = relation;
        int found = 0;
        for (int week = 0; week < 400; ++week) {
            while (g_Game->GetPrison().num() > 0) g_Game->GetPrison().TakeGirl(0);
            g_Game->prison().reset();
            while (rival.num_girls() < 6) {
                auto girl = rival_girls::new_girl(rival.m_Class, false);
                g_Game->rivals().give_girl(rival, std::move(girl));
            }
            g_Game->prison().week_end();
            g_Game->GetPrison().apply([&](sGirl& girl) { found += rival_of(girl) != nullptr; });
        }
        return found;
    };
    const int calm = arrests(ERivalRelation::NEUTRAL), war = arrests(ERivalRelation::WAR);
    CHECK(calm >= 1);
    CHECK(calm <= 20);
    CHECK(war >= 22);
    CHECK(war <= 62);

    // a small house loses nobody (in trouble, it buys nobody either)
    rival.m_InTrouble = true;
    while (rival.num_girls() > RIVAL_KEEPS_GIRLS) rival.m_Girls.TakeGirl(0);
    for (int week = 0; week < 100; ++week) g_Game->prison().week_end();
    CHECK(rival.num_girls() == RIVAL_KEEPS_GIRLS);

    // and the girl the player courts stays where she is
    g_Game->rivals().give_girl(rival, rival_girls::new_girl(rival.m_Class, false));
    const auto courted = rival.m_Girls.get_girl(RIVAL_KEEPS_GIRLS)->GetID();
    rival.m_CourtGirl = courted;
    for (int week = 0; week < 200; ++week) g_Game->prison().week_end();
    CHECK(rival.m_Girls.find_by_id(courted) != nullptr);
}

TEST_CASE("prison: a cautious rival mostly pays for its girl, a predatory one lets her sit") {
    test_game::sHeadlessGame game;
    for (auto character : {diplomacy::ECharacter::CAUTIOUS, diplomacy::ECharacter::PREDATORY}) {
        const bool cautious = character == diplomacy::ECharacter::CAUTIOUS;
        cRival& rival = lone_rival(character, 0);
        int early = 0;
        for (int i = 0; i < 40; ++i) {
            rival.m_Gold = 50000;
            sGirl& girl = jailed(rival, true);
            const auto id = girl.GetID();
            g_Game->prison().week_end();
            g_Game->prison().week_end();
            if (rival.m_Girls.find_by_id(id)) {
                ++early;
                CHECK(rival.m_Gold <= 50000 - SEND_BACK_COST);     // it may buy a slave there too
            }
            while (g_Game->GetPrison().num() > 0) g_Game->GetPrison().TakeGirl(0);
            while (rival.num_girls() > 0) rival.m_Girls.TakeGirl(0);
        }
        if (cautious) CHECK(early > 20);
        else CHECK(early == 0);
        // one without the gold pays nothing
        rival.m_Gold = 0;
        sGirl& girl = jailed(rival, true);
        g_Game->prison().week_end();
        CHECK(in_prison(&girl));
        CHECK(rival.m_Gold == 0);
        g_Game->GetPrison().TakeGirl(&girl);
    }
}

TEST_CASE("prison: sending a rival's girl back makes it friendlier") {
    test_game::sHeadlessGame game;
    set_gold(10000);
    cRival& rival = lone_rival();
    sGirl& girl = jailed(rival, true);
    const auto id = girl.GetID();
    set_guard(-70);
    CHECK_FALSE(send_back(girl));
    set_guard(0);
    CHECK(send_back_cost() == SEND_BACK_COST);
    set_gold(10);
    CHECK_FALSE(send_back(girl));
    set_gold(10000);
    CHECK(send_back(girl));
    CHECK(g_Game->gold().ival() == 10000 - SEND_BACK_COST);
    CHECK(rival.m_Attitude.points() == SEND_BACK_THANKS);
    CHECK(rival.m_Girls.find_by_id(id) != nullptr);
    CHECK_FALSE(in_prison(&girl));
    // nobody else can be sent anywhere
    CHECK_FALSE(why_not_send_back(plain_prisoner()).empty());
}

TEST_CASE("prison: a rival's free girl can be won, and the rival resents it") {
    test_game::sHeadlessGame game;
    set_gold(100000);
    cRival& rival = lone_rival();
    sGirl& girl = jailed(rival, false);
    girl.set_stat(STAT_HAPPINESS, 50);
    auto points = [&](const std::string& what) {
        for (const auto& reason : offer_chance(girl).Reasons) {
            if (reason.first.find(what) != std::string::npos) return reason.second;
        }
        return 999.0;
    };
    CHECK(points("content") == doctest::Approx(0));
    girl.set_stat(STAT_HAPPINESS, 90);
    CHECK(points("content") == doctest::Approx(-20));
    girl.set_stat(STAT_HAPPINESS, 20);
    CHECK(points("content") == doctest::Approx(15));

    const bool pride = poaching::is_pride(rival, girl);
    CHECK((points("pride") == doctest::Approx(-RIVAL_PRIDE)) == pride);
    while (!make_offer(girl, *game.brothel)) {
        CHECK(rival.m_Attitude.points() == 0);
        g_Game->prison().record(girl).Refusals = 0;
    }
    CHECK(girl.m_Building == game.brothel);
    CHECK(in_debt(girl));
    CHECK(rival.m_Attitude.points() == (pride ? poaching::POACHED_PRIDE : poaching::POACHED));
    CHECK(rival.m_HitGirls);
    CHECK(rival.m_LostGirls.size() == 1);
    CHECK(rival.m_TakenGirls.empty());
}

TEST_CASE("prison: a rigged trial needs the guard, and the city hall sets the chance and the church's anger") {
    test_game::sHeadlessGame game;
    set_gold(1000000);
    sGirl& girl = plain_prisoner();
    CHECK_FALSE(why_not_rig(girl).empty());
    CHECK_FALSE(rig_trial(girl, *game.brothel));
    CHECK(in_prison(&girl));
    set_guard(factions::FAVOURABLE_FROM);
    CHECK(why_not_rig(girl).empty());
    const int table[][3] = {{-60, 20, -11}, {0, 50, -8}, {20, 60, -7}, {60, 80, -5}};
    for (const auto& row : table) {
        set_standing(factions::EFaction::CITY_HALL, row[0]);
        CHECK(rig_chance() == row[1]);
        CHECK(rig_church() == row[2]);
    }
    CHECK(rig_bribe(girl) >= RIG_MIN_BRIBE);
    set_gold(rig_bribe(girl) + rig_price(girl) - 1);
    CHECK_FALSE(why_not_rig(girl).empty());
    set_gold(1000000);
    CHECK_FALSE(why_not_rig(plain_prisoner(EOffence::RUNAWAY)).empty());
    auto own = player_girl();
    lock_up(own, EOffence::DRUGS, "");
    CHECK_FALSE(why_not_rig(*own).empty());
}

TEST_CASE("prison: a rigged trial makes her a slave with papers, or sets her free") {
    test_game::sHeadlessGame game;
    set_guard(40);
    game.brothel->m_NumRooms = 100;
    int worked = 0, failed = 0;
    for (int i = 0; i < 60 && (worked == 0 || failed == 0); ++i) {
        set_gold(100000);
        set_standing(factions::EFaction::CITY_HALL, 0);
        set_standing(factions::EFaction::CHURCH, 0);
        g_Game->player().suspicion(-100);
        g_Game->player().disposition(-g_Game->player().disposition());
        auto girl = g_Game->GetPrison().get_ref_counted(&plain_prisoner());
        const int bribe = rig_bribe(*girl), price = rig_price(*girl), disposition = g_Game->player().disposition();
        const bool won = rig_trial(*girl, *game.brothel);
        CHECK_FALSE(in_prison(girl.get()));
        CHECK(g_Game->factions().standing(factions::EFaction::CHURCH) == -8);
        CHECK(g_Game->player().disposition() < disposition);
        if (won) {
            ++worked;
            CHECK(g_Game->gold().ival() == 100000 - bribe - price);
            CHECK(girl->is_slave());
            CHECK_FALSE(girl->is_illegal_slave());
            CHECK(girl->m_SlaveOrigin == ESlaveOrigin::PENAL);
            CHECK(girl->m_Building == game.brothel);
            CHECK(g_Game->player().suspicion() == 0);
            // never worth it to sell her
            CHECK(g_Game->tariff().slave_sell_price(*girl) < price);
        } else {
            ++failed;
            CHECK(g_Game->gold().ival() == 100000 - bribe);
            CHECK_FALSE(girl->is_slave());
            CHECK(girl->m_Building == nullptr);
            CHECK(g_Game->player().suspicion() == RIG_SUSPICION);
            CHECK(g_Game->factions().standing(factions::EFaction::CITY_HALL) == RIG_CITY_HALL);
        }
    }
    CHECK(worked > 0);
    CHECK(failed > 0);
}

TEST_CASE("prison: a rival takes a rigged trial of its girl as an attack, whether it works or not") {
    test_game::sHeadlessGame game;
    set_guard(40);
    game.brothel->m_NumRooms = 100;
    bool seen[2] = {false, false};
    for (int i = 0; i < 60 && !(seen[0] && seen[1]); ++i) {
        set_gold(100000);
        set_standing(factions::EFaction::CITY_HALL, 0);
        cRival& rival = lone_rival();
        sGirl& girl = jailed(rival, false);
        const auto id = girl.GetID();
        rival.m_Relation = ERivalRelation::TRUCE;
        CHECK_FALSE(rig_trial(girl, *game.brothel));        // the player gave his word
        CHECK(in_prison(&girl));
        rival.m_Relation = ERivalRelation::NEUTRAL;
        const bool won = rig_trial(girl, *game.brothel);
        seen[won] = true;
        CHECK(rival.m_Attitude.points() == RIG_RIVAL);
        CHECK(rival.m_LastHitWeek >= 0);
        CHECK((rival.m_Girls.find_by_id(id) != nullptr) == !won);
        CHECK(rival.m_TakenGirls.size() == (won ? 1u : 0u));
    }
    CHECK(seen[0]);
    CHECK(seen[1]);
}

TEST_CASE("prison: the rivals buy slaves there after a week, a week later if the guard is the player's ally") {
    test_game::sHeadlessGame game;
    cRival& rival = lone_rival();
    // a slave so good that she pays back at once
    auto good_slave = [&]() -> sGirl& {
        for (;;) {
            sGirl& girl = plain_prisoner(EOffence::CONDEMNED);
            for (SKILLS skill : {SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_ANAL, SKILL_HANDJOB, SKILL_TITTYSEX})
                girl.set_skill_direct(skill, 90);
            for (STATS stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_CONSTITUTION}) girl.set_stat(stat, 90);
            if (rival_girls::pays_back(rival_girls::net_income(girl, rival.m_Class), price(girl))) return girl;
            g_Game->GetPrison().TakeGirl(&girl);
        }
    };
    for (int guard : {0, 80}) {
        CAPTURE(guard);
        rival.m_Gold = 1000000;
        rival.m_Rooms = 60;
        sGirl& girl = good_slave();
        const auto id = girl.GetID();
        g_Game->prison().record(girl).WeeksLeft = data(EOffence::CONDEMNED).Weeks;
        set_guard(guard);
        g_Game->prison().week_end();
        CHECK((rival.m_Girls.find_by_id(id) != nullptr) == (guard == 0));
        set_guard(guard);
        g_Game->prison().week_end();
        CHECK(rival.m_Girls.find_by_id(id) != nullptr);
        CHECK(rival.m_Gold < 1000000);
    }
}

TEST_CASE("prison: a save keeps the rivals' people") {
    test_game::sHeadlessGame game;
    cRival& rival = lone_rival();
    rival.m_NumGangs = 5;
    const std::string name = rival.m_Name;
    const auto slave = jailed(rival, true).GetID(), free = jailed(rival, false).GetID();
    arrest_rival_gang(rival);

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);
    g_Game = IGame::CreateGame();
    g_Game->set_message_sink(game.sink);
    g_Game->LoadGame(*root, [](std::string) {});

    REQUIRE(g_Game->GetPrison().num() == 2);
    for (auto id : {slave, free}) {
        const sGirl* girl = g_Game->GetPrison().find_by_id(id);
        REQUIRE(girl);
        REQUIRE(rival_of(*girl));
        CHECK(rival_of(*girl)->m_Name == name);
        CHECK(g_Game->prison().record(*girl).WeeksLeft == 3);
    }
    REQUIRE(g_Game->prison().gang_men().size() == 1);
    CHECK(g_Game->prison().gang_men()[0].Rival == name);
}

// ---- other uses of the prison -------------------------------------------------------------------------------------------

namespace {
    sGang& hired_gang(int men) {
        auto& gangs = g_Game->gang_manager();
        gangs.AddNewGang(false);
        gangs.HireGang(0);
        sGang& gang = *gangs.GetPlayerGangs().back();
        gang.m_Num = men;
        return gang;
    }

    cBuilding& add_workplace(BuildingType type, int rooms) {
        cBuilding& building = g_Game->buildings().AddBuilding(BrothelCreationData{rooms, "", type});
        REQUIRE_FALSE(building.lot().empty());
        return building;
    }
}

TEST_CASE("prison: a thief shortens the scouting of a heist by a week, once for each heist") {
    test_game::sHeadlessGame game;
    set_gold(1000);
    sGirl& thief = plain_prisoner(EOffence::THEFT);
    sGirl& brawler = plain_prisoner(EOffence::BRAWL);
    sGirl& debtor = plain_prisoner(EOffence::DEBT);
    auto& plan = g_Game->gang_manager().heist();
    CHECK_FALSE(why_not_ask(debtor).empty());
    CHECK(ask(thief).empty());              // no gang yet
    hired_gang(10);
    plan.target(0);
    CHECK(ask(thief).empty());              // a merchant's house needs no more than a week
    CHECK(g_Game->gold().ival() == 1000);
    plan.target(3);
    CHECK_FALSE(ask(thief).empty());
    CHECK(plan.scouted() == 1);
    CHECK(g_Game->gold().ival() == 1000 - ASK_COST);
    CHECK(ask(thief).empty());
    CHECK(ask(brawler).empty());            // somebody told him about this heist already
    plan.target(2);
    CHECK(plan.scouted() == 0);
    CHECK_FALSE(ask(brawler).empty());
    CHECK(plan.scouted() == 1);
}

TEST_CASE("prison: a rival's girl tells how her house stands, and her tale has no effect on it") {
    test_game::sHeadlessGame game;
    set_gold(1000);
    cRival& rival = lone_rival();
    rival.m_Gold = 34567;
    sGirl& girl = jailed(rival, true);
    const std::string tale = ask(girl);
    CHECK(tale.find("34567 gold") != std::string::npos);
    CHECK(tale.find(std::to_string(rival.trouble_line())) != std::string::npos);
    CHECK(rival.m_Attitude.points() == 0);
    CHECK(ask(girl).empty());
    CHECK(g_Game->gold().ival() == 1000 - ASK_COST);
    set_guard(-70);
    CHECK_FALSE(why_not_ask(jailed(rival, false)).empty());
}

TEST_CASE("prison: hired prisoners work on the farm and in the workshop, within the free rooms") {
    test_game::sHeadlessGame game;
    set_gold(10000);
    sGirl& first = plain_prisoner();
    CHECK_FALSE(why_not_hire(first).empty());           // no farm, no workshop
    cBuilding& farm = add_workplace(BuildingType::FARM, 2);
    cBuilding& workshop = add_workplace(BuildingType::WORKSHOP, 20);
    CHECK(hire(first, &farm));
    CHECK_FALSE(hire(first, &farm));
    sGirl& second = plain_prisoner(EOffence::RUNAWAY);
    CHECK(hire(second, &farm));
    CHECK(hired_at(farm) == 2);
    // the farm is full: the others go to the workshop, up to four
    std::vector<sGirl*> others;
    for (int i = 0; i < HIRED_MAX; ++i) {
        others.push_back(&plain_prisoner(EOffence::DEBT));
        CHECK(hire(*others.back(), &farm));
    }
    CHECK(hired_at(workshop) == HIRED_MAX);
    CHECK_FALSE(why_not_hire(plain_prisoner()).empty());
    CHECK_FALSE(why_not_hire(plain_prisoner(EOffence::HELD_SLAVE)).empty());
    cRival& rival = lone_rival();
    CHECK_FALSE(why_not_hire(jailed(rival, false)).empty());
    auto own = player_girl();
    lock_up(own, EOffence::DRUGS, "");
    CHECK_FALSE(why_not_hire(*own).empty());

    const int food = g_Game->storage().food(), goods = g_Game->storage().goods();
    int expected = 0;
    for (sGirl* girl : others) expected += work_worth(*girl, workshop);
    int weeks = 0;
    // a week in which nobody gets away
    do {
        ++weeks;
        const int before = g_Game->storage().goods();
        hired_week();
        if (hired_at(workshop) == HIRED_MAX) CHECK(g_Game->storage().goods() - before == expected);
    } while (hired_at(workshop) == HIRED_MAX && weeks < 3);
    CHECK(g_Game->storage().food() > food);
    CHECK(g_Game->storage().goods() > goods);
    CHECK(workshop.m_Produce[produce::TOYS] > 0);

    // without rooms they go back to their cells
    farm.m_NumRooms = 0;
    workshop.m_NumRooms = 0;
    hired_week();
    CHECK(hired_at(farm) == 0);
    CHECK(hired_at(workshop) == 0);
}

TEST_CASE("prison: a hired prisoner may get away, the spirited ones twice as often") {
    test_game::sHeadlessGame game;
    g_Dice.seed(5);
    set_gold(1000000);
    cBuilding& farm = add_workplace(BuildingType::FARM, 20);
    int away[2] = {0, 0};
    constexpr int WEEKS = 1000;
    for (int spirited : {0, 1}) {
        for (int i = 0; i < WEEKS; ++i) {
            if (g_Game->GetPrison().num() == 0) plain_prisoner();
            sGirl& girl = *g_Game->GetPrison().get_girl(0);
            girl.set_stat(STAT_SPIRIT, spirited ? 90 : 30);
            if (!is_hired(girl)) REQUIRE(hire(girl, &farm));
            set_guard(0);
            hired_week();
            if (g_Game->GetPrison().num() == 0) {
                ++away[spirited];
                CHECK(g_Game->factions().standing(factions::EFaction::GUARD) == ESCAPE_GUARD);
            }
        }
    }
    CHECK(away[0] > WEEKS * 2 / 100);
    CHECK(away[0] < WEEKS * 8 / 100);
    CHECK(away[1] > WEEKS * 6 / 100);
    CHECK(away[1] < WEEKS * 14 / 100);
    CHECK(g_Game->prison().records() == g_Game->GetPrison().num());
}

TEST_CASE("prison: brawlers of the town join the player's smallest gang, as many as it has room for") {
    test_game::sHeadlessGame game;
    set_gold(1000);
    auto& men = g_Game->prison().gang_men();
    men.push_back({"Brawlers", 4, BRAWLERS_WEEKS, "", true});
    CHECK_FALSE(recruit(0));                // no gang
    CHECK_FALSE(buy_bail(0));
    sGang& big = hired_gang(sGang::max_members());
    CHECK_FALSE(recruit(0));                // no room
    sGang& small = hired_gang(sGang::max_members() - 3);
    CHECK(recruits(men[0]) == 3);
    CHECK(recruit(0));
    CHECK(small.m_Num == sGang::max_members());
    CHECK(big.m_Num == sGang::max_members());
    CHECK(g_Game->gold().ival() == 1000 - 3 * RECRUIT_PER_MAN);
    REQUIRE(men.size() == 1);
    CHECK(men[0].Men == 1);
    small.m_Num = 5;
    CHECK(recruit(0));
    CHECK(men.empty());
    CHECK(small.m_Num == 6);

    // those nobody takes go home
    men.push_back({"Brawlers", 4, 1, "", true});
    g_Game->prison().week_end();
    for (const auto& left : men) CHECK(left.WeeksLeft == BRAWLERS_WEEKS);
    CHECK(small.m_Num == 6);
    // a gang of the player is not to be recruited
    men.clear();
    arrest_men(small, 2);
    CHECK_FALSE(recruit(0));
}

TEST_CASE("prison: the church takes a free woman in and thinks better of the player") {
    test_game::sHeadlessGame game;
    set_gold(1000);
    set_standing(factions::EFaction::CHURCH, 0);
    sGirl& girl = plain_prisoner(EOffence::DEBT);
    const int disposition = g_Game->player().disposition();
    CHECK(send_to_church(girl));
    CHECK_FALSE(in_prison(&girl));
    CHECK(g_Game->gold().ival() == 700);
    CHECK(g_Game->factions().standing(factions::EFaction::CHURCH) == SHELTER_CHURCH);
    CHECK(g_Game->player().disposition() > disposition);
    CHECK(game.brothel->num_girls() == 0);
    CHECK_FALSE(why_not_church(plain_prisoner(EOffence::RUNAWAY)).empty());
    CHECK_FALSE(why_not_church(jailed(lone_rival(), false)).empty());
    set_gold(10);
    CHECK_FALSE(send_to_church(plain_prisoner(EOffence::DEBT)));
}

TEST_CASE("prison: a save keeps who works, who has told and the brawlers") {
    test_game::sHeadlessGame game;
    set_gold(10000);
    hired_gang(10);
    g_Game->gang_manager().heist().target(3);
    cBuilding& farm = add_workplace(BuildingType::FARM, 5);
    sGirl& girl = plain_prisoner();
    CHECK(hire(girl, &farm));
    CHECK_FALSE(ask(girl).empty());
    g_Game->prison().gang_men().push_back({"Brawlers", 3, 2, "", true});
    const auto id = girl.GetID();
    const std::string lot = farm.lot();

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);
    g_Game = IGame::CreateGame();
    g_Game->set_message_sink(game.sink);
    g_Game->LoadGame(*root, [](std::string) {});

    const sGirl* again = g_Game->GetPrison().find_by_id(id);
    REQUIRE(again);
    CHECK(g_Game->prison().record(*again).WorksAt == lot);
    CHECK(g_Game->prison().record(*again).Told);
    CHECK(hired_at(*g_Game->buildings().building_on(lot)) == 1);
    CHECK_FALSE(g_Game->gang_manager().heist().why_no_tip().empty());
    REQUIRE(g_Game->prison().gang_men().size() == 1);
    CHECK(g_Game->prison().gang_men()[0].Town);
}

TEST_CASE("prison: every eight weeks the best of the condemned is auctioned") {
    test_game::sHeadlessGame game;
    auto& prison = g_Game->prison();
    int auctions = 0;
    double lots = 0, ordinary = 0;
    int others = 0;
    for (int week = 1; week <= 20 * AUCTION_EVERY; ++week) {
        prison.week_end();
        CHECK((prison.auction().Girl != 0) == (week % AUCTION_EVERY == 0));
        g_Game->GetPrison().apply([&](sGirl& girl) {
            if (on_auction(girl)) {
                ++auctions;
                lots += g_Game->tariff().slave_buy_price(girl);
                CHECK_FALSE(for_sale(girl));
                CHECK_FALSE(why_not_buy(girl).empty());
                CHECK_FALSE(why_not_hire(girl).empty());
                CHECK(prison.auction().Start < g_Game->tariff().slave_buy_price(girl));
            } else if (girl.is_slave()) {
                ++others;
                ordinary += g_Game->tariff().slave_buy_price(girl);
            }
        });
    }
    CHECK(auctions == 20);
    REQUIRE(others > 0);
    CHECK(lots / auctions > ordinary / others);
    CHECK(prison.records() == g_Game->GetPrison().num());
}

TEST_CASE("prison: the player and the rivals raise the bid in turn until nobody answers") {
    test_game::sHeadlessGame game;
    set_gold(100000);
    cRival& rival = lone_rival();
    rival.m_Gold = 1000000;
    rival.m_InTrouble = false;
    rival.m_Stance = diplomacy::EStance::EXPANSION;
    sGirl* girl = open_auction();
    REQUIRE(girl);
    auto& auction = g_Game->prison().auction();
    const int start = auction.Start, step = auction.Step;
    auction.Bidders = {{rival.m_Name, start + 2 * step}};
    CHECK_FALSE(bid(*girl, *game.brothel));             // it answers with one step more
    CHECK(auction.Bid == start + step);
    CHECK(auction.Leader == rival.m_Name);
    CHECK(g_Game->gold().ival() == 100000);             // a bid that is beaten costs nothing
    CHECK(bid(*girl, *game.brothel));
    CHECK(g_Game->gold().ival() == 100000 - start - 2 * step);
    CHECK(girl->is_slave());
    CHECK(girl->m_FromPrison);
    CHECK(girl->m_SlaveOrigin == ESlaveOrigin::PENAL);
    CHECK_FALSE(in_prison(girl));
    CHECK(auction.Girl == 0);
    CHECK(number_in(*game.brothel) == 1);
    CHECK(rival.m_Gold == 1000000);
    // she cannot be sold again for more than she cost, even without a rival in the hall
    CHECK(g_Game->tariff().slave_sell_price(*girl) < start);

    // the player cannot pay, or the guard does not let him in
    sGirl* next = open_auction();
    REQUIRE(next);
    set_gold(0);
    CHECK_FALSE(bid(*next, *game.brothel));
    set_gold(100000);
    set_guard(-70);
    CHECK_FALSE(bid(*next, *game.brothel));
    CHECK(g_Game->gold().ival() == 100000);
}

TEST_CASE("prison: without the player the auction goes to the highest rival, or she goes to the market") {
    test_game::sHeadlessGame game;
    g_Dice.seed(4);                         // the guard takes a girl of a rival in one week of fifty
    cRival& rival = lone_rival();
    rival.m_Gold = 1000000;
    rival.m_InTrouble = false;
    rival.m_Stance = diplomacy::EStance::EXPANSION;
    sGirl* girl = open_auction();
    REQUIRE(girl);
    auto& auction = g_Game->prison().auction();
    const int start = auction.Start;
    auction.Bidders = {{rival.m_Name, start * 2}, {"Nobody Such", start * 9}};
    const int girls = rival.num_girls();
    quiet_week();
    CHECK(rival.num_girls() == girls + 1);
    CHECK(rival.m_Gold == 1000000 - start);             // alone, it pays the first bid
    CHECK(auction.Girl == 0);

    girl = open_auction();
    REQUIRE(girl);
    rival.m_Gold = 0;                                   // it has spent its gold since
    quiet_week();
    CHECK(in_market(girl));
    CHECK(rival.m_Gold == 0);
    CHECK(g_Game->prison().records() == g_Game->GetPrison().num());
}

TEST_CASE("prison: a gang breaks the player's girl out, or half of it stays there") {
    test_game::sHeadlessGame game;
    set_guard(0);
    g_Dice.seed(3);
    auto girl = player_girl();
    game.brothel->add_girl(girl);
    CHECK(break_out_chance() == 0);
    int won = 0, lost = 0;
    sGang& gang = hired_gang(10);
    gang.m_Skills[SKILL_COMBAT] = gang.m_Stats[STAT_AGILITY] = gang.m_Stats[STAT_INTELLIGENCE] = 40;
    auto& prison = g_Game->prison();
    prison.mood(EMood::NORMAL);
    CHECK(break_out_chance() == 50);
    prison.mood(EMood::CALM);
    CHECK(break_out_chance() == 60);
    prison.mood(EMood::CRACKDOWN);
    CHECK(break_out_chance() == 35);
    prison.mood(EMood::NORMAL);
    for (int i = 0; i < 400; ++i) {
        lock_up(game.brothel->remove_girl(girl.get()), EOffence::DRUGS, game.brothel->lot());
        gang.m_Num = 10;
        prison.alert(0);
        prison.gang_men().clear();
        set_guard(0);
        g_Game->player().suspicion(-1000, "test");
        const int weeks = prison.record(*girl).WeeksLeft;
        if (break_out(*girl)) {
            ++won;
            CHECK(number_in(*game.brothel) == 1);
            CHECK(gang.m_Num == 10);
            CHECK(g_Game->factions().standing(factions::EFaction::GUARD) == 0);
        } else {
            ++lost;
            CHECK(in_prison(girl.get()));
            CHECK(prison.record(*girl).WeeksLeft == weeks + BREAK_WEEKS);
            CHECK(gang.m_Num == 5);
            REQUIRE(prison.gang_men().size() == 1);
            CHECK(prison.gang_men()[0].Men == 5);
            CHECK(g_Game->factions().standing(factions::EFaction::GUARD) == BREAK_GUARD);
            game.brothel->add_girl(g_Game->GetPrison().TakeGirl(girl.get()));
            prison.forget(*girl);
        }
        CHECK(g_Game->player().suspicion() > 0);
        CHECK(prison.alert() == ALERT_WEEKS);
    }
    CHECK(won > 160);
    CHECK(won < 240);
}

TEST_CASE("prison: a gang breaks its men out, within its room, and the guard is on the watch then") {
    test_game::sHeadlessGame game;
    auto& prison = g_Game->prison();
    auto& men = prison.gang_men();
    sGang& gang = hired_gang(8);
    arrest_men(gang, 3);
    CHECK_FALSE(break_out_men(1));
    const int weeks = men[0].WeeksLeft;
    if (break_out_men(0)) {
        CHECK(men.empty());
        CHECK(gang.m_Num == 8);
    } else {
        REQUIRE(men.size() == 2);
        CHECK(men[0].WeeksLeft == weeks + BREAK_WEEKS);
        CHECK(gang.m_Num == 3);
    }
    // the watch lasts four weeks
    men.clear();
    gang.m_Num = 8;
    arrest_men(gang, 3);
    CHECK_FALSE(break_out_men(0));
    for (int week = 0; week < ALERT_WEEKS; ++week) {
        CHECK_FALSE(why_not_break_out(men[0]).empty());
        men[0].WeeksLeft = 9;
        quiet_week();
    }
    CHECK(why_not_break_out(men[0]).empty());
    gang.m_Num = sGang::max_members();
    CHECK_FALSE(why_not_break_out(men[0]).empty());     // no room
    gang.m_Num = BREAK_MIN_MEN - 1;
    CHECK_FALSE(why_not_break_out(men[0]).empty());     // too few
    // nobody else's people
    CHECK_FALSE(why_not_break_out(plain_prisoner()).empty());
    CHECK_FALSE(why_not_break_out(sGangMen{"Brawlers", 2, 4, "", true}).empty());
}

TEST_CASE("prison: a save keeps the auction and the double watch, an older one starts anew") {
    test_game::sHeadlessGame game;
    sGirl* girl = open_auction();
    REQUIRE(girl);
    auto& prison = g_Game->prison();
    prison.auction().Bidders = {{"Some Rival", 1234}, {"Another", 999}};
    prison.auction().Bid = 900;
    prison.auction().Leader = "Another";
    prison.auction_in(3);
    prison.alert(2);
    const sAuction before = prison.auction();

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);
    g_Game = IGame::CreateGame();
    g_Game->set_message_sink(game.sink);
    g_Game->LoadGame(*root, [](std::string) {});

    auto& loaded = g_Game->prison();
    const sAuction& after = loaded.auction();
    CHECK(after.Girl == before.Girl);
    CHECK(g_Game->GetPrison().find_by_id(after.Girl));
    CHECK(after.Start == before.Start);
    CHECK(after.Step == before.Step);
    CHECK(after.next() == before.next());
    CHECK(after.Leader == "Another");
    REQUIRE(after.Bidders.size() == 2);
    CHECK(after.Bidders[0].Limit == 1234);
    CHECK(loaded.auction_in() == 3);
    CHECK(loaded.alert() == 2);

    loaded.load(doc.NewElement("Prison"));
    CHECK(loaded.auction_in() == AUCTION_EVERY);
    CHECK(loaded.alert() == 0);
    CHECK(loaded.auction().Girl == 0);
}

TEST_CASE("prison: a rival's girl who comes back never overfills its house") {
    test_game::sHeadlessGame game;
    cRival& rival = lone_rival();
    sGirl& girl = jailed(rival, false);
    while (rival.num_girls() < rival.max_girls()) {
        g_Game->rivals().give_girl(rival, rival_girls::new_girl(rival.m_Class, false));
    }
    set_gold(1000);
    CHECK(send_back(girl));
    CHECK(rival.num_girls() == rival.max_girls());
    CHECK(rival.m_Girls.find_by_id(girl.GetID()) == &girl);
}
