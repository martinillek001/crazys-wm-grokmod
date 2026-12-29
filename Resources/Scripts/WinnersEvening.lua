--- Stage 7 of the arena: a fighter of the player has won the big tournament. She gives an evening in one of his brothels,
--- or she rests. The game prepares the words and does what the answer means; see WinnersEvening.h.

function Ask()
    local text = wm.WinnersEveningText()
    if text == "" then
        return
    end
    Dialog(text)
    local options = {}
    for i = 1, wm.WinnersEveningOptions() do
        options[i] = wm.WinnersEveningOption(i - 1)
    end
    local result = wm.WinnersEveningAnswer(ChoiceBox("", table.unpack(options)))
    if result ~= "" then
        Dialog(result)
    end
end
