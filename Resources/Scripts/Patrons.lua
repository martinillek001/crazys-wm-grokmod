--- Stage 3b: the noble patrons. A noble wants a girl for himself; the player says yes or no. Later the patron wants
--- something for her (a ball at court, a better room) or offers to buy her out. The game prepares the words and does
--- what the answer means; see Patrons.h.

local function Ask()
    Dialog(wm.PatronText())
    local choice = ChoiceBox("", wm.PatronYes(), wm.PatronNo())
    local result = wm.PatronAnswer(choice == 0 and 1 or 0)
    if result ~= "" then
        Dialog(result)
    end
end

---@param girl wm.Girl
function Offer(girl)
    Ask()
end

---@param girl wm.Girl
function Demand(girl)
    Ask()
end
