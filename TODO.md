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
  - [ ] Free Time
* [x] adjustable unique chance for overworld encounters (done by Whoremaster)

## After the review of 22 December (Martin's answers; the studies start when he says so)
Needs a study first:
* [ ] Great goals of the town for a rich player (a title, a palace, influence on the city hall): something to spend gold
  on in the second year, and an ending. The recommendation stands at N16 below

Decided and built:
* [x] A cap on the customers of each district: further growth needs another district
* [x] The court: a cap on the fine, and a sacrificed girl worsens the relations with the factions
* [x] Rooms by class: at most 20 in a dive, 40 in a townhouse, 60 in a noble salon and in every other building
* [x] The first 4 weeks (8 at first, shortened by Martin): always one decent and affordable girl on the slave market
* [x] The farm: a small profit with good staff. It has one already, counting what its craftswomen make; now it says so
* [x] Crime as a real way to profit, after a study: planned heists, and gangs that kidnap only good girls
* [x] The slave market pays less for many girls sold in a short time
* [x] The court always takes a girl and the fine

Decided, stays as it is: no pressure on a passive player for now, the casino for now, and no start without prostitution
(it is a game about a brothel).

## After the study of 25 December: girls from the rivals (Martin's decisions; the study is in the project files)
Decided and built:
* [x] The girls of a rival have a job and get better by it, by the rules of the girls of the player; more slowly
  (two of ten customers), so that the houses of the rivals are as good as the player's after two years
* [x] A new rival starts with half the girls it had and fills its rooms from the slave market and with its gangs
* [x] The price of a rival's girl: twice her market price (a friend one and a half times), more by her grade, twice
  as much for the pride of the house; one sale in 26 weeks; the rival's attitude after a sale; no discount from a
  rival in retreat; the screen says how the price comes about and why a rival refuses
* [x] Gifts stay as they were: the fading gifts of the study changed nothing about buying with one sale in 26 weeks,
  and gifts alone would no longer have made a rival Favourable (an alliance asks for it)
* [x] Kidnapping: two guards before a girl and three before the pride of the house, a house on its guard for 8
  weeks after a break-in, 10 and 25 points of attitude for a girl taken, 30 for keeping her when the rival asks her
  back
* [x] Courting a free girl of a rival: she says what she asks, three weekly gifts, the rival leaves the pride of its
  house more of her earnings to keep her, one girl of a house at a time, and the share the player promises her holds
  for 26 weeks
* [x] The price of a rival's house counts its girls: half the market price of the girls who stay, on top of the house

Bugs the study found (its part 8):
* [x] 1 and 5, the offer to a free girl (the share set to nothing for the offer; a refusal that cost nothing): gone
  with the courtship
* [x] 2, a rival in retreat sold at war and when hostile: gone with the rules of a purchase
* [x] 3, a girl taken and bought back could be taken and sold back again: a rival buys the same girl back once
* [ ] 4, the power of a rival hardly sets the strength of its gangs: `cGangManager::GetTempGang` only raises the upper
  bound of their random skill by it (a gang of skill 65 wins 85 % of the fights at power 15 and 62 % at power 130).
  It is in every fight with a rival's gang, so a change needs the fights and whole games measured again
* [x] 6, a game without a window took the first option of every choice: a test or a measurement can now say which
  (`scripting::set_headless_chooser`, `cHeadlessPick`)
* [x] 7, the comment of `m_BuybackWeek` stood at `m_ChurchGiftWeek`

## After the independent analysis of 25 December (the analysis is in the project files, `nezavisla-analyza`)
* [x] N1, N2, N3, N4, N6, N7, N9, N10, N14 (see `CHANGES.md`)
* [x] N13: costs that grow with the size of the business (see `CHANGES.md`). Not built: the nobility that expects show;
  it belongs to the long goal, N16
* [x] N5 and all other bugs of part 5 (see `CHANGES.md`)
* [x] N8: the game says what a building lacks; the profit counts the goods; the summary behind a question
* [ ] Review all texts of the game together, not one by one (Martin's wish of 26 December). It includes the nine kinds of
  free time without any text (B34: picnic, quest, casino and others)
* [x] The summary says for how many weeks the gold lasts, before the moneylender steps in (12 of 40 lawful games are lost)
* [x] Advertising: richer guests in a brothel, the setup shows what it brought (`CHANGES.md`)
* [x] The city guard ends with a wound, the arena shows its risk before
* [x] The city guard pays for a girl's keep
* [ ] A patient or her counselor can die in a fight of the anger management, as in the arena
* [x] N11: the lawful way has its own recruiting (a chance to meet a girl of 60 % instead of 30 % takes the lawful game
  from 20 900 to 196 000 gold after two years)
* [ ] N12: rewards of objectives by the size of the business
* [x] N15: the treatments of the clinic are on the girl's card (see `CHANGES.md`). The small jobs of the casino stay apart
  and pay on their own instead
* [ ] N16: a long goal that is not a war, shown after the first licence (Martin, 26 December); which one waits for his word
  * Recommended, for later (Martin, 27 December): the noble title, with a palace as its last step. The player's house can
    become a residence already (`Residence.h`; the study is in the project files, `dum-hrace`); the palace needs the title
    and costs about 150,000 gold and 1,500 a week. It gives a rich player something to spend on in the second year (M1),
    great feasts, and an ending. The numbers are estimates until a whole game is measured
* [x] The player's house, stage 1: the household (`Household.h`): the onboarding, three of four positions, your own lessons
* [x] The player's house, stage 2: the guests wait in the house, four new ones, the word of the companion and of the scribe,
  feasts for others than the nobility (`Audience.h`, `Feasts.h`)
* [x] Guests who wait in the player's house must stand out (Martin, 27 December): a button with their number in the bar at the
  top of every screen, and a question before the week ends (`screens/WeekEnd.h`)
* [x] The player's house, stage 3: evenings, a favourite and a wife instead of the bed warmer, the honourable release of a
  slave (`Family.h`, `Resources/Scripts/Family.lua`)
* [x] The player's house, stage 4: the residence, with room for a fourth position and four wings (`Residence.h`)
* [x] The jobs hardly ever gave or took their traits, and the scripts counted the progress twice (see `CHANGES.md`)
* [ ] `PrivateChambers.lua`: the woman woken up in her bed never protests, because the condition before that branch begins
  with `true or`. It looks like a leftover of a test; decide whether the branch should come back
* [ ] Pictures from another time: the video camera of the theatre (`Backdrops/Movies.jpg`, `DefaultImages/Camera`) and the
  modern house of the player (`Backdrops/House.jpg`)
* [ ] The pictures of the buildings are mostly wrong (Martin, 26 December): go through all of them and replace those that
  do not fit the building or the time. One known case is the workshop, whose `Brothel5.jpg` shows skyscrapers

### Still open: the analysis read again on 26 December
Everything of the analysis that is not solved, besides the open lines above (N12, N15, N16, the texts, the pictures, the
anger management and the power of the rivals' gangs). "Checked" means that the code of today was looked at again; the rest
is as the analysis saw it. Nobody has decided on these yet.

The player is not told:
* [ ] Pregnancy: the list of jobs and the talk mark what can make an unprotected girl pregnant (28 December). The office
  and the week's summary still say nothing of girls who work without contraception
* [x] Two girls got pregnant after Auto Buy of contraception was switched on; B19 explains only a part of it. Checked on 28
  December: with Auto Buy a girl of the building gets pregnant only if her own "Use Anti-Preg" is off, if she is a Cum
  Addict who forgets it (the text of the shift says so), or while she has run away. The dungeon had no potions at all; it
  has its own now
* [x] The settings "Rape Streets" (5 %) and "Rape Brothel" (1 %) do nothing: `work_related_violence` reads them as a
  fraction (0.05), and its lower limit makes 1 % of anything below 1. Every whore has 1 % a customer, in the brothel and
  on the streets, by day and by night. Repaired, it would be 2 % at night in the brothel and 5 % by day and 10 % at night
  on the streets. Martin decided on 28 December to leave the streets as they are
* [ ] A gift does not show what it changed; only a talk does (checked)
* [ ] A disease: the message names the disease and the cure, but not where she got it or what protects her (checked)
* [ ] The list of jobs grades free time like work, so an E looks like a warning (checked)

Few decisions:
* [ ] M5: a week of a big house is still routine. The messages are fewer (N10) and the city hall asks now and then (N13),
  but the clicks of such a week were not counted again
* [ ] M1: the house for profit still has 1 499 000 gold after two years; the goal was less than 20 weeks of expenses (N16)
* [ ] No reason to own different buildings at once: the farm, the school and the arena can be left out
* [ ] The theatre: the best thought out building, but ten girls earned 34 to 88 gold each a week. Measure it again
* [ ] The school cost 39 gold a week for each girl. Measure whether what they learn is worth it
* [ ] The cage match earns about 650 gold a week for each girl, five times a whore. The risk is shown now, the pay is as it was
* [ ] M8: talks, forcing and rooms hardly showed in the result of a game. Only advertising was looked at since
* [ ] The rivals: without a war nothing is decided, and their threat is small
* [ ] A rich player only has to pay bribes to be safe from the law
* [ ] The dungeon has few dilemmas
* [ ] 773 items and few reasons to buy one
* [ ] A girl has so many traits and stats that the player cannot tell which ones matter

Screens and pictures:
* [ ] 3 to 11 windows after a week. Count them again after N10
* [ ] The window of a patron came before the others (`Patrons.cpp` has not changed since)
* [ ] Cut off columns in tables, and old screens that look empty next to the new ones. They move to RmlUi one by one, in the
  designs of December 2026 (see `Resources/Interface/Rml/README.md`):
  - [x] the dungeon
  - [x] the list of the girls. Its job picker is still drawn by `cJobPicker`, in the same look
  - [x] the gangs
  - [x] items
  - [x] transfer of girls
  - [x] the slave market
  - [x] the prison
  - [x] the pages of the buildings
  - [x] the settings of the buildings
  - [x] traits
  - [x] gallery
  - [x] settings
  - [x] new game and loading
  - [x] the main menu and the menu during a game
  - [x] the office
  - [x] the town
  - [x] the details of a girl
  - [x] the summary of the week
  - [x] the theatre programme
  - [x] the league with the kit and the stable
  - [x] the girls of the rivals. It was the last one; the folders `Screens-16-9` and `Screens-4-3` and their generator are gone
  - [x] what was left of the old windows in the code: the lists, sliders, check boxes and text fields, and the reader of their
    XML files. What is drawn without a document still uses `cButton`, `cImageItem` and `cDialog`
* [x] Interactions with a girl need a way back (1 January). "Interact" has to be carried through once it is
  clicked: `BrothelInteractChoice`, `DungeonInteractChoice`, `RewardGirl` and `PunishGirl` in `DefaultInteract.lua` have
  no Cancel, and neither may some of the scripts behind them. Cancel before anything has happened must not cost the
  interaction, which `IGame::TalkToGirl` takes at the start; Esc should do the same
* [x] A new design for the interactions and the dialog windows (1 January): the windows of RmlUi work, but their
  look needs more work. The panel at the side was chosen from four designs
* [ ] More life in the town on the map (Martin, 2 January: think about it later, nothing is decided). The living town draws lights,
  weather and smoke with the graphics card (`cTownLife`), so these could follow:
  - feasts: lanterns, garlands and fireworks over a district, when the game has something to celebrate (the big tournament and
    the parade of its winner, a feast in the player's house, New Year)
  - a fire that burns in a building or a district, with smoke and glow, after a raid, a war with a rival or a riot
  - people and carts in the streets, more of them in the districts that do well, the city guard where there is trouble
  - ships that sail in and out of the harbour, birds over the roofs, fog in the morning, lightning in a storm
  - smooth changes from one screen to the next
  For each: does it show something of the game or only look good, and can it be switched off with "Living town"?
* [ ] The same picture for several girls, and texts that repeat

Never tested by the analysis:
* [ ] The sound, other resolutions than 1366x768, and Windows
* [ ] A long game by hand with the theatre, casino, arena, clinic, farm and workshop, and the result of a war
* [ ] Only partly read: jobs of the brothel, private training, patrons of the theatre, scripts of the bedroom, encounters
  in town, and the code of most screens

## After the evaluation of all buildings of 26 December (Martin's decisions; the measurements are in the project files, `hodnoceni-budov`)
Four stages, each with a pull request of its own.

Shifts: working in a single shift should not be the norm. Strong girls manage two different jobs, weaker ones one job with
the other shift free.

1. Repair
   * [x] The matron keeps the schedule, and the small repairs (see `CHANGES.md`)
   * Tried and left out: auto rest that takes only the day shift from a tired girl. Eight average girls made 787 gold a week
     with it and 939 without
2. Balance
   * [x] The town pays less for more of the same goods: the first 1,500 gold a week of a kind in full, the next 1,500 half,
     the rest a quarter
   * [x] A beast costs 80, the marketer brings 60 to 100
   * [x] The arena: the first three fights of a night in full (four with stands), the next four half, the rest 15 %; beast fights
     pay 50 % more
   * [x] The clinic can hire a doctor of the town for 200 a week
   * [x] The theatre is the road to the nobility: a small profit, and its favour is easy to see. The first 50 seats without
     upkeep, 1 gold for each one after that
3. Connect
   * [x] A card for each building that says what it gives to the others. It also says that the district does not matter to
     the casino, the theatre and the arena (no other change there)
   * [x] The girls eat: about 10 gold a week each, from your own farm or bought
   * [x] Orders for the workshop; beasts in the shop for 120, at most five a week
   * [x] Show whether a girl can stand two shifts, so that the player can choose
4. Rebuild
   * [x] The farm: about 7 jobs instead of 17. The butcher, the baker and the milker promise crops and animals of your own,
     and the vet heals nothing
   * [x] The school teaches trades (service, performance, medicine, crafting) and keeps the attributes, perhaps within
     other courses
   * [x] The house of the player: the start stays there, the recruiter moves to the city gate, feasts for patrons
   * [x] A girl cannot get pregnant by a beast (Martin, 27 December): the fights of the arena, the catacombs, the beast
     capture, the farm and the brothel, and the items that do it

## The arena around a league (Martin's decisions of 28 December; the project's document "Aréna ve Velvet Crown")
Decided:
* Magic and weapons are balanced in every fight, also in those of the gangs and in the catacombs. This comes first, as a
  pull request of its own
* Nobody cheats: no forbidden potion, no bribes and no fixed fights, neither for the player nor for the rivals
* Any owner may hold as many places of a league as his women win
* 24 famous women warriors, three of each style, made by hand, start the gold league. Martin chose them; their strength,
  wishes, first rivals and stories are in the document. Twelve are free and twelve are slaves of townspeople, none
  begins with a rival of the player. The first of each style is the strongest:
  - Swordswomen: Xena, Arwen, Kitana. Heavy armour: Éowyn, Athena, Brunhild
  - Net: Diana (Wonder Woman), Ivy Valentine, Sylvanas. Savage: Red Sonja, Vlasta, Hippolyta
  - Fire: Triss Merigold, Mei Terumi, Maleficent. Ice: Jaina Proudmoore, the Snow Queen, Morana
  - Ward: Unohana, Yennefer, Galadriel. Illusion: Morgana, Medusa, Freya

Open:
* [x] Stage 1, magic and weapons are worth the same in every fight (`combat/action.cpp`, `CombatBalanceTests.cpp`)
* [x] Stage 2, an honest fight: eight styles, experience, a winner in every fight, wounds instead of deaths
  (`Gladiators.h`, `GladiatorTests.cpp`)
* [x] In a fight the fastest acts first (`Combat::round`)
* [x] The arena counts gear she does not wear; a warrior and a mage of the same strength do as well against its beasts
* [x] A second style for a fighter with an experience of 60: 13 weeks, weapons in the arena and magic in the school
* [x] Stage 3, the league, the qualification and the big tournament (`League.h`, `LeagueTests.cpp`, `cScreenLeague.cpp`,
  `Resources/Data/ArenaStars.xml`)
* [x] A girl file for each of the 24 stars (`Resources/Characters/Arena Stars`, `transfers::star_from_file`)
* [ ] Pictures of the 24 stars, in a folder of her name in `Resources/Characters/Arena Stars` (Martin makes them). The screen of the league shows them (`transfers::portrait`)
* [x] The winner of the big tournament walks through a district the player picks: more guests there for four weeks, less fear,
  and gold, the nobility or new men for the gangs (`Parade.h`)
* [x] `RandomGirlNames.txt` had names of men in it (Henry, Maxim)
* [x] `RandomBoysNames.txt` had names of women in it (Patricia, Mary)
* [x] The same dice give the same game (`Inventory::by_name`, `gladiators::lot`)
* [ ] An item whose effect varies (Underground Plastic Surgery, Lobotomy, MDMA) is several items with one name. A save keeps
  the name only: after loading, all of them are the first one, and of two kinds in one inventory only one is left
* [x] Stage 4, the kit of the fighters from the workshop and the farm, with a raw material for masterpieces as the prize of the
  merchants (`ArenaKit.h`, `ArenaKitTests.cpp`, `cScreenKit.cpp`)
* [x] Stage 5, the arena as a business: classes, equipment, posters, an announcer, rivals, patrons, the end of a career and the
  hall of fame (`ArenaBusiness.h`, `ArenaBusinessTests.cpp`)
* [x] Stage 6, gladiators who change their owner: wishes, contracts, the price of a slave by her league, rivals who lure, two
  rivals who make peace (`Transfers.h`, `TransfersTests.cpp`, `cScreenLeague.cpp`)
* [x] Stage 7, the first part: the book of bets in the casino, the bet of a noble, and the wounded fighters in the clinic
  (`ArenaBets.h`, `ArenaPatients.h`, `ArenaLinksTests.cpp`)
* [x] Stage 7, the second part: a second style, the scholarship and the magic lessons in the school, the play about a champion in
  the theatre (`Scholarship.h`, `HeroPlay.h`, `Gladiators.h`, `ArenaLessonsTests.cpp`)
* [x] Stage 7, the third part: the evening of the winner in the brothel, and in your house the trophies, the show fight and the
  bodyguard (`WinnersEvening.h`, `Trophies.h`, `ShowFight.h`, `Bodyguard.h`, `ArenaHouseTests.cpp`)
* [x] Stage 7, the fourth part: hearty food from the farm for the fighters, and the fight of a prisoner for her freedom
  (`Kitchen.h`, `FreedomFight.h`, `ArenaFarmTests.cpp`)
* [x] Stage 7, the last part: the admirers of the best fighters go on to the brothel, the casino and the gangs
  (`Admirers.h`, `ArenaAdmirersTests.cpp`)
* [x] Stage 8, the first part: the bet of the houses with a rival and the parade of the winner through a district
  (`HouseBets.h`, `Parade.h`, `ArenaTownTests.cpp`)
* [x] Stage 8, the second part: the week of the big tournament, when the guard watches the arena: an easier heist, and thieves who
  come for your gold (`TournamentWeek.h`, `Heist.h`, `TournamentWeekTests.cpp`)
* [x] Stage 8, the third part: two events in the town, a preacher in front of the arena and a duel at the ball of a countess
  (`ArenaEvents.h`, `ArenaEventsTests.cpp`)
* [x] Stage 8, the last part: what the gangs and the city guard do for the arena: an escort, scouts and stewards (`ArenaWatch.h`,
  `ArenaWatchTests.cpp`)
* [x] A wish for a horse of her own (Eowyn, Freya, Xena, Arwen), together with the breeding of horses
* [ ] A veteran of the arena as a trainer of the gangs: the job does not exist yet (the bodyguard does)
* [x] A unique girl whom you meet and do not hire stays in the game (`Meeting.h`, `MeetingTests.cpp`)
* [x] Work out the chariot races and the breeding of horses in the same detail as the gladiators (the project's document on the
  races)

## The chariot races
Decided by Martin: a woman either races or fights; four women in a race; leagues of 12, 16 and 20; 3 or 4 move up and down as with
the gladiators; luck is about 15 %; the big race is in the week of the big tournament.
* [x] Stage 1, the races and the leagues with rented horses (`Races.h`, `RacesTests.cpp`, `cScreenLeagueRaces.cpp`)
* [x] Stage 2, horses of your own with their harmony, a hurt horse and a spare one, the stables, chariots and harness from the
  workshop (`Stable.h`, `StableTests.cpp`, `cScreenStable.cpp`)
* [x] Stage 3, the breeding of horses on the farm, kept simple
* [x] Stage 4, the twelve famous racers, contracts, nicknames, patrons, the hall of fame, and the double laurel (`RaceStars.xml`,
  `RaceStarsTests.cpp`; contracts of both leagues are in `Transfers.h`)
* [ ] Pictures of the racers and of Drahomira, and `race1.png` for all famous women (Martin makes them). They go into a folder of her name in
  `Resources/Characters/Arena Stars`
* [x] Stage 5, bets: the book of the casino, the noble and the bet of the houses (`ArenaBets.h`, `HouseBets.h`, `RaceBetsTests.cpp`)

## The list of items (Martin's decision of 29 December)
* [x] Go through all of the items: 461 of 830 are left. An old save gets a similar item or the gold for what is gone
  (`Resources/Data/OldItems.xml`). Whoever takes out or renames an item adds it there, and `OldItemsTests.cpp` looks after it

## Scripting
* [ ] `wm.Range(a, b)` never gives `b` (`cRng::in_range` leaves out the upper end), but many scripts count on it. So the arrogant
  winner of the arena tryouts, who can fight one of your beasts (`MeetArenaTry.lua`), and the naive girl at the casting of the
  theatre (`MeetCastingTry.lua`) never come. Go through every use in `Resources/Scripts` before changing it: some may be
  right as they are (an index from 0, `wm.Range(0, 100)` against a percentage)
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
* [x] Auto Rest Girls: thresholds configurable per building with sliders (done by Whoremaster)
* [x] LoadGame delete button (done by Whoremaster)
* [x] Inventory screen resets (done by Whoremaster)
* [ ] Restore Property Management screen

## Gameplay
* [ ] Generic event: girls ask for job change
* [ ] Choose your job interaction

## Bugs
* [ ] The test "rival girls' work: a week of work makes a rival's girl better" fails if only a part of the suite runs before it
  (`--first=401`): something of an earlier test changes its luck. It passes in the whole suite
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