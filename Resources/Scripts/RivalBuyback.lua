--- Stage 5c: a cautious rival offers gold for a girl it lost to you, instead of sending its men for her. The player
--- sells her back or keeps her. The game prepares the words and does what the answer means; see Poaching.h.

function Ask()
    local text = wm.RivalBuybackText()
    if text == "" then
        return
    end
    Dialog(text)
    local choice = ChoiceBox("", "Sell her back", "Keep her")
    local result = wm.RivalBuybackAnswer(choice == 0 and 1 or 0)
    if result ~= "" then
        Dialog(result)
    end
end
