# The dialog windows and the new screens

The windows in this folder are laid out and drawn by [RmlUi](https://mikke89.github.io/RmlUiDoc/): `.rml` files say
what is in a window (they are like HTML), and `kit.rcss` how it looks (like CSS). The code behind them is in
`src/engine/widgets/cDialog.cpp`, and behind a screen in its class, such as `src/game/screens/cScreenDungeon.cpp`; the names in
`{{...}}` and in the `data-` attributes are bound there.

| File | Windows |
|---|---|
| `talk.rml` | Messages, the stories of the scripts, and choices. At the right, so that the screen behind stays visible, or at the left if the screen has a picture at the right |
| `input.rml` | Amounts, names and confirmations, in the middle of the screen |
| `building.rml` | Your buildings: how each is doing, who works there and what it lacks |
| `building_setup.rml` | The settings of a building. Each kind has cards of its own, which `cScreenBuildingSetup` puts together |
| `buildings.rcss` | The list of your buildings at the left of both |
| `dungeon.rml` | The dungeon |
| `gangs.rml` | The gangs |
| `office.rml` | The office: what needs the player, the buildings, last week or the first steps, and the cards. `cScreenPlayerOffice::build` fills it in |
| `town.rml` | What is over the town map: the card of a building, what the map shows, the colours and the buttons. The map itself is drawn by `cTownMap`; `cScreenTown::show` fills in the page. Where the page has nothing, the mouse goes to the map |
| `girl.rml` | The details of a girl: her sheet, her picture, her work, her living, her traits and the buttons. `cScreenGirlDetails::refresh` fills it in; the list of jobs above it is `cJobPicker`, which it shares with `girls.rml` (`cJobListScreen`) |
| `summary.rml` | The week summary: filters, the events of the week in groups, and the chosen one with its picture. What is shown and chosen is in `cSummaryFeed`; `cScreenTurnSummary` reads the events and shows them. `#full` is the picture on the whole screen |
| `repertoire.rml` | The programme of a theatre: the hall and its patrons, the plays on the stage, in rehearsal and on offer, and below them the cast or the offer. `cScreenRepertoire::refresh` fills it in |
| `league.rml` | The league of the arena and the chariot races: the women of the player, the tables, and the chosen woman with her picture (`transfers::portrait`). `cScreenLeague::refresh` fills it in; the races are in `cScreenLeagueRaces.cpp` |
| `gear.rml` | What the women of the arena need: the kit of the fighters (`cScreenKit`) and the stables of the racers (`cScreenStable`). `cGearScreen` has what both share |
| `rival_girls.rml` | The girls of a rival's house, and how the player takes one: `cScreenRivalGirls` |
| `items.rml` | Your items, the shop and the items of a girl |
| `market.rml` | The slave market |
| `prison.rml` | The town prison |
| `gallery.rml` | The pictures of a girl. The thumbnails are loaded a few per frame, and only those near what can be seen |
| `main_menu.rml`, `game_menu.rml` | The main menu, and the menu during a game |
| `new_game.rml`, `load_game.rml`, `preparing_game.rml` | The screens before a game |
| `settings.rml` | The settings in the main menu and the rules of a game. `cSettingsPage` shows any list of settings; `cScreenSettings` and `cScreenGameConfig` say which |
| `traits.rml` | All traits. The kind of a trait is the `Category` of its file in `Resources/Data/Traits` |
| `transfer.rml` | Moving girls between two buildings |
| `girls.rml` | The girls of a building, for all kinds of buildings |
| `sheet.rcss` | The picture and the sheet of a girl, for the slave market, the prison and the girls of a rival |
| `menu.rcss` | What the screens before a game have in common: one panel in the middle. `backdrop` of a screen names the picture behind it |
| `screen.rcss` | What the screens have in common: panels, tables, bars, tabs, small labels, lists to choose from |
| `kit.rcss` | Colours, buttons, frames and icons of both, with the pictures of `Resources/Themes/Default/Kit` |

Sizes are in `dp`: one `dp` is one pixel of a 1080 pixels high screen. RmlUi's warnings are in `gamelog.txt`, for example
about a typo in a style. The renderer of the game has no shaders, so `box-shadow`, `filter` and gradients do not work;
use a picture instead.

## A new screen

Its class derives from `cRmlScreen`. In `setup()` it binds its data to names (`page().OnBind`), says what the buttons do
(`page().OnAction`) and which keys it has (`on_key`). `page().Refresh()` shows changed data. An element with the id `picture` is the
place for the picture of the girl. `tip`, `tip-title` and `tip-key` make a tooltip, and the class `disabled` makes a button that does
nothing; say in its `tip` why. `RmlScreenParts.h` has the small labels, the bars and other things that the screens share. Tests look at a screen and click on it with `src/game/PageProbe.h`.

Mind these:
* What is repeated with `data-for` should only hold the element that shows it. With other `data-` attributes on the same element,
  RmlUi warns when the list gets shorter.
* Text beside elements in a flex box has to be in an element of its own, otherwise it is not shown.
* A screen of 1366 x 768 has room for 1561 x 877 dp, and one of 1024 x 768 for 1170 x 877 dp: use `@media`.
