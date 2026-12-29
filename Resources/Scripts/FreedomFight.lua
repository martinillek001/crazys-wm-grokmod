--- Stage 7 of the arena: a prisoner has won the six fights after which the player promised her freedom. He keeps his word
--- or breaks it. The game prepares the words and does what the answer means; see FreedomFight.h.

function Ask()
    local text = wm.FreedomFightText()
    while text ~= "" do
        Dialog(text)
        local options = {}
        for i = 1, wm.FreedomFightOptions() do
            options[i] = wm.FreedomFightOption(i - 1)
        end
        Dialog(wm.FreedomFightAnswer(ChoiceBox("", table.unpack(options))))
        -- several women can win their sixth fight in the same week
        text = wm.FreedomFightText()
    end
end
