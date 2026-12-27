/*
 * Tests for stage R2 of the rebuild: the class and the equipment of a brothel, the standard of the rooms, and the
 * customers who cannot pay (see CHANGES.md and the study of the brothel's class and equipment).
 */

#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "Audience.h"
#include "CustomerDebts.h"
#include "Establishment.h"
#include "Law.h"
#include "SaveFormat.h"
#include "scripting.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cGirls.h"
#include "cGold.h"
#include "cRng.h"
#include "Constants.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cCustomers.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"

using namespace establishment;

namespace {
    void set_gold(long amount) {
        g_Game->gold().misc_debit(g_Game->gold().ival());
        g_Game->gold().misc_credit(amount);
    }

    std::shared_ptr<sGirl> healthy_girl() {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        return girl;
    }

    /// A brothel whose weekly recovery the test can call.
    class cOpenBrothel : public sBrothel {
    public:
        using cBuilding::end_of_week_update;
    };
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the class of a brothel
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("brothel class: each class has its clientele, and the town's week moves it a little") {
    int poor = 0, middle = 0, rich = 0;
    clientele(EClass::DIVE, 25, poor, middle, rich);
    CHECK(poor == 70);
    CHECK(middle == 25);
    CHECK(rich == 5);
    clientele(EClass::TOWNHOUSE, 25, poor, middle, rich);
    CHECK(poor == 30);
    CHECK(middle == 60);
    CHECK(rich == 10);
    clientele(EClass::SALON, 25, poor, middle, rich);
    CHECK(poor == 0);
    CHECK(middle == 40);
    CHECK(rich == 60);

    // a rich week: ten points more rich, from the poorest who come
    clientele(EClass::DIVE, 40, poor, middle, rich);
    CHECK(poor == 60);
    CHECK(rich == 15);
    clientele(EClass::SALON, 40, poor, middle, rich);
    CHECK(poor == 0);
    CHECK(middle == 30);
    CHECK(rich == 70);
    // a poor week: ten points fewer rich, to the poorest who come
    clientele(EClass::DIVE, 10, poor, middle, rich);
    CHECK(poor == 75);
    CHECK(rich == 0);
    clientele(EClass::SALON, 10, poor, middle, rich);
    CHECK(poor == 0);
    CHECK(middle == 50);
    CHECK(rich == 50);

    for (int c = 0; c < NUM_CLASSES; ++c) {
        for (int town = 0; town <= 50; town += 5) {
            CAPTURE(c);
            CAPTURE(town);
            clientele(static_cast<EClass>(c), town, poor, middle, rich);
            CHECK(poor + middle + rich == 100);
            CHECK(poor >= 0);
            CHECK(middle >= 0);
            CHECK(rich >= 0);
        }
    }
}

TEST_CASE("brothel class: no poor customer comes to a salon, and the customers carry real money") {
    test_game::sHeadlessGame game;
    cBuilding& brothel = *game.brothel;
    auto count = [&](EClass c) {
        brothel.set_brothel_class(c);
        std::array<int, 3> classes{};
        for (int i = 0; i < 2000; ++i) {
            sCustomer customer = g_Game->customers().GetCustomer(brothel);
            REQUIRE(customer.m_Class >= 1);
            REQUIRE(customer.m_Class <= 3);
            ++classes[customer.m_Class - 1];
            const int money = customer.m_Money / std::max(1, customer.m_Amount);
            if (customer.m_Class == 3) {
                CHECK(money >= 30);
                CHECK(money < 180);
            } else if (customer.m_Class == 2) {
                CHECK(money >= 90);
                CHECK(money < 390);
            } else {
                CHECK(money >= 600);
            }
        }
        return classes;
    };
    auto dive = count(EClass::DIVE);
    auto salon = count(EClass::SALON);
    MESSAGE("dive: ", dive[0], " rich, ", dive[1], " middle class, ", dive[2], " poor; salon: ", salon[0], " rich, ",
            salon[1], " middle class, ", salon[2], " poor");
    CHECK(salon[2] == 0);
    CHECK(salon[0] > 1000);
    // a dive in the town's richest week expects 1200 poor and 300 rich, so the limits leave room for chance
    CHECK(dive[2] > 1100);
    CHECK(dive[0] < 400);
}

TEST_CASE("brothel class: a better house pays more for a girl of its grade, a quarter less for each grade below") {
    CHECK(grade_of(0) == 0);
    CHECK(grade_of(39) == 0);
    CHECK(grade_of(40) == 1);
    CHECK(grade_of(70) == 2);
    CHECK(grade_of(99) == 2);
    CHECK(grade_of(100) == 3);
    CHECK(grade_of(145) == 4);
    CHECK(grade_of(185) == 5);
    CHECK(grade_of(245) == 6);
    CHECK(grade_of(350) == 7);
    CHECK(std::string(grade_letter(2)) == "D");
    CHECK(std::string(grade_letter(3)) == "C");

    // the dive takes any girl
    CHECK(grade_factor(EClass::DIVE, 0) == doctest::Approx(1.0));
    // the townhouse wants D
    CHECK(grade_factor(EClass::TOWNHOUSE, 70) == doctest::Approx(1.0));
    CHECK(grade_factor(EClass::TOWNHOUSE, 50) == doctest::Approx(0.75));
    CHECK(grade_factor(EClass::TOWNHOUSE, 10) == doctest::Approx(0.5));
    // the salon wants C
    CHECK(grade_factor(EClass::SALON, 300) == doctest::Approx(1.0));
    CHECK(grade_factor(EClass::SALON, 100) == doctest::Approx(1.0));
    CHECK(grade_factor(EClass::SALON, 80) == doctest::Approx(0.75));
    CHECK(grade_factor(EClass::SALON, 50) == doctest::Approx(0.5));
    CHECK(grade_factor(EClass::SALON, 0) == doctest::Approx(0.25));

    // the guests of a better house pay more for a girl of its grade, and only the discount for one below it
    CHECK(price_factor(EClass::DIVE, 300) == doctest::Approx(1.0));
    CHECK(price_factor(EClass::TOWNHOUSE, 70) == doctest::Approx(1.15));
    CHECK(price_factor(EClass::TOWNHOUSE, 50) == doctest::Approx(0.75));
    CHECK(price_factor(EClass::SALON, 100) == doctest::Approx(1.3));
    CHECK(price_factor(EClass::SALON, 80) == doctest::Approx(0.75));
}

TEST_CASE("brothel class: the licence is bought once, needs the equipment, and a step down loses it") {
    test_game::sHeadlessGame game;
    cBuilding& brothel = *game.brothel;
    CHECK(brothel.brothel_class() == EClass::DIVE);

    // the townhouse needs baths
    set_gold(100000);
    CHECK(why_not_upgrade(brothel).find("Baths") != std::string::npos);
    CHECK_FALSE(upgrade(brothel));
    CHECK(g_Game->gold().ival() == 100000);

    set_gold(3999);
    CHECK(why_not_buy(brothel, BATHS).find("4000") != std::string::npos);
    CHECK_FALSE(buy_equipment(brothel, BATHS));
    set_gold(4000);
    CHECK(buy_equipment(brothel, BATHS));
    CHECK(brothel.has_equipment(BATHS));
    CHECK_FALSE(brothel.has_equipment(PARLOURS));
    CHECK(g_Game->gold().ival() == 0);
    set_gold(100000);
    CHECK(why_not_buy(brothel, BATHS).find("already") != std::string::npos);
    CHECK_FALSE(buy_equipment(brothel, BATHS));

    // the licence
    set_gold(7999);
    CHECK(why_not_upgrade(brothel).find("8000") != std::string::npos);
    CHECK_FALSE(upgrade(brothel));
    set_gold(8000);
    CHECK(upgrade(brothel));
    CHECK(brothel.brothel_class() == EClass::TOWNHOUSE);
    CHECK(g_Game->gold().ival() == 0);

    // the salon needs private parlours
    set_gold(31000);
    CHECK(why_not_upgrade(brothel).find("Private Parlours") != std::string::npos);
    CHECK(buy_equipment(brothel, PARLOURS));
    CHECK(refinement_share(brothel) == doctest::Approx(0.5));
    CHECK(upgrade(brothel));
    CHECK(brothel.brothel_class() == EClass::SALON);
    CHECK(g_Game->gold().ival() == 0);
    set_gold(100000);
    CHECK_FALSE(why_not_upgrade(brothel).empty());
    CHECK_FALSE(upgrade(brothel));

    // a step down keeps the equipment; rising again costs the licence again
    CHECK(downgrade(brothel));
    CHECK(brothel.brothel_class() == EClass::TOWNHOUSE);
    CHECK(brothel.has_equipment(BATHS));
    CHECK(brothel.has_equipment(PARLOURS));
    CHECK(upgrade(brothel));
    CHECK(g_Game->gold().ival() == 100000 - class_data(EClass::SALON).Licence);
    CHECK(downgrade(brothel));
    CHECK(downgrade(brothel));
    CHECK_FALSE(downgrade(brothel));
    CHECK(brothel.brothel_class() == EClass::DIVE);

    // only a brothel has a class
    cBuilding* house = g_Game->buildings().building_with_type(BuildingType::HOUSE, 0);
    REQUIRE(house);
    CHECK(why_not_upgrade(*house).find("Only a brothel") != std::string::npos);
    CHECK_FALSE(upgrade(*house));
    CHECK_FALSE(buy_equipment(*house, BATHS));
    CHECK(g_Game->gold().ival() == 100000 - class_data(EClass::SALON).Licence);
}

TEST_CASE("brothel class: a conviction drops the brothel of the highest class a step") {
    test_game::sHeadlessGame game;
    CHECK(court_sentence().empty());

    auto& second = g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new sBrothel()));
    second.set_name("Velvet Rooms");
    game.brothel->set_brothel_class(EClass::TOWNHOUSE);
    second.set_brothel_class(EClass::SALON);
    second.add_equipment(PARLOURS);
    const std::string text = court_sentence();
    CHECK(text.find("Velvet Rooms") != std::string::npos);
    CHECK(text.find("Townhouse") != std::string::npos);
    CHECK(second.brothel_class() == EClass::TOWNHOUSE);
    CHECK(second.has_equipment(PARLOURS));
    CHECK(game.brothel->brothel_class() == EClass::TOWNHOUSE);

    // the court's sentence says so; a bribed judge who looks away does not
    cPlayer& player = g_Game->player();
    player.suspicion(90 - player.suspicion());
    set_gold(100000);
    const std::string sentence = law::sentence(law::ACCEPT_SENTENCE);
    CHECK(sentence.find("court convicted") != std::string::npos);
    const int dives = (game.brothel->brothel_class() == EClass::DIVE) + (second.brothel_class() == EClass::DIVE);
    CHECK(dives == 1);
}

TEST_CASE("brothel class: the class, the equipment and the rooms are saved with the building") {
    test_game::sHeadlessGame game;
    cBuilding& brothel = *game.brothel;
    brothel.set_brothel_class(EClass::SALON);
    brothel.add_equipment(BATHS);
    brothel.add_equipment(PARLOURS);
    brothel.set_rooms_standard(ERooms::COSY);

    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("Brothel");
    doc.InsertFirstChild(el);
    brothel.save_settings_xml(*el);
    sBrothel loaded;
    loaded.load_settings_xml(*el);
    CHECK(loaded.brothel_class() == EClass::SALON);
    CHECK(loaded.has_equipment(BATHS));
    CHECK(loaded.has_equipment(PARLOURS));
    CHECK(loaded.rooms_standard() == ERooms::COSY);

    // a broken save loads within the limits; an old one as a dive with plain rooms
    el->SetAttribute("Class", 7);
    el->SetAttribute("Equipment", 255);
    el->SetAttribute("RoomsStandard", -2);
    loaded.load_settings_xml(*el);
    CHECK(loaded.brothel_class() == EClass::SALON);
    CHECK(loaded.has_equipment(ALL_EQUIPMENT));
    CHECK(loaded.rooms_standard() == ERooms::PLAIN);
    el->DeleteAttribute("Class");
    el->DeleteAttribute("Equipment");
    el->DeleteAttribute("RoomsStandard");
    loaded.load_settings_xml(*el);
    CHECK(loaded.brothel_class() == EClass::DIVE);
    CHECK_FALSE(loaded.has_equipment(BATHS));
    CHECK(loaded.rooms_standard() == ERooms::PLAIN);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the equipment and the rooms
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("baths: the girls recover 8 health and 8 tiredness more a week") {
    test_game::sHeadlessGame game;
    auto& plain = static_cast<cOpenBrothel&>(
            g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new cOpenBrothel())));
    auto& bathing = static_cast<cOpenBrothel&>(
            g_Game->buildings().AddBuilding(std::unique_ptr<cBuilding>(new cOpenBrothel())));
    plain.m_NumRooms = bathing.m_NumRooms = 10;
    bathing.add_equipment(BATHS);
    auto a = healthy_girl();
    auto b = healthy_girl();
    for (auto& girl : {a, b}) {
        girl->set_stat(STAT_HEALTH, 50);
        girl->set_stat(STAT_TIREDNESS, 50);
    }
    plain.add_girl(a);
    bathing.add_girl(b);
    plain.end_of_week_update(*a);
    bathing.end_of_week_update(*b);
    CHECK(b->health() - a->health() == BATH_HEALTH);
    CHECK(a->tiredness() - b->tiredness() == BATH_TIREDNESS);
}

TEST_CASE("rooms: the standard caps the accommodation, and a refit goes one step up for each room") {
    CHECK(rooms_for(0) == ERooms::PLAIN);
    CHECK(rooms_for(5) == ERooms::PLAIN);
    CHECK(rooms_for(6) == ERooms::COSY);
    CHECK(rooms_for(7) == ERooms::COSY);
    CHECK(rooms_for(8) == ERooms::LUXURY);
    CHECK(rooms_for(9) == ERooms::LUXURY);

    CHECK(room_price_factor(0) == doctest::Approx(1.0));
    CHECK(room_price_factor(3) == doctest::Approx(1.0));
    CHECK(room_price_factor(4) == doctest::Approx(1.1));
    CHECK(room_price_factor(5) == doctest::Approx(1.1));
    CHECK(room_price_factor(7) == doctest::Approx(1.2));
    CHECK(room_price_factor(9) == doctest::Approx(1.3));

    test_game::sHeadlessGame game;
    cBuilding& brothel = *game.brothel;
    REQUIRE(brothel.m_NumRooms == 20);
    CHECK(brothel.rooms_standard() == ERooms::PLAIN);
    CHECK(brothel.max_accommodation() == 5);
    CHECK(refit_cost(brothel) == 20 * 200);
    CHECK(room_extra_cost(brothel) == 0);

    // a girl cannot live better than the rooms allow
    auto girl = healthy_girl();
    girl->m_AccLevel = 9;
    brothel.add_girl(girl);
    CHECK(girl->m_AccLevel == 5);
    CHECK(allowed_accommodation(*girl, 7) == 5);
    CHECK(allowed_accommodation(*girl, 2) == 2);
    CHECK(cGirls::AccommodationCost(*girl) == 15 + 10 * 6);

    set_gold(3999);
    CHECK_FALSE(why_not_refit(brothel).empty());
    CHECK_FALSE(refit_rooms(brothel));
    set_gold(4000);
    CHECK(refit_rooms(brothel));
    CHECK(g_Game->gold().ival() == 0);
    CHECK(brothel.rooms_standard() == ERooms::COSY);
    CHECK(brothel.max_accommodation() == 7);
    CHECK(allowed_accommodation(*girl, 9) == 7);
    CHECK(room_extra_cost(brothel) == 200);
    CHECK(refit_cost(brothel) == 20 * 600);

    set_gold(12000);
    CHECK(refit_rooms(brothel));
    CHECK(brothel.rooms_standard() == ERooms::LUXURY);
    CHECK(brothel.max_accommodation() == 9);
    CHECK(room_extra_cost(brothel) == 800);
    CHECK(refit_cost(brothel) == 0);
    set_gold(100000);
    CHECK(why_not_refit(brothel).find("already") != std::string::npos);
    CHECK_FALSE(refit_rooms(brothel));

    // a girl who moves to a building with plainer rooms moves to a plainer room
    girl->m_AccLevel = 9;
    cBuilding* house = g_Game->buildings().building_with_type(BuildingType::HOUSE, 0);
    REQUIRE(house);
    brothel.remove_girl(girl.get());
    house->add_girl(girl);
    CHECK(girl->m_AccLevel == 5);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the customers who cannot pay
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("customer debts: a note is for the missing gold and half again; most pay, the rest are due in four weeks") {
    test_game::sHeadlessGame game;
    sDebtBook& book = g_Game->debt_book();
    CHECK(book.add(3, 0, "Test Brothel") == 0);
    CHECK(book.count() == 0);
    CHECK(book.add(3, 100, "Test Brothel") == 150);
    CHECK(book.count() == 1);
    CHECK(book.total() == 150);
    CHECK_FALSE(book.Debtors.front().Who.empty());

    // a thousand poor debtors: a quarter pays each week
    book.Debtors.clear();
    for (int i = 0; i < 1000; ++i) book.add(3, 100, "Test Brothel");
    // what they pay is the brothel's income of the week
    int income = g_Game->gold().total_income();
    auto report = book.week_end();
    const int paid = 1000 - book.count();
    MESSAGE("poor debtors who paid in the first week: ", paid, " of 1000");
    CHECK(paid > 190);
    CHECK(paid < 310);
    CHECK(g_Game->gold().total_income() - income == paid * 150);
    REQUIRE_FALSE(report.empty());
    CHECK(report.front().find("paid") != std::string::npos);
    CHECK_FALSE(book.HasPending);

    // four weeks after the note, those who did not pay are due: the biggest for the player, the rest sold for half.
    // The debtor waits in the house; the headless player answers with the first choice, selling the note. The big debtor may have
    // paid (a quarter of the time); try again until he has not.
    bool big_note = false;
    for (int attempt = 0; attempt < 20 && !big_note; ++attempt) {
        book.Debtors.clear();
        for (int i = 0; i < 100; ++i) book.add(3, 100, "Test Brothel");
        book.add(3, 400, "Test Brothel");
        for (auto& debtor : book.Debtors) debtor.Weeks = customer_debts::DUE_WEEKS - 1;
        set_gold(0);
        income = g_Game->gold().total_income();
        game.sink->messages.clear();
        report = book.week_end();
        g_Game->audiences().receive_all();
        CHECK(book.Debtors.empty());
        CHECK_FALSE(book.HasPending);
        big_note = game.sink->has_message_containing("owes you 600 gold");
    }
    REQUIRE(big_note);
    CHECK(game.sink->has_message_containing("moneylender buys the note"));
    bool sold = false;
    for (auto& line : report) sold = sold || line.find("moneylender bought") != std::string::npos;
    CHECK(sold);
    // the paid notes in full (150) and the others for half (75) are the week's income; the player sells the big
    // one for half (300) right away
    CHECK(g_Game->gold().total_income() - income >= 50 * 75);
    CHECK((g_Game->gold().total_income() - income) % 75 == 0);
    CHECK(g_Game->gold().ival() == 300);
}

TEST_CASE("customer debts: the player sells the note, sends a gang, takes the daughter or forgives") {
    test_game::sHeadlessGame game;
    sDebtBook& book = g_Game->debt_book();
    cPlayer& player = g_Game->player();
    auto pend = [&](int amount) {
        book.Pending = sDebtor{"a docker", 3, amount, 4, "Test Brothel"};
        book.HasPending = true;
    };

    // selling
    pend(300);
    set_gold(0);
    CHECK(book.resolve(customer_debts::SELL).find("150 gold") != std::string::npos);
    CHECK(g_Game->gold().ival() == 150);
    CHECK_FALSE(book.HasPending);
    CHECK(book.resolve(customer_debts::SELL).empty());

    // no gang to send, no daughter for a small debt: the note is sold
    pend(200);
    CHECK_FALSE(book.can_collect());
    CHECK_FALSE(book.can_take_daughter());
    set_gold(0);
    book.resolve(customer_debts::COLLECT);
    CHECK(g_Game->gold().ival() == 100);
    pend(200);
    set_gold(0);
    book.resolve(customer_debts::DAUGHTER);
    CHECK(g_Game->gold().ival() == 100);

    // a gang finds the gold if he has it, and the guard notices
    auto gang = std::make_unique<sGang>("The Red Fist");
    gang->m_Num = 10;
    g_Game->gang_manager().AddGang(std::move(gang));
    int found = 0;
    for (int i = 0; i < 200; ++i) {
        pend(200);
        book.Pending.HasGold = i % 2 == 0;      // decided when the note is past due
        REQUIRE(book.can_collect());
        set_gold(0);
        player.suspicion(-player.suspicion());
        book.resolve(customer_debts::COLLECT);
        CHECK(player.suspicion() == customer_debts::COLLECT_SUSPICION);
        if (g_Game->gold().ival() == 200) ++found;
        else CHECK(g_Game->gold().ival() == 0);
    }
    CHECK(found == 100);

    // a big debt: his daughter, a debt slave with papers, goes to the house
    pend(300);
    REQUIRE(book.can_take_daughter());
    player.suspicion(-player.suspicion());
    auto& house = *g_Game->buildings().building_with_type(BuildingType::HOUSE);
    REQUIRE(house.num_girls() == 0);
    const std::string text = book.resolve(customer_debts::DAUGHTER);
    CHECK(text.find("debt slave") != std::string::npos);
    REQUIRE(house.num_girls() == 1);
    sGirl* daughter = house.girls().get_girl(0);
    REQUIRE(daughter);
    CHECK(daughter->is_slave());
    CHECK(daughter->m_SlaveOrigin == ESlaveOrigin::DEBT);
    CHECK(player.suspicion() == customer_debts::DAUGHTER_SUSPICION);

    // forgiving
    pend(300);
    const int disposition = player.disposition();
    set_gold(0);
    book.resolve(customer_debts::FORGIVE);
    CHECK(player.disposition() > disposition);
    CHECK(g_Game->gold().ival() == 0);

    // a debtor nobody received: the note goes to the moneylender with the next week
    pend(300);
    set_gold(0);
    book.week_end();
    CHECK_FALSE(book.HasPending);
    CHECK(g_Game->gold().ival() == 150);
}

TEST_CASE("customer debts: the notes are saved") {
    sDebtBook book;
    book.Debtors.push_back(sDebtor{"a baker", 2, 240, 2, "Test Brothel"});
    book.Debtors.push_back(sDebtor{"a sailor", 3, 90, 0, "Other"});
    book.Pending = sDebtor{"a young lord", 1, 900, 4, "Test Brothel"};
    book.HasPending = true;

    tinyxml2::XMLDocument doc;
    auto* el = doc.NewElement("DebtBook");
    doc.InsertFirstChild(el);
    book.save(*el);
    sDebtBook loaded;
    loaded.load(el);
    REQUIRE(loaded.Debtors.size() == 2);
    CHECK(loaded.Debtors[0].Who == "a baker");
    CHECK(loaded.Debtors[0].Class == 2);
    CHECK(loaded.Debtors[0].Amount == 240);
    CHECK(loaded.Debtors[0].Weeks == 2);
    CHECK(loaded.Debtors[1].Building == "Other");
    REQUIRE(loaded.HasPending);
    CHECK(loaded.Pending.Who == "a young lord");
    CHECK(loaded.total() == 240 + 90 + 900);
    loaded.load(nullptr);
    CHECK(loaded.count() == 0);
}

TEST_CASE("customer debts: in a dive many customers cannot pay for a famous girl; in a salon nearly all can") {
    constexpr int WEEKS = 10;
    auto run = [](EClass c) {
        g_Dice.seed(4099u);
        test_game::sHeadlessGame game;
        cBuilding& brothel = *game.brothel;
        brothel.set_brothel_class(c);
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        REQUIRE(girl);
        g_Game->girl_pool().TakeGirl(girl.get());
        for (auto stat : {STAT_BEAUTY, STAT_CHARISMA, STAT_FAME, STAT_CONSTITUTION, STAT_OBEDIENCE, STAT_REFINEMENT,
                          STAT_CONFIDENCE, STAT_INTELLIGENCE}) {
            girl->set_stat(stat, 100);
        }
        for (int skill = 0; skill < NUM_SKILLS; ++skill) girl->set_skill(static_cast<SKILLS>(skill), 100);
        girl->set_stat(STAT_PCLOVE, 50);
        auto* her = girl.get();
        brothel.add_girl(girl);
        her->m_DayJob = her->m_NightJob = JOB_WHOREBROTHEL;
        int too_poor = 0, served = 0;
        // the customers must not depend on how many random numbers making the girl took (she draws names only when
        // an earlier test loaded the name lists)
        g_Dice.seed(4099u);
        for (int week = 0; week < WEEKS; ++week) {
            her->set_stat(STAT_HEALTH, 100);
            her->set_stat(STAT_TIREDNESS, 0);
            g_Game->NextWeek();
            scripting::answer_headless_dialogs();
            too_poor += brothel.m_PriceTooHigh;
            for (int k = 0; k < 3; ++k) served += brothel.m_ServedByClass[k];
        }
        return std::make_pair(too_poor, served);
    };
    auto dive = run(EClass::DIVE);
    auto salon = run(EClass::SALON);
    MESSAGE("a famous girl in ", WEEKS, " weeks: in a dive ", dive.first, " could not pay and ", dive.second,
            " were served; in a salon ", salon.first, " could not pay and ", salon.second, " were served");
    // the share of the customers who could not pay; over ten seeds it was 26-50 % in a dive and 0-13 % in a salon
    auto share = [](std::pair<int, int> r) { return static_cast<double>(r.first) / std::max(1, r.first + r.second); };
    CHECK(share(dive) > 0.2);
    CHECK(share(salon) < share(dive) / 2);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       old saves
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("save format 5: brothels become dives, and the rooms fit the girls who live in them") {
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertFirstChild(root);
    root->SetAttribute("SaveFormat", 4);
    auto* buildings = doc.NewElement("Buildings");
    root->InsertEndChild(buildings);
    auto add = [&](const char* type, const char* name, std::vector<int> levels) {
        auto* building = doc.NewElement(type);
        building->SetAttribute("Name", name);
        auto* girls = doc.NewElement("Girls");
        building->InsertEndChild(girls);
        for (int level : levels) {
            auto* girl = doc.NewElement("Girl");
            girl->SetAttribute("AccLevel", level);
            girls->InsertEndChild(girl);
        }
        buildings->InsertEndChild(building);
        return building;
    };
    auto* rose = add("Brothel", "The Rose", {1, 8, 3});
    auto* lily = add("Brothel", "The Lily", {2, 4});
    auto* house = add("House", "Your House", {7});

    auto report = save_format::upgrade(*root);
    CHECK(report.From == 4);
    CHECK(root->IntAttribute("SaveFormat") == save_format::CURRENT);
    CHECK(rose->IntAttribute("RoomsStandard", 0) == static_cast<int>(ERooms::LUXURY));
    CHECK_FALSE(lily->Attribute("RoomsStandard"));
    CHECK(house->IntAttribute("RoomsStandard", 0) == static_cast<int>(ERooms::COSY));
    CHECK_FALSE(rose->Attribute("Class"));
    // and (stage 3a) the rivals on the map, and the household
    REQUIRE(report.Notes.size() == 4);
    CHECK(report.Notes[0].find("yours are dives") != std::string::npos);
    CHECK(report.Notes[1].find("The Rose") != std::string::npos);
    CHECK(report.Notes[1].find("Your House") != std::string::npos);
    CHECK(report.Notes[1].find("The Lily") == std::string::npos);
    CHECK(report.Notes[2].find("brothel street") != std::string::npos);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       measurement
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    void add_worker(cBuilding& building, JOBS job, int accommodation) {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        REQUIRE(girl);
        g_Game->girl_pool().TakeGirl(girl.get());
        girl->set_stat(STAT_OBEDIENCE, 80);
        girl->set_stat(STAT_PCLOVE, 30);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_slave();
        girl->m_AccLevel = accommodation;
        auto* her = girl.get();
        building.add_girl(girl);
        her->m_DayJob = her->m_NightJob = job;
    }
}

// Measured for the study (48 runs, 30 weeks): against the brothel of stage 2c (991 / 1629 / 2272 / 3485 gold a week in
// weeks 5 / 10 / 15 / 30), a dive earns 6% less at the start and a fifth less from week 10, a townhouse as much and a
// noble salon a fifth more.
TEST_CASE("measure the income of a staffed brothel of each class" * doctest::skip()) {
    constexpr int RUNS = 16;
    constexpr int WEEKS = 30;
    for (int c = 0; c < NUM_CLASSES; ++c) {
        double income[WEEKS] = {};
        double too_poor[WEEKS] = {};
        double debtors[WEEKS] = {};
        for (int run = 0; run < RUNS; ++run) {
            g_Dice.seed(7919u * (run + 1));
            test_game::sHeadlessGame game;
            cBuilding& brothel = *game.brothel;
            for (int i = 0; i < 4; ++i) add_worker(brothel, JOB_WHOREBROTHEL, 1);
            add_worker(brothel, JOB_MASSEUSE, 1);
            add_worker(brothel, JOB_BROTHELSTRIPPER, 1);
            add_worker(brothel, JOB_BROTHELBARMAID, 1);
            add_worker(brothel, JOB_CLEANING, 1);
            add_worker(brothel, JOB_CLEANING, 1);
            brothel.set_brothel_class(static_cast<EClass>(c));
            for (int week = 0; week < WEEKS; ++week) {
                brothel.girls().apply([](sGirl& girl) {
                    girl.set_stat(STAT_HEALTH, 100);
                    girl.set_stat(STAT_TIREDNESS, 0);
                });
                g_Game->NextWeek();
                scripting::answer_headless_dialogs();
                income[week] += brothel.m_Finance.total_income() / RUNS;
                too_poor[week] += double(brothel.m_PriceTooHigh) / RUNS;
                debtors[week] += double(brothel.m_NewDebtors) / RUNS;
            }
        }
        std::printf("%s\nweek\tincome\ttoo poor\tdebtors\n", class_data(static_cast<EClass>(c)).Name);
        for (int week : {4, 9, 14, 29}) {
            std::printf("%d\t%.0f\t%.1f\t%.1f\n", week + 1, income[week], too_poor[week], debtors[week]);
        }
    }
}
