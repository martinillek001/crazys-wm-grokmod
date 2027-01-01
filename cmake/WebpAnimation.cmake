# Support for animated WebP files.
#
# FFmpeg cannot decode animated WebP files, so the engine uses libwebp's animation decoder (libwebpdemux, together with
# libwebp) when it is available. Without it, the game still builds and runs, but animated WebP files are not loaded.
#
# Cache variables:
#   WM_ANIMATED_WEBP   AUTO (default): use libwebpdemux if it is found, ON: it is required (configuring fails if it is
#                      not found), OFF: do not look for it
#   WEBP_ROOT          Optional prefix (with include/ and lib/) in which to look for libwebp and libwebpdemux, e.g. an
#                      MSYS2 mingw prefix such as C:/msys64/mingw64. CMAKE_PREFIX_PATH works as well.
#
# The libraries that are bundled in deps/ for Windows (deps/SDL3_image) contain the libwebp DLLs that SDL3_image
# loads at runtime (libwebp-7.dll, libwebpdemux-2.dll and libwebpmux-3.dll), but no headers or import libraries of libwebp. So on
# Windows, the animation support is only available if you provide libwebp and libwebpdemux yourself (see README).
#
# wm_setup_webp_animation(<target>) adds the libraries and the definition WM_HAVE_WEBP_DEMUX to the target if found.

set(WM_ANIMATED_WEBP "AUTO" CACHE STRING "Support for animated WebP files (needs libwebpdemux): AUTO, ON or OFF")
set_property(CACHE WM_ANIMATED_WEBP PROPERTY STRINGS AUTO ON OFF)
set(WEBP_ROOT "" CACHE PATH "Prefix in which to look for libwebp and libwebpdemux")

function(wm_setup_webp_animation target)
    string(TOUPPER "${WM_ANIMATED_WEBP}" mode)
    if(NOT mode MATCHES "^(AUTO|ON|OFF)$")
        message(FATAL_ERROR "WM_ANIMATED_WEBP must be AUTO, ON or OFF, not '${WM_ANIMATED_WEBP}'")
    endif()

    if(mode STREQUAL "OFF")
        message(STATUS "Animated WebP support is disabled (WM_ANIMATED_WEBP=OFF)")
        return()
    endif()

    set(hints ${WEBP_ROOT} /usr /usr/local)
    find_library(WEBP_LIBRARY NAMES webp libwebp HINTS ${hints} PATH_SUFFIXES lib lib/x86_64-linux-gnu)
    find_library(WEBPDEMUX_LIBRARY NAMES webpdemux libwebpdemux HINTS ${hints} PATH_SUFFIXES lib lib/x86_64-linux-gnu)
    find_path(WEBP_INCLUDE_DIR webp/demux.h HINTS ${hints} PATH_SUFFIXES include)

    if(WEBP_LIBRARY AND WEBPDEMUX_LIBRARY AND WEBP_INCLUDE_DIR)
        message(STATUS "Animated WebP support: using ${WEBPDEMUX_LIBRARY}")
        target_link_libraries(${target} PUBLIC ${WEBPDEMUX_LIBRARY} ${WEBP_LIBRARY})
        target_include_directories(${target} PRIVATE ${WEBP_INCLUDE_DIR})
        target_compile_definitions(${target} PUBLIC WM_HAVE_WEBP_DEMUX=1)
        return()
    endif()

    set(missing "")
    if(NOT WEBP_LIBRARY)
        list(APPEND missing "libwebp")
    endif()
    if(NOT WEBPDEMUX_LIBRARY)
        list(APPEND missing "libwebpdemux")
    endif()
    if(NOT WEBP_INCLUDE_DIR)
        list(APPEND missing "webp/demux.h")
    endif()
    string(REPLACE ";" ", " missing "${missing}")

    if(mode STREQUAL "ON")
        message(FATAL_ERROR "WM_ANIMATED_WEBP=ON, but ${missing} was not found. Install the libwebp development "
                "package or set WEBP_ROOT to its prefix.")
    endif()
    # (a plain status message: building without it is a supported configuration, e.g. on Windows)
    message(STATUS "Animated WebP support: not available (${missing} not found). Animated WebP files will not be "
            "loaded. Set WEBP_ROOT to a prefix with libwebp and libwebpdemux to enable it, or WM_ANIMATED_WEBP=OFF to "
            "silence this message.")
endfunction()
