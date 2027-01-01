// wm-ui-demo <old|kit|rml> <width> <height> <folder>
// Opens the town of the real game, runs the real script BouncerShakedown from MeetTownDefault.lua in the given
// technique, answers it with keys and the mouse, and saves pictures.
#include <chrono>
#include <iostream>
#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest.h"
#include "demo.h"
#include "CLog.h"
#include "sConfig.h"
#include "cRng.h"
#include "HeadlessTestGame.h"
#include "InterfaceProcesses.h"
#include "cNameList.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "screens/cGameWindow.h"
#include "screens/cHud.h"
#include "screens/cScreenTown.h"
#include "screens/BuildingScreenManagement.h"
#include "screens/cScreenTurnSummary.h"
#include <fstream>

std::string monthnames[13];
bool g_AltKeys = true;
bool playershopinventory = false;
CLog g_LogFile;
cConfig cfg = cConfig::load();
cRng g_Dice;
std::unique_ptr<IGame> g_Game;
cNameList g_GirlNameList, g_BoysNameList, g_SurnameList;

static long memory_mb() {
    std::ifstream in("/proc/self/status");
    for (std::string line; std::getline(in, line);)
        if (line.rfind("VmRSS:", 0) == 0) return std::stol(line.substr(6)) / 1024;
    return 0;
}

/// Time of opening and of one frame, and the memory, for the town, a long table of girls and a long week summary.
static void measure(CGraphics& gfx, cBuilding& brothel, const std::string& folder) {
    using clock = std::chrono::steady_clock;
    auto ms = [](clock::time_point from) { return std::chrono::duration<double, std::milli>(clock::now() - from).count(); };
    auto run = [&](const char* name) {
        window_manager().PopAll();
        const auto open = clock::now();
        window_manager().push(name);
        window_manager().UpdateCurrent();
        gfx.Begin(); window_manager().Draw(); gfx.End();
        const double opened = ms(open);
        for (int i = 0; i < 10; ++i) { window_manager().UpdateCurrent(); gfx.Begin(); window_manager().Draw(); gfx.End(); }
        const auto start = clock::now();
        for (int i = 0; i < 60; ++i) { window_manager().UpdateCurrent(); gfx.Begin(); window_manager().Draw(); SDL_RenderPresent(gfx.GetRenderer()); }
        std::cout << name << ": opens in " << opened << " ms, " << ms(start) / 60 << " ms a frame, " << memory_mb() << " MB\n";
        int w = 0, h = 0;
        SDL_GetRendererOutputSize(gfx.GetRenderer(), &w, &h);
        gfx.Begin(); window_manager().Draw();
        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(gfx.GetRenderer(), nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
        SDL_SaveBMP(shot, (folder + "/measure_" + std::string(name, 4) + ".bmp").c_str());
        SDL_FreeSurface(shot);
    };
    std::cout << "start " << memory_mb() << " MB\n";
    run("Town");
    for (int i = 0; i < 300; ++i) {
        auto girl = g_Game->CreateRandomGirl(SpawnReason::MEETING);
        for (int k = 0; k < 3; ++k) girl->AddMessage("She served 6 customers this week and earned well.", EImageBaseType::PROFILE, EVENT_DAYSHIFT);
        brothel.m_NumRooms = 400;
        brothel.add_girl(girl);
    }
    run("Girl Management Brothel");
    run("Turn Summary");
}

int main(int argc, char** argv) {
    if (argc < 5) return 2;
    const std::string mode = argv[1], folder = argv[4];
    const int w = std::stoi(argv[2]), h = std::stoi(argv[3]);
    g_Dice.seed(41);
    LoadNames();
    test_game::sHeadlessGame game;
    CGraphics gfx;
    if (!gfx.InitGraphics("demo", w, h, false)) return 1;
    auto theme = std::make_unique<cTheme>();
    theme->load("Default");
    gfx.SetTheme(*theme);
    InitInterface(&gfx, std::move(theme));
    window_manager().SetHud(std::make_shared<cHud>());
    auto town = std::make_shared<cScreenTown>();
    town->set_name("Town");
    town->SetHasHud(true);
    window_manager().SetActiveBuilding(game.brothel);
    window_manager().add_window(town);
    window_manager().push("Town");
    window_manager().UpdateCurrent();

    if (mode == "measure") {
        auto girls = std::make_shared<cScreenGirlManagement>();
        girls->set_name("Girl Management Brothel");
        girls->SetHasHud(true);
        window_manager().add_window(girls);
        auto week = std::make_shared<cScreenTurnSummary>();
        week->SetHasHud(true);
        window_manager().add_window(week);
        measure(gfx, *game.brothel, folder);
        std::cout.flush();
        std::_Exit(0);
    }

    SDL_RendererInfo info;
    SDL_GetRendererInfo(gfx.GetRenderer(), &info);
    auto ui = mode == "old" ? make_old_ui() : mode == "kit" ? make_kit_ui()
            : make_rml_ui(SDL_RenderGetWindow(gfx.GetRenderer()), gfx.GetRenderer(), w, h);
    ui->picture = "Resources/Themes/Default/Backdrops/Brothel0.jpg";
    ui->place = "WALKING AROUND TOWN";
    ui->who = "The Blue Fox";
    ui->about = "a rival club";

    double ms = 0;
    int frames = 0;
    auto frame = [&] {
        SDL_PumpEvents();
        gfx.Begin();
        window_manager().Draw();
        SDL_RenderFlush(gfx.GetRenderer());
        const auto start = std::chrono::steady_clock::now();
        ui->Draw();
        SDL_RenderFlush(gfx.GetRenderer());
        ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        ++frames;
        window_manager().UpdateCurrent();
    };
    auto settle = [&] { for (int i = 0; i < 20; ++i) { frame(); SDL_RenderPresent(gfx.GetRenderer()); SDL_Delay(15); } };
    auto save = [&](const std::string& name) {
        settle();
        frame();
        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(gfx.GetRenderer(), nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch);
        SDL_SaveBMP(shot, (folder + "/" + mode + "_" + name + "_" + std::to_string(w) + ".bmp").c_str());
        SDL_FreeSurface(shot);
        SDL_RenderPresent(gfx.GetRenderer());
    };

    auto* previous = scripting::set_script_ui(ui.get());
    {
        if (mode == "old") save("town");
        const int gold = g_Game->gold().ival();
        scripting::cLuaScript script;
        script.LoadSource("Resources/Scripts/API.lua");
        script.LoadSource("Resources/Scripts/MeetTownDefault.lua");
        script.LoadSource("src/uidemo/no_pictures.lua");
        auto girl = g_Game->CreateRandomGirl(SpawnReason::MEETING);

        script.RunAsync("BouncerShakedown", {scripting::sLuaParameter(*girl)});
        save("message");
        ui->Key(SDLK_RETURN);
        settle();
        ui->Key(SDLK_RETURN);
        settle();
        ui->Key(SDLK_DOWN);
        if (mode == "old") ui->Key(SDLK_DOWN);      // the old list begins with nothing marked
        save("event");
        ui->Key(SDLK_RETURN);                       // the second answer costs 300 gold once the next text is closed
        settle();
        save("after");
        ui->Key(SDLK_RETURN);
        settle();
        std::cout << mode << " " << w << "x" << h << " renderer " << info.name << ": the script took "
                  << gold - g_Game->gold().ival() << " gold (expected 300)\n";

        sConfirm c{"Sell Mela Ross?", "sell", "MR", "Mela Ross", "Slave \xC2\xB7 Level 4 \xC2\xB7 Masseuse (A)",
                   {{"gold", "You get 1 450 gold", sConfirm::sLine::GOOD},
                    {"exit", "She leaves for good with her items", sConfirm::sLine::BAD},
                    {"warning", "This can't be undone", sConfirm::sLine::WARN}},
                   "Keep her", "Sell for 1 450"};
        window_manager().PopAll();
        window_manager().push("Town");
        int answer = -1;
        ui->ShowConfirm(c, [&](bool yes) { answer = yes; });
        if (mode == "old") ui->Key(SDLK_DOWN);
        save("confirm");
        // the red button with the mouse: look for it from the right edge of the window
        if (mode != "old") {
            const float s = window_manager().GetTheme().ui_scale();
            for (int y = h / 2; y < h && answer < 0; y += 10) ui->Click(w / 2 + (int)(150 * s), y);
        } else ui->Key(SDLK_RETURN);
        std::cout << "  confirm answered with " << answer << (mode == "old" ? " (keep)" : " (1 = sell, by mouse)") << "; "
                  << ms / frames << " ms a frame for the window\n";
    }
    std::cout.flush();
    scripting::set_script_ui(previous);
    std::_Exit(0);      // the half-read script is dropped with the process
}
