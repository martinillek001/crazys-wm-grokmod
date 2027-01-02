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
#include <algorithm>
#include <cmath>
#include <utility>
#include <RmlUi/Core/Element.h>
#include "buildings/cBuilding.h"
#include "buildings/cDungeon.h"
#include "cScreenGirlDetails.h"
#include "cJobPicker.h"
#include "interface/cWindowManager.h"
#include "jobs/cJobManager.h"
#include "character/willingness.h"
#include "Gladiators.h"
#include "IGame.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"
#include "Establishment.h"
#include "Treatments.h"

extern bool g_AllTogle;

using namespace screen_parts;

namespace {
    /// From here on a refusal is a warning.
    constexpr int REFUSES_OFTEN = 25;
    constexpr int BEST_ROOM = 9;
}

cScreenGirlDetails::cScreenGirlDetails() : cJobListScreen("Girl Details", "girl.rml") {}
cScreenGirlDetails::~cScreenGirlDetails() = default;

void cScreenGirlDetails::bind(Rml::DataModelConstructor& model)
{
    register_parts(model);
    register_sheet(model);
    if (auto one = model.RegisterStruct<sPage>()) one.RegisterMember("label", &sPage::label);
    model.RegisterArray<std::vector<sPage>>();
    if (auto job = model.RegisterStruct<sJob>()) {
        job.RegisterMember("id", &sJob::id);
        job.RegisterMember("label", &sJob::label);
        job.RegisterMember("text", &sJob::text);
        job.RegisterMember("letter", &sJob::letter);
        job.RegisterMember("tip", &sJob::tip);
        job.RegisterMember("note", &sJob::note);
        job.RegisterMember("tone", &sJob::tone);
        job.RegisterMember("night", &sJob::night);
    }
    model.RegisterArray<std::vector<sJob>>();

    auto& v = m_View;
    for (auto [name, value] : {std::pair{"name", &v.name}, {"busy", &v.busy}, {"room_text", &v.room_text}, {"room_tip", &v.room_tip},
                               {"share_text", &v.share_text}, {"talks", &v.talks}}) {
        model.Bind(name, value);
    }
    for (auto [name, value] : {std::pair{"page", &v.page}, {"room", &v.room}, {"room_likes", &v.room_likes}, {"share", &v.share},
                               {"promise", &v.promise}}) {
        model.Bind(name, value);
    }
    for (auto [name, value] : {std::pair{"forced", &v.forced}, {"can_force", &v.can_force}, {"pills", &v.pills}, {"can_talk", &v.can_talk},
                               {"has_building", &v.has_building}, {"has_gold", &v.has_gold}, {"arena", &v.arena}, {"locked", &v.locked}}) {
        model.Bind(name, value);
    }
    model.Bind("pages", &v.pages);
    model.Bind("sections", &v.sections);
    model.Bind("jobs", &v.jobs);
    model.Bind("traits", &v.traits);
}

void cScreenGirlDetails::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    page().OnAction("cycle", [this](action a) { cycle(a.number()); });
    page().OnAction("page", [this](action a) { show_page(a.number()); });
    page().OnAction("job", [this](action a) { open_jobs(a.number() != 0); });
    page().OnAction("force", [this](action) {
        // a slave works even against her will, and loses happiness for it
        m_SelectedGirl->m_ForcedToWork = !willingness::is_forced(*m_SelectedGirl);
        refresh();
    });
    page().OnAction("pills", [this](action) {
        m_SelectedGirl->m_UseAntiPreg = !m_SelectedGirl->m_UseAntiPreg;
        refresh();
    });
    page().OnAction("room", [this](action a) { set_room(a.number()); });
    page().OnAction("share", [this](action a) { set_share(a.number()); });
    page().OnAction("traits", [this](action) { push_window("Info Traits"); });
    page().OnAction("interact", [this](action) { interact(); });
    page().OnAction("items", [this](action) { show_items(); });
    page().OnAction("gallery", [this](action) { push_window("Gallery"); });
    page().OnAction("treatment", [this](action) { choose_treatment(); });
    page().OnAction("gold", [this](action) { take_gold(); });
    page().OnAction("arena", [this](action) { choose_fight(); });
    page().OnAction("lock", [this](action) { send_to_dungeon(); });
    page().OnAction("release", [this](action) { release_from_dungeon(); });

    on_key(SDLK_ESCAPE, [this]() { go_back(); });
    on_key(SDLK_A, [this]() { cycle(-1); });
    on_key(SDLK_D, [this]() { cycle(1); });
    on_key(SDLK_SPACE, [this]() { push_window("Gallery"); });
    on_key(SDLK_Z, [this]() { open_jobs(false); });
    on_key(SDLK_C, [this]() { open_jobs(true); });
    // H and J move the share of the house by one percent
    on_key(SDLK_H, [this]() { set_share(m_SelectedGirl->house() - 1); });
    on_key(SDLK_J, [this]() { set_share(m_SelectedGirl->house() + 1); });
    // S: the next page of the sheet; Shift+S: her job ratings
    on_key(SDLK_S, [this]() { show_page(window_manager().IsShiftHeld() ? int(SHEET_JOBS) : m_View.page + 1); });
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the screen shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenGirlDetails::init(bool back)
{
    m_Refresh = false;
    job_picker().Close();
    page().Blur();
    m_SelectedGirl = selected_girl();
    if (m_SelectedGirl && m_SelectedGirl->is_dead()) {
        // the dead stay in the list: the next one
        cycle_girl_forward();
        m_SelectedGirl = selected_girl();
    }
    if (!m_SelectedGirl || m_SelectedGirl->is_dead()) {
        pop_window();
        return;
    }
    const bool other = m_Shown != m_SelectedGirl.get();
    m_Shown = m_SelectedGirl.get();
    refresh();
    if (other) {
        for (const char* list : {"#parts", "#traits"}) {
            if (auto* element = page().query(list)) element->SetScrollTop(0);
        }
    }
    // what a talk showed stays until the screen opens again
    if (!back || other) {
        place_picture();
        UpdateImage(EImageBaseType::PROFILE);
    }
}

void cScreenGirlDetails::refresh()
{
    auto& v = m_View;
    auto& girl = *m_SelectedGirl;
    v.name = girl.FullName();
    m_Sheet = build_girl_sheet(girl);
    v.pages.clear();
    for (const auto& one : m_Sheet.pages) v.pages.push_back({one.name});
    v.page = std::clamp(v.page, 0, int(m_Sheet.pages.size()) - 1);
    v.sections = sheet_sections(m_Sheet.pages[v.page]);

    fill_work();
    fill_living();
    fill_traits();

    const int talks = g_Game->GetTalkCount();
    v.can_talk = talks > 0;
    v.talks = g_Game->allow_cheats() ? "Any number of interactions: cheats are on" :
              talks > 0 ? count(talks, "interaction left", "interactions left") : "No interactions left. Buy more in your office.";
    v.has_building = girl.m_Building != nullptr;
    v.has_gold = girl.m_Money > 0;
    v.arena = girl.m_Building && girl.m_Building->type() == BuildingType::ARENA;
    v.locked = girl.m_DayJob == JOB_INDUNGEON;
    page().Refresh();
}

cScreenGirlDetails::sJob cScreenGirlDetails::read_job(bool night) const
{
    auto& manager = g_Game->job_manager();
    auto& girl = *m_SelectedGirl;
    const JOBS job = girl.get_job(night);
    sJob result;
    result.night = night ? 1 : 0;
    result.id = night ? "night" : "day";
    result.label = !has_shifts(girl.m_Building->type()) ? "Job" : night ? "Night" : "Day";
    if (job == JOB_RESTING || job == JOB_UNSET || job >= NUM_JOBS) {
        result.text = job == JOB_RESTING ? manager.get_job_name(job) : std::string("Nothing");
        result.tip = "Click to give her work.";
        return result;
    }
    result.text = manager.get_job_name(job);
    result.letter = job_rating(girl, job).letter;
    result.tip = manager.get_job_info(job).Description;
    const auto* data = manager.get_job(job);
    if (!data || !data->IsJobValid(girl, night)) return result;
    auto add = [&result](const std::string& text) {
        if (!result.note.empty()) result.note += " \xC2\xB7 ";
        result.note += text;
    };
    if (gladiators::is_fight(job)) {
        const auto fight = gladiators::outlook(girl, job);
        add(fight.Rests ? std::string("Rests this week") : "Wins " + std::to_string(std::lround(100 * fight.Wins)) + "%");
    }
    result.tone = "muted";
    const auto refuse = data->EstimateRefusal(girl);
    if (refuse.Forced) {
        add("Works against her will");
        result.tone = "text-warn";
    } else if (refuse.Chance >= 0) {
        add("Refuses " + std::to_string(refuse.Chance) + "%" + (refuse.Reason.empty() ? "" : ": " + refuse.Reason));
        if (refuse.Chance >= REFUSES_OFTEN) result.tone = "text-warn";
    }
    return result;
}

void cScreenGirlDetails::fill_work()
{
    auto& v = m_View;
    auto& girl = *m_SelectedGirl;
    v.busy.clear();
    v.jobs.clear();
    if (girl.m_DayJob == JOB_INDUNGEON) {
        v.busy = "She is locked up in your dungeon.";
    } else if (treatments::is_treatment(girl.m_DayJob)) {
        // her work waits until she is done; the Treatment button takes her out
        v.busy = "In treatment: " + g_Game->job_manager().get_job_name(girl.m_DayJob) + ". Her work waits until it is done.";
    } else if (girl.m_Building) {
        if (has_shifts(girl.m_Building->type())) v.jobs.push_back(read_job(false));
        v.jobs.push_back(read_job(true));
    }
    v.forced = willingness::is_forced(girl);
    v.can_force = willingness::can_be_forced(girl);
    v.pills = girl.m_UseAntiPreg;
}

void cScreenGirlDetails::fill_living()
{
    auto& v = m_View;
    auto& girl = *m_SelectedGirl;
    const int likes = std::clamp(cGirls::PreferredAccom(girl), 0, BEST_ROOM);
    v.room = girl.m_AccLevel;
    v.room_likes = 100 * likes / BEST_ROOM;
    v.room_text = cGirls::Accommodation(girl.m_AccLevel);
    if (girl.m_Building && girl.m_AccLevel >= girl.m_Building->max_accommodation() && girl.m_AccLevel < BEST_ROOM) v.room_text += " (best here)";
    v.room_tip = std::string("A better room makes her happier and a customer pays more for her. The mark is what she expects: ") +
                 cGirls::Accommodation(likes) + ". Her building's rooms set the best: refit them in the building setup.";

    v.share = girl.house();
    // a girl he courted away from a rival holds him to the share he promised her
    v.promise = girl.house_promised() ? girl.m_HousePromise : -1;
    v.share_text = std::to_string(v.share) + "%";
    if (v.promise >= 0) v.share_text += ", promised " + std::to_string(v.promise) + "%";
}

void cScreenGirlDetails::fill_traits()
{
    m_View.traits.clear();
    for (const auto& info : m_SelectedGirl->get_trait_info()) {
        if (!info.active) continue;
        std::string text = info.trait->display_name();
        if (info.remaining_time > 0) text += " \xC2\xB7 " + count(info.remaining_time, "week", "weeks");
        m_View.traits.push_back({text, info.type == sTraitInfo::DYNAMIC ? "info" : info.type == sTraitInfo::INHERENT ? "" : "worn",
                                 info.trait->desc()});
    }
}

void cScreenGirlDetails::show_page(int number)
{
    m_View.page = number % int(m_Sheet.pages.size());
    m_View.sections = sheet_sections(m_Sheet.pages[m_View.page]);
    page().Refresh();
    if (auto* parts = page().query("#parts")) parts->SetScrollTop(0);
}

void cScreenGirlDetails::process()
{
    if (m_Refresh) init(false);
}

sGirl* cScreenGirlDetails::get_image_girl() { return m_SelectedGirl.get(); }

// ---------------------------------------------------------------------------------------------------------------------
//  Her work and her living
// ---------------------------------------------------------------------------------------------------------------------

void cScreenGirlDetails::cycle(int direction)
{
    if (direction < 0) cycle_girl_backward();
    else cycle_girl_forward();
    if (selected_girl() != m_SelectedGirl) init(false);
}

void cScreenGirlDetails::open_jobs(bool night)
{
    if (m_View.jobs.empty()) return;
    auto& building = *m_SelectedGirl->m_Building;
    if (!has_shifts(building.type())) night = true;
    open_job_list({m_SelectedGirl.get()}, building, night, page().area(night ? "#night" : "#day"),
                  [this, night](JOBS job, bool both_shifts) { assign(job, night, both_shifts); });
}

void cScreenGirlDetails::assign(JOBS job, bool night, bool both_shifts)
{
    // the game says why it cannot be done
    auto& manager = g_Game->job_manager();
    manager.HandleSpecialJobs(*m_SelectedGirl, job, m_SelectedGirl->get_job(night), night, both_shifts || manager.is_full_time(job));
    refresh();
}

void cScreenGirlDetails::set_room(int level)
{
    if (level == m_SelectedGirl->m_AccLevel) return;
    // no better room than her building has: the slider goes back to the best one
    m_SelectedGirl->m_AccLevel = establishment::allowed_accommodation(*m_SelectedGirl, level);
    refresh();
    if (auto* slider = page().query("#room")) slider->SetAttribute("value", m_View.room);
}

void cScreenGirlDetails::set_share(int percent)
{
    percent = std::clamp(percent, 0, 100);
    if (percent == m_SelectedGirl->house()) return;
    m_SelectedGirl->house(percent);
    // her rebelliousness may have changed too, and the slider goes back to what he promised her
    refresh();
    if (auto* slider = page().query("#share")) slider->SetAttribute("value", m_View.share);
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the player can do with her
// ---------------------------------------------------------------------------------------------------------------------

void cScreenGirlDetails::interact()
{
    g_Game->TalkToGirl(*m_SelectedGirl);
    init(true);
}

void cScreenGirlDetails::show_items()
{
    g_AllTogle = true;
    push_window("Item Management");
}

void cScreenGirlDetails::take_gold()
{
    cGirls::TakeGold(*m_SelectedGirl);
    if (m_SelectedGirl->m_RunAway) {
        remove_from_cycle();
        pop_window();
        return;
    }
    init(true);
}

void cScreenGirlDetails::release_from_dungeon()
{
    cBuilding& building = active_building();
    if (building.free_rooms() <= 0) {
        push_notice("The building is full\nBuy a new one, get rid of some girls, or manage another building.", COLOR_WARNING);
        return;
    }
    building.add_girl(g_Game->dungeon().RemoveGirl(m_SelectedGirl.get()));
    init(true);
}

void cScreenGirlDetails::send_to_dungeon()
{
    if (!m_SelectedGirl->m_Building) return;
    if (!g_Game->dungeon().SendGirlToDungeon(m_SelectedGirl->m_Building->remove_girl(m_SelectedGirl.get()))) remove_from_cycle();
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
