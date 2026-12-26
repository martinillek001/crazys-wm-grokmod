--- Women ask for work at a house of the player where the girls are content and live well (see Applicants.h). The game
--- picks the house and the women and prepares the words; the player looks at them and takes one on, or none.

function Ask()
    while true do
        local options = {}
        for i = 1, wm.ApplicantCount() do
            options[i] = wm.ApplicantLabel(i)
        end
        table.insert(options, "Take none of them on")
        local girl = ChoiceBox(wm.ApplicantIntro(), table.unpack(options)) + 1
        if girl > wm.ApplicantCount() then
            wm.ShowApplicant(0)
            wm.SendApplicantsAway()
            return
        end
        wm.ShowApplicant(girl)
        local answer = ChoiceBox(wm.ApplicantDetails(girl), "Take her on", "Look at the others")
        if answer == 0 then
            Dialog(wm.TakeApplicant(girl))
            wm.ShowApplicant(0)
            return
        end
    end
end
