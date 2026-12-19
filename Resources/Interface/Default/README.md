# Screens of the new interface

This folder holds the screens of the `Default` theme (`Resources/Interface/Default.xml`). A screen that is not here yet
is loaded from `Resources/Interface/Light-16-9`, so screens can be redesigned one at a time.

A redesigned screen keeps the file name, the window `Name` and the widget names of the old one, so that the game code
finds its widgets. Buttons use `Label`, `Icon` and `Style` instead of `Image` (see
`Docs&Tools/Button Converter/convert_buttons.py`).

## Attributes of the new interface

| Attribute | Widgets | Meaning |
|---|---|---|
| `Label`, `Icon`, `Style`, `IconPosition="right"` | Button | text, icon name and style (`primary`, `secondary`, `danger`, `ghost`) of a kit button |
| `Tooltip`, `TooltipText` | all | title and longer text of the tooltip |
| `Shortcut` | all | key name shown in the tooltip, for keys that the screen's code handles itself |
| `HotKey` | Button | key that presses the button, as an SDL key name such as `N` or `Escape`; the tooltip shows it |

A button without `HotKey` that leads back (`PushWindow="<back>"` or the name `BackButton`) gets the Escape key, so
Escape goes back one screen everywhere. A button with a key but without a tooltip uses its label as the tooltip title.
