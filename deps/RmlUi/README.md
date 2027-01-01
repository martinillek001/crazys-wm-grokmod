# RmlUi 6.3

The library that lays out and draws the dialog windows: <https://github.com/mikke89/RmlUi>, MIT license
([LICENSE.txt](LICENSE.txt); its containers: [LICENSE.txt](Include/RmlUi/Core/Containers/LICENSE.txt)).

These are the unchanged files of the release, without the parts that the game does not use: of `Source` only `Core`, and
of `Include/RmlUi` only `Config`, `Core` and `Core.h`. `CMakeLists.txt` is the game's own. To update, replace the files
with those of the newer release, and change the version in `CMakeLists.txt` and here.

RmlUi reads fonts with FreeType: on Linux the one of the system, on Windows the one in `deps/freetype`.
