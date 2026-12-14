/*
 * Tests for the global anti-preg setting ("user.antipreg"): "Per girl" (default), "All on" and "All off".
 */

#include <memory>
#include <string>
#include <sstream>
#include <tinyxml2.h>
#include "doctest.h"
#include "IGame.h"
#include "cGameSettings.h"
#include "character/sGirl.h"
#include "character/pregnancy.h"
#include "buildings/cBuildingManager.h"
#include "buildings/brothel/cBrothel.h"

namespace settings {
    extern const char* USER_ANTIPREG;
    extern const char* PREG_CONTRA_FAIL;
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
        building->m_AntiPregPotions = 5;
        building->m_AntiPregUsed = 0;
        girl.clear_pregnancy();
        girl.m_PregCooldown = 0;
        fertility(girl);
        return building->m_AntiPregUsed;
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
