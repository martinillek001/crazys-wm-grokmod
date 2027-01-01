/*
 * Copyright 2009-2023, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
 * who meet on http://pinkpetal.org
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "buildings/cBuilding.h"
#include "buildings/cDungeon.h"
#include "cScreenGirlDetails.h"
#include "interface/cWindowManager.h"
#include "cTariff.h"
#include "jobs/cJobManager.h"
#include "character/willingness.h"
#include "cGangs.h"
#include <cmath>
#include "Gladiators.h"
#include "IGame.h"
#include "CLog.h"
#include "traits/ITraitSpec.h"
#include "cGirlSheet.h"
#include "Establishment.h"
#include "Treatments.h"

extern bool g_AllTogle;

static std::stringstream ss;

cScreenGirlDetails::cScreenGirlDetails() : m_Sheet(std::make_unique<cGirlSheetView>())
{
}

cScreenGirlDetails::~cScreenGirlDetails() = default;

void cScreenGirlDetails::setup_callbacks()
{
    m_MainImageId = m_GirlImage_id;

    SetButtonHotKey(m_GalleryBtn_id, SDLK_SPACE);
    SetButtonCallback(m_DayBtn_id, [this]( ) { set_shift(SHIFT_DAY); });
    SetButtonCallback(m_NightBtn_id, [this]( ) { set_shift(SHIFT_NIGHT); });

    SetButtonCallback(m_NextBtn_id, [this]( ) { NextGirl(); });
    SetButtonCallback(m_PrevBtn_id, [this]( ) { PrevGirl(); });
    SetButtonHotKey(m_PrevBtn_id, SDLK_A);
    SetButtonHotKey(m_NextBtn_id, SDLK_D);

    SetButtonCallback(m_InteractBtn_id, [this]( ) { do_interaction(); });
    SetButtonCallback(m_SendDungeonBtn_id, [this]( ) { send_to_dungeon(); });
    SetButtonCallback(m_ReleaseDungeonBtn_id, [this]( ) { release_from_dungeon(); });
    SetButtonCallback(m_TakeGoldBtn_id, [this]( ) { take_gold(*m_SelectedGirl); });
    SetButtonCallback(m_TreatmentBtn_id, [this]( ) { choose_treatment(); });
    SetButtonCallback(m_ArenaBtn_id, [this]( ) { choose_fight(); });
    // the sheet's tabs and the S key turn its pages
    SetButtonCallback(m_MoreBtn_id, [this]( ) { m_Sheet->NextPage(); });
    SetButtonCallback(m_InventoryBtn_id, [this]( ) {
        if (m_SelectedGirl)
        {
            if (m_SelectedGirl->is_dead()) return;
            g_AllTogle = true;
            push_window("Item Management");
            return;
        }
    });

    SetListBoxSelectionCallback(m_TraitList_id, [this](int selection){
        EditTextItem((selection != -1 ? m_TraitInfoCache.at(selection).trait->desc() : ""), m_TraitDescription_id);
    });
    SetListBoxSelectionCallback(m_JobTypeList_id, [this](int selection){
        RefreshJobList();
    });
    SetListBoxSelectionCallback(m_JobList_id, [this](int selection){
        if (selection != -1) { on_select_job(selection, is_ctrl_held());  }
    });

    SetCheckBoxCallback(m_UseAntiPregToggle_id, [this](int on) {
        m_SelectedGirl->m_UseAntiPreg = on;
    });
    SetCheckBoxCallback(m_ForcedWorkToggle_id, [this](int on) {
        // a slave works even against her will, and loses happiness for it
        m_SelectedGirl->m_ForcedToWork = on;
        RefreshJobList();
    });

    SetSliderCallback(m_HousePercSlider_id, [this](int value) { set_house_percentage(value); });
    SetSliderCallback(m_AccomSlider_id, [this](int value) { set_accomodation(value); });
}

void cScreenGirlDetails::init(bool back)
{
    m_Refresh = false;
    m_SelectedGirl = selected_girl();
    if(!m_SelectedGirl) {
        pop_window();
        return;
    }
    m_TraitInfoCache = m_SelectedGirl->get_trait_info();
    Focused();

    if (m_SelectedGirl->is_dead())
    {
        // `J` instead of removing dead girls from the list which breaks the game, just skip past her in the list.
        NextGirl();                                // `J` currently this prevents scrolling backwards past her - need to fix that.
        //        selected_girl = remove_selected_girl();
        if (m_SelectedGirl == nullptr || m_SelectedGirl->is_dead())
        {
            pop_window();
            return;
        }
    }

    int job = m_SelectedGirl->get_job(m_EditNightShift);

    EditTextItem(m_SelectedGirl->FullName(), m_GirlName_id);

    // the sheet takes the place of the detail text; its tabs take the place of "More Details"
    HideWidget(m_GirlDescription_id, true);
    HideWidget(m_MoreBtn_id, true);
    refresh_sheet();

    /// TODO when do we reset the image?
    if(!back && m_SelectedGirl) {
        PrepareImage(m_MainImageId, *m_SelectedGirl, EImageBaseType::PROFILE);
    }

    SliderRange(m_HousePercSlider_id, 0, 100, m_SelectedGirl->house(), 10);
    show_house_percentage();

    ClearListBox(m_JobTypeList_id);

    // `J` Replacing accom buttons with slider
    if (m_AccomSlider_id != -1)
    {
        SliderRange(m_AccomSlider_id, 0, 9, m_SelectedGirl->m_AccLevel, 1);
        SliderMarker(m_AccomSlider_id, cGirls::PreferredAccom(*m_SelectedGirl));
    }
    update_accommodation_text();
    DisableWidget(m_InteractBtn_id, (g_Game->GetTalkCount() <= 0));
    if (m_InteractCount_id >= 0)
    {
        ss.str(""); ss << "Interactions Left: ";
        if (g_Game->allow_cheats()) ss << "Infinite Cheat";
        else if (g_Game->GetTalkCount() <= 0) ss << "0 (buy more in your office)";
        else ss << g_Game->GetTalkCount();
        EditTextItem(ss.str(), m_InteractCount_id);
    }
    DisableWidget(m_TreatmentBtn_id, !m_SelectedGirl->m_Building);
    HideWidget(m_ArenaBtn_id, !m_SelectedGirl->m_Building || m_SelectedGirl->m_Building->type() != BuildingType::ARENA);
    DisableWidget(m_TakeGoldBtn_id, (m_SelectedGirl->m_Money <= 0));
    SetCheckBox(m_UseAntiPregToggle_id, (m_SelectedGirl->m_UseAntiPreg));
    SetCheckBox(m_ForcedWorkToggle_id, willingness::is_forced(*m_SelectedGirl));
    DisableWidget(m_ForcedWorkToggle_id, !willingness::can_be_forced(*m_SelectedGirl));

    cBuilding* pBuilding = m_SelectedGirl->m_Building;
    HideWidget(m_ReleaseDungeonBtn_id, m_SelectedGirl->m_DayJob != JOB_INDUNGEON);
    HideWidget(m_SendDungeonBtn_id, m_SelectedGirl->m_DayJob == JOB_INDUNGEON);

    ClearListBox(m_JobList_id);
    bool HideDNButtons = false;

    if(m_SelectedGirl->m_DayJob == JOB_INDUNGEON)
    {  // if in dungeon, effectively disable job lists
        HideDNButtons = true;
        ClearListBox(m_JobList_id);
        AddToListBox(m_JobTypeList_id, -1, "Languishing in dungeon");
        SetSelectedItemInList(m_JobTypeList_id, 0, false);
    } else if (treatments::is_treatment(m_SelectedGirl->m_DayJob)) {
        // her work waits until she is done; the Treatment button takes her out
        HideDNButtons = true;
        AddToListBox(m_JobTypeList_id, -1, "In treatment: " + g_Game->job_manager().get_job_name(m_SelectedGirl->m_DayJob));
        SetSelectedItemInList(m_JobTypeList_id, 0, false);
    } else if(pBuilding) {
        std::vector<EJobFilter> jobfilters;
        switch (pBuilding->type()) {
            case BuildingType::ARENA:
                jobfilters.push_back(JOBFILTER_ARENASTAFF);
                jobfilters.push_back(JOBFILTER_ARENA);
                break;
            case BuildingType::SCHOOL:
                jobfilters.push_back(JOBFILTER_SCHOOL);
                break;
            case BuildingType::WORKSHOP:
                jobfilters.push_back(JOBFILTER_WORKSHOP);
                break;
            case BuildingType::CLINIC:
                jobfilters.push_back(JOBFILTER_CLINICSTAFF);
                break;
            case BuildingType::CASINO:
                jobfilters.push_back(JOBFILTER_CASINO);
                break;
            case BuildingType::HOUSE:
                jobfilters.push_back(JOBFILTER_HOUSE);
                jobfilters.push_back(JOBFILTER_HOUSETTRAINING);
                break;
            case BuildingType::FARM:
                jobfilters.push_back(JOBFILTER_FARMSTAFF);
                jobfilters.push_back(JOBFILTER_LABORERS);
                break;
            case BuildingType::BROTHEL:
                jobfilters.push_back(JOBFILTER_GENERAL);
                jobfilters.push_back(JOBFILTER_BROTHEL);
                break;
            case BuildingType::THEATRE:
                jobfilters.push_back(JOBFILTER_THEATRE);
                break;
        }

        for(auto& f : jobfilters) {
            AddToListBox(m_JobTypeList_id, f, g_Game->job_manager().JobFilters[f].Name);
        }
        RefreshJobList();
        for(auto& f : jobfilters) {
            if (g_Game->job_manager().job_filter(f, (JOBS)job))
                SetSelectedItemInList(m_JobTypeList_id, f);
        }
    }

    HideWidget(m_DayBtn_id, HideDNButtons);
    HideWidget(m_NightBtn_id, HideDNButtons);
    if (!HideDNButtons)
    {
        DisableWidget(m_DayBtn_id, !m_EditNightShift);
        DisableWidget(m_NightBtn_id, m_EditNightShift);
    }

    ClearListBox(m_TraitList_id);
    for (int i = 0; i < m_TraitInfoCache.size(); ++i)
    {
        auto& trait = m_TraitInfoCache[i];
        if(!trait.active)
            continue;
        ss.str(""); ss << trait.trait->display_name();
        if (trait.remaining_time > 0) ss << "   (" << trait.remaining_time << ")";
        int color = COLOR_NEUTRAL2;
        if(trait.type == sTraitInfo::DYNAMIC) {
            color = COLOR_EMPHASIS;
        } else if (trait.type == sTraitInfo::INHERENT ) {
            color = COLOR_NEUTRAL;
        }
        AddToListBox(m_TraitList_id, i, ss.str(), color );
    }
    EditTextItem("", m_TraitDescription_id);
}

void cScreenGirlDetails::set_accomodation(int value)
{
    // stage R2: no better room than her building has; the slider goes back to the best one
    m_SelectedGirl->m_AccLevel = establishment::allowed_accommodation(*m_SelectedGirl, value);
    SliderRange(m_AccomSlider_id, 0, 9, m_SelectedGirl->m_AccLevel, 1);
    update_accommodation_text();
    init(true);
}

void cScreenGirlDetails::update_accommodation_text()
{
    if (m_AccomValue_id == -1) return;
    ss.str(""); ss << "Accommodation: " << cGirls::Accommodation(m_SelectedGirl->m_AccLevel);
    if (m_SelectedGirl->m_Building && m_SelectedGirl->m_AccLevel >= m_SelectedGirl->m_Building->max_accommodation() &&
        m_SelectedGirl->m_AccLevel < 9) {
        ss << " (best room)";
    }
    EditTextItem(ss.str(), m_AccomValue_id);
}

void cScreenGirlDetails::set_house_percentage(int value)
{
    m_SelectedGirl->house(value);
    // a girl he courted away from a rival holds him to the share he promised her: the slider goes back to it
    if (m_SelectedGirl->house() != value) SliderValue(m_HousePercSlider_id, m_SelectedGirl->house());
    show_house_percentage();
    refresh_sheet();                                    // Rebelliousness might have changed, so update details
}

void cScreenGirlDetails::show_house_percentage()
{
    ss.str("");
    // the promise shows beside her share, and as a mark on the slider (short, for the narrow 4:3 layout)
    if (m_SelectedGirl->house_promised()) {
        ss << "House: " << m_SelectedGirl->house() << "%, promised " << m_SelectedGirl->m_HousePromise << "%";
        SliderMarker(m_HousePercSlider_id, m_SelectedGirl->m_HousePromise);
    } else {
        ss << "House Percentage: " << m_SelectedGirl->house() << "%";
        SliderMarkerOff(m_HousePercSlider_id);
    }
    EditTextItem(ss.str(), m_HousePercValue_id);
}

void cScreenGirlDetails::on_select_job(int selection, bool fulltime)
{// `J` When modifying Jobs, search for "J-Change-Jobs"  :  found in >>
    JOBS old_job = m_SelectedGirl->get_job(m_EditNightShift);
    // handle special job requirements and assign - if HandleSpecialJobs returns true, the job assignment was modified or cancelled
    if (g_Game->job_manager().HandleSpecialJobs(*m_SelectedGirl, JOBS(selection), old_job, m_EditNightShift, fulltime))
    {
        selection = m_SelectedGirl->get_job(m_EditNightShift);
        SetSelectedItemInList(m_JobList_id, selection, false);
    }
    // refresh job worker counts for former job and current job
    if (old_job != selection)
    {
        std::stringstream text;
        text << g_Game->job_manager().get_job_name(old_job) << " (" << m_SelectedGirl->m_Building->num_girls_on_job((JOBS)old_job, m_EditNightShift) << ")";
        SetSelectedItemText(m_JobList_id, old_job, text.str());
        text.str("");
        text << g_Game->job_manager().get_job_name((JOBS)selection) << " (" << m_SelectedGirl->m_Building->num_girls_on_job((JOBS)selection, m_EditNightShift) << ")";
    }
    RefreshJobList();
}

void cScreenGirlDetails::release_from_dungeon()
{
    if (!m_SelectedGirl) return;
    cBuilding& current_brothel = active_building();
    if (current_brothel.free_rooms() <= 0)
    {
        push_notice("The building is full\nBuy a new one, get rid of some girls, or manage another building.", COLOR_WARNING);
    }
    else
    {
        auto tempGirl = g_Game->dungeon().RemoveGirl(m_SelectedGirl.get());
        current_brothel.add_girl(std::move(tempGirl));
    }
    init(true);
}

void cScreenGirlDetails::send_to_dungeon()
{
    if (!m_SelectedGirl) return;
    if(!m_SelectedGirl->m_Building) return;

    if(g_Game->dungeon().SendGirlToDungeon(m_SelectedGirl->m_Building->remove_girl(m_SelectedGirl.get()))) {
        // if this was successful
    } else {
        remove_from_cycle();
    }

    // cannot call init() directly, because we would enable the release button directly under the pressed mouse
    m_Refresh = true;
}

void cScreenGirlDetails::choose_treatment()
{
    if (!m_SelectedGirl) return;
    auto girl = m_SelectedGirl;

    if (treatments::is_treatment(girl->m_DayJob)) {
        const std::string name = g_Game->job_manager().get_job_name(girl->m_DayJob);
        const int done = girl->get_active_treatment() == girl->m_DayJob ? girl->get_treatment_progress() : 0;
        // the box is as wide as its question
        input_choice(girl->FullName() + ": " + name + ", " + std::to_string(done) + "% done",
                     {"Let her finish", "Take her out (what is done counts if she comes back for the same)"}, [this, girl](int choice) {
                         if (choice != 1) return;
                         treatments::take_home(*girl);
                         m_Refresh = true;
                     });
        return;
    }

    const std::string blocked = treatments::blocked(*girl);
    if (!blocked.empty()) {
        push_notice(blocked, COLOR_WARNING);
        return;
    }
    std::vector<JOBS> jobs;
    std::vector<std::string> options;
    std::string missing;
    for (const auto& offer : treatments::offers(*girl)) {
        if (offer.Possible) {
            jobs.push_back(offer.Job);
            options.push_back(offer.text());
        } else if (offer.StaffMissing && missing.find(offer.Reason) == std::string::npos) {
            missing += (missing.empty() ? "" : " ") + offer.Reason;
        }
    }
    if (!missing.empty()) missing = " " + missing;
    if (jobs.empty()) {
        push_notice("The clinic can do nothing for " + girl->FullName() + " now." + missing, COLOR_NEUTRAL);
        return;
    }
    options.emplace_back("Nothing");
    input_choice("Which treatment should " + girl->FullName() + " get? You pay when it starts." + missing,
                 std::move(options), [this, girl, jobs](int choice) {
                     if (choice < 0 || choice >= (int)jobs.size()) return;
                     treatments::send(*girl, jobs[choice]);
                     m_Refresh = true;
                 });
}

namespace {
    std::string capitalized(std::string text) {
        if (!text.empty()) text[0] = (char)std::toupper((unsigned char)text[0]);
        return text;
    }

    /// "Ice mage, strength 48 (now), strong against swordswoman, weak against fire mage"
    std::string style_text(const sGirl& girl, gladiators::EStyle style, const char* note)
    {
        std::string text = capitalized(gladiators::data(style).Name) + ", strength " +
                           std::to_string(std::lround(gladiators::strength(girl, style).total())) + note;
        for (const int points : {8, -8}) {
            std::string others;
            for (int j = 0; j < gladiators::NUM_STYLES; ++j) {
                if (gladiators::advantage(style, gladiators::EStyle(j)) != points) continue;
                others += (others.empty() ? "" : " and ") + std::string(gladiators::data(gladiators::EStyle(j)).Name);
            }
            if (!others.empty()) text += (points > 0 ? ", strong against " : ", weak against ") + others;
        }
        return text;
    }

    std::string second_style_text(const sGirl& girl)
    {
        const auto& her = girl.m_Gladiator;
        if (const auto second = gladiators::second_style(girl); second != gladiators::NO_STYLE) return gladiators::data(second).Name;
        if (her.Second < 0 || her.SecondWeeks <= 0) {
            return "none" + std::string(gladiators::experience(girl) < gladiators::SECOND_FROM
                                        ? ", from an experience of " + std::to_string(gladiators::SECOND_FROM) : "");
        }
        return "learns to be " + gladiators::with_article(gladiators::EStyle(her.Second)) + ", " + std::to_string(her.SecondWeeks) +
               (her.SecondWeeks == 1 ? " week left" : " weeks left");
    }
}

void cScreenGirlDetails::choose_fight()
{
    if (!m_SelectedGirl) return;
    const auto& girl = *m_SelectedGirl;
    const auto learns = girl.m_Gladiator.NewStyle >= 0
            ? ", and learns to be " + gladiators::with_article(gladiators::EStyle(girl.m_Gladiator.NewStyle)) : std::string();
    input_choice("How should " + girl.FullName() + " fight?",
                 {"Her style: " + std::string(gladiators::data(gladiators::style(girl)).Name) + learns,
                  "Her second style: " + second_style_text(girl),
                  "Her tactics: " + std::string(gladiators::tactics_text(girl.m_Gladiator.Tactics)),
                  "Leave it so"}, [this](int choice) {
                     if (choice == 0) choose_style();
                     if (choice == 1) choose_second_style();
                     if (choice == 2) choose_tactics();
                 });
}

void cScreenGirlDetails::choose_style()
{
    if (!m_SelectedGirl) return;
    auto girl = m_SelectedGirl;
    const auto hers = gladiators::style(*girl);
    std::vector<std::string> options;
    for (int i = 0; i < gladiators::NUM_STYLES; ++i) {
        const auto style = gladiators::EStyle(i);
        options.push_back(style_text(*girl, style, style == hers ? " (now)" : style == gladiators::second_style(*girl) ? " (her second)" : ""));
    }
    const bool learns = gladiators::experience(*girl) > 0;
    input_choice("In which style should " + girl->FullName() + " fight?" +
                 (learns ? " She learns another one in " + std::to_string(gladiators::LEARN_WEEKS) +
                           " weeks of fights or training, and fights in her own until then." : std::string()),
                 std::move(options), [this, girl](int choice) {
                     if (choice < 0 || choice >= gladiators::NUM_STYLES) return;
                     gladiators::choose_style(*girl, gladiators::EStyle(choice));
                     m_Refresh = true;
                 });
}

void cScreenGirlDetails::choose_second_style()
{
    if (!m_SelectedGirl) return;
    auto girl = m_SelectedGirl;
    if (gladiators::experience(*girl) < gladiators::SECOND_FROM) {
        push_notice(gladiators::why_not_second(*girl, gladiators::NO_STYLE), COLOR_WARNING);
        return;
    }
    std::vector<gladiators::EStyle> styles;
    std::vector<std::string> options, missing;
    for (int i = 0; i < gladiators::NUM_STYLES; ++i) {
        const auto style = gladiators::EStyle(i);
        if (style == gladiators::style(*girl)) continue;
        const std::string why = gladiators::why_not_second(*girl, style);
        if (!why.empty()) {
            if (std::find(missing.begin(), missing.end(), why) == missing.end()) missing.push_back(why);
            continue;
        }
        styles.push_back(style);
        options.push_back(style_text(*girl, style, style == girl->m_Gladiator.Second ? " (her second)" : ""));
    }
    std::string text;
    for (const auto& why : missing) text += " " + why;
    if (const auto second = gladiators::second_style(*girl); second != gladiators::NO_STYLE) {
        text += " She can have two styles, so she forgets how to fight as " + gladiators::with_article(second) + ".";
    }
    if (styles.empty()) {
        push_notice("Nobody can teach " + girl->FullName() + " a second style." + text, COLOR_WARNING);
        return;
    }
    options.emplace_back("Leave it so");
    input_choice("Which second style should " + girl->FullName() + " learn? It takes " + std::to_string(gladiators::SECOND_WEEKS) +
                 " weeks of fights or training. Then she takes the better of the two into each fight. A mage from the town costs " +
                 std::to_string(gladiators::MAGIC_FEE) + " gold a week, a teacher of your school with " +
                 std::to_string(gladiators::MAGIC_TEACHER) + " magic nothing." + text,
                 std::move(options), [this, girl, styles](int choice) {
                     if (choice < 0 || choice >= (int)styles.size()) return;
                     gladiators::choose_second(*girl, styles[choice]);
                     m_Refresh = true;
                 });
}

void cScreenGirlDetails::choose_tactics()
{
    if (!m_SelectedGirl) return;
    auto girl = m_SelectedGirl;
    const std::string points = std::to_string(gladiators::TACTICS_POINTS);
    input_choice("What matters most for " + girl->FullName() + "?",
                 {"Careful: " + points + " less strength, a third of the wounds",
                  "As usual",
                  "All out: " + points + " more strength, three times the wounds"}, [this, girl](int choice) {
                     if (choice < 0 || choice > 2) return;
                     girl->m_Gladiator.Tactics = choice - 1;
                     m_Refresh = true;
                 });
}

void cScreenGirlDetails::do_interaction()
{
    if (!m_SelectedGirl) return;
    g_Game->TalkToGirl(*m_SelectedGirl);
    init(true);
}

void cScreenGirlDetails::set_shift(int shift)
{
    m_EditNightShift = shift;
    DisableWidget(m_DayBtn_id, shift == SHIFT_DAY);
    DisableWidget(m_NightBtn_id, shift == SHIFT_NIGHT);
    init(true);
}

void cScreenGirlDetails::RefreshJobList()
{
    ClearListBox(m_JobList_id);
    int job_filter = GetSelectedItemFromList(m_JobTypeList_id);
    if (job_filter == -1) return;

    std::string text;
    // populate Jobs listbox with jobs in the selected category
    for (auto i : g_Game->job_manager().JobFilters[job_filter].Contents)
    {
        if (g_Game->job_manager().get_job_name(i).empty()) continue;
        std::stringstream btext;
        btext << g_Game->job_manager().get_job_name(i);
        btext << " (";
        if(m_SelectedGirl->m_Building) {
            btext << m_SelectedGirl->m_Building->num_girls_on_job((JOBS)i, m_EditNightShift);
        } else {
            btext << '?';
        }
        btext << ")";
        // show how likely she is to refuse this job in a single shift
        if (m_SelectedGirl) {
            const auto* job = g_Game->job_manager().get_job((JOBS)i);
            if (job && job->IsJobValid(*m_SelectedGirl, m_EditNightShift)) {
                if (gladiators::is_fight((JOBS)i)) {
                    // first and short: the list is narrow
                    const auto fight = gladiators::outlook(*m_SelectedGirl, (JOBS)i);
                    if (fight.Rests) btext << "  [Rests]";
                    else btext << "  [Wins " << std::lround(100 * fight.Wins) << "%]";
                }
                auto refuse = job->EstimateRefusal(*m_SelectedGirl);
                if (refuse.Forced) {
                    btext << "  [Forced]";
                } else if (refuse.Chance >= 0) {
                    btext << "  [Refuse " << refuse.Chance << "%";
                    if (!refuse.Reason.empty()) btext << ": " << refuse.Reason;
                    btext << "]";
                }
            }
        }
        AddToListBox(m_JobList_id, i, btext.str());
    }
    if (m_SelectedGirl)
    {
        int sel_job = m_SelectedGirl->get_job(m_EditNightShift);
        SetSelectedItemInList(m_JobList_id, sel_job, false);
    }
}

void cScreenGirlDetails::PrevGirl()
{
    cycle_girl_backward();
    // if we did change the girl, update screen
    if(m_SelectedGirl.get() != &active_girl()) {
        init(false);
    }
}

void cScreenGirlDetails::NextGirl()
{
    cycle_girl_forward();
    // if we did change the girl, update screen
    if(m_SelectedGirl.get() != &active_girl()) {
        init(false);
    }
}

void cScreenGirlDetails::take_gold(sGirl& girl)
{
    // a bit inefficient, but we can't do this after the girl has run away
    cGirls::TakeGold(girl);
    if(girl.m_RunAway) {
        if (remove_from_cycle()) pop_window();;
    }
    init(true);
}

void cScreenGirlDetails::OnKeyPress(sKeyPress keysym)
{
    auto key = keysym.sym;

    if (key == SDLK_H || key == SDLK_J)
    {
        // H and J move the share of the house by one point (the slider moves it by ten). Before, they set it to
        // -1 and 1, which made it 0% and 1%.
        const int mod = (key == SDLK_H ? -1 : 1);
        m_SelectedGirl->house(m_SelectedGirl->house() + mod);
        SliderValue(m_HousePercSlider_id, m_SelectedGirl->house());
        show_house_percentage();
        // Rebelliousness might have changed, so update details
        refresh_sheet();
        MarkKeyHandled();
    }
    if (key == SDLK_S)
    {
        // S: the next page of the sheet; Shift+S: her job ratings
        if (keysym.mod & SDL_KMOD_SHIFT) m_Sheet->SetPage(SHEET_JOBS);
        else                         m_Sheet->NextPage();
        MarkKeyHandled();
        return;
    }
    if (key == SDLK_H || key == SDLK_J) return;
    // the buttons' keys: A and D for the previous and next girl, Space for the gallery, Escape for Back
    cGirlDetailsScreenBase::OnKeyPress(keysym);
}

void cScreenGirlDetails::process()
{
    if(m_Refresh) {
        init(false);
    }
}

sGirl* cScreenGirlDetails::get_image_girl() {
    return m_SelectedGirl.get();
}

void cScreenGirlDetails::refresh_sheet()
{
    if (!m_SelectedGirl) return;
    update_sheet_area();
    const bool same_girl = m_SheetGirl == m_SelectedGirl.get();
    m_SheetGirl = m_SelectedGirl.get();
    m_Sheet->SetSheet(build_girl_sheet(*m_SelectedGirl), same_girl);
}

void cScreenGirlDetails::update_sheet_area()
{
    // the sheet goes where the XML puts the old detail text
    m_Sheet->FollowWidget(m_GirlDescription_id >= 0 ? GetWidget(m_GirlDescription_id) : nullptr);
}

void cScreenGirlDetails::Draw(const CGraphics& gfx)
{
    cGirlDetailsScreenBase::Draw(gfx);
    update_sheet_area();
    m_Sheet->Draw();
}

void cScreenGirlDetails::MouseClick(int x, int y, bool down)
{
    if (down ? m_Sheet->MouseDown(x, y) : m_Sheet->MouseUp(x, y)) return;
    cGirlDetailsScreenBase::MouseClick(x, y, down);
}

void cScreenGirlDetails::MouseWheel(int x, int y, bool down)
{
    if (m_Sheet->Wheel(x, y, down)) return;
    cGirlDetailsScreenBase::MouseWheel(x, y, down);
}

void cScreenGirlDetails::UpdateWindow(int x, int y)
{
    cGirlDetailsScreenBase::UpdateWindow(x, y);
    m_Sheet->MouseMove(x, y);
}

bool cScreenGirlDetails::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    return m_Sheet->TooltipAt(x, y, key, content);
}

std::shared_ptr<cInterfaceWindow> screens::cGirlDetailsScreenBase::create() {
    return std::make_shared<cScreenGirlDetails>();
}

