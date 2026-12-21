set(BUILDING_SRC
        src/cDungeon.cpp
        src/cBuildingManager.cpp
        src/queries.cpp
        src/cBuilding.cpp
        src/AutoRest.cpp
        src/arena/ArenaJobs.cpp
        src/arena/cArena.cpp
        src/brothel/BrothelJobs.cpp
        src/brothel/BarJobs.cpp
        src/brothel/Escort.cpp
        src/brothel/PatronJob.cpp
        src/brothel/Whore.cpp
        src/brothel/WorkTorturer.cpp
        src/brothel/cBrothel.cpp
        src/casino/cCasino.cpp
        src/clinic/Counseling.cpp
        src/clinic/Therapy.cpp
        src/clinic/cClinic.cpp
        src/clinic/ClinicJobs.cpp
        src/clinic/Surgery.cpp
        src/farm/cFarm.cpp
        src/farm/FarmJobs.cpp
        src/farm/WorkFarmPonyGirl.cpp
        src/house/cHouse.cpp
        src/house/House.cpp
        src/house/Training.cpp
        src/house/WorkPersonalBedWarmer.cpp
        src/school/cSchool.cpp
        src/school/SchoolJobs.cpp
        src/workshop/cWorkshop.cpp
        src/studio/cMovieStudio.cpp
        src/studio/data.cpp
        src/studio/filming.cpp
        src/studio/manager.cpp
        src/studio/StudioCrew.cpp
        src/studio/StudioFilming.cpp
        src/studio/StudioOther.cpp
        src/studio/StudioScenes.cpp
        )

add_library(WmBuildingInterface INTERFACE)
target_include_directories(WmBuildingInterface INTERFACE include)

add_library(WmBuildingObjects OBJECT ${BUILDING_SRC})
target_link_libraries(WmBuildingObjects PRIVATE WMEngineObjects lua::lua WmScriptingInterface WmCharacterInterface WmJobsInterface)
target_link_libraries(WmBuildingObjects PUBLIC WmBuildingInterface)
target_include_directories(WmBuildingObjects PRIVATE include/buildings src)
# TODO Fix includes!
target_include_directories(WmBuildingObjects PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)