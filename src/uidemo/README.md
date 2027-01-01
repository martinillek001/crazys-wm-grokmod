# Demo windows of the study of the graphics technology

The same two windows, an event with answers and a confirmation that cannot be undone, drawn four ways over the real town screen.
Nothing here is part of the game: the code is built only with `-DWM_UI_DEMO=ON` and is not meant to be merged.

| Way | Files |
| --- | --- |
| today's windows | `old.cpp` |
| today's technology with the finished UI kit | `kit.cpp` |
| RmlUi 6.3 on SDL2 | `rml.cpp`, `rml/` |
| Godot 4.8, not connected to the game | `godot/` (needs `kit/`, `icons/`, `fonts/` copied from `Resources` and `town_*.png`) |

The first three run the unchanged script `BouncerShakedown` from `Resources/Scripts/MeetTownDefault.lua`.

    # RmlUi 6.3 must first be built as a static library in <RmlUi>/build
    cmake -S . -B build -DWM_UI_DEMO=ON -DRMLUI_SOURCE=<RmlUi>
    cmake --build build --target wm-ui-demo
    build/uidemo/wm-ui-demo old|kit|rml|measure 1920 1080 <folder for the pictures>

`measure` prints the time of a frame and the memory for the town, a table of 300 girls and a summary of 300 entries.
`no_pictures.lua` leaves out the pictures of the script, because without the meeting screen they crash in
`cGameWindow::UpdateImage(sImagePreset)`.

## The living town

`town_fx.cpp` draws effects over the real town map with an OpenGL shader: water, shadows of clouds, dusk, night with lit
windows, smoke, rain and snow. It needs the "opengl" renderer of SDL and uses the hook `cTownMap::after_world`.

    build/uidemo/wm-ui-demo town 1920 1080 <folder>     # pictures of each weather
    build/uidemo/wm-ui-demo film 1920 1080 <folder>     # a video of 30 seconds, needs ffmpeg

`godot3d/` is the same town in real 3D in Godot, from the models of `Docs&Tools/TownMap/blender`. `export.py <building>`
writes one model as .glb (needs bpy); the colours are plain, because the procedural materials of Blender cannot be exported.
