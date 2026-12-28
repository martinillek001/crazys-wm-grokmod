-- Your own lesson: you teach her one of the sex skills yourself. It costs another interaction beside the talk, and you
-- have time for five lessons a week and one for each girl. The rules are in Household.h.

---@param girl wm.Girl
function PersonalLesson(girl)
    local why_not = girl:lesson_refusal()
    if why_not ~= "" then
        Dialog("You cannot give ${firstname} a lesson: " .. why_not .. ".")
        return girl:trigger("girl:interact:brothel")
    end

    local lessons = girl:lesson_skills()
    local options = {}
    for i, lesson in ipairs(lessons) do
        local risky = lesson.skill == wm.SKILLS.NORMALSEX or lesson.skill == wm.SKILLS.GROUP
        options[i] = risky and PregnancyRisk(girl, lesson.text) or lesson.text
    end
    table.insert(options, "Go Back")
    local choice = ChoiceBox("What do you teach ${firstname}? The lesson costs one more interaction.", table.unpack(options))
    if choice >= #lessons then
        return girl:trigger("girl:interact:brothel")
    end

    local activity = wm.ACTIVITIES.FUCKING
    local skill = lessons[choice + 1].skill
    if skill == wm.SKILLS.STRIP or skill == wm.SKILLS.PERFORMANCE then
        activity = wm.ACTIVITIES.TEASING
    end
    if not girl:obey_check(activity) then
        Dialog("She does not want a lesson from you.")
        return girl:trigger("girl:refuse")
    end

    wm.UpdateImage(LessonImage(skill))
    local gained = girl:give_lesson(skill)
    Dialog("You take your time for ${firstname}, show her what she does wrong, and let her try again. " ..
           lessons[choice + 1].name .. " +" .. gained .. ".")
    if skill == wm.SKILLS.NORMALSEX or skill == wm.SKILLS.GROUP then
        PlayerFucksGirlUpdate(girl)
    end
end

function LessonImage(skill)
    local images = {
        [wm.SKILLS.NORMALSEX] = wm.IMG.SEX,
        [wm.SKILLS.ANAL] = wm.IMG.ANAL,
        [wm.SKILLS.BDSM] = wm.IMG.BDSM,
        [wm.SKILLS.FOOTJOB] = wm.IMG.FOOT,
        [wm.SKILLS.HANDJOB] = wm.IMG.HAND,
        [wm.SKILLS.LESBIAN] = wm.IMG.LESBIAN,
        [wm.SKILLS.TITTYSEX] = wm.IMG.TITTY,
        [wm.SKILLS.ORALSEX] = wm.IMG.ORAL,
        [wm.SKILLS.GROUP] = wm.IMG.GROUP,
        [wm.SKILLS.STRIP] = wm.IMG.STRIP,
    }
    return images[skill] or wm.IMG.PROFILE
end
