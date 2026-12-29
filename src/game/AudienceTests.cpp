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


#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "Applicants.h"
#include "Audience.h"
#include "CustomerDebts.h"
#include "Establishment.h"
#include "Factions.h"
#include "Feasts.h"
#include "Household.h"
#include "Law.h"
#include "Moneylender.h"
#include "Patrons.h"
#include "Poaching.h"
#include "Prison.h"
#include "TownEvents.h"
#include "cGangManager.hpp"
#include "cGameSettings.h"
#include "cGirls.h"
#include "cGold.h"
#include "cRival.h"
#include "cRng.h"
#include "scripting.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "traits/ids.h"
#include "traits/ITraitsCollection.h"
#include "traits/ITraitSpec.h"

// Stage 2 of the changes to the player's house (December 2026): the guests who wait in the house until the player
// receives them, four new kinds of them, the companion and the scribe, and the feasts for others than the nobility.
// The rules are in Audience.h and Feasts.h.

extern cRng g_Dice;

namespace settings {
    extern const char* WORLD_ENCOUNTER_UNIQUE;
}

namespace {
    using audience::EGuest;
    using factions::EFaction;
    using factions::ETownEvent;

    audience::cAudiences& audiences() { return g_Game->audiences(); }
    cBuilding& house() { return *g_Game->buildings().building_with_type(BuildingType::HOUSE); }
    int standing(EFaction faction) { return g_Game->factions().standing(faction); }

    void set_gold(int gold) {
        g_Game->gold().reset();
        g_Game->gold().misc_credit(gold - g_Game->gold().ival());
    }

    void neutral() {
        for (EFaction f : {EFaction::GUARD, EFaction::CITY_HALL, EFaction::NOBILITY, EFaction::CHURCH}) {
            g_Game->factions().change(f, -standing(f), "test");
        }
    }

    std::shared_ptr<sGirl> make_girl(int level = 50) {
        auto girl = std::make_shared<sGirl>(false);
        girl->SetName("Nell", "", "Hart");
        for (SKILLS s : SkillsRange) girl->set_skill_direct(s, level);
        for (STATS stat : {STAT_INTELLIGENCE, STAT_CONSTITUTION, STAT_CHARISMA, STAT_STRENGTH, STAT_CONFIDENCE,
                           STAT_REFINEMENT, STAT_BEAUTY, STAT_AGILITY}) girl->set_stat(stat, level);
        for (STATS stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE, STAT_PCLOVE}) girl->set_stat(stat, 90);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_LEVEL, 20);
        return girl;
    }

    std::shared_ptr<sGirl> add_worker(JOBS job, int level = 95) {
        auto girl = make_girl(level);
        house().add_girl(girl);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    /// Answers the choice boxes with the first option that begins with `start` (the first of all without one), and
    /// notes the questions and the options.
    class cAnswer {
    public:
        explicit cAnswer(std::string start) {
            m_Previous = scripting::set_headless_chooser(
                    [this, start = std::move(start)](const std::string& question, const std::vector<std::string>& options) {
                questions.push_back(question);
                offered = options;
                for (std::size_t i = 0; i < options.size(); ++i) if (options[i].rfind(start, 0) == 0) return (int)i;
                ++missed;
                return 0;
            });
        }
        ~cAnswer() { scripting::set_headless_chooser(m_Previous); }
        cAnswer(const cAnswer&) = delete;
        cAnswer& operator=(const cAnswer&) = delete;
        bool offers(const std::string& start) const {
            return std::any_of(offered.begin(), offered.end(), [&](const std::string& o) { return o.rfind(start, 0) == 0; });
        }
        std::vector<std::string> questions;
        std::vector<std::string> offered;
        int missed = 0;
    private:
        scripting::HeadlessChooser m_Previous;
    };

    /// The player receives the one who waits, and gives this answer.
    void receive(const std::string& answer) {
        REQUIRE(audiences().waiting().size() == 1);
        cAnswer chooser(answer);
        REQUIRE(audiences().receive(audiences().waiting().front().Id));
        scripting::answer_headless_dialogs();
        CHECK(chooser.missed == 0);
        CHECK(audiences().present() == nullptr);
    }

    void town_visit(ETownEvent event) {
        g_Game->town_events().reset();
        REQUIRE(g_Game->town_events().prepare(event));
        audiences().comes(EGuest::TOWN);
    }

    void empty_town() {
        auto& rivals = g_Game->rivals();
        while (!rivals.GetRivals().empty()) rivals.RemoveRival(rivals.GetRivals().front().get());
    }

    cRival& add_rival(int gold = 20000, diplomacy::ECharacter character = diplomacy::ECharacter::PREDATORY) {
        cRival& rival = g_Game->rivals().CreateRival(establishment::EClass::DIVE, "brothel_2", gold, 4, 10, 0);
        rival.m_Character = character;
        return rival;
    }

    void save_and_load(const std::shared_ptr<test_game::sCapturingSink>& sink) {
        tinyxml2::XMLDocument doc;
        auto* root = doc.NewElement("Root");
        doc.InsertFirstChild(root);
        g_Game->SaveGame(*root);
        g_Game = IGame::CreateGame();
        g_Game->set_message_sink(sink);
        g_Game->LoadGame(*root, [](const std::string&) {});
        g_Game->town_events().enabled(false);
    }

    cBuilding& add_school() {
        auto& school = g_Game->buildings().AddBuilding(BrothelCreationData{10, "The Silver Quill", BuildingType::SCHOOL});
        school.set_name("The Silver Quill");
        return school;
    }

    /// The only girl in the player's school.
    sGirl* pupil() { return g_Game->buildings().building_with_type(BuildingType::SCHOOL)->girls().get_girl(0); }

    /// Whether she is one of the unique girls whom the player may still meet somewhere.
    bool in_town(const sGirl& girl) {
        for (int i = 0; const sGirl* other = g_Game->girl_pool().GetGirl(i); ++i) if (other->GetID() == girl.GetID()) return true;
        return false;
    }

    /// The last girl who came to the player's house.
    sGirl* newcomer() { return house().num_girls() == 0 ? nullptr : house().girls().get_girl(house().num_girls() - 1); }
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       who waits, and who leaves
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("audience: the councillor waits until the player receives him, and may wait on") {
    test_game::sHeadlessGame game;
    neutral();
    set_gold(1000);
    town_visit(ETownEvent::BRIDGE);
    REQUIRE(audiences().waiting().size() == 1);
    CHECK(audience::cAudiences::title(audiences().waiting().front()) == "A councillor wants to talk to you");
    CHECK(audience::cAudiences::matter(audiences().waiting().front()) == "He asks for a gift for the old bridge");
    CHECK(game.sink->messages.empty());

    receive("Let me think about it");
    REQUIRE(audiences().waiting().size() == 1);
    CHECK(g_Game->gold().ival() == 1000);
    CHECK(standing(EFaction::CITY_HALL) == 0);

    receive("Give 500 gold");
    CHECK(audiences().waiting().empty());
    CHECK(g_Game->gold().ival() == 500);
    CHECK(standing(EFaction::CITY_HALL) == 12);
    CHECK_FALSE(audiences().receive(1));
    CHECK(game.sink->errors.empty());
}

TEST_CASE("audience: the player ends the week, and who still waits leaves: the old guests as refused") {
    struct sCase { ETownEvent Event; EFaction Faction; int Points; };
    for (const auto& c : {sCase{ETownEvent::BRIDGE, EFaction::CITY_HALL, factions::BRIDGE_REFUSED},
                          sCase{ETownEvent::GUEST, EFaction::NOBILITY, factions::GUEST_REFUSED},
                          sCase{ETownEvent::PRIEST, EFaction::CHURCH, factions::PRIEST_REFUSED}}) {
        test_game::sHeadlessGame game;
        neutral();
        auto slave = make_girl();
        slave->set_slave();
        slave->set_stat(STAT_HAPPINESS, 10);
        game.brothel->add_girl(slave);
        town_visit(c.Event);
        audiences().close();
        CHECK(audiences().waiting().empty());
        CHECK(standing(c.Faction) == c.Points);
        CHECK(slave->is_slave());
        REQUIRE(game.sink->messages.size() == 1);
        // the same when he sends him away himself
        neutral();
        town_visit(c.Event);
        cAnswer chooser(c.Event == ETownEvent::BRIDGE ? "Give nothing" : c.Event == ETownEvent::GUEST ? "Do nothing" : "Send the priest away");
        audiences().receive_all();
        CHECK(chooser.missed == 0);
        CHECK(standing(c.Faction) == c.Points);
    }
}

TEST_CASE("audience: a priest whose slave is no longer there does not wait") {
    test_game::sHeadlessGame game;
    auto slave = make_girl();
    slave->set_slave();
    slave->set_stat(STAT_HAPPINESS, 10);
    game.brothel->add_girl(slave);
    neutral();
    town_visit(ETownEvent::PRIEST);
    CHECK(audience::cAudiences::girl_of(audiences().waiting().front()) == slave.get());
    CHECK(audience::cAudiences::matter(audiences().waiting().front()) == "He is worried about Nell Hart");
    SUBCASE("sold") { game.brothel->remove_girl(slave.get()); }
    SUBCASE("free") { slave->remove_status(STATUS_SLAVE); }
    CHECK(audiences().waiting().empty());
    audiences().close();
    CHECK(standing(EFaction::CHURCH) == 0);
}

TEST_CASE("audience: the debtor, the woman who asks for work and the woman in debt to the casino wait too") {
    test_game::sHeadlessGame game;
    set_gold(50000);

    SUBCASE("the debtor") {
        auto& book = g_Game->debt_book();
        book.Pending = sDebtor{"a docker", 3, 300, 4, "Test Brothel"};
        book.HasPending = true;
        audiences().comes(EGuest::DEBTOR);
        CHECK(audience::cAudiences::title(audiences().waiting().front()) == "A docker owes you 300 gold");
        receive("Let me think about it");
        CHECK(book.HasPending);
        audiences().close();
        CHECK_FALSE(book.HasPending);
        CHECK(g_Game->gold().ival() == 50150);
        CHECK(game.sink->has_message_containing("The moneylender buys the note of a docker"));
    }
    SUBCASE("the woman who asks for work") {
        for (int i = 0; i < 4; ++i) {
            auto girl = make_girl();
            girl->m_AccLevel = 4;
            game.brothel->add_girl(girl);
        }
        REQUIRE(g_Game->applicants().come_to(*game.brothel));
        const std::string name = g_Game->applicants().girl()->FullName();
        CHECK(audience::cAudiences::title(audiences().waiting().front()) == name + " asks for work");
        CHECK(audience::cAudiences::matter(audiences().waiting().front()) == "She would like to live at Test Brothel");
        receive("Let me think about it");
        // she is still there after a save
        save_and_load(game.sink);
        REQUIRE(audiences().waiting().size() == 1);
        REQUIRE(g_Game->applicants().girl());
        CHECK(g_Game->applicants().girl()->FullName() == name);
        cBuilding& brothel = *g_Game->applicants().building();
        CHECK(brothel.name() == "Test Brothel");
        SUBCASE("taken on") {
            receive("Take her on");
            CHECK(brothel.num_girls() == 5);
        }
        SUBCASE("forgotten") {
            audiences().close();
            CHECK(game.sink->has_message_containing(name + " asked you for work, waited, and went home."));
            CHECK(brothel.num_girls() == 4);
        }
        CHECK_FALSE(g_Game->applicants().girl());
        CHECK(audiences().waiting().empty());
    }
    SUBCASE("the woman in debt to the casino") {
        auto girl = make_girl();
        girl->set_slave();
        girl->m_SlaveOrigin = ESlaveOrigin::DEBT;
        audiences().comes(EGuest::CASINO, girl);
        CHECK(audience::cAudiences::title(audiences().waiting().front()) == "Nell Hart cannot pay what she lost");
        receive("Let me think about it");
        SUBCASE("taken") {
            receive("\"I pay the ");
            CHECK(girl->m_Building != nullptr);
            CHECK(g_Game->gold().ival() < 50000);
        }
        SUBCASE("forgotten") {
            audiences().close();
            CHECK(house().num_girls() == 0);
            CHECK(game.sink->has_message_containing("The guard took Nell Hart away for what she lost at your casino."));
        }
        CHECK(audiences().waiting().empty());
    }
    CHECK(game.sink->errors.empty());
}

TEST_CASE("audience: a unique girl who asks for work is nowhere else in town meanwhile, and comes back when refused") {
    test_game::sHeadlessGame game;
    auto unique = std::make_shared<sGirl>(true);
    unique->SetName("Vera", "", "Unique");
    g_Game->girl_pool().AddGirl(unique);
    g_Game->settings().set_value(settings::WORLD_ENCOUNTER_UNIQUE, sPercent(1.f));
    for (int i = 0; i < 4; ++i) {
        auto girl = make_girl();
        girl->m_AccLevel = 4;
        game.brothel->add_girl(girl);
    }
    REQUIRE(in_town(*unique));
    REQUIRE(g_Game->applicants().come_to(*game.brothel));
    REQUIRE(g_Game->applicants().girl() == unique);
    CHECK_FALSE(in_town(*unique));
    receive("Send her away");
    CHECK(in_town(*unique));
    CHECK(audiences().waiting().empty());
}

TEST_CASE("audience: a guest keeps to his building when the moneylender takes another one, and leaves with his own") {
    test_game::sHeadlessGame game;
    cBuilding& school = add_school();
    auto& brothel = g_Game->buildings().AddBuilding(BrothelCreationData{20, "The Red Lamp", BuildingType::BROTHEL});
    brothel.set_name("The Red Lamp");
    auto unique = std::make_shared<sGirl>(true);
    unique->SetName("Vera", "", "Unique");
    g_Game->girl_pool().AddGirl(unique);
    g_Game->settings().set_value(settings::WORLD_ENCOUNTER_UNIQUE, sPercent(1.f));
    std::vector<std::shared_ptr<sGirl>> girls;
    for (int i = 0; i < 4; ++i) {
        girls.push_back(make_girl());
        girls.back()->m_AccLevel = 4;
        brothel.add_girl(girls.back());
    }
    REQUIRE(g_Game->applicants().come_to(brothel));
    REQUIRE(audiences().waiting().size() == 1);

    REQUIRE(g_Game->moneylender().settle_with_building(school));
    CHECK(g_Game->applicants().building() == &brothel);
    CHECK(audiences().waiting().size() == 1);

    for (auto& girl : girls) brothel.remove_girl(girl.get());
    REQUIRE(g_Game->moneylender().settle_with_building(brothel));
    CHECK(audiences().waiting().empty());
    CHECK_FALSE(g_Game->applicants().girl());
    CHECK(in_town(*unique));
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the companion and the scribe
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("audience: the word of the companion adds a point for each of its levels, and never turns a loss into a gain") {
    CHECK(audience::with_word(5, 3) == 8);
    CHECK(audience::with_word(5, 0) == 5);
    CHECK(audience::with_word(-5, 3) == -2);
    CHECK(audience::with_word(-2, 3) == 0);
    CHECK(audience::with_word(0, 3) == 0);
}

TEST_CASE("audience: the best hostess is the companion; the nobility listens less to a slave") {
    test_game::sHeadlessGame game;
    CHECK(household::companion() == nullptr);
    CHECK(household::companions_word(false) == 0);
    auto poor = add_worker(JOB_HOSTESS, 10);
    CHECK(household::companion() == poor.get());
    auto good = add_worker(JOB_HOSTESS, 95);
    CHECK(household::companion() == good.get());
    const int word = household::companions_word(false);
    CHECK(word >= 2);
    CHECK(household::companions_word(true) == word);
    good->set_slave();
    CHECK(household::companions_word(true) == word - 1);
    CHECK(household::companions_word(false) == word);

    // only while a guest is there
    CHECK(audiences().favour(EFaction::CHURCH, 5) == 5);
    neutral();
    set_gold(1000);
    town_visit(ETownEvent::BRIDGE);
    receive("Give 200 gold");
    CHECK(standing(EFaction::CITY_HALL) == 5 + word);
    neutral();
    town_visit(ETownEvent::BRIDGE);
    receive("Give nothing");
    CHECK(standing(EFaction::CITY_HALL) == std::min(0, factions::BRIDGE_REFUSED + word));
    // sent home without a word: nobody spoke for the player
    neutral();
    town_visit(ETownEvent::BRIDGE);
    audiences().close();
    CHECK(standing(EFaction::CITY_HALL) == factions::BRIDGE_REFUSED);
}

TEST_CASE("audience: the companion makes the sums better") {
    test_game::sHeadlessGame game;
    add_worker(JOB_HOSTESS, 95);
    const int word = household::companions_word(false);
    set_gold(0);
    auto& book = g_Game->debt_book();
    book.Pending = sDebtor{"a docker", 3, 400, 4, "Test Brothel"};
    book.HasPending = true;
    audiences().comes(EGuest::DEBTOR);
    receive("Sell the note to the moneylender (" + std::to_string(200 + 10 * word) + " gold now)");
    CHECK(g_Game->gold().ival() == 200 + 10 * word);
}

TEST_CASE("audience: the scribe finds out what an answer brings and what is known of the guest") {
    test_game::sHeadlessGame game;
    neutral();
    set_gold(1000);
    town_visit(ETownEvent::BRIDGE);
    {
        cAnswer chooser("Let me think about it");
        audiences().receive_all();
        CHECK(chooser.offered.at(0) == "Give 500 gold");
    }
    add_worker(JOB_SCRIBE, 95);
    REQUIRE(household::scribe_finds_out());
    {
        cAnswer chooser("Let me think about it");
        audiences().receive_all();
        CHECK(chooser.offered.at(0) == "Give 500 gold (+12 with the city hall)");
        CHECK(chooser.offered.at(1) == "Give 200 gold (+5 with the city hall)");
    }
    audiences().close();

    auto& book = g_Game->debt_book();
    for (bool has_gold : {false, true}) {
        book.Pending = sDebtor{"a docker", 3, 400, 4, "Test Brothel"};
        book.Pending.HasGold = has_gold;
        book.HasPending = true;
        audiences().comes(EGuest::DEBTOR);
        game.sink->messages.clear();
        receive("Forgive him the debt");
        CHECK(game.sink->has_message_containing(has_gold ? "he has the gold, and keeps it at home." : "he has nothing anybody could take."));
    }

    REQUIRE(audiences().invite(EGuest::RUNAWAY));
    audiences().receive(audiences().waiting().front().Id);
    CHECK(audiences().text().find("Your scribe has asked around: ") != std::string::npos);
    scripting::answer_headless_dialogs();
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       a woman who seeks protection
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("audience: the player pays the debt of a woman who seeks protection, and she may work for him") {
    test_game::sHeadlessGame game;
    empty_town();
    int stayed = 0, refused = 0;
    for (int i = 0; i < 60 && (stayed == 0 || refused == 0); ++i) {
        audiences().reset();
        set_gold(5000);
        REQUIRE(audiences().invite(EGuest::SHELTER));
        const auto& guest = audiences().waiting().front();
        const int debt = guest.Gold;
        CHECK(debt >= audience::SHELTER_MIN_DEBT);
        CHECK(debt <= audience::SHELTER_MAX_DEBT);
        CHECK(debt % 10 == 0);
        CHECK(audience::cAudiences::matter(guest) == "A creditor wants " + std::to_string(debt) + " gold from her");
        const int chance = audiences().shelter_chance(guest).Percent;
        const int girls = house().num_girls();
        receive("Pay her debt of " + std::to_string(debt) + " gold and offer her work (" + std::to_string(chance) + "% that she stays)");
        if (house().num_girls() == girls) {
            ++refused;
            CHECK(g_Game->gold().ival() == 5000);
            CHECK(audiences().girl_week() < 0);
            continue;
        }
        ++stayed;
        CHECK(g_Game->gold().ival() == 5000 - debt);
        sGirl* girl = newcomer();
        REQUIRE(girl);
        CHECK_FALSE(girl->is_slave());
        CHECK(girl->m_PrisonDebt == debt * prison::WORK_OFF_PERCENT / 100);
        CHECK(prison::in_debt(*girl));
        // no other girl for a while
        CHECK_FALSE(audiences().fits(EGuest::SHELTER));
        CHECK_FALSE(audiences().fits(EGuest::RUNAWAY));
        CHECK_FALSE(audiences().fits(EGuest::GIFT));
        for (int week = 0; week < audience::GIRL_PAUSE; ++week) g_Game->advance_date();
        CHECK(audiences().fits(EGuest::SHELTER));
    }
    CHECK(stayed > 0);
    CHECK(refused > 0);
    CHECK(game.sink->errors.empty());
}

TEST_CASE("audience: the temple takes her in, for a gift and the favour of the church") {
    test_game::sHeadlessGame game;
    empty_town();
    neutral();
    set_gold(1000);
    REQUIRE(audiences().invite(EGuest::SHELTER));
    receive("Send her to the temple with 50 gold");
    CHECK(g_Game->gold().ival() == 950);
    CHECK(standing(EFaction::CHURCH) == audience::TEMPLE_CHURCH);
    CHECK(house().num_girls() == 0);

    // without the gold for either
    set_gold(20);
    REQUIRE(audiences().invite(EGuest::SHELTER));
    cAnswer chooser("Send her away");
    audiences().receive_all();
    CHECK(chooser.offered.size() == 2);
    CHECK(standing(EFaction::CHURCH) == audience::TEMPLE_CHURCH);

    // a hostile church sends nobody to a house like this
    g_Game->factions().change(EFaction::CHURCH, -60, "test");
    CHECK_FALSE(audiences().fits(EGuest::SHELTER));
}

TEST_CASE("audience: a girl who ran away from a rival stays his until she is taken in; then he wants revenge") {
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = add_rival();
    for (int i = 0; i < prison::RIVAL_KEEPS_GIRLS + 2; ++i) {
        auto girl = make_girl();
        girl->SetName("Rose", "", "No" + std::to_string(i));
        girl->set_stat(STAT_HAPPINESS, i == 3 ? 5 : 80);
        rival.m_Girls.AddGirl(girl);
    }
    const int girls = rival.num_girls();
    bool taken = false;
    for (int i = 0; i < 200 && !taken; ++i) {
        audiences().reset();
        set_gold(5000);
        REQUIRE(audiences().invite(EGuest::SHELTER));
        const auto& guest = audiences().waiting().front();
        if (guest.RivalGirl == 0) continue;
        CHECK(audience::cAudiences::girl_of(guest)->FullName() == "Rose No3");
        CHECK(audience::cAudiences::matter(guest) == "She ran away from " + rival.m_Name);
        CHECK(rival.num_girls() == girls);
        receive("Pay her debt");
        taken = rival.num_girls() < girls;
        if (!taken) CHECK(rival.m_Attitude.points() == 0);
    }
    REQUIRE(taken);
    CHECK(rival.num_girls() == girls - 1);
    CHECK(newcomer()->FullName() == "Rose No3");
    CHECK(rival.m_Attitude.points() < 0);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       a runaway slave
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("audience: a hidden runaway draws suspicion every week, until her owner gives up") {
    test_game::sHeadlessGame game;
    auto& player = g_Game->player();
    const int disposition = player.disposition();
    REQUIRE(audiences().invite(EGuest::RUNAWAY));
    const std::string owner = audiences().waiting().front().Name;
    receive("Hide her");
    CHECK(player.disposition() > disposition);
    sGirl* girl = newcomer();
    REQUIRE(girl);
    CHECK(girl->is_illegal_slave());
    CHECK(girl->m_HidesFrom == owner);
    CHECK(girl->has_active_trait(traits::HIDDEN_SLAVE));
    CHECK_FALSE(girl->has_active_trait(traits::UNREGISTERED_BRAND));

    // saved and loaded
    save_and_load(game.sink);
    girl = newcomer();
    REQUIRE(girl);
    CHECK(girl->m_HidesFrom == owner);
    CHECK(girl->is_illegal_slave());
    CHECK(girl->has_active_trait(traits::HIDDEN_SLAVE));
    CHECK_FALSE(girl->has_active_trait(traits::UNREGISTERED_BRAND));

    auto hidden_week = [&]() {
        const int before = g_Game->player().suspicion();
        audiences().week_end();
        return g_Game->player().suspicion() - before;
    };
    g_Dice.seed(3);
    CHECK(hidden_week() == audience::HIDING_SUSPICION);
    REQUIRE(newcomer() == girl);
    // among customers more people see her
    cBuilding& brothel = *g_Game->buildings().building_with_type(BuildingType::BROTHEL);
    brothel.add_girl(house().remove_girl(girl));
    CHECK(hidden_week() == audience::HIDING_SUSPICION_WORK);

    // her owner gives up when the half a year is over: she is the player's lawful slave
    if (brothel.num_girls() == 1) {
        girl->lose_trait(traits::HIDDEN_SLAVE);
        game.sink->messages.clear();
        CHECK(hidden_week() == 0);
        CHECK(girl->is_slave());
        CHECK_FALSE(girl->is_illegal_slave());
        CHECK(girl->m_HidesFrom.empty());
        CHECK(game.sink->has_message_containing("has given up looking for"));
    }
}

TEST_CASE("audience: the trait of a hidden runaway lasts half a year, and the others lose their brand as before") {
    test_game::sHeadlessGame game;
    REQUIRE(audiences().invite(EGuest::RUNAWAY));
    receive("Hide her");
    sGirl* girl = newcomer();
    REQUIRE(girl);
    int left = 0;
    for (const auto& info : girl->get_trait_info()) {
        if (std::string(info.trait->name()) == traits::HIDDEN_SLAVE) left = info.remaining_time;
    }
    CHECK(left == audience::HIDING_WEEKS);
    // the brand that has faded does not make her lawful: she has none, and her owner still looks for her
    law::expire_brands();
    CHECK(girl->is_illegal_slave());
    // papers settle it
    set_gold(100000);
    REQUIRE(law::buy_papers(*girl));
    CHECK_FALSE(girl->is_illegal_slave());
    CHECK(girl->m_HidesFrom.empty());
    CHECK_FALSE(girl->has_active_trait(traits::HIDDEN_SLAVE));
}

TEST_CASE("audience: somebody tells her owner, or the guard finds her in a raid: she goes back to him") {
    test_game::sHeadlessGame game;
    auto hide = [&]() {
        audiences().reset();
        REQUIRE(audiences().invite(EGuest::RUNAWAY));
        receive("Hide her");
        return newcomer();
    };
    // 2% a week in the house
    int found = 0;
    for (int i = 0; i < 1000; ++i) {
        if (house().num_girls() == 0) hide();
        set_gold(5000);
        neutral();
        audiences().week_end();
        if (house().num_girls() == 0) {
            ++found;
            CHECK(g_Game->gold().ival() == 5000 - law::CONFISCATION_FINE);
            CHECK(standing(EFaction::GUARD) == factions::CONFISCATION_GUARD);
        }
        g_Game->player().suspicion(-100);
    }
    MESSAGE("found in 1000 weeks: ", found);
    CHECK(found > 5);
    CHECK(found < 45);

    // a raid
    while (house().num_girls() > 0) house().remove_girl(house().girls().get_girl(0));
    bool raided = false;
    for (int i = 0; i < 100 && !raided; ++i) {
        if (house().num_girls() == 0) hide();
        std::stringstream ss;
        law::search(ss);
        if (house().num_girls() > 0) continue;
        raided = true;
        CHECK(ss.str().find(", whom you hid, and takes her back to her owner.") != std::string::npos);
    }
    CHECK(raided);
}

TEST_CASE("audience: the player sends the runaway back for the reward, or hands her to the guard") {
    test_game::sHeadlessGame game;
    neutral();
    set_gold(0);
    REQUIRE(audiences().invite(EGuest::RUNAWAY));
    const int reward = audiences().waiting().front().Gold;
    CHECK(reward >= audience::REWARD_MIN);
    CHECK(reward <= audience::REWARD_MAX);
    const int disposition = g_Game->player().disposition();
    receive("Send her back to her owner for " + std::to_string(reward) + " gold");
    CHECK(g_Game->gold().ival() == reward);
    CHECK(g_Game->player().disposition() < disposition);
    REQUIRE(audiences().invite(EGuest::RUNAWAY));
    receive("Hand her over to the guard");
    CHECK(standing(EFaction::GUARD) == audience::RUNAWAY_GUARD);
    CHECK(house().num_girls() == 0);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       a lord's commission
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("audience: the lord pays for the manners of his maid") {
    CHECK(audience::pay_for(0).Gold == 0);
    CHECK(audience::pay_for(34).Nobility == -3);
    CHECK(audience::pay_for(35).Gold == 800);
    CHECK(audience::pay_for(45).Gold == 1400);
    CHECK(audience::pay_for(54).Gold == 1400);
    CHECK(audience::pay_for(100).Gold == 2000);
    CHECK(audience::pay_for(55).Nobility == 8);
}

TEST_CASE("audience: a lord sends no maid whose traits have made her charming already") {
    test_game::sHeadlessGame game;
    neutral();
    add_school();
    g_Game->factions().change(EFaction::NOBILITY, 30, "test");
    for (int seed = 1; seed <= 150; ++seed) {
        CAPTURE(seed);
        g_Dice.seed(seed);
        audiences().close();
        REQUIRE(audiences().invite(EGuest::COMMISSION));
        const sGirl& maid = *audiences().waiting().back().Girl;
        CHECK(maid.refinement() <= 10);
        CHECK(maid.charisma() >= 25);
        CHECK(maid.charisma() <= 35);
    }
}

TEST_CASE("audience: a lord's maid learns manners for eight weeks, does nothing indecent, and goes home") {
    test_game::sHeadlessGame game;
    neutral();
    g_Game->factions().change(EFaction::NOBILITY, 30, "test");
    CHECK_FALSE(audiences().fits(EGuest::COMMISSION));      // only to a school
    cBuilding& school = add_school();
    neutral();
    CHECK_FALSE(audiences().fits(EGuest::COMMISSION));      // and only when the nobility likes the player
    g_Game->factions().change(EFaction::NOBILITY, 30, "test");
    REQUIRE(audiences().invite(EGuest::COMMISSION));
    {
        // without a free room there he can only be sent home
        school.m_NumRooms = 0;
        cAnswer chooser("Let me think about it");
        audiences().receive_all();
        CHECK_FALSE(chooser.offers("Take the commission"));
        school.m_NumRooms = 10;
    }
    receive("Take the commission");
    sGirl* maid = pupil();
    REQUIRE(maid);
    CHECK(audience::is_ward(*maid));
    CHECK_FALSE(maid->is_slave());
    CHECK(maid->refinement() <= 10);
    CHECK(maid->charisma() >= 25);
    CHECK(maid->charisma() <= 35);
    CHECK(maid->m_DayJob == JOB_COURSE_SERVICE);
    CHECK(maid->m_NightJob == JOB_COURSE_SERVICE);
    CHECK(audiences().ward().WeeksLeft == audience::COMMISSION_WEEKS);
    CHECK_FALSE(household::needs_onboarding(*maid));
    CHECK_FALSE(audiences().fits(EGuest::COMMISSION));

    // what she does here
    const auto& jobs = g_Game->job_manager();
    auto valid = [&](JOBS job) { return jobs.get_job(job)->IsJobValid(*maid, false); };
    CHECK(valid(JOB_HOSTESS));
    CHECK(valid(JOB_CLEANHOUSE));
    for (JOBS job : {JOB_WHOREBROTHEL, JOB_BROTHELSTRIPPER, JOB_FIGHTARENAGIRLS, JOB_TRAINING}) {
        const auto check = valid(job);
        CHECK_FALSE(check);
        if (job == JOB_WHOREBROTHEL || job == JOB_BROTHELSTRIPPER) {
            CHECK(check.Reason.find("sent her to learn manners, not this.") != std::string::npos);
        }
    }
    CHECK_FALSE(patrons::cPatrons::may_have_patron(*maid));
    save_and_load(game.sink);
    maid = pupil();
    REQUIRE(maid);
    CHECK(audience::is_ward(*maid));

    set_gold(0);
    const int before = standing(EFaction::NOBILITY);
    maid->set_stat(STAT_REFINEMENT, 60);
    maid->set_stat(STAT_CHARISMA, 50);
    const auto pay = audience::pay_for(audience::manners(*maid));
    CHECK(pay.Gold >= 1400);
    for (int week = 1; week < audience::COMMISSION_WEEKS; ++week) audiences().week_end();
    CHECK(pupil() == maid);
    audiences().week_end();
    CHECK(pupil() == nullptr);
    CHECK(g_Game->gold().ival() == pay.Gold);
    CHECK(standing(EFaction::NOBILITY) == before + pay.Nobility);
    CHECK(audiences().ward().Girl == 0);
}

TEST_CASE("audience: a lord whose maid is gone or a slave is angry") {
    test_game::sHeadlessGame game;
    neutral();
    g_Game->factions().change(EFaction::NOBILITY, 30, "test");
    cBuilding& school = add_school();
    REQUIRE(audiences().invite(EGuest::COMMISSION));
    receive("Take the commission");
    sGirl* maid = pupil();
    REQUIRE(maid);
    const int before = standing(EFaction::NOBILITY);
    SUBCASE("a slave") { maid->set_slave(); }
    SUBCASE("gone") { school.remove_girl(maid); }
    audiences().week_end();
    CHECK(standing(EFaction::NOBILITY) == before + audience::COMMISSION_LOST);
    CHECK(audiences().ward().Girl == 0);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the envoy of a rival
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("audience: the envoy of a rival at war offers a truce") {
    test_game::sHeadlessGame game;
    empty_town();
    CHECK_FALSE(audiences().fits(EGuest::ENVOY));
    cRival& rival = add_rival();
    CHECK_FALSE(audiences().fits(EGuest::ENVOY));           // a rich rival at peace wants nothing
    rival.m_Relation = ERivalRelation::WAR;
    REQUIRE(rival.at_war());
    rival.m_OffersTruce = true;
    set_gold(0);
    const int gold = rival.m_Gold;

    SUBCASE("accepted") {
        REQUIRE(audiences().invite(EGuest::ENVOY));
        CHECK(audience::cAudiences::matter(audiences().waiting().front()) == "He asks for a truce");
        receive("Accept the truce");
        CHECK_FALSE(rival.at_war());
        CHECK(rival.m_Gold == gold);
    }
    SUBCASE("thrown out") {
        const int before = rival.m_Attitude.points();
        REQUIRE(audiences().invite(EGuest::ENVOY));
        receive("Throw him out");
        CHECK(rival.at_war());
        CHECK(rival.m_Attitude.points() == before + audience::THROWN_OUT);
    }
    SUBCASE("for more gold") {
        int paid = 0, refused = 0;
        for (int i = 0; i < 60 && (paid == 0 || refused == 0); ++i) {
            audiences().reset();
            if (!rival.at_war()) rival.m_Relation = ERivalRelation::WAR;
            rival.m_OffersTruce = true;
            rival.m_Gold = gold;
            set_gold(0);
            REQUIRE(audiences().invite(EGuest::ENVOY));
            CHECK(audiences().more_chance(audiences().waiting().front()) == audience::MORE_CHANCE + audience::MORE_LOSING);
            const int more = audiences().waiting().front().Gold;
            REQUIRE(more > 0);
            receive("\"And " + std::to_string(more) + " gold for my trouble.\"");
            if (rival.at_war()) {
                ++refused;
                CHECK(g_Game->gold().ival() == 0);
            } else {
                ++paid;
                CHECK(g_Game->gold().ival() == more);
                CHECK(rival.m_Gold == gold - more);
            }
        }
        CHECK(paid > 0);
        CHECK(refused > 0);
    }
    SUBCASE("the war ended meanwhile") {
        REQUIRE(audiences().invite(EGuest::ENVOY));
        g_Game->rivals().truce(rival);
        CHECK(audiences().waiting().empty());
    }
    CHECK(game.sink->errors.empty());
}

TEST_CASE("audience: a rival short of gold borrows, and pays back with interest what it can") {
    test_game::sHeadlessGame game;
    empty_town();
    cRival& rival = add_rival(100);
    rival.m_InTrouble = true;
    set_gold(10000);
    REQUIRE(audiences().invite(EGuest::ENVOY));
    const int loan = audiences().waiting().front().Gold;
    CHECK(loan >= audience::LOAN_MIN);
    CHECK(loan <= audience::LOAN_MAX);
    receive("Lend him the " + std::to_string(loan) + " gold");
    CHECK(g_Game->gold().ival() == 10000 - loan);
    CHECK(rival.m_Gold == 100 + loan);
    CHECK(rival.m_Attitude.points() == audience::LOAN_THANKS);
    REQUIRE(audiences().loans().size() == 1);
    const int due = loan * 120 / 100;
    CHECK(audiences().loans().front().Due == due);
    CHECK_FALSE(audiences().fits(EGuest::ENVOY));           // it owes the player already
    save_and_load(game.sink);
    REQUIRE(audiences().loans().size() == 1);
    cRival& debtor = *g_Game->rivals().rival_named(audiences().loans().front().Rival);
    set_gold(0);

    for (int week = 1; week < audience::LOAN_WEEKS; ++week) audiences().week_end();
    CHECK(g_Game->gold().ival() == 0);
    SUBCASE("it has the gold") {
        debtor.m_Gold = 100000;
        audiences().week_end();
        CHECK(g_Game->gold().ival() == due);
        CHECK(debtor.m_Gold == 100000 - due);
        CHECK(audiences().loans().empty());
    }
    SUBCASE("it has too little") {
        debtor.m_Gold = due;
        audiences().week_end();
        CHECK(g_Game->gold().ival() == due / 2);
        REQUIRE(audiences().loans().size() == 1);
        CHECK(audiences().loans().front().Due == due - due / 2);
        debtor.m_Gold = 100000;
        audiences().week_end();
        CHECK(g_Game->gold().ival() == due);
        CHECK(audiences().loans().empty());
    }
    SUBCASE("it is gone") {
        empty_town();
        audiences().week_end();
        CHECK(g_Game->gold().ival() == 0);
        CHECK(audiences().loans().empty());
    }
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       when they come
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("audience: new guests come in quiet weeks, not two within two weeks, the same kind not within eight") {
    test_game::sHeadlessGame game;
    empty_town();
    neutral();
    g_Game->town_events().enabled(true);
    g_Dice.seed(11);
    const int weeks = 1040;
    int came = 0, last = -100;
    int kinds[audience::GUESTS] = {}, last_of[audience::GUESTS];
    std::fill(std::begin(last_of), std::end(last_of), -100);
    for (int week = 0; week < weeks; ++week) {
        audiences().close();
        audiences().week_end();
        if (!audiences().waiting().empty()) {
            REQUIRE(audiences().waiting().size() == 1);
            const int kind = (int)audiences().waiting().front().Kind;
            CHECK(week - last >= audience::NEW_PAUSE);
            CHECK(week - last_of[kind] >= audience::NEW_REPEAT);
            ++came;
            ++kinds[kind];
            last = last_of[kind] = week;
        }
        g_Game->advance_date();
    }
    MESSAGE("new guests in 20 years: ", came, ", shelter ", kinds[(int)EGuest::SHELTER], ", runaways ", kinds[(int)EGuest::RUNAWAY]);
    CHECK(kinds[(int)EGuest::SHELTER] > 0);
    CHECK(kinds[(int)EGuest::RUNAWAY] > 0);
    CHECK(kinds[(int)EGuest::COMMISSION] == 0);
    CHECK(kinds[(int)EGuest::ENVOY] == 0);
    CHECK(came > weeks / 10);
    CHECK(came < weeks / 4);

    // none while another guest is there
    audiences().close();
    for (int i = 0; i < 100; ++i) {
        audiences().reset();
        town_visit(ETownEvent::BRIDGE);
        audiences().week_end();
        CHECK(audiences().waiting().size() == 1);
    }
}

TEST_CASE("audience: without a window the guests are received at the end of the week, and the house takes them in") {
    test_game::sHeadlessGame game;
    empty_town();
    neutral();
    g_Game->town_events().enabled(true);
    set_gold(100000);
    int received = 0;
    for (int week = 0; week < 30; ++week) {
        game.sink->messages.clear();
        g_Game->NextWeek();
        if (game.sink->has_message_containing("in your house to talk to you: ")) ++received;
        CHECK(audiences().waiting().empty());
        CHECK(audiences().present() == nullptr);
    }
    CHECK(received > 0);
    CHECK(game.sink->errors.empty());
}

TEST_CASE("audience: who waits is saved with the game") {
    test_game::sHeadlessGame game;
    empty_town();
    neutral();
    cRival& rival = add_rival(100);
    rival.m_InTrouble = true;
    const std::string rival_name = rival.m_Name;
    REQUIRE(audiences().invite(EGuest::RUNAWAY));
    REQUIRE(audiences().invite(EGuest::ENVOY));
    town_visit(ETownEvent::GUEST);
    std::vector<std::string> titles, matters;
    for (const auto& guest : audiences().waiting()) {
        titles.push_back(audience::cAudiences::title(guest));
        matters.push_back(audience::cAudiences::matter(guest));
    }
    const std::string name = audience::cAudiences::girl_of(audiences().waiting().front())->FullName();
    save_and_load(game.sink);
    REQUIRE(audiences().waiting().size() == 3);
    for (std::size_t i = 0; i < 3; ++i) {
        CHECK(audience::cAudiences::title(audiences().waiting()[i]) == titles[i]);
        CHECK(audience::cAudiences::matter(audiences().waiting()[i]) == matters[i]);
    }
    CHECK(audience::cAudiences::girl_of(audiences().waiting().front())->FullName() == name);
    CHECK_FALSE(in_town(*audience::cAudiences::girl_of(audiences().waiting().front())));
    CHECK(audiences().waiting()[1].Name == rival_name);
    CHECK(g_Game->town_events().pending() == ETownEvent::GUEST);
}

// ---------------------------------------------------------------------------------------------------------------------
//                                       the feasts for others
// ---------------------------------------------------------------------------------------------------------------------

namespace {
    feasts::cFeasts& the_feasts() { return *feasts::of(house()); }

    /// A feast by hostesses (and, if she cooks, a cook) of this performance.
    void feast(double performance, double cook = 0) {
        const int needed = feasts::WEEKS - the_feasts().weeks();
        for (int week = 0; week < needed; ++week) {
            for (bool night : {false, true}) {
                for (int i = 0; i < feasts::HOSTESSES; ++i) the_feasts().hostess(performance, night);
                if (cook > 0) the_feasts().cook(cook, night);
            }
            the_feasts().week(house());
        }
    }
    const feasts::sInvitation CITY{feasts::EGuests::CITY_HALL, ""};
    const feasts::sInvitation CHURCH{feasts::EGuests::CHURCH, ""};
    const feasts::sInvitation NOBILITY{};
}

TEST_CASE("feasts: the player chooses the guests; then the next feast is for the nobility again") {
    test_game::sHeadlessGame game;
    neutral();
    set_gold(100000);
    CHECK(the_feasts().guests() == NOBILITY);
    REQUIRE(the_feasts().invite(CITY));
    feast(200, 200);
    CHECK(standing(EFaction::CITY_HALL) == feasts::favour(feasts::EGuests::CITY_HALL, the_feasts().last_grade()));
    CHECK(standing(EFaction::CITY_HALL) > 0);
    CHECK(standing(EFaction::NOBILITY) == 0);
    CHECK(g_Game->gold().ival() == 100000 - feasts::COST);
    CHECK(the_feasts().guests() == NOBILITY);
    CHECK(feasts::text(house()).find("of favour with the city hall.") != std::string::npos);

    // not again within eight weeks: the next one would be in four
    CHECK_FALSE(the_feasts().invite(CITY));
    CHECK(the_feasts().why_not(CITY) == "They were your guests not long ago: once in 8 weeks is enough.");
    CHECK(the_feasts().invite(CHURCH));
    CHECK(the_feasts().invite(NOBILITY));
    for (int week = 0; week < 4; ++week) g_Game->advance_date();
    save_and_load(game.sink);
    CHECK_FALSE(the_feasts().invite(CITY));
    g_Game->advance_date();
    CHECK(the_feasts().invite(CITY));
}

TEST_CASE("feasts: once the hostesses have begun, the choice is for the feast after it") {
    test_game::sHeadlessGame game;
    neutral();
    set_gold(100000);
    for (int i = 0; i < feasts::HOSTESSES; ++i) the_feasts().hostess(150, false);
    the_feasts().week(house());
    REQUIRE(the_feasts().weeks() == 1);
    REQUIRE(the_feasts().invite(CHURCH));
    CHECK(the_feasts().guests() == NOBILITY);
    CHECK(the_feasts().open() == CHURCH);
    save_and_load(game.sink);
    CHECK(the_feasts().open() == CHURCH);
    feast(200, 200);
    CHECK(standing(EFaction::NOBILITY) > 0);
    CHECK(standing(EFaction::CHURCH) == 0);
    CHECK(the_feasts().guests() == CHURCH);
    set_gold(1000);
    feast(200, 200);
    CHECK(standing(EFaction::CHURCH) > 0);
    CHECK(g_Game->gold().ival() == 1000 - feasts::COST_CHURCH);
}

TEST_CASE("feasts: the poor come for the food: the cook decides") {
    test_game::sHeadlessGame game;
    neutral();
    set_gold(100000);
    auto grade = [&](const feasts::sInvitation& guests, double hostesses, double cook) {
        the_feasts().load(nullptr);
        REQUIRE(the_feasts().invite(guests));
        feast(hostesses, cook);
        return the_feasts().last_grade();
    };
    CHECK(grade(CHURCH, 60, 240) > grade(NOBILITY, 60, 240));
    CHECK(grade(CHURCH, 240, 0) < grade(NOBILITY, 240, 0));
    for (auto guests : {feasts::EGuests::NOBILITY, feasts::EGuests::CITY_HALL, feasts::EGuests::CHURCH, feasts::EGuests::RIVAL}) {
        for (int g = 1; g <= 7; ++g) CHECK(feasts::favour(guests, g) > feasts::favour(guests, g - 1));
        CHECK(feasts::favour(guests, 0) < 0);
    }
}

TEST_CASE("feasts: a dinner of reconciliation ends a war") {
    test_game::sHeadlessGame game;
    empty_town();
    set_gold(100000);
    cRival& rival = add_rival();
    const feasts::sInvitation dinner{feasts::EGuests::RIVAL, rival.m_Name};
    CHECK(feasts::everyone().size() == 4);
    rival.m_Relation = ERivalRelation::WAR;
    REQUIRE(rival.at_war());
    int before = rival.m_Attitude.points();
    REQUIRE(the_feasts().invite(dinner));
    feast(10);                                  // a bad one makes it worse
    CHECK(rival.at_war());
    CHECK(rival.m_Attitude.points() < before);
    for (int week = 0; week < feasts::PAUSE; ++week) g_Game->advance_date();
    before = rival.m_Attitude.points();
    REQUIRE(the_feasts().invite(dinner));
    feast(200, 200);
    CHECK_FALSE(rival.at_war());
    CHECK(rival.m_Attitude.points() > before);

    // a rival who is gone does not come: the feast is for the nobility
    for (int week = 0; week < feasts::PAUSE; ++week) g_Game->advance_date();
    REQUIRE(the_feasts().invite(dinner));
    empty_town();
    CHECK_FALSE(the_feasts().why_not(dinner).empty());
    neutral();
    feast(200, 200);
    CHECK(the_feasts().last_guests() == NOBILITY);
    CHECK(standing(EFaction::NOBILITY) > 0);
}

TEST_CASE("feasts: after an excellent one the nobility may send a slave as a gift") {
    test_game::sHeadlessGame game;
    neutral();
    set_gold(1000000);
    for (int i = 0; i < 100; ++i) audiences().after_feast(audience::GIFT_GRADE - 1);
    CHECK(audiences().waiting().empty());
    int gifts = 0;
    for (int i = 0; i < 400; ++i) {
        audiences().reset();
        audiences().after_feast(audience::GIFT_GRADE);
        gifts += (int)audiences().waiting().size();
    }
    CHECK(gifts > 65);
    CHECK(gifts < 135);
    audiences().reset();
    REQUIRE(audiences().invite(EGuest::GIFT));
    receive("Accept the gift");
    sGirl* girl = newcomer();
    REQUIRE(girl);
    CHECK(girl->is_slave());
    CHECK_FALSE(girl->is_illegal_slave());
}
