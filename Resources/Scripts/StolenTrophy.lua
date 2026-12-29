--- Stage 8 of the arena: thieves took a trophy of the player while the guard watched the big tournament. He buys it back,
--- sends a gang or lets it go. The game prepares the words and does what the answer means; see TournamentWeek.h.

function Ask()
    local text = wm.StolenTrophyText()
    if text == "" then
        return
    end
    Dialog(text)
    local options = {}
    for i = 1, wm.StolenTrophyOptions() do
        options[i] = wm.StolenTrophyOption(i - 1)
    end
    local result = wm.StolenTrophyAnswer(ChoiceBox("", table.unpack(options)))
    if result ~= "" then
        Dialog(result)
    end
end
