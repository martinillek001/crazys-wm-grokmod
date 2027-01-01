cmake_minimum_required(VERSION 3.12)
# the version of Velvet Crown. Saves do not depend on it: they carry their own format number (src/game/SaveFormat.h)
project(WM VERSION 1.5.0)
set(PROJECT_VERSION_TYPE alpha)
# what the player sees, e.g. "1.5 alpha"; a patch release shows its third number too
if(PROJECT_VERSION_PATCH GREATER 0)
    set(GAME_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH} ${PROJECT_VERSION_TYPE}")
else()
    set(GAME_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR} ${PROJECT_VERSION_TYPE}")
endif()

# this needs to happen before the find_package calls, because they register the dlls
# for install under windows
if(UNIX)
else()
    # on windows, don't put the dlls/exes into their own directory
    set(CMAKE_INSTALL_BINDIR .)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
    # and find the required mingw dlls in its bin dir; add them to installation
    if( MINGW )
        message( STATUS "    Searching for MinGW DLLs." )
        get_filename_component( Mingw_Path ${CMAKE_CXX_COMPILER} PATH )
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS
                ${Mingw_Path}/libgcc_s_seh-1.dll
                ${Mingw_Path}/libstdc++-6.dll
                ${Mingw_Path}/libwinpthread-1.dll)
        message( STATUS "    Found ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}" )
    endif( MINGW )
    include( InstallRequiredSystemLibraries )
endif()

set(CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
find_package(Boost REQUIRED)
find_package(SDL3 REQUIRED)
find_package(SDL3_image REQUIRED)
find_package(SDL3_ttf REQUIRED)
find_package(FFMPEG REQUIRED)

include(Doxygen)
include(CodeGen)

set(RESOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Resources)

add_subdirectory(deps/tinyxml EXCLUDE_FROM_ALL)
add_subdirectory(deps/doctest EXCLUDE_FROM_ALL)
add_subdirectory(deps/lua EXCLUDE_FROM_ALL)
add_subdirectory(deps/RmlUi EXCLUDE_FROM_ALL)
add_subdirectory(Docs&Tools)

set(CMAKE_CXX_STANDARD 17)
add_subdirectory(src/engine EXCLUDE_FROM_ALL)
add_subdirectory(src/game)

install(DIRECTORY
        Resources/Fonts
        Resources/Themes
        Resources/Data
        Resources/Interface
        Resources/Items
        Resources/Scripts
        Resources/Images
        Resources/Presets
        DESTINATION Resources)

# make sure there is a Saves directory
install(DIRECTORY DESTINATION Saves)

install(FILES Resources/Characters/randoms.rgirlsx Resources/Characters/arena.girlsx Resources/Characters/digimon.girlsx
              "Resources/Characters/China Dress.rgirlsx" DESTINATION Resources/Characters)
install(DIRECTORY "Resources/Characters/Arena Stars" DESTINATION Resources/Characters)
if(NOT ${PROJECT_VERSION_TYPE} STREQUAL "alpha")
    install(DIRECTORY Resources/DefaultImages DESTINATION Resources)
endif()
install(FILES README.md CHANGES.md ASSET-LICENSES.md "Special Thanks.txt" gpl.txt config.xml DESTINATION .)
# the licenses of libraries that are in the executable have to come with it
install(FILES deps/RmlUi/LICENSE.txt DESTINATION Licenses RENAME RmlUi.txt)
install(FILES deps/RmlUi/Include/RmlUi/Core/Containers/LICENSE.txt DESTINATION Licenses RENAME RmlUi-containers.txt)
if(NOT UNIX)
    install(FILES deps/freetype/FTL.TXT DESTINATION Licenses RENAME FreeType.txt)
endif()
install(TARGETS WhoreMaster lua tinyxml2)

if(UNIX)
    install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/Docs&Tools/dist/Tagger" DESTINATION "bin" RENAME wm-tagger)
else()
    install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/Docs&Tools/dist/Tagger.exe" DESTINATION "Docs&Tools")
endif()
set(CPACK_GENERATOR "ZIP")
include(CPack)
