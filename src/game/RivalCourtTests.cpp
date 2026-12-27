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

// The study of 25 December, the courtship of a rival's free girl (Poaching.h): the player courts her for three weeks
// with gifts of gold and a promised share of her earnings; the rival fights for the pride of its house; at the end she
// comes if she has what she asks, and no dice decide it.

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cGold.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cRival.h"
#include "cRng.h"
#include "cTariff.h"
#include "Establishment.h"
#include "Factions.h"
#include "Poaching.h"
#include "RivalDiplomacy.h"
#include "RivalGirls.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include "character/cGirlPool.h"
#include "scripting.h"

extern cRng g_Dice;

namespace settings {
    extern const char* USER_HOUSE_PERCENT_FREE;
}

using establishment::EClass;
using diplomacy::ECharacter;

namespace {
    cRivalManager& rivals() { return g_Game->rivals(); }
    cGangManager& gangs() { return g_Game->gang_manager(); }

    void empty_town() {
        while (!rivals().GetRivals().empty()) rivals().RemoveRival(rivals().GetRivals().front().get());
        gangs().set_businesses(districts::Counts{});
    }

    int week() { return static_cast<int>(g_Game->get_weeks_played()); }

    void pass_weeks(int weeks) {
        for (int i = 0; i < weeks; ++i) g_Game->advance_date();
    }

    /// The week of the rivals; returns what they report.
    std::string rivals_week() {
        rivals().Update(gangs().businesses());
        std::string news;
        for (int i = 0; i < rivals().GetEvents().GetNumEvents(); ++i) {
            news += rivals().GetEvents().GetMessage(i).GetMessage() + "\n";
        }
        return news;
    }

    /// A rival with no girls and no gangs, so that only what a test does happens.
    cRival& quiet_rival(EClass c, ECharacter character = ECharacter::CAUTIOUS, const char* lot = "brothel_2") {
        cRival& rival = rivals().CreateRival(c, lot, 50000, 0, 0, 0);
        rival.m_Character = character;
        rival.m_Power = 1;
        return rival;
    }

    /// As good at the work of a whore as this grade asks for at the least (2 = D, 3 = C, 4 = B, 5 = A).
    /// Returns whether she can be: one trait in her way is enough that she never gets there.
    bool set_grade(sGirl& girl, int grade) {
        girl.set_stat(STAT_LEVEL, 0);
        auto set = [&](int value) {
            for (SKILLS skill : {SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_ANAL, SKILL_HANDJOB, SKILL_TITTYSEX}) {
                girl.set_skill_direct(skill, value);
            }
            for (STATS stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_CONSTITUTION}) girl.set_stat(stat, value);
        };
        int value = 0;
        for (set(value); value < 100 && rival_girls::grade(girl) < grade; set(value)) ++value;
        // a week may take a point from her: on the very edge of a grade, she would no longer earn her room
        set(std::min(100, value + 3));
        return rival_girls::grade(girl) == grade;
    }

    sGirl& rival_girl(cRival& rival, bool slave, int grade) {
        std::shared_ptr<sGirl> girl;
        for (int tries = 0; tries < 50; ++tries) {
            girl = g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET);
            REQUIRE(girl);
            if (slave) girl->set_slave();
            else girl->remove_status(STATUS_SLAVE);
            girl->set_stat(STAT_HEALTH, 100);
            if (set_grade(*girl, grade)) break;
        }
        REQUIRE(rival_girls::grade(*girl) == grade);
        poaching::welcome(*girl, rival.m_Class);
        sGirl& ref = *girl;
        rivals().give_girl(rival, std::move(girl));
        return ref;
    }

    /// A house of free girls: its pride, one of grade A and two of grade B, and three plain girls of grade C, who
    /// earn their room (a rival sends away a girl who does not).
    struct sRivalHouse { sGirl* Pride; sGirl* Plain; sGirl* Other; };
    sRivalHouse fill(cRival& rival) {
        sRivalHouse house{};
        house.Pride = &rival_girl(rival, false, 5);
        for (int i = 0; i < 2; ++i) rival_girl(rival, false, 4);
        house.Other = &rival_girl(rival, false, 3);
        for (int i = 0; i < 2; ++i) house.Plain = &rival_girl(rival, false, 3);
        REQUIRE(poaching::is_pride(rival, *house.Pride));
        REQUIRE_FALSE(poaching::is_pride(rival, *house.Plain));
        REQUIRE_FALSE(poaching::is_pride(rival, *house.Other));
        rival.m_Girls.apply([&](sGirl& girl) { REQUIRE(rival_girls::net_income(girl, rival.m_Class) > 0); });
        return house;
    }

    int worth_of(sGirl& girl) { return std::max(1, g_Game->tariff().slave_buy_price(girl)); }

    long gold() { return g_Game->gold().ival(); }

    /// The player courts her; returns the news of the three weeks.
    std::string court_through(cRival& rival, sGirl& girl, cBuilding& target) {
        REQUIRE_FALSE(rivals().court(rival, girl, target).empty());
        std::string news;
        for (int i = 0; i < poaching::COURT_WEEKS; ++i) news += rivals_week();
        return news;
    }
}

TEST_CASE("rival courting: the numbers of the rules") {
    CHECK(poaching::COURT_WEEKS == 3);
    CHECK(poaching::COURT_NEED == 50);
    CHECK(poaching::COURT_PRIDE == 20);
    CHECK(poaching::COURT_ANSWER == 15);
    CHECK(poaching::POACHED == -5);
    CHECK(poaching::POACHED_PRIDE == -15);
    CHECK(poaching::OFFER_REFUSED == -3);
    CHECK(poaching::PROMISE_WEEKS == 26);

    // how she leans: her happiness, the share she keeps more of, the gold by her market price, the pride of a house
    CHECK(poaching::leaning(55, 60, 60, 0, 1000, false) == 5);
    CHECK(poaching::leaning(55, 60, 40, 0, 1000, false) == 25);
    CHECK(poaching::leaning(55, 45, 60, 0, 1000, false) == -10);
    CHECK(poaching::leaning(20, 60, 60, 1000, 1000, false) == 80);
    CHECK(poaching::leaning(20, 60, 60, 500, 1000, false) == 60);
    CHECK(poaching::leaning(20, 60, 60, 500, 1000, true) == 40);
    // the least gold for which she comes
    CHECK(poaching::gold_for(55, 60, 60, 1000, false) == 1125);
    CHECK(poaching::leaning(55, 60, 60, 1125, 1000, false) == 50);
    CHECK(poaching::leaning(55, 60, 60, 1124, 1000, false) == 49);
    CHECK(poaching::gold_for(55, 60, 60, 1000, true) == 1625);
    CHECK(poaching::gold_for(10, 60, 60, 1000, false) == 0);
    CHECK(poaching::gold_for(100, 30, 60, 777, true) == 2720);
    for (int worth : {1, 37, 812, 4999}) {
        for (int happiness : {0, 40, 55, 70, 100}) {
            const int asks = poaching::gold_for(happiness, 60, 60, worth, true);
            CHECK(poaching::leaning(happiness, 60, 60, asks, worth, true) >= poaching::COURT_NEED);
            if (asks > 0) CHECK(poaching::leaning(happiness, 60, 60, asks - 1, worth, true) < poaching::COURT_NEED);
        }
    }
    CHECK(poaching::answered_house(60) == 45);
    CHECK(poaching::answered_house(40) == poaching::MIN_RIVAL_HOUSE_PERCENT);
    CHECK(poaching::content_after(55, 62) == 60);
    CHECK(poaching::content_after(60, 62) == 62);
    CHECK(poaching::content_after(70, 55) == 65);
}

TEST_CASE("rival courting: the screen says what she asks before he begins") {
    g_Dice.seed(501u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    const sRivalHouse house = fill(rival);
    const int mine = poaching::player_house_percent();
    REQUIRE(mine == 60);

    // a plain girl of a townhouse is content at 55: she asks nine eighths of her market price
    sGirl& plain = *house.Plain;
    REQUIRE(plain.happiness() == 55);
    REQUIRE(plain.house() == 60);
    const int worth = worth_of(plain);
    const int asks = rivals().court_asks(rival, plain);
    CHECK(asks == poaching::gold_for(55, 60, 60, worth, false));
    CHECK(rivals().why_not_court(rival, plain, game.brothel).empty());
    CHECK(rivals().court_text(rival, plain) ==
          "She leaves " + rival.m_BrothelName + " for " + std::to_string(asks) + " gold, given in 3 weekly gifts: "
          "you take 60% of her earnings, " + rival.m_Name + " takes 60%. Its attitude falls by 5.");

    // the pride of the house: 20 points harder, and the rival will leave her 15 points more of her earnings, which
    // also makes her happier there by the end
    sGirl& pride = *house.Pride;
    const poaching::sCourtEnd end = poaching::court_end(rival, pride);
    CHECK(end.House == 45);
    CHECK(end.Happiness == 62);                             // 55, then two weeks toward 55 + 15 / 2
    CHECK(rivals().court_asks(rival, pride) == poaching::gold_for(62, 45, 60, worth_of(pride), true));
    CHECK(rivals().court_text(rival, pride).find("She is the pride of its house: it will leave her more to keep "
                                                 "her, which is counted in. Its attitude falls by 15.") !=
          std::string::npos);
    // a vengeful rival takes it twice as hard
    rival.m_Character = ECharacter::VENGEFUL;
    CHECK(rivals().court_text(rival, pride).find("Its attitude falls by 30.") != std::string::npos);
    rival.m_Character = ECharacter::CAUTIOUS;
    // a rival in trouble does not fight for her
    rival.m_InTrouble = true;
    CHECK_FALSE(poaching::answers(rival, pride));
    CHECK(rivals().court_asks(rival, pride) == poaching::gold_for(55, 60, 60, worth_of(pride), true));
    CHECK(rivals().court_text(rival, pride).find("She is the pride of its house. Its attitude") != std::string::npos);
    rival.m_InTrouble = false;

    // the less of her earnings he takes, the less gold she asks
    g_Game->settings().set_value(settings::USER_HOUSE_PERCENT_FREE, 40);
    CHECK(rivals().court_asks(rival, plain) == poaching::gold_for(55, 60, 40, worth, false));
    CHECK(rivals().court_asks(rival, plain) < asks);
    g_Game->settings().set_value(settings::USER_HOUSE_PERCENT_FREE, 60);

    // an unhappy girl is happier again three weeks from now, and still asks for some gold
    plain.set_stat(STAT_HAPPINESS, 5);
    CHECK(rivals().court_asks(rival, plain) == poaching::gold_for(20, 60, 60, worth_of(plain), false));
    // if he also takes less of her earnings than the rival, she comes for no gold
    g_Game->settings().set_value(settings::USER_HOUSE_PERCENT_FREE, 40);
    CHECK(rivals().court_asks(rival, plain) == 0);
    CHECK(rivals().court_text(rival, plain) ==
          "She leaves " + rival.m_BrothelName + " for no gold, after 3 weeks of courting: you take 40% of her "
          "earnings, " + rival.m_Name + " takes 60%. Its attitude falls by 5.");
    g_Game->settings().set_value(settings::USER_HOUSE_PERCENT_FREE, 60);

    // a slave is not courted, and a girl needs a room
    sGirl& slave = rival_girl(rival, true, 2);
    CHECK(rivals().why_not_court(rival, slave, game.brothel).find("slave") != std::string::npos);
    CHECK(rivals().court_text(rival, slave).empty());
    CHECK(rivals().why_not_court(rival, pride, nullptr).find("Choose one of your buildings") != std::string::npos);
}

TEST_CASE("rival courting: three weekly gifts, and she comes") {
    g_Dice.seed(502u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    const sRivalHouse house = fill(rival);
    sGirl& girl = *house.Plain;
    const std::uint64_t id = girl.GetID();
    const std::string name = girl.FullName();
    const int asks = rivals().court_asks(rival, girl);
    REQUIRE(asks > 300);
    g_Game->gold().misc_credit(2.0 * asks);
    const long before = gold();
    const int attitude = rival.m_Attitude.tenths();

    const std::string begun = rivals().court(rival, girl, *game.brothel);
    CHECK(begun == "You court " + name + " of " + rival.m_BrothelName + ": " + std::to_string(asks) +
                   " gold in 3 weekly gifts, and you take 60% of her earnings. She comes in 3 weeks.");
    CHECK(rivals().courted(rival) == &girl);
    CHECK(rivals().court_weeks_left(rival) == 3);
    CHECK(gold() == before);                                // the first gift is due at the end of the week
    CHECK(rivals().why_not_court(rival, girl, game.brothel) == "You court her already.");
    // one girl of a house at a time
    CHECK(rivals().why_not_court(rival, *house.Pride, game.brothel) ==
          "You court " + name + " of this house: one girl of a house at a time.");
    CHECK(rivals().court(rival, *house.Pride, *game.brothel).empty());
    CHECK(rivals().court_text(rival, *house.Pride).find(" You court " + name + " of this house now: one girl at a "
                                                        "time.") != std::string::npos);
    CHECK(rivals().court_text(rival, girl) ==
          "You court her: 0 of " + std::to_string(asks) + " gold given. She comes to you in 3 weeks, if she has all "
          "of it by then. Its attitude falls by 5.");

    // the first week: a third of it, and the report says how it stands
    const int gift = (asks + 2) / 3;
    std::string news = rivals_week();
    CHECK(gold() == before - gift);
    CHECK(rival.m_CourtPaid == gift);
    CHECK(news.find("You court " + name + " of " + rival.m_BrothelName + ", week 1 of 3. Your gift: " +
                    std::to_string(gift) + " gold (" + std::to_string(gift) + " of " + std::to_string(asks) +
                    " given). She comes to you in 2 weeks, if she has the other " + std::to_string(asks - gift) +
                    " gold by then.") != std::string::npos);
    CHECK(rival.m_Girls.find_by_id(id) != nullptr);
    CHECK(rival.m_Attitude.tenths() == attitude);
    // what she asked when he began holds, whatever her mood of the week
    girl.set_stat(STAT_HAPPINESS, 100);
    CHECK(rivals().court_asks(rival, girl) == asks);

    news = rivals_week();
    const int second = (asks - gift + 1) / 2;
    CHECK(news.find("week 2 of 3. Your gift: " + std::to_string(second) + " gold") != std::string::npos);
    CHECK(news.find("She comes to you in 1 week, if she has the last " + std::to_string(asks - gift - second) +
                    " gold by then.") != std::string::npos);
    CHECK(rival.m_Girls.find_by_id(id) != nullptr);

    // the third week: the rest, and she comes
    pass_weeks(2);
    news = rivals_week();
    CHECK(gold() == before - asks);
    CHECK(rival.m_Girls.find_by_id(id) == nullptr);
    sGirl* mine = game.brothel->girls().find_by_id(id);
    REQUIRE(mine);
    CHECK(news.find(name + " leaves " + rival.m_BrothelName + " and comes to you for your gifts of " +
                    std::to_string(asks) + " gold. She works in " + game.brothel->name() + " now, and for 26 weeks "
                    "you take no more than the 60% of her earnings that you promised her. " + rival.m_Name +
                    " will want revenge.") != std::string::npos);
    // the rival is hurt as by any girl he lured away, and remembers her
    CHECK(rival.m_Attitude.tenths() == attitude + 10 * poaching::POACHED);
    CHECK(rival.m_HitGirls);
    CHECK(rival.m_LostGirls == std::vector<std::uint64_t>{id});
    CHECK(rival.m_TakenGirls.empty());
    CHECK(rivals().courted(rival) == nullptr);
    CHECK(rival.m_CourtGirl == 0);
    // the next courtship can begin
    CHECK(rivals().why_not_court(rival, *house.Pride, game.brothel).empty());

    // his promise: he cannot take more of her earnings for 26 weeks, but he can take less
    CHECK(mine->house() == 60);
    CHECK(mine->house_promised());
    CHECK(mine->m_HousePromiseEnd == week() + poaching::PROMISE_WEEKS);
    mine->house(80);
    CHECK(mine->house() == 60);
    mine->house(40);
    CHECK(mine->house() == 40);
    mine->house(100);
    CHECK(mine->house() == 60);
    mine->set_default_house_percent();
    CHECK(mine->house() == 60);
    pass_weeks(poaching::PROMISE_WEEKS - 1);
    mine->house(80);
    CHECK(mine->house() == 60);
    pass_weeks(1);
    CHECK_FALSE(mine->house_promised());
    mine->house(80);
    CHECK(mine->house() == 80);
}

TEST_CASE("rival courting: she comes whatever the dice") {
    for (unsigned seed : {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u}) {
        g_Dice.seed(503u);
        test_game::sHeadlessGame game;
        empty_town();
        cRival& rival = quiet_rival(seed % 2 ? EClass::DIVE : EClass::SALON);
        const sRivalHouse house = fill(rival);
        const std::uint64_t plain = house.Plain->GetID();
        const std::uint64_t pride = house.Pride->GetID();
        g_Game->gold().misc_credit(100000.0);
        g_Dice.seed(seed);
        const long before = gold();
        const int asks = rivals().court_asks(rival, *house.Plain);
        const std::string news = court_through(rival, *house.Plain, *game.brothel);
        CAPTURE(news);
        CHECK(game.brothel->girls().find_by_id(plain) != nullptr);
        CHECK(gold() == before - asks);
        const int more = rivals().court_asks(rival, *house.Pride);
        court_through(rival, *house.Pride, *game.brothel);
        CHECK(game.brothel->girls().find_by_id(pride) != nullptr);
        CHECK(gold() == before - asks - more);
    }
}

TEST_CASE("rival courting: a girl who has not all she asked for stays") {
    g_Dice.seed(504u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    const sRivalHouse house = fill(rival);
    sGirl& girl = *house.Plain;
    const std::uint64_t id = girl.GetID();
    const std::string name = girl.FullName();
    const int asks = rivals().court_asks(rival, girl);
    const int gift = (asks + 2) / 3;
    g_Game->gold().misc_credit(2.0 * asks);
    const int attitude = rival.m_Attitude.tenths();

    SUBCASE("he has no gold for the last gift: she stays, and the gifts are lost") {
        REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
        rivals_week();
        rivals_week();
        const int paid = rival.m_CourtPaid;
        REQUIRE(paid < asks);
        g_Game->gold().misc_debit((double)gold());
        REQUIRE(gold() == 0);
        const std::string news = rivals_week();
        CHECK(news.find("week 3 of 3. You had no " + std::to_string(asks - paid) + " gold for this week's gift (" +
                        std::to_string(paid) + " of " + std::to_string(asks) + " given). " + name + " stays with " +
                        rival.m_BrothelName + ": she asked " + std::to_string(asks) + " gold, and she has " +
                        std::to_string(paid) + " of you. Your gifts are lost. To keep her, " + rival.m_Name +
                        " now takes only 50% of her earnings.") != std::string::npos);
        CHECK(rival.m_Girls.find_by_id(id) != nullptr);
        CHECK(game.brothel->girls().find_by_id(id) == nullptr);
        CHECK(girl.house() == 60 - poaching::KEEP_SHARE);
        // (by the end of the week its attitude is a little on its way back already)
        CHECK(rival.m_Attitude.tenths() < attitude);
        CHECK(rival.m_Attitude.tenths() >= attitude + 10 * poaching::OFFER_REFUSED);
        CHECK(rival.m_LostGirls.empty());
        CHECK_FALSE(rival.m_HitGirls);
        CHECK(rival.m_CourtGirl == 0);
        // she is harder to win the next time: she keeps more with the rival, and is happier there
        CHECK(rivals().court_asks(rival, girl) > asks);
        CHECK(rivals().why_not_court(rival, girl, game.brothel).empty());
    }
    SUBCASE("a gift he missed is made up for in the weeks that are left") {
        REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
        const long rich = gold();
        g_Game->gold().misc_debit((double)rich);
        std::string news = rivals_week();
        CHECK(news.find("week 1 of 3. You had no " + std::to_string(gift) + " gold for this week's gift (0 of " +
                        std::to_string(asks) + " given). She comes to you in 2 weeks, if she has the other " +
                        std::to_string(asks) + " gold by then.") != std::string::npos);
        CHECK(rival.m_CourtPaid == 0);
        g_Game->gold().misc_credit((double)asks);
        rivals_week();
        CHECK(rival.m_CourtPaid == (asks + 1) / 2);
        rivals_week();
        CHECK(gold() == 0);
        CHECK(game.brothel->girls().find_by_id(id) != nullptr);
    }
}

TEST_CASE("rival courting: the rival fights for the pride of its house") {
    g_Dice.seed(505u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    const sRivalHouse house = fill(rival);
    sGirl& girl = *house.Pride;
    const std::uint64_t id = girl.GetID();
    const std::string name = girl.FullName();
    const int worth = worth_of(girl);
    const int asks = rivals().court_asks(rival, girl);
    // dearer than a plain girl of the same price would be: 20 points for the pride, 15 for the share the rival
    // leaves her, 7 for how much happier that makes her
    CHECK(asks == poaching::gold_for(62, 45, 60, worth, true));
    CHECK(asks > poaching::gold_for(55, 60, 60, worth, false) + worth);
    g_Game->gold().misc_credit(3.0 * asks);

    SUBCASE("it leaves her more of her earnings, she asks no more for it, and she comes") {
        const int attitude = rival.m_Attitude.tenths();
        REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
        CHECK(rivals().court_text(rival, girl).find("Its attitude falls by 15.") != std::string::npos);
        std::string news = rivals_week();
        // its answer: 15 points more of her earnings for her
        CHECK(girl.house() == 45);
        CHECK(rival.m_CourtAnswered);
        CHECK(news.find(rival.m_Name + " fights for her, the pride of its house: it takes only 45% of her earnings "
                        "now (60% before). She asks no more of you for it. She comes to you in 2 weeks") !=
              std::string::npos);
        CHECK(rivals().court_asks(rival, girl) == asks);
        news = rivals_week();
        CHECK(girl.house() == 45);                          // it answers once
        CHECK(news.find("fights for her") == std::string::npos);
        news = rivals_week();
        REQUIRE(game.brothel->girls().find_by_id(id) != nullptr);
        CHECK(news.find(name + " leaves " + rival.m_BrothelName) != std::string::npos);
        // the pride of its house costs him more of its attitude
        CHECK(rival.m_Attitude.tenths() == attitude + 10 * poaching::POACHED_PRIDE);
        // with him she has the share he promised, not what the rival left her
        CHECK(game.brothel->girls().find_by_id(id)->house() == 60);
    }
    SUBCASE("a vengeful rival takes it twice as hard") {
        rival.m_Character = ECharacter::VENGEFUL;
        const int attitude = rival.m_Attitude.tenths();
        court_through(rival, girl, *game.brothel);
        REQUIRE(game.brothel->girls().find_by_id(id) != nullptr);
        CHECK(rival.m_Attitude.tenths() == attitude + 20 * poaching::POACHED_PRIDE);
    }
    SUBCASE("if she stays, she keeps what the rival left her, and no more") {
        REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
        rivals_week();
        g_Game->gold().misc_debit((double)gold());
        rivals_week();
        const std::string news = rivals_week();
        CHECK(rival.m_Girls.find_by_id(id) != nullptr);
        CHECK(news.find(name + " stays with " + rival.m_BrothelName) != std::string::npos);
        CHECK(news.find("To keep her") == std::string::npos);
        CHECK(girl.house() == 45);
    }
    SUBCASE("a rival in trouble does not fight for her") {
        rival.m_InTrouble = true;
        CHECK_FALSE(poaching::answers(rival, girl));
        CHECK(rivals().court_asks(rival, girl) == poaching::gold_for(55, 60, 60, worth, true));
        CHECK(rivals().court_asks(rival, girl) < asks);
    }
    SUBCASE("a girl whose share it cannot lower any more is not fought for") {
        girl.house(poaching::MIN_RIVAL_HOUSE_PERCENT);
        CHECK_FALSE(poaching::answers(rival, girl));
        REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
        const std::string news = rivals_week();
        CHECK(news.find("fights for her") == std::string::npos);
        CHECK(girl.house() == poaching::MIN_RIVAL_HOUSE_PERCENT);
        CHECK_FALSE(rival.m_CourtAnswered);
    }
}

TEST_CASE("rival courting: he gives her up") {
    g_Dice.seed(506u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    const sRivalHouse house = fill(rival);
    sGirl& girl = *house.Plain;
    const std::uint64_t id = girl.GetID();
    const std::string name = girl.FullName();
    const int asks = rivals().court_asks(rival, girl);
    g_Game->gold().misc_credit(3.0 * asks);
    const long before = gold();
    const int attitude = rival.m_Attitude.tenths();

    SUBCASE("before the first week is over, it costs nothing") {
        REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
        CHECK(rivals().give_up_courting(rival) == "You give " + name + " up.");
        CHECK(rival.m_CourtGirl == 0);
        CHECK(gold() == before);
        CHECK(rival.m_Attitude.tenths() == attitude);
        CHECK(girl.house() == 60);
        CHECK(rivals_week().find("You court") == std::string::npos);
        CHECK(rivals().give_up_courting(rival).empty());
    }
    SUBCASE("later, the gifts are lost and the rival knows") {
        REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
        rivals_week();
        const int paid = rival.m_CourtPaid;
        CHECK(rivals().give_up_courting(rival) ==
              "You give " + name + " up. Your gifts of " + std::to_string(paid) + " gold are lost. " + rival.m_Name +
              " takes your courting badly. To keep her, " + rival.m_Name + " now takes only 50% of her earnings.");
        CHECK(gold() == before - paid);
        CHECK(rival.m_Attitude.tenths() == attitude + 10 * poaching::OFFER_REFUSED);
        CHECK(girl.house() == 50);
        CHECK(rival.m_Girls.find_by_id(id) != nullptr);
        CHECK(rivals_week().find("You court") == std::string::npos);
    }
}

TEST_CASE("rival courting: what ends a courtship, and a girl who waits for a room") {
    g_Dice.seed(507u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    const sRivalHouse house = fill(rival);
    sGirl& girl = *house.Plain;
    const std::uint64_t id = girl.GetID();
    const std::string name = girl.FullName();
    const int asks = rivals().court_asks(rival, girl);
    g_Game->gold().misc_credit(3.0 * asks);

    SUBCASE("she is a slave now: the courtship ends") {
        REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
        rivals_week();
        const int paid = rival.m_CourtPaid;
        girl.set_slave();
        const std::string news = rivals_week();
        CHECK(news.find("The girl you courted is no longer a free girl of " + rival.m_BrothelName + ". Your gifts of " +
                        std::to_string(paid) + " gold are lost.") != std::string::npos);
        CHECK(rival.m_CourtGirl == 0);
        CHECK(rival.m_Girls.find_by_id(id) != nullptr);
    }
    SUBCASE("she left the house: the courtship ends") {
        REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
        auto gone = rival.m_Girls.TakeGirl(&girl);
        const std::string news = rivals_week();
        CHECK(news.find("The girl you courted is no longer a free girl of " + rival.m_BrothelName + ".") !=
              std::string::npos);
        CHECK(news.find("gifts") == std::string::npos);
        CHECK(rival.m_CourtGirl == 0);
    }
    SUBCASE("no free room: she waits, and comes when there is one") {
        std::vector<int> rooms;
        REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
        for (auto& building : g_Game->buildings().buildings()) {
            rooms.push_back(building->m_NumRooms);
            building->m_NumRooms = building->num_girls();
            REQUIRE(building->free_rooms() == 0);
        }
        rivals_week();
        rivals_week();
        std::string news = rivals_week();
        const long before = gold();
        CHECK(news.find(name + " would come to you, but none of your buildings has a free room. She waits a week.") !=
              std::string::npos);
        CHECK(rival.m_Girls.find_by_id(id) != nullptr);
        CHECK(rival.m_CourtGirl == id);
        CHECK(rivals().court_text(rival, girl) ==
              "You court her: " + std::to_string(asks) + " of " + std::to_string(asks) + " gold given. She comes to "
              "you when one of your buildings has a free room. Its attitude falls by 5.");
        news = rivals_week();
        CHECK(news.find("She waits a week.") != std::string::npos);
        CHECK(gold() == before);                            // nothing more is due
        // a room in another building than the one he chose will do
        int index = 0;
        cBuilding* other = nullptr;
        for (auto& building : g_Game->buildings().buildings()) {
            if (building.get() != game.brothel && !other) {
                building->m_NumRooms = rooms[index];
                other = building.get();
            }
            ++index;
        }
        REQUIRE(other);
        REQUIRE(other->free_rooms() > 0);
        news = rivals_week();
        CHECK(news.find("She works in " + other->name() + " now") != std::string::npos);
        CHECK(other->girls().find_by_id(id) != nullptr);
        CHECK(rival.m_CourtGirl == 0);
    }
}

TEST_CASE("rival courting: a girl who goes back to a rival is free of his promise, and the promise is saved") {
    g_Dice.seed(508u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE);
    const sRivalHouse house = fill(rival);
    sGirl& girl = *house.Plain;
    const std::uint64_t id = girl.GetID();
    g_Game->settings().set_value(settings::USER_HOUSE_PERCENT_FREE, 40);
    const int asks = rivals().court_asks(rival, girl);
    g_Game->gold().misc_credit(3.0 * asks + 1000);
    REQUIRE_FALSE(rivals().court(rival, girl, *game.brothel).empty());
    // what he promised when he began holds, not what he takes of a free girl by the end
    g_Game->settings().set_value(settings::USER_HOUSE_PERCENT_FREE, 90);
    CHECK(rivals().court_asks(rival, girl) == asks);
    for (int i = 0; i < poaching::COURT_WEEKS; ++i) rivals_week();
    sGirl* mine = game.brothel->girls().find_by_id(id);
    REQUIRE(mine);
    CHECK(mine->house() == 40);
    CHECK(mine->m_HousePromise == 40);
    mine->set_default_house_percent();
    CHECK(mine->house() == 40);

    // saved with her
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    auto& el = mine->SaveGirlXML(*root);
    sGirl loaded(false);
    REQUIRE(loaded.LoadGirlXML(&el));
    CHECK(loaded.m_HousePromise == 40);
    CHECK(loaded.m_HousePromiseEnd == mine->m_HousePromiseEnd);
    CHECK(loaded.house_promised());
    // a girl of a save from before has no promise
    el.DeleteAttribute("HousePromise");
    el.DeleteAttribute("HousePromiseEnd");
    sGirl old(false);
    REQUIRE(old.LoadGirlXML(&el));
    CHECK(old.m_HousePromise == -1);
    CHECK_FALSE(old.house_promised());

    // a slave has no promise
    mine->set_slave();
    CHECK_FALSE(mine->house_promised());
    mine->house(100);
    CHECK(mine->house() == 100);
    mine->remove_status(STATUS_SLAVE);
    mine->house(40);

    // with a rival again she is as any girl of its house
    auto back = game.brothel->remove_girl(mine);
    REQUIRE(back);
    poaching::welcome(*back, rival.m_Class);
    CHECK(back->house() == poaching::RIVAL_HOUSE_PERCENT);
    CHECK(back->m_HousePromise == -1);
}
