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


// Stage 4 of the arena: the kit of the fighters (ArenaKit.h).

#include "doctest.h"
#include "HeadlessTestGame.h"
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <tinyxml2.h>
#include "ArenaKit.h"
#include "BuildingLinks.h"
#include "Gladiators.h"
#include "League.h"
#include "Outfits.h"
#include "cGirls.h"
#include "cGold.h"
#include "cInventory.h"
#include "cNameList.h"
#include "cRng.h"
#include "IGame.h"
#include "InterfaceProcesses.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/sGirl.h"
#include <SDL.h>
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "widgets/cTextItem.h"
#include "screens/cHud.h"
#include "screens/cScreenKit.h"

extern cRng g_Dice;
extern cNameList g_GirlNameList, g_BoysNameList, g_SurnameList;

namespace {
    using namespace kit;
    using gladiators::EStyle;

    constexpr sWare SWORDS[] = {{WEAPON, DECENT}, {WEAPON, EXCELLENT}, {WEAPON, MASTERLY}};
    constexpr sWare SUITS[] = {{ARMOR, DECENT}, {ARMOR, EXCELLENT}, {ARMOR, MASTERLY}};

    std::shared_ptr<sGirl> woman(int level, const std::string& name) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE,
                           STAT_INTELLIGENCE, STAT_CHARISMA, STAT_BEAUTY}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        return girl;
    }

    cBuilding& new_building(BuildingType type, const std::string& name) {
        g_Game->gold().misc_credit(50000);
        return g_Game->buildings().AddBuilding(BrothelCreationData{20, name, type});
    }

    /// A fighter of the league in this arena.
    std::shared_ptr<sGirl> fighter(cBuilding& arena, EStyle style, double experience, const std::string& name = "Mira", int level = 60) {
        auto girl = woman(level, name);
        girl->m_Gladiator.Style = style;
        girl->m_Gladiator.Experience = experience;
        arena.add_girl(girl);
        girl->m_DayJob = JOB_RESTING;
        girl->m_NightJob = JOB_FIGHTARENAGIRLS;
        return girl;
    }

    std::shared_ptr<sGirl> worker(cBuilding& building, JOBS job, int level = 0) {
        auto girl = woman(level, "Greta");
        building.add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    int gold() { return g_Game->gold().ival(); }
    cArmory& store() { return g_Game->armory(); }

    double total(const sGirl& girl) { return gladiators::strength(girl).total(); }

    sArenaOpponent other(EStyle style, double skills = 60, double experience = 40) {
        sArenaOpponent result;
        result.Name = "Kara Vale";
        result.Style = style;
        result.Skills = skills;
        result.Experience = experience;
        return result;
    }

    /// As if she had been given it for nothing.
    void give(sGirl& girl, sWare ware) {
        g_Game->gold().misc_credit(10000);
        REQUIRE(buy(girl, ware));
    }

    void wear(sGirl& girl, EAccessory accessory) {
        auto& hers = girl.m_Gladiator.Kit;
        hers.Accessory = accessory;
        hers.AccessoryStyle = accessory == GUARD ? girl.m_Gladiator.Style : -1;
        hers.Evenings = EVENINGS;
    }
}

TEST_CASE("Kit: a warrior and a mage pay the same for the same strength") {
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    for (int style = gladiators::SWORD; style < gladiators::NUM_STYLES; ++style) {
        CAPTURE(style);
        auto girl = fighter(arena, EStyle(style), 60, "Mira" + std::to_string(style));
        const double bare = total(*girl);
        int paid = gold();
        REQUIRE(buy(*girl, SWORDS[0]));
        CHECK(paid - gold() == 400);
        CHECK(total(*girl) == doctest::Approx(bare + 4));
        REQUIRE(buy(*girl, SUITS[0]));
        CHECK(paid - gold() == 800);
        CHECK(total(*girl) == doctest::Approx(bare + 8));
        paid = gold();
        REQUIRE(buy(*girl, SWORDS[1]));
        REQUIRE(buy(*girl, SUITS[1]));
        CHECK(paid - gold() == 1600);
        CHECK(total(*girl) == doctest::Approx(bare + 12));
        // nobody sells a masterpiece
        paid = gold();
        CHECK_FALSE(buy(*girl, SWORDS[2]));
        CHECK(paid == gold());
        // the workshop needs as much for both paths
        for (const auto& ware : wares()) {
            if (ware.Slot == ACCESSORY) continue;
            const auto hers = offer(ware, EStyle(style)), swords = offer(ware, gladiators::SWORD);
            CHECK(hers.Materials == swords.Materials);
            CHECK(hers.Work == swords.Work);
        }
    }
    // what was replaced waits for somebody else
    CHECK(store().spares(WEAPON, false, DECENT) == 4);
    CHECK(store().spares(WEAPON, true, DECENT) == 4);
}

TEST_CASE("Kit: what is made for one path does not help on the other, and a masterpiece needs experience") {
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto girl = fighter(arena, gladiators::SWORD, 49);
    store().add_rare(2);
    CHECK_FALSE(why_no_order(*girl, SWORDS[2]).empty());
    girl->m_Gladiator.Kit.Pieces[WEAPON] = {MASTERLY, false};
    CHECK(gladiators::gear(*girl, gladiators::SWORD).WeaponPoints == POINTS[EXCELLENT]);
    girl->m_Gladiator.Experience = 50;
    CHECK(gladiators::gear(*girl, gladiators::SWORD).WeaponPoints == POINTS[MASTERLY]);
    CHECK(gladiators::gear(*girl, gladiators::NET).WeaponPoints == POINTS[MASTERLY]);
    CHECK(gladiators::gear(*girl, gladiators::ICE).WeaponPoints == 0);
    // a better item of her own counts instead, a worse one does not
    const auto* dagger = g_Game->inventory_manager().GetItem("Dagger");
    REQUIRE(dagger);
    CHECK(gladiators::weapon_grade(*dagger, gladiators::SWORD) == SIMPLE);
    girl->add_item(dagger);
    CHECK(gladiators::gear(*girl, gladiators::SWORD).Weapon == nullptr);
    take_off(*girl);
    CHECK(gladiators::gear(*girl, gladiators::SWORD).Weapon == dagger);
    CHECK(gladiators::gear(*girl, gladiators::SWORD).WeaponPoints == POINTS[SIMPLE]);
    CHECK(store().spares(WEAPON, false, MASTERLY) == 1);
}

TEST_CASE("Kit: her armor is armor for the crowd, for her wounds and for the orders of the arena") {
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto girl = fighter(arena, gladiators::SWORD, 30);
    CHECK(outfits::needed(arena) == 1);
    CHECK(outfits::armor_factor(arena, *girl) == doctest::Approx(1));
    const double risk = gladiators::wound_chance(*girl, false);
    give(*girl, SUITS[0]);
    CHECK(outfits::needed(arena) == 0);
    CHECK(outfits::armor_factor(arena, *girl) == doctest::Approx(1.1));
    CHECK(gladiators::wound_chance(*girl, false) == doctest::Approx(risk * 0.67));
}

TEST_CASE("Kit: the workshop works on an order before anything else, and the work goes on in the next shift") {
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto& workshop = new_building(BuildingType::WORKSHOP, "Hammer");
    auto girl = fighter(arena, gladiators::SWORD, 30);
    auto mage = fighter(arena, gladiators::ICE, 25, "Vala");
    auto smith = worker(workshop, JOB_BLACKSMITH);
    order(*girl, SWORDS[1]);
    order(*mage, SUITS[0]);
    CHECK(orders(JOB_BLACKSMITH) == 1);
    CHECK(orders(JOB_TAILOR) == 1);         // a robe
    CHECK(links::last_week(arena) == "1 order for the kit of your fighters waits. You have no tailor.");

    const auto what = offer(SWORDS[1], gladiators::SWORD);
    int before = gold(), points = what.Work - 10;
    auto worked = work(workshop, *smith, JOB_BLACKSMITH, points);
    CHECK(worked.Pieces == 0);
    CHECK(worked.Pay == 84);                // she is paid for what she did
    CHECK(points == 0);
    CHECK(gold() == before);                // the materials are paid when it is ready
    CHECK(order_text(*girl, WEAPON) == "excellent sword, 85 % done");
    points = 50;
    worked = work(workshop, *smith, JOB_BLACKSMITH, points);
    CHECK(worked.Pieces == 1);
    CHECK(worked.Text == "\nexcellent sword for Mira Hale");
    CHECK(points == 40);
    CHECK(gold() == before - what.Materials);
    CHECK(workshop.m_KitMade == 1);
    CHECK(workshop.own_use_worth() == what.Price * 3 / 4);
    CHECK(links::last_week(workshop) == "It made 1 piece for your fighters.");
    CHECK(text(*girl, WEAPON) == "excellent sword (+6)");
    CHECK(short_text(*girl, WEAPON) == "excellent, +6");
    CHECK(short_text(*girl, ARMOR) == "none");
    CHECK(orders(JOB_BLACKSMITH) == 0);

    // without gold for the materials nothing is lost
    auto tailor = worker(workshop, JOB_TAILOR);
    g_Game->gold().misc_debit(gold());
    points = 100;
    CHECK(work(workshop, *tailor, JOB_TAILOR, points).Pieces == 0);
    CHECK(points == 100);
    CHECK(orders(JOB_TAILOR) == 1);
}

TEST_CASE("Kit: a good craftswoman sometimes makes a better piece than ordered, but never a masterpiece") {
    g_Dice.seed(5);
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto& workshop = new_building(BuildingType::WORKSHOP, "Hammer");
    auto girl = fighter(arena, gladiators::SWORD, 60);
    g_Game->gold().misc_credit(1000000);
    constexpr int PIECES = 1000;
    for (const int crafting : {0, 100}) {
        CAPTURE(crafting);
        auto smith = worker(workshop, JOB_BLACKSMITH, crafting);
        int better[2] = {};
        for (int i = 0; i < 2 * PIECES; ++i) {
            girl->m_Gladiator.Kit.Pieces[WEAPON] = {};
            order(*girl, SWORDS[i % 2]);
            int points = 1000;
            REQUIRE(work(workshop, *smith, JOB_BLACKSMITH, points).Pieces == 1);
            better[i % 2] += girl->m_Gladiator.Kit.Pieces[WEAPON].Grade > SWORDS[i % 2].What;
        }
        CHECK(better[0] == doctest::Approx(PIECES * (crafting ? 0.33 : 0.05)).epsilon(0.2));
        CHECK(better[1] == 0);
    }
}

TEST_CASE("Kit: a masterpiece needs a rare raw material, and a cancelled order gives it back") {
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto& workshop = new_building(BuildingType::WORKSHOP, "Hammer");
    auto smith = worker(workshop, JOB_BLACKSMITH);
    auto girl = fighter(arena, gladiators::SWORD, 60);
    order(*girl, SWORDS[2]);
    CHECK(orders(JOB_BLACKSMITH) == 0);
    store().add_rare(1);
    order(*girl, SWORDS[2]);
    CHECK(orders(JOB_BLACKSMITH) == 1);
    CHECK(store().rare() == 0);
    // something from the store meanwhile does not end the order
    store().store(WEAPON, false, DECENT);
    REQUIRE(take(*girl, SWORDS[0]));
    CHECK(orders(JOB_BLACKSMITH) == 1);
    cancel(*girl, WEAPON);
    CHECK(store().rare() == 1);
    order(*girl, SWORDS[2]);
    int points = 1000;
    CHECK(work(workshop, *smith, JOB_BLACKSMITH, points).Pieces == 1);
    CHECK(text(*girl, WEAPON) == "masterly sword (+9)");
    CHECK(store().rare() == 0);
    CHECK(store().spares(WEAPON, false, DECENT) == 1);
    // the talisman needs one, too, but the town sells it
    CHECK_FALSE(why_no_order(*girl, {ACCESSORY, TALISMAN}).empty());
    give(*girl, {ACCESSORY, TALISMAN});
    CHECK(has(*girl, TALISMAN));
}

TEST_CASE("Kit: the accessory of her style takes away what is bad for it and nothing else") {
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    for (int style = gladiators::SWORD; style < gladiators::NUM_STYLES; ++style) {
        auto girl = fighter(arena, EStyle(style), 40, "Mira" + std::to_string(style));
        wear(*girl, GUARD);
        auto as = other(EStyle(style));
        as.Guarded = true;
        for (int others = gladiators::SWORD; others < gladiators::NUM_STYLES; ++others) {
            CAPTURE(style);
            CAPTURE(others);
            const int plain = gladiators::advantage(EStyle(style), EStyle(others));
            CHECK(gladiators::strength(*girl, other(EStyle(others))).Advantage == std::max(0, plain));
            // seen from the other side
            CHECK(gladiators::advantage(other(EStyle(others)), as) == std::min(0, -plain));
        }
        // it does not help in another style
        girl->m_Gladiator.Style = (style + 1) % gladiators::NUM_STYLES;
        CHECK_FALSE(has(*girl, GUARD));
    }
}

TEST_CASE("Kit: the common accessories") {
    g_Dice.seed(9);
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto girl = fighter(arena, gladiators::NET, 40);
    const double bare = total(*girl), risk = gladiators::wound_chance(*girl, false);

    wear(*girl, GRIP);
    CHECK(total(*girl) == doctest::Approx(bare + GRIP_POINTS));
    girl->m_Gladiator.Experience = ACCESSORY_FROM - 1;
    CHECK_FALSE(has(*girl, GRIP));
    girl->m_Gladiator.Experience = 40;

    wear(*girl, PADDING);
    CHECK(total(*girl) == doctest::Approx(bare));
    CHECK(gladiators::wound_chance(*girl, false) == doctest::Approx(risk / 2));

    // every fifth lost fight is fought again
    wear(*girl, TALISMAN);
    const auto equal = other(gladiators::NET, 60, 40);
    const double lead = gladiators::strength(*girl, equal).total() - gladiators::strength(equal), base = gladiators::win_chance(lead);
    CHECK(gladiators::win_chance(*girl, equal) == doctest::Approx(base + 0.2 * (1 - base) * base));
    CHECK(gladiators::win_chance(lead, true, true) == doctest::Approx(base));
    CHECK(gladiators::win_chance(lead, false, true) == doctest::Approx(1 - gladiators::win_chance(-lead, true, false)));
    int again = 0;
    constexpr int FIGHTS = 4000;
    for (int i = 0; i < FIGHTS; ++i) {
        girl->set_stat(STAT_HEALTH, 100);
        girl->m_Gladiator.Experience = 40;
        const auto result = gladiators::fight(*girl, equal, false);
        again += result.Again;
        if (result.Again) REQUIRE(result.Won);
    }
    CHECK(again == doctest::Approx(FIGHTS * 0.2 * (1 - base) * base).epsilon(0.2));
}

TEST_CASE("Kit: an accessory lasts for half a year of fights, and the kit costs repairs") {
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto girl = fighter(arena, gladiators::SWORD, 60);
    give(*girl, SWORDS[1]);
    wear(*girl, GRIP);
    // a week without a fight costs nothing
    store().week_end();
    CHECK(girl->m_Gladiator.Kit.Evenings == EVENINGS);
    CHECK(arena.m_Finance.total_profit() == 0);
    auto fought = [&]() { girl->m_Gladiator.Kit.WornWeek = static_cast<int>(g_Game->get_weeks_played()); };
    fought();
    store().week_end();
    CHECK(girl->m_Gladiator.Kit.Evenings == EVENINGS - 1);
    CHECK(arena.m_Finance.total_profit() == -8);
    // a smith of yours needs only the materials, also in a week in which she rests
    auto smith = worker(new_building(BuildingType::WORKSHOP, "Hammer"), JOB_BLACKSMITH);
    smith->m_Building->set_auto_rest_girls(true);
    smith->set_stat(STAT_TIREDNESS, 90);
    smith->m_Building->apply_auto_rest();
    REQUIRE(smith->m_DayJob == JOB_RESTING);
    CHECK(makers(JOB_BLACKSMITH) == 1);
    store().week_end();
    CHECK(arena.m_Finance.total_profit() == -10);
    for (int i = 2; i < EVENINGS; ++i) {
        CHECK(has(*girl, GRIP));
        store().week_end();
    }
    CHECK_FALSE(has(*girl, GRIP));
    CHECK(girl->m_Gladiator.Kit.Accessory == NO_ACCESSORY);
    CHECK(text(*girl, ACCESSORY) == "nothing");
}

TEST_CASE("Kit: a draught is for one evening, and not for a beast") {
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto girl = fighter(arena, gladiators::SWORD, 60), second = fighter(arena, gladiators::ICE, 50, "Vala");
    const double bare = total(*girl);
    girl->m_Gladiator.Kit.Drinks = second->m_Gladiator.Kit.Drinks = ALWAYS;
    CHECK(store().wanted(DRAUGHT) == 2);
    CHECK(orders(JOB_BREWER) == 2);
    CHECK_FALSE(drinks(*girl));
    store().add_stock(DRAUGHT, 1);
    // there is one for the first of them, and the player sees that before the week begins
    CHECK(int(drinks(*girl)) + int(drinks(*second)) == 1);
    CHECK(total(*girl) == doctest::Approx(bare + (drinks(*girl) ? DRAUGHT_POINTS : 0)));
    store().begin_week();
    CHECK(store().stock(DRAUGHT) == 0);
    CHECK(int(drinks(*girl)) + int(drinks(*second)) == 1);
    const auto& drinker = drinks(*girl) ? *girl : *second;
    CHECK(gladiators::strength(drinker, other(gladiators::NET)).Draught == DRAUGHT_POINTS);
    CHECK(gladiators::strength(drinker, gladiators::draw_beast()).Draught == 0);
    // she did not fight, so it goes back
    store().week_end();
    CHECK(store().stock(DRAUGHT) == 1);
    CHECK_FALSE(drinks(drinker));

    // the brewer makes what is missing
    auto& farm = new_building(BuildingType::FARM, "Meadow");
    auto brewer = worker(farm, JOB_BREWER);
    int points = 100;
    const auto worked = work(farm, *brewer, JOB_BREWER, points);
    CHECK(worked.Pieces == 1);
    CHECK(worked.Text == "\n1 draught for the arena");
    CHECK(store().stock(DRAUGHT) == 2);
    CHECK(points == 100 - offer(DRAUGHT).Work);
}

TEST_CASE("Kit: with a salve a wound costs one week instead of two") {
    g_Dice.seed(3);
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto girl = fighter(arena, gladiators::SWORD, 60);
    girl->m_Gladiator.Tactics = gladiators::ALL_OUT;
    store().add_stock(SALVE, 1);
    auto wound = [&]() {
        gladiators::sResult result;
        girl->m_Gladiator.HealedWeek = 0;
        for (int i = 0; i < 1000 && !result.Wounded; ++i) {
            result = {};
            gladiators::suffer(*girl, result);
        }
        REQUIRE(result.Wounded);
        CHECK(result.WeeksOut == gladiators::weeks_wounded(*girl) - 1);    // this week is over
        return result.WeeksOut;
    };
    CHECK(wound() == gladiators::WOUND_WEEKS);      // the player has not asked for it
    CHECK(store().stock(SALVE) == 1);
    store().Wishes.Salve = true;
    CHECK(wound() == SALVE_WEEKS);
    CHECK(store().stock(SALVE) == 0);
    CHECK(store().wanted(SALVE) == 1);
    CHECK(wound() == gladiators::WOUND_WEEKS);
}

TEST_CASE("Kit: nothing is ordered or bought until the player asks for it") {
    g_Dice.seed(21);
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto newcomer = fighter(arena, gladiators::SWORD, 0), veteran = fighter(arena, gladiators::ICE, 60, "Vala");
    store().begin_week();
    store().week_end();
    CHECK(arena.m_Finance.total_profit() == 0);
    CHECK(newcomer->m_Gladiator.Kit.empty());
    CHECK(veteran->m_Gladiator.Kit.empty());

    // the best for each of them
    store().Wishes = {MASTERLY, true, true, false};
    store().add_rare(1);
    store().store(WEAPON, false, EXCELLENT);
    store().store(ARMOR, false, DECENT);
    store().begin_week();
    CHECK(newcomer->m_Gladiator.Kit.Orders[WEAPON].What == DECENT);     // the excellent one is too good for her yet
    CHECK(newcomer->m_Gladiator.Kit.Orders[ARMOR].What == 0);
    CHECK(newcomer->m_Gladiator.Kit.Pieces[ARMOR].Grade == DECENT);     // from the store
    CHECK(newcomer->m_Gladiator.Kit.Orders[ACCESSORY].What == 0);
    CHECK(veteran->m_Gladiator.Kit.Orders[WEAPON].What == MASTERLY);
    CHECK(veteran->m_Gladiator.Kit.Orders[ARMOR].What == EXCELLENT);    // there was material for one
    CHECK(veteran->m_Gladiator.Kit.Orders[ACCESSORY].What == GUARD);
    CHECK(store().rare() == 0);
    // the orders stay the same the week after
    store().begin_week();
    CHECK(veteran->m_Gladiator.Kit.Orders[WEAPON].What == MASTERLY);
    CHECK(veteran->m_Gladiator.Kit.Orders[ARMOR].What == EXCELLENT);

    // nobody makes them, so the town sells them, except for the masterpiece
    store().week_end();
    CHECK(arena.m_Finance.total_profit() == 0);
    store().Wishes.Buys = true;
    store().week_end();
    CHECK(text(*newcomer, WEAPON) == "decent sword (+4)");
    CHECK(text(*veteran, ARMOR) == "excellent winter cloak (+6)");
    CHECK(text(*veteran, ACCESSORY) == "winter robe");
    CHECK(veteran->m_Gladiator.Kit.Orders[WEAPON].What == MASTERLY);
    CHECK(store().stock(SALVE) == 1);
    CHECK(arena.m_Finance.total_profit() == -(400 + 800 + 150 + 250));

    // an accessory that wears out comes again
    veteran->m_Gladiator.Kit.Evenings = RENEW;
    store().begin_week();
    CHECK(veteran->m_Gladiator.Kit.Orders[ACCESSORY].What == GUARD);
    store().week_end();
    CHECK(has(*veteran, GUARD));
    // and one of another style is of no use
    veteran->m_Gladiator.Style = gladiators::WARD;
    CHECK_FALSE(has(*veteran, GUARD));
    store().begin_week();
    store().week_end();
    CHECK(has(*veteran, GUARD));
}

TEST_CASE("Kit: the arena never spends more than the player has") {
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 6; ++i) girls.push_back(fighter(arena, gladiators::SWORD, 0, "Mira" + std::to_string(i)));
    store().Wishes = {DECENT, false, false, true};
    store().begin_week();
    g_Game->gold().misc_debit(gold() - 1000);
    store().week_end();
    CHECK(arena.m_Finance.total_profit() == -800);
}

TEST_CASE("Kit: a sold fighter leaves her weapons to the arena") {
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto girl = fighter(arena, gladiators::SWORD, 60);
    girl->set_status(STATUS_SLAVE);
    give(*girl, SWORDS[1]);
    store().add_rare(1);
    order(*girl, SUITS[2]);
    CHECK(store().rare() == 0);
    cGirls::SellSlaves({girl.get()});
    CHECK(girl->m_Building == nullptr);
    CHECK(store().spares(WEAPON, false, EXCELLENT) == 1);
    CHECK(store().rare() == 1);
    CHECK(girl->m_Gladiator.Kit.empty());
    // and so does one whom you let go
    auto free = fighter(arena, gladiators::ICE, 60, "Vala"), second = fighter(arena, gladiators::ICE, 60, "Kara");
    give(*free, SUITS[0]);
    auto sink = std::make_shared<test_game::sCapturingSink>();
    g_Game->set_message_sink(sink);
    cGirls::FireGirls({free.get(), second.get()});
    CHECK(store().spares(ARMOR, true, DECENT) == 1);
    CHECK(sink->has_message_containing("You fire Vala Hale, and Kara Hale."));
}

TEST_CASE("Kit: the save keeps all of it") {
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto girl = fighter(arena, gladiators::WARD, 60);
    auto& hers = girl->m_Gladiator.Kit;
    hers.Pieces[WEAPON] = {MASTERLY, true};
    hers.Pieces[ARMOR] = {DECENT, false};
    wear(*girl, GUARD);
    hers.Evenings = 11;
    hers.Orders[ARMOR] = {EXCELLENT, 33};
    hers.Orders[ACCESSORY] = {TALISMAN, 0};
    hers.Drinks = TOURNAMENT;
    hers.DrinkWeek = 4;
    hers.WornWeek = 5;
    girl->m_Gladiator.Opponent = other(gladiators::FIRE);
    girl->m_Gladiator.Opponent.Guarded = girl->m_Gladiator.Opponent.SecondBreath = true;
    tinyxml2::XMLDocument doc;
    doc.InsertEndChild(doc.NewElement("Root"));
    girl->SaveGirlXML(*doc.RootElement());
    sGirl loaded(false);
    REQUIRE(loaded.LoadGirlXML(doc.RootElement()->FirstChildElement("Girl")));
    const auto& back = loaded.m_Gladiator.Kit;
    CHECK(back.Pieces[WEAPON].Grade == MASTERLY);
    CHECK(back.Pieces[WEAPON].Magic);
    CHECK(back.Pieces[ARMOR].Grade == DECENT);
    CHECK_FALSE(back.Pieces[ARMOR].Magic);
    CHECK(back.Accessory == GUARD);
    CHECK(back.AccessoryStyle == gladiators::WARD);
    CHECK(back.Evenings == 11);
    CHECK(back.Orders[WEAPON].What == 0);
    CHECK(back.Orders[ARMOR].What == EXCELLENT);
    CHECK(back.Orders[ARMOR].Done == 33);
    CHECK(back.Orders[ACCESSORY].What == TALISMAN);
    CHECK(back.Drinks == TOURNAMENT);
    CHECK(back.DrinkWeek == 4);
    CHECK(back.WornWeek == 5);
    CHECK(loaded.m_Gladiator.Opponent.Guarded);
    CHECK(loaded.m_Gladiator.Opponent.SecondBreath);

    store().Wishes = {EXCELLENT, true, false, true};
    store().add_rare(3);
    store().add_stock(DRAUGHT, 5);
    store().begun(SALVE) = 7;
    store().store(ARMOR, true, EXCELLENT);
    tinyxml2::XMLDocument other_doc;
    auto* el = other_doc.NewElement("Armory");
    other_doc.InsertEndChild(el);
    store().save(*el);
    cArmory copy;
    copy.load(el);
    CHECK(copy.Wishes.Grade == EXCELLENT);
    CHECK(copy.Wishes.Accessories);
    CHECK_FALSE(copy.Wishes.Salve);
    CHECK(copy.Wishes.Buys);
    CHECK(copy.rare() == 3);
    CHECK(copy.stock(DRAUGHT) == 5);
    CHECK(copy.stock(SALVE) == 0);
    CHECK(copy.begun(SALVE) == 7);
    CHECK(copy.spares(ARMOR, true, EXCELLENT) == 1);
    CHECK(copy.spares(ARMOR, false, EXCELLENT) == 0);
    // an old save has none of it
    copy.load(nullptr);
    CHECK(copy.rare() == 0);
    CHECK_FALSE(copy.Wishes.Buys);
}

// ---------------------------------------------------------------------------------------------------------------------
//  Whole weeks
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    struct sNames {
        sNames() { LoadNames(); }
        ~sNames() {
            g_GirlNameList = girls;
            g_BoysNameList = boys;
            g_SurnameList = surnames;
        }
        const cNameList girls = g_GirlNameList, boys = g_BoysNameList, surnames = g_SurnameList;
    };
}

TEST_CASE("Kit: a workshop and a farm keep the fighters of the arena in kit without a click") {
    g_Dice.seed(17);
    const sNames names_of_the_game;
    test_game::sHeadlessGame game;
    auto& arena = new_building(BuildingType::ARENA, "Sands");
    auto& workshop = new_building(BuildingType::WORKSHOP, "Hammer");
    auto& farm = new_building(BuildingType::FARM, "Meadow");
    g_Game->gold().misc_credit(100000);
    std::vector<std::shared_ptr<sGirl>> fighters, workers;
    for (const EStyle style : {gladiators::SWORD, gladiators::NET, gladiators::ICE, gladiators::WARD}) {
        fighters.push_back(fighter(arena, style, 30, gladiators::style_id(style)));
        fighters.back()->m_Gladiator.Kit.Drinks = ALWAYS;
    }
    for (const JOBS job : {JOB_BLACKSMITH, JOB_TAILOR, JOB_JEWELER, JOB_MAKEITEM}) workers.push_back(worker(workshop, job, 80));
    workers.push_back(worker(farm, JOB_BREWER, 80));
    store().Wishes = {EXCELLENT, true, true, false};
    int drunk = 0;
    for (int week = 0; week < 12; ++week) {
        for (auto& girl : fighters) {
            for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
            girl->set_stat(STAT_TIREDNESS, 0);
        }
        for (auto& girl : workers) {
            for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
            girl->set_stat(STAT_TIREDNESS, 0);
        }
        g_Game->NextWeek();
        for (auto& girl : fighters) drunk += girl->m_Gladiator.Kit.DrinkWeek == static_cast<int>(g_Game->get_weeks_played()) - 1;
    }
    for (auto& girl : fighters) {
        CAPTURE(girl->FullName());
        const auto worn = gladiators::gear(*girl, gladiators::style(*girl));
        CHECK(worn.WeaponGrade == EXCELLENT);
        CHECK(worn.ArmorGrade == EXCELLENT);
        CHECK(has(*girl, GUARD));
    }
    CHECK(store().stock(SALVE) >= 0);
    CHECK(drunk > 20);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The screen
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    struct sKitUi {
        sKitUi(int width, int height) : width(width), height(height) {
            g_Dice.seed(63);
            arena = &new_building(BuildingType::ARENA, "Sands");
            auto& workshop = new_building(BuildingType::WORKSHOP, "Hammer");
            for (const JOBS job : {JOB_BLACKSMITH, JOB_TAILOR}) workers.push_back(worker(workshop, job, 60));
            girls.push_back(fighter(*arena, gladiators::SWORD, 62, "Ilse", 74));
            girls.push_back(fighter(*arena, gladiators::ICE, 35, "Maren", 66));
            girls.push_back(fighter(*arena, gladiators::NET, 22, "Odile", 60));
            girls.push_back(fighter(*arena, gladiators::BERSERKER, 5, "Rosa", 55));
            g_Game->gold().misc_credit(20000);
            store().add_rare(1);
            store().add_stock(DRAUGHT, 3);
            store().store(WEAPON, false, DECENT);
            give(*girls[0], SWORDS[1]);
            give(*girls[1], SWORDS[0]);
            wear(*girls[1], GUARD);
            girls[2]->add_item(g_Game->inventory_manager().GetItem("Long Sword"));

            SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
            SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
            if (!gfx.InitGraphics("test", width, height, false)) return;
            auto theme = std::make_unique<cTheme>();
            theme->load("Default");
            gfx.SetTheme(*theme);
            InitInterface(&gfx, std::move(theme));
            window_manager().SetActiveBuilding(arena);
            window_manager().SetHud(std::make_shared<cHud>());
            auto made = std::make_shared<cScreenKit>();
            made->SetHasHud(true);
            screen = made.get();
            window_manager().add_window(made);
            window_manager().PopAll();
            window_manager().push(made->name());
            window_manager().UpdateCurrent();
            ok = true;
        }
        ~sKitUi() {
            if (ok) ShutdownInterface();
        }

        cUIWidget* widget(const std::string& name) { return screen->GetWidget(screen->get_id(name)); }
        std::string text(const std::string& name) { return dynamic_cast<cTextItem*>(widget(name))->GetText(); }
        void pick(sWare ware) {
            const auto& all = wares();
            const auto found = std::find_if(all.begin(), all.end(), [&](const sWare& w) { return w.Slot == ware.Slot && w.What == ware.What; });
            screen->SetSelectedItemInList(screen->get_id("OfferList"), static_cast<int>(found - all.begin()));
        }
        void click(const std::string& name) {
            auto* w = widget(name);
            REQUIRE(w);
            const int x = w->GetXPos() + w->GetWidth() / 2, y = w->GetYPos() + w->GetHeight() / 2;
            window_manager().UpdateMouseMovement(x, y);
            window_manager().OnMouseClick(x, y, true);
            window_manager().OnMouseClick(x, y, false);
        }
        void save(const std::string& name) {
            const char* folder = std::getenv("WM_UI_SHOTS");
            window_manager().UpdateCurrent();
            if (!folder) return;
            SDL_Renderer* renderer = gfx.GetRenderer();
            SDL_SetRenderDrawColor(renderer, 20, 17, 26, 255);
            SDL_RenderClear(renderer);
            window_manager().Draw();
            SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
            SDL_SaveBMP(shot, (std::string(folder) + "/" + name + "_" + std::to_string(width) + ".bmp").c_str());
            SDL_FreeSurface(shot);
        }

        const sNames names_of_the_game;
        test_game::sHeadlessGame game;
        int width;
        int height;
        CGraphics gfx;
        bool ok = false;
        cBuilding* arena = nullptr;
        std::vector<std::shared_ptr<sGirl>> girls, workers;
        cScreenKit* screen = nullptr;
    };
}

TEST_CASE("Kit: the screen orders, buys and gives from the store") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        sKitUi ui(size.first, size.second);
        if (!ui.ok) return;
        for (const char* name : {"StoreTxt", "FighterList", "WomanTxt", "OfferList", "OfferTxt", "OrderButton", "TakeOffButton",
                                 "DrinksButton", "GradeButton", "AccessoriesToggle", "SalveToggle", "BuysToggle", "BackButton"}) {
            auto* w = ui.widget(name);
            REQUIRE_MESSAGE(w, name);
            CHECK_MESSAGE(w->GetXPos() + w->GetWidth() <= size.first, name);
            CHECK_MESSAGE(w->GetYPos() + w->GetHeight() <= size.second, name);
        }
        const auto offers = ui.screen->get_id("OfferList"), fighters = ui.screen->get_id("FighterList");
        CHECK(ui.screen->GetListBoxSize(fighters) == 4);
        CHECK(ui.screen->GetListBoxSize(offers) == static_cast<int>(wares().size()));
        CHECK(ui.text("WomanHeading") == "Ilse Hale");         // the most experienced
        CHECK(ui.text("StoreTxt").find("1 rare raw material, 3 draughts, 0 wound salves") != std::string::npos);

        ui.pick(SWORDS[2]);
        CHECK_FALSE(ui.widget("OrderButton")->IsDisabled());
        CHECK(ui.widget("BuyButton")->IsDisabled());
        ui.click("OrderButton");
        CHECK(ui.girls[0]->m_Gladiator.Kit.Orders[WEAPON].What == MASTERLY);
        CHECK(store().rare() == 0);
        CHECK(ui.widget("OrderButton")->IsDisabled());
        ui.save("kit_order");
        ui.click("CancelButton");
        CHECK(store().rare() == 1);

        ui.pick(SUITS[0]);
        const int before = gold();
        ui.click("BuyButton");
        CHECK(gold() == before - 400);
        CHECK(ui.text("WomanTxt").find("Armor: decent light armor (+4)") != std::string::npos);
        CHECK(ui.widget("BuyButton")->IsDisabled());

        // the beginner
        ui.screen->SetSelectedItemInList(fighters, 3);
        CHECK(ui.text("WomanHeading") == "Rosa Hale");
        ui.pick({ACCESSORY, GUARD});
        CHECK(ui.widget("OrderButton")->IsDisabled());
        CHECK(ui.text("OfferTxt").find("She needs an experience of 20") != std::string::npos);
        ui.save("kit_beginner");
        ui.pick(SWORDS[0]);
        ui.click("TakeButton");
        CHECK(text(*ui.girls[3], WEAPON) == "decent axe (+4)");
        CHECK(store().spares(WEAPON, false, DECENT) == 0);
        ui.click("TakeOffButton");
        CHECK(store().spares(WEAPON, false, DECENT) == 1);

        ui.click("AccessoriesToggle");
        CHECK(store().Wishes.Accessories);
        ui.click("SalveToggle");
        CHECK(store().Wishes.Salve);
        CHECK(ui.text("StoreTxt").find("0 wound salves (1 wanted)") != std::string::npos);
        ui.save("kit_wishes");
    }
}
