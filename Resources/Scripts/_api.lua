---@class WM
---@field IMG table<string, number>
---@field IMG_PART table<string, number>
---@field ACTIVITIES table<string, number>
---@field STATS table<string, number>
---@field SKILLS table<string, number>
---@field TRAITS table<string, string>
wm = {}

---@class wm.Customer
local c = {}
function c:happiness(change) end

--- Low level function, use the global ChoiceBox instead, which also waits for the answer.
function wm.ChoiceBox(question, ...) end
--- The player changed their mind before anything happened: the talk with the girl costs no interaction.
function wm.CancelInteraction() end
--- Low level function, use the global Dialog instead, which also waits until the message has been closed.
--- Returns whether the message was shown (and the script has to wait for it).
---@return boolean
function wm.Dialog(text) end
---@param text string
---@return string
function wm.InterpolateString(text) end
function wm.UpdateImage(image_type, ...) end
function wm.SelectImage(girl, image_type, ...) end
function wm.SetPlayerDisposition(change) end
function wm.SetPlayerSuspicion(change) end
function wm.GetPlayerDisposition() end
function wm.GetPlayerSuspicion() end
function wm.AddPlayerGold(change) end
function wm.TakePlayerGold(change) end
--- The gold on hand.
---@return number
function wm.GetPlayerGold() end
--- The name of the player's favourite, or an empty string (Family.h).
---@return string
function wm.FavouriteName() end
--- What the player's wife takes if they part.
---@return number
function wm.DivorceShare() end
function wm.WeddingCost() end
--- What a slave gets when she leaves with honours.
function wm.FarewellGold() end
--- Whether the player's residence has a garden with baths (Residence.h).
---@return boolean
function wm.HasGarden() end
--- Stage 2c: what the player owes the moneylender.
---@return number
function wm.DebtOwed() end
--- The debt that the moneylender allows; above it he takes a step each week.
---@return number
function wm.DebtLimit() end
--- Stage 2c: pays the moneylender up to `amount` from the gold on hand. Returns what was paid.
---@return number
function wm.RepayDebt(amount) end
--- Stage 2c: the court's fine (ten weeks of profit, at least 2 000).
---@return number
function wm.CourtFine() end
--- Stage 2c: the name of the girl the court takes from a convicted player, or "" if he has none.
---@return string
function wm.CourtScapegoat() end
--- Stage 2c: the chance in percent that a bribed judge looks away.
---@return number
function wm.JudgeBribeChance() end
--- Stage 2c: carries out the court's sentence: 0 pay the fine, 1 give up the girl, 2 bribe the judge. Returns the text.
---@return string
function wm.CourtSentence(choice) end
--- Stage 3b: the words of a patron's pending offer or demand.
---@return string
function wm.PatronText() end
--- Stage 3b: the two answers to the patron's pending offer or demand.
---@return string
function wm.PatronYes() end
---@return string
function wm.PatronNo() end
--- Stage 3b: answers the patron's pending offer or demand (1 yes, 0 no). Returns what happens.
---@return string
function wm.PatronAnswer(yes) end
--- Stage 5d: the player's deed makes every district fear him more (0 to 100 points).
function wm.SpreadFear(points) end
--- Stage 5c: the words of a rival's offer to buy back a girl it lost to you, or "" without one.
---@return string
function wm.RivalBuybackText() end
--- Stage 5c: answers the rival's offer (1 sells her back, 0 keeps her). Returns what happens.
---@return string
function wm.RivalBuybackAnswer(sell) end
--- Stage 4b: the words of the question a patron of the theatre asks (an offer, or an evening with his protégée).
---@return string
function wm.TheatrePatronText() end
--- Stage 4b: the two answers to the question of the patron of the theatre.
---@return string
function wm.TheatrePatronYes() end
---@return string
function wm.TheatrePatronNo() end
--- Stage 4b: answers the question of the patron of the theatre (1 yes, 0 no). Returns what happens.
---@return string
function wm.TheatrePatronAnswer(yes) end
--- Stage 7 of the arena: the words of a noble who wants to bet on the big tournament, or "" without one.
---@return string
function wm.ArenaBetText() end
--- Stage 7 of the arena: the two answers to the noble who wants to bet.
---@return string
function wm.ArenaBetYes() end
---@return string
function wm.ArenaBetNo() end
--- Stage 7 of the arena: answers the noble's bet (1 takes it, 0 does not). Returns what happens.
---@return string
function wm.ArenaBetAnswer(yes) end
--- Stage 7 of the arena: the question how the winner of the big tournament spends the week after it, or "" if she is not
--- the player's.
---@return string
function wm.WinnersEveningText() end
--- Stage 7 of the arena: how many answers there are, and the words of each (from 0).
---@return number
function wm.WinnersEveningOptions() end
---@param index number
---@return string
function wm.WinnersEveningOption(index) end
--- Stage 7 of the arena: the answer chosen (from 0). Returns what happens.
---@param choice number
---@return string
function wm.WinnersEveningAnswer(choice) end
--- Stage 8 of the arena: through which district the winner of the big tournament goes, or "" if she is not the player's.
---@return string
function wm.WinnersParadeText() end
--- Stage 8 of the arena: how many districts there are, and what each of them gets (from 0).
---@return number
function wm.WinnersParadeOptions() end
---@param index number
---@return string
function wm.WinnersParadeOption(index) end
--- Stage 8 of the arena: the district chosen (from 0). Returns what happens.
---@param choice number
---@return string
function wm.WinnersParadeAnswer(choice) end
--- Stage 8 of the arena: the question of the town event around the arena (the sermon or the duel), or "" if there is none.
---@return string
function wm.ArenaEventText() end
--- Stage 8 of the arena: how many answers there are, and the words of each (from 0).
---@return number
function wm.ArenaEventOptions() end
---@param index number
---@return string
function wm.ArenaEventOption(index) end
--- Stage 8 of the arena: the answer chosen (from 0). Returns what happens.
---@param choice number
---@return string
function wm.ArenaEventAnswer(choice) end
--- Stage 7 of the arena: the question about the next prisoner who has won her freedom, or "" if there is none.
---@return string
function wm.FreedomFightText() end
--- Stage 7 of the arena: how many answers there are, and the words of each (from 0).
---@return number
function wm.FreedomFightOptions() end
---@param index number
---@return string
function wm.FreedomFightOption(index) end
--- Stage 7 of the arena: the answer chosen (from 0). Returns what happens.
---@param choice number
---@return string
function wm.FreedomFightAnswer(choice) end
--- Stage 4c: the words of the incident of the theatre that waits for the player (the critic, the crystals, the
--- admirer, the jealousy), or "" without one.
---@return string
function wm.TheatreIncidentText() end
--- Stage 4c: how many options the incident offers, and the words of each (from 0).
---@return number
function wm.TheatreIncidentOptions() end
---@param index number
---@return string
function wm.TheatreIncidentOption(index) end
--- Stage 4c: answers the incident of the theatre with the option chosen (from 0). Returns what happens.
---@param choice number
---@return string
function wm.TheatreIncidentAnswer(choice) end
--- Stage 3b: the standing of a faction with the player, from -100 to 100. The factions are "guard", "city hall",
--- "nobility" and "church".
---@param faction string
---@return number
function wm.FactionStanding(faction) end
--- Stage 3b: moves the standing of a faction by `amount` points and notes `reason` for the office and the town report.
--- Returns the real change.
---@param faction string
---@param amount number
---@param reason string
---@return number
function wm.ChangeFaction(faction, amount, reason) end
--- Stage 3b: the weekly bribe to the captain of the guard.
---@return number
function wm.GuardBribe() end
function wm.SetGuardBribe(gold) end
--- Stage 3b: raises the suspicion and notes where it came from (the guard takes some sources personally).
---@param amount number
---@param source string
function wm.AddSuspicion(amount, source) end
--- Stage 3b: how many gangs the player has.
---@return number
function wm.PlayerGangs() end
--- Stage 3b, the events of the factions (TownEvents.lua): the sum of the event (a bribe, the back taxes, the price of
--- a gown), the chance in percent that a bribe is taken, and the name of the brothel the event is about.
---@return number
function wm.TownEventGold() end
---@return number
function wm.TownEventChance() end
--- The player paid for a public building: the city does not tax his profit for `wm.PublicWorksWeeks()` weeks.
function wm.PublicWorksPaid() end
---@return integer
function wm.PublicWorksWeeks() end
---@return string
function wm.TownEventBrothel() end
--- The visitor of the town who is here (the councillor, the mayor's secretary, the lord, the priest) goes without what he
--- came for; it costs what his refusal costs.
function wm.TownEventRefused() end
--- The audiences: 1 while somebody who waited in the player's house talks to him (see Audience.h), else 0.
---@return number
function wm.InAudience() end
--- The audiences: the player wants to think about it; the guest goes on waiting.
function wm.ThinkAboutIt() end
--- The audiences: shows (1) or hides (0) the picture of the girl it is about.
---@param show number
function wm.ShowGuest(show) end
--- The audiences: the words of the guest who is with the player, or "" if his script has words of its own.
---@return string
function wm.AudienceText() end
--- The audiences: how many options that guest offers, and the words of each (from 0).
---@return number
function wm.AudienceOptions() end
---@param index number
---@return string
function wm.AudienceOption(index) end
--- The audiences: answers that guest with the option chosen (from 0). Returns what happens; "" if he goes on waiting.
---@param index number
---@return string
function wm.AudienceAnswer(index) end
--- The audiences: how many points of favour these are after the word of the player's companion.
---@param faction string
---@param points number
---@return number
function wm.AudienceFavour(faction, points) end
--- The audiences: what these points come to, as " (+5 with the church)"; "" if the player has no scribe to find out.
---@param faction string
---@param points number
---@return string
function wm.AudienceEffect(faction, points) end
--- The audiences: what the player pays, or gets, after the word of his companion.
---@param gold number
---@return number
function wm.AudiencePrice(gold) end
---@param gold number
---@return number
function wm.AudienceSale(gold) end
--- The audiences: what the scribe has found out about the guest, as a paragraph of its own; "" without her.
---@return string
function wm.AudienceNote() end
--- Stage 3b: next week, this many percent of the guests of the event's brothel stay away, for the reason given.
---@param percent number
---@param reason string
function wm.KeepCustomersAway(percent, reason) end
--- Stage 3b: how a ball at court goes for her: 2 the belle of the ball, 1 a pleasant evening, 0 a faux pas.
---@param girl wm.Girl
---@return number
function wm.BallOutcome(girl) end
--- Stage R2: the customer whose note to the player is past due, e.g. "a docker"; "" if there is none.
---@return string
function wm.CustomerDebtWho() end
--- Stage R2: what that customer owes, the penalty included.
---@return number
function wm.CustomerDebtAmount() end
--- Stage R2: 1 if the player has a gang to send, else 0.
---@return number
function wm.CustomerDebtCanCollect() end
--- Stage R2: 1 if the debt is big enough to take the debtor's daughter as a debt slave, else 0.
---@return number
function wm.CustomerDebtCanTakeDaughter() end
--- Stage R2: deals with the debtor: 0 sell the note to the moneylender, 1 send a gang, 2 take his daughter, 3 forgive
--- him. Returns the text.
---@return string
function wm.CustomerDebtResolve(choice) end
function wm.GivePlayerRandomSpecialItem() end

-- Player inventory
---@param item string name of the item
---@param amount number? how many of the item the player needs to have (default 1)
---@return boolean @true if the player has at least `amount` of the item. Unknown items simply return false.
function wm.PlayerHasItem(item, amount) end
---@param item string name of the item
---@return number @how many of the item the player owns (0 for unknown items)
function wm.GetPlayerItemCount(item) end
---@param item string name of the item. Raises an error if there is no such item.
---@param amount number? how many items to add (default 1)
---@return boolean @true if all items could be added, false if the inventory is full
function wm.GivePlayerItem(item, amount) end
---@param item string name of the item. Raises an error if there is no such item.
---@param amount number? how many items to remove (default 1)
---@return number @how many items were actually removed
function wm.TakePlayerItem(item, amount) end
function wm.AddBeasts(change) end
function wm.GetBeasts() end
function wm.AddCustomerToDungeon(reason, daughters, wife) end
function wm.AddFamilyToDungeon(num_daughters, mother) end
function wm.Percent(percent) end
---@return number
---@param min number
---@param max number
function wm.Range(min, max) end
function wm.RandName(mode) end
function wm.GameOver() end

function wm.AcquireGirl(girl) end
--- What she sells for at the slave market.
---@return number
function wm.SlavePrice(girl) end
function wm.CreateRandomGirl(reason, age) end
function wm.ToDungeon(girl, reason) end
function wm.ToJail(girl) end
--- A girl who belongs to nobody dies or leaves the town: you never meet her again. Without this, a unique girl whom you
--- meet and do not hire is back in town when the script is over, as she was before it.
function wm.LeavesForGood(girl) end

---@class wm.Girl
local g = {}
---@param trait string
---@param duration number
---@overload fun(trait: string, duration: number) @add temporary trait
---@overload fun(trait: string): number
function g:add_trait(trait, duration) end
function g:has_trait(trait, ...) end
function g:remove_trait(trait) end

function g:has_item(item) end
--- Stage 3b: gives her the item (by name) and puts it on if she can wear it. Returns whether she got it.
---@param item string
---@return boolean
function g:give_item(item) end
--- Stage 3b: sets a slave free, as the player does in the girl list.
function g:set_free() end

--- Checks whether the girl gets pregnant from sex with the player. Returns true if she did. No message is shown, the
--- script is expected to tell the player.
---@param good boolean if both parties enjoyed it; multiplies the chance by the setting "Good Preg Factor"
---@param factor number|nil multiplier for the chance, default 1
---@return boolean
function g:calc_player_pregnancy(good, factor) end
--- Like calc_player_pregnancy, but the player is one of 3 to 6 men. The girl gets pregnant by one of them
--- and it is not counted as the player's child.
---@param good boolean
---@param factor number|nil
---@return boolean
function g:calc_group_pregnancy(good, factor) end
--- Whether sex could make her pregnant now: she is not barren, not pregnant and was not so a short time ago, and she
--- has no anti-preg potion (she does not use them, or there is none for her). This does not take a potion.
---@return boolean
function g:may_get_pregnant() end
function g:weeks_pregnant() end
function g:pregnancy_term() end
function g:stat(stat, change) end
function g:skill(skill, change) end
function g:enjoyment(what, change) end
function g:name() end
function g:firstname() end
function g:breast_size() end
function g:torture() end
--- Stage 3b: the player forced her into sex. Counts once a week for each girl: the suspicion and her record if the
--- law protects her (a free girl or a slave without papers), the church either way.
function g:forced_by_player() end
function g:money() end
function g:give_money() end
function g:take_money() end
function g:trigger(event) end

function g:obey_check(action) end
function g:skill_check(skill, target) end

function g:is_slave() end
--- Number of shifts she refused to work in the last two weeks
---@return number
function g:refused_shifts() end
--- Forget her recent refusals, e.g. because you already scolded or punished her for them
function g:clear_refusals() end
--- Whether she worked every shift she had a job for in the last week
---@return boolean
function g:worked_all_shifts() end
--- Get (and optionally set) a flag that is reset every week: "praised", "rewarded" or "talked"
---@param name string
---@param value boolean|nil
---@return boolean
function g:weekly_flag(name, value) end
--- Why the player cannot give her a lesson now, in a few words, or an empty string.
---@return string
function g:lesson_refusal() end
--- What he can teach her now: a list of tables with `skill`, its `name` and a `text` with her value and the gain.
---@return table[]
function g:lesson_skills() end
--- Gives her the lesson, which costs an interaction. Returns the points she gained.
---@param skill number
---@return number
function g:give_lesson(skill) end

-- You and her, see Family.h
--- Why the player cannot invite her for an evening now, in a few words, or an empty string.
---@return string
function g:evening_refusal() end
--- The evening begins: it costs an interaction, except with the favourite. false if he cannot invite her.
---@return boolean
function g:begin_evening() end
--- Something happened that makes the evening worth nothing to her.
function g:spoil_evening() end
--- The evening is over. Returns whether it counts as an evening together.
---@return boolean
function g:end_evening() end
--- The evenings they spent together.
---@return number
function g:evenings() end
function g:weeks_with_you() end
function g:is_favourite() end
---@return string
function g:favourite_refusal() end
function g:make_favourite() end
function g:end_favourite() end
function g:is_your_wife() end
---@return string
function g:wedding_refusal() end
--- The chance in percent that she says yes.
---@return number
function g:yes_chance() end
--- What the town thinks of the wedding: "The church +10, the nobility +2."
---@return string
function g:wedding_effect() end
--- He asks her. If she says yes, they are married at once.
---@return boolean
function g:propose() end
function g:divorce() end
---@return string
function g:release_refusal() end
--- A slave is set free for her long service. Returns whether she stays.
---@param ask_her_to_stay boolean
---@return boolean
function g:release(ask_her_to_stay) end
--- Change her obedience and list the change, with its reason, in her weekly summary
---@param amount number
---@param reason string|nil
function g:change_obedience(amount, reason) end
--- Get (and optionally set) how she is kept in the dungeon: "order" or "isolation". nil if she is not in the dungeon.
---@param regime string|nil
---@return string|nil
function g:dungeon_regime(regime) end
function g:is_pregnant() end
function g:check_virginity() end
function g:lose_virginity() end

-- shortcuts
---@overload fun(change: number): number
---@overload fun(): number
function g:anal(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:bdsm(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:beastiality(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:group(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:lesbian(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:service(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:strip(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:normalsex(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:oralsex(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:tittysex(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:handjob(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:footjob(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:magic(change) end

---@overload fun(change: number): number
---@overload fun(): number
function g:beauty(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:happiness(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:refinement(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:magic(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:medicine(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:crafting(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:herbalism(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:farming(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:brewing(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:cooking(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:animalhandling(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:performance(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:combat(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:pcfear(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:pclove(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:tiredness(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:obedience(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:libido(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:lust(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:confidence(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:intelligence(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:charisma(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:age(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:spirit(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:health(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:experience(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:dignity(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:constitution(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:agility(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:fame(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:lactation(change) end
---@overload fun(change: number): number
---@overload fun(): number
function g:strength(change) end

g.ACTIVITIES = {}

wm.Girl = g


---@class wm.EventResult
local er = {}

---@overload fun(text: string): void
function er:add_text(text) end
---@overload fun(text: string): void
function er:add_para(text) end
---@overload fun(): void
function er:next_para() end

---@overload fun(text: string): void
function er:set_text(text) end
---@overload fun(image: number): void
---@overload fun(image: number, options: table): void
function er:set_image(image, options) end

wm.EventResult = er