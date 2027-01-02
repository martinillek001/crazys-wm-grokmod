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


// Stage 6 of the arena: the women who change their owner (Transfers.h).

#include "doctest.h"
#include "HeadlessTestGame.h"
#include "ScreenTestGame.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <tinyxml2.h>
#include "ArenaBusiness.h"
#include "ArenaKit.h"
#include "Factions.h"
#include "Fear.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "Poaching.h"
#include "Races.h"
#include "Transfers.h"
#include "cGirlTorture.h"
#include "cGirls.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "cTariff.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "buildings/src/arena/cArena.h"
#include "character/cPlayer.h"
#include "character/gladiator.h"
#include "character/sGirl.h"
#include "screens/cScreenLeague.h"
#include "screens/cScreenRivalGirls.h"
#include "traits/ITraitsCollection.h"
#include "traits/ids.h"
#include "utils/DirPath.h"
#include "sConfig.h"
#include "xml/util.h"

extern cRng g_Dice;

extern cConfig cfg;

namespace {
    using league::EOwner;
    using league::sFighter;
    using test_game::sheet;

    league::cLeague& the_league() { return g_Game->league(); }
    transfers::cTransfers& market() { return g_Game->league().transfers(); }
    int week_now() { return static_cast<int>(g_Game->get_weeks_played()); }

    /// A game with an arena, a lot of gold and one quiet rival, whose house the player does not fear.
    struct sTransferGame {
        sTransferGame() {
            g_Dice.seed(17);
            the_league().seed(17);
            g_Game->gold().misc_credit(500000);
            auto& building = g_Game->buildings().AddBuilding(BrothelCreationData{30, "Sands", BuildingType::ARENA});
            arena = &dynamic_cast<sArena&>(building);
            arena->business() = {arena::EClass::CITY, arena::STANDS | arena::INFIRMARY};
            auto& rivals = g_Game->rivals();
            while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
            rival = &rivals.CreateRival(establishment::EClass::TOWNHOUSE, "brothel_2", 20000, 0, 12, 5);
        }
        const test_game::sNames names;
        test_game::sHeadlessGame game;
        sArena* arena = nullptr;
        cRival* rival = nullptr;
    };

    const sFighter& named(const std::string& name) {
        for (const auto& [id, fighter] : the_league().fighters()) if (fighter.Name == name) return fighter;
        FAIL("nobody has the name " << name);
        return the_league().fighters().begin()->second;
    }

    /// The first woman of this league and owner who is no star.
    const sFighter& woman(int league, EOwner owner) {
        for (const auto* fighter : the_league().table(league)) {
            if (!fighter->Star && the_league().owner(*fighter) == owner) return *fighter;
        }
        FAIL("nobody is there");
        return *the_league().table(league).front();
    }

    /// Changes what the league knows, by way of its save.
    void rewrite(const std::function<void(tinyxml2::XMLElement&)>& change) {
        tinyxml2::XMLDocument doc;
        auto* el = doc.NewElement("League");
        doc.InsertEndChild(el);
        the_league().save(*el);
        change(*el);
        the_league().load(el);
    }

    void rewrite(int id, const std::function<void(tinyxml2::XMLElement&)>& change) {
        rewrite([&](tinyxml2::XMLElement& el) {
            for (auto* node = el.FirstChildElement("Fighter"); node; node = node->NextSiblingElement("Fighter")) {
                if (node->IntAttribute("Id") == id) change(*node);
            }
        });
    }

    /// As if the weeks between two offers were over, and those in which she does not talk to him.
    void forget_offers(int id = 0) {
        rewrite([&](tinyxml2::XMLElement& el) {
            for (const char* week : {"OfferWeek", "NewWeek", "SaleWeek", "LureWeek"}) el.FirstChildElement("Transfers")->DeleteAttribute(week);
        });
        if (id) rewrite(id, [](tinyxml2::XMLElement& node) { node.DeleteAttribute("RefusedWeek"); });
    }

    void wants(int id, const char* wish, const char* second = nullptr, const char* dislike = nullptr) {
        rewrite(id, [&](tinyxml2::XMLElement& node) {
            node.SetAttribute("Wish", wish);
            for (const auto& [name, value] : {std::make_pair("Second", second), std::make_pair("Dislike", dislike)}) {
                if (value) node.SetAttribute(name, value);
                else node.DeleteAttribute(name);
            }
        });
    }

    std::shared_ptr<sGirl> fighter(int level, const std::string& name, double experience = 40, int style = gladiators::ICE) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName(name, "", "Hale");
        for (int i = 0; i < NUM_SKILLS; ++i) girl->set_skill_direct(static_cast<SKILLS>(i), level);
        for (STATS stat : {STAT_AGILITY, STAT_CONSTITUTION, STAT_STRENGTH, STAT_MANA, STAT_SPIRIT, STAT_CONFIDENCE,
                           STAT_INTELLIGENCE, STAT_CHARISMA, STAT_BEAUTY}) girl->set_stat(stat, level);
        girl->set_stat(STAT_HEALTH, 100);
        girl->m_Gladiator.Experience = experience;
        girl->m_Gladiator.Style = style;
        return girl;
    }

    void refresh(sGirl& girl, JOBS night = JOB_FIGHTARENAGIRLS) {
        girl.set_stat(STAT_HEALTH, 100);
        girl.set_stat(STAT_TIREDNESS, 0);
        girl.set_stat(STAT_HAPPINESS, 100);
        girl.set_stat(STAT_OBEDIENCE, 100);
        girl.m_DayJob = JOB_RESTING;
        girl.m_NightJob = night;
        girl.m_Gladiator.HealedWeek = 0;
    }

    /// Makes an offer until she says yes; the player does not wait for the weeks in which she is silent.
    transfers::sAnswer win_over(int id, transfers::sPromise promise = {}) {
        for (int tries = 0; tries < 200; ++tries) {
            const auto answer = market().offer(id, promise);
            if (answer.Yes) return answer;
            REQUIRE_MESSAGE(answer.Text.find("turned you down") != std::string::npos, answer.Text);
            forget_offers(id);
        }
        return {};
    }

    bool says_news(const std::string& text) {
        const auto& news = the_league().news();
        return std::any_of(news.begin(), news.end(), [&](const std::string& line) { return line.find(text) != std::string::npos; });
    }
}

TEST_CASE("Transfers: each of the 24 stars has her wish, what she can not stand and a rival among the others") {
    std::set<std::string> names;
    for (const auto& star : league::stars()) names.insert(star.Fighter.Name);
    REQUIRE(names.size() == 24);
    int free_women = 0;
    for (const auto& star : league::stars()) {
        CAPTURE(star.Fighter.Name);
        const auto& terms = star.Fighter.Terms;
        CHECK(terms.Known);
        CHECK(terms.Wish != transfers::NO_WISH);
        CHECK(terms.Wish != terms.Second);
        CHECK(terms.Dislike != transfers::NO_DISLIKE);
        CHECK((terms.Wish == transfers::FRIEND || terms.Second == transfers::FRIEND) == (names.count(terms.Friend) == 1));
        CHECK((terms.Dislike == transfers::WOMAN) == (names.count(terms.Foe) == 1));
        CHECK(star.Traits.size() == 3);
        // the quarrels go both ways, but for Freya and Kitana who have one each, too
        REQUIRE(league::star(star.Rival));
        CHECK(star.Rival != star.Fighter.Name);
        CHECK(league::star(star.Rival)->Rival == star.Fighter.Name);
        free_women += star.Fighter.Owner.empty();
    }
    CHECK(free_women == 12);
    CHECK(league::star("Somebody") == nullptr);
}

TEST_CASE("Transfers: each of the 24 stars has a girl file of her own that fits what the league knows of her") {
    sTransferGame game;
    for (const auto& star : league::stars()) {
        CAPTURE(star.Fighter.Name);
        const auto girl = transfers::star_from_file(star.Fighter.Name);
        REQUIRE(girl);
        CHECK(girl->FullName() == star.Fighter.Name);
        CHECK(girl->m_Desc == star.Story);
        CHECK(girl->age() >= 25);
        CHECK_FALSE(girl->IsUnique());
        CHECK_FALSE(girl->is_slave());
        CHECK_FALSE(girl->has_active_trait(traits::VIRGIN));
        for (const auto& trait : star.Traits) {
            CAPTURE(trait);
            CHECK(girl->has_active_trait(trait.c_str()));
        }
        // no trait of the file is unknown to the game, and none shuts out another
        const auto doc = LoadXMLDocument("Resources/Characters/Arena Stars/" + star.Fighter.Name + ".girlsx");
        for (const auto& el : IterateChildElements(*doc->RootElement()->FirstChildElement("Girl"), "Trait")) {
            CAPTURE(el.Attribute("Name"));
            CHECK(girl->has_active_trait(el.Attribute("Name")));
        }
        CHECK(gladiators::skills(*girl, gladiators::EStyle(star.Fighter.Style)) == doctest::Approx(star.Fighter.Skills).epsilon(0.02));
        CHECK(girl->GetImageFolder().str().find("Arena Stars/" + star.Fighter.Name) != std::string::npos);
    }
    CHECK(transfers::star_from_file("Somebody") == nullptr);
}

namespace {
    /// A folder for the stars, which the config names as long as this lives, and one that plays the folder of the game and has
    /// its girl files. Each test has its own ones, as the game remembers what was in a folder.
    struct sStarsFolder {
        std::string old = cfg.arena(), old_game = transfers::game_stars_folder;
        std::filesystem::path dir, game;
        explicit sStarsFolder(const std::string& name) : dir(name), game(name + "_game") {
            std::filesystem::remove_all(dir);
            std::filesystem::remove_all(game);
            std::filesystem::create_directories(dir);
            std::filesystem::create_directories(game);
            for (const auto& file : std::filesystem::directory_iterator(old_game)) {
                if (file.path().extension() == ".girlsx") std::filesystem::copy_file(file.path(), game / file.path().filename());
            }
            cfg.set_value("folders.arena", dir.string());
            transfers::game_stars_folder = game.string();
        }
        ~sStarsFolder() {
            cfg.set_value("folders.arena", old);
            transfers::game_stars_folder = old_game;
            std::filesystem::remove_all(dir);
            std::filesystem::remove_all(game);
        }
        /// A plain picture of one colour.
        void draw(const std::string& woman, const std::string& file) const {
            std::filesystem::create_directories(dir / woman);
            SDL_Surface* picture = SDL_CreateSurface(60, 90, SDL_PIXELFORMAT_RGB24);
            REQUIRE(picture);
            SDL_FillSurfaceRect(picture, nullptr, SDL_MapSurfaceRGB(picture, 70, 110, 160));
            CHECK(SDL_SaveBMP(picture, (dir / woman / file).string().c_str()));
            SDL_DestroySurface(picture);
        }
    };
}

TEST_CASE("Transfers: the portrait of a woman shows her at her work, from her own pictures") {
    sStarsFolder folder("arena_portraits_tmp");
    folder.draw("Xena", "profile1.bmp");
    folder.draw("Xena", "combat1.bmp");
    folder.draw("Diana", "profile1.bmp");                   // no fight
    for (const char* name : {"profile1.bmp", "combat1.bmp", "race1.bmp"}) folder.draw("Epona", name);
    for (const auto& star : league::stars()) {
        if (star.Fighter.Name == "Xena" || star.Fighter.Name == "Diana" || star.Fighter.Name == "Kitana" || star.Fighter.Name == "Triss Merigold") continue;
        folder.draw(star.Fighter.Name, "profile1.bmp");
        folder.draw(star.Fighter.Name, "combat1.bmp");
    }
    std::filesystem::create_directories(folder.dir / "Kitana");
    sTransferGame game;
    const auto file = [](const league::sWoman& woman) { return std::filesystem::path(transfers::portrait(woman)).filename().string(); };
    CHECK(file(named("Xena")) == "combat1.bmp");
    CHECK(file(named("Diana")) == "profile1.bmp");
    // always the fight, whoever she is
    int fights = 0;
    for (const auto& star : league::stars()) fights += file(named(star.Fighter.Name)) == "combat1.bmp";
    CHECK(fights == static_cast<int>(league::stars().size()) - 3);
    CHECK(file(named("Kitana")).empty());                   // an empty folder
    CHECK(file(named("Triss Merigold")).empty());           // no folder
    int records = 0;
    for (const auto& [id, fighter] : the_league().fighters()) {
        if (fighter.Star || fighter.Girl) continue;
        ++records;
        CHECK(file(fighter).empty());
    }
    CHECK(records > 0);
    const auto& racers = g_Game->races().table(races::GOLD);
    const auto epona = std::find_if(racers.begin(), racers.end(), [](const auto* racer) { return racer->Name == "Epona"; });
    REQUIRE(epona != racers.end());
    CHECK(file(**epona) == "race1.bmp");

    // as a girl of the player she keeps them
    REQUIRE(market().buy(named("Ivy Valentine").Id).Yes);
    CHECK(file(named("Ivy Valentine")) == "combat1.bmp");
}

TEST_CASE("Transfers: the files and the pictures of the game go before those in other folders") {
    namespace fs = std::filesystem;
    sStarsFolder folder("arena_stars_tmp");
    sTransferGame game;
    const auto pictures = [](const char* name) { return fs::path(transfers::star_from_file(name)->GetImageFolder().str()); };
    const auto told = [] {
        std::string all;
        for (const auto& one : transfers::ignored_star_files()) if (one.find("arena_stars_tmp") != std::string::npos) all += fs::path(one).generic_string() + "|";
        return all;
    };
    CHECK(pictures("Xena") == folder.game / "Xena");            // nothing is there yet
    CHECK(told().empty());

    // pictures of a fighter and of a racer that the game does not have
    for (const char* name : {"Xena", "Epona"}) {
        fs::create_directories(folder.dir / name);
        CHECK(pictures(name) == folder.dir / name);
    }
    CHECK(told().empty());
    tinyxml2::XMLDocument doc;
    auto* root = doc.NewElement("Girls");
    doc.InsertFirstChild(root);
    const auto& saved = transfers::star_from_file("Xena")->SaveGirlXML(*root);

    // now it has its own of Xena, and the girl of an older save gets them, too
    fs::create_directories(folder.game / "Xena");
    CHECK(pictures("Xena") == folder.game / "Xena");
    CHECK(pictures("Epona") == folder.dir / "Epona");
    sGirl loaded(false);
    REQUIRE(loaded.LoadGirlXML(&saved));
    CHECK(fs::path(loaded.GetImageFolder().str()) == folder.game / "Xena");
    CHECK(told() == "Xena, pictures (arena_stars_tmp/Xena)|");

    // a girl file of a star is never read from there
    fs::copy_file(folder.game / "Diana.girlsx", folder.dir / "Xena.girlsx");
    CHECK(transfers::star_from_file("Xena")->FullName() == "Xena");
    CHECK(told() == "Xena (arena_stars_tmp/Xena.girlsx)|Xena, pictures (arena_stars_tmp/Xena)|");

    // the town does not read any of these folders
    CHECK(transfers::is_stars_folder(DirPath("./arena_stars_tmp/")));
    CHECK(transfers::is_stars_folder(DirPath(folder.game.string().c_str())));
    CHECK(transfers::is_stars_folder(DirPath(DirPath(cfg.characters().c_str())) << "Arena Stars"));
    CHECK_FALSE(transfers::is_stars_folder(DirPath(cfg.characters().c_str())));
}

TEST_CASE("Transfers: a girl of the player with the name of a star is left out until she has another name") {
    namespace fs = std::filesystem;
    struct sGirls {
        std::string old = cfg.characters();
        fs::path dir = "star_names_tmp";
        sGirls() { fs::remove_all(dir); fs::create_directories(dir); cfg.set_value("folders.characters", dir.string()); }
        ~sGirls() { cfg.set_value("folders.characters", old); fs::remove_all(dir); }
        void write(const char* file, std::initializer_list<const char*> names) const {
            std::ofstream out(dir / file);
            out << "<Girls>";
            for (const char* name : names) out << "<Girl Name=\"" << name << "\" Desc=\"-\" Age=\"25\" Health=\"100\"/>";
            out << "</Girls>";
        }
    } girls;
    girls.write("mine.girlsx", {"xena"});                       // also in small letters
    girls.write("racer.girlsx", {"Epona", "Anna Black"});
    std::vector<std::string> notices;
    const auto hear = [&](const std::string& text) { if (text.rfind("NOTICE: ", 0) == 0) notices.push_back(text); };
    const auto count = [](const std::string& name) {
        int found = 0;
        for (int i = 0; const auto* girl = g_Game->girl_pool().GetGirl(i); ++i) found += girl->m_FileName == name;
        return found;
    };
    auto previous = std::move(g_Game);
    g_Game = IGame::CreateGame();
    g_Game->NewGame(hear);
    REQUIRE(notices.size() == 2);
    CHECK(notices[0].rfind("NOTICE: Xena (", 0) == 0);
    CHECK(notices[0].find("mine.girlsx") != std::string::npos);
    CHECK(notices[1].rfind("NOTICE: Epona (", 0) == 0);
    CHECK(count("xena") == 0);
    CHECK(count("Epona") == 0);
    CHECK(count("Anna Black") == 1);

    // the same game again, after she got another name: now she comes, and the others are not there twice
    tinyxml2::XMLDocument doc;
    auto& root = *doc.NewElement("Root");
    doc.InsertFirstChild(&root);
    g_Game->SaveGame(root);
    girls.write("mine.girlsx", {"Zoe"});
    notices.clear();
    g_Game = IGame::CreateGame();
    g_Game->LoadGame(root, hear);
    CHECK(notices.empty());
    CHECK(count("Zoe") == 1);
    CHECK(count("Anna Black") == 1);
    g_Game = std::move(previous);
}

TEST_CASE("Transfers: a star is only in the league, not in the town, and joins the player as her file says") {
    sTransferGame game;
    for (int i = 0; const auto* girl = g_Game->girl_pool().GetGirl(i); ++i) {
        CAPTURE(girl->FullName());
        CHECK_FALSE((girl->IsUnique() && league::star(girl->FullName())));
    }
    const int id = named("Ivy Valentine").Id;
    REQUIRE(market().buy(id).Yes);
    const auto& girl = *the_league().girl(*the_league().find(id));
    CHECK(girl.is_slave());
    CHECK(girl.m_FileName == "Ivy Valentine");
    CHECK(girl.age() == 32);
    CHECK(girl.has_active_trait("Tall"));
    CHECK(girl.crafting() >= 70);
    CHECK(gladiators::skills(girl, gladiators::NET) == doctest::Approx(84).epsilon(0.02));
}

TEST_CASE("Transfers: every woman wants something, always the same one, and it is in the save") {
    sTransferGame game;
    std::map<int, int> count;
    std::map<int, transfers::sTerms> before;
    for (const auto& [id, fighter] : the_league().fighters()) {
        CAPTURE(fighter.Name);
        REQUIRE(fighter.Terms.Known);
        CHECK(fighter.Terms.Wish != transfers::NO_WISH);
        if (!fighter.Star) {
            CHECK(fighter.Terms.Wish <= transfers::LEARNING);
            CHECK(fighter.Terms.Dislike == transfers::NO_DISLIKE);
            ++count[fighter.Terms.Wish];
            CHECK(market().knows(fighter));                 // there is nothing else to find out
        } else {
            CHECK_FALSE(market().knows(fighter));
        }
        if (fighter.Terms.Wish == transfers::REVENGE) CHECK(fighter.Terms.House == game.rival->m_Name);
        before[id] = fighter.Terms;
    }
    // no wish is rare
    CHECK(count.size() == transfers::LEARNING);
    for (const auto& [wish, women] : count) {
        CAPTURE(wish);
        CHECK(women >= 3);
    }
    rewrite([](tinyxml2::XMLElement&) {});
    for (const auto& [id, fighter] : the_league().fighters()) {
        CHECK(fighter.Terms.Wish == before[id].Wish);
        CHECK(fighter.Terms.Second == before[id].Second);
        CHECK(fighter.Terms.Dislike == before[id].Dislike);
        CHECK(fighter.Terms.House == before[id].House);
    }
    // a save from before the transfers: the same names want the same things
    rewrite([](tinyxml2::XMLElement& el) {
        el.DeleteChild(el.FirstChildElement("Transfers"));
        for (auto* node = el.FirstChildElement("Fighter"); node; node = node->NextSiblingElement("Fighter")) {
            for (const char* name : {"Wish", "Second", "Dislike", "Friend", "Foe", "House", "Star"}) node->DeleteAttribute(name);
        }
    });
    for (const auto& [id, fighter] : the_league().fighters()) {
        CAPTURE(fighter.Name);
        CHECK(fighter.Star == (league::star(fighter.Name) != nullptr));
        CHECK(fighter.Terms.Wish == before[id].Wish);
        CHECK(fighter.Terms.Second == before[id].Second);
        CHECK(fighter.Terms.Dislike == before[id].Dislike);
    }
}

TEST_CASE("Transfers: what the player has and does fulfils the wishes") {
    sTransferGame game;
    const int id = woman(league::BRONZE, EOwner::FREE).Id;
    const auto her = [&]() -> const sFighter& { return *the_league().find(id); };
    const auto has = [&](int wish, transfers::sPromise promise = {}) { return market().fulfils(wish, her(), promise); };

    CHECK_FALSE(has(transfers::HALF));
    CHECK(has(transfers::HALF, {true, false}));
    CHECK_FALSE(has(transfers::ONLY_FIGHTS));
    CHECK(has(transfers::ONLY_FIGHTS, {false, true}));

    CHECK_FALSE(has(transfers::GLORY));
    auto runa = fighter(85, "Runa", 90);
    game.arena->add_girl(runa);
    refresh(*runa);
    the_league().sign_up();
    CHECK_FALSE(has(transfers::GLORY));
    rewrite(the_league().find(*runa)->Id, [](tinyxml2::XMLElement& node) { node.SetAttribute("League", league::GOLD); });
    CHECK(has(transfers::GLORY));

    CHECK_FALSE(has(transfers::TEACHER));
    runa->m_DayJob = JOB_DOCTORE;
    CHECK(has(transfers::TEACHER));
    runa->m_Gladiator.Experience = 60;
    CHECK_FALSE(has(transfers::TEACHER));

    CHECK_FALSE(has(transfers::GEAR));
    g_Game->armory().Wishes.Grade = kit::EXCELLENT;
    CHECK(has(transfers::GEAR));
    g_Game->armory().Wishes.Grade = kit::NO_GRADE;
    CHECK_FALSE(has(transfers::GEAR));
    g_Game->armory().store(kit::WEAPON, gladiators::data(gladiators::EStyle(her().Style)).Magic, kit::EXCELLENT);
    CHECK(has(transfers::GEAR));

    CHECK_FALSE(has(transfers::LEARNING));
    auto& school = g_Game->buildings().AddBuilding(BrothelCreationData{10, "School", BuildingType::SCHOOL});
    auto teacher = fighter(60, "Tess");
    school.add_girl(teacher);
    CHECK_FALSE(has(transfers::LEARNING));
    teacher->m_DayJob = JOB_TEACHER;
    CHECK(has(transfers::LEARNING));

    CHECK_FALSE(has(transfers::FAITH));
    g_Game->factions().change(factions::EFaction::CHURCH, 60, "test");
    CHECK(has(transfers::FAITH));

    CHECK_FALSE(has(transfers::STRONG_OWNER));
    g_Game->fear().add(fear::of_building(*game.arena), 60);
    CHECK(has(transfers::STRONG_OWNER));

    rewrite(id, [&](tinyxml2::XMLElement& node) { node.SetAttribute("House", game.rival->m_Name.c_str()); });
    CHECK_FALSE(has(transfers::REVENGE));
    game.rival->m_Relation = ERivalRelation::WAR;
    CHECK(has(transfers::REVENGE));

    CHECK_FALSE(has(transfers::FRIEND));
    rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("Friend", "Tess Hale"); });
    CHECK(has(transfers::FRIEND));

    CHECK(has(transfers::SAFETY));
    runa->m_Gladiator.HealedWeek = week_now() + 3;
    g_Game->NextWeek();
    CHECK_FALSE(has(transfers::SAFETY));
    for (int i = 0; i < 5; ++i) {
        for (auto* girl : {runa.get(), teacher.get()}) refresh(*girl, JOB_RESTING);
        g_Game->NextWeek();
    }
    CHECK(has(transfers::SAFETY));
}

TEST_CASE("Transfers: what a woman can not stand speaks against the player") {
    sTransferGame game;
    const int id = woman(league::BRONZE, EOwner::FREE).Id;
    const auto stands = [&](const char* dislike) {
        rewrite(id, [&](tinyxml2::XMLElement& node) {
            node.SetAttribute("Dislike", dislike);
            node.SetAttribute("Foe", "Tess Hale");
        });
        return market().stands(*the_league().find(id));
    };
    for (const char* dislike : {"fear", "cruelty", "word", "robbery", "slaves", "church", "war", "work", "woman"}) {
        CAPTURE(dislike);
        CHECK(stands(dislike));
    }
    CHECK_FALSE(stands("weak"));            // he has nobody in the silver league

    auto runa = fighter(85, "Runa", 90), tess = fighter(60, "Tess");
    for (auto& girl : {runa, tess}) {
        game.arena->add_girl(girl);
        refresh(*girl);
    }
    the_league().sign_up();
    CHECK_FALSE(stands("woman"));
    rewrite(the_league().find(*runa)->Id, [](tinyxml2::XMLElement& node) { node.SetAttribute("League", league::SILVER); });
    CHECK(stands("weak"));
    runa->set_slave();
    CHECK(stands("slaves"));                // no more than half of them
    tess->set_slave();
    CHECK_FALSE(stands("slaves"));

    g_Game->factions().change(factions::EFaction::CHURCH, 60, "test");
    CHECK_FALSE(stands("church"));
    g_Game->fear().add(fear::of_building(*game.arena), 60);
    CHECK_FALSE(stands("fear"));
    game.rival->m_Relation = ERivalRelation::WAR;
    CHECK_FALSE(stands("war"));

    auto prisoner = fighter(30, "Olga");
    g_Game->dungeon().AddGirl(prisoner, DUNGEON_GIRLKIDNAPPED);
    cGirlTorture torture(prisoner.get());
    CHECK_FALSE(stands("cruelty"));

    game.game.brothel->add_girl(game.arena->remove_girl(tess.get()));
    CHECK_FALSE(stands("work"));
}

TEST_CASE("Transfers: a free woman signs for half a year, keeps her place and brings what she fights with") {
    sTransferGame game;
    const auto& before = named("Vlasta");
    const int id = before.Id, wins = before.Wins, rating = before.rating();
    const double skills = before.Skills, experience = before.Experience;
    // she is worth the trouble: a teacher in the arena and no fear
    auto doctore = fighter(70, "Doro", 95);
    game.arena->add_girl(doctore);
    refresh(*doctore, JOB_DOCTORE);
    g_Game->player().disposition(100);
    CHECK(market().chance(before) == transfers::CHANCE + g_Game->player().disposition() / transfers::DISPOSITION_PART + transfers::CHANCE_WISH);
    CHECK(market().why_not(before).empty());

    const int gold = g_Game->gold().ival();
    const auto answer = win_over(id);
    REQUIRE(answer.Yes);
    CHECK(gold - g_Game->gold().ival() == transfers::SIGNING[league::GOLD]);        // the refusals cost nothing
    const auto& her = *the_league().find(id);
    CHECK(the_league().owner(her) == EOwner::PLAYER);
    CHECK(her.League == league::GOLD);
    CHECK(her.Wins == wins);
    CHECK(her.rating() == rating);
    CHECK(her.Star);
    CHECK(her.Terms.End == week_now() + transfers::CONTRACT_WEEKS);
    CHECK(her.Terms.Met);
    CHECK_FALSE(the_league().story(her).empty());

    sGirl& girl = *the_league().girl(her);
    CHECK(girl.FullName() == "Vlasta");
    CHECK(girl.m_Building == game.arena);
    CHECK_FALSE(girl.is_slave());
    CHECK(girl.age() >= 25);
    CHECK(girl.has_active_trait("Fearless"));
    CHECK(girl.has_active_trait("Charismatic"));
    CHECK_FALSE(girl.has_active_trait(traits::YOUR_DAUGHTER));
    CHECK(girl.m_NightJob == JOB_FIGHTARENAGIRLS);
    CHECK(girl.m_Desc.find("Maidens' War") != std::string::npos);
    CHECK(gladiators::style(girl) == gladiators::BERSERKER);
    CHECK(gladiators::skills(girl, gladiators::BERSERKER) == doctest::Approx(skills).epsilon(0.02));
    CHECK(gladiators::experience(girl) == doctest::Approx(experience));
    CHECK(kit::grade(girl, kit::WEAPON, gladiators::BERSERKER) == kit::EXCELLENT);
    CHECK(market().contracted(girl));

    // her sheet tells it, too
    CHECK(sheet(girl, "Wants").find(": has it") != std::string::npos);
    CHECK(sheet(girl, "Contract") == "26 weeks left");

    // Ivy is her rival from the first day
    REQUIRE(the_league().rival(her));
    CHECK(the_league().rival(her)->Name == "Ivy Valentine");
    CHECK(the_league().table(league::GOLD).size() == 24);

    // the next one of the leagues only comes four weeks later, but one of the qualification does
    CHECK(market().why_not(named("Freya")).find("4 weeks") != std::string::npos);
    CHECK(market().why_not(woman(league::QUALIFICATION, EOwner::FREE)).empty());
}

TEST_CASE("Transfers: she can say no, and then she is silent for eight weeks") {
    sTransferGame game;
    g_Game->player().disposition(-100);
    const int id = named("Arwen").Id;
    wants(id, "glory", nullptr, "weak");
    CHECK(market().chance(*the_league().find(id)) == transfers::CHANCE_LEAST);
    const int gold = g_Game->gold().ival();
    auto answer = market().offer(id);
    for (int i = 0; i < 20 && answer.Yes; ++i) FAIL("she said yes with a chance of 5 percent");
    CHECK(answer.Text.find("turned you down") != std::string::npos);
    CHECK(g_Game->gold().ival() == gold);
    CHECK(market().why_not(*the_league().find(id)).find("8 weeks") != std::string::npos);
    CHECK(market().why_not(named("Freya")).find("this week") != std::string::npos);
    CHECK_FALSE(market().offer(named("Freya").Id).Yes);
    g_Game->NextWeek();
    CHECK(market().why_not(*the_league().find(id)).find("7 weeks") != std::string::npos);
    CHECK(market().why_not(named("Freya")).empty());
}

TEST_CASE("Transfers: the three best of the year are not to be had, and there must be a room and the gold") {
    sTransferGame game;
    std::set<std::string> best;
    for (const auto& [id, fighter] : the_league().fighters()) if (market().untouchable(fighter)) best.insert(fighter.Name);
    CHECK(best.size() == transfers::UNTOUCHABLE);
    CHECK(best.count("Diana"));
    CHECK(market().why_not(named("Diana")).find("three best") != std::string::npos);
    const auto& freya = named("Freya");
    CHECK(market().why_not(freya).empty());
    g_Game->gold().misc_debit(g_Game->gold().ival() - 14999);
    CHECK(market().why_not(freya).find("15000") != std::string::npos);
    g_Game->gold().misc_credit(1000);
    CHECK(market().why_not(freya).empty());
    game.arena->m_NumRooms = 0;
    CHECK(market().why_not(freya).find("free room") != std::string::npos);
}

TEST_CASE("Transfers: a slave of the town costs her market price by her league") {
    sTransferGame game;
    for (const int league : {league::GOLD, league::SILVER, league::BRONZE, league::QUALIFICATION}) {
        CAPTURE(league);
        const auto& her = league == league::GOLD ? named("Ivy Valentine") : woman(league, EOwner::TOWN);
        const int id = her.Id;
        const int price = market().price(her);
        CHECK(price > 0);
        CHECK(market().price(her) == price);
        const int gold = g_Game->gold().ival();
        const auto dice = g_Dice;
        const auto answer = market().buy(id);
        REQUIRE_MESSAGE(answer.Yes, answer.Text);
        CHECK(gold - g_Game->gold().ival() == price);
        cRng now = g_Dice, then = dice;
        CHECK(now.random(1 << 20) == then.random(1 << 20));         // the game goes on as it would have
        sGirl& girl = *the_league().girl(*the_league().find(id));
        CHECK(girl.is_slave());
        CHECK(girl.m_Building == game.arena);
        // she is the one whose price he was told
        const int market_price = std::max(g_Game->tariff().slave_buy_price(girl), transfers::WORTH[league]);
        CHECK(price == doctest::Approx(market_price * transfers::PRICE_PERCENT[league] / 100.0).epsilon(0.02));
        CHECK(price >= transfers::WORTH[league] * transfers::PRICE_PERCENT[league] / 100);
        forget_offers();
    }
    CHECK(named("Ivy Valentine").Terms.End == 0);
}

TEST_CASE("Transfers: a scout and a fight tell what else she wants") {
    sTransferGame game;
    const int id = named("Morana").Id;
    CHECK_FALSE(market().knows(*the_league().find(id)));
    CHECK(market().text(*the_league().find(id)).find("A scout can find out") != std::string::npos);
    const int gold = g_Game->gold().ival();
    REQUIRE(market().scout(id));
    CHECK(gold - g_Game->gold().ival() == transfers::SCOUT);
    CHECK_FALSE(market().scout(id));
    CHECK(market().text(*the_league().find(id)).find("friends of the church") != std::string::npos);

    // a fight does the same, and a win counts for half a year
    auto runa = fighter(100, "Runa", 100);
    game.arena->add_girl(runa);
    refresh(*runa);
    the_league().sign_up();
    rewrite(the_league().find(*runa)->Id, [](tinyxml2::XMLElement& node) { node.SetAttribute("League", league::GOLD); });
    std::string beaten;
    for (int week = 0; week < 5 && beaten.empty(); ++week) {
        g_Game->NextWeek();
        refresh(*runa);
        for (const auto& [other, fighter] : the_league().fighters()) if (fighter.Terms.BeatenWeek >= 0) beaten = fighter.Name;
    }
    REQUIRE_FALSE(beaten.empty());
    CHECK(market().knows(named(beaten)));
}

TEST_CASE("Transfers: who does not get what she had leaves after four weeks, and who has it signs again") {
    for (const bool keeps_it : {true, false}) {
        CAPTURE(keeps_it);
        sTransferGame game;
        const int id = woman(league::SILVER, EOwner::FREE).Id;
        wants(id, "gear");
        g_Game->armory().Wishes.Grade = kit::EXCELLENT;
        REQUIRE(win_over(id).Yes);
        auto* girl = the_league().girl(*the_league().find(id));
        rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("ContractEnd", week_now() + 7); });
        int week = 0, warned = -1, told = -1, left = -1, signed_again = -1;
        for (; week < 10 && left < 0; ++week) {
            girl->m_Gladiator.Kit = {};
            if (!keeps_it) g_Game->armory().Wishes.Grade = kit::NO_GRADE;
            refresh(*girl, JOB_RESTING);
            const std::string name = girl->FullName();
            g_Game->NextWeek();
            if (says_news("you do not give it to her any more")) warned = week;
            if (says_news("ends in 4 weeks")) told = week;
            if (says_news("has left you")) left = week;
            if (says_news("has signed again")) signed_again = week;
        }
        if (keeps_it) {
            CHECK(warned == -1);
            CHECK(told == 2);
            CHECK(signed_again == 6);
            CHECK(left == -1);
            CHECK(the_league().find(id)->Terms.End == week_now() - week + 7 + transfers::CONTRACT_WEEKS);
        } else {
            CHECK(warned == 0);
            CHECK(left == 4);
            const auto& her = *the_league().find(id);
            CHECK(the_league().owner(her) == EOwner::FREE);         // she goes on in the league, but not for him
            CHECK(her.Terms.End == 0);
            CHECK(market().why_not(her).find("does not talk to you") != std::string::npos);
            CHECK(game.arena->num_girls() == 0);
        }
    }
}

TEST_CASE("Transfers: a wound does not drive a woman away who wants to be safe") {
    sTransferGame game;
    const int id = woman(league::SILVER, EOwner::FREE).Id;
    wants(id, "safety");
    REQUIRE(win_over(id).Yes);
    auto* girl = the_league().girl(*the_league().find(id));
    CHECK(the_league().find(id)->Terms.Met);
    for (int week = 0; week < 8; ++week) {
        refresh(*girl, JOB_RESTING);
        if (week == 0) girl->m_Gladiator.HealedWeek = week_now() + gladiators::WOUND_WEEKS + 1;
        g_Game->NextWeek();
        REQUIRE(the_league().owner(*the_league().find(id)) == EOwner::PLAYER);
        if (week == 0) CHECK(the_league().find(id)->Terms.Unmet == 1);
    }
    CHECK(the_league().find(id)->Terms.Unmet == 0);
}

TEST_CASE("Transfers: a word is a word") {
    sTransferGame game;
    const int id = woman(league::SILVER, EOwner::FREE).Id;
    wants(id, "fights", "half");
    const int without = market().chance(*the_league().find(id));
    CHECK(market().chance(*the_league().find(id), {false, true}) == without + transfers::CHANCE_WISH);
    CHECK(market().chance(*the_league().find(id), {true, true}) == without + transfers::CHANCE_WISH + transfers::CHANCE_SECOND);
    REQUIRE(win_over(id, {true, true}).Yes);
    auto* girl = the_league().girl(*the_league().find(id));
    CHECK(girl->house() == 50);
    CHECK(girl->house_promised());
    girl->house(80);
    CHECK(girl->house() == 50);
    // training is a part of it, the job of the announcer is not
    refresh(*girl, JOB_FIGHTTRAIN);
    g_Game->NextWeek();
    CHECK(the_league().find(id)->Terms.Unmet == 0);
    const int freya = named("Freya").Id;
    CHECK(market().stands(*the_league().find(freya)));
    bool gone = false;
    for (int week = 0; week < 6 && !gone; ++week) {
        refresh(*girl, JOB_ANNOUNCER);
        g_Game->NextWeek();
        gone = says_news("You have broken your word");
    }
    CHECK(gone);
    CHECK_FALSE(market().stands(*the_league().find(freya)));        // the others hear of it
}

TEST_CASE("Transfers: the player sells one of his fighters for the price of her league in a quarter of a year") {
    sTransferGame game;
    auto runa = fighter(70, "Runa", 60), mira = fighter(70, "Mira", 60), lena = fighter(50, "Lena", 10);
    for (auto& girl : {runa, mira, lena}) {
        girl->set_slave();
        game.arena->add_girl(girl);
        refresh(*girl);
    }
    the_league().sign_up();
    const auto put = [&](sGirl& girl, int league, int weeks) {
        rewrite(the_league().find(girl)->Id, [&](tinyxml2::XMLElement& node) {
            node.SetAttribute("League", league);
            node.SetAttribute("JoinedWeek", week_now() - weeks);
        });
    };
    for (int i = 0; i < 14; ++i) {
        for (auto& girl : {runa, mira, lena}) refresh(*girl, JOB_RESTING);
        g_Game->NextWeek();
    }
    for (auto& girl : {runa, mira, lena}) refresh(*girl);
    the_league().sign_up();
    put(*runa, league::GOLD, transfers::SALE_WEEKS - 1);
    put(*mira, league::SILVER, transfers::SALE_WEEKS);
    CHECK(market().sale_percent(*runa) == 100);         // she has not fought for him long enough
    CHECK(market().sale_percent(*mira) == 200);
    CHECK(market().sale_percent(*lena) == 100);
    put(*runa, league::GOLD, transfers::SALE_WEEKS);
    CHECK(market().sale_percent(*runa) == 300);

    // three at once: only the first of them is a sale of a famous fighter
    const int plain[] = {g_Game->tariff().slave_sale_price(*runa, 0), g_Game->tariff().slave_sale_price(*mira, 1), g_Game->tariff().slave_sale_price(*lena, 2)};
    const auto prices = market().sale_prices({runa.get(), mira.get(), lena.get()});
    CHECK(prices[0] == 3 * std::max(plain[0], transfers::WORTH[league::GOLD] * transfers::RESALE_PERCENT / 100));
    CHECK(prices[1] == plain[1]);
    CHECK(prices[2] == plain[2]);
    CHECK(market().text(*the_league().find(*runa)).find("A buyer pays you " + std::to_string(prices[0]) + " gold") != std::string::npos);
    const int id = the_league().find(*runa)->Id;
    const int gold = g_Game->gold().ival();
    cGirls::SellSlaves({runa.get(), mira.get(), lena.get()});
    CHECK(g_Game->gold().ival() - gold == prices[0] + prices[1] + prices[2]);
    CHECK(game.game.sink->has_message_containing("Mira Hale for " + std::to_string(plain[1]) + " gold and\nLena Hale"));

    // she goes on in the league as the slave of somebody in the town
    const auto& her = *the_league().find(id);
    CHECK(the_league().owner(her) == EOwner::TOWN);
    CHECK(her.League == league::GOLD);
    CHECK(her.Name == "Runa Hale");
    CHECK(her.Skills == doctest::Approx(70).epsilon(0.05));
    auto olga = fighter(70, "Olga", 60);
    olga->set_slave();
    game.arena->add_girl(olga);
    refresh(*olga);
    the_league().sign_up();
    put(*olga, league::GOLD, transfers::SALE_WEEKS);
    CHECK(market().sale_percent(*olga) == 100);         // the next one in a quarter of a year
}

TEST_CASE("Transfers: a freed fighter stays if she has what she wants, and else she waits four weeks") {
    for (const bool has_it : {true, false}) {
        CAPTURE(has_it);
        sTransferGame game;
        const int id = woman(league::SILVER, EOwner::TOWN).Id;
        wants(id, "gear");
        REQUIRE(market().buy(id).Yes);
        auto* girl = the_league().girl(*the_league().find(id));
        girl->m_Gladiator.Kit = {};
        CHECK_FALSE(market().contracted(*girl));
        if (has_it) g_Game->armory().Wishes.Grade = kit::EXCELLENT;
        cGirls::FreeGirls({girl}, false);
        CHECK(game.game.sink->has_message_containing(has_it ? "stays with you and signs a contract" : "She waits 4 weeks for it"));
        CHECK(market().contracted(*girl));
        for (int week = 0; week < 6 && the_league().owner(*the_league().find(id)) == EOwner::PLAYER; ++week) {
            refresh(*girl, JOB_RESTING);
            g_Game->NextWeek();
        }
        CHECK(the_league().owner(*the_league().find(id)) == (has_it ? EOwner::PLAYER : EOwner::FREE));
    }
}

TEST_CASE("Transfers: a slave who has what she wants obeys, and one who wins the tournament asks for her freedom") {
    sTransferGame game;
    const int id = woman(league::SILVER, EOwner::TOWN).Id;
    wants(id, "safety");
    REQUIRE(market().buy(id).Yes);
    auto* girl = the_league().girl(*the_league().find(id));
    rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("AskedWeek", week_now()); });
    CHECK(market().text(*the_league().find(id)).find("asks you for her freedom") != std::string::npos);
    int told = -1, before = 0;
    for (int week = 0; week < 6; ++week) {
        refresh(*girl, JOB_RESTING);
        girl->set_stat(STAT_OBEDIENCE, 60);
        before = girl->obedience();
        g_Game->NextWeek();
        if (!says_news("is still a slave")) continue;
        told = week;
        CHECK(girl->obedience() < before);
    }
    CHECK(told == transfers::GRACE_WEEKS);
}

TEST_CASE("Transfers: a fighter of a rival costs more, and her wish counts when the player courts her") {
    sTransferGame game;
    the_league().fighters();
    const sFighter* her = nullptr;
    for (const auto& [id, fighter] : the_league().fighters()) if (the_league().owner(fighter) == EOwner::RIVAL) her = &fighter;
    REQUIRE(her);
    const int id = her->Id;
    auto& girl = *the_league().girl(*her);
    const auto put = [&](int league) { rewrite(id, [&](tinyxml2::XMLElement& node) { node.SetAttribute("League", league); }); };
    CHECK(market().why_not(*the_league().find(id)).find(game.rival->m_Name) != std::string::npos);
    if (!girl.is_slave()) girl.set_slave();
    put(league::QUALIFICATION);
    game.rival->m_InTrouble = true;             // it sells her although its house is not full
    const int plain = poaching::asking_price(*game.rival, girl);
    REQUIRE(plain > 0);
    put(league::GOLD);
    CHECK(poaching::asking_price(*game.rival, girl) >= plain);
    CHECK(poaching::price_text(*game.rival, girl).find("gold league of the arena") != std::string::npos);

    girl.remove_status(STATUS_SLAVE);
    girl.set_stat(STAT_HAPPINESS, 60);
    girl.house(60);
    wants(id, "gear");
    const int without = g_Game->rivals().court_asks(*game.rival, girl);
    CHECK(g_Game->rivals().court_text(*game.rival, girl).find("does not care about you") != std::string::npos);
    g_Game->armory().Wishes.Grade = kit::EXCELLENT;
    const int with = g_Game->rivals().court_asks(*game.rival, girl);
    CHECK(market().court_points(girl) == transfers::COURT_WISH);
    CHECK(with < without);
    CHECK(g_Game->rivals().court_text(*game.rival, girl).find("she likes you") != std::string::npos);
}

TEST_CASE("Transfers: a rival lures a free fighter away who does not have what she wants") {
    for (const std::string way : {"nothing", "wish", "gold"}) {
        CAPTURE(way);
        sTransferGame game;
        while (g_Game->rivals().player_safe_from(*game.rival)) g_Game->NextWeek();
        auto runa = fighter(75, "Runa", 60);
        game.arena->add_girl(runa);
        refresh(*runa);
        the_league().sign_up();
        const int id = the_league().find(*runa)->Id;
        rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("League", league::SILVER); });
        wants(id, "gear");
        market().Keeps = false;
        bool offered = false;
        for (int week = 0; week < 80 && !offered; ++week) {
            refresh(*runa);
            rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("League", league::SILVER); });
            g_Game->NextWeek();
            offered = says_news("wants Runa Hale to fight for it");
        }
        REQUIRE(offered);
        CHECK(market().text(*the_league().find(id)).find("has made her an offer") != std::string::npos);
        rewrite([](tinyxml2::XMLElement&) {});          // the offer is in the save
        if (way == "wish") g_Game->armory().Wishes.Grade = kit::EXCELLENT;
        if (way == "gold") market().Keeps = true;
        refresh(*runa, JOB_RESTING);
        g_Game->NextWeek();
        const auto& her = *the_league().find(id);
        if (way == "nothing") {
            CHECK(the_league().owner(her) == EOwner::RIVAL);
            CHECK(says_news("has left you for " + game.rival->m_Name));
        } else {
            CHECK(the_league().owner(her) == EOwner::PLAYER);
            CHECK((her.Terms.End > 0) == (way == "gold"));
        }
    }
}

TEST_CASE("Transfers: the contract of a woman of the player's own costs him once, and she stays when it ends") {
    sTransferGame game;
    auto runa = fighter(75, "Runa", 60);
    game.arena->add_girl(runa);
    refresh(*runa);
    the_league().sign_up();
    const int id = the_league().find(*runa)->Id;
    wants(id, "gear");
    CHECK(sheet(*runa, "Wants") == "Good arms: does not have it");
    CHECK(sheet(*runa, "Contract").empty());
    rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("ContractEnd", week_now() + 2); });
    CHECK(sheet(*runa, "Contract") == "2 weeks left");
    refresh(*runa, JOB_RESTING);
    g_Game->NextWeek();
    CHECK(market().contracted(*runa));
    CHECK(sheet(*runa, "Contract") == "1 week left");
    refresh(*runa, JOB_RESTING);
    g_Game->NextWeek();
    CHECK(says_news("The contract of Runa Hale is over. She stays with you"));
    CHECK_FALSE(says_news("has signed again"));
    CHECK_FALSE(market().contracted(*runa));
    CHECK(the_league().owner(*the_league().find(id)) == EOwner::PLAYER);
    CHECK(runa->m_Building == game.arena);
}

TEST_CASE("Transfers: a free fighter whom the player fires goes on in the league on her own account") {
    sTransferGame game;
    auto runa = fighter(75, "Runa", 60);
    game.arena->add_girl(runa);
    refresh(*runa);
    the_league().sign_up();
    const int id = the_league().find(*runa)->Id;
    rewrite(id, [](tinyxml2::XMLElement& node) { node.SetAttribute("League", league::SILVER); });
    cGirls::FireGirls({runa.get()});
    CHECK(game.arena->num_girls() == 0);
    const auto* her = the_league().find(id);
    REQUIRE(her);
    CHECK(her->Name == "Runa Hale");
    CHECK(her->League == league::SILVER);
    CHECK(the_league().owner(*her) == EOwner::FREE);
    CHECK(her->Skills == doctest::Approx(gladiators::skills(*runa, gladiators::style(*runa))));
}

TEST_CASE("Transfers: two rivals make peace, and the other one comes more easily") {
    sTransferGame game;
    auto runa = fighter(75, "Runa", 60);
    game.arena->add_girl(runa);
    refresh(*runa);
    the_league().sign_up();
    const int id = the_league().find(*runa)->Id, other = named("Freya").Id;
    CHECK_FALSE(market().why_no_peace(*the_league().find(id)).empty());
    rewrite(id, [&](tinyxml2::XMLElement& node) {
        node.SetAttribute("Past", (std::to_string(other) + " 2 1").c_str());
        node.SetAttribute("Rival", other);
    });
    const int before = market().chance(*the_league().find(other));
    const int gold = g_Game->gold().ival();
    CHECK(market().make_peace(id).find("have made peace") != std::string::npos);
    CHECK(gold - g_Game->gold().ival() == transfers::PEACE);
    CHECK(the_league().rival(*the_league().find(id)) == nullptr);
    rewrite([](tinyxml2::XMLElement&) {});
    CHECK(market().chance(*the_league().find(other)) == before + transfers::CHANCE_FRIEND);
}

TEST_CASE("Transfers: a star who is lost to everybody comes back to the league as a free woman") {
    sTransferGame game;
    const int id = named("Ivy Valentine").Id;
    REQUIRE(market().buy(id).Yes);
    auto* girl = the_league().girl(*the_league().find(id));
    game.arena->remove_girl(girl);
    g_Game->NextWeek();
    REQUIRE(the_league().find(id));
    const auto& her = *the_league().find(id);
    CHECK(her.Kind == league::EKind::STAR);
    CHECK(the_league().owner(her) == EOwner::FREE);
    CHECK(her.Skills == doctest::Approx(84));
}

// ---------------------------------------------------------------------------------------------------------------------
//  The screen
// ---------------------------------------------------------------------------------------------------------------------
namespace {
    struct sShown {
        test_game::sScreens& ui;
        void woman(int id) {
            const auto* her = the_league().find(id);
            REQUIRE(her);
            auto page = ui.page();
            page.click("#tab-" + std::to_string(her->League));
            page.click("#woman-" + std::to_string(id));
        }
    };
}

TEST_CASE("Transfers: the screen of the league shows what a woman wants and makes the offer") {
    for (auto size : {std::make_pair(1920, 1080), std::make_pair(1366, 768), std::make_pair(1024, 768)}) {
        CAPTURE(size.first);
        // all stars but one have a picture
        sStarsFolder folder("arena_screen_tmp");
        for (const auto& star : league::stars()) if (star.Fighter.Name != "Kitana") folder.draw(star.Fighter.Name, "profile1.bmp");
        test_game::sScreens ui(size.first, size.second);
        if (!ui.ok) return;
        the_league().seed(17);
        g_Game->gold().misc_credit(200000);
        auto& rivals = g_Game->rivals();
        while (rivals.GetRivals().size() < 2) rivals.CreateRandomRival();
        auto& building = g_Game->buildings().AddBuilding(BrothelCreationData{30, "Sands", BuildingType::ARENA});
        auto runa = fighter(80, "Runa", 60);
        building.add_girl(runa);
        refresh(*runa);
        the_league().sign_up();
        g_Game->armory().Wishes.Grade = kit::EXCELLENT;
        g_Game->player().disposition(200);
        ui.open(std::make_shared<cScreenLeague>(), building);
        sShown shown{ui};
        auto page = ui.page();

        // the longest texts are those of the stars, with everything that a scout knows
        for (const auto& star : league::stars()) {
            CAPTURE(star.Fighter.Name);
            const int id = named(star.Fighter.Name).Id;
            shown.woman(id);
            CHECK(page.text("#words").find("She wants ") != std::string::npos);
            CHECK_FALSE(page.shown("#retire"));
            CHECK_FALSE(page.shown("#contract"));
            CHECK_FALSE(page.shown("#peace"));
            CHECK(page.shown("#offer"));
            ui.inside({"#offer", "#scout", "#words"});
            CHECK(page.shown("#picture") == (star.Fighter.Name != "Kitana"));
            CHECK(page.area("#words").h > 200);
            if (star.Fighter.Name == "Mei Terumi") ui.save("transfers_unknown");
            page.click("#scout");
            CHECK(page.text("#words").find("She can not stand ") != std::string::npos);
            CHECK(page.disabled("#scout"));
            ui.inside({"#offer", "#scout", "#words"});
            if (star.Fighter.Name == "Mei Terumi") ui.save("transfers_slave");
            if (star.Fighter.Name == "Yennefer of Vengerberg") ui.save("transfers_free");
        }

        // a free one: half of what she earns helps, the other promise is not offered
        const int yennefer = named("Yennefer of Vengerberg").Id;
        shown.woman(yennefer);
        page.click("#offer");
        ui.save("transfers_offer");
        ui.choose(2);                                               // not now
        CHECK(the_league().owner(*the_league().find(yennefer)) == EOwner::FREE);
        CHECK(the_league().find(yennefer)->Terms.RefusedWeek == -1);
        for (int tries = 0; tries < 40 && the_league().owner(*the_league().find(yennefer)) == EOwner::FREE; ++tries) {
            forget_offers(yennefer);
            ui.screen->init(false);
            shown.woman(yennefer);
            page.click("#offer");
            ui.choose(1);
            if (tries == 0) ui.save("transfers_answer");
            ui.read_message();
        }
        const auto& hers = *the_league().find(yennefer);
        REQUIRE(the_league().owner(hers) == EOwner::PLAYER);
        CHECK(the_league().girl(hers)->house() == 50);
        shown.woman(yennefer);
        CHECK(page.text("#words").find("Her contract ends in 26 weeks.") != std::string::npos);
        CHECK_FALSE(page.shown("#offer"));
        CHECK_FALSE(page.disabled("#peace"));        // Triss is her rival
        ui.inside({"#contract", "#peace", "#retire", "#words"});
        ui.save("transfers_own");

        // the contracts: only the switch, for she has one
        CHECK(market().Keeps);
        page.click("#contract");
        ui.save("transfers_contract");
        ui.choose(0);
        CHECK_FALSE(market().Keeps);
        shown.woman(the_league().find(*runa)->Id);
        page.click("#contract");
        ui.choose(0);
        ui.read_message();
        CHECK(market().contracted(*runa));

        shown.woman(yennefer);
        page.click("#peace");
        ui.save("transfers_peace");
        ui.choose(0);
        ui.read_message();
        CHECK(the_league().rival(*the_league().find(yennefer)) == nullptr);
        CHECK(page.disabled("#peace"));

        // a slave is bought
        forget_offers();
        ui.screen->init(false);
        const int triss = named("Triss Merigold").Id;
        shown.woman(triss);
        page.click("#offer");
        ui.choose(1);
        CHECK(the_league().owner(*the_league().find(triss)) == EOwner::TOWN);
        page.click("#offer");
        ui.save("transfers_buy");
        ui.choose(0);
        ui.read_message();
        CHECK(the_league().owner(*the_league().find(triss)) == EOwner::PLAYER);
        shown.woman(triss);
        CHECK(page.disabled("#contract"));           // she is a slave
        ui.inside({"#contract", "#peace", "#retire", "#words"});

        // a woman of a rival: the button leads to his house
        const sFighter* foreign = nullptr;
        for (const auto& [id, fighter] : the_league().fighters()) if (the_league().owner(fighter) == EOwner::RIVAL) foreign = &fighter;
        REQUIRE(foreign);
        shown.woman(foreign->Id);
        CHECK_FALSE(page.disabled("#offer"));
        CHECK(page.text("#kind").find("belongs to the house of") != std::string::npos);
        ui.inside({"#offer", "#scout", "#words"});
        ui.save("transfers_rival");
        // the texts of his house fit, too: free or a slave, in the gold league
        cRival* house = nullptr;
        int place = -1;
        for (auto& rival : g_Game->rivals().GetRivals()) {
            for (int i = 0; i < static_cast<int>(rival->m_Girls.num()); ++i) {
                if (rival->m_Girls.get_girl(i)->GetID() != foreign->Girl) continue;
                house = &*rival;
                place = i;
            }
        }
        REQUIRE(house);
        rewrite(foreign->Id, [](tinyxml2::XMLElement& node) { node.SetAttribute("League", league::GOLD); });
        cScreenRivalGirls::show(house->m_Lot);
        auto girls = std::make_shared<cScreenRivalGirls>();
        ui.open(girls, building);
        auto& woman = *house->m_Girls.get_girl(place);
        house->m_InTrouble = true;                              // so it sells her, though its house is not half full
        for (const bool slave : {false, true}) {
            CAPTURE(slave);
            if (woman.is_slave() != slave) slave ? woman.set_status(STATUS_SLAVE) : woman.remove_status(STATUS_SLAVE);
            girls->init(false);
            girls->choose(place);
            CHECK(ui.page().text("#words").find("gold league") != std::string::npos);
            ui.inside({"#words", slave ? "#buy" : "#court", "#gang"});
            ui.save(slave ? "transfers_rival_slave" : "transfers_rival_free");
        }
    }
}
