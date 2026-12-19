# Screens of the new interface

`Default` (`Resources/Interface/Default.xml`) is the only theme; the old Light and Dark themes and their colour
schemes are gone, and a config that still names one gets `Default` (with a warning in the log). The screens are in
`Resources/Interface/Screens-16-9`; on windows closer to 4:3 than to 16:9 (narrower than 1.55 : 1, e.g. 1024 x 768 or
1280 x 1024) they come from `Resources/Interface/Screens-4-3`, whose layouts are 1024 x 768. A screen file in this
folder would replace both.

The backdrop behind all windows (`Resources/Themes/Default/Backdrops/background.jpg`) is the town at dusk, dark and
blurred. The main menu shows the town's brothel street (`main_menu.jpg`), loading, a new game and its preparation the
same picture blurred (`menu_soft.jpg`); the 4:3 layouts use square crops (`*_square.jpg`). They are cut from the
renders in the redesign's `menu` folder, made from the same models as the town map.

A redesigned screen keeps the file name, the window `Name` and the widget names of the old one, so that the game code
finds its widgets. Buttons use `Label`, `Icon` and `Style`. The old button pictures (`Image`, `On`, `Off`,
`Disabled`) are no longer read and their files are gone; a button that only names a picture logs a warning. Old screen
files can be converted with `Docs&Tools/Button Converter/convert_buttons.py`. Of the pictures in
`Resources/Themes/Default/Buttons`, only the arrows of the old choice list are left.

## Attributes of the new interface

| Attribute | Widgets | Meaning |
|---|---|---|
| `Label`, `Icon`, `Style`, `IconPosition="right"` | Button | text, icon name and style (`primary`, `secondary`, `danger`, `ghost`) of a kit button |
| `Tooltip`, `TooltipText` | all | title and longer text of the tooltip |
| `Shortcut` | all | key name shown in the tooltip, for keys that the screen's code handles itself |
| `HotKey` | Button | key that presses the button, as an SDL key name such as `N` or `Escape`; the tooltip shows it |
| `Hidden="true"` | Button | the button is not shown, but its key still works (e.g. a screen's own Next Week, which the HUD bar has) |
| `Color` | Text | a colour of the colour scheme by name, e.g. `TextMutedColor` for text that explains or adds detail; a scheme without that colour uses its `TextColor` |
| `Picker="true"` | Column of a ListBox | the cells look like a drop-down (a chevron, a box under the mouse, an outline on the active cell of the selected rows) and a click on one tells the screen's code, which opens its own list (e.g. the job list of the girls table) |

A button without `HotKey` that leads back (`PushWindow="<back>"` or the name `BackButton`) gets the Escape key, so
Escape goes back one screen everywhere. A button with a key but without a tooltip uses its label as the tooltip title.

## The HUD bar

Game screens (all screens that the game opens from the office) are drawn below the HUD bar at the top: the layout of
a screen is scaled into the rest of the screen, so the XML keeps its 1920 x 1080 coordinates. The bar has the
navigation, the active building, gold, the week, the bell and Next Week (N). Dialogs, the main menu and the new game
screens have no bar.

The bell keeps the last 50 toasts (the short messages in the bottom right corner), each with the week it came in. Its
badge counts the ones that came since the log was last opened. Opening the log takes the toasts off the corner.

## Jobs in the girls table

The girl screens of all buildings change jobs in the table: the Day Job and Night Job columns are picker columns, and
each job shows the girl's rating (S to E) on a coloured square. A click on a job opens the job list below the cell for
that girl, or for all selected girls if she is one of them. The list shows her best jobs first, then the jobs of each
group with how many girls already do them, locks the jobs the game would refuse (the reason shows on the right), and
filters as you type. Enter or a click gives the job, Shift gives it for the day and the night.

The keys of the old job lists still work: Z and C pick the day or the night job, E and Q give the previous or next job,
W and S the first job of the previous or next group, and Enter opens the list for the active job.

## The town map

The town screen draws the town itself (`cTownMap`), below its buttons: the background, the buildings in front of each
other, and over each building a name plate. Yours have a gold plate and a gold aura, the ones for sale a blue plate with
the price or, if you cannot buy them yet, what is missing. The places of the town (bank, shop and so on) have a grey
plate. Zoomed far out, the plates become round medallions. Badges above a building show what needs attention: a bad
event last week, a loss, filth or no security; at the city gate, that you can walk around town.

A click on a building opens its card with its numbers and buttons: Manage (Enter), Girls (2), Setup (3) and Set active
(4) for yours, Buy for one for sale (it buys at once; a brothel asks for its name), and the place's screen for the
others. A double click does the first button directly, except buying. Drag or the arrow keys and WASD move the map
(Shift is faster), the wheel and + or - zoom, Home shows the active building, and Escape closes the card before it
leaves the screen. Tab and Shift+Tab go through your buildings: the first Tab opens the card of the active building and
each next one the card of your next building, the house last.

The bar at the top left chooses what is shown under the names of your buildings: only the names, the profit of last
week (red for a loss), the filth (orange from 50), the security (orange when a brothel with girls has almost none) or
the girls and rooms with a bar of how full it is. V goes to the next choice and Shift+V back to the names. The line
under the bar says what the numbers are. The thresholds are the same as the badges' and only decide what is shown.

The pictures and `town_map.xml` (where each building stands) are in `Resources/Themes/Default/TownMap`. They are made
from the redesign renders by `Docs&Tools/TownMap/make_town_map.py`.

## The week summary

The week summary draws its three panels itself (`cSummaryFeed`). In the middle is one feed of the week: first what needs
attention (dangers, then warnings and refusals), then each building with its girls, then the gangs, the dungeon and the
rivals. Each building, girl, gang and prisoner has one line with all their reports of the week. Every event of the game is a
report of its own, with its own picture, as in the old summary: each customer of a shift shows what she did. On the
left, filters narrow the feed down: Important (I), All (0), one type (1 to 5; the same key shows all again) or one
building; Q and E step through them. On the right is the selected line. Its reports are grouped into tabs: the day
shift (every customer, then what she earned), the night shift, a refusal, good news, and "This week"; a building's or a
gang's by their kind. A tab with more than one report has a pager under it ("2 of 7", and what this one is, e.g.
"Oral" or "Pay"). A and D, or the arrow keys, go through all the reports. Then come the report's picture, as large as
the pane allows, its whole text, and buttons that open the girl, the building, the gangs or the dungeon (Space, or a
double click on the line). A click on the picture or F
shows it on the whole screen. Continue (Enter) and Escape go back to where you were; N plays the next week. O sorts the
girls of a clinic by treatment and those of a studio by job, as before.

The screen's widgets in `TurnSummary.xml` are only the picture and the buttons; the screen puts them where the feed
says.

## The office

The office draws itself (`cOfficeView`, with the shared `cKitPainter`) as an overview of the empire. "Needs your
attention" lists what needs the player, the most urgent first: debt, badly hurt girls and prisoners, dangers of last
week, runaways, buildings that lost money, filthy buildings, brothels with low security, exhausted and unhappy girls, an
objective that is about to run out, then chances (free rooms, walking around town). Each line has buttons that go
where it can be fixed; the arrow keys pick a line and Enter does its first action. "Your buildings" is a table of the
buildings with their girls, filth, security and profit of last week; a click on a row manages it. "Last week" shows
the income and expenses of the buildings; on screens too narrow for it next to the cards it is the first card. The
cards show the objective, the gangs and their missions, the prisoners, and the player (interactions, bank,
disposition, suspicion). The game is the same as before: only the way it is shown changed.

In the first week, before there is any money to show, "Getting started" takes the place of "Last week": get your first
girls, give them jobs, hire a gang, send a gang to extort businesses, and play the week. Each step has the buttons that
go where it is done and ticks itself when the game shows that it is done (a girl in a building, a girl who does not
only rest, a hired gang, a gang on extortion or a business extorted), in any order. The step to do now is highlighted
and its first button is the gold one. On narrow screens the guide is the first card, with the buttons of the current
step. From the second week on, "Last week" is back; nothing about the guide is saved.

The visible widgets in `player_office_screen.xml` are Week Summary, Game Rules and Menu, which the screen puts in the
title row, and Buy 1 / Buy 10, which it puts at the bottom of the "You" card. The other buttons are hidden and keep
their keys (N, G, I, D, B, T, M, S, Escape); the key chips in the title row are the game's F keys. A building screen's
"Your Office" (Escape) goes back to the office that is already open instead of opening another one.

## Where bought and released girls go

The slave market and the dungeon have a row of buttons under the picture or the list (`cDestinationRow`): one per
building the player owns, with its name and icon, and on the slave market the dungeon as well. The chosen one is
underlined and the text next to the heading says how many rooms are free there ("The dungeon has no room limit").
The slave market's Buy button says where the girls go ("Buy → Dungeon"). The XML has the buttons Brothel0 to
Brothel6, House, Clinic, Studio, Arena, Centre, Farm and Dungeon at the same place; the screen labels, hides and lays
them out. The choice stays after buying or releasing.

## Lists and tables

Every list (`cListBox`) draws itself in the kit's look; the XML does not change. The headers are small capitals in a
quiet colour, cut to the width of their column; the column the list is sorted by has a brass arrow, and a cross in the
right corner of the header row turns sorting off. Rows alternate with a faint stripe (`row_zebra`), light up under the
mouse (`row_hover`) and, when selected, take the selection colour with a brass bar on the left. A row with a state
(the colours in `DefaultColors.xml`) gets a coloured bar and an icon in a narrow strip on the left, so the state can be
told without the colour: warning, star (emphasis), check (positive) and bell (attention). Text is centred in its row
and cut at its column. The scrollbar (`cScrollBar`) is a thin track with a thumb (`scroll_track`,
`scroll_thumb_*`) and arrows at its ends; when everything fits it is not drawn, and the rows use its place.

## The girl's details

The long text on the left of the girl's details is a sheet (`cGirlSheet`) with three tabs: **Overview** (status
chips, level, condition bars, facts, skills and sex skills as bars with her cap), **Stats** (stats as bars, home and
money, family, fetish categories, likes and dislikes, training, traits in progress) and **Job ratings** (a letter per
job, her building first). It shows the same facts as the three pages of the old text. S turns the pages, Shift+S
opens the job ratings, the wheel scrolls a page, and the mouse over a line explains it where there is more to say.
The sheet goes where the XML puts `GirlDescription`; `MoreButton` stays in the XML but is hidden.

## The slave market and the prison

The slave market and the prison show the selected girl on the same sheet as the girl's details, as a buyer sees
her: status chips (slave or free, virgin, addicted, diseased), facts at a glance (level, age, looks, obedience,
constitution, worth, pay per customer), her traits as chips with their descriptions, and her skills as bars. The
sheet goes where the XML puts `SlaveDetails` (market) or `GirlDescription` (prison); S turns its pages, Shift+S
opens the job ratings. `ShowMoreButton` and `TraitListT` stay in the XML but are hidden.

The prison lists every prisoner with what her release costs (greyed out if you cannot pay it), selects the first one,
and the release button says the price. It used to skip every second prisoner and always released the first one.

## Gangs

The mission of a gang is picked in its row: a click on its mission cell, or Enter for the selected gang, opens a list
of the missions in three groups (protect, raid and earn, build up) with their weekly cost, how many of your gangs are
on each, and the description of the mission under the mouse, with what it needs (nets) or brings (businesses you need
to buy buildings). With several gangs selected, the mission is set for all of them. W and S still step the mission
as before (the old mission list stays in the XML, hidden, for these keys). The tables have a Weapons column and the
same columns in the same places, so that gangs for hire compare at a glance; red and orange rows are explained under
the table. Upgrading weapons says the level and the price, firing is red and on the right, and the right column has
the mission of the selected gang, the supplies, and the catacomb loot as a bar split by the two handles.

## Items

The selected item has a card in the middle column, in place of the old description text (`ItemDesc` keeps its place
in the XML and the screen hides it). The card says what the item is (type, where it is found, worn, used up, wears off),
what it costs and sells for, and how many the owner has. With a girl on either side, each stat and skill it changes
shows her value now and after ("40 → 54"), with what the traits it gives or takes add to it (Cute adds Charisma
and Beauty), up to what the value can reach; for an item she wears, what it adds and her value now. Under that, what
giving it to her does (happiness, love, fear, and obedience if it is her first good gift of the week), or what taking
it away does. The tables have Type, Qty and Worn columns, the owner tables say how many kinds of items the filter
shows, and the heading over each item table says whose items they are. Items can be dragged from one side to the
other (on the items, or on an owner there, who then gets them); it does what the Move button does, buying and selling
with the shop included. The player's row is called "You".

## Moving girls between buildings

Both sides are the same: a building list with how many girls each building has and its free rooms, and under it the
girls of the chosen building with the same columns on both sides (the right side used to show only names). The
screen opens with the building in use on the left and another one on the right. The middle column explains the colours
of the rows (needed here, nothing to do, can go, resting), and has the Move buttons, which work only with two
different buildings and girls selected on the side they leave. Girls can be dragged to the other side, or onto a
building in the list there. A building that is full takes as many girls as it has rooms for and says so; the girls
who moved are selected where they are now. Moving takes the girls by row, so a sorted list moves the right girls
(it used to move others when the list was sorted).

## The bank and the mayor

The bank and the mayor's office are cards on the town map now, not screens of their own (`bank_screen.xml`,
`mayor_screen.xml` and their screens are gone). The bank's card shows the gold in the bank, the gold on hand and the
interest a week, with Deposit… (Enter), Deposit all (2), Withdraw all (3) and Withdraw… (4); the two with dots ask
for an amount. The mayor's card shows your influence, your bribes a week, the tax rate it gives and the strongest
rival's influence, with Set bribes… (Enter) and Stop bribes (2). After an amount prompt the card stays open with the
new numbers; a new visit to the town starts with no card open. F8 and F9, and the office's Bank action, open the town
with the card of the mayor or the bank.

## Making movies

The scenes that are ready are on the left, with their kind (tease, soft, hard, extreme). The movie is a timeline of
up to five scene cards on the right, in the order the audience sees them: type, actress, director, content and camera
quality, and a warning on a scene whose type came earlier, because a repeat counts less (the first one counts in
full, so the best one should come first). Scenes go into the movie with R (at the end) or by dragging them to a place
in the timeline; cards are dragged along it to change the order, or back to the list to take them out. A click selects
a card; the arrow keys choose another, Shift and an arrow (or the two arrow buttons) move it, and F takes it out. Under
the timeline: the name (a name the player typed stays when the scenes change), the ticket price and revenue a week
the test screening finds, the director, cast and crew, and how each audience would like it. Scrapping works on all
selected scenes. On small screens, a card leaves out the director (it is in the card's tooltip).

## The main menu and loading a game

Under Continue, a card says what it continues: the first building's name, the week, the gold, the buildings and the
girls, and when it was saved ("Saved 5 minutes ago", "yesterday at 9:15"). The load screen lists every save with the
same numbers, the autosave included, the newest first and selected, so Enter (or a double click) loads it; Delete
removes one after asking, Escape goes back. The numbers come from the list of saves (`.saves.xml` in the saves folder),
which the autosave now updates too and which keeps the buildings, girls and name as well; saves listed by an older
version show "-" for what they do not have until they are saved again. Both screens put a dark panel over the
picture, so that their texts can be read.

## The gallery

The kinds of a girl's pictures are on the left with two counts: Own, the pictures made for that kind, and All, with
the pictures of other kinds that stand in for it when the game needs one. The pictures of the chosen kind are a grid
of thumbnails (read a few per frame, so the screen does not stall); a stand-in has a "Stand-in" mark. Left and Right
choose a picture (the grid scrolls along, the wheel scrolls it too), Up and Down choose a kind, a click chooses a
picture, and Space, Enter, a second click or "Show large" show it large; Space or Escape show the grid again. The
checkboxes and "With" choose which pictures fit best (pregnant, futa, tied up, who else is in them). Under the
picture: its file, its source, and its kind, who is in it and its flags.
