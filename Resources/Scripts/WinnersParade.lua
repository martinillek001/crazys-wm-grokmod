--- Stage 8 of the arena: a fighter of the player has won the big tournament, and the town carries her through the streets.
--- The player chooses the district. The game prepares the words and does what the answer means; see Parade.h.

function Ask()
    local text = wm.WinnersParadeText()
    if text == "" then
        return
    end
    Dialog(text)
    local options = {}
    for i = 1, wm.WinnersParadeOptions() do
        options[i] = wm.WinnersParadeOption(i - 1)
    end
    local result = wm.WinnersParadeAnswer(ChoiceBox("", table.unpack(options)))
    if result ~= "" then
        Dialog(result)
    end
end
