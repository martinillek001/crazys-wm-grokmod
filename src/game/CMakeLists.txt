add_subdirectory(character)
add_subdirectory(scripting)
add_subdirectory(buildings)
add_subdirectory(jobs)


set(SCREENS_SRC
        screens/cScreenBuilding.cpp
        screens/cScreenBuildingSetup.cpp
        screens/cRmlScreen.cpp
        screens/cScreenDungeon.cpp
        screens/cScreenGirls.cpp
        screens/cScreenGallery.cpp
        screens/cScreenGangs.cpp
        screens/cHud.cpp
        screens/cJobListScreen.cpp
        screens/cJobPicker.cpp
        screens/cTownMap.cpp
        screens/cTownLife.cpp
        screens/cSummaryFeed.cpp
        screens/cKitPainter.cpp
        screens/cGirlSheet.cpp
        screens/cMissionPicker.cpp
        screens/cItemCard.cpp
        screens/cScreenGirlDetails.cpp
        screens/cScreenItemManagement.cpp
        screens/cScreenLoadGame.cpp
        screens/cScreenLoadGame.h
        screens/cScreenMainMenu.cpp
        screens/cScreenRepertoire.cpp
        screens/cScreenLeague.cpp
        screens/cScreenLeagueRaces.cpp
        screens/cGearScreen.cpp
        screens/cScreenKit.cpp
        screens/cScreenStable.cpp
        screens/cScreenNewGame.cpp
        screens/cScreenPreparingGame.cpp
        screens/cScreenPrison.cpp
        screens/cScreenRivalGirls.cpp
        screens/cScreenSettings.cpp
        screens/cSettingsPage.cpp
        screens/cScreenSlaveMarket.cpp
        screens/cScreenTown.cpp
        screens/cScreenTransfer.cpp
        screens/cScreenTurnSummary.cpp
        screens/cGameWindow.cpp
        screens/cScreenGameConfig.cpp
        screens/cScreenInfoTraits.cpp
        screens/cScreenGameMenu.cpp
        screens/cScreenPlayerOffice.cpp)

set(SRC cEvents.cpp
        cGangs.cpp
        cGangManager.cpp
        cGirlGangFight.cpp
        cGirls.cpp
        cGirlTorture.cpp
        cGold.cpp
        cInventory.cpp
        cItemTransfer.cpp
        SlaveMarketPurchase.cpp
        SaveFormat.cpp
        Prison.cpp
        Law.cpp
        Factions.cpp
        Patrons.cpp
        TownEvents.cpp
        Applicants.cpp League.cpp Races.cpp Stable.cpp Transfers.cpp
        Gladiators.cpp ArenaKit.cpp ArenaBusiness.cpp ArenaBets.cpp ArenaPatients.cpp Scholarship.cpp HeroPlay.cpp
        WinnersEvening.cpp Bodyguard.cpp Trophies.cpp ShowFight.cpp FreedomFight.cpp Admirers.cpp HouseBets.cpp Parade.cpp TournamentWeek.cpp ArenaEvents.cpp ArenaWatch.cpp
        Meeting.cpp
        Districts.cpp
        RivalDiplomacy.cpp
        HouseSize.cpp
        Family.cpp
        Household.cpp
        Residence.cpp
        Audience.cpp
        Treatments.cpp
        Moneylender.cpp
        Produce.cpp
        TownDemand.cpp
        Kitchen.cpp
        Outfits.cpp
        Feasts.cpp
        Recruiting.cpp
        Stamina.cpp
        BuildingLinks.cpp
        Establishment.cpp
        Theatre.cpp
        TheatrePatrons.cpp
        TheatreIncidents.cpp
        TownLots.cpp
        Takeover.cpp
        RivalGirls.cpp
        Poaching.cpp
        RivalPoaching.cpp
        Fear.cpp
        Heist.cpp
        Church.cpp
        Rule.cpp
        CustomerDebts.cpp
        DungeonActions.cpp
        cNameList.cpp
        cObjectiveManager.cpp
        Constants.cpp
        cRandomGirl.cpp
        cRival.cpp
        cShop.cpp
        cTariff.cpp
        IGame.cpp
        gang_missions.cpp
        InterfaceGlobals.cpp
        InterfaceProcesses.cpp
        Inventory.cpp
        sStorage.cpp
        XmlMisc.cpp
        cGameSettings.cpp
        combat/combat.cpp
        combat/action.cpp
        combat/combatant.cpp
        combat/gear_choice.cpp
        cGame.cpp
        SavesList.cpp
        images/cImageLookup.cpp
        images/ids.cpp
        images/cImageList.cpp
        images/sImageSpec.cpp
        )

set(LUA_DOC_FILE ${RESOURCE_DIR}/Scripts/_traits.lua)

make_generated_file(
        TARGET "generate_traits_ids"
        SCRIPT "traits.py"
        SOURCE "Data/Traits"
        SOURCE_FILE_TYPE "xml"
        ARGS "${LUA_DOC_FILE}"
        OUTPUT "character/include/traits/ids.h"
        BYPRODUCTS "${LUA_DOC_FILE}")

make_generated_file(
        TARGET "generate_event_ids"
        SCRIPT "events.py"
        SOURCE "Scripts"
        SOURCE_FILE_TYPE "lua"
        OUTPUT "events.h")

make_generated_file(
        TARGET "generate_screens_ids"
        SCRIPT "screens.py"
        SOURCE "Interface/Screens-16-9"
        SOURCE_FILE_TYPE "xml"
        OUTPUT "screens/ScreenBase.cpp")

add_library(WmGameObjects OBJECT ${SCREENS_SRC} screens/ScreenBase.cpp ${SRC})
target_link_libraries(WmGameObjects PUBLIC WMEngineObjects pthread doctest::doctest RmlUi::Core WmScriptingObjects WmCharacterObjects WmBuildingObjects WmJobsObjects)
add_dependencies(WmGameObjects generate_event_ids)
target_include_directories(WmGameObjects PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

if (UNIX)
    target_compile_definitions(WmGameObjects PUBLIC LINUX=1)
endif(UNIX)

set(AllWmObjects
        $<TARGET_OBJECTS:WmGameObjects>
        $<TARGET_OBJECTS:WmScriptingObjects>
        $<TARGET_OBJECTS:WmCharacterObjects>
        $<TARGET_OBJECTS:WmBuildingObjects>
        $<TARGET_OBJECTS:WMEngineObjects>
        $<TARGET_OBJECTS:WmJobsObjects>
        )

add_executable(WhoreMaster ${AllWmObjects} main.cpp)
target_link_libraries(WhoreMaster PUBLIC WmGameObjects)

add_executable(WhoreMasterFuzz EXCLUDE_FROM_ALL ${AllWmObjects} fuzzmain.cpp )
target_link_libraries(WhoreMasterFuzz PUBLIC WmGameObjects)

add_executable(WhoreMasterTest EXCLUDE_FROM_ALL ${AllWmObjects} unittest.cpp ../engine/text/conditions_tests.cpp
        cGirlsTests.cpp
        scripting/src/scripting_tests.cpp
        cGameTests.cpp
        cTaxesTests.cpp
        cRivalTests.cpp
        cItemTransferTests.cpp
        OldItemsTests.cpp
        SlaveMarketPurchaseTests.cpp
        GangDungeonActionsTests.cpp
        ConfigTests.cpp
        WebpTests.cpp
        VideoTimingTests.cpp
        PregnancyChanceTests.cpp
        DaughterTests.cpp
        MeetTownScriptTests.cpp
        AnimationTimingTests.cpp
        AntiPregTests.cpp
        AutoRestTests.cpp
        SavesListTests.cpp
        SaveFormatTests.cpp
        StageR2Tests.cpp
        Stage3aTests.cpp
        Stage3bTests.cpp
        Stage3bDungeonTests.cpp
        Stage3bPatronTests.cpp
        Stage3bTownEventTests.cpp
        Stage3cDistrictTests.cpp
        Stage3cDiplomacyTests.cpp
        Stage5aTests.cpp
        Stage5bTests.cpp
        Stage5cTests.cpp
        Stage5dTests.cpp
        RivalGirlsWorkTests.cpp
        RivalPurchaseTests.cpp
        RivalKidnapTests.cpp
        RivalCourtTests.cpp
        RivalHouseTests.cpp
        Stage6bTests.cpp
        Stage6cTests.cpp
        ReviewFixesTests.cpp
        DecidedRulesTests.cpp
        HeistTests.cpp
        HouseSizeTests.cpp
        TreatmentsTests.cpp
        Stage1FixesTests.cpp
        Stage2aTests.cpp
        Stage2bTests.cpp
        Stage2cTests.cpp
        JobRunTests.cpp
        JobBalanceTests.cpp
        GirlLoaderTests.cpp
        GirlFileFixesTests.cpp
        GirlEditorTests.cpp
        RemainingFixesTests.cpp
        DialogTests.cpp
        TooltipTests.cpp
        ToastTests.cpp
        FramePacerTests.cpp
        FocusTests.cpp
        ButtonTests.cpp
        ThemeTests.cpp
        NavigationKeyTests.cpp
        HudTests.cpp
        JobPickerTests.cpp
        TownMapTests.cpp
        WeekSummaryTests.cpp
        OfficeTests.cpp
        PrisonScreenTests.cpp
        BuildingScreenTests.cpp
        BuildingSetupTests.cpp
        SettingsScreenTests.cpp
        GameMenuTests.cpp
        TraitsScreenTests.cpp
        SlaveMarketScreenTests.cpp
        DungeonScreenTests.cpp
        GirlsScreenTests.cpp
        ListBoxTests.cpp
        GirlDetailsTests.cpp
        TableColumnsTests.cpp
        ClinicCentreTests.cpp
        GangsScreenTests.cpp
        ItemsScreenTests.cpp
        TransferScreenTests.cpp
        MainMenuTests.cpp
        GalleryTests.cpp
        TheatreTests.cpp
        AnalysisFixesTests.cpp BugPackageTests.cpp ProduceTests.cpp ApplicantsTests.cpp GladiatorTests.cpp LeagueTests.cpp RacesTests.cpp RaceBetsTests.cpp RaceStarsTests.cpp StableTests.cpp ArenaKitTests.cpp ArenaBusinessTests.cpp TransfersTests.cpp ArenaLinksTests.cpp ArenaLessonsTests.cpp ArenaHouseTests.cpp ArenaFarmTests.cpp ArenaAdmirersTests.cpp ArenaTownTests.cpp TournamentWeekTests.cpp ArenaEventsTests.cpp ArenaWatchTests.cpp MeetingTests.cpp AdvertisingTests.cpp PrisonTests.cpp
        BalanceTests.cpp
        LinksTests.cpp
        RebuildTests.cpp
        FamilyTests.cpp
        ResidenceTests.cpp
        HouseholdTests.cpp
        AudienceTests.cpp
        CombatBalanceTests.cpp
        )
target_link_libraries(WhoreMasterTest PUBLIC WmGameObjects PRIVATE SDL3_image::SDL3_image)
# the engine's widgets, for the tests of how lists look (ListBoxTests)
target_include_directories(WhoreMasterTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/scripting/src
                           ${CMAKE_CURRENT_SOURCE_DIR}/../engine)

set_target_properties(WhoreMaster WhoreMasterFuzz WhoreMasterTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../..")
# the game is called Velvet Crown; the targets keep their old names
set_target_properties(WhoreMaster PROPERTIES OUTPUT_NAME "VelvetCrown")
if(WIN32)
    # the crown icon of VelvetCrown.exe, and its manifest, which makes the names of files UTF-8
    enable_language(RC)
    target_sources(WhoreMaster PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/res/velvet_crown.rc)
    target_sources(WhoreMasterTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/res/velvet_crown.rc)
    set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/res/velvet_crown.rc APPEND PROPERTY OBJECT_DEPENDS
                 ${CMAKE_CURRENT_SOURCE_DIR}/res/velvet_crown.manifest)
endif()
