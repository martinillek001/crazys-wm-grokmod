--- Stage 3b: the events of the factions. At the end of a week the town may come to the player with one of these, picked
--- by how the faction stands with him (see TownEvents.h). The game prepares what the event is about: the brothel, the
--- girl and the sums (wm.TownEventGold, wm.TownEventChance, wm.TownEventBrothel); this script asks the player and does
--- what his answer means.
---
--- The councillor, the mayor's secretary, the lord with a complaint and the priest wait in the player's house until he
--- receives them (see Audience.h). His companion sits with him: `wm.AudienceFavour` and `wm.AudiencePrice` say what a
--- change of favour or a price is after her word, and `wm.AudienceEffect` what the scribe has found out about it.

-- the guard
local CAPTAIN_PAID = 5
local CAPTAIN_REFUSED = -5
local STREET_BRIBED = 2
local STREET_AWAY = 30              -- percent of the guests who cannot get to the brothel for a week
-- the city hall
local BRIDGE_GIFTS = { { gold = 500, points = 12 }, { gold = 200, points = 5 } }
local WORKS_PAID = 15
local TAX_CAUGHT = -5               -- the city hall, for a bribe the collector reports
local TAX_CAUGHT_SUSPICION = 10
local TAX_UNPAID = -5
-- the nobility
local BALL_BELLE = { nobility = 5, fame = 3 }
local BALL_PLEASANT = { nobility = 2, fame = 1 }
local BALL_FAUX_PAS = -5
local BALL_TIREDNESS = 10
local GUEST_OUT_NOBILITY = 3
local GUEST_OUT_CITY_HALL = -3
-- the church
local PREACHER_GIFT = 200
local PREACHER_GIFT_POINTS = 5
local PREACHER_GANG = -10
local PREACHER_GANG_SUSPICION = 10
local PREACHER_AWAY = 20
local PRIEST_FREED = 5              -- on top of what setting a slave free always gives

--- Shows the options the player can take and returns the key of the chosen one.
local function Choose(options)
    local labels = {}
    for i, option in ipairs(options) do
        labels[i] = option.label
    end
    local choice = ChoiceBox("", table.unpack(labels))
    return options[choice + 1].key
end

--- The favour of a faction, after the word of the companion.
local function Favour(faction, points, reason)
    wm.ChangeFaction(faction, wm.AudienceFavour(faction, points), reason)
end

--- As Choose, for a visitor who can wait until the player has made up his mind; "wait" if he lets him wait.
local function ChooseOrWait(options)
    if wm.InAudience() == 1 then
        table.insert(options, { key = "wait", label = "Let me think about it" })
    end
    local key = Choose(options)
    if key == "wait" then
        wm.ThinkAboutIt()
    end
    return key
end

local function round10(gold)
    return math.floor((gold + 5) / 10) * 10
end

--- The guard: the captain wants a bigger share of the weekly bribe (the game says how much: up to the bribe that still
--- buys his favour).
function Captain()
    local bribe = wm.GuardBribe()
    local raise = wm.TownEventGold()
    Dialog("The captain of the guard calls on you himself. \"Times are hard, and my men talk. The " .. bribe ..
            " gold a week keeps them quiet, but quiet is getting dearer.\" He wants " .. raise ..
            " gold more each week.")
    local key = Choose({
        { key = "pay", label = "\"" .. (bribe + raise) .. " gold a week, then.\"" },
        { key = "refuse", label = "\"The price stays as it is.\"" },
    })
    if key == "pay" then
        wm.SetGuardBribe(bribe + raise)
        wm.ChangeFaction("guard", CAPTAIN_PAID, "the captain's share")
        Dialog("He nods, satisfied. The guard remembers who pays well. (The bribe is set at the prison on the town map.)")
    else
        wm.ChangeFaction("guard", CAPTAIN_REFUSED, "the captain's share")
        Dialog("His smile cools. \"As you wish. My men will remember it too.\"")
    end
end

--- The guard (hostile): a patrol closes the street to the busiest brothel for a week.
function Street()
    local bribe = wm.TownEventGold()
    local brothel = wm.TownEventBrothel()
    Dialog("A patrol of the guard has closed the street in front of " .. brothel .. ", \"for an inspection\". " ..
            "The sergeant lets you know that the street could open again for " .. bribe .. " gold. If not, it " ..
            "stays closed all next week.")
    local options = {}
    if wm.GetPlayerGold() >= bribe then
        table.insert(options, { key = "pay", label = "Pay the sergeant " .. bribe .. " gold" })
    end
    table.insert(options, { key = "refuse", label = "Let them keep it closed" })
    if Choose(options) == "pay" then
        wm.TakePlayerGold(bribe)
        wm.ChangeFaction("guard", STREET_BRIBED, "bribes to the patrols")
        Dialog("The barrier is gone within the hour.")
    else
        wm.KeepCustomersAway(STREET_AWAY, "The guard has closed the street to " .. brothel)
        Dialog("The patrol stays. Next week, many of the guests of " .. brothel .. " will not get through.")
    end
end

--- The city hall (not hostile): a councillor asks for a gift for the repair of the old bridge.
function Bridge()
    Dialog("A councillor calls on you with a list of subscribers for the repair of the old bridge. The good " ..
            "citizens of the town are on it, with their gifts beside their names. He looks at you expectantly.")
    local options = {}
    for _, gift in ipairs(BRIDGE_GIFTS) do
        if wm.GetPlayerGold() >= gift.gold then
            table.insert(options, { key = gift, label = "Give " .. gift.gold .. " gold" ..
                    wm.AudienceEffect("city hall", gift.points) })
        end
    end
    table.insert(options, { key = "none", label = "Give nothing" })
    local gift = ChooseOrWait(options)
    if gift == "wait" then
        return
    elseif gift == "none" then
        wm.TownEventRefused()
        Dialog("He folds the list away. \"I see. Good day.\" Your name will not be on it, and the council will notice.")
    else
        wm.TakePlayerGold(gift.gold)
        Favour("city hall", gift.points, "a gift for the bridge")
        Dialog("Your name goes on the list, near the top. The councillor thanks you warmly.")
    end
end

--- The city hall (not hostile): a rich house may pay for a public building and is free of the profit tax for a while.
function Works()
    local price = wm.AudiencePrice(wm.TownEventGold())
    local weeks = wm.PublicWorksWeeks()
    Dialog("The mayor's secretary spreads a plan on your desk: a new market hall for the town. \"The city takes its " ..
            "share of your profit every week, and spends it slowly. Pay for the hall yourself, " .. price ..
            " gold, and the council will not tax your profit for " .. weeks .. " weeks. Your name goes above the door.\"")
    local options = {}
    if wm.GetPlayerGold() >= price then
        table.insert(options, { key = "pay", label = "Pay for the hall (" .. price .. " gold)" ..
                wm.AudienceEffect("city hall", WORKS_PAID) })
    end
    table.insert(options, { key = "refuse", label = "\"I pay my taxes. That is enough.\"" })
    local key = ChooseOrWait(options)
    if key == "pay" then
        wm.TakePlayerGold(price)
        wm.PublicWorksPaid()
        Favour("city hall", WORKS_PAID, "the market hall you paid for")
        Dialog("The secretary bows deeper than he did when he came. The first stones are laid before the week is over.")
    elseif key == "refuse" then
        wm.TownEventRefused()
        Dialog("He rolls up the plan. \"Then the tax collector will keep calling. Good day.\"")
    end
end

--- The city hall (hostile): the tax collector finds the books in disorder.
function Taxes()
    local fine = wm.TownEventGold()
    local bribe = round10(fine / 4)
    local chance = wm.TownEventChance()
    Dialog("The city's tax collector goes through your books with a sour face. \"These books are a disgrace. I " ..
            "count " .. fine .. " gold of taxes you owe the city.\"")
    local options = { { key = "pay", label = "Pay the " .. fine .. " gold" } }
    if wm.GetPlayerGold() >= bribe then
        table.insert(options, { key = "bribe", label = "Slip him " .. bribe .. " gold (" .. chance ..
                "% he takes it)" })
    end
    local key = Choose(options)
    if key == "bribe" then
        wm.TakePlayerGold(bribe)
        if wm.Percent(chance) then
            Dialog("He weighs the purse in his hand and closes the books. \"I see now that I miscounted.\"")
            return
        end
        wm.ChangeFaction("city hall", TAX_CAUGHT, "bribing a tax collector")
        wm.AddSuspicion(TAX_CAUGHT_SUSPICION, "bribing a tax collector")
        Dialog("He takes the purse, and writes it down. \"An attempt to bribe an official of the city. The council " ..
                "will hear of it. And the taxes are still owed.\"")
    end
    local gold = wm.GetPlayerGold()
    if gold >= fine then
        wm.TakePlayerGold(fine)
        Dialog("You pay the " .. fine .. " gold.")
    else
        if gold > 0 then
            wm.TakePlayerGold(gold)
        end
        wm.ChangeFaction("city hall", TAX_UNPAID, "unpaid taxes")
        Dialog("You cannot pay it all. He takes the " .. math.max(gold, 0) .. " gold you have and leaves, " ..
                "promising that the council will hear of the rest.")
    end
end

--- The nobility (favourable): a countess invites the girl to her ball.
---@param girl wm.Girl
function Ball(girl)
    local price = wm.TownEventGold()
    local text = "A countess invites ${name} to her ball at the palace. \"All the town will be there, and I hear " ..
            "she is a delight.\""
    if price > 0 then
        text = text .. " ${name} has no gown fit for court; a Noble Gown costs " .. price .. " gold."
    end
    Dialog(text)
    local options = {}
    if price == 0 then
        table.insert(options, { key = "send", label = "Send her to the ball" })
    elseif wm.GetPlayerGold() >= price then
        table.insert(options, { key = "send", label = "Buy her the gown and send her (" .. price .. " gold)" })
    end
    table.insert(options, { key = "decline", label = "Decline politely" })
    if Choose(options) == "decline" then
        Dialog("The countess will find another belle for her ball.")
        return
    end
    if price > 0 then
        wm.TakePlayerGold(price)
        girl:give_item("Noble Gown")
    end
    girl:tiredness(BALL_TIREDNESS)
    local outcome = wm.BallOutcome(girl)
    if outcome == 2 then
        wm.ChangeFaction("nobility", BALL_BELLE.nobility, "a ball at court")
        girl:fame(BALL_BELLE.fame)
        Dialog("${name} is the belle of the ball. The nobility talks of her for days, and of your house.")
    elseif outcome == 1 then
        wm.ChangeFaction("nobility", BALL_PLEASANT.nobility, "a ball at court")
        girl:fame(BALL_PLEASANT.fame)
        Dialog("${name} spends a pleasant evening at the ball, and leaves a good impression.")
    else
        wm.ChangeFaction("nobility", BALL_FAUX_PAS, "a faux pas at court")
        Dialog("${name} does not know how to behave at court. The countess is embarrassed, and the court laughs.")
    end
end

--- The nobility (not favourable): a nobleman complains of a rough guest.
function Guest()
    local brothel = wm.TownEventBrothel()
    Dialog("A stiff old lord calls on you. Another guest of " .. brothel .. " pushed him aside on the stairs " ..
            "and laughed at him. The guest is a guildmaster of the merchants, with a full purse and friends at the " ..
            "city hall.")
    local key = ChooseOrWait({
        { key = "out", label = "Throw the guildmaster out for good" .. wm.AudienceEffect("nobility", GUEST_OUT_NOBILITY) ..
                wm.AudienceEffect("city hall", GUEST_OUT_CITY_HALL) },
        { key = "nothing", label = "Do nothing" },
    })
    if key == "out" then
        Favour("nobility", GUEST_OUT_NOBILITY, "you took a lord's side")
        Favour("city hall", GUEST_OUT_CITY_HALL, "a guildmaster thrown out")
        Dialog("The guildmaster is shown the door. The lord is satisfied; the guildmaster's friends at the city " ..
                "hall are not.")
    elseif key == "nothing" then
        wm.TownEventRefused()
        Dialog("You shrug. The lord will tell his friends what kind of house you keep.")
    end
end

--- The church (hostile): a preacher preaches in front of the busiest brothel.
function Preacher()
    local brothel = wm.TownEventBrothel()
    Dialog("A preacher stands on a barrel in front of " .. brothel .. " and thunders against sin. The customers " ..
            "hurry past with their hats pulled low.")
    local options = {}
    if wm.GetPlayerGold() >= PREACHER_GIFT then
        table.insert(options, { key = "gift", label = "Give the temple " .. PREACHER_GIFT .. " gold to call him off" })
    end
    if wm.PlayerGangs() > 0 then
        table.insert(options, { key = "gang", label = "Send a gang to chase him away" })
    end
    table.insert(options, { key = "nothing", label = "Let him preach" })
    local key = Choose(options)
    if key == "gift" then
        wm.TakePlayerGold(PREACHER_GIFT)
        wm.ChangeFaction("church", PREACHER_GIFT_POINTS, "donations to the temple")
        Dialog("The next morning, the barrel is gone.")
    elseif key == "gang" then
        wm.ChangeFaction("church", PREACHER_GANG, "your gang beat a preacher")
        wm.AddSuspicion(PREACHER_GANG_SUSPICION, "attacking a preacher")
        Dialog("Your men drag him off his barrel and send him running. The whole street saw it, and so will the " ..
                "guard and the temple.")
    else
        wm.KeepCustomersAway(PREACHER_AWAY, "A preacher thunders in front of " .. brothel)
        Dialog("He preaches on. Next week, some of the guests of " .. brothel .. " will stay away.")
    end
end

--- The church (not hostile): a priest asks the player to set an unhappy slave free.
---@param girl wm.Girl
function Priest(girl)
    Dialog("A priest of the temple asks to see you. \"${name} weeps at her window every night; I heard her from " ..
            "the street. Set her free, and the church will not forget it.\"")
    local key = ChooseOrWait({
        { key = "free", label = "Set " .. girl:firstname() .. " free" .. wm.AudienceEffect("church", PRIEST_FREED) },
        { key = "refuse", label = "Send the priest away" },
    })
    if key == "free" then
        girl:set_free()
        Favour("church", PRIEST_FREED, "a slave set free at the church's request")
        Dialog("${name} cannot believe it at first. The priest blesses her, and your house.")
    elseif key == "refuse" then
        wm.TownEventRefused()
        Dialog("\"Then I will pray for her,\" he says, \"and for you.\"")
    end
end
