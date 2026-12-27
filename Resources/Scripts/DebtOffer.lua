--- Stage 2c: women who are offered to the player as debt slaves. A debt slave is a slave by law: she has papers, and
--- the guard cannot take her away. She comes in already made a slave; if the player says no, she is gone.

--- A debtor the moneylender lent the player's savings to could not pay. Instead of the lost gold, the moneylender offers
--- a woman of the debtor's family.
---@param girl wm.Girl
function FromMoneylender(girl)
    Dialog("The moneylender's clerk brings a young woman, " .. girl:name() .. ", with her hands bound. " ..
            "\"Her father borrowed your savings and cannot pay them back. The law gives her to the lender in place of " ..
            "the gold. My employer thought you might want her instead of nothing.\"")
    local choice = ChoiceBox("", "\"I'll take her.\"", "\"Keep her. I want my gold, not his daughter.\"")
    if choice == 0 then
        Dialog(girl:name() .. " looks at the floor while the clerk hands you her papers. She is your debt slave now.")
        wm.AcquireGirl(girl)
    else
        Dialog("The clerk shrugs and leads her away. Your gold is gone either way.")
    end
end

--- A woman lost more than she has at the player's casino and offers herself as a debt slave if he pays what she owes.
--- She waits in the player's house (see Audience.h).
---@param girl wm.Girl
function FromCasino(girl)
    local debt = wm.AudiencePrice(wm.SlavePrice(girl))
    wm.ShowGuest(1)
    Dialog(girl:name() .. " lost everything at your tables, and then " .. debt .. " gold more that she does " ..
            "not have. Your people at the casino brought her to you." .. wm.AudienceNote())
    Dialog("\"Please,\" she says. \"They will throw me into the debtors' prison. Pay what I owe, and I will sign " ..
            "myself over to you. I will work it off, however you want.\"")
    local choice = ChoiceBox("", "\"I pay the " .. debt .. " gold, and you are mine.\"", "\"The guard can have her.\"",
            "Let me think about it")
    if choice == 2 then
        wm.ThinkAboutIt()
    elseif choice == 0 then
        if wm.GetPlayerGold() >= debt then
            wm.TakePlayerGold(debt)
            Dialog("You pay the house what she owes. " .. girl:name() .. " signs the contract with a shaking hand. " ..
                    "She is your debt slave now.")
            wm.AcquireGirl(girl)
        else
            Dialog("You do not have " .. debt .. " gold. The guard takes her away.")
        end
    else
        Dialog("She is still crying when the guard takes her away.")
    end
    wm.ShowGuest(0)
end
