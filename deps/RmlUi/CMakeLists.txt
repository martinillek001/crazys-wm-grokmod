# RmlUi's core library, built as a part of the game. The sources are those of the release, see README.md.
if(UNIX)
    find_package(Freetype REQUIRED)
else()
    # on windows, we have a bundled library
    set(FREETYPE_PREFIX ${CMAKE_CURRENT_SOURCE_DIR}/../freetype/x86_64-w64-mingw32)
    add_library(Freetype_ INTERFACE)
    target_include_directories(Freetype_ INTERFACE ${FREETYPE_PREFIX}/include/freetype2)
    target_link_libraries(Freetype_ INTERFACE ${FREETYPE_PREFIX}/lib/libfreetype.a)
    add_library(Freetype::Freetype ALIAS Freetype_)
endif()

file(GLOB RMLUI_SRC ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/*.cpp
                    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Elements/*.cpp
                    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/FontEngineDefault/*.cpp
                    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Layout/*.cpp)
add_library(rmlui STATIC ${RMLUI_SRC})
target_include_directories(rmlui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Include)
target_compile_features(rmlui PUBLIC cxx_std_17)
target_compile_definitions(rmlui PUBLIC RMLUI_STATIC_LIB PRIVATE RMLUI_VERSION="6.3" RMLUI_FONT_ENGINE_FREETYPE)
target_link_libraries(rmlui PRIVATE Freetype::Freetype)
if(NOT CMAKE_VERSION VERSION_LESS 3.16)
    target_precompile_headers(rmlui PRIVATE Source/Core/precompiled.h)
endif()
add_library(RmlUi::Core ALIAS rmlui)
