// The mistakes that were found while the girl editor was made: dice, broken events of girls, the word Human, items with
// one name, the width of text, and the potion that takes all traits.
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tinyxml2.h>
#include <SDL3/SDL.h>
#include "doctest.h"
#include "cRng.h"
#include "IGame.h"
#include "cGirls.h"
#include "cInventory.h"
#include "Inventory.h"
#include "screens/cGirlSheet.h"
#include "HeadlessTestGame.h"
#include "character/cGirlPool.h"
#include "character/sGirl.h"
#include "images/cImageList.h"
#include "interface/CGraphics.h"
#include "interface/cFont.h"
#include "interface/cTheme.h"
#include "traits/ITraitsCollection.h"
#include "traits/ids.h"
#include "InterfaceProcesses.h"
#include "utils/DirPath.h"
#include "utils/FileList.h"
#include "utils/string.hpp"

extern std::unique_ptr<IGame> g_Game;
extern cRng g_Dice;

namespace {
    /// A file in a folder of its own, which goes away again.
    struct sTempFile {
        sTempFile(const std::string& name, const std::string& text) {
            std::filesystem::create_directories("remaining_fixes_test");
            path = "remaining_fixes_test/" + name;
            std::ofstream(path) << text;
        }
        ~sTempFile() { std::filesystem::remove_all("remaining_fixes_test"); }
        std::string path;
    };

    std::shared_ptr<sGirl> plain_girl() {
        auto girl = std::make_shared<sGirl>(false);
        girl->set_stat(STAT_HEALTH, 100);
        return girl;
    }

    /// A game with one type of random girls that is far more common than all others.
    std::shared_ptr<sGirl> girl_of_type(const std::string& file) {
        int errors = 0;
        g_Game->girl_pool().LoadRandomGirl(file, "remaining_fixes_test", [&](const std::string&) { ++errors; });
        CHECK(errors == 0);
        for (int i = 0; i < 5000; ++i) {
            auto girl = g_Game->CreateRandomGirl(SpawnReason::RECRUITED);
            if (girl && girl->m_FileName == "RemainingTest") return girl;
        }
        return nullptr;
    }
}

TEST_CASE("remaining fixes: a range from below zero to above it ends where it should") {
    cRng dice;
    dice.seed(5);
    std::set<int> open, closed;
    for (int i = 0; i < 2000; ++i) {
        open.insert(dice.in_range(-2, 3));
        closed.insert(dice.closed_uniform(-2, 3));
        const int bell = dice.bell(-50, 50);
        CHECK(bell >= -50);
        CHECK(bell <= 50);
    }
    CHECK(open == std::set<int>{-2, -1, 0, 1, 2});
    CHECK(closed == std::set<int>{-2, -1, 0, 1, 2, 3});
}

TEST_CASE("remaining fixes: a girl whose event names a missing script comes without the event") {
    test_game::sHeadlessGame game;
    SUBCASE("a girl with a name") {
        sTempFile file("Lost.girlsx", "<Girls><Girl Name=\"Lost Event\" Desc=\"-\" Human=\"Yes\" Age=\"25\" Health=\"100\">"
                       "<Triggers><Event Name=\"girl:meet:town\" Script=\"NoSuchScript.lua\" Function=\"Nothing\"/></Triggers>"
                       "</Girl></Girls>");
        int errors = 0;
        g_Game->girl_pool().LoadGirlsXML(file.path, "remaining_fixes_test", [&](const std::string&) { ++errors; });
        CHECK(errors == 0);
        bool found = false;
        for (int i = 0; auto* girl = g_Game->girl_pool().GetGirl(i); ++i) found = found || girl->FullName() == "Lost Event";
        CHECK(found);
    }
    SUBCASE("a type") {
        sTempFile file("Lost.rgirlsx", "<Girls Version=\"1\"><Girl Name=\"RemainingTest\" Desc=\"-\">"
                       "<Spawn Reason=\"Recruited\" Weight=\"1000000\"/>"
                       "<Trigger Name=\"girl:meet:town\" Script=\"NoSuchScript.lua\" Function=\"Nothing\"/></Girl></Girls>");
        std::shared_ptr<sGirl> girl;
        CHECK_NOTHROW(girl = girl_of_type(file.path));
        CHECK(girl);
    }
}

TEST_CASE("remaining fixes: only a type that says so is Not Human") {
    test_game::sHeadlessGame game;
    bool not_human = false;
    std::string attribute;
    SUBCASE("says nothing") {}
    SUBCASE("Yes") { attribute = "Human=\"Yes\""; }
    SUBCASE("No") { attribute = "Human=\"No\""; not_human = true; }
    SUBCASE("0") { attribute = "Human=\"0\""; not_human = true; }
    sTempFile file("Human.rgirlsx", "<Girls><Girl Name=\"RemainingTest\" Desc=\"-\" " + attribute + "/></Girls>");
    auto girl = girl_of_type(file.path);
    REQUIRE(girl);
    CHECK(girl->has_active_trait(traits::NOT_HUMAN) == not_human);
}

TEST_CASE("remaining fixes: a trait that she has in two ways is shown once") {
    test_game::sHeadlessGame game;
    auto girl = std::make_shared<sGirl>(false);
    auto& hers = girl->raw_traits();
    const auto shown = [&]() {
        hers.update();
        return girl->get_shown_traits();
    };
    // for a time only
    hers.add_temporary_trait(traits::NOT_HUMAN, 5);
    REQUIRE(shown().size() == 1);
    CHECK(shown()[0].remaining_time == 5);
    // dormant since her birth: what she has is still the one for a time
    hers.add_inherent_trait(traits::NOT_HUMAN, false);
    REQUIRE(shown().size() == 1);
    CHECK(shown()[0].remaining_time == 5);
    // gained as well, and awake: the one that lasts
    hers.add_permanent_trait(traits::NOT_HUMAN);
    REQUIRE(shown().size() == 1);
    CHECK(shown()[0].type == traits::sTraitInfo::PERMANENT);
    hers.add_inherent_trait(traits::NOT_HUMAN);
    REQUIRE(shown().size() == 1);
    CHECK(shown()[0].type == traits::sTraitInfo::INHERENT);
    // and her sheet
    int labels = 0;
    for (const auto& page : build_girl_sheet(*girl, true).pages) {
        for (const auto& section : page.sections) {
            for (const auto& chip : section.chips) labels += chip.label == "Not Human";
        }
    }
    CHECK(labels == 1);
}

TEST_CASE("remaining fixes: Dependant is Dependent in the newer format as well") {
    test_game::sHeadlessGame game;
    sTempFile file("Dependant.rgirlsx", "<Girls Version=\"1\"><Girl Name=\"RemainingTest\" Desc=\"-\">"
                   "<Spawn Reason=\"Recruited\" Weight=\"1000000\"/>"
                   "<Trait Name=\"Dependant\" Percent=\"100\" Inherent=\"100\" Dormant=\"0\"/></Girl></Girls>");
    auto girl = girl_of_type(file.path);
    REQUIRE(girl);
    CHECK(girl->has_active_trait(traits::DEPENDENT));
}

TEST_CASE("remaining fixes: each use of an item has one of its outcomes, by their weights") {
    g_Dice.seed(21);
    test_game::sHeadlessGame game;
    auto& items = g_Game->inventory_manager();
    sTempFile file("Outcomes.itemsx", R"(<Items>
        <Item Name="Test Scars" Desc="-" Type="Food" Cost="695">
            <Effect What="Stat" Name="Health" Amount="-20"/>
            <Outcome><Effect What="Trait" Name="Cool Scars" Amount="1"/></Outcome>
            <Outcome><Effect What="Trait" Name="Horrific Scars" Amount="1"/></Outcome>
            <Outcome><Effect What="Trait" Name="Small Scars" Amount="1"/></Outcome>
        </Item>
        <Item Name="Test Surgery" Desc="-" Type="Food" Cost="400">
            <Effect What="Stat" Name="Tiredness" Amount="10"/>
            <Outcome Weight="2"><Effect What="Stat" Name="Beauty" Amount="10"/></Outcome>
            <Outcome Weight="2"><Effect What="Trait" Name="Malformed" Amount="1"/></Outcome>
            <Outcome><Effect What="GirlStatus" Name="Pregnant" Amount="1"/></Outcome>
            <Outcome><Effect What="Stat" Name="Beauty" Amount="5"/></Outcome>
        </Item></Items>)");
    REQUIRE(items.LoadItemsXML(file.path));

    auto* scars = items.GetItem("Test Scars");
    REQUIRE(scars);
    std::map<std::string, int> count;
    for (int i = 0; i < 300; ++i) {
        auto girl = plain_girl();
        girl->add_item(scars);
        items.Equip(*girl, scars, true);
        int marks = 0;
        for (const char* trait : {traits::SMALL_SCARS, traits::COOL_SCARS, traits::HORRIFIC_SCARS}) {
            if (girl->has_active_trait(trait)) { ++count[trait]; ++marks; }
        }
        CHECK(marks == 1);
        CHECK(girl->health() == 80);
        CHECK_FALSE(girl->has_item(scars));
    }
    for (const auto& [trait, times] : count) { CAPTURE(trait); CHECK(times > 60); CHECK(times < 140); }
    CHECK(count.size() == 3);

    // 2 : 2 : 1 : 1
    auto* surgery = items.GetItem("Test Surgery");
    REQUIRE(surgery);
    int malformed = 0, pregnant = 0;
    for (int i = 0; i < 600; ++i) {
        auto girl = plain_girl();
        girl->add_item(surgery);
        items.Equip(*girl, surgery, true);
        malformed += girl->has_active_trait(traits::MALFORMED);
        pregnant += girl->is_pregnant();
        CHECK_FALSE((girl->has_active_trait(traits::MALFORMED) && girl->is_pregnant()));
    }
    CHECK(malformed > 140);
    CHECK(malformed < 260);
    CHECK(pregnant > 55);
    CHECK(pregnant < 150);
    // the card tells the chances
    for (const auto& effect : surgery->m_Effects) {
        if (effect.m_Affects == sEffect::Trait) CHECK(surgery->chance_of(effect) == 33);
        if (effect.m_Affects == sEffect::GirlStatus) CHECK(surgery->chance_of(effect) == 17);
        if (effect.m_Outcome == 0) CHECK(surgery->chance_of(effect) == 100);
    }
}

TEST_CASE("remaining fixes: a second item of the same name is left out, and only what is used up has outcomes") {
    test_game::sHeadlessGame game;
    auto& items = g_Game->inventory_manager();
    sTempFile file("Test.itemsx", "<Items><Item Name=\"Twice\" Desc=\"-\" Type=\"Ring\" Cost=\"1\"/>"
                   "<Item Name=\"Twice\" Desc=\"-\" Type=\"Ring\" Cost=\"2\"/>"
                   "<Item Name=\"Luck\" Desc=\"-\" Type=\"Ring\" Cost=\"3\"><Effect What=\"Stat\" Name=\"Beauty\" Amount=\"1\"/>"
                   "<Outcome><Effect What=\"Stat\" Name=\"Charisma\" Amount=\"1\"/></Outcome></Item></Items>");
    CHECK(items.LoadItemsXML(file.path));
    REQUIRE(items.GetItem("Twice"));
    CHECK(items.GetItem("Twice")->m_Cost == 1);
    CHECK(items.GetItem("Luck")->m_Effects.size() == 1);
}

TEST_CASE("remaining fixes: the variants of an item in an old save are the one item that is left") {
    test_game::sHeadlessGame game;
    auto& items = g_Game->inventory_manager();
    auto* turkey = items.GetItem("Cold Turkey");
    REQUIRE(turkey);
    CHECK(turkey->m_Name == "Cold Turkey");
    CHECK(items.GetItem("Cold  Turkey  ") == turkey);
    CHECK(items.GetItem("Cold Turkey, ,") == turkey);
    CHECK(items.GetItem("Mistletoe.") == items.GetItem("Mistletoe"));
    CHECK_FALSE(items.GetItem("Cold Goose"));
    CHECK_FALSE(items.GetItem(" ."));

    tinyxml2::XMLDocument doc;
    REQUIRE(doc.Parse("<Items><Item Name=\"Cold Turkey\" Amount=\"1\"/><Item Name=\"Cold  Turkey \" Amount=\"2\"/></Items>") == tinyxml2::XML_SUCCESS);
    Inventory chest;
    chest.load_from_xml(*doc.RootElement(), nullptr);
    CHECK(chest.get_num_items(turkey) == 3);

    // the card counts the same effect of several outcomes together
    auto* cigarette = items.GetItem("Cigarette");
    REQUIRE(cigarette);
    int shown = 0;
    for (const auto& effect : cigarette->m_Effects) {
        if (cigarette->repeats_effect(effect)) continue;
        if (effect.m_Affects == sEffect::Trait) CHECK(cigarette->chance_of(effect) == 33);
        ++shown;
    }
    CHECK(shown == 7);      // happiness 1, 2; health -1, -2; tiredness -1, -2; Smoker
}

TEST_CASE("remaining fixes: Reset Potion MK ii takes all of her traits") {
    test_game::sHeadlessGame game;
    auto& items = g_Game->inventory_manager();
    auto* potion = items.GetItem("Reset Potion MK ii");
    REQUIRE(potion);
    auto girl = plain_girl();
    girl->raw_traits().add_inherent_trait(traits::TOUGH);
    girl->raw_traits().add_inherent_trait(traits::ELF, false);       // sleeps
    girl->raw_traits().add_permanent_trait(traits::SMOKER);
    girl->add_temporary_trait(traits::KIDNAPPED, 10);
    girl->raw_traits().update();
    girl->set_stat(STAT_CHARISMA, 40);
    auto* ring = items.GetItem("Prophylactic Ring");
    REQUIRE(ring);
    girl->add_item(ring);
    REQUIRE(girl->equip(ring, true));

    girl->add_item(potion);
    items.Equip(*girl, potion, true);
    CHECK_FALSE(girl->has_item(potion));
    CHECK_FALSE(girl->has_active_trait(traits::TOUGH));
    CHECK(girl->raw_traits().has_inherent_trait(traits::ELF) == ITraitsCollection::TRAIT_MISSING);
    CHECK_FALSE(girl->has_active_trait(traits::SMOKER));
    CHECK_FALSE(girl->has_active_trait(traits::KIDNAPPED));
    // the ring is still on her finger, and her numbers are hers
    CHECK(girl->has_active_trait(traits::STERILE));
    CHECK(girl->get_base_stat(STAT_CHARISMA) == 40);
    CHECK(girl->unequip(ring));
    CHECK_FALSE(girl->has_active_trait(traits::STERILE));
}

TEST_CASE("remaining fixes: text with accents is as wide as it is drawn") {
    SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
    CGraphics gfx;
    if (!gfx.InitGraphics("test", 640, 480, false)) return;
    cTheme theme;
    theme.load("Default");
    gfx.SetTheme(theme);
    cFont font = gfx.LoadFont(theme.ui_font(EFontWeight::SEMIBOLD), 20);
    int plain = 0, accents = 0, height = 0;
    font.GetSize("Ruzena Cerna", plain, height);
    font.GetSize("R\u016f\u017eena \u010cern\u00e1", accents, height);
    CHECK(std::abs(plain - accents) <= 4);
}

TEST_CASE("remaining fixes: taking away a letter takes all of its bytes") {
    std::string text = "R\u016f\u017e";
    pop_utf8(text);
    CHECK(text == "R\u016f");
    pop_utf8(text);
    CHECK(text == "R");
    pop_utf8(text);
    pop_utf8(text);
    CHECK(text.empty());
}

TEST_CASE("remaining fixes: files and folders with accents are found, also on Windows") {
    namespace fs = std::filesystem;
    test_game::sHeadlessGame game;
    const std::string top = "accents_test", name = "R\u016f\u017eena";
    // the wide functions of Windows make them, like the Explorer does
    fs::remove_all(top);
    fs::create_directories(fs::u8path(top + "/" + name));
    std::ofstream(fs::u8path(top + "/" + name + "/profile \u010d.jpg")) << "x";
    std::ofstream(fs::u8path(top + "/" + name + ".girlsx"))
            << "<Girls><Girl Name=\"" << name << "\" Desc=\"-\" Age=\"25\" Health=\"100\"/></Girls>";

    CHECK(FileList::ListSubdirs(top) == std::vector<std::string>{name});
    FileList files(DirPath(top.c_str()), "*.girlsx");
    REQUIRE(files.size() == 1);
    CHECK(files[0].leaf() == name + ".girlsx");
    g_Game->girl_pool().LoadGirlsXML(files[0].full(), top, [](const std::string& e) { FAIL_CHECK(e); });
    sGirl* girl = nullptr;
    for (int i = 0; auto* one = g_Game->girl_pool().GetGirl(i); ++i) if (one->m_FileName == name) girl = one;
    REQUIRE(girl);
    CHECK(girl->GetImageFolder().is_directory());
    FileList images(girl->GetImageFolder(), "*.jpg");
    REQUIRE(images.size() == 1);
    CHECK(images[0].leaf() == "profile \u010d.jpg");

    // and a game can be saved under such a name
    CHECK(SaveGameXML(top + "/" + name + ".gam"));
    CHECK(fs::exists(fs::u8path(top + "/" + name + ".gam")));
    fs::remove_all(top);
}

TEST_CASE("remaining fixes: a pack that still names the removed pony girls keeps the picture for its other types") {
    const std::string folder = "ponygirl_pack_test";
    test_game::sHeadlessGame game;
    std::filesystem::create_directories(folder);
    std::ofstream(folder + "/images.xml") << R"(<Images>
        <Image File="a.png" Type="ponygirl;ecchi" Pregnant="no" Futa="no" TiedUp="no"/>
        <Image File="b.png" Type="ponygirl" Pregnant="no" Futa="no" TiedUp="no"/>
    </Images>)";
    cImageLoader loader;
    const cImageList& images = loader.lookup_files(folder);
    std::filesystem::remove_all(folder);
    std::vector<std::string> found;
    for (const auto& image : images.iterate(EImageBaseType::ECCHI)) found.push_back(image.FileName);
    CHECK(found == std::vector<std::string>{"a.png"});
}

TEST_CASE("remaining fixes: pictures of tentacles are known by the names of their files") {
    namespace fs = std::filesystem;
    test_game::sHeadlessGame game;
    const std::string folder = "tentacle_name_test";
    fs::remove_all(folder);
    fs::create_directories(folder);
    for (const char* name : {"tentacle1.png", "pregtentacle1.png", "beast1.png"}) std::ofstream(folder + "/" + name) << "x";

    cImageLoader loader;
    loader.load_file_name_matchers((DirPath() << "Resources" << "Data" << "ImageFiles.xml").str());
    const cImageList& images = loader.lookup_files(folder);
    std::map<std::string, ETriValue> found;
    for (const auto& image : images.iterate(EImageBaseType::TENTACLE)) found[image.FileName] = image.Attributes.IsPregnant;
    CHECK(found == std::map<std::string, ETriValue>{{"tentacle1.png", ETriValue::No}, {"pregtentacle1.png", ETriValue::Yes}});
    fs::remove_all(folder);
}
