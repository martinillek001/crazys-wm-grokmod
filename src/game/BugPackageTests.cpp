/*
 * The bugs that the independent analysis of 25 December found (its part 5), as far as they can be tested without a
 * window: B8 to B40 without those that AnalysisFixesTests.cpp covers.
 */

#include "doctest.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <tinyxml2.h>
#include "Constants.h"
#include "HeadlessTestGame.h"
#include "cEvents.h"
#include "cGangManager.hpp"
#include "cGirls.h"
#include "cGold.h"
#include "cInventory.h"
#include "cObjectiveManager.hpp"
#include "cRival.h"
#include "cRng.h"
#include "cShop.h"
#include "Factions.h"
#include "Inventory.h"
#include "buildings/cDungeon.h"
#include "character/cCustomers.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "jobs/IBuildingShift.h"
#include "jobs/cBasicJob.h"
#include "jobs/cJobManager.h"
#include "jobs/sGirlShiftData.h"
#include "traits/ITraitsCollection.h"
#include "traits/ids.h"

extern cRng g_Dice;

namespace {
    namespace fs = std::filesystem;

    std::shared_ptr<sGirl> new_girl() {
        auto girl = g_Game->girl_pool().CreateRandomGirl(SpawnReason::RECRUITED, 20);
        REQUIRE(girl);
        g_Game->girl_pool().TakeGirl(girl.get());
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_OBEDIENCE, 100);
        return girl;
    }

    std::string read(const fs::path& path) {
        std::ifstream in(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), {}};
    }

    std::string function_body(const std::string& script, const std::string& name) {
        const auto start = script.find("function " + name + "(");
        REQUIRE(start != std::string::npos);
        const auto end = script.find("\nfunction ", start + 1);
        return script.substr(start, end == std::string::npos ? std::string::npos : end - start);
    }

    sObjective& objective(int type, int reward) {
        g_Game->objective_manager().CreateNewObjective();
        sObjective& result = *g_Game->get_objective();
        result.m_Objective = type;
        result.m_Reward = reward;
        result.m_Difficulty = 0;
        result.m_Limit = -1;
        result.m_Target = 1;
        result.m_SoFar = 0;
        return result;
    }
}

TEST_CASE("bug package: a matron without the cure in stock does not stop a disease") {
    test_game::sHeadlessGame game;
    auto matron = new_girl();
    game.brothel->add_girl(matron);
    matron->m_DayJob = matron->m_NightJob = JOB_MATRON;
    auto girl = new_girl();
    for (const char* trait : {traits::AIDS, traits::HERPES, traits::CHLAMYDIA, traits::SYPHILIS}) girl->lose_trait(trait);
    girl->gain_trait(traits::SYPHILIS);
    game.brothel->add_girl(girl);
    girl->m_DayJob = girl->m_NightJob = JOB_RESTING;

    girl->set_stat(STAT_HEALTH, 90);
    cGirls::updateSTD(*girl);
    CHECK(girl->health() < 90);     // some of her traits may soften it
    CHECK(girl->has_active_trait(traits::SYPHILIS));

    // with the cure she is given it, and loses nothing
    const sInventoryItem* cure = g_Game->inventory_manager().GetItem("Syphilis Cure");
    REQUIRE(cure);
    g_Game->player().inventory().add_item(cure);
    girl->set_stat(STAT_HEALTH, 90);
    cGirls::updateSTD(*girl);
    CHECK_FALSE(girl->has_active_trait(traits::SYPHILIS));
    CHECK(girl->health() >= 90);
    CHECK_FALSE(g_Game->player().has_item("Syphilis Cure"));
}

TEST_CASE("bug package: a body in the dungeon does not cost the next prisoner her week") {
    test_game::sHeadlessGame game;
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 4; ++i) {
        girls.push_back(new_girl());
        g_Game->dungeon().AddGirl(girls.back(), DUNGEON_GIRLKIDNAPPED);
    }
    auto& cells = g_Game->dungeon().girls();
    REQUIRE(cells.size() == 4);
    for (int i : {0, 1}) {
        cells[i].m_Girl->set_stat(STAT_HEALTH, 0);
        cells[i].m_Reason = DUNGEON_DEAD;
    }
    REQUIRE(girls[0]->is_dead());
    const int weeks = cells[2].m_Weeks;
    g_Game->dungeon().Update();
    REQUIRE(cells.size() == 2);
    CHECK(cells[0].m_Girl == girls[2]);
    CHECK(cells[0].m_Weeks == weeks + 1);
    CHECK(cells[1].m_Weeks == weeks + 1);
}

TEST_CASE("bug package: an objective gives the reward it names") {
    test_game::sHeadlessGame game;
    SUBCASE("items, and no gold with them") {
        for (int difficulty : {0, 3}) {
            objective(OBJECTIVE_HAVEXGOONS, REWARD_ITEM).m_Difficulty = difficulty;
            const int gold = g_Game->gold().ival();
            const int items = g_Game->player().inventory().get_num_items();
            game.sink->messages.clear();
            g_Game->objective_manager().PassObjective();
            CHECK(g_Game->player().inventory().get_num_items() == items + std::max(1, difficulty));
            CHECK(g_Game->gold().ival() == gold);
            CHECK(game.sink->has_message_containing(difficulty == 0 ? "get one item:" : "get 3 items:"));
        }
    }
    SUBCASE("slave girls are slaves") {
        objective(OBJECTIVE_HAVEXGOONS, REWARD_GIRLS);
        g_Game->objective_manager().PassObjective();
        // stage 1 of the house: she takes a room in the house of the player
        auto& house = *g_Game->buildings().building_with_type(BuildingType::HOUSE);
        CHECK(g_Game->dungeon().girls().empty());
        REQUIRE(house.num_girls() == 1);
        CHECK(house.girls().get_girl(0)->is_slave());
    }
    SUBCASE("the attack on a rival is asked for") {
        g_Game->rivals().CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 20000, 3, 12, 5);
        REQUIRE(g_Game->rivals().GetRandomRivalToSabotage());
        bool asked = false;
        for (int i = 0; i < 1000 && !asked; ++i) {
            g_Game->objective_manager().CreateNewObjective();
            asked = g_Game->get_objective()->m_Objective == OBJECTIVE_LAUNCHSUCCESSFULATTACK;
        }
        CHECK(asked);
    }
}

TEST_CASE("bug package: letting a girl off is not a punishment, and no gold is taken for a tattoo without room") {
    const std::string punish = function_body(read("Resources/Scripts/API.lua"), "PunishGirl");
    const auto nothing = punish.find("if choice == 4 then");
    REQUIRE(nothing != std::string::npos);
    CHECK(punish.find("return", nothing) < punish.find("change_obedience"));
    CHECK(punish.find("return", nothing) < punish.find("clear_refusals"));

    const std::string office = read("Resources/Scripts/Office.lua");
    const auto full = office.find("choice < 4 and girl:has_trait(wm.TRAITS.HEAVILY_TATTOOED)");
    REQUIRE(full != std::string::npos);
    CHECK(full < office.find("wm.TakePlayerGold(100)"));

    // oral sex in the dungeon taught her anal sex
    CHECK(read("Resources/Scripts/DefaultInteract.lua").find("girl:oralsex(1)") != std::string::npos);
}

TEST_CASE("bug package: a save keeps the shop, and the reports and the accounts of the last week") {
    test_game::sHeadlessGame game;
    auto girl = new_girl();
    game.brothel->add_girl(girl);
    girl->m_DayJob = girl->m_NightJob = JOB_RESTING;
    g_Game->NextWeek();
    game.brothel->m_Finance.brothel_work(1234);
    game.brothel->m_TotalCustomers = 17;
    girl->AddMessage("${name} was seen by the test.", EImageBaseType::PROFILE, EVENT_WARNING);
    auto fight = std::make_shared<CombatReport>();
    fight->rounds = {"first", "second"};
    game.brothel->m_Events.AddMessage("A fight.", EVENT_DANGER, fight);

    std::map<std::string, int> shelves;
    g_Game->shop().IterateItems([&](const sInventoryItem* item, int count) { shelves[item->m_Name] = count; });
    REQUIRE_FALSE(shelves.empty());
    const int profit = game.brothel->m_Finance.total_profit();
    const int reports = girl->GetEvents().GetNumEvents();
    const int town = g_Game->factions().GetEvents().GetNumEvents();
    const auto news = g_Game->week_news().size();
    const std::string name = girl->FullName();

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->SaveGame(*root);

    for (int i = 0; i < 2; ++i) {
        auto before = std::move(g_Game);
        g_Game = IGame::CreateGame();
        g_Game->set_message_sink(game.sink);
        g_Game->LoadGame(*root, [](std::string) {});
        std::map<std::string, int> loaded;
        g_Game->shop().IterateItems([&](const sInventoryItem* item, int count) { loaded[item->m_Name] = count; });
        CHECK(loaded == shelves);
        cBuilding& brothel = g_Game->buildings().get_building(0);
        CHECK(brothel.m_Finance.total_profit() == profit);
        CHECK(brothel.m_TotalCustomers == 17);
        REQUIRE(brothel.m_Events.HasDanger());
        bool fought = false;
        for (int e = 0; e < brothel.m_Events.GetNumEvents(); ++e) {
            const CEvent& event = brothel.m_Events.GetMessage(e);
            if (event.IsCombat()) fought = event.GetReport()->rounds == fight->rounds;
        }
        CHECK(fought);
        const sGirl* same = brothel.girls().get_first_girl([&](const sGirl& g) { return g.FullName() == name; });
        REQUIRE(same);
        CHECK(same->GetEvents().GetNumEvents() == reports);
        CHECK(same->GetEvents().HasWarning());
        CHECK(g_Game->factions().GetEvents().GetNumEvents() == town);
        CHECK(g_Game->week_news().size() == news);
        // the next week starts with empty accounts, as without loading
        g_Game->NextWeek();
        CHECK(g_Game->buildings().get_building(0).m_Finance.total_profit() < 1000);
        g_Game = std::move(before);
    }
}

TEST_CASE("bug package: the gold a thief is caught with goes back to the house") {
    g_Dice.seed(3);     // the gang does not catch every thief
    test_game::sHeadlessGame game;
    auto girl = new_girl();
    game.brothel->add_girl(girl);
    girl->set_slave();
    girl->house(100);
    girl->set_stat(STAT_OBEDIENCE, 0);
    girl->set_stat(STAT_PCLOVE, -80);
    girl->set_stat(STAT_PCFEAR, 0);
    girl->m_Money = 5000;
    auto made_shift = IBuildingShift::create(game.brothel);
    IBuildingShift& shift_of_brothel = *made_shift;
    auto pay = [&]() {
        sGirlShiftData shift(girl.get(), &shift_of_brothel, JOB_RESTING);
        shift.Earnings = 1000;
        const int before = girl->m_Money;
        g_Game->job_manager().CalculatePay(shift);
        return girl->m_Money - before;
    };
    const int kept = pay();
    CHECK(kept >= 150);

    while (g_Game->gang_manager().GetNumHireableGangs() < 1) g_Game->gang_manager().AddNewGang();
    g_Game->gang_manager().HireGang(0);
    sGang* gang = g_Game->gang_manager().GetGang(0);
    REQUIRE(gang);
    gang->m_Num = 15;
    gang->m_MissionID = MISS_SPYGIRLS;
    gang->m_Stats[STAT_INTELLIGENCE] = 100;
    girl->set_stat(STAT_INTELLIGENCE, 1);
    girl->set_stat(STAT_PCFEAR, 0);
    const int income = game.brothel->m_Finance.total_income();
    CHECK(pay() == 0);
    CHECK(game.brothel->m_Finance.total_income() - income == 1000);
    CHECK(girl->pcfear() > 0);
}

TEST_CASE("bug package: a healthy dancer does not catch what only sex passes on") {
    test_game::sHeadlessGame game;
    auto girl = new_girl();
    game.brothel->add_girl(girl);
    const auto sick = {traits::AIDS, traits::HERPES, traits::CHLAMYDIA, traits::SYPHILIS};
    int caught = 0;
    for (int i = 0; i < 3000; ++i) {
        for (const char* trait : sick) girl->lose_trait(trait);
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_HAPPINESS, 100);        // an unhappy addict may run away, and then who knows what she catches
        sCustomer customer = g_Game->GetCustomer(*game.brothel);
        for (const char* trait : sick) customer.gain_trait(trait);
        std::string message;
        SKILLS act = SKILL_STRIP;
        cGirls::GirlFucks(girl.get(), false, &customer, false, message, act, false);
        for (const char* trait : sick) caught += girl->has_active_trait(trait);
        girl->GetEvents().Clear();
    }
    CHECK(caught == 0);
}

TEST_CASE("bug package: an injury can cost a girl her toughness") {
    test_game::sHeadlessGame game;
    int lost = 0;
    for (int i = 0; i < 200; ++i) {
        sGirl girl(true);
        girl.gain_trait(traits::TOUGH);
        bool said = false;
        cGirls::GirlInjured(girl, 100, [&](std::string text) {
            said = said || text.find("less Tough") != std::string::npos;
        });
        CHECK(said == !girl.has_active_trait(traits::TOUGH));
        lost += said;
    }
    CHECK(lost > 0);
}

TEST_CASE("bug package: the code asks only for items that exist") {
    test_game::sHeadlessGame game;
    const std::regex call(R"re((?:has_item|GetItem|AutomaticFoodItemUse|AutomaticItemUse|AutomaticSlotlessItemUse)\((?:girl, *)?"([^"]+)")re");
    const std::regex drug(R"re(AddictBuysDrugs\([^,]+, *"([^"]+)")re");
    std::set<std::string> missing;
    for (const auto& file : fs::recursive_directory_iterator("src/game")) {
        const std::string name = file.path().filename().string();
        if (file.path().extension() != ".cpp" || name.find("Tests.cpp") != std::string::npos) continue;
        const std::string text = read(file.path());
        for (const auto& pattern : {call, drug}) {
            for (std::sregex_iterator it(text.begin(), text.end(), pattern), end; it != end; ++it) {
                if (!g_Game->inventory_manager().GetItem((*it)[1].str())) missing.insert((*it)[1].str() + " in " + name);
            }
        }
    }
    std::string list;
    for (const auto& item : missing) list += "\n  " + item;
    CAPTURE(list);
    CHECK(missing.empty());
}

TEST_CASE("bug package: the player reads no notes of the developers") {
    for (const char* path : {"src/game/cGirls.cpp", "src/game/jobs/src/Treatment.cpp", "src/game/cObjectiveManager.cpp",
                             "src/game/buildings/src/brothel/cBrothel.cpp", "src/game/cInventory.cpp"}) {
        CAPTURE(path);
        const std::string text = read(path);
        REQUIRE_FALSE(text.empty());
        for (const char* note : {"text not done", "ot implemented yet", "IMPOSSIBRU", "error code::"}) {
            CAPTURE(note);
            CHECK(text.find(note) == std::string::npos);
        }
    }
    for (const auto& file : fs::directory_iterator("Resources/Characters")) {
        CHECK(file.path().filename().string().rfind("test", 0) != 0);
    }
}

TEST_CASE("trait progress: every step counts in full, and it fades after ten weeks without one") {
    test_game::sHeadlessGame game;
    auto girl = std::make_shared<sGirl>(false);
    girl->lose_trait(traits::TOUGH);
    for (int i = 1; i < 20; ++i) {
        REQUIRE_FALSE(cGirls::PossiblyGainNewTrait(*girl, traits::TOUGH, 50, ""));
        REQUIRE(girl->get_trait_progress().at(traits::TOUGH) == 50 * i);
    }
    SUBCASE("the last step gives the trait") {
        CHECK(cGirls::PossiblyGainNewTrait(*girl, traits::TOUGH, 50, ""));
        CHECK(girl->has_active_trait(traits::TOUGH));
        CHECK(girl->get_trait_progress().count(traits::TOUGH) == 0);
        for (int i = 1; i < 20; ++i) REQUIRE_FALSE(cGirls::PossiblyLoseExistingTrait(*girl, traits::TOUGH, 50, ""));
        CHECK(girl->get_trait_progress().at(traits::TOUGH) == -950);
        CHECK(cGirls::PossiblyLoseExistingTrait(*girl, traits::TOUGH, 50, ""));
        CHECK_FALSE(girl->has_active_trait(traits::TOUGH));
    }
    SUBCASE("without another step") {
        for (int week = 1; week < 10; ++week) girl->DecayTemp();
        CHECK(girl->get_trait_progress().at(traits::TOUGH) == 950);
        girl->DecayTemp();
        CHECK(girl->get_trait_progress().at(traits::TOUGH) == 665);
    }
}

TEST_CASE("trait progress: a trait she was born with counts like one she gained") {
    test_game::sHeadlessGame game;
    auto girl = std::make_shared<sGirl>(false);
    auto& born = girl->raw_traits();
    for (const char* trait : {traits::NERVOUS, traits::TOUGH, traits::SINGER}) girl->lose_trait(trait);
    born.add_inherent_trait(traits::NERVOUS);
    born.add_inherent_trait(traits::SINGER, false);       // it sleeps in her
    born.update();
    REQUIRE(girl->has_active_trait(traits::NERVOUS));

    // she cannot gain it once more, but she can lose it
    CHECK_FALSE(cGirls::PossiblyGainNewTrait(*girl, traits::NERVOUS, 1000, ""));
    CHECK(girl->get_trait_progress().empty());
    CHECK_FALSE(cGirls::PossiblyLoseExistingTrait(*girl, traits::NERVOUS, 500, ""));
    CHECK(cGirls::PossiblyLoseExistingTrait(*girl, traits::NERVOUS, 500, ""));
    CHECK_FALSE(girl->has_active_trait(traits::NERVOUS));
    CHECK_FALSE(cGirls::PossiblyLoseExistingTrait(*girl, traits::NERVOUS, 1000, ""));

    // one that sleeps in her wakes twice as fast
    CHECK_FALSE(cGirls::PossiblyGainNewTrait(*girl, traits::SINGER, 499, ""));
    CHECK(cGirls::PossiblyGainNewTrait(*girl, traits::SINGER, 1, ""));
    CHECK(girl->has_active_trait(traits::SINGER));

    // and so does one she got rid of
    girl->gain_trait(traits::SMOKER);
    girl->lose_trait(traits::SMOKER, true);
    REQUIRE_FALSE(girl->has_active_trait(traits::SMOKER));
    CHECK(girl->gain_trait(traits::SMOKER));
    CHECK(girl->has_active_trait(traits::SMOKER));
}

TEST_CASE("trait progress: a year of good work gives the traits of a job") {
    g_Dice.seed(271u);
    test_game::sHeadlessGame game;
    struct sCase { JOBS Job; const char* Trait; };
    for (const sCase& c : {sCase{JOB_FARMER, traits::FARMER}, sCase{JOB_FARMER, traits::TOUGH}, sCase{JOB_ACTRESS, traits::ACTRESS},
                           sCase{JOB_WAITRESS, traits::WAITRESS}, sCase{JOB_DOCTOR, traits::DOCTOR}}) {
        CAPTURE(c.Job);
        CAPTURE(c.Trait);
        const auto* job = dynamic_cast<const cBasicJob*>(g_Game->job_manager().get_job(c.Job));
        REQUIRE(job);
        auto girl = std::make_shared<sGirl>(false);
        for (STATS stat : StatsRange) girl->set_stat(stat, 90);
        for (SKILLS skill : SkillsRange) girl->set_skill_direct(skill, 90);
        girl->lose_trait(c.Trait);
        int shifts = 0;
        while (!girl->has_active_trait(c.Trait) && shifts < 104) {
            job->gains().gain_traits(*girl, 250);
            ++shifts;
        }
        CHECK(girl->has_active_trait(c.Trait));
        CHECK(shifts > 20);
    }
}
