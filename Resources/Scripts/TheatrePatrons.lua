--- Stage 4b: the patrons of the theatre. A patron who saw a play offers to support the theatre, or a patron who loves
--- it invites his protégée to a private evening; the player says yes or no. The game prepares the words and does what
--- the answer means; see TheatrePatrons.h.

function Ask()
    local text = wm.TheatrePatronText()
    if text == "" then
        return
    end
    Dialog(text)
    local choice = ChoiceBox("", wm.TheatrePatronYes(), wm.TheatrePatronNo())
    local result = wm.TheatrePatronAnswer(choice == 0 and 1 or 0)
    if result ~= "" then
        Dialog(result)
    end
end
