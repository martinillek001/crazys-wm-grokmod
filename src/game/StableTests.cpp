// The horses, the chariots and the harness of the racers (Stable.h).

#include "doctest.h"
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <tinyxml2.h>
#include "ArenaBusiness.h"
#include "ArenaKit.h"
#include "BuildingLinks.h"
#include "Produce.h"
#include "Transfers.h"
#include "IGame.h"
#include "League.h"
#include "Races.h"
#include "ScreenTestGame.h"
#include "Stable.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "cGold.h"
#include "cRng.h"
#include "character/sGirl.h"
#include "screens/cScreenStable.h"

extern cRng g_Dice;

namespace {
    stable::cStable& stables() { return g_Game->stable(); }

    std::shared_ptr<sGirl> woman(int level, const std::string& name = "Mira") {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE,
                           STAT_INTELLIGENCE, STAT_CHARISMA, STAT_BEAUTY}) girl->set_stat(stat, level);
        girl->set_stat(STAT_FAME, 0);
        girl->house(60);
        return girl;
    }

    void refresh(sGirl& girl, JOBS day = JOB_RACER, JOBS night = JOB_RESTING) {
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
        girl.set_stat(STAT_HAPPINESS, 100);
        girl.set_stat(STAT_OBEDIENCE, 100);
        girl.m_DayJob = day;
        girl.m_NightJob = night;
    }

    cBuilding& new_arena(bool equipped = true) {
        g_Game->gold().misc_credit(500000);
        auto& arena = g_Game->buildings().AddBuilding(BrothelCreationData{20, "Sands", BuildingType::ARENA});
        if (equipped) REQUIRE(arena::buy(arena, arena::STABLES));
        return arena;
    }

    std::shared_ptr<sGirl> new_racer(cBuilding& arena, int level = 60, const std::string& name = "Mira") {
        auto girl = woman(level, name);
        arena.add_girl(girl);
        refresh(*girl);
        return girl;
    }

    void next_week() {
        g_Game->races().week_end();
        g_Game->league().week_end();
        g_Game->advance_date();
    }

    /// Two horses of her own that have raced together for long.
    void settle(sGirl& girl) {
        REQUIRE(stables().buy_horse(girl, stable::SOUND, false));
        REQUIRE(stables().buy_horse(girl, stable::SOUND, false));
        for (int i = 0; i < stable::TOGETHER + 3; ++i) stables().raced(girl);
    }
}

TEST_CASE("Stable: two horses count as their mean, less for an uneven pair") {
    CHECK(stable::pair_quality(70, 70) == doctest::Approx(70));
    CHECK(stable::pair_quality(80, 60) == doctest::Approx(65));
    CHECK(stable::pair_quality(60, 80) == doctest::Approx(65));
}

TEST_CASE("Stable: a racer without horses drives rented ones, and horses need stables") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena(false);
    auto mira = new_racer(arena);
    const auto drive = stables().drive(*mira);
    CHECK(drive.Horses.empty());
    CHECK(drive.Quality == doctest::Approx(45));
    CHECK(drive.Chariot == 2);
    CHECK(drive.cost() == 67);
    CHECK_FALSE(stables().buy_horse(*mira, stable::SOUND, false));
    CHECK(stables().why_no_horse(*mira).find("4000 gold") != std::string::npos);
    CHECK_FALSE(stables().buy_gear(*mira, stable::CHARIOT));
    CHECK(stables().horses().empty());
    REQUIRE(arena::buy(arena, arena::STABLES));
    const int gold = g_Game->gold().ival();
    REQUIRE(stables().buy_horse(*mira, stable::SOUND, false));
    CHECK(g_Game->gold().ival() == gold - 800);
    CHECK(stables().drive(*mira).cost() == 30 + 7);            // the second one is rented
    REQUIRE(stables().buy_horse(*mira, stable::FINE, false));
    CHECK(stables().drive(*mira).cost() == 7);
}

TEST_CASE("Stable: the harmony grows in twelve races, and a third is left with a new horse") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto mira = new_racer(arena);
    const double rented = races::strength(*mira).total();
    settle(*mira);
    CHECK(stables().drive(*mira).Harmony == doctest::Approx(6));
    CHECK(races::strength(*mira).total() > rented + 6);
    CHECK(races::strength(*mira).text().find("harmony 6") != std::string::npos);

    // a better one takes the place of the worse, which stays in the stables
    const auto before = stables().horses(*mira);
    const double worst = std::min(before[0]->Quality, before[1]->Quality);
    REQUIRE(stables().buy_horse(*mira, stable::FINE, false));
    CHECK(stables().horses(*mira).size() == 2);
    CHECK(stables().horses().size() == 3);
    CHECK(stables().drive(*mira).Harmony == doctest::Approx(2));
    const auto free = std::find_if(stables().horses().begin(), stables().horses().end(), [](const auto& horse) { return horse.Girl == 0; });
    REQUIRE(free != stables().horses().end());
    CHECK(free->Quality == worst);

    // nobody earns anything by buying and selling
    CHECK(free->worth() < 800);
    const int gold = g_Game->gold().ival(), worth = free->worth(), id = free->Id;
    CHECK_FALSE(stables().sell(stables().horses(*mira)[0]->Id));
    CHECK(stables().sell(id));
    CHECK(g_Game->gold().ival() == gold + worth);
    for (int kind : {stable::SOUND, stable::FINE}) {
        stable::sHorse best;
        best.Quality = stable::breed(kind).Most;
        CHECK(best.worth() < stable::breed(kind).Price);
    }
}

TEST_CASE("Stable: a spare horse runs for a hurt one with half of the harmony") {
    test_game::sHeadlessGame game;
    g_Dice.seed(3);
    auto& arena = new_arena();
    auto mira = new_racer(arena);
    settle(*mira);
    std::string name;
    while (name.empty()) name = stables().hurt(*mira);
    auto drive = stables().drive(*mira);
    CHECK(drive.Substitute);
    CHECK(drive.Horses.size() == 1);
    CHECK(drive.Harmony == doctest::Approx(0));
    CHECK(drive.cost() == 37);
    stables().raced(*mira);
    REQUIRE(stables().buy_horse(*mira, stable::SOUND, true));
    drive = stables().drive(*mira);
    CHECK(drive.Horses.size() == 2);
    CHECK(drive.Harmony == doctest::Approx(3));
    for (int week = 0; week < stable::WEEKS_HURT; ++week) {
        g_Game->advance_date();
        CHECK(stables().drive(*mira).Substitute);
    }
    g_Game->advance_date();
    CHECK_FALSE(stables().drive(*mira).Substitute);
    CHECK(stables().drive(*mira).Harmony == doctest::Approx(6));

    // the spare one and one of the pair change places
    const int spare = stables().horses(*mira).back()->Id;
    REQUIRE(stables().give(*mira, spare, false));
    CHECK(stables().horses(*mira).size() == 3);
    CHECK_FALSE(stables().find(spare)->Spare);
    CHECK(stables().horses(*mira).back()->Spare);
}

TEST_CASE("Stable: what a horse is good at counts in its part of the race") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto mira = new_racer(arena);
    REQUIRE(stables().buy_horse(*mira, stable::SOUND, false));
    const int talent = stables().horses()[0].Talent;
    const auto parts = races::parts(*mira);
    CHECK(races::way(*mira) == talent);
    for (int part = 0; part < races::PARTS; ++part) CHECK(parts[part] == doctest::Approx(part == talent ? 3 : -1));
}

TEST_CASE("Stable: who leaves the arena or fights leaves everything in the stables") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto mira = new_racer(arena), vera = new_racer(arena, 60, "Vera");
    settle(*mira);
    REQUIRE(stables().buy_gear(*mira, stable::CHARIOT));
    REQUIRE(stables().buy_gear(*mira, stable::HARNESS_GEAR));
    CHECK(stables().drive(*mira).Chariot == 4);
    CHECK_FALSE(stables().why_no_gear(*mira, stable::HARNESS_GEAR).empty());
    refresh(*mira, JOB_RESTING, JOB_RESTING);
    stables().begin_week();
    CHECK(stables().has_anything(*mira));           // a rest changes nothing
    refresh(*mira, JOB_RESTING, JOB_FIGHTARENAGIRLS);
    stables().begin_week();
    CHECK_FALSE(stables().has_anything(*mira));
    CHECK(stables().horses().size() == 2);
    REQUIRE(stables().give(*vera, stables().horses()[0].Id, false));
    CHECK(stables().drive(*vera).Chariot == 4);     // the next one gets her chariot
    CHECK(stables().drive(*vera).Harness);
    // a horse of somebody else can not be taken away by accident
    refresh(*mira);
    CHECK_FALSE(stables().give(*mira, stables().horses()[0].Id, false));
}

TEST_CASE("Stable: the workshop makes the chariot and the harness") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto& workshop = g_Game->buildings().AddBuilding(BrothelCreationData{20, "Anvil", BuildingType::WORKSHOP});
    auto mira = new_racer(arena);
    stables().order(*mira, stable::CHARIOT);
    stables().order(*mira, stable::HARNESS_GEAR);
    CHECK(stables().orders(JOB_BLACKSMITH) == 1);
    CHECK(stables().orders(JOB_COBBLER) == 1);
    CHECK(stables().orders(JOB_TAILOR) == 0);
    int points = 30;
    auto done = stables().work(workshop, JOB_BLACKSMITH, points);
    CHECK(points == 0);
    CHECK(done.Pieces == 0);
    CHECK(done.Pay == 42);
    points = 100;
    done = stables().work(workshop, JOB_BLACKSMITH, points);
    CHECK(points == 78);
    CHECK(done.Pieces == 1);
    CHECK(done.Cost == 180);
    CHECK(stables().drive(*mira).Chariot == 4);
    CHECK(stables().orders(JOB_BLACKSMITH) == 0);
    stables().cancel(*mira, stable::HARNESS_GEAR);
    CHECK(stables().orders(JOB_COBBLER) == 0);
}

TEST_CASE("Stable: the stables buy what the player wants for all, and nothing without it") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto mira = new_racer(arena);
    stables().begin_week();
    stables().week_end();
    CHECK(stables().horses().empty());
    stables().Wishes = {stable::SOUND, true, true, true};
    stables().begin_week();
    arena.m_Finance.zero();
    stables().week_end();
    CHECK(stables().horses(*mira).size() == 3);
    CHECK(stables().horses(*mira).back()->Spare);
    CHECK(stables().drive(*mira).Chariot == 4);     // one step a week
    CHECK(stables().drive(*mira).Harness);
    CHECK(arena.m_Finance.total_upkeep() == 3 * 800 + 600 + 400);          // the fodder begins next week

    // a horse that is too old is sold, and a new one comes
    for (int week = 0; week < stable::SERVICE + 20; ++week) {
        stables().begin_week();
        stables().raced(*mira);
        stables().week_end();
    }
    for (const auto* horse : stables().horses(*mira)) if (!horse->Spare) CHECK(horse->Weeks < stable::SERVICE);

    // it does not spend the last gold
    test_game::sHeadlessGame poor;
    auto& sands = new_arena();
    new_racer(sands);
    g_Game->gold().misc_debit(g_Game->gold().ival() - 1500);
    stables().Wishes.Breed = stable::SOUND;
    stables().week_end();
    CHECK(stables().horses().empty());
}

TEST_CASE("Stable: an old horse grows weaker") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto mira = new_racer(arena);
    settle(*mira);
    const double quality = stables().horses()[0].Quality;
    for (int week = 0; week < stable::SERVICE - 1; ++week) stables().week_end();
    CHECK(stables().horses()[0].Quality == quality);
    for (int week = 0; week < 5 * stable::FADES; ++week) stables().week_end();
    CHECK(stables().horses()[0].Quality == quality - 5);
}

TEST_CASE("Stable: a save keeps the horses, the teams and the wishes") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto mira = new_racer(arena);
    settle(*mira);
    REQUIRE(stables().buy_horse(*mira, stable::FINE, true));
    REQUIRE(stables().buy_gear(*mira, stable::CHARIOT));
    stables().order(*mira, stable::HARNESS_GEAR);
    std::string name;
    while (name.empty()) name = stables().hurt(*mira);
    stables().Wishes = {stable::FINE, true, false, true};
    const std::string strength = races::strength(*mira).text();
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Stable");
    doc.InsertEndChild(root);
    stables().save(*root);
    stables().reset();
    CHECK_FALSE(stables().has_anything(*mira));
    stables().load(root);
    CHECK(stables().horses(*mira).size() == 3);
    CHECK(stables().horses(*mira).back()->Spare);
    CHECK(races::strength(*mira).text() == strength);
    CHECK(stables().drive(*mira).Substitute);
    CHECK(stables().orders(JOB_COBBLER) == 1);
    CHECK(stables().Wishes.Breed == stable::FINE);
    CHECK(stables().Wishes.Spare);
    CHECK_FALSE(stables().Wishes.Gear);
    CHECK(stables().Wishes.Buys);
    stables().load(nullptr);                // a save from before the stables
    CHECK(stables().horses().empty());
    CHECK(stables().drive(*mira).cost() == 67);
}

TEST_CASE("Stable: accidents hurt the horses as often as the women, and the harness prevents some") {
    const test_game::sNames names;
    std::array<int, 2> accidents{};
    for (const bool harness : {false, true}) {
        g_Dice.seed(8);
        test_game::sHeadlessGame game;
        auto& arena = new_arena();
        std::vector<std::shared_ptr<sGirl>> girls;
        for (int i = 0; i < 16; ++i) {
            girls.push_back(new_racer(arena, 60, "Mira" + std::to_string(i)));
            girls.back()->m_Racing.Effort = races::ALL_OUT;
            if (harness) REQUIRE(stables().buy_gear(*girls.back(), stable::HARNESS_GEAR));
        }
        int women = 0, horses = 0;
        const league::Present all = [](const sGirl&) { return true; };
        for (int week = 0; week < 150; ++week) {
            for (auto& girl : girls) {
                refresh(*girl);
                girl->m_Gladiator.HealedWeek = 0;
            }
            for (auto& girl : girls) {
                const auto* result = g_Game->races().race(*girl, all);
                if (!result) continue;
                women += result->Wound.Wounded;
                horses += result->HorseHurt;
            }
            next_week();
        }
        accidents[harness] = women + horses;
        CHECK(std::abs(women - horses) < 0.25 * (women + horses));
    }
    CHECK(accidents[1] < 0.9 * accidents[0]);
    CHECK(accidents[1] > 0.6 * accidents[0]);
}

namespace {
    cBuilding& new_farm() { return g_Game->buildings().AddBuilding(BrothelCreationData{20, "Meadow", BuildingType::FARM}); }

    std::shared_ptr<sGirl> new_rancher(cBuilding& farm, int level, const std::string& name = "Hanna") {
        auto girl = woman(level, name);
        farm.add_girl(girl);
        refresh(*girl, JOB_RANCHER, JOB_RESTING);
        return girl;
    }

    /// Until the farm has horses she buys two in the town after the first season.
    int first_horses(int week) { return week >= 13 && week < 20 ? stable::SOUND : stable::NO_BREED; }
}

TEST_CASE("Stable: the best rancher breeds horses in one shift a week, and the others beasts") {
    test_game::sHeadlessGame game;
    auto& farm = new_farm();
    auto hanna = new_rancher(farm, 70), runa = new_rancher(farm, 50, "Runa");
    farm.RunShift(false);
    CHECK(stables().weeks_to_young() == stable::SEASON);        // nobody asked for horses
    const int beasts = farm.m_Produce[produce::BEASTS];
    CHECK(beasts > 0);
    stables().Wishes.Breeding = true;
    CHECK(stables().herder() == hanna.get());
    CHECK_FALSE(stables().tend(*runa, 100));
    for (auto& girl : {hanna, runa}) refresh(*girl, JOB_RANCHER, JOB_RANCHER);
    farm.m_Finance.zero();
    farm.RunShift(false);
    CHECK(stables().weeks_to_young() == stable::SEASON - 1);
    const int after = farm.m_Produce[produce::BEASTS];
    CHECK(after > beasts);                                      // from the other one
    farm.RunShift(true);
    CHECK(stables().weeks_to_young() == stable::SEASON - 1);
    stables().week_end();
    CHECK(farm.m_Finance.total_upkeep() >= stable::HERD);
    CHECK(links::last_week(farm).find("The next horse comes in 12 weeks.") != std::string::npos);
    refresh(*hanna, JOB_RESTING);
    refresh(*runa, JOB_RESTING);
    CHECK(stables().herder() == nullptr);
    CHECK(links::last_week(farm).find("Its horses have no rancher.") != std::string::npos);
}

namespace {
    /// The work of one season for a young horse, by a rancher of this skill.
    void season(const sGirl& rancher, double skill = 70) {
        for (int week = 0; week < stable::SEASON; ++week) {
            g_Game->advance_date();
            REQUIRE(stables().tend(rancher, 2 * skill));
        }
        stables().week_end();
    }
}

TEST_CASE("Stable: a young horse goes to the racer who needs it most, and the rest is sold") {
    test_game::sHeadlessGame game;
    g_Dice.seed(4);
    auto& arena = new_arena();
    auto& farm = new_farm();
    auto hanna = new_rancher(farm, 70);
    auto mira = new_racer(arena), vera = new_racer(arena, 60, "Vera");
    REQUIRE(stables().buy_horse(*mira, stable::SOUND, false));
    REQUIRE(stables().buy_horse(*mira, stable::SOUND, false));
    stables().Wishes.Breeding = true;
    season(*hanna);
    CHECK(stables().horses(*vera).size() == 1);                 // she had only rented ones
    season(*hanna);
    CHECK(stables().horses(*vera).size() == 2);
    // in the end they have better ones than the town sells, and no horse stands about
    for (int i = 0; i < 24; ++i) season(*hanna, 90);
    for (const auto& girl : {mira, vera}) {
        const auto hers = stables().horses(*girl);
        REQUIRE(hers.size() == 2);
        for (const auto* horse : hers) CHECK(horse->Quality > stable::breed(stable::FINE).Most);
    }
    CHECK(stables().horses().size() == 4);

    // without it the horses wait for the player
    stables().Wishes.Young = false;
    season(*hanna);
    CHECK(stables().horses().size() == 5);
    CHECK(stables().free_horse());
}

TEST_CASE("Stable: some of the best fighters want a horse, and it stays hers") {
    for (const auto& [name, first] : {std::make_pair("Eowyn", true), std::make_pair("Freya", true), std::make_pair("Xena", false), std::make_pair("Arwen", false)}) {
        const auto* star = league::star(name);
        REQUIRE(star);
        CHECK((first ? star->Fighter.Terms.Wish : star->Fighter.Terms.Second) == transfers::HORSE);
    }
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto eowyn = transfers::star_from_file("Eowyn");
    REQUIRE(eowyn);
    auto& league = g_Game->league();
    const auto found = std::find_if(league.fighters().begin(), league.fighters().end(), [](const auto& entry) { return entry.second.Name == "Eowyn"; });
    REQUIRE(found != league.fighters().end());
    CHECK_FALSE(league.transfers().fulfils(transfers::HORSE, found->second));
    auto mira = new_racer(arena);
    settle(*mira);
    REQUIRE(stables().buy_horse(*mira, stable::FINE, false));
    CHECK(league.transfers().fulfils(transfers::HORSE, found->second));     // one stands in the stables for her
}

TEST_CASE("Stable: a horse that is a present") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    auto runa = woman(85, "Runa");
    arena.add_girl(runa);
    refresh(*runa, JOB_RESTING, JOB_FIGHTARENAGIRLS);
    auto& league = g_Game->league();
    league.sign_up();
    REQUIRE(league.find(*runa));
    const int id = league.find(*runa)->Id;
    CHECK_FALSE(stables().wants_horse(*runa));
    {
        tinyxml2::XMLDocument doc;
        auto* root = doc.NewElement("League");
        doc.InsertEndChild(root);
        league.save(*root);
        for (auto* node = root->FirstChildElement(); node; node = node->NextSiblingElement()) {
            if (node->IntAttribute("Id", -1) != id || !node->Attribute("Girl")) continue;
            node->SetAttribute("Wish", "horse");
        }
        league.load(root);
    }
    REQUIRE(stables().wants_horse(*runa));
    CHECK_FALSE(league.transfers().fulfils(transfers::HORSE, *league.find(*runa)));
    CHECK(league.transfers().wish_text(transfers::HORSE, *league.find(*runa)) == "a horse of her own");
    REQUIRE(stables().buy_horse(*runa, stable::SOUND, false));
    CHECK(league.transfers().fulfils(transfers::HORSE, *league.find(*runa)));
    CHECK(stables().horses(*runa).empty());                     // she does not race with it
    CHECK_FALSE(stables().buy_horse(*runa, stable::SOUND, false));
    CHECK_FALSE(stables().sell(stables().horses()[0].Id));
    stables().release(*runa);
    stables().begin_week();
    CHECK(stables().owns_horse(*runa));

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Stable");
    doc.InsertEndChild(root);
    stables().Wishes.Breeding = true;
    stables().Wishes.Young = false;
    stables().save(*root);
    stables().load(root);
    CHECK(stables().owns_horse(*runa));
    CHECK(stables().Wishes.Breeding);
    CHECK_FALSE(stables().Wishes.Young);

    // when she goes, the horse goes with her
    arena.remove_girl(runa.get());
    stables().begin_week();
    CHECK(stables().horses().empty());
}

TEST_CASE("Stable: the herd grows with a good rancher, and breeding for sale is not the best work") {
    const test_game::sNames names;
    double last = 0;
    for (const int level : {50, 70, 90}) {
        double herd = 0, profit = 0, beasts = 0;
        constexpr int GAMES = 6, WEEKS = 156;
        for (const bool horses : {true, false}) {
            for (int run = 0; run < GAMES; ++run) {
                g_Dice.seed(run);
                test_game::sHeadlessGame game;
                auto& farm = new_farm();
                auto hanna = new_rancher(farm, level);
                stables().Wishes.Breeding = horses;
                for (int week = 0; week < WEEKS; ++week) {
                    refresh(*hanna, JOB_RANCHER, JOB_RESTING);
                    farm.m_Finance.zero();
                    std::fill(std::begin(farm.m_Produce), std::end(farm.m_Produce), 0);
                    farm.RunShift(false);
                    stables().week_end();
                    if (week >= 104) {
                        const double value = farm.m_Finance.total_profit() + produce::worth(produce::BEASTS, farm.m_Produce[produce::BEASTS]) +
                                             produce::worth(produce::FOOD, farm.m_Produce[produce::FOOD]);
                        (horses ? profit : beasts) += value / (WEEKS - 104) / GAMES;
                    }
                    g_Game->advance_date();
                }
                if (horses) herd += stables().herd() / GAMES;
            }
        }
        MESSAGE("rancher " << level << ": herd " << herd << " after three years; a shift brings " << profit << " with horses for sale and " << beasts << " with beasts in the third year");
        CHECK(herd + stable::YOUNG > stable::breed(stable::FINE).Most);
        CHECK(herd > last);
        CHECK(profit > 0);
        CHECK(profit < beasts);
        last = herd;
    }
}

namespace {
    /// What one woman brings in a week, in each of three years, after all she costs but the stables themselves.
    enum ESport { RENTS, OWN_HORSES, WITH_SPARE, FARM_HORSES, FIGHTS };
    std::array<double, 3> yearly(ESport sport, int level, int games) {
        std::array<double, 3> result{};
        for (int run = 0; run < games; ++run) {
            g_Dice.seed(100 + run);
            test_game::sHeadlessGame game;
            auto& arena = new_arena();
            auto mira = woman(level);
            arena.add_girl(mira);
            cBuilding* farm = sport == FARM_HORSES ? &new_farm() : nullptr;
            auto rancher = farm ? new_rancher(*farm, 70) : nullptr;
            for (int week = 0; week < 156; ++week) {
                if (sport == FIGHTS) refresh(*mira, JOB_RESTING, JOB_FIGHTARENAGIRLS);
                else refresh(*mira);
                // as in the plan: horses of her own after the first season, better ones from the second year
                if ((sport == OWN_HORSES || sport == WITH_SPARE) && week >= 13) stables().Wishes = {week < 52 ? stable::SOUND : stable::FINE, sport == WITH_SPARE, true, true};
                if (farm) {
                    refresh(*rancher, JOB_RANCHER, JOB_RESTING);
                    farm->m_Finance.zero();
                    stables().Wishes = {first_horses(week), false, week >= 13, true, true, true};
                }
                if (sport == FIGHTS && week >= 13) {
                    g_Game->armory().Wishes.Grade = week < 52 ? kit::DECENT : kit::EXCELLENT;
                    g_Game->armory().Wishes.Accessories = g_Game->armory().Wishes.Buys = true;
                }
                arena.m_Finance.zero();
                g_Game->armory().begin_week();
                stables().begin_week();
                if (farm) farm->RunShift(false);
                arena.RunShift(false);
                arena.RunShift(true);
                g_Game->league().play_out();
                g_Game->races().play_out();
                g_Game->armory().week_end();
                stables().week_end();
                result[week / 52] += arena.m_Finance.total_profit() / 52.0 / games;
                // what the herd costs and the sold horses bring
                if (farm) result[week / 52] += farm->m_Finance.total_profit() / 52.0 / games;
                next_week();
            }
        }
        const char* names[] = {"rented horses", "own horses", "own horses and a spare one", "horses of the farm", "fights"};
        MESSAGE(level << ", " << std::string(names[sport]) << ": " << result[0] << ", " << result[1] << ", " << result[2] << " gold a week in the three years");
        return result;
    }
}

TEST_CASE("Stable: with horses from the town a racer brings in 50 to 70 percent of a gladiator") {
    const test_game::sNames names;
    const auto own = yearly(OWN_HORSES, 60, 8), fights = yearly(FIGHTS, 60, 8), rents = yearly(RENTS, 60, 4);
    CHECK(own[1] > 0.5 * fights[1]);
    CHECK(own[1] < 0.7 * fights[1]);
    CHECK(own[1] > rents[1]);               // her own horses pay for themselves
    CHECK(own[2] > own[1]);
    // in the third year the horses of the farm are better than those of the town, and she earns no more than a fighter
    const auto farm = yearly(FARM_HORSES, 60, 8);
    CHECK(farm[2] > own[2]);
    CHECK(farm[2] < fights[2]);
}

TEST_CASE("Stable: the weeks of the game feed the horses, race them and buy better ones") {
    test_game::sHeadlessGame game;
    auto& arena = new_arena();
    std::vector<std::shared_ptr<sGirl>> girls{new_racer(arena, 65, "Mira"), new_racer(arena, 60, "Vera")};
    stables().Wishes = {stable::SOUND, false, true, true};
    for (int week = 0; week < 20; ++week) {
        for (auto& girl : girls) refresh(*girl);
        g_Game->NextWeek();
    }
    CHECK(stables().horses().size() == 4);
    for (auto& girl : girls) {
        CHECK(stables().horses(*girl).size() == 2);
        CHECK(stables().team(*girl).Together > 5);
        CHECK(stables().team(*girl).Chariot == stable::STEPS);
        CHECK(girl->m_Racing.Races > 10);
    }
    CHECK(arena.m_Finance.total_upkeep() >= 4 * stable::FODDER);
}

TEST_CASE("Stable: the screen buys, orders and sells") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1024, 768)}) {
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        auto& arena = new_arena(false);
        auto mira = new_racer(arena, 70, "Mira"), vera = new_racer(arena, 60, "Vera");
        mira->m_Racing.Experience = 50;
        g_Game->races().sign_up();
        ui.open(std::make_shared<cScreenStable>(), arena);
        CHECK(ui.text("StoreTxt").find("no stables yet") != std::string::npos);
        CHECK(ui.widget("GiveButton")->IsDisabled());
        REQUIRE(arena::buy(arena, arena::STABLES));
        ui.screen->init(false);
        CHECK(ui.text("RacersHeading") == "Your Racers (2)");
        CHECK(ui.text("WomanHeading") == "Mira Hale");
        const auto offers = ui.screen->get_id("OfferList");
        CHECK(ui.screen->GetListBoxSize(offers) == 4);
        ui.screen->SetSelectedItemInList(offers, 0);
        ui.click("GiveButton");
        ui.click("GiveButton");
        ui.click("SpareButton");
        CHECK(stables().horses(*mira).size() == 3);
        CHECK(ui.screen->GetListBoxSize(offers) == 7);
        ui.screen->SetSelectedItemInList(offers, 2);
        ui.click("GiveButton");
        CHECK(stables().drive(*mira).Chariot == 4);
        ui.click("OrderButton");
        CHECK(stables().orders(JOB_BLACKSMITH) == 1);
        CHECK(ui.widget("OrderButton")->IsDisabled());
        ui.save("stable_order");
        ui.click("CancelButton");
        CHECK(stables().orders(JOB_BLACKSMITH) == 0);
        ui.click("OrderButton");
        ui.screen->SetSelectedItemInList(offers, 1);
        ui.click("GiveButton");                         // now one is free
        for (int i = 0; i < 9; ++i) stables().raced(*mira);
        std::string name;
        while (name.empty()) name = stables().hurt(*mira);
        ui.screen->init(false);
        ui.check_texts({"StoreTxt", "WomanTxt", "OfferTxt", "BreedTxt"});
        const auto& all = stables().horses();
        const auto free = std::find_if(all.begin(), all.end(), [](const auto& horse) { return horse.Girl == 0; });
        REQUIRE(free != all.end());
        ui.screen->SetSelectedItemInList(offers, 4 + free->Id);
        CHECK_FALSE(ui.widget("SellButton")->IsDisabled());
        ui.check_texts({"OfferTxt"});
        ui.save("stable");
        ui.click("SellButton");
        CHECK(all.size() == 3);
        CHECK(ui.text("HerdTxt") == "You have no farm.");
        auto& farm = new_farm();
        auto hanna = new_rancher(farm, 70, "Hannelore");
        ui.screen->init(false);
        ui.check_texts({"HerdTxt"});
        ui.click("HerdToggle");
        CHECK(stables().Wishes.Breeding);
        CHECK(ui.text("HerdTxt").find("Hannelore Hale looks after it") != std::string::npos);
        ui.check_texts({"HerdTxt"});
        ui.save("stable_herd");
        ui.click("BreedButton");
        ui.choose(2);
        CHECK(stables().Wishes.Breed == stable::FINE);
        ui.check_texts({"BreedTxt"});
        ui.click("ReleaseButton");
        CHECK_FALSE(stables().has_anything(*mira));
        for (const char* name : {"RacerList", "OfferList", "GiveButton", "SpareButton", "OrderButton", "CancelButton", "SellButton", "ReleaseButton",
                                 "BreedButton", "SpareToggle", "GearToggle", "BuysToggle", "HerdToggle", "YoungToggle", "HerdTxt", "BackButton"}) ui.check_texts({name});
    }
}
