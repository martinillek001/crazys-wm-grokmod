if(UNIX)
    # here, we expect SDL3 to be provided by the package manager, or to be installed from source (see deps.sh).
    # we need to temporarily clear the CMAKE_MODULE_PATH to get access to the config file of SDL3 instead of
    # recursing into this script
    set(SAVE_MP ${CMAKE_MODULE_PATH})
    unset(CMAKE_MODULE_PATH)
    find_package(SDL3 REQUIRED CONFIG)
    set(CMAKE_MODULE_PATH ${SAVE_MP})
else()
    # on windows, we have a bundled library
    set(LOCAL_PREFIX ${PROJECT_SOURCE_DIR}/deps/SDL3/x86_64-w64-mingw32)
    add_library(SDL3_ INTERFACE)
    target_include_directories(SDL3_ INTERFACE ${LOCAL_PREFIX}/include)
    target_link_libraries(SDL3_ INTERFACE ${LOCAL_PREFIX}/lib/libSDL3.dll.a -mwindows)
    add_library(SDL3::SDL3 ALIAS SDL3_)
    install(DIRECTORY ${LOCAL_PREFIX}/bin/ DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
