--- Stage 2c: the court. A raid at high suspicion that found slaves without papers, or signs of torture of the last
--- weeks, ends here. The player chooses how to get out of it; whatever he chooses, the guard leaves him alone for a
--- while afterwards (the suspicion falls to 20).
function Court()
    local fine = wm.CourtFine()
    local scapegoat = wm.CourtScapegoat()
    local chance = wm.JudgeBribeChance()
    Dialog("The guard captain's report lies on the judge's table. \"Slaves without papers, girls with the marks of " ..
            "the whip. The town has had enough of it.\"")
    Dialog("The judge looks at you over his spectacles. \"The fine is " .. fine .. " gold. Unless you have " ..
            "something else to offer the court.\"")
    local options = { "\"I will pay the fine of " .. fine .. " gold.\"" }
    local actions = { 0 }
    if scapegoat ~= "" then
        table.insert(options, "\"It was " .. scapegoat .. ". Take her.\" (she goes to prison; the " ..
                "church, the nobility and the city hall will think less of you)")
        table.insert(actions, 1)
    end
    table.insert(options, "Slip the judge " .. math.floor(fine / 2) .. " gold (" .. chance .. "% he looks away)")
    table.insert(actions, 2)
    local choice = ChoiceBox("", table.unpack(options))
    Dialog(wm.CourtSentence(actions[choice + 1]))
end
