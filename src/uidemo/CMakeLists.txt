# The demo of the study of the graphics technology; only with -DWM_UI_DEMO=ON -DRMLUI_SOURCE=<RmlUi 6.3, built in build/>
find_package(Freetype REQUIRED)
add_executable(wm-ui-demo ${AllWmObjects} main.cpp old.cpp kit.cpp rml.cpp town_fx.cpp
        ${RMLUI_SOURCE}/Backends/RmlUi_Platform_SDL.cpp ${RMLUI_SOURCE}/Backends/RmlUi_Renderer_SDL.cpp)
target_compile_definitions(wm-ui-demo PRIVATE RMLUI_SDL_VERSION_MAJOR=2 RMLUI_STATIC_LIB)
target_include_directories(wm-ui-demo PRIVATE ${CMAKE_SOURCE_DIR}/src/game ${RMLUI_SOURCE}/Include ${RMLUI_SOURCE}/Backends)
target_link_libraries(wm-ui-demo PRIVATE WmGameObjects SDL2::Image ${RMLUI_SOURCE}/build/librmlui.a Freetype::Freetype GL)
