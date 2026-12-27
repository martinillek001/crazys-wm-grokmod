--- The audiences: somebody who waited in the player's house talks to him (see Audience.h). The game prepares the words
--- and the options of the guests this script is for (a woman who seeks protection, a runaway slave, a lord with a
--- commission, the envoy of a rival, a gift of the nobility) and does what the player's answer means.

function Talk()
    local text = wm.AudienceText()
    if text == "" then
        return
    end
    wm.ShowGuest(1)
    local options = {}
    for i = 1, wm.AudienceOptions() do
        options[i] = wm.AudienceOption(i - 1)
    end
    local result = wm.AudienceAnswer(ChoiceBox(text, table.unpack(options)))
    if result ~= "" then
        Dialog(result)
    end
    wm.ShowGuest(0)
end
