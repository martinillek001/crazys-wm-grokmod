--- A woman asks for work at a house of the player where the girls are happy and live well (see Applicants.h). The game
--- picks the house and the woman and prepares the words; the player takes her on or not.

function Ask()
    wm.ShowApplicant(1)
    local choice = ChoiceBox(wm.ApplicantText(), "Take her on", "Send her away")
    local result = wm.ApplicantAnswer(choice == 0 and 1 or 0)
    if result ~= "" then
        Dialog(result)
    end
    wm.ShowApplicant(0)
end
