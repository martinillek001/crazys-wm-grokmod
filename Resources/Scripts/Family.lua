-- You and her: your favourite, your wedding and your divorce, and a slave who leaves with honours. The rules are in
-- Family.h. The evening itself is in PrivateChambers.lua.

---@param girl wm.Girl
function YouAndHer(girl)
    local options = {}
    local actions = {}
    -- with a reason why not, the option says so and leads nowhere
    local function option(text, why_not, action)
        table.insert(options, text .. (why_not == "" and "" or " (" .. why_not .. ")"))
        table.insert(actions, why_not == "" and action or YouAndHer)
    end

    if not girl:is_your_daughter() then
        if girl:is_favourite() then
            option("Tell her that she is not your favourite any more", "", EndFavourite)
        else
            option("Make her your favourite", girl:favourite_refusal(), MakeFavourite)
        end
        if girl:is_your_wife() then
            option("Divorce her", "", Divorce)
        else
            option("Ask her to marry you", girl:wedding_refusal(), Propose)
        end
    end
    if girl:is_slave() then
        option("Set her free for her long service", girl:release_refusal(), Release)
    end
    option("Go Back", "", function() return girl:trigger("girl:interact:brothel") end)

    local evenings = girl:evenings()
    local text = "You and ${firstname} have spent " .. (evenings == 0 and "no evening" or evenings == 1 and "one evening"
            or evenings .. " evenings") .. " together."
    local choice = ChoiceBox(text, table.unpack(options))
    return actions[choice + 1](girl)
end

---@param girl wm.Girl
function MakeFavourite(girl)
    local before = wm.FavouriteName()
    local text = "Your favourite has the best room of your house. The others who love you may be jealous."
    if before ~= "" then
        text = text .. " It is " .. before .. "'s room now, and to lose it will hurt her."
    end
    if ChoiceBox(text, PregnancyRisk(girl, "Give ${firstname} the best room"), "Not now") ~= 0 then
        return YouAndHer(girl)
    end
    girl:make_favourite()
    wm.UpdateImage(wm.IMG.BED)
    Dialog("${firstname} looks at the big bed, at the view, and at you. \"All this is mine?\" An evening with her costs you " ..
           "no more than the talk now.")
end

---@param girl wm.Girl
function EndFavourite(girl)
    if ChoiceBox("${firstname} goes back to the room she had before. It will hurt her.", "Tell her", "Not now") ~= 0 then
        return YouAndHer(girl)
    end
    girl:end_favourite()
    Dialog("She nods, takes her hairbrush from your table, and leaves without a word.")
end

---@param girl wm.Girl
function Propose(girl)
    local text = "${firstname} says yes with a chance of " .. girl:yes_chance() .. " %. It depends on her love and her " ..
            "spirit, on your reputation, on the church and on your evenings together. The wedding costs " ..
            wm.WeddingCost() .. " gold. " .. girl:wedding_effect()
    if ChoiceBox(text, "Ask her", "Not now") ~= 0 then
        return YouAndHer(girl)
    end
    if girl:propose() then
        wm.UpdateImage(wm.IMG.FORMAL)
        Dialog("\"Yes,\" says ${firstname}. A priest of the temple marries you, and half the quarter comes to look. " ..
               "She moves into the best room of your house.")
    else
        Dialog("${firstname} takes your hand and shakes her head. \"I like what we have. Do not ask me for more now.\"")
    end
end

---@param girl wm.Girl
function Divorce(girl)
    local text = "${firstname} takes a tenth of your gold and your savings, " .. wm.DivorceShare() .. " gold, and leaves you at " ..
            "the end of the week. The church does not like it."
    if ChoiceBox(text, "Divorce her", "Stay married") ~= 0 then
        return YouAndHer(girl)
    end
    girl:divorce()
    Dialog("She takes off the ring and puts it on the table. \"Then I will pack.\"")
end

---@param girl wm.Girl
function Release(girl)
    local options = { "Set her free and ask her to stay" }
    if wm.GetPlayerGold() >= wm.FarewellGold() then
        table.insert(options, "Set her free and let her go with " .. wm.FarewellGold() .. " gold")
    end
    table.insert(options, "Not now")
    local choice = ChoiceBox("${firstname} has served you for " .. girl:weeks_with_you() .. " weeks. The church likes it when " ..
            "you set a slave free, and your other slaves see that service is rewarded.", table.unpack(options))
    if choice == #options - 1 then
        return YouAndHer(girl)
    end
    local stays = girl:release(choice == 0)
    if choice == 0 and stays then
        Dialog("She reads the paper twice. \"I may go wherever I want? Then I want to stay here.\"")
    elseif choice == 0 then
        Dialog("She reads the paper twice and folds it carefully. \"Thank you. But I have dreamed of this door for too long.\" " ..
               "She leaves at the end of the week.")
    else
        Dialog("She weighs the purse in her hand and kisses you on the cheek. She leaves at the end of the week.")
    end
end
