# TODO
## Engine and Refactorings
* [ ] file system abstraction (physfs? / boost::filesystem?)
* [ ] libarchive for archive handling
* [ ] Integrate boost::stacktrace for better debugging
* [ ] Async loading of animations
* [ ] for logging? https://github.com/gabime/spdlog
* [ ] named actions for screens -- so we can make configurable key bindings
* [ ] redo all the item code :( 

## Code
* [ ] Move all remaining game code out of the user interface
  - [x] cScreenSlaveMarket (purchase logic in `slave_market::cPurchase`)
  - [x] cScreenGang (actions in `cGangManager`, mission texts in `cGangs.h`)
  - [x] cScreenDungeon (actions in the `dungeon` namespace, `DungeonActions.h`)
* [ ] Improve performance of animations (upscale only when blitting?)
* [ ] De-interlacing
* [ ] Convert job functions to classes
  - [ ] Torturer
  - [ ] PersonalBedWarmer
  - [ ] Free Time
* [x] adjustable unique chance for overworld encounters (done by Whoremaster)

## Scripting
* [ ] Extend lua scripting to cover everything the old scripts did
* [ ] New Commands:
  - [x] Player inventory (done by Whoremaster)
* [ ] New Triggers:
  - [x] OnBought (done by Whoremaster)
  - [x] Next Week (done by Whoremaster)
  
## Movies
* [ ] More text variety
* [ ] Trait text influences for scenes
* [ ] Fame bonus for girls/crew whose movies are good/hyped
* [ ] Initial hype bonus for movies of famous girls/crew


## UI
* [x] Per building/global anti preg setting (done by Whoremaster: global switch, per-building dropped by Martin's choice)
* [x] Per building "Auto Rest Girls" switch: free time at 75% tiredness, old jobs back at 50% (done by Whoremaster)
* [ ] Auto Rest Girls: make the 75% / 50% thresholds configurable (game settings or per building)
* [x] LoadGame delete button (done by Whoremaster)
* [x] Inventory screen resets (done by Whoremaster)
* [ ] Restore Property Management screen

## Gameplay
* [ ] Generic event: girls ask for job change
* [ ] Choose your job interaction

## Bugs
* [x] Pregnancies of runaway/prison girls currently don't work (done by Whoremaster)
* [x] GetRandomRivalToSabotage function is wrong (done by Whoremaster)
* [x] async scripts and messages may get scrambled (done by Whoremaster)
* [x] ffmpeg frame duration off by one (done by Whoremaster)
* [x] bugs in shop/inventory screen (done by Whoremaster)
  - [x] "your inventory is full", but seems to buy anyway (done by Whoremaster)
  - [ ] "your inventory is full" for sell button
    (could not be reproduced: selling only takes items from the player and never adds them to the player's inventory,
    so that message cannot appear on the sell path. See the "selling items to the shop" tests in
    cItemTransferTests.cpp. Probably this was the same bug as above, seen after pressing the buy button.)
  - [x] Equip / unequip shown simultaneously (done by Whoremaster)
* [x] gracefully handle missing/corrupt config file (done by Whoremaster)
* [x] animated webps don't load (done by Whoremaster)
* [x] WalkTown image appears too early (done by Whoremaster)
* [x] Check spawning of "Your daughter" girls (done by Whoremaster)
* [x] Player seems to impregnate with 100% no matter settings. (done by Whoremaster)
* [x] Investigate video files with 24 FPS frame rate (done by Whoremaster)
* [x] InputChoice graphic bugs when list needs scroll bar (done by Whoremaster)