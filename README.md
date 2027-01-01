# Velvet Crown
A mod of Crazy's Whore Master 7. The game was renamed to Velvet Crown; the build
targets and the source still use the old name.

Automatically exported from code.google.com/p/crazys-wm-mod

<table>
<tr><td>The main site for this project is</td><td>http://www.pinkpetal.org</td></tr>
<tr><td>The main Forum for this project is</td><td>http://www.pinkpetal.org/index.php?board=5.0</td></tr>
<tr><td>Bug reports can be discussed here</td><td>https://www.pinkpetal.org/index.php?topic=4067.0</td></tr>
<tr><td>General discussion of the game is here</td><td>http://www.pinkpetal.org/index.php?topic=953.0</td></tr>
<tr><td>Discord</td><td>https://discord.gg/2XsPBPW</td></tr>
</table>

# Outline
This repository contains the following subdirectories:
* src - Source code for the game
* deps - Dependencies that are included in this repository. These are lua, tinyxml and RmlUi,
and precompiled versions of SDL and FreeType for windows
* cmake - CMake helper scripts to find dependency libraries
* Resources - Images, data files, etc
* Docs&Tools - Other useful stuff, such as an editor for scripts, 
interface xml generator, old change logs
* Saves - Empty folder; this is where WM will put save files


# Building
## Linux
WM comes with a CMake build file that should make building relatively easy on linux.
The game needs SDL3, SDL3_image and SDL3_ttf, boost, FFmpeg, libwebp and FreeType. On Debian and Ubuntu, `deps.sh`
installs all of them:
```sh
sudo ./deps.sh
```
Some distributions (Ubuntu 24.04, for example) have no packages of SDL3 yet. There, the script downloads the sources of
the three SDL libraries, builds them (this takes a few minutes) and installs them to `/usr/local`. With
`sudo PREFIX=/some/folder ./deps.sh`, they go to another folder; then call CMake with `-DCMAKE_PREFIX_PATH=/some/folder`.

To generate documentation (see below), you also need
```sh
apt install doxygen graphviz
```

Then configure, build, and run with
```sh
mkdir build ; cd build
cmake ..
cmake --build .
cd .. ; ./build/VelvetCrown
```

By doing an out-of-source build like this, you can easily wipe your
build by deleting the build directory. If you just want to keep your
configuration and just rebuild, delete all build output with the
command
```sh
make clean
```

To run the VelvetCrown binary, you need to be at the top of your
working tree (where this file can be found), otherwise a number of
hardcoded paths will be wrong.

Note that the code uses C++14 features, and as such requires a relatively 
recent version of GCC (>=7). If you get compile errors using a newer compiler,
please submit a bug report or pull request.

## Windows
Building with CMake is also possible on windows, but getting the dependencies set
up may be a bit more work.

### MingW
You need to install MingW and CMake and ensure that the executables are in your `PATH`.
The SDL dependencies are already bundled in the repository (64-bit only: SDL 3.4.22,
SDL_image 3.4.10, SDL_ttf 3.2.2 and FreeType 2.13.3, see `deps/`), and should be automatically
selected by CMake, but [boost](https://www.boost.org) needs to be downloaded manually.
The easiest way is to simply place the boost headers in your compilers `include` directory,
you do not need to build boost yourself, WM only uses the header files.

You can then open the CMake GUI and select as source directory, 
create a new directory as the build directory, and let cmake configure
and generate the build files. When asked for the build system type,
select `CodeBlocks - MinGW Makefiles`. You can then either open the
Code::Blocks project that has been generated in the build directory,
and use this IDE to perform the build process, or you open a command line,
navigate to that folder, and call `cmake --build .` To speed up the process,
you can add `-- -j{N}`, where `{N}` is the number of cores you want to use.

Note that MingW g++ appears to generate faulty code when using maximum `-O3`
optimization. When building in release mode, be sure to set `CMAKE_CXX_FLAGS_RELEASE`
to `-O2` to be safe. 

#### Animated WebP files
Animated WebP files cannot be decoded by FFmpeg, so the game uses libwebp's animation decoder, which lives in
**libwebpdemux** (together with libwebp). On Linux, the package `libwebp-dev` (see above) is enough, and CMake finds it
by itself.

The libraries that are bundled for Windows in `deps/SDL3_image` contain the libwebp DLLs that SDL3_image loads at
runtime (`libwebp-7.dll`, `libwebpdemux-2.dll` and `libwebpmux-3.dll`; it needs all three, also for static images), but there are neither headers nor import libraries for them, and
the FFmpeg in `deps/ffmpeg` has no WebP animation decoder either. Therefore, a Windows build that only uses the bundled
libraries works, but it **cannot load animated WebP files** (they are skipped, and CMake says "Animated WebP support:
not available"). Static WebP images are not affected.

To get animated WebP on Windows, provide libwebp and libwebpdemux yourself (for example the MSYS2 package
`mingw-w64-x86_64-libwebp`, which has headers, import libraries and DLLs) and point CMake to them with
`-DWEBP_ROOT=C:/msys64/mingw64` (or `CMAKE_PREFIX_PATH`). Then copy `libwebp-*.dll` and `libwebpdemux-*.dll` of that
installation next to the game. Use *matching* versions of both, and make sure that the `libwebp-7.dll` and
`libwebpdemux-2.dll` next to the game are the ones from that same installation and not the bundled ones, because
`libwebpdemux` loads `libwebp` by name. (This is untested on Windows.)

The CMake option `WM_ANIMATED_WEBP` controls this: `AUTO` (the default) uses the libraries if they are found,
`ON` makes it an error if they are not, and `OFF` does not look for them at all.

### Visual Studio
Currently untested, but in principle CMake should be able to generate Visual Studio
project files that can be used. If you get it working, document your steps here and
submit a PR.

## Doxygen (documentation)

To build the Doxygen docs, you need to have Doxygen and Graphviz
installed. (They are otherwise optional.) Configure as usual, and say

```sh
cmake --build . --target doxygen
```

to build the documentation. To read it, open `docs/html/index.html` in
your favourite browser.
