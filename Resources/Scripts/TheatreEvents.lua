--- Stage 4c: the incidents of the theatre. After a week the theatre played, the critic may review its premiere, a
--- crystal may crack over the stage, an admirer may want an actress, or an actress may want the lead. The game
--- prepares the incident, its words and its options, and does what the player's answer means; see TheatreIncidents.h.

function Incident(girl)
    local text = wm.TheatreIncidentText()
    if text == "" then
        return
    end
    Dialog(text)
    local options = {}
    for i = 1, wm.TheatreIncidentOptions() do
        options[i] = wm.TheatreIncidentOption(i - 1)
    end
    local choice = 0
    if #options > 0 then
        choice = ChoiceBox("", table.unpack(options))
    end
    local result = wm.TheatreIncidentAnswer(choice)
    if result ~= "" then
        Dialog(result)
    end
end
