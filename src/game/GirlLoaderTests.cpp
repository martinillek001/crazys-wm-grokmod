
#include <string>
#include "images/sImageSpec.h"
#include "doctest.h"
#include "IGame.h"
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "images/ids.h"

extern std::unique_ptr<IGame> g_Game;

TEST_CASE("the Mistress job loads from Mistress.xml") {
    auto previous = std::move(g_Game);
    g_Game = IGame::CreateGame();
    g_Game->NewGame([](std::string) {});

    const IGenericJob* job = g_Game->job_manager().get_job(JOB_MISTRESS);
    REQUIRE(job != nullptr);
    const auto& info = job->get_info();
    // A job whose XML failed to load is replaced by an empty placeholder without a name.
    CHECK(info.ShortName == "Msts");
    CHECK(info.Title == "Mistress");
    CHECK(info.DefaultImage == sImagePreset(EImageBaseType::DOM));

    g_Game = std::move(previous);
}
