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

/*
 * Tests of the crime rules after the study of crime: the planned heists, the kidnapping that waits for a good girl, and
 * the slave market that pays less for many girls.
 */

#include <memory>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "Heist.h"
#include "cGangManager.hpp"
#include "cGirls.h"
#include "cGold.h"
#include "cObjectiveManager.hpp"
#include "cRng.h"
#include "cTariff.h"
#include "gang_missions.h"
#include "Establishment.h"
#include "buildings/cDungeon.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"

extern cRng g_Dice;
void LoadNames();

namespace {
    std::unique_ptr<sGang> gang_of(int skill, int men = 15) {
        auto gang = std::make_unique<sGang>("Test gang");
        gang->m_Num = men;
        for (int& value : gang->m_Skills) value = skill;
        for (int& value : gang->m_Stats) value = skill;
        gang->m_Stats[STAT_HEALTH] = 100;
        gang->set_weapon_level(3);
        gang->give_potions(men);
        gang->m_MissionID = MISS_HEIST;
        return gang;
    }

    std::shared_ptr<sGirl> slave() {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_BEAUTY, 80);
        girl->set_slave();
        return girl;
    }
}

TEST_CASE("heist: scouting, the order to strike, the loot and the rest") {
    g_Dice.seed(17);
    test_game::sHeadlessGame game;
    auto gang = gang_of(100);
    std::vector<sGang*> crew{gang.get()};
    auto& player = g_Game->player();
    player.suspicion(-100);
    heist::cPlan plan;
    plan.target(1);
    const auto& place = heist::target(1);
    REQUIRE(place.Weeks == 2);

    // nobody scouts, nothing happens
    plan.week({});
    CHECK(plan.scouted() == 0);
    // without the order, the men scout and then wait
    for (int week = 0; week < 5; ++week) {
        CHECK_FALSE(plan.strikes_this_week());
        plan.week(crew);
    }
    CHECK(plan.ready());
    CHECK(plan.loot() == 0);
    CHECK(player.suspicion() == 0);
    CHECK(game.sink->has_message_containing("wait for your word"));

    // win or lose: the suspicion of it, a week of rest, and a new scouting
    int won = 0, lost = 0;
    for (int i = 0; i < 40 && (won == 0 || lost == 0); ++i) {
        auto fresh = gang_of(i % 2 ? 100 : 5);
        heist::cPlan strike;
        strike.target(1);
        strike.strike_when_ready(true);
        player.suspicion(-100);
        strike.week({fresh.get()});
        CHECK(strike.strikes_this_week());
        CHECK(player.suspicion() == 0);
        strike.week({fresh.get()});
        CHECK(strike.scouted() == 0);
        CHECK(strike.resting() == heist::REST_WEEKS);
        if (strike.loot() > 0) {
            ++won;
            CHECK(strike.loot() >= place.MinLoot / 2);     // a new game: half
            CHECK(strike.loot() <= place.MaxLoot / 2);
            CHECK(player.suspicion() == place.Suspicion);
        } else {
            ++lost;
            CHECK(player.suspicion() == place.Suspicion / 2);
        }
        CHECK_FALSE(strike.strikes_this_week());
    }
    CHECK(won > 0);
    CHECK(lost > 0);

    // a new target starts from the beginning, the same one does not
    plan.target(1);
    CHECK(plan.ready());
    plan.target(3);
    CHECK(plan.scouted() == 0);
}

TEST_CASE("heist: the fence buys the loot bit by bit, and a raid finds half of the rest") {
    test_game::sHeadlessGame game;
    heist::cPlan plan;
    CHECK(plan.raided() == 0);
    plan.add_loot(10000);
    plan.week({});
    CHECK(plan.loot() == 10000 - heist::FENCE_WEEKLY);
    auto& player = g_Game->player();
    player.suspicion(-100);
    g_Game->gold().misc_credit(10000);
    const long gold = g_Game->gold().ival();
    CHECK(plan.raided() == 3000);
    CHECK(g_Game->gold().ival() == gold - 3000);
    CHECK(plan.loot() == 3000);
    CHECK(player.suspicion() == heist::RAID_SUSPICION);
    // the fine never puts him into debt
    g_Game->gold().misc_debit(g_Game->gold().ival());
    CHECK(plan.raided() == 1500);
    CHECK(g_Game->gold().ival() >= 0);
    plan.week({});
    CHECK(plan.loot() == 0);
}

TEST_CASE("heist: the plan is saved in the middle of the scouting, and an older save has none") {
    test_game::sHeadlessGame game;
    auto& gangs = g_Game->gang_manager();
    auto gang = gang_of(50);
    gang->m_SearchWeeks = 3;
    gangs.heist().target(2);
    gangs.heist().week({gang.get()});
    gangs.heist().strike_when_ready(true);
    gangs.heist().add_loot(1234);
    gangs.AddGang(std::move(gang));

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    auto& saved = gangs.SaveGangsXML(*root);
    cGangManager loaded;
    REQUIRE(loaded.LoadGangsXML(&saved));
    CHECK(loaded.heist().target() == 2);
    CHECK(loaded.heist().scouted() == 1);
    CHECK(loaded.heist().strike_when_ready());
    CHECK(loaded.heist().loot() == 1234);
    REQUIRE(loaded.GetNumGangs() == 1);
    CHECK(loaded.GetGang(0)->m_MissionID == MISS_HEIST);
    CHECK(loaded.GetGang(0)->m_SearchWeeks == 3);

    saved.DeleteChild(saved.FirstChildElement("Heist"));
    REQUIRE(loaded.LoadGangsXML(&saved));
    CHECK(loaded.heist().target() == 0);
    CHECK(loaded.heist().loot() == 0);
}

TEST_CASE("heist: the gangs get ready in the game's week, and the plan waits when they are gone") {
    g_Dice.seed(23);
    test_game::sHeadlessGame game;
    g_Game->gold().cheat();
    auto& gangs = g_Game->gang_manager();
    while (gangs.GetNumGangs() > 0) gangs.FireGang(0);
    gangs.AddGang(gang_of(40, 10));
    gangs.heist().target(3);
    gangs.UpdateGangs();
    CHECK(gangs.heist().scouted() == 1);
    CHECK(gangs.GetGang(0)->m_Num >= 10);
    gangs.RemoveGang(gangs.GetGang(0));
    gangs.UpdateGangs();
    CHECK(gangs.heist().scouted() == 1);
    CHECK(heist::odds({}, 3) == 0);
    auto weak = gang_of(30, 6), strong = gang_of(90);
    CHECK(heist::odds({weak.get()}, 3) < heist::odds({strong.get()}, 3));
    CHECK(heist::odds({strong.get()}, 3) < heist::odds({strong.get()}, 0));
}

TEST_CASE("kidnapping: the gang waits for a girl of grade B, and sees more girls the longer it looks") {
    LoadNames();
    g_Dice.seed(29);
    test_game::sHeadlessGame game;
    auto gang = gang_of(75);
    gang->m_MissionID = MISS_KIDNAPP;
    const int seen = cMissionKidnap::girls_seen(*gang);
    gang->m_SearchWeeks = 4;
    CHECK(cMissionKidnap::girls_seen(*gang) == seen + 4);
    gang->m_SearchWeeks = 0;

    cMissionKidnap mission;
    auto& dungeon = g_Game->dungeon();
    const auto& whore = *g_Game->job_manager().get_job(JOB_WHOREBROTHEL);
    int found = 0;
    const int weeks = 60;
    for (int week = 0; week < weeks; ++week) {
        gang->m_Num = 15;
        const int before = gang->m_SearchWeeks;
        mission.run(*gang);
        // either it goes on looking, or it has found one and starts again
        CHECK((gang->m_SearchWeeks == before + 1 || gang->m_SearchWeeks == 0));
        if (gang->m_SearchWeeks == 0) ++found;
    }
    MESSAGE("a girl worth it in ", found, " of ", weeks, " weeks, ", dungeon.GetNumGirls(), " caught");
    CHECK(found >= 5);
    CHECK(found <= 25);
    CHECK(dungeon.GetNumGirls() > 0);
    for (int i = 0; i < dungeon.GetNumGirls(); ++i) {
        // the fight and the capture may have cost her a little
        CHECK(establishment::grade_of(whore.GetPerformance(*dungeon.GetGirl(i)->m_Girl, true)) >= 3);
    }
}

TEST_CASE("slave sales: many girls in a short time sell for less, and the market recovers") {
    CHECK(cTariff::slave_demand(0) == 100);
    CHECK(cTariff::slave_demand(cTariff::SLAVE_DEMAND_FREE) == 100);
    CHECK(cTariff::slave_demand(cTariff::SLAVE_DEMAND_FREE + 1) == 100 - cTariff::SLAVE_DEMAND_DROP);
    CHECK(cTariff::slave_demand(1000) == cTariff::SLAVE_DEMAND_MIN);

    test_game::sHeadlessGame game;
    auto& player = g_Game->player();
    auto& tariff = g_Game->tariff();
    std::vector<std::shared_ptr<sGirl>> girls;
    std::vector<sGirl*> all;
    long expected = 0;
    for (int i = 0; i < 6; ++i) {
        girls.push_back(slave());
        game.brothel->add_girl(girls.back());
        all.push_back(girls.back().get());
        expected += tariff.slave_sale_price(*all.back(), i);
    }
    const int full = tariff.slave_sell_price(*all.front());
    REQUIRE(full > 100);
    CHECK(tariff.slave_sale_price(*all.front(), 5) == full * cTariff::slave_demand(5) / 100);
    const long gold = g_Game->gold().ival();
    cGirls::SellSlaves(all);
    CHECK(g_Game->gold().ival() == gold + expected);
    CHECK(player.slaves_sold() == 6);
    CHECK(game.sink->has_message_containing("90% of her price"));
    // the papers and the debts keep the full value
    CHECK(tariff.slave_sell_price(*girls.front()) == full);

    // it is saved
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    auto& saved = player.SavePlayerXML(*root);
    player.slaves_sold(-100);
    CHECK(player.slaves_sold() == 0);
    REQUIRE(player.LoadPlayerXML(&saved));
    CHECK(player.slaves_sold() == 6);

    g_Game->NextWeek();
    CHECK(player.slaves_sold() == 6 - cTariff::SLAVE_DEMAND_WEEKLY);
}
