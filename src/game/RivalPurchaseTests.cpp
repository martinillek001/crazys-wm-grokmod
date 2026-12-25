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

// The study of 25 December, the rules of a purchase (Poaching.h): what a rival asks the player for a slave (her
// market price times the attitude, her grade and the pride of the house), when it sells him nothing (a free girl, at
// war, hostile, a house less than half full, one girl in 26 weeks), what a purchase does to its attitude, and gifts
// that are worth less the more of them it got in the last 13 weeks.

#include <algorithm>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "IGame.h"
#include "cGold.h"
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
#include "character/sGirl.h"
#include "character/cGirlPool.h"

extern cRng g_Dice;

using establishment::EClass;
using diplomacy::ECharacter;
using diplomacy::EStance;

namespace {
    cRivalManager& rivals() { return g_Game->rivals(); }

    void empty_town() {
        while (!rivals().GetRivals().empty()) rivals().RemoveRival(rivals().GetRivals().front().get());
        g_Game->gang_manager().set_businesses(districts::Counts{});
    }

    int week() { return static_cast<int>(g_Game->get_weeks_played()); }

    void pass_weeks(int weeks) {
        for (int i = 0; i < weeks; ++i) g_Game->advance_date();
    }

    /// A rival with no girls and no gangs and this many rooms, so that only what a test does happens.
    cRival& quiet_rival(EClass c, int rooms, const char* lot = "brothel_2") {
        cRival& rival = rivals().CreateRival(c, lot, 50000, 0, 0, 0);
        rival.m_Character = ECharacter::CAUTIOUS;
        rival.m_Rooms = rooms;
        return rival;
    }

    void set_skills_and_stats(sGirl& girl, int value) {
        // past the cap of her level: a test wants the grade, not the weeks it takes
        for (SKILLS skill : {SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_ANAL, SKILL_HANDJOB, SKILL_TITTYSEX}) {
            girl.set_skill_direct(skill, value);
        }
        for (STATS stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_CONSTITUTION}) girl.set_stat(stat, value);
    }

    /// As good at the work of a whore as this grade asks for at the least (2 = D, 3 = C, 4 = B, 5 = A; 6 = S, which
    /// asks for her levels too).
    void set_grade(sGirl& girl, int grade) {
        girl.set_stat(STAT_LEVEL, grade >= 6 ? 20 : 0);
        if (grade >= 6) girl.gain_trait("Nymphomaniac");
        for (int value = 0; value <= 100; ++value) {
            set_skills_and_stats(girl, value);
            if (rival_girls::grade(girl) >= grade) break;
        }
        REQUIRE(rival_girls::grade(girl) == grade);
    }

    /// A girl of the rival of this grade.
    sGirl& rival_girl(cRival& rival, bool slave, int grade) {
        auto girl = g_Game->CreateRandomGirl(SpawnReason::SLAVE_MARKET);
        REQUIRE(girl);
        if (slave) girl->set_slave();
        else girl->remove_status(STATUS_SLAVE);
        girl->set_stat(STAT_HEALTH, 100);
        set_grade(*girl, grade);
        poaching::welcome(*girl, rival.m_Class);
        sGirl& ref = *girl;
        rivals().give_girl(rival, std::move(girl));
        return ref;
    }

    int market(sGirl& girl) { return std::max(1, g_Game->tariff().slave_buy_price(girl)); }

    /// The price of the rules, with the rounding of the game: each step rounds down.
    int price_of(sGirl& girl, int attitude_percent, int grade_percent, int pride_percent) {
        long long price = market(girl);
        price = price * attitude_percent / 100;
        price = price * grade_percent / 100;
        price = price * pride_percent / 100;
        return static_cast<int>(price);
    }

    bool in_brothel(test_game::sHeadlessGame& game, std::uint64_t id) {
        return game.brothel->girls().find_by_id(id) != nullptr;
    }
}

TEST_CASE("purchase: the numbers of the rules") {
    CHECK(poaching::PRICE_NEUTRAL == 200);
    CHECK(poaching::PRICE_FAVOURABLE == 150);
    // by her grade: E, D and C nothing more, B half more, A twice, S and better three times as much
    for (int grade = 0; grade <= 3; ++grade) CHECK(poaching::grade_percent(grade) == 100);
    CHECK(poaching::grade_percent(4) == 150);
    CHECK(poaching::grade_percent(5) == 200);
    CHECK(poaching::grade_percent(6) == 300);
    CHECK(poaching::grade_percent(7) == 300);
    CHECK(poaching::PRIDE_GIRLS == 3);
    CHECK(poaching::PRIDE_PERCENT == 200);
    CHECK(poaching::SALE_PAUSE_WEEKS == 26);
    CHECK(poaching::BOUGHT == -5);
    CHECK(poaching::BOUGHT_PRIDE == -10);
    CHECK(poaching::BOUGHT_PRESSED == -8);
    // a house sells if at least half of its rooms stay taken
    CHECK(poaching::girls_to_sell(10) == 6);
    CHECK(poaching::girls_to_sell(25) == 14);
    CHECK(poaching::girls_to_sell(30) == 16);
    CHECK(poaching::girls_to_sell(1) == 2);
}

TEST_CASE("purchase: the price follows the attitude and the grade of the girl") {
    g_Dice.seed(301u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE, 10);
    // three free girls of grade S are the pride of the house, so no slave below is
    for (int i = 0; i < 3; ++i) rival_girl(rival, false, 6);
    sGirl& plain = rival_girl(rival, true, 3);
    sGirl& good = rival_girl(rival, true, 4);
    sGirl& better = rival_girl(rival, true, 5);
    REQUIRE(rival.num_girls() == poaching::girls_to_sell(rival.max_girls()));
    for (sGirl* girl : {&plain, &good, &better}) CHECK_FALSE(poaching::is_pride(rival, *girl));

    // a neutral rival: twice her market price, and more for a better girl
    REQUIRE(rival.m_Attitude.tier() == factions::ETier::NEUTRAL);
    CHECK(poaching::sale_price(rival, plain) == price_of(plain, 200, 100, 100));
    CHECK(poaching::sale_price(rival, good) == price_of(good, 200, 150, 100));
    CHECK(poaching::sale_price(rival, better) == price_of(better, 200, 200, 100));
    CHECK(poaching::sale_price(rival, plain) == 2 * market(plain));
    CHECK(poaching::sale_price(rival, better) == 4 * market(better));
    CHECK(poaching::asking_price(rival, good) == poaching::sale_price(rival, good));
    CHECK(poaching::sale_attitude(rival, good) == poaching::BOUGHT);
    const std::string text = poaching::price_text(rival, good);
    CHECK(text.find("the market price of " + std::to_string(market(good)) + " x 2 x 1.5 (grade B).") == 0);
    CHECK(text.find("pride") == std::string::npos);
    CHECK(text.find("Its attitude falls by 5.") != std::string::npos);

    // a favourable rival and an ally: one and a half times her market price
    rival.m_Attitude.change(40, "test");
    REQUIRE(rival.m_Attitude.tier() >= factions::ETier::FAVOURABLE);
    CHECK(poaching::sale_price(rival, plain) == price_of(plain, 150, 100, 100));
    CHECK(poaching::sale_price(rival, better) == price_of(better, 150, 200, 100));
    CHECK(poaching::price_text(rival, plain).find("x 1.5 (a friend's price).") != std::string::npos);
    rival.m_Attitude.change(-40, "test");
    REQUIRE(rival.m_Attitude.tier() == factions::ETier::NEUTRAL);
    rival.m_Relation = ERivalRelation::ALLIED;
    CHECK(poaching::sale_price(rival, good) == price_of(good, 150, 150, 100));
    rival.m_Relation = ERivalRelation::NEUTRAL;

    // a retreat changes nothing about the price (before the study: her market price)
    rival.m_Stance = EStance::RETREAT;
    CHECK(poaching::sale_price(rival, plain) == price_of(plain, 200, 100, 100));
    rival.m_Attitude.change(-60, "test");
    REQUIRE(rival.m_Attitude.tier() <= factions::ETier::HOSTILE);
    CHECK(poaching::sale_price(rival, plain) == -1);
}

TEST_CASE("purchase: the pride of a house costs twice as much, and more of its attitude") {
    g_Dice.seed(302u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE, 10);
    sGirl& best = rival_girl(rival, true, 5);
    sGirl& second = rival_girl(rival, true, 4);
    sGirl& third = rival_girl(rival, false, 4);
    sGirl& fourth = rival_girl(rival, true, 3);
    sGirl& fifth = rival_girl(rival, true, 3);
    sGirl& sixth = rival_girl(rival, true, 3);
    // the three best by their performance, and no more than three
    std::vector<sGirl*> all{&best, &second, &third, &fourth, &fifth, &sixth};
    std::sort(all.begin(), all.end(), [](const sGirl* a, const sGirl* b) {
        return rival_girls::performance(*a) > rival_girls::performance(*b);
    });
    REQUIRE(rival_girls::performance(*all[2]) > rival_girls::performance(*all[3]));
    int pride = 0;
    for (sGirl* girl : all) pride += poaching::is_pride(rival, *girl) ? 1 : 0;
    CHECK(pride == 3);
    CHECK(poaching::is_pride(rival, best));
    CHECK(poaching::is_pride(rival, third));
    CHECK_FALSE(poaching::is_pride(rival, *all[3]));
    sGirl& plain = *all[5];
    REQUIRE(plain.is_slave());

    // twice the price of her grade, and twice the loss of attitude
    CHECK(poaching::sale_price(rival, best) == price_of(best, 200, 200, 200));
    CHECK(poaching::sale_price(rival, best) == 8 * market(best));
    CHECK(poaching::sale_price(rival, second) == price_of(second, 200, 150, 200));
    CHECK(poaching::sale_price(rival, plain) == price_of(plain, 200, 100, 100));
    CHECK(poaching::sale_attitude(rival, best) == poaching::BOUGHT_PRIDE);
    CHECK(poaching::sale_attitude(rival, plain) == poaching::BOUGHT);
    const std::string text = poaching::price_text(rival, best);
    CHECK(text.find("x 2 x 2 (grade A) x 2 (pride of its house).") != std::string::npos);
    CHECK(text.find("Its attitude falls by 10.") != std::string::npos);
    // she is the pride of the house though she is free; a free girl has no price
    CHECK(poaching::sale_price(rival, third) == -1);
    CHECK(poaching::price_text(rival, third).empty());

    // an ally pays no more for the pride of its house, but it still costs him more of its attitude
    rival.m_Relation = ERivalRelation::ALLIED;
    CHECK(poaching::sale_price(rival, best) == price_of(best, 150, 200, 100));
    CHECK(poaching::sale_attitude(rival, best) == poaching::BOUGHT_PRIDE);
    CHECK(poaching::price_text(rival, best).find("An ally pays no more for the pride of its house.") != std::string::npos);
    rival.m_Relation = ERivalRelation::NEUTRAL;
    // a favourable rival that is no ally asks the surcharge
    rival.m_Attitude.change(40, "test");
    CHECK(poaching::sale_price(rival, best) == price_of(best, 150, 200, 200));
    rival.m_Attitude.change(-40, "test");

    // a rival in trouble asks no more for its pride either; whatever he buys from it then costs 8 of its attitude
    rival.m_InTrouble = true;
    CHECK(poaching::sale_price(rival, best) == price_of(best, 200, 200, 100));
    CHECK(poaching::sale_attitude(rival, best) == poaching::BOUGHT_PRESSED);
    CHECK(poaching::sale_attitude(rival, plain) == poaching::BOUGHT_PRESSED);
    CHECK(poaching::price_text(rival, best).find("In its trouble it asks no more for the pride of its house.") !=
          std::string::npos);
    rival.m_InTrouble = false;

    // a house of girls below grade C has no pride
    cRival& dive = quiet_rival(EClass::DIVE, 6, "brothel_3");
    std::vector<sGirl*> weak;
    for (int i = 0; i < 4; ++i) weak.push_back(&rival_girl(dive, true, 2));
    for (sGirl* girl : weak) {
        CHECK_FALSE(poaching::is_pride(dive, *girl));
        CHECK(poaching::sale_price(dive, *girl) == price_of(*girl, 200, 100, 100));
    }
}

TEST_CASE("purchase: when a rival sells the player nothing, and says why") {
    g_Dice.seed(303u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE, 10);
    sGirl& free_girl = rival_girl(rival, false, 3);
    std::vector<sGirl*> slaves;
    for (int i = 0; i < 4; ++i) slaves.push_back(&rival_girl(rival, true, 2));
    sGirl& slave = *slaves.front();

    // five girls in ten rooms: after a sale less than half of its rooms would be taken
    REQUIRE(rival.num_girls() == 5);
    CHECK(poaching::sale_price(rival, slave) == -1);
    CHECK(poaching::asking_price(rival, slave) == -1);
    CHECK(poaching::why_not_sell(rival, slave) ==
          rival.m_Name + " sells no girl while its house is not half full: it has 5 girls and sells from 6.");
    CHECK(rivals().why_not_buy_girl(rival, slave, game.brothel) == poaching::why_not_sell(rival, slave));
    // a rival in trouble sells all the same
    rival.m_InTrouble = true;
    CHECK(poaching::sale_price(rival, slave) > 0);
    rival.m_InTrouble = false;
    // with a sixth girl it sells
    slaves.push_back(&rival_girl(rival, true, 2));
    CHECK(poaching::why_not_sell(rival, slave).empty());
    CHECK(poaching::sale_price(rival, slave) > 0);

    // a free girl is not for sale
    CHECK(poaching::sale_price(rival, free_girl) == -1);
    CHECK(poaching::why_not_sell(rival, free_girl) == "She is free: make her an offer.");

    // at war, also in a retreat (before the study a rival in retreat sold in any case)
    rival.m_Relation = ERivalRelation::WAR;
    CHECK(poaching::sale_price(rival, slave) == -1);
    CHECK(poaching::why_not_sell(rival, slave) == rival.m_Name + " sells you nothing while you are at war.");
    rival.m_Stance = EStance::RETREAT;
    CHECK(poaching::sale_price(rival, slave) == -1);
    rival.m_Stance = EStance::EXPANSION;
    rival.m_Relation = ERivalRelation::NEUTRAL;

    // hostile: the text says what mends it
    rival.m_Attitude.change(-25, "test");
    REQUIRE(rival.m_Attitude.tier() <= factions::ETier::HOSTILE);
    CHECK(poaching::sale_price(rival, slave) == -1);
    CHECK(poaching::asking_price(rival, slave) == -1);
    CHECK(poaching::why_not_sell(rival, slave) ==
          rival.m_Name + " is hostile and sells you nothing. Gifts and time mend its attitude.");
    rival.m_InTrouble = true;
    CHECK(poaching::sale_price(rival, slave) == -1);
    rival.m_InTrouble = false;
    rival.m_Attitude.change(25, "test");
    CHECK(poaching::sale_price(rival, slave) > 0);
}

TEST_CASE("purchase: a rival sells the player one girl in 26 weeks") {
    g_Dice.seed(304u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::TOWNHOUSE, 10);
    cRival& other = quiet_rival(EClass::DIVE, 6, "brothel_3");
    std::vector<sGirl*> slaves, others;
    for (int i = 0; i < 8; ++i) slaves.push_back(&rival_girl(rival, true, 2));
    for (int i = 0; i < 5; ++i) others.push_back(&rival_girl(other, true, 2));
    g_Game->gold().misc_credit(1000000.0);
    CHECK(poaching::weeks_to_next_sale(rival) == 0);
    CHECK(rival.m_SoldWeek == -1);

    // the purchase: the gold, the girl, the attitude, and the week it remembers
    sGirl& first = *slaves[0];
    const std::uint64_t id = first.GetID();
    const int price = poaching::sale_price(rival, first);
    REQUIRE(price == 2 * market(first));
    const long gold = g_Game->gold().ival();
    const int purse = rival.m_Gold;
    const int attitude = rival.m_Attitude.tenths();
    const std::string text = rivals().buy_girl(rival, first, *game.brothel);
    CHECK(text.find("You bought") != std::string::npos);
    CHECK(text.find(rival.m_Name + " sells you the next girl in 26 weeks.") != std::string::npos);
    CHECK(in_brothel(game, id));
    CHECK(rival.m_Girls.find_by_id(id) == nullptr);
    CHECK(g_Game->gold().ival() == gold - price);
    CHECK(rival.m_Gold == purse + price);
    CHECK(rival.m_Attitude.tenths() == attitude + 10 * poaching::BOUGHT);
    CHECK(rival.m_SoldWeek == week());

    // no second girl from it: it still has a price for her, so the player can plan
    sGirl& second = *slaves[1];
    CHECK(poaching::weeks_to_next_sale(rival) == 26);
    CHECK(poaching::sale_price(rival, second) == -1);
    CHECK(poaching::asking_price(rival, second) == 2 * market(second));
    CHECK(poaching::why_not_sell(rival, second) ==
          rival.m_Name + " sells you one girl in 26 weeks: the next one in 26 weeks.");
    CHECK(rivals().why_not_buy_girl(rival, second, game.brothel) == poaching::why_not_sell(rival, second));
    CHECK(rivals().buy_girl(rival, second, *game.brothel).empty());
    CHECK(rival.m_Girls.find_by_id(second.GetID()) != nullptr);
    // a rival in trouble keeps to the pause too
    rival.m_InTrouble = true;
    CHECK(poaching::sale_price(rival, second) == -1);
    rival.m_InTrouble = false;

    // another rival sells in the same week
    CHECK(poaching::sale_price(other, *others[0]) > 0);
    CHECK_FALSE(rivals().buy_girl(other, *others[0], *game.brothel).empty());
    CHECK(other.m_SoldWeek == week());

    // the weeks pass
    pass_weeks(25);
    CHECK(poaching::weeks_to_next_sale(rival) == 1);
    CHECK(poaching::why_not_sell(rival, second) ==
          rival.m_Name + " sells you one girl in 26 weeks: the next one in 1 week.");
    pass_weeks(1);
    CHECK(poaching::weeks_to_next_sale(rival) == 0);
    CHECK(poaching::why_not_sell(rival, second).empty());
    CHECK_FALSE(rivals().buy_girl(rival, second, *game.brothel).empty());
    CHECK(rival.m_SoldWeek == week());
    CHECK(poaching::weeks_to_next_sale(rival) == 26);
}

TEST_CASE("purchase: what a purchase does to the attitude of the rival") {
    g_Dice.seed(305u);
    test_game::sHeadlessGame game;
    empty_town();
    g_Game->gold().misc_credit(1000000.0);

    // the pride of the house: 10
    cRival& rival = quiet_rival(EClass::TOWNHOUSE, 10);
    sGirl& best = rival_girl(rival, true, 5);
    for (int i = 0; i < 6; ++i) rival_girl(rival, true, 3);
    REQUIRE(poaching::is_pride(rival, best));
    const int price = poaching::sale_price(rival, best);
    CHECK(price == 8 * market(best));
    int attitude = rival.m_Attitude.tenths();
    const long gold = g_Game->gold().ival();
    REQUIRE_FALSE(rivals().buy_girl(rival, best, *game.brothel).empty());
    CHECK(rival.m_Attitude.tenths() == attitude - 100);
    CHECK(g_Game->gold().ival() == gold - price);
    CHECK(rival.m_Attitude.reasons_text(2).find("your purchases of its girls") != std::string::npos);

    // a girl a rival in trouble had to sell: 8
    cRival& pressed = quiet_rival(EClass::DIVE, 6, "brothel_3");
    sGirl& last = rival_girl(pressed, true, 2);
    pressed.m_InTrouble = true;
    attitude = pressed.m_Attitude.tenths();
    REQUIRE_FALSE(rivals().buy_girl(pressed, last, *game.brothel).empty());
    CHECK(pressed.m_Attitude.tenths() == attitude - 80);

    // four purchases of plain girls from a neutral rival, half a year apart, and it is hostile and sells no more
    cRival& third = quiet_rival(EClass::TOWNHOUSE, 10, "brothel_4");
    std::vector<sGirl*> slaves;
    for (int i = 0; i < 12; ++i) slaves.push_back(&rival_girl(third, true, 2));
    for (int i = 0; i < 4; ++i) {
        REQUIRE_FALSE(rivals().buy_girl(third, *slaves[i], *game.brothel).empty());
        third.m_SoldWeek = -1;
    }
    CHECK(third.m_Attitude.points() == 4 * poaching::BOUGHT);
    CHECK(third.m_Attitude.tier() <= factions::ETier::HOSTILE);
    CHECK(poaching::sale_price(third, *slaves[4]) == -1);
}

TEST_CASE("gifts: each gift of the last 13 weeks halves the next one") {
    g_Dice.seed(306u);
    test_game::sHeadlessGame game;
    empty_town();
    g_Game->gold().misc_credit(100000.0);
    CHECK(diplomacy::GIFT_FADE_WEEKS == 13);
    CHECK(diplomacy::gift_tenths(0) == 50);
    CHECK(diplomacy::gift_tenths(1) == 25);
    CHECK(diplomacy::gift_tenths(2) == 12);
    CHECK(diplomacy::gift_tenths(3) == 6);
    CHECK(diplomacy::gift_tenths(6) == 0);
    CHECK(diplomacy::gift_tenths(40) == 0);
    CHECK(diplomacy::tenths_text(50) == "5");
    CHECK(diplomacy::tenths_text(25) == "2.5");
    CHECK(diplomacy::tenths_text(12) == "1.2");
    CHECK(diplomacy::tenths_text(6) == "0.6");

    cRival& rival = quiet_rival(EClass::TOWNHOUSE, 10);
    cRival& other = quiet_rival(EClass::DIVE, 6, "brothel_3");
    REQUIRE(rival.m_Attitude.tenths() == 0);
    CHECK(rivals().gift_tenths(rival) == 50);

    // 5, then 2.5, then 1.2: each costs the same gold
    const long gold = g_Game->gold().ival();
    rivals().send_gift(rival);
    CHECK(rival.m_Attitude.tenths() == 50);
    CHECK(rivals().gift_tenths(rival) == 25);
    CHECK(rivals().why_not_gift(rival).find("already sent") != std::string::npos);
    pass_weeks(1);
    REQUIRE(rivals().why_not_gift(rival).empty());
    rivals().send_gift(rival);
    CHECK(rival.m_Attitude.tenths() == 75);
    pass_weeks(1);
    rivals().send_gift(rival);
    CHECK(rival.m_Attitude.tenths() == 87);
    CHECK(rivals().gift_tenths(rival) == 6);
    CHECK(g_Game->gold().ival() == gold - 3 * diplomacy::GIFT_GOLD);
    CHECK(rival.m_GiftWeeks.size() == 3);
    // the gifts to one rival do not make the gifts to another worth less
    CHECK(rivals().gift_tenths(other) == 50);

    // 13 weeks after a gift it no longer counts
    pass_weeks(10);                                 // the first gift is 12 weeks old
    CHECK(rivals().gift_tenths(rival) == 6);
    pass_weeks(1);
    CHECK(rivals().gift_tenths(rival) == 12);
    pass_weeks(1);
    CHECK(rivals().gift_tenths(rival) == 25);
    pass_weeks(1);
    CHECK(rivals().gift_tenths(rival) == 50);
    const int before = rival.m_Attitude.tenths();
    rivals().send_gift(rival);
    CHECK(rival.m_Attitude.tenths() == before + 50);
    // the old gifts are forgotten
    CHECK(rival.m_GiftWeeks == std::vector<int>{week()});
}

TEST_CASE("purchase: the week of the last sale and the gifts are saved, and an older save loads") {
    g_Dice.seed(307u);
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = quiet_rival(EClass::SALON, 10);
    rival.m_SoldWeek = 17;
    rival.m_GiftWeek = 20;
    rival.m_GiftWeeks = {12, 15, 20};
    cRival& fresh = quiet_rival(EClass::DIVE, 6, "brothel_3");
    REQUIRE(fresh.m_SoldWeek == -1);
    REQUIRE(fresh.m_GiftWeeks.empty());

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    rivals().SaveRivalsXML(*root);
    empty_town();
    REQUIRE(rivals().LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    cRival* loaded = rivals().rival_on("brothel_2");
    REQUIRE(loaded);
    CHECK(loaded->m_SoldWeek == 17);
    CHECK(loaded->m_GiftWeek == 20);
    CHECK(loaded->m_GiftWeeks == std::vector<int>{12, 15, 20});
    cRival* loaded_fresh = rivals().rival_on("brothel_3");
    REQUIRE(loaded_fresh);
    CHECK(loaded_fresh->m_SoldWeek == -1);
    CHECK(loaded_fresh->m_GiftWeeks.empty());

    // a save from before the study: it knows the week of the last gift only, and no sale
    auto* saved = root->FirstChildElement("Rival_Manager")->FirstChildElement("Rivals");
    REQUIRE(saved);
    int stripped = 0;
    for (auto* el = saved->FirstChildElement("Rival"); el; el = el->NextSiblingElement("Rival")) {
        if (el->Attribute("SoldWeek")) ++stripped;
        el->DeleteAttribute("SoldWeek");
        el->DeleteAttribute("GiftWeeks");
    }
    CHECK(stripped == 1);
    empty_town();
    REQUIRE(rivals().LoadRivalsXML(root->FirstChildElement("Rival_Manager")));
    loaded = rivals().rival_on("brothel_2");
    REQUIRE(loaded);
    CHECK(loaded->m_SoldWeek == -1);
    CHECK(loaded->m_GiftWeeks == std::vector<int>{20});
    loaded_fresh = rivals().rival_on("brothel_3");
    REQUIRE(loaded_fresh);
    CHECK(loaded_fresh->m_GiftWeeks.empty());
}
