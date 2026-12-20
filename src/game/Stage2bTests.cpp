/*
 * Tests for stage 2b of the rebuild: events of the jobs with an intensity level and a sexual act (see CHANGES.md).
 */

#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <tinyxml2.h>
#include "doctest.h"
#include "HeadlessTestGame.h"
#include "character/sGirl.h"
#include "character/willingness.h"
#include "character/predicates.h"
#include "jobs/cGenericJob.h"
#include "jobs/cGirlShift.h"
#include "jobs/IBuildingShift.h"
#include "jobs/cJobManager.h"
#include "jobs/EventActs.h"
#include "character/cCustomers.h"
#include "sStorage.h"
#include "text/repo.h"


namespace {
    /// One shift of `job` for her in `building`, to ask a job for its texts directly.
    struct sShiftUnderTest {
        sShiftUnderTest(cBuilding& building, sGirl& girl, JOBS job) :
                building_shift(IBuildingShift::create(&building)), data(&girl, building_shift.get(), job),
                shift(&data, dynamic_cast<const cGenericJob*>(g_Game->job_manager().get_job(job))) {}
        std::unique_ptr<IBuildingShift> building_shift;
        sGirlShiftData data;
        cGirlShift shift;
        std::string text() const { return data.EventMessage.str(); }
    };

    std::shared_ptr<sGirl> nympho(cBuilding& building) {
        auto girl = std::make_shared<sGirl>(false);
        building.add_girl(girl);
        girl->lose_trait("Virgin");
        girl->set_stat(STAT_HEALTH, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->m_DayJob = girl->m_NightJob = JOB_BROTHELBARMAID;
        return girl;
    }

    void make_willing(sGirl& girl) {
        for (auto stat : {STAT_OBEDIENCE, STAT_HAPPINESS, STAT_PCLOVE, STAT_LIBIDO}) girl.set_stat(stat, 100);
        girl.set_stat(STAT_DIGNITY, -100);
        girl.set_stat(STAT_SPIRIT, 0);
        girl.enjoyment(EActivity::FUCKING, 100 - girl.enjoyment(EActivity::FUCKING));
    }

    void make_unwilling(sGirl& girl) {
        for (auto stat : {STAT_OBEDIENCE, STAT_HAPPINESS, STAT_PCLOVE, STAT_PCFEAR, STAT_LIBIDO}) girl.set_stat(stat, 0);
        girl.set_stat(STAT_DIGNITY, 100);
        girl.set_stat(STAT_SPIRIT, 100);
        girl.enjoyment(EActivity::FUCKING, -100 - girl.enjoyment(EActivity::FUCKING));
    }

    willingness::sResult sex_willingness(const sGirl& girl) {
        willingness::sDemand demand;
        demand.Level = 4;
        demand.Primary = EActivity::FUCKING;
        return willingness::evaluate(girl, demand);
    }
}

TEST_CASE("events: a barmaid's quickie is an event of level 4 with the act sex") {
    test_game::sHeadlessGame game;
    auto girl = nympho(*game.brothel);

    SUBCASE("willing, she does it: the skill, the image, the customer") {
        make_willing(*girl);
        REQUIRE(sex_willingness(*girl).WillChance == 0);
        const int skill = girl->get_skill(SKILL_NORMALSEX);
        const int customers = girl->m_NumCusts;
        sShiftUnderTest test(*game.brothel, *girl, JOB_BROTHELBARMAID);
        test.shift.add_text("event.nympho");
        CHECK(test.text().find("${name}") == std::string::npos);
        CHECK(test.text().find("would not go that far") == std::string::npos);
        CHECK(girl->get_skill(SKILL_NORMALSEX) > skill);
        CHECK(girl->m_NumCusts == customers + 1);
        CHECK(test.data.EventImage == sImagePreset(EImageBaseType::VAGINAL));
    }
    SUBCASE("unwilling, she mostly refuses, and then nothing of it happens") {
        make_unwilling(*girl);
        REQUIRE(sex_willingness(*girl).WillChance >= 80);
        int refused = 0;
        for (int i = 0; i < 40; ++i) {
            const int skill = girl->get_skill(SKILL_NORMALSEX);
            sShiftUnderTest test(*game.brothel, *girl, JOB_BROTHELBARMAID);
            test.shift.add_text("event.nympho");
            if (test.text().find("would not go that far") != std::string::npos) {
                ++refused;
                CHECK(girl->get_skill(SKILL_NORMALSEX) == skill);
                CHECK(test.data.Tips == 0);
            }
        }
        CHECK(refused >= 25);
    }
    SUBCASE("a slave you force does it, and it costs her happiness") {
        make_unwilling(*girl);
        girl->set_stat(STAT_HAPPINESS, 50);
        girl->set_slave();
        girl->m_ForcedToWork = true;
        REQUIRE(willingness::is_forced(*girl));
        sShiftUnderTest test(*game.brothel, *girl, JOB_BROTHELBARMAID);
        test.shift.add_text("event.nympho");
        CHECK(test.text().find("would not go that far") == std::string::npos);
        CHECK(girl->happiness() < 50);
    }
    SUBCASE("a virgin never has it") {
        make_willing(*girl);
        girl->gain_trait("Virgin");
        REQUIRE(is_virgin(*girl));
        sShiftUnderTest test(*game.brothel, *girl, JOB_BROTHELBARMAID);
        test.shift.add_text("event.nympho");
        CHECK(test.text().empty());
    }
    SUBCASE("the casino allows nothing above level 2") {
        make_willing(*girl);
        auto& casino = game.casino();
        CHECK(casino.event_level_cap() == 2);
        CHECK(game.brothel->event_level_cap() == 4);
        sShiftUnderTest test(casino, *girl, JOB_BROTHELBARMAID);
        test.shift.add_text("event.nympho");
        CHECK(test.text().empty());
    }
}

TEST_CASE("events: every job text loads, names known acts only, and stays below the cap of its building") {
    // the jobs of the casino: their events may go up to level 2
    const std::set<std::string> casino = {"BarMaid.xml", "BarCook.xml", "BarPiano.xml", "BarSinger.xml",
                                          "BarWaitress.xml", "Dealer.xml", "Entertainer.xml", "XXXEntertainer.xml",
                                          "Escort.xml", "CasinoStripper.xml", "CasinoManager.xml"};
    int files = 0, events = 0;
    for (const auto& entry : std::filesystem::directory_iterator("Resources/Data/Jobs")) {
        if (entry.path().extension() != ".xml") continue;
        const std::string name = entry.path().filename().string();
        INFO(name);
        tinyxml2::XMLDocument doc;
        REQUIRE(doc.LoadFile(entry.path().string().c_str()) == tinyxml2::XML_SUCCESS);
        const auto* messages = doc.RootElement()->FirstChildElement("Messages");
        if (!messages) continue;
        ++files;
        auto repo = ITextRepository::create();
        CHECK_NOTHROW(repo->load(*messages));

        std::vector<const tinyxml2::XMLElement*> todo = {messages};
        while (!todo.empty()) {
            const auto* element = todo.back();
            todo.pop_back();
            for (const auto* child = element->FirstChildElement(); child; child = child->NextSiblingElement()) {
                todo.push_back(child);
            }
            if (const char* act = element->Attribute("Act")) {
                CHECK_MESSAGE(event_acts::find(act) != nullptr, "unknown act " << act);
                ++events;
            }
            if (element->Attribute("Level")) {
                ++events;
                if (casino.count(name)) CHECK(element->IntAttribute("Level") <= 2);
            }
        }
    }
    CHECK(files > 50);
    CHECK(events >= 20);
}

TEST_CASE("the fame of a building stays between 0 and 255 instead of wrapping around") {
    test_game::sHeadlessGame game;
    auto& brothel = *game.brothel;
    brothel.m_Fame = 1;
    brothel.change_fame(-2);        // a street customer who went away unhappy used to make it 255
    CHECK(brothel.m_Fame == 0);
    brothel.m_Fame = 250;
    brothel.change_fame(10);
    CHECK(brothel.m_Fame == 255);
}

namespace {
    std::shared_ptr<sGirl> worker(cBuilding& building, JOBS job) {
        auto girl = std::make_shared<sGirl>(false);
        building.add_girl(girl);
        for (auto stat : {STAT_HEALTH, STAT_HAPPINESS, STAT_OBEDIENCE}) girl->set_stat(stat, 100);
        girl->set_stat(STAT_TIREDNESS, 0);
        girl->set_stat(STAT_PCLOVE, 50);
        girl->m_DayJob = girl->m_NightJob = job;
        return girl;
    }

    int events_with(const sGirl& girl, const std::string& part) {
        int found = 0;
        auto& events = girl.GetEvents();
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            if (events.GetMessage(i).GetMessage().find(part) != std::string::npos) ++found;
        }
        return found;
    }
}

TEST_CASE("the street: a girl on the street on both shifts needs no room") {
    test_game::sHeadlessGame game;
    auto& brothel = *game.brothel;
    brothel.m_NumRooms = 3;
    auto inside = worker(brothel, JOB_WHOREBROTHEL);
    auto street = worker(brothel, JOB_WHORESTREETS);
    auto half = worker(brothel, JOB_WHORESTREETS);
    half->m_NightJob = JOB_RESTING;
    CHECK(brothel.num_girls() == 3);
    CHECK(brothel.girls_in_rooms() == 2);
    CHECK(brothel.free_rooms() == 1);
    street->m_NightJob = JOB_RESTING;
    CHECK(brothel.free_rooms() == 0);
}

TEST_CASE("the farm's food and drinks: the cook and the casino barmaid use the stock first and say what it saved") {
    test_game::sHeadlessGame game;
    auto& casino = game.casino();
    worker(casino, JOB_DEALER);
    auto cook = worker(casino, JOB_BARCOOK);
    auto barmaid = worker(casino, JOB_BARMAID);
    for (auto* girl : {cook.get(), barmaid.get()}) {
        girl->set_skill_direct(SKILL_COOKING, 80);
        girl->set_skill_direct(SKILL_SERVICE, 80);
        girl->set_skill_direct(SKILL_BREWING, 80);
        for (auto stat : {STAT_CHARISMA, STAT_INTELLIGENCE, STAT_AGILITY, STAT_BEAUTY}) girl->set_stat(stat, 70);
    }
    g_Game->storage().add_to_food(500);
    g_Game->storage().add_to_drinks(500);
    const int food = g_Game->storage().food();
    const int drinks = g_Game->storage().drinks();
    g_Game->NextWeek();
    CHECK(g_Game->storage().food() < food);
    CHECK(events_with(*cook, "portions came from the food in your stock") >= 1);
    CHECK(g_Game->storage().drinks() < drinks);
    CHECK(events_with(*barmaid, "drinks came from your stock") >= 1);
}

TEST_CASE("the casino and the brothel: one in two rich winners comes on to the brothel") {
    test_game::sHeadlessGame game;
    auto& casino = game.casino();
    worker(*game.brothel, JOB_WHOREBROTHEL);
    g_Game->customers().GenerateCustomers(*game.brothel, true);
    const int without = g_Game->GetNumCustomers();
    casino.m_RichWinners = 6;
    g_Game->customers().GenerateCustomers(*game.brothel, true);
    CHECK(g_Game->GetNumCustomers() == without + 3);
    CHECK(casino.m_RichWinners == 0);

    SUBCASE("the casino counts a share of its rich guests as winners, if a dealer works the shift") {
        worker(casino, JOB_DEALER);
        worker(casino, JOB_DEALER);
        g_Game->customers().GenerateCustomers(casino, true);
        CHECK(casino.m_RichWinners >= 0);
        CHECK(casino.m_RichWinners <= g_Game->GetNumCustomers() * casino_link::WINNER_SHARE);
    }
}
