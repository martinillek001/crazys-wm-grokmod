# Screens of the new interface

This folder holds the screens of the `Default` theme (`Resources/Interface/Default.xml`). A screen that is not here yet
is loaded from `Resources/Interface/Light-16-9`, so screens can be redesigned one at a time.

A redesigned screen keeps the file name, the window `Name` and the widget names of the old one, so that the game code
finds its widgets. Buttons use `Label`, `Icon` and `Style` instead of `Image` (see
`Docs&Tools/Button Converter/convert_buttons.py`).
