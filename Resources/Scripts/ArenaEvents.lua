--- Stage 8 of the arena: a preacher stands in front of it, or a countess wants a fight at her ball. Both are events of the
--- town (TownEvents.h). The game prepares the words and does what the answer means; see ArenaEvents.h.

function Ask()
    local text = wm.ArenaEventText()
    if text == "" then
        return
    end
    Dialog(text)
    local options = {}
    for i = 1, wm.ArenaEventOptions() do
        options[i] = wm.ArenaEventOption(i - 1)
    end
    local result = wm.ArenaEventAnswer(ChoiceBox("", table.unpack(options)))
    if result ~= "" then
        Dialog(result)
    end
end
