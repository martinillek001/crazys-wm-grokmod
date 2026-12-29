--- Stage 7 of the arena: before the big tournament a noble wants to put a large sum on one of the fighters, in the
--- player's casino. The game prepares the words and does what the answer means; see ArenaBets.h.

function Ask()
    local text = wm.ArenaBetText()
    if text == "" then
        return
    end
    Dialog(text)
    local choice = ChoiceBox("", wm.ArenaBetYes(), wm.ArenaBetNo())
    local result = wm.ArenaBetAnswer(choice == 0 and 1 or 0)
    if result ~= "" then
        Dialog(result)
    end
end
