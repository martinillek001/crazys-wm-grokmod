/*
 * Tests for the global anti-preg setting ("user.antipreg"): "Per girl" (default), "All on" and "All off".
 */

#include <memory>
#include <vector>
#include <set>
#include <map>
#include <string>
#include <sstream>
#include <tinyxml2.h>
#include "doctest.h"
#include "IGame.h"
#include "cGameSettings.h"
#include "character/cCustomers.h"
#include "character/sGirl.h"
#include "character/lust.h"
#include "character/pregnancy.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "buildings/brothel/cBrothel.h"
#include "HeadlessTestGame.h"
#include "cGirls.h"
#include "cGold.h"
#include "cRng.h"
#include "cTariff.h"
#include "traits/ids.h"
#include "jobs/EventActs.h"
#include "jobs/IBuildingShift.h"
#include "jobs/cGenericJob.h"
#include "jobs/cGirlShift.h"
#include "jobs/sGirlShiftData.h"
#include "jobs/cJobManager.h"

extern cRng g_Dice;

namespace settings {
    extern const char* USER_ANTIPREG;
    extern const char* PREG_CONTRA_FAIL;
    extern const char* PREG_CHANCE_GIRL;
    extern const char* PREG_CHANCE_PLAYER;
    extern const char* PREG_CHANCE_CUST;
}

namespace {
    struct GameWithSettings {
        GameWithSettings() {
            if (!g_Game) {
                g_Game = IGame::CreateGame();
                g_Game->NewGame([](std::string) {});
            }
            old = g_Game->settings().get_str(settings::USER_ANTIPREG);
        }
        ~GameWithSettings() {
            g_Game->settings().set_value(settings::USER_ANTIPREG, old);
        }
        void set(const std::string& mode) { g_Game->settings().set_value(settings::USER_ANTIPREG, mode); }
        std::string old;
    };
}

TEST_CASE("the anti-preg setting has three modes, and unknown values mean per girl") {
    CHECK(anti_preg_mode_from_string("Per girl") == EAntiPregMode::PER_GIRL);
    CHECK(anti_preg_mode_from_string("All on") == EAntiPregMode::ALL_ON);
    CHECK(anti_preg_mode_from_string("All off") == EAntiPregMode::ALL_OFF);
    CHECK(anti_preg_mode_from_string("") == EAntiPregMode::PER_GIRL);
    CHECK(anti_preg_mode_from_string("something else") == EAntiPregMode::PER_GIRL);

    CHECK(std::string(anti_preg_mode_name(EAntiPregMode::PER_GIRL)) == "Per girl");
    CHECK(std::string(anti_preg_mode_name(EAntiPregMode::ALL_ON)) == "All on");
    CHECK(std::string(anti_preg_mode_name(EAntiPregMode::ALL_OFF)) == "All off");
}

TEST_CASE("the effective anti-preg decision depends on the girl and the global mode") {
    // per girl: the girl's own setting decides
    CHECK(wants_anti_preg(true, EAntiPregMode::PER_GIRL));
    CHECK_FALSE(wants_anti_preg(false, EAntiPregMode::PER_GIRL));
    // all on: every girl uses it
    CHECK(wants_anti_preg(true, EAntiPregMode::ALL_ON));
    CHECK(wants_anti_preg(false, EAntiPregMode::ALL_ON));
    // all off: no girl uses it
    CHECK_FALSE(wants_anti_preg(true, EAntiPregMode::ALL_OFF));
    CHECK_FALSE(wants_anti_preg(false, EAntiPregMode::ALL_OFF));

    // a girl who cannot use it at the moment does not, whatever the settings say
    for (auto mode : {EAntiPregMode::PER_GIRL, EAntiPregMode::ALL_ON, EAntiPregMode::ALL_OFF}) {
        CHECK_FALSE(wants_anti_preg(true, mode, true));
        CHECK_FALSE(wants_anti_preg(false, mode, true));
    }
}

TEST_CASE("the global anti-preg setting is per girl by default and decides for a girl") {
    GameWithSettings game;
    CHECK(game.old == "Per girl");
    CHECK(anti_preg_mode() == EAntiPregMode::PER_GIRL);

    sGirl girl(true);
    girl.m_UseAntiPreg = true;
    CHECK(girl_uses_anti_preg(girl));
    girl.m_UseAntiPreg = false;
    CHECK_FALSE(girl_uses_anti_preg(girl));

    game.set("All on");
    girl.m_UseAntiPreg = false;
    CHECK(girl_uses_anti_preg(girl));
    girl.m_UseAntiPreg = true;
    CHECK(girl_uses_anti_preg(girl));

    game.set("All off");
    girl.m_UseAntiPreg = true;
    CHECK_FALSE(girl_uses_anti_preg(girl));
    girl.m_UseAntiPreg = false;
    CHECK_FALSE(girl_uses_anti_preg(girl));

    // the global setting does not change the girl's own setting
    girl.m_UseAntiPreg = true;
    CHECK(girl.m_UseAntiPreg);
}

TEST_CASE("anti-preg can be suppressed temporarily, even if the global setting is all on") {
    GameWithSettings game;
    sGirl girl(true);
    girl.m_UseAntiPreg = true;
    game.set("All on");
    REQUIRE(girl_uses_anti_preg(girl));
    {
        ScopedAntiPregSuppression outer;
        CHECK_FALSE(girl_uses_anti_preg(girl));
        {
            ScopedAntiPregSuppression inner;
            CHECK_FALSE(girl_uses_anti_preg(girl));
        }
        CHECK_FALSE(girl_uses_anti_preg(girl));
    }
    CHECK(girl_uses_anti_preg(girl));
    CHECK(girl.m_UseAntiPreg);
}

TEST_CASE("the anti-preg decision controls whether a potion is used") {
    GameWithSettings game;
    auto building = std::make_unique<sBrothel>();
    sGirl girl(true);
    girl.m_Building = building.get();
    girl.m_UseAntiPreg = false;

    auto potions_used = [&]() {
        building->m_AntiPreg.Potions = 5;
        building->m_AntiPreg.Used = 0;
        girl.clear_pregnancy();
        girl.m_PregCooldown = 0;
        fertility(girl);
        return building->m_AntiPreg.Used;
    };

    game.set("Per girl");
    CHECK(potions_used() == 0);      // she does not want to use it
    game.set("All on");
    CHECK(potions_used() == 1);      // the global setting makes her use it
    girl.m_UseAntiPreg = true;
    game.set("All off");
    CHECK(potions_used() == 0);
    girl.m_Building = nullptr;
}

TEST_CASE("the anti-preg setting is saved and loaded, and old saves use the default") {
    GameWithSettings game;
    game.set("All off");

    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    g_Game->settings().save_xml(*root);

    // load into fresh settings
    cGameSettings loaded;
    CHECK(loaded.get_str(settings::USER_ANTIPREG) == "Per girl");
    loaded.load_xml(*root->FirstChildElement("Settings"));
    CHECK(loaded.get_str(settings::USER_ANTIPREG) == "All off");

    // an old save has no such entry: the default stays
    tinyxml2::XMLDocument old_doc;
    auto* old_root = old_doc.NewElement("Settings");
    old_doc.InsertEndChild(old_root);
    auto* entry = old_doc.NewElement("Setting");
    entry->SetAttribute("Name", "user.show-numbers");
    entry->SetAttribute("Value", "true");
    old_root->InsertEndChild(entry);
    cGameSettings old_settings;
    old_settings.set_value(settings::USER_ANTIPREG, std::string("All on"));
    old_settings.load_xml(*old_root);
    CHECK(old_settings.get_str(settings::USER_ANTIPREG) == "All on");

    cGameSettings fresh;
    fresh.load_xml(*old_root);
    CHECK(fresh.get_str(settings::USER_ANTIPREG) == "Per girl");
}

// ---- where the girls get their potions, and what can make them pregnant (December 2026) ------------------------------

namespace {
    /// A girl without random traits who does what the player asks for.
    std::shared_ptr<sGirl> willing_girl(int skill = 85) {
        static int number = 0;
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Rhea", "", "Vale " + std::to_string(++number));
        for (SKILLS s : SkillsRange) girl->set_skill_direct(s, skill);
        for (STATS stat : {STAT_CHARISMA, STAT_BEAUTY, STAT_REFINEMENT, STAT_AGILITY, STAT_INTELLIGENCE,
                           STAT_CONFIDENCE, STAT_CONSTITUTION}) girl->set_stat(stat, skill);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE, STAT_LIBIDO}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_PCLOVE, 80);
        girl->set_stat(STAT_MORALITY, -50);
        girl->set_stat(STAT_DIGNITY, -50);
        girl->set_stat(STAT_TIREDNESS, 0);
        return girl;
    }

    /// Any sex makes any girl pregnant, unless she is protected.
    void certain_pregnancy() {
        for (const char* chance : {settings::PREG_CHANCE_GIRL, settings::PREG_CHANCE_PLAYER, settings::PREG_CHANCE_CUST}) {
            g_Game->settings().set_value(chance, sPercent(1.f));
        }
    }
}

TEST_CASE("whether sex can make a girl pregnant now") {
    test_game::sHeadlessGame game;
    auto girl = willing_girl();
    game.brothel->add_girl(girl);
    CHECK(pregnancy_outlook(*girl) == EPregnancyOutlook::NO_POTION);        // a new building has none
    CHECK(may_get_pregnant(*girl));
    game.brothel->m_AntiPreg.Potions = 1;
    CHECK(pregnancy_outlook(*girl) == EPregnancyOutlook::PROTECTED);
    CHECK_FALSE(may_get_pregnant(*girl));
    CHECK(game.brothel->m_AntiPreg.Potions == 1);                           // looking takes no potion
    girl->m_UseAntiPreg = false;
    CHECK(pregnancy_outlook(*girl) == EPregnancyOutlook::NOT_USING);
    CHECK(may_get_pregnant(*girl));

    SUBCASE("not while she is pregnant, nor soon after") {
        girl->set_status(STATUS_PREGNANT);
        CHECK(pregnancy_outlook(*girl) == EPregnancyOutlook::CANNOT);
        girl->clear_pregnancy();
        girl->m_PregCooldown = 2;
        CHECK(pregnancy_outlook(*girl) == EPregnancyOutlook::CANNOT);
    }
    SUBCASE("not if she is barren") {
        girl->gain_trait(traits::STERILE);
        CHECK(pregnancy_outlook(*girl) == EPregnancyOutlook::CANNOT);
    }
    SUBCASE("a girl who is nowhere has no potion") {
        girl->m_UseAntiPreg = true;
        game.brothel->remove_girl(girl.get());
        girl->m_Building = nullptr;
        CHECK(pregnancy_outlook(*girl) == EPregnancyOutlook::NO_POTION);
    }
}

TEST_CASE("the dungeon has anti-preg potions of its own") {
    test_game::sHeadlessGame game;
    auto& stock = g_Game->dungeon().m_AntiPreg;
    auto girl = willing_girl();
    g_Game->dungeon().AddGirl(girl, DUNGEON_GIRLWHIM);
    game.brothel->m_AntiPreg.Potions = 5;                                   // of no use to her
    CHECK_FALSE(stock.available());
    CHECK(pregnancy_outlook(*girl) == EPregnancyOutlook::NO_POTION);
    CHECK(fertility(*girl) > 0);

    SUBCASE("a girl takes one from the stock") {
        CHECK(stock.add(2) == 2);
        CHECK(pregnancy_outlook(*girl) == EPregnancyOutlook::PROTECTED);
        CHECK(fertility(*girl) == 0);
        CHECK(fertility(*girl) == 0);
        CHECK(stock.Potions == 0);
        CHECK(stock.Used == 2);
        CHECK(fertility(*girl) > 0);
        CHECK(game.brothel->m_AntiPreg.Potions == 5);
        g_Game->dungeon().Update();
        CHECK(stock.Used == 0);                                             // a new week
    }
    SUBCASE("Auto Buy buys them, beyond the stock for five times the price") {
        g_Game->gold().misc_credit(1000);
        stock.AutoBuy = true;
        stock.Potions = 1;
        const int price = g_Game->tariff().anti_preg_price(1);
        const int gold = g_Game->gold().ival();
        CHECK(fertility(*girl) == 0);
        CHECK(gold - g_Game->gold().ival() == price);
        CHECK(fertility(*girl) == 0);
        CHECK(fertility(*girl) == 0);
        CHECK(gold - g_Game->gold().ival() == 2 * price + 5 * price);
        CHECK(stock.Potions == 1);
    }
    SUBCASE("a girl who does not use them takes none") {
        stock.Potions = 3;
        girl->m_UseAntiPreg = false;
        CHECK(fertility(*girl) > 0);
        CHECK(stock.Potions == 3);
    }
    SUBCASE("the store holds no more than the supply sheds") {
        CHECK(stock.add(g_Game->MaxSupplies() + 50) == g_Game->MaxSupplies());
        CHECK(stock.room() == 0);
        CHECK(stock.add(10) == 0);
    }
}

TEST_CASE("the potions of the dungeon are saved, and an old save has none") {
    test_game::sHeadlessGame game;
    auto& dungeon = g_Game->dungeon();
    dungeon.m_AntiPreg.Potions = 7;
    dungeon.m_AntiPreg.Used = 3;
    dungeon.m_AntiPreg.AutoBuy = true;
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Root");
    doc.InsertEndChild(root);
    auto& saved = dungeon.SaveDungeonDataXML(root);

    cDungeon loaded;
    REQUIRE(loaded.LoadDungeonDataXML(&saved));
    CHECK(loaded.m_AntiPreg.Potions == 7);
    CHECK(loaded.m_AntiPreg.Used == 3);
    CHECK(loaded.m_AntiPreg.AutoBuy);

    for (const char* name : {"AntiPregPotions", "AntiPregUsed", "KeepPotionsStocked"}) saved.DeleteAttribute(name);
    cDungeon old;
    REQUIRE(old.LoadDungeonDataXML(&saved));
    CHECK(old.m_AntiPreg.Potions == 0);
    CHECK(old.m_AntiPreg.Used == 0);
    CHECK_FALSE(old.m_AntiPreg.AutoBuy);
}

TEST_CASE("the jobs say whether they can make a girl pregnant") {
    test_game::sHeadlessGame game;
    auto risk = [](JOBS job) { return g_Game->job_manager().get_job_info(job).PregnancyRisk; };
    for (JOBS job : {JOB_WHOREBROTHEL, JOB_WHORESTREETS, JOB_PATRONMISTRESS}) CHECK(risk(job) == EPregnancyRisk::OFTEN);
    for (JOBS job : {JOB_ESCORT, JOB_MASSEUSE, JOB_BROTHELSTRIPPER, JOB_BROTHELBARMAID, JOB_NURSE, JOB_SECURITY}) {
        CHECK(risk(job) == EPregnancyRisk::SELDOM);
    }
    for (JOBS job : {JOB_CLEANING, JOB_RESTING, JOB_DEALER, JOB_WAITRESS, JOB_MATRON}) CHECK(risk(job) == EPregnancyRisk::NONE);
}

TEST_CASE("an escort can get pregnant, unless there are potions for her") {
    g_Dice.seed(77);
    test_game::sHeadlessGame game;
    certain_pregnancy();
    auto& casino = game.casino();
    int shifts = 0, pregnant = 0;
    for (bool potions : {false, true}) {
        casino.m_AntiPreg.Potions = 0;
        casino.m_AntiPreg.AutoBuy = potions;
        g_Game->gold().misc_credit(100000);
        for (int i = 0; i < 30; ++i) {
            auto girl = willing_girl();
            girl->set_stat(STAT_LUST, 90);
            casino.add_girl(girl);
            girl->m_DayJob = girl->m_NightJob = JOB_ESCORT;
            g_Game->NextWeek();
            if (potions) {
                CHECK_FALSE(girl->is_pregnant());
            } else {
                ++shifts;
                pregnant += girl->is_pregnant();
            }
            casino.remove_girl(girl.get());
        }
    }
    MESSAGE(pregnant, " of ", shifts, " willing escorts had sex with a client in a week");
    CHECK(pregnant >= 3);
}

TEST_CASE("group sex in the bedroom can make a girl pregnant, and the options say so") {
    g_Dice.seed(78);
    test_game::sHeadlessGame game;
    certain_pregnancy();
    struct sCase { const char* Who; bool Always; };
    for (const auto& c : {sCase{"Another girl", true}, sCase{"One of your goons", false}, sCase{"Everyone!", true}}) {
        CAPTURE(c.Who);
        for (bool potions : {false, true}) {
            CAPTURE(potions);
            game.brothel->m_AntiPreg.AutoBuy = potions;
            g_Game->gold().misc_credit(100000);
            int agreed = 0, pregnant = 0;
            for (int i = 0; i < 40; ++i) {
                auto girl = willing_girl();
                game.brothel->add_girl(girl);
                girl->m_DayJob = girl->m_NightJob = JOB_RESTING;
                g_Game->AddTalkCount(5);
                test_game::cAnswers answers({"Visit", "Have group sex", c.Who, "Sorry", "Allow Her"});
                test_game::talk(*girl);
                CHECK(answers.offers("Have Sex (pregnancy risk)") == !potions);
                CHECK(answers.offers("Everyone! (pregnancy risk)") == !potions);
                CHECK(answers.offers("One of your goons (small pregnancy risk)") == !potions);
                CHECK_FALSE(answers.offers("Have anal sex (pregnancy risk)"));
                agreed += girl->tiredness() > 0;
                pregnant += girl->is_pregnant();
                game.brothel->remove_girl(girl.get());
            }
            CHECK(agreed > 10);
            if (potions) CHECK(pregnant == 0);
            else if (c.Always) CHECK(pregnant == agreed);
            else CHECK((pregnant > 0 && pregnant < agreed));
        }
    }
}

TEST_CASE("the talk in the dungeon warns of a pregnancy, and the potions there prevent it") {
    g_Dice.seed(79);
    test_game::sHeadlessGame game;
    certain_pregnancy();
    auto& stock = g_Game->dungeon().m_AntiPreg;
    for (int potions : {0, 1}) {
        stock.Potions = potions;
        auto girl = willing_girl();
        g_Game->dungeon().AddGirl(girl, DUNGEON_GIRLWHIM);
        g_Game->AddTalkCount(5);
        test_game::cAnswers answers({"Ask", "To have sex"});
        test_game::talk(*girl);
        CHECK(answers.offers("Torture"));
        CHECK_FALSE(answers.offers("Torture ("));
        CHECK(answers.offers("To have sex (pregnancy risk)") == (potions == 0));
        CHECK_FALSE(answers.offers("For a blowjob (pregnancy risk)"));
        CHECK(girl->is_pregnant() == (potions == 0));
        CHECK(stock.Potions == 0);
        g_Game->dungeon().RemoveGirl(girl.get());
    }
}

TEST_CASE("torture does not make a prisoner pregnant, and its option does not warn of it") {
    g_Dice.seed(83);
    test_game::sHeadlessGame game;
    certain_pregnancy();
    int tortured = 0;
    for (int i = 0; i < 40; ++i) {
        auto girl = willing_girl();
        g_Game->dungeon().AddGirl(girl, DUNGEON_GIRLWHIM);
        g_Game->AddTalkCount(5);
        test_game::cAnswers answers({"Torture"});
        test_game::talk(*girl);
        CHECK(answers.offers("Torture"));
        CHECK_FALSE(answers.offers("Torture ("));
        CHECK_FALSE(girl->is_pregnant());
        tortured += girl->m_Tort;
        g_Game->dungeon().RemoveGirl(girl.get());
    }
    CHECK(tortured > 30);
}

TEST_CASE("the inspection in the office can end in a pregnancy") {
    g_Dice.seed(80);
    test_game::sHeadlessGame game;
    certain_pregnancy();
    int offered = 0;
    for (int i = 0; i < 40; ++i) {
        auto girl = willing_girl();
        girl->gain_trait(traits::NYMPHOMANIAC);
        girl->gain_trait(traits::LONG_LEGS);
        girl->gain_trait(traits::GIANT_JUGGS);
        game.brothel->add_girl(girl);
        g_Game->AddTalkCount(5);
        test_game::cAnswers answers({"Call", "Inspect", "Have sex", "Allow Her"});
        test_game::talk(*girl);
        const bool sex = answers.offers("Have sex (pregnancy risk)");
        CHECK(answers.offers("Have sex") == sex);
        CHECK(girl->is_pregnant() == sex);
        offered += sex;
        game.brothel->remove_girl(girl.get());
    }
    CHECK(offered > 5);
}

TEST_CASE("the setup of a building marks the acts that can make a girl pregnant") {
    // the box of each act, and what customers do in the game
    static const std::pair<const char*, SKILLS> ACTS[] = {
            {"ProhibitNormalToggle", SKILL_NORMALSEX}, {"ProhibitBeastToggle", SKILL_BEASTIALITY},
            {"ProhibitOralToggle", SKILL_ORALSEX}, {"ProhibitLesbianToggle", SKILL_LESBIAN},
            {"ProhibitBDSMToggle", SKILL_BDSM}, {"ProhibitTittyToggle", SKILL_TITTYSEX},
            {"ProhibitGroupToggle", SKILL_GROUP}, {"ProhibitAnalToggle", SKILL_ANAL},
            {"ProhibitHandJobToggle", SKILL_HANDJOB}, {"ProhibitStripToggle", SKILL_STRIP},
            {"ProhibitFootJobToggle", SKILL_FOOTJOB}};
    test_game::sHeadlessGame game;
    certain_pregnancy();
    auto girl = willing_girl();
    game.brothel->add_girl(girl);
    for (const char* layout : {"Screens-16-9", "Screens-4-3"}) {
        CAPTURE(layout);
        tinyxml2::XMLDocument doc;
        REQUIRE(doc.LoadFile((std::string("Resources/Interface/") + layout + "/building_setup_screen.xml").c_str()) ==
                tinyxml2::XML_SUCCESS);
        for (auto [box, skill] : ACTS) {
            CAPTURE(box);
            const tinyxml2::XMLElement* found = nullptr;
            for (auto* el = doc.RootElement()->FirstChildElement("Checkbox"); el; el = el->NextSiblingElement("Checkbox")) {
                if (el->Attribute("Name", box)) found = el;
            }
            REQUIRE(found);
            const bool marked = std::string(found->Attribute("Text")).find("(preg.)") != std::string::npos;
            bool pregnant = false;
            for (int i = 0; i < 200 && !pregnant; ++i) {
                girl->clear_pregnancy();
                girl->m_PregCooldown = 0;
                girl->set_stat(STAT_HEALTH, 100);
                sCustomer customer = g_Game->GetCustomer(*game.brothel);
                std::string message;
                SKILLS act = skill;
                cGirls::GirlFucks(girl.get(), false, &customer, false, message, act, false);
                pregnant = girl->is_pregnant();
                girl->GetEvents().Clear();
            }
            CHECK(marked == pregnant);
        }
    }
}

namespace {
    const std::vector<SKILLS> SEX_ACTS = {SKILL_ANAL, SKILL_BDSM, SKILL_BEASTIALITY, SKILL_FOOTJOB, SKILL_GROUP, SKILL_HANDJOB,
                                          SKILL_LESBIAN, SKILL_NORMALSEX, SKILL_ORALSEX, SKILL_TITTYSEX};

    /// Everything that the messages of her last week say.
    std::string week_text(const sGirl& girl) {
        std::string text;
        const auto& events = girl.GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) text += events.GetMessage(i).GetMessage() + "\n";
        return text;
    }
}

TEST_CASE("the sex restrictions of a building bind every job that comes to sex") {
    g_Dice.seed(91);
    test_game::sHeadlessGame game;
    certain_pregnancy();
    auto& clinic = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Quiet Ward", BuildingType::CLINIC});
    struct sWork { cBuilding* Building; JOBS Job; };
    for (auto work : {sWork{&game.casino(), JOB_ESCORT}, sWork{game.brothel, JOB_WHOREBROTHEL}, sWork{game.brothel, JOB_MASSEUSE},
                      sWork{game.brothel, JOB_BROTHELSTRIPPER}, sWork{game.brothel, JOB_BROTHELBARMAID}, sWork{&clinic, JOB_NURSE}}) {
        CAPTURE(g_Game->job_manager().get_job_name(work.Job));
        for (bool prohibited : {false, true}) {
            CAPTURE(prohibited);
            for (SKILLS act : {SKILL_NORMALSEX, SKILL_GROUP, SKILL_BDSM}) work.Building->set_sex_type_allowed(act, !prohibited);
            int pregnant = 0;
            for (int i = 0; i < (prohibited ? 150 : 400) && (prohibited || !pregnant); ++i) {
                auto girl = willing_girl();
                girl->set_stat(STAT_LUST, 95);
                girl->gain_trait(traits::NYMPHOMANIAC);
                work.Building->add_girl(girl);
                girl->m_DayJob = girl->m_NightJob = work.Job;
                g_Game->NextWeek();
                // the rules do not stop an attack
                const bool attacked = week_text(*girl).find("calling card behind") != std::string::npos;
                pregnant += girl->is_pregnant() && !attacked;
                work.Building->remove_girl(girl.get());
            }
            CHECK((pregnant > 0) == !prohibited);
        }
    }
}

TEST_CASE("an escort offers something else in place of what is prohibited, or nothing") {
    g_Dice.seed(92);
    test_game::sHeadlessGame game;
    auto& casino = game.casino();
    // how often the skill of each act grew in 250 weeks; the work itself practises none of them
    auto grown = [&](std::string& texts) {
        std::map<SKILLS, int> result;
        for (int i = 0; i < 250; ++i) {
            auto girl = willing_girl();
            for (SKILLS act : SEX_ACTS) girl->set_skill_direct(act, 40);
            girl->set_stat(STAT_LUST, 90);
            girl->set_stat(STAT_FAME, 100);
            girl->set_stat(STAT_LEVEL, 10);                                 // skills grow up to a cap by her level
            casino.add_girl(girl);
            girl->m_DayJob = girl->m_NightJob = JOB_ESCORT;
            g_Game->NextWeek();
            for (SKILLS act : SEX_ACTS) result[act] += girl->get_skill(act) > 40;
            texts += week_text(*girl);
            casino.remove_girl(girl.get());
        }
        return result;
    };
    std::string texts;
    SUBCASE("only one act is left") {
        for (SKILLS act : SEX_ACTS) casino.set_sex_type_allowed(act, act == SKILL_HANDJOB);
        auto acts = grown(texts);
        for (SKILLS act : SEX_ACTS) {
            CAPTURE(get_skill_name(act));
            CHECK((acts[act] > 0) == (act == SKILL_HANDJOB));
        }
        CHECK(texts.find("the rules of the house do not let her go with all of them") != std::string::npos);
        CHECK(texts.find("the rules of the house allow none of it") == std::string::npos);
    }
    SUBCASE("nothing is left") {
        for (SKILLS act : SEX_ACTS) casino.set_sex_type_allowed(act, false);
        auto acts = grown(texts);
        for (SKILLS act : SEX_ACTS) {
            CAPTURE(get_skill_name(act));
            CHECK(acts[act] == 0);
        }
        CHECK(texts.find("the rules of the house allow none of it") != std::string::npos);
    }
    SUBCASE("nothing is prohibited") {
        auto acts = grown(texts);
        for (SKILLS act : {SKILL_NORMALSEX, SKILL_ANAL, SKILL_HANDJOB, SKILL_ORALSEX}) CHECK(acts[act] > 0);
        CHECK(texts.find("the rules of the house") == std::string::npos);
    }
}

TEST_CASE("an act in place of a prohibited one") {
    g_Dice.seed(93);
    test_game::sHeadlessGame game;
    auto girl = willing_girl();
    game.brothel->add_girl(girl);
    auto building_shift = IBuildingShift::create(game.brothel);
    sGirlShiftData data(girl.get(), building_shift.get(), JOB_MASSEUSE);
    cGirlShift shift(&data, dynamic_cast<const cGenericJob*>(g_Game->job_manager().get_job(JOB_MASSEUSE)));
    const std::vector<SKILLS> others = {SKILL_NORMALSEX, SKILL_ANAL, SKILL_ORALSEX};
    CHECK(event_acts::allowed_act(shift, SKILL_ANAL, others) == SKILL_ANAL);
    game.brothel->set_sex_type_allowed(SKILL_ANAL, false);
    std::set<SKILLS> seen;
    for (int i = 0; i < 100; ++i) seen.insert(event_acts::allowed_act(shift, SKILL_ANAL, others).value());
    CHECK(seen == std::set<SKILLS>{SKILL_NORMALSEX, SKILL_ORALSEX});
    CHECK_FALSE(event_acts::allowed_act(shift, SKILL_ANAL, {}));
    // a virgin does not lose her virginity instead
    girl->gain_trait(traits::VIRGIN);
    for (int i = 0; i < 100; ++i) CHECK(event_acts::allowed_act(shift, SKILL_ANAL, others) == SKILL_ORALSEX);
    game.brothel->set_sex_type_allowed(SKILL_ORALSEX, false);
    CHECK_FALSE(event_acts::allowed_act(shift, SKILL_ANAL, others));
    // the events of the job texts
    girl->lose_trait(traits::VIRGIN);
    CHECK(event_acts::possible(*girl, *event_acts::find("sex")));
    CHECK(event_acts::possible(*girl, *event_acts::find("mast")));
    game.brothel->set_sex_type_allowed(SKILL_NORMALSEX, false);
    CHECK_FALSE(event_acts::possible(*girl, *event_acts::find("sex")));
    CHECK(event_acts::possible(*girl, *event_acts::find("mast")));
}

TEST_CASE("sex in public happens only where it is allowed") {
    g_Dice.seed(94);
    test_game::sHeadlessGame game;
    auto girl = willing_girl();
    girl->set_stat(STAT_LUST, 100);
    game.brothel->add_girl(girl);
    for (bool allowed : {true, false}) {
        game.brothel->set_sex_type_allowed(SKILL_ORALSEX, allowed);
        int count = 0;
        for (int i = 0; i < 200; ++i) {
            count += check_public_sex(*girl, ESexParticipants::HETERO, SKILL_ORALSEX, sPercent(90), false);
        }
        CHECK((count > 0) == allowed);
    }
}

TEST_CASE("the job list knows what the building prohibits") {
    test_game::sHeadlessGame game;
    auto risk = [&](JOBS job) { return pregnancy_risk(g_Game->job_manager().get_job_info(job), *game.brothel); };
    game.brothel->set_sex_type_allowed(SKILL_NORMALSEX, false);
    CHECK(risk(JOB_MASSEUSE) == EPregnancyRisk::NONE);
    CHECK(risk(JOB_BROTHELSTRIPPER) == EPregnancyRisk::NONE);
    CHECK(risk(JOB_NURSE) == EPregnancyRisk::NONE);
    CHECK(risk(JOB_WHOREBROTHEL) == EPregnancyRisk::OFTEN);             // group sex and BDSM are left
    CHECK(risk(JOB_ESCORT) == EPregnancyRisk::SELDOM);
    game.brothel->set_sex_type_allowed(SKILL_GROUP, false);
    CHECK(risk(JOB_ESCORT) == EPregnancyRisk::NONE);
    CHECK(risk(JOB_PATRONMISTRESS) == EPregnancyRisk::NONE);
    CHECK(risk(JOB_WHOREBROTHEL) == EPregnancyRisk::OFTEN);
    game.brothel->set_sex_type_allowed(SKILL_BDSM, false);
    CHECK(risk(JOB_WHOREBROTHEL) == EPregnancyRisk::NONE);
    CHECK(risk(JOB_WHORESTREETS) == EPregnancyRisk::OFTEN);             // the rules do not count on the streets
    CHECK(risk(JOB_SECURITY) == EPregnancyRisk::SELDOM);                // nor against an attack
}
