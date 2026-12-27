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

// What ties the buildings together (stage 3 of the changes to the buildings, December 2026): the girls eat what the farm
// grows, the workshop dresses the theatre, the brothel and the arena, the shop sells beasts, and the player sees who can
// stand two shifts and what each building gives the others.

#include "doctest.h"
#include "HeadlessTestGame.h"
#include <memory>
#include <tinyxml2.h>
#include "BuildingLinks.h"
#include "IGame.h"
#include "Kitchen.h"
#include "Outfits.h"
#include "Produce.h"
#include "Stamina.h"
#include "Theatre.h"
#include "cGold.h"
#include "cInventory.h"
#include "cRng.h"
#include "cShop.h"
#include "sStorage.h"
#include "buildings/AutoRest.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "buildings/theatre/cTheatre.h"
#include "character/cCustomers.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "jobs/sGirlShiftData.h"

extern cRng g_Dice;

namespace {
    cBuilding& add_building(BuildingType type) {
        g_Game->gold().misc_credit(50000);
        return g_Game->buildings().AddBuilding(BrothelCreationData{20, "x", type});
    }

    std::shared_ptr<sGirl> add_worker(cBuilding& building, JOBS day, JOBS night, int level = 80) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Mira", "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE, STAT_INTELLIGENCE, STAT_CONSTITUTION,
                           STAT_CHARISMA, STAT_STRENGTH, STAT_CONFIDENCE}) girl->set_stat(stat, 90);
        girl->set_stat(STAT_TIREDNESS, 0);
        building.add_girl(girl);
        girl->m_DayJob = day;
        girl->m_NightJob = night;
        return girl;
    }

    std::shared_ptr<sGirl> add_worker(cBuilding& building, JOBS job) { return add_worker(building, job, job); }

    bool says(const cEvents& events, const std::string& text) {
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(text) != std::string::npos) return true;
        }
        return false;
    }

    /// Saves one building and loads it into another.
    void copy(const cBuilding& from, cBuilding& to) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("Building");
        doc.InsertFirstChild(el);
        from.save_xml(*el);
        to.load_xml(*el);
    }

    void empty_store() {
        g_Game->storage().add_to_food(-g_Game->storage().food());
        g_Game->storage().add_to_beasts(-g_Game->storage().beasts());
    }

    int gold() { return g_Game->gold().ival(); }
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the girls eat
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("kitchen: without a farm each girl costs ten gold a week, paid by her building") {
    test_game::sHeadlessGame game;
    empty_store();
    auto& school = add_building(BuildingType::SCHOOL);
    for (int i = 0; i < 3; ++i) add_worker(*game.brothel, JOB_RESTING);
    add_worker(school, JOB_RESTING);
    CHECK(kitchen::eaters() == 4);
    CHECK(kitchen::need() == 4 * kitchen::RATION);
    kitchen::week();
    CHECK(game.brothel->m_FoodCost == 3 * kitchen::PRICE);
    CHECK(school.m_FoodCost == kitchen::PRICE);
    CHECK(game.brothel->m_FoodEaten == 0);
    CHECK(game.brothel->m_Finance.total_profit() == -(3 * kitchen::PRICE));
}

TEST_CASE("kitchen: the dead, the undead, spirits and machines do not eat") {
    test_game::sHeadlessGame game;
    auto girl = add_worker(*game.brothel, JOB_RESTING);
    CHECK(kitchen::eats(*girl));
    SUBCASE("dead") { girl->set_stat(STAT_HEALTH, 0); REQUIRE(girl->is_dead()); }
    SUBCASE("a zombie") { girl->gain_trait(traits::ZOMBIE); }
    SUBCASE("a spirit") { girl->gain_trait(traits::INCORPOREAL); }
    SUBCASE("a patron's mistress eats at his table") { girl->m_DayJob = girl->m_NightJob = JOB_PATRONMISTRESS; }
    CHECK_FALSE(kitchen::eats(*girl));
    CHECK(kitchen::need() == 0);
    kitchen::week();
    CHECK(game.brothel->m_FoodCost == 0);
}

TEST_CASE("kitchen: the girls eat from the farm first, the rest is bought, and the farm says what it saved") {
    test_game::sHeadlessGame game;
    empty_store();
    auto& farm = add_building(BuildingType::FARM);
    for (int i = 0; i < 5; ++i) add_worker(*game.brothel, JOB_RESTING);
    add_worker(farm, JOB_RESTING);
    REQUIRE(kitchen::need() == 6 * kitchen::RATION);

    SUBCASE("enough for all") {
        g_Game->storage().add_to_food(1000);
        produce::store(farm, produce::FOOD, 1000);
        const long goods = farm.goods_worth();
        kitchen::week();
        CHECK(g_Game->storage().food() == 2000 - 480);
        CHECK(farm.m_FoodEaten == 480);
        CHECK(farm.m_Produce[produce::FOOD] == 520);
        CHECK(game.brothel->m_FoodCost == 0);
        // what the girls ate counts for the farm, at what it would have cost
        CHECK(farm.own_use_worth() == 60);
        CHECK(farm.goods_worth() == goods - produce::worth(produce::FOOD, 480) + 60);
        CHECK(says(farm.m_Events, "Your 6 girls ate 480 food from your store this week. That saved you 60 gold."));
        CHECK(links::last_week(farm) == "It fed 6 girls last week and saved you 60 gold.");
    }
    SUBCASE("enough for two") {
        produce::store(farm, produce::FOOD, 2 * kitchen::RATION);
        kitchen::week();
        CHECK(g_Game->storage().food() == 0);
        CHECK(farm.m_FoodEaten == 2 * kitchen::RATION);
        CHECK(game.brothel->m_FoodCost + farm.m_FoodCost == 4 * kitchen::PRICE);
        CHECK(says(farm.m_Events, "and the rest was bought in the town"));
    }
}

TEST_CASE("kitchen: a marketer and the automatic sale leave the girls their food") {
    g_Dice.seed(3);
    test_game::sHeadlessGame game;
    empty_store();
    auto& farm = add_building(BuildingType::FARM);
    for (int i = 0; i < 4; ++i) add_worker(*game.brothel, JOB_RESTING);
    auto marketer = add_worker(farm, JOB_MARKETER);
    g_Game->storage().add_to_food(5 * kitchen::RATION);
    SUBCASE("the marketer") {
        g_Game->NextWeek();
        // she sold none of it, so it was all there for them
        CHECK(says(farm.m_Events, "Your 5 girls ate 400 food from your store this week. That saved you 50 gold."));
        CHECK(game.brothel->m_FoodCost == 0);
        CHECK(farm.m_FoodCost == 0);
    }
    SUBCASE("the automatic sale") {
        marketer->m_DayJob = marketer->m_NightJob = JOB_RESTING;
        farm.set_auto_sell(true);
        produce::store(farm, produce::FOOD, 100);
        kitchen::week();
        produce::end_week(farm);
        CHECK(game.brothel->m_FoodCost == 0);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the outfits
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("outfits: a townhouse wants a gown for each whore, the arena armor for each fighter without her own") {
    test_game::sHeadlessGame game;
    auto whore = add_worker(*game.brothel, JOB_RESTING, JOB_WHOREBROTHEL);
    add_worker(*game.brothel, JOB_CLEANING);
    CHECK_FALSE(outfits::wears(*game.brothel));     // a dive
    CHECK(outfits::needed(*game.brothel) == 0);
    CHECK(outfits::factor(*game.brothel) == doctest::Approx(1));
    game.brothel->set_brothel_class(establishment::EClass::TOWNHOUSE);
    CHECK(outfits::wears(*game.brothel));
    CHECK(outfits::needed(*game.brothel) == 1);
    CHECK(outfits::orders(JOB_TAILOR) == 2);        // and one ahead, for the wear
    CHECK(outfits::orders(JOB_BLACKSMITH) == 0);
    outfits::add(*game.brothel, 1);
    CHECK(outfits::factor(*game.brothel) == doctest::Approx(1.1));

    auto& arena = add_building(BuildingType::ARENA);
    auto fighter = add_worker(arena, JOB_FIGHTARENAGIRLS, JOB_RESTING);
    add_worker(arena, JOB_FIGHTBEASTS);
    add_worker(arena, JOB_CITYGUARD);
    CHECK(outfits::needed(arena) == 2);
    CHECK(outfits::orders(JOB_BLACKSMITH) == 3);
    CHECK(outfits::armor_factor(arena, *fighter) == doctest::Approx(1));
    outfits::add(arena, 1);
    CHECK(outfits::armor_factor(arena, *fighter) == doctest::Approx(1.05));
    CHECK_FALSE(outfits::wears(add_building(BuildingType::CASINO)));
}

TEST_CASE("outfits: the tailor works on the orders first, what she began waits for the next shift") {
    test_game::sHeadlessGame game;
    game.brothel->set_brothel_class(establishment::EClass::TOWNHOUSE);
    for (int i = 0; i < 6; ++i) add_worker(*game.brothel, JOB_WHOREBROTHEL);
    auto& workshop = add_building(BuildingType::WORKSHOP);
    add_worker(workshop, JOB_TAILOR);
    REQUIRE(outfits::orders(JOB_TAILOR) == 7);

    const int before = gold();
    int points = 2 * outfits::WORK + 10;
    std::string text;
    CHECK(outfits::work(workshop, JOB_TAILOR, points, text) == 2);
    CHECK(points == 0);
    CHECK(text == "\n2 gowns for Test Brothel");
    CHECK(gold() == before - 2 * outfits::MATERIALS);
    CHECK(outfits::owned(*game.brothel) == 2);
    CHECK(outfits::orders(JOB_TAILOR) == 5);
    CHECK(workshop.own_use_worth() == 2 * outfits::WORTH);

    // ten points are done already
    points = outfits::WORK - 10;
    text.clear();
    CHECK(outfits::work(workshop, JOB_TAILOR, points, text) == 1);
    // all the orders, and the rest of her time is for what she sells
    points = 1000;
    CHECK(outfits::work(workshop, JOB_TAILOR, points, text) == 4);
    CHECK(points == 1000 - 4 * outfits::WORK);
    CHECK(outfits::orders(JOB_TAILOR) == 0);
    CHECK(links::last_week(workshop) == "It made 7 gowns for your other buildings last week.");
    // a smith does not sew
    points = 100;
    CHECK(outfits::work(workshop, JOB_BLACKSMITH, points, text) == 0);
    CHECK(points == 100);
}

TEST_CASE("outfits: no gold for the materials, no outfit, and the work is not lost") {
    test_game::sHeadlessGame game;
    game.brothel->set_brothel_class(establishment::EClass::TOWNHOUSE);
    add_worker(*game.brothel, JOB_WHOREBROTHEL);
    auto& workshop = add_building(BuildingType::WORKSHOP);
    g_Game->gold().misc_debit(gold());
    int points = outfits::WORK;
    std::string text;
    CHECK(outfits::work(workshop, JOB_TAILOR, points, text) == 0);
    CHECK(points == outfits::WORK);
    CHECK(outfits::owned(*game.brothel) == 0);
}

TEST_CASE("outfits: a workshop dresses the townhouse in the week, a building without orders loses nothing") {
    g_Dice.seed(11);
    test_game::sHeadlessGame game;
    game.brothel->set_brothel_class(establishment::EClass::TOWNHOUSE);
    // she is only listed as a whore: no customers come to a test with a resting girl
    for (int i = 0; i < 2; ++i) add_worker(*game.brothel, JOB_WHOREBROTHEL);
    auto& workshop = add_building(BuildingType::WORKSHOP);
    auto tailor = add_worker(workshop, JOB_TAILOR);
    for (int week = 0; week < 4 && workshop.m_OutfitsMade[outfits::GOWN] == 0; ++week) {
        tailor->set_stat(STAT_TIREDNESS, 0);
        g_Game->NextWeek();
    }
    CHECK(workshop.m_OutfitsMade[outfits::GOWN] > 0);
    CHECK(game.brothel->m_Outfits > 0);
    CHECK(workshop.goods_worth() >= workshop.own_use_worth());
    CHECK(says(tailor->GetEvents(), "for Test Brothel"));
}

TEST_CASE("outfits: they are bought in the town only if the player wants it, and they wear out") {
    test_game::sHeadlessGame game;
    auto& arena = add_building(BuildingType::ARENA);
    for (int i = 0; i < 6; ++i) add_worker(arena, JOB_FIGHTARENAGIRLS, JOB_RESTING);
    outfits::week();
    CHECK(outfits::owned(arena) == 0);
    CHECK(arena.m_Finance.total_profit() == 0);

    arena.set_buy_outfits(true);
    outfits::week();
    CHECK(outfits::owned(arena) == 6);
    CHECK(arena.m_Finance.total_profit() == -(7 * outfits::PRICE));
    CHECK(says(arena.m_Events, "Bought in the town: 7 suits of armor for 1120 gold."));
    // one a week for six fighters
    const double had = arena.m_Outfits;
    arena.set_buy_outfits(false);
    outfits::week();
    CHECK(arena.m_Outfits == doctest::Approx(had - 1));
    for (int week = 0; week < 10; ++week) outfits::week();
    CHECK(outfits::owned(arena) == 0);

    // and only as many as he can pay
    g_Game->gold().misc_debit(gold());
    g_Game->gold().misc_credit(2 * outfits::PRICE + 10);
    arena.set_buy_outfits(true);
    outfits::week();
    CHECK(outfits::owned(arena) == 1);
}

TEST_CASE("outfits: a play has a costume for each role, and keeps them until the next one") {
    test_game::sHeadlessGame game;
    auto& theatre = dynamic_cast<sTheatre&>(add_building(BuildingType::THEATRE));
    CHECK(outfits::needed(theatre) == 0);           // no play yet
    REQUIRE(theatre.choose_offer(0));
    const int roles = theatre.next()->Roles;
    CHECK(outfits::needed(theatre) == roles);
    CHECK(outfits::orders(JOB_TAILOR) == roles);
    outfits::add(theatre, roles + 3);
    CHECK(outfits::owned(theatre) == roles);
    CHECK(outfits::orders(JOB_TAILOR) == 0);
    outfits::week();
    CHECK(outfits::owned(theatre) == roles);        // they do not wear out

    auto& other = dynamic_cast<sTheatre&>(add_building(BuildingType::THEATRE));
    copy(theatre, other);
    REQUIRE(other.next());
    CHECK(other.next()->Costumes == roles);
    REQUIRE(theatre.choose_offer(0));
    CHECK(theatre.next()->Costumes == 0);
}

TEST_CASE("outfits: a show in costume is worth ten percent more") {
    theatre::sShowInput in;
    in.Roles = 4;
    in.RoleQuality.assign(4, 50);
    in.LightPoints = in.SetPoints = theatre::crew_need(4, theatre::START_SEATS);
    in.Rehearsed = 100;
    const auto plain = theatre::evaluate_show(in);
    in.Costumes = 1;
    const auto dressed = theatre::evaluate_show(in);
    CHECK(dressed.Strength == doctest::Approx(1.1 * plain.Strength).epsilon(0.02));
    in.Costumes = 0;
    CHECK(theatre::evaluate_show(in).Strength == doctest::Approx(plain.Strength));
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the beasts of the shop
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("beasts: the shop sells five a week for 120 gold each, and only for gold") {
    test_game::sHeadlessGame game;
    empty_store();
    g_Game->shop().RestockShop();
    g_Game->gold().misc_debit(gold());
    CHECK(g_Game->shop().buy_beasts(1) == 0);
    g_Game->gold().misc_credit(2 * cShop::BEAST_PRICE + 50);
    CHECK(g_Game->shop().buy_beasts(5) == 2);
    CHECK(gold() == 50);
    CHECK(g_Game->storage().beasts() == 2);
    g_Game->gold().misc_credit(5000);
    CHECK(g_Game->shop().buy_beasts(100) == 3);
    CHECK(g_Game->shop().beasts() == 0);
    CHECK(g_Game->shop().buy_beasts(1) == 0);
    CHECK(g_Game->shop().buy_beasts(-3) == 0);
    g_Game->shop().RestockShop();
    CHECK(g_Game->shop().beasts() == cShop::BEASTS_PER_WEEK);
}

TEST_CASE("beasts: the arena buys what its fights lack, unless the player forbids it") {
    test_game::sHeadlessGame game;
    empty_store();
    g_Game->shop().RestockShop();
    auto& arena = dynamic_cast<sArena&>(add_building(BuildingType::ARENA));
    for (int i = 0; i < 3; ++i) add_worker(arena, JOB_FIGHTBEASTS, JOB_RESTING);
    CHECK(arena::beasts_needed() == 3);
    g_Game->storage().add_to_beasts(1);
    SUBCASE("allowed, as at the start") {
        CHECK(arena.buy_beasts());
        arena.OnShiftPrepared(false);
        CHECK(g_Game->storage().beasts() == 3);
        CHECK(arena.m_Finance.total_profit() == -(2 * cShop::BEAST_PRICE));
        CHECK(says(arena.m_Events, "bought 2 in the shop for 240 gold"));
        arena.OnShiftPrepared(true);        // nobody fights them at night
        CHECK(g_Game->storage().beasts() == 3);
    }
    SUBCASE("forbidden") {
        arena.set_buy_beasts(false);
        arena.OnShiftPrepared(false);
        CHECK(g_Game->storage().beasts() == 1);
        empty_store();
        CHECK(building_need(arena).find("The shop sells them") != std::string::npos);
        arena.set_buy_beasts(true);
        CHECK(building_need(arena).find("the shop had none left") != std::string::npos);
    }
    CHECK_FALSE(game.brothel->buy_beasts());
}

TEST_CASE("beasts: the texts after a beast fight are not lost") {
    g_Dice.seed(21);
    test_game::sHeadlessGame game;
    empty_store();
    auto& arena = add_building(BuildingType::ARENA);
    auto girl = add_worker(arena, JOB_FIGHTBEASTS, JOB_RESTING);
    girl->set_skill_direct(SKILL_COMBAT, 100);
    g_Game->NextWeek();
    REQUIRE(says(arena.m_Events, "bought 1 in the shop"));
    CHECK(g_Game->storage().beasts() <= 1);
    // one report of the fight, with her name in it and no placeholder left
    CHECK_FALSE(says(girl->GetEvents(), "${"));
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       who can stand two shifts
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("stamina: quiet jobs do not tire, whoring twice a day does, one shift of it is all right") {
    test_game::sHeadlessGame game;
    auto girl = add_worker(*game.brothel, JOB_CLEANING);
    girl->set_stat(STAT_CONSTITUTION, 50);
    auto outlook = stamina::outlook(*girl);
    CHECK(outlook.Verdict == stamina::EVerdict::STANDS);
    CHECK(stamina::advice(*girl).Short == "Stands both");

    girl->m_DayJob = girl->m_NightJob = JOB_WHOREBROTHEL;
    outlook = stamina::outlook(*girl);
    CHECK(outlook.Verdict == stamina::EVerdict::TOO_MUCH);
    CHECK(outlook.Weeks == 1);
    const auto advice = stamina::advice(*girl);
    CHECK(advice.Short == "Rests 1 week in 2");
    CHECK(advice.Long.find("the other") != std::string::npos);

    girl->m_DayJob = JOB_RESTING;
    CHECK(stamina::outlook(*girl).Verdict == stamina::EVerdict::STANDS);
    CHECK(stamina::week(*girl, JOB_RESTING, JOB_WHOREBROTHEL) < stamina::week(*girl, JOB_CLEANING, JOB_WHOREBROTHEL));

    girl->m_NightJob = JOB_RESTING;
    CHECK(stamina::advice(*girl).Short == "Rests");
}

TEST_CASE("stamina: a skilled farmer stands two shifts, a poor one does not; a spirit never tires") {
    test_game::sHeadlessGame game;
    auto& farm = add_building(BuildingType::FARM);
    auto good = add_worker(farm, JOB_FARMER, JOB_FARMER, 100);
    auto poor = add_worker(farm, JOB_FARMER, JOB_FARMER, 5);
    poor->set_stat(STAT_CONSTITUTION, 20);
    CHECK(stamina::week(*good, JOB_FARMER, JOB_FARMER) < stamina::week(*poor, JOB_FARMER, JOB_FARMER));
    CHECK(stamina::outlook(*poor).Verdict != stamina::EVerdict::STANDS);
    poor->gain_trait(traits::INCORPOREAL);
    CHECK(stamina::outlook(*poor).Weeks == 0);
    CHECK(stamina::text(stamina::outlook(*poor)) == "never tired out");
}

TEST_CASE("stamina: what a shift cost her is measured, and replaces the estimate for that job only") {
    test_game::sHeadlessGame game;
    auto girl = add_worker(*game.brothel, JOB_WHOREBROTHEL);
    CHECK(stamina::cost(*girl, JOB_WHOREBROTHEL, false) == doctest::Approx(18));
    auto work = [&](int before, int after, ECheckWorkResult result = ECheckWorkResult::ACCEPTS) {
        sGirlShiftData shift(girl.get(), nullptr, JOB_WHOREBROTHEL);
        shift.TirednessBefore = before;
        shift.Refused = result;
        girl->set_stat(STAT_TIREDNESS, after);
        stamina::record(shift, false);
    };
    work(10, 40);
    CHECK(stamina::cost(*girl, JOB_WHOREBROTHEL, false) == doctest::Approx(30));
    CHECK(stamina::cost(*girl, JOB_WHOREBROTHEL, true) == doctest::Approx(18));
    CHECK(stamina::cost(*girl, JOB_CLEANING, false) == doctest::Approx(0));
    // then it moves slowly
    work(40, 50);
    CHECK(stamina::cost(*girl, JOB_WHOREBROTHEL, false) == doctest::Approx(0.7 * 30 + 0.3 * 10));
    // a shift she refused says nothing, and the end of the scale hides a part
    const double known = stamina::cost(*girl, JOB_WHOREBROTHEL, false);
    work(50, 50, ECheckWorkResult::REFUSES);
    CHECK(stamina::cost(*girl, JOB_WHOREBROTHEL, false) == doctest::Approx(known));
    work(95, 100);
    CHECK(stamina::cost(*girl, JOB_WHOREBROTHEL, false) == doctest::Approx(known));

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Girls");
    doc.InsertFirstChild(root);
    girl->SaveGirlXML(*root);
    sGirl loaded(false);
    REQUIRE(loaded.LoadGirlXML(root->FirstChildElement()));
    CHECK(loaded.m_Tiring[0].Job == JOB_WHOREBROTHEL);
    CHECK(loaded.m_Tiring[0].Change == doctest::Approx(known).epsilon(0.01));
    CHECK(loaded.m_Tiring[1].Job == JOB_UNSET);
}

TEST_CASE("stamina: a girl on her auto rest is judged by the jobs she goes back to") {
    test_game::sHeadlessGame game;
    auto girl = add_worker(*game.brothel, JOB_WHOREBROTHEL);
    game.brothel->set_auto_rest_girls(true);
    girl->set_stat(STAT_TIREDNESS, 90);
    game.brothel->apply_auto_rest();
    REQUIRE(girl->m_DayJob == JOB_RESTING);
    CHECK(stamina::planned(*girl, false) == JOB_WHOREBROTHEL);
    CHECK(stamina::advice(*girl).Short.find("Rests 1 week in") == 0);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       what the buildings give each other
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("links: only the brothels care for the district") {
    for (auto type : {BuildingType::CASINO, BuildingType::THEATRE, BuildingType::ARENA}) CHECK(links::town_guests(type));
    for (auto type : {BuildingType::BROTHEL, BuildingType::FARM, BuildingType::CLINIC, BuildingType::SCHOOL,
                      BuildingType::WORKSHOP, BuildingType::HOUSE}) CHECK_FALSE(links::town_guests(type));
    CHECK(links::earns_text(links::outline(BuildingType::CASINO)) == "900 to 2,300");
    CHECK(links::earns_text(links::outline(BuildingType::CLINIC)) == "Costs 100 to 200");
}

TEST_CASE("links: an empty building says what it could give, a workshop without a tailor what waits for one") {
    test_game::sHeadlessGame game;
    auto& workshop = add_building(BuildingType::WORKSHOP);
    CHECK(links::last_week(workshop) == links::outline(BuildingType::WORKSHOP).Gives);
    add_worker(workshop, JOB_JEWELER);
    CHECK(links::last_week(workshop) == links::outline(BuildingType::WORKSHOP).Gives);
    auto& arena = add_building(BuildingType::ARENA);
    add_worker(arena, JOB_FIGHTARENAGIRLS);
    CHECK(links::last_week(workshop) == "Your buildings wait for 2 suits of armor: it has no blacksmith.");
}

TEST_CASE("links: what the buildings gave last week is counted and saved") {
    test_game::sHeadlessGame game;
    auto& clinic = add_building(BuildingType::CLINIC);
    add_worker(clinic, JOB_NURSE);
    auto tired = add_worker(*game.brothel, JOB_RESTING);
    g_Dice.seed(4);
    tired->set_stat(STAT_TIREDNESS, 100);
    tired->set_stat(STAT_HEALTH, 40);
    g_Game->NextWeek();
    CHECK(clinic.m_Given.Girls >= 1);
    CHECK(clinic.m_Given.Tiredness > 0);
    CHECK(links::last_week(clinic).find("Last week it cared for") == 0);

    clinic.m_Given.Guests = 7;
    clinic.m_Given.Cured = 2;
    auto& other = add_building(BuildingType::CLINIC);
    copy(clinic, other);
    CHECK(other.m_Given.Guests == 7);
    CHECK(other.m_Given.Girls == clinic.m_Given.Girls);
    CHECK(other.m_Given.Tiredness == clinic.m_Given.Tiredness);
    CHECK(other.m_Given.Cured == 2);
    // and a new week starts anew
    clinic.BeginWeek();
    CHECK(clinic.m_Given.Girls == 0);
}

TEST_CASE("links: the settings and the numbers of the week are saved") {
    test_game::sHeadlessGame game;
    auto& arena = add_building(BuildingType::ARENA);
    CHECK(arena.buy_beasts());
    CHECK_FALSE(arena.buy_outfits());
    arena.set_buy_beasts(false);
    arena.set_buy_outfits(true);
    arena.m_Outfits = 2.5;
    arena.m_FoodCost = 40;
    arena.m_FoodEaten = 160;
    arena.m_OutfitsMade[outfits::ARMOR] = 3;
    arena.m_OrderWork[1] = 12;
    auto& other = add_building(BuildingType::ARENA);
    copy(arena, other);
    CHECK_FALSE(other.buy_beasts());
    CHECK(other.buy_outfits());
    CHECK(other.m_Outfits == doctest::Approx(2.5));
    CHECK(other.m_FoodCost == 40);
    CHECK(other.m_FoodEaten == 160);
    CHECK(other.m_OutfitsMade[outfits::ARMOR] == 3);
    CHECK(other.m_OrderWork[1] == 12);
}
