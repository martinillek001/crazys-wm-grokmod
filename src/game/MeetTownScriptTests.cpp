#include <fstream>
#include <sstream>
#include <string>
#include "doctest.h"

namespace {
    std::string read_script(const char* name) {
        std::ifstream file(std::string("Resources/Scripts/") + name);
        std::stringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }

    /// The body of a lua function: from 'function Name(' to the next top level 'function'.
    std::string function_body(const std::string& script, const std::string& name) {
        auto start = script.find("function " + name + "(");
        REQUIRE(start != std::string::npos);
        auto end = script.find("\nfunction ", start + 1);
        return script.substr(start, end == std::string::npos ? std::string::npos : end - start);
    }
}

TEST_CASE("the girl found in town is shown when she appears in the story") {
    auto script = read_script("MeetTownDefault.lua");
    REQUIRE(!script.empty());

    // This is the place where she is first described; the image must be shown before that text.
    auto description = function_body(script, "GirlDescription");
    auto image = description.find("wm.UpdateImage(wm.IMG.PROFILE)");
    REQUIRE(image != std::string::npos);
    auto first_text = description.find("Dialog(");
    CHECK((first_text == std::string::npos || image < first_text));

    // The story starts with the guard. Nothing of that may show her picture: MeetTown itself must not set an image
    // before it has chosen where to go.
    auto meet = function_body(script, "MeetTown");
    CHECK(meet.find("UpdateImage") == std::string::npos);
}

TEST_CASE("the town screen does not show the girl's picture before the story starts") {
    std::ifstream file("src/game/screens/cScreenTown.cpp");
    REQUIRE(file.good());
    std::stringstream buffer;
    buffer << file.rdbuf();
    auto source = buffer.str();
    auto walk = source.find("void cScreenTown::do_walk()");
    REQUIRE(walk != std::string::npos);
    auto body = source.substr(walk, source.find("\nbool cScreenTown::buy_building", walk) - walk);
    // (the event is started with TriggerEvent; before that, the image widget must be hidden, never shown)
    CHECK(body.find("HideWidget(m_GirlImage_id, false)") == std::string::npos);
    CHECK(body.find("PrepareImage(m_GirlImage_id") == std::string::npos);
}
