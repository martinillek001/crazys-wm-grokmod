# The dialog windows

The windows in this folder are laid out and drawn by [RmlUi](https://mikke89.github.io/RmlUiDoc/): `.rml` files say
what is in a window (they are like HTML), and `kit.rcss` how it looks (like CSS). The code behind them is in
`src/engine/widgets/cDialog.cpp`; the names in `{{...}}` and in the `data-` attributes are bound there.

| File | Windows |
|---|---|
| `talk.rml` | Messages, the stories of the scripts, and choices. At the right, so that the screen behind stays visible, or at the left if the screen has a picture at the right |
| `input.rml` | Amounts, names and confirmations, in the middle of the screen |
| `kit.rcss` | Colours, buttons, frames and icons of both, with the pictures of `Resources/Themes/Default/Kit` |

Sizes are in `dp`: one `dp` is one pixel of a 1080 pixels high screen. RmlUi's warnings are in `gamelog.txt`, for example
about a typo in a style. The renderer of the game has no shaders, so `box-shadow`, `filter` and gradients do not work;
use a picture instead.
