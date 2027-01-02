/*
* Copyright 2009, 2010, The Pink Petal Development Team.
* The Pink Petal Devloment Team are defined as the game's coders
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
#include "cScreenTurnSummary.h"
#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <RmlUi/Core/Element.h>
#include "buildings/cBuildingManager.h"
#include "buildings/cDungeon.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cGold.h"
#include "cObjectiveManager.hpp"
#include "cRival.h"
#include "IGame.h"
#include "Factions.h"
#include "images/cImageLookup.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "jobs/cJobManager.h"
#include "widgets/cImageItem.h"
#include "cHud.h"
#include "RmlScreenParts.h"

using screen_parts::icon_file;

std::string get_objective();    // the text of the objective, as the office shows it

namespace {
    int summarysortorder = 0;    // the order girls get sorted in the summary lists

struct EventRating {
    double ordering;
    int color;
};

// ordering methods
//  default
EventRating default_rating(const sGirl& g) {
    if (g.GetEvents().HasDanger())
    {
        return {3.0, COLOR_WARNING};
    }
    else if (g.GetEvents().HasGoodNews())
    {
        return {2.0, COLOR_POSITIVE};
    }
    else if (g.GetEvents().HasWarning())
    {
        return {1.0, COLOR_EMPHASIS};
    }

    return {0.0, COLOR_NEUTRAL};
}

EventRating brothel_rating(const sGirl& g) {
    bool sexjob = is_sex_job(g.m_DayJob) || is_sex_job(g.m_NightJob);

    if(!g.GetEvents().HasUrgent() && sexjob) {
        return {0.0, COLOR_NEUTRAL};
    } else if (g.GetEvents().HasDanger()) {
        return {4.0, COLOR_WARNING};
    } else if (g.GetEvents().HasGoodNews()) {
        return {3.0, COLOR_POSITIVE};
    } else if (g.GetEvents().HasWarning()) {
        return {2.0, COLOR_EMPHASIS};
    }

    return {1.0, COLOR_NEUTRAL};
}



//  clinic
EventRating clinic_rating(const sGirl& g)
{
    if (g.m_DayJob == JOB_DOCTOR || g.m_NightJob == JOB_DOCTOR) {
        return {-1.0, COLOR_EMPHASIS};
    }

    bool surgery_job = cJobManager::is_Surgery_Job(g.m_DayJob) ||
                       cJobManager::is_Surgery_Job(g.m_NightJob);
    if (surgery_job && g.get_treatment_progress() >= 1) {
        return {(double) g.get_treatment_progress() / 100.0, COLOR_ATTENTION};
    } else if (surgery_job || g.m_DayJob == JOB_GETHEALING || g.m_NightJob == JOB_GETHEALING) {
        return {0.0, COLOR_NEUTRAL};
    } else if (g.m_DayJob == JOB_NURSE || g.m_NightJob == JOB_NURSE) {
        return {-2.0, COLOR_NEUTRAL};
    }
    return {-3.0, COLOR_NEUTRAL};
}

//  theatre
EventRating studio_rating_job(const sGirl& g)
{
    switch (g.m_NightJob) {
        case JOB_EXECUTIVE:     return {6.0, COLOR_WARNING};
        case JOB_DIRECTOR:      return {5.0, COLOR_WARNING};
        case JOB_HERALD:        return {4.0, COLOR_EMPHASIS};
        case JOB_LIGHTING:
        case JOB_STAGEHAND:     return {3.0, COLOR_NEUTRAL};
        case JOB_RESTING:       return {0.0, COLOR_WARNING};
        default:                return {1.0, COLOR_POSITIVE};
    }
}

EventRating studio_rating_default(const sGirl& g)
{
    if (!g.GetEvents().HasUrgent())             { return {2.0, COLOR_NEUTRAL}; }
    else if (g.GetEvents().HasDanger())        { return {5.0, COLOR_WARNING}; }
    else if (g.GetEvents().HasGoodNews())        { return {4.0, COLOR_POSITIVE}; }
    else                                        { return {3.0, COLOR_EMPHASIS}; }
}




    struct sEventLabel {
        const char* label;
        const char* icon;
    };

    /// What the feed calls a kind of event, and its icon.
    sEventLabel event_label(EEventType type) {
        switch (type) {
            case EVENT_DAYSHIFT:    return {"Day shift", "day"};
            case EVENT_NIGHTSHIFT:  return {"Night shift", "night"};
            case EVENT_WARNING:     return {"Warning", "warning"};
            case EVENT_DANGER:      return {"Danger", "warning"};
            case EVENT_GOODNEWS:    return {"Good news", "star"};
            case EVENT_SUMMARY:     return {"Summary", "list"};
            case EVENT_DUNGEON:     return {"Dungeon", "dungeon"};
            case EVENT_MATRON:      return {"Matron's report", "user-check"};
            case EVENT_GANG:        return {"Gang report", "gangs"};
            case EVENT_BUILDING:    return {"Building report", "buildings"};
            case EVENT_NOWORK:      return {"Refused to work", "dismiss"};
            case EVENT_BACKTOWORK:  return {"Back to work", "check"};
            case EVENT_LEVELUP:     return {"Level up", "star"};
            case EVENT_GAIN_TRAIT:  return {"New trait", "fame"};
            case EVENT_LOSE_TRAIT:  return {"Lost a trait", "fame"};
            case EVENT_RIVAL:       return {"Rivals", "shield-low"};
            case EVENT_DEBUG:       return {"Debug", "info"};
            default:                break;
        }
        return {"Report", "info"};
    }

    EFeedTone tone_of(const CEvent& event) {
        if (event.IsDanger())   return EFeedTone::DANGER;
        if (event.IsWarning())  return EFeedTone::WARNING;
        if (event.IsGoodNews()) return EFeedTone::GOOD;
        return EFeedTone::NEUTRAL;
    }

    std::string trimmed(const std::string& text) {
        std::size_t start = text.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) return {};
        std::size_t end = text.find_last_not_of(" \t\r\n");
        return text.substr(start, end - start + 1);
    }

    /// The first line of a report.
    std::string first_line(const std::string& text) {
        std::string line = text.substr(0, text.find_first_of("\r\n"));
        std::replace(line.begin(), line.end(), '\t', ' ');
        return trimmed(line);
    }

    const char* const DOT = " \xC2\xB7 ";

    /// A report of the feed: one event of the game, with what the screen needs to show it.
    struct sPage {
        sFeedReport report;
        sImageSpec image;
        std::shared_ptr<const CombatReport> fight;
    };

    /// The reports of a subject, and the groups (tabs) they are in.
    struct sPages {
        std::vector<sFeedGroup> groups;
        std::vector<sPage> pages;       ///< the pages of a group follow each other
    };

    sPage make_page(const CEvent& event, bool picture) {
        sPage page;
        sEventLabel label = event_label(event.GetEvent());
        page.report.label = label.label;
        page.report.icon = label.icon;
        page.report.text = trimmed(event.GetMessage());
        page.report.tone = tone_of(event);
        page.report.picture = picture;
        page.image = event.GetImage();
        page.fight = event.GetReport();
        return page;
    }

    /// Puts the pages of each group next to each other, the groups in the order they first appear.
    void order_by_group(sPages& out) {
        std::stable_sort(out.pages.begin(), out.pages.end(), [](const sPage& a, const sPage& b) {
            return a.report.group < b.report.group;
        });
    }

    /// What a picture shows, e.g. "Oral" or "Waitress"; empty for her profile picture.
    std::string picture_name(const sImageSpec& image) {
        if (image.BasicImage == EImageBaseType::PROFILE || image.BasicImage == EImageBaseType::PORTRAIT) return {};
        std::string name = g_Game->image_lookup().get_display_name(image.BasicImage);
        if (!name.empty()) name[0] = (char)std::toupper((unsigned char)name[0]);
        return name;
    }

    /*!
     * A girl's events, one report each, as the old summary listed them, each with its own picture. They are grouped
     * into tabs: the day shift (e.g. every customer, then what she earned), the night shift, a refusal, good news, and
     * "This week" for what is about the whole week.
     */
    sPages girl_pages(const cEvents& events) {
        sPages out;
        std::map<std::string, int> by_name;
        auto group = [&](const std::string& label, const std::string& icon) {
            auto found = by_name.find(label);
            if (found != by_name.end()) return found->second;
            out.groups.push_back(sFeedGroup{label, icon});
            return by_name[label] = (int)out.groups.size() - 1;
        };
        int previous_group = -1;
        EEventType previous_type = EVENT_NONE;
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            const CEvent& event = events.GetMessage(i);
            const EEventType type = event.GetEvent();
            // how a job is calculated is for developers
            if (type == EVENT_DEBUG && !g_Game->allow_cheats()) continue;
            sPage page = make_page(event, true);
            const bool after_work = previous_type == EVENT_DAYSHIFT || previous_type == EVENT_NIGHTSHIFT ||
                                    previous_type == EVENT_NOWORK;
            if (type == EVENT_SUMMARY && after_work && previous_group >= 0) {
                // what a shift earned belongs to the shift
                page.report.group = previous_group;
                page.report.sublabel = "Pay";
            } else if (type == EVENT_SUMMARY) {
                page.report.group = group("This week", "list");
                page.report.label = "This week";
            } else {
                sEventLabel label = event_label(type);
                page.report.group = group(label.label, label.icon);
                if (type == EVENT_DAYSHIFT || type == EVENT_NIGHTSHIFT) page.report.sublabel = picture_name(page.image);
            }
            previous_group = page.report.group;
            previous_type = type;
            out.pages.push_back(std::move(page));
        }
        order_by_group(out);
        return out;
    }

    /// The events of a building, a gang or the rivals, one report each, grouped into tabs by their kind.
    sPages pages_by_type(const cEvents& events, bool picture) {
        sPages out;
        std::map<EEventType, int> by_type;
        for (int i = 0; i < events.GetNumEvents(); ++i) {
            const CEvent& event = events.GetMessage(i);
            sPage page = make_page(event, picture);
            auto found = by_type.find(event.GetEvent());
            if (found == by_type.end()) {
                sEventLabel label = event_label(event.GetEvent());
                out.groups.push_back(sFeedGroup{label.label, label.icon});
                found = by_type.emplace(event.GetEvent(), (int)out.groups.size() - 1).first;
            }
            page.report.group = found->second;
            if (event.IsCombat()) page.report.sublabel = "Fight";
            out.pages.push_back(std::move(page));
        }
        order_by_group(out);
        return out;
    }

    /// The messages of the week as reports: those with a warning first, then the good news, then the rest.
    sPages news_pages(const std::vector<IGame::sNews>& news) {
        sPages out;
        out.groups = {{"Warnings", "warning"}, {"Good news", "star"}, {"Other news", "info"}};
        int count[3] = {0, 0, 0};
        for (const auto& message : news) {
            sPage page;
            page.report.text = trimmed(message.text);
            if (page.report.text.empty()) continue;
            const bool warning = message.color == (int)COLOR_WARNING || message.color == (int)COLOR_ATTENTION;
            const bool good = message.color == (int)COLOR_POSITIVE;
            page.report.tone = warning ? EFeedTone::WARNING : good ? EFeedTone::GOOD : EFeedTone::NEUTRAL;
            page.report.group = warning ? 0 : good ? 1 : 2;
            page.report.label = out.groups[page.report.group].label;
            page.report.icon = out.groups[page.report.group].icon;
            page.image.BasicImage = EImageBaseType::PROFILE;
            ++count[page.report.group];
            out.pages.push_back(std::move(page));
        }
        order_by_group(out);
        // only the groups that have something
        int next = 0, renumbered[3];
        std::vector<sFeedGroup> groups;
        for (int i = 0; i < 3; ++i) {
            renumbered[i] = next;
            if (count[i] == 0) continue;
            groups.push_back(out.groups[i]);
            ++next;
        }
        for (auto& page : out.pages) page.report.group = renumbered[page.report.group];
        out.groups = std::move(groups);
        return out;
    }

    void add_pages(sPages pages, sFeedEntry& entry, std::vector<sImageSpec>& images,
                   std::vector<std::shared_ptr<const CombatReport>>& fights) {
        entry.groups = std::move(pages.groups);
        for (auto& page : pages.pages) {
            entry.reports.push_back(std::move(page.report));
            images.push_back(page.image);
            fights.push_back(page.fight);
        }
    }

    const char* building_type_name(BuildingType type) {
        switch (type) {
            case BuildingType::BROTHEL: return "Brothel";
            case BuildingType::THEATRE: return "Theatre";
            case BuildingType::CLINIC:  return "Clinic";
            case BuildingType::ARENA:   return "Arena";
            case BuildingType::CASINO:  return "Casino";
            case BuildingType::HOUSE:   return "House";
            case BuildingType::FARM:    return "Farm";
            case BuildingType::SCHOOL:  return "School";
            case BuildingType::WORKSHOP: return "Workshop";
        }
        return "Building";
    }

    std::uint64_t make_key(int kind, const void* subject, int index) {
        std::uint64_t key = (std::uint64_t)(std::uintptr_t)subject;
        key ^= (std::uint64_t)(index + 1) * 0x9E3779B97F4A7C15ull;
        key ^= (std::uint64_t)kind << 58;
        return key;
    }

    std::string jobs_text(const sGirl& girl) {
        const auto& jobs = g_Game->job_manager();
        std::string day = jobs.get_job_name(girl.m_DayJob);
        std::string night = jobs.get_job_name(girl.m_NightJob);
        if (day.empty()) return night;
        if (night.empty() || night == day) return day;
        return day + " / " + night;
    }

    std::string plural(int count, const char* one, const char* many) { return screen_parts::count(count, one, many); }
}

cScreenTurnSummary::cScreenTurnSummary() : cRmlScreen("Turn Summary", "summary.rml") {}

void cScreenTurnSummary::bind(Rml::DataModelConstructor& model)
{
    if (auto number = model.RegisterStruct<sNumber>()) {
        number.RegisterMember("label", &sNumber::label);
        number.RegisterMember("value", &sNumber::value);
        number.RegisterMember("tone", &sNumber::tone);
        number.RegisterMember("tip", &sNumber::tip);
    }
    model.RegisterArray<std::vector<sNumber>>();
    if (auto line = model.RegisterStruct<sFilterLine>()) {
        line.RegisterMember("head", &sFilterLine::head);
        line.RegisterMember("text", &sFilterLine::text);
        line.RegisterMember("icon", &sFilterLine::icon);
        line.RegisterMember("key", &sFilterLine::key);
        line.RegisterMember("tip", &sFilterLine::tip);
        line.RegisterMember("count", &sFilterLine::count);
        line.RegisterMember("on", &sFilterLine::on);
    }
    model.RegisterArray<std::vector<sFilterLine>>();
    if (auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("title", &sRow::title);
        row.RegisterMember("tag", &sRow::tag);
        row.RegisterMember("text", &sRow::text);
        row.RegisterMember("reports", &sRow::reports);
        row.RegisterMember("go", &sRow::go);
        row.RegisterMember("icon", &sRow::icon);
        row.RegisterMember("tone", &sRow::tone);
        row.RegisterMember("chosen", &sRow::chosen);
    }
    model.RegisterArray<std::vector<sRow>>();
    if (auto rows = model.RegisterStruct<sRows>()) {
        rows.RegisterMember("title", &sRows::title);
        rows.RegisterMember("icon", &sRows::icon);
        rows.RegisterMember("sort", &sRows::sort);
        rows.RegisterMember("important", &sRows::important);
        rows.RegisterMember("rows", &sRows::rows);
    }
    model.RegisterArray<std::vector<sRows>>();
    if (auto tab = model.RegisterStruct<sTab>()) {
        tab.RegisterMember("text", &sTab::text);
        tab.RegisterMember("count", &sTab::count);
        tab.RegisterMember("tone", &sTab::tone);
        tab.RegisterMember("on", &sTab::on);
    }
    model.RegisterArray<std::vector<sTab>>();
    if (auto button = model.RegisterStruct<sButton>()) {
        button.RegisterMember("label", &sButton::label);
        button.RegisterMember("icon", &sButton::icon);
        button.RegisterMember("tip", &sButton::tip);
    }

    auto& v = m_View;
    for (auto [name, value] : {std::pair{"heading", &v.heading}, {"note", &v.note}, {"none", &v.none}, {"none_tip", &v.none_tip}, {"kicker", &v.kicker},
                               {"tone", &v.tone}, {"title", &v.title}, {"tag", &v.tag}, {"text", &v.text}, {"picture_note", &v.picture_note},
                               {"full_title", &v.full_title}, {"page", &v.page}, {"page_name", &v.page_name}, {"page_tone", &v.page_tone}}) {
        model.Bind(name, value);
    }
    for (auto [name, value] : {std::pair{"any", &v.any}, {"important", &v.important}, {"picture", &v.picture}, {"full", &v.full}, {"fight", &v.fight},
                               {"first", &v.first}, {"last", &v.last}}) {
        model.Bind(name, value);
    }
    model.Bind("numbers", &v.numbers);
    model.Bind("filters", &v.filters);
    model.Bind("groups", &v.groups);
    model.Bind("tabs", &v.tabs);
    model.Bind("open", &v.open);
    model.Bind("place", &v.place);
}

void cScreenTurnSummary::setup()
{
    m_Feed.OnChange([this](bool chosen) { show(chosen); });

    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("filter", [this](action a) {
        const auto filters = m_Feed.Filters();
        if (a.number() >= 0 && a.number() < (int)filters.size()) m_Feed.SetFilter(filters[a.number()]);
    });
    page().OnAction("choose", [this](action a) { if (a.number() != m_Feed.Selected()) m_Feed.Select(a.number()); });
    page().OnAction("go", [this](action a) {
        if (a.number() != m_Feed.Selected()) m_Feed.Select(a.number());
        go_to(a.number());
    });
    page().OnAction("sort", [this](action) { toggle_sort(); });
    page().OnAction("step", [this](action a) { m_Feed.Step(a.number()); });
    page().OnAction("tab", [this](action a) { m_Feed.SelectTab(a.number()); });
    page().OnAction("page", [this](action a) { m_Feed.StepPage(a.number()); });
    page().OnAction("full", [this](action a) { m_Feed.SetFullscreen(a.number() == 1); });
    page().OnAction("open", [this](action) { go_to(m_Feed.Selected()); });
    page().OnAction("place", [this](action) { go_to_place(m_Feed.Selected()); });
    page().OnAction("fight", [this](action) { show_fight(); });
    page().OnAction("back", [this](action) { go_back(); });

    on_key(SDLK_SPACE, [this]() { go_to(m_Feed.Selected()); });
    on_key(SDLK_O, [this]() { toggle_sort(); });
    for (auto key : {SDLK_ESCAPE, SDLK_RETURN, SDLK_KP_ENTER}) on_key(key, [this]() { go_back(); });
}

/// Sorts the girls of a clinic by treatment, and those of a theatre by job.
void cScreenTurnSummary::toggle_sort()
{
    summarysortorder = summarysortorder == 0 ? 1 : 0;
    rebuild(false);
}

void cScreenTurnSummary::init(bool back)
{
    page().Blur();
    const int week = (int)g_Game->get_weeks_played();
    // coming back from a girl or a building keeps the filter and the selection
    rebuild(!back || week != m_Week);
}

void cScreenTurnSummary::process()
{
    // the screen opens before the week is played, so that the week's messages show above it; read the new events
    if ((int)g_Game->get_weeks_played() != m_Week) rebuild(true);
}

void cScreenTurnSummary::Draw(const CGraphics& gfx)
{
    // a question of the week lies above the summary, so process() is not called yet: show the new week behind it
    if ((int)g_Game->get_weeks_played() != m_Week) rebuild(true);
    cRmlScreen::Draw(gfx);
}

void cScreenTurnSummary::OnKeyPress(sKeyPress keysym)
{
    // the feed first: e.g. Escape closes the picture before it leaves the screen
    if (page().HandleKey(keysym) || m_Feed.Key(keysym)) {
        MarkKeyHandled();
        return;
    }
    cRmlScreen::OnKeyPress(keysym);
}

void cScreenTurnSummary::rebuild(bool reset)
{
    m_Week = (int)g_Game->get_weeks_played();
    m_Subjects.clear();
    m_ScrolledTo = -1;
    std::vector<sFeedSection> sections;
    std::vector<sFeedEntry> entries;
    auto add = [&](sFeedEntry entry, sSubject subject) {
        entries.push_back(std::move(entry));
        m_Subjects.push_back(std::move(subject));
    };

    auto& buildings = g_Game->buildings();
    const int num_buildings = buildings.num_buildings();
    for (int i = 0; i < num_buildings; ++i) {
        cBuilding& building = buildings.get_building(i);
        sections.push_back(sFeedSection{building.name(), hud_building_icon(building.type()), true});
    }
    const int gang_section = (int)sections.size();
    sections.push_back(sFeedSection{"Gangs", "gangs", false});
    const int dungeon_section = (int)sections.size();
    sections.push_back(sFeedSection{"Dungeon", "dungeon", false});
    const int rival_section = (int)sections.size();
    sections.push_back(sFeedSection{"Rivals", "shield-low", false});
    const int town_section = (int)sections.size();
    sections.push_back(sFeedSection{"Town", "b-mayor", false});

    long long profit = 0;       // in gold
    long long goods = 0;        // what the goods they made are worth
    long long customers = 0;
    for (int i = 0; i < num_buildings; ++i) {
        cBuilding& building = buildings.get_building(i);
        profit += building.cash_profit();
        goods += building.goods_worth();
        customers += building.m_TotalCustomers;

        // the building's own reports, in one line
        building.m_Events.DoSort();      // warnings and dangers first
        if (!building.m_Events.IsEmpty()) {
            sFeedEntry entry;
            entry.kind = EFeedKind::BUILDING;
            entry.section = i;
            entry.title = building.name();
            entry.tag = building_type_name(building.type());
            entry.key = make_key(1, &building, 0);
            sSubject subject;
            subject.building = &building;
            add_pages(pages_by_type(building.m_Events, !building.background_image().empty()), entry, subject.images,
                      subject.fights);
            add(std::move(entry), std::move(subject));
        }

        // its girls, in the order the old lists had
        std::vector<const sGirl*> girls;
        building.girls().visit([&](const sGirl& girl) {
            if (!girl.GetEvents().IsEmpty()) girls.push_back(&girl);
        });
        std::function<EventRating(const sGirl& g)> rating_fn = default_rating;
        if (summarysortorder == 1 && building.type() == BuildingType::CLINIC) {
            rating_fn = clinic_rating;
        } else if (building.type() == BuildingType::THEATRE) {
            rating_fn = summarysortorder == 1 ? studio_rating_job : studio_rating_default;
        } else if (building.type() == BuildingType::BROTHEL) {
            rating_fn = brothel_rating;
        }
        std::stable_sort(girls.begin(), girls.end(), [&](const sGirl* a, const sGirl* b) {
            return rating_fn(*a).ordering > rating_fn(*b).ordering;
        });
        for (const sGirl* girl : girls) {
            sFeedEntry entry;
            entry.kind = EFeedKind::GIRL;
            entry.section = i;
            entry.title = girl->FullName();
            entry.tag = jobs_text(*girl);
            entry.go_label = "Open";
            entry.key = make_key(2, girl, 0);
            sSubject subject;
            subject.building = &building;
            subject.girl = building.girls().get_ref_counted(girl);
            add_pages(girl_pages(girl->GetEvents()), entry, subject.images, subject.fights);
            add(std::move(entry), std::move(subject));
        }
    }

    auto& gangs = g_Game->gang_manager();
    for (int g = 0; g < gangs.GetNumGangs(); ++g) {
        sGang* gang = gangs.GetGang(g);
        if (!gang || gang->GetEvents().IsEmpty()) continue;
        cEvents& events = gang->GetEvents();
        events.DoSort();
        sFeedEntry entry;
        entry.kind = EFeedKind::GANG;
        entry.section = gang_section;
        entry.title = gang->name();
        entry.key = make_key(3, gang, 0);
        sSubject subject;
        add_pages(pages_by_type(events, false), entry, subject.images, subject.fights);
        add(std::move(entry), std::move(subject));
    }

    for (auto& prisoner : g_Game->dungeon().girls()) {
        const std::shared_ptr<sGirl>& girl = prisoner.m_Girl;
        if (!girl || girl->GetEvents().IsEmpty()) continue;
        sFeedEntry entry;
        entry.kind = EFeedKind::DUNGEON;
        entry.section = dungeon_section;
        entry.title = girl->FullName();
        entry.tag = "In the dungeon";
        entry.go_label = "Open";
        entry.key = make_key(4, girl.get(), 0);
        sSubject subject;
        subject.girl = girl;
        add_pages(girl_pages(girl->GetEvents()), entry, subject.images, subject.fights);
        add(std::move(entry), std::move(subject));
    }

    const cEvents& rivals = g_Game->rivals().GetEvents();
    if (!rivals.IsEmpty()) {
        sFeedEntry entry;
        entry.kind = EFeedKind::RIVAL;
        entry.section = rival_section;
        entry.title = "Your rivals";
        entry.can_go = false;
        entry.key = make_key(5, nullptr, 0);
        sSubject subject;
        add_pages(pages_by_type(rivals, false), entry, subject.images, subject.fights);
        add(std::move(entry), std::move(subject));
    }

    // stage 3b: how the factions of the town moved this week
    const cEvents& town = g_Game->factions().GetEvents();
    if (!town.IsEmpty()) {
        sFeedEntry entry;
        entry.kind = EFeedKind::TOWN;
        entry.section = town_section;
        entry.title = "The town";
        entry.can_go = false;
        entry.key = make_key(6, nullptr, 0);
        sSubject subject;
        add_pages(pages_by_type(town, false), entry, subject.images, subject.fights);
        add(std::move(entry), std::move(subject));
    }

    // the messages of the week that need no answer
    if (!g_Game->week_news().empty()) {
        sFeedEntry entry;
        entry.kind = EFeedKind::TOWN;
        entry.section = town_section;
        entry.title = "News of the week";
        entry.can_go = false;
        entry.key = make_key(7, nullptr, 0);
        sSubject subject;
        add_pages(news_pages(g_Game->week_news()), entry, subject.images, subject.fights);
        add(std::move(entry), std::move(subject));
    }

    // the numbers of the week
    const int attention = (int)std::count_if(entries.begin(), entries.end(), [](const sFeedEntry& e) { return e.important(); });
    auto& v = m_View;
    v.numbers.clear();
    v.numbers.push_back({"Building profit", (profit > 0 ? "+" : "") + format_hud_gold(profit),
                         profit > 0 ? "text-good" : profit < 0 ? "text-bad" : "",
                         "The gold your buildings earned last week, minus what they cost. Taxes, gangs, shopping "
                         "and goods still in your store are not in it."});
    if (goods > 0) {
        v.numbers.push_back({"Goods made", format_hud_gold(goods), "",
                             "What the goods your buildings made for your store last week are worth. They are gold "
                             "only when they are sold."});
    }
    v.numbers.push_back({"Customers", format_hud_gold(customers), "", "Customers who came to your buildings last week."});
    v.numbers.push_back({"Need attention", std::to_string(attention), attention > 0 ? "text-warn" : "text-good",
                         "Entries with a warning or a danger. They come first in the list."});
    if (sObjective* objective = g_Game->get_objective()) {
        v.numbers.push_back({"Objective", objective->m_Limit > 0 ? plural(objective->m_Limit, "week left", "weeks left") : "In progress",
                             "brass", get_objective()});
    }

    v.heading = m_Week > 0 ? "Week " + std::to_string(m_Week) + " Summary" : "Week Summary";
    v.note = plural((int)entries.size(), "entry", "entries");
    m_Feed.SetContent(std::move(sections), std::move(entries), reset);
}

void cScreenTurnSummary::show(bool chosen)
{
    show_list();
    show_entry();
    if (chosen) {
        m_ImageFile.clear();
        if (m_Feed.HasPicture()) {
            const int id = m_Feed.Selected();
            const sSubject& subject = m_Subjects[id];
            if (subject.girl) m_ImageFile = pick_image(subject, m_Feed.entries()[id].key, m_Feed.SelectedReport());
            else if (subject.building) m_ImageFile = window_manager().GetTheme().get_image("Backdrops", subject.building->background_image());
        }
        m_View.picture_note = m_ImageFile.empty() ? "No picture for this report" : "";
    }
    page().Refresh();
    if (chosen) {
        if (auto* text = page().find("report")) text->SetScrollTop(0);
    }
    // another report of the same entry does not move the list
    if (!chosen || m_Feed.Selected() != m_ScrolledTo) {
        m_ScrolledTo = m_Feed.Selected();
        const auto& visible = m_Feed.Visible();
        auto* list = page().find("feed");
        if (list && (visible.empty() || m_ScrolledTo == visible.front())) list->SetScrollTop(0);    // with its heading
        else page().ScrollTo("#entry-" + std::to_string(m_ScrolledTo));
    }
    show_picture(chosen);
}

void cScreenTurnSummary::show_list()
{
    auto& v = m_View;
    const auto& entries = m_Feed.entries();
    const auto& sections = m_Feed.sections();

    v.filters.clear();
    int previous = -1;
    for (const auto& filter : m_Feed.Filters()) {
        sFilterLine line;
        switch (filter.type) {
            case sFeedFilter::IMPORTANT:
                line.text = "Important";
                line.icon = "warning";
                line.key = "I";
                line.tip = "Warnings and dangers: what needs you this week.";
                break;
            case sFeedFilter::ALL:
                line.text = "All events";
                line.icon = "list";
                line.key = "0";
                line.tip = "Everything that happened this week, what needs you first.";
                break;
            case sFeedFilter::KIND:
                line.text = feed_kind_name((EFeedKind)filter.value);
                line.icon = feed_kind_icon((EFeedKind)filter.value);
                line.key = std::to_string(filter.value + 1);
                line.tip = "Press the key again to see all events.";
                break;
            case sFeedFilter::SECTION:
                line.text = sections[filter.value].title;
                line.icon = sections[filter.value].icon;
                line.tip = "The building's own reports and those of the girls who work there.";
                break;
        }
        const int part = filter.type == sFeedFilter::KIND ? 1 : filter.type == sFeedFilter::SECTION ? 2 : 0;
        if (part != previous) line.head = part == 0 ? "Show" : part == 1 ? "By type" : "By building";
        previous = part;
        line.icon = icon_file(line.icon);
        line.count = m_Feed.Count(filter);
        line.on = filter == m_Feed.filter();
        v.filters.push_back(std::move(line));
    }

    v.groups.clear();
    for (const auto& group : m_Feed.Groups()) {
        sRows rows;
        rows.important = group.section < 0;
        rows.title = rows.important ? "Needs attention" : sections[group.section].title;
        rows.icon = icon_file(rows.important ? "warning" : sections[group.section].icon);
        // only these two can be sorted in another way
        if (!rows.important && group.entries.size() > 1 && group.section < g_Game->buildings().num_buildings()) {
            const auto type = g_Game->buildings().get_building(group.section).type();
            if (type == BuildingType::CLINIC) rows.sort = summarysortorder == 1 ? "By treatment" : "By news";
            if (type == BuildingType::THEATRE) rows.sort = summarysortorder == 1 ? "By job" : "By news";
        }
        for (int id : group.entries) {
            const sFeedEntry& entry = entries[id];
            sRow row;
            row.id = id;
            row.title = entry.title;
            row.tag = entry.tag;
            if (rows.important && sections[entry.section].title != entry.title) {
                row.tag = sections[entry.section].title + (entry.tag.empty() ? "" : DOT + entry.tag);
            }
            row.icon = icon_file(feed_kind_icon(entry.kind));
            if (!entry.reports.empty()) {
                const sFeedReport& report = entry.reports[entry.lead()];
                const std::string line = first_line(report.text);
                row.text = report.label + (line.empty() ? "" : DOT + line);
                if (!report.icon.empty()) row.icon = icon_file(report.icon);
            }
            if (entry.reports.size() > 1) row.reports = std::to_string(entry.reports.size()) + " reports";
            if (entry.can_go) row.go = entry.go_label;
            row.tone = feed_tone_class(entry.tone());
            row.chosen = id == m_Feed.Selected();
            rows.rows.push_back(std::move(row));
        }
        v.groups.push_back(std::move(rows));
    }
    v.none.clear();
    v.none_tip.clear();
    if (v.groups.empty()) {
        v.none = entries.empty() ? "Nothing to report yet" : "Nothing here this week";
        v.none_tip = entries.empty() ? "What happens in a week shows up here after Next Week." : "Choose another filter on the left.";
    }
}

void cScreenTurnSummary::show_entry()
{
    auto& v = m_View;
    const int id = m_Feed.Selected();
    v.any = id >= 0;
    v.picture = m_Feed.HasPicture();
    v.full = m_Feed.IsFullscreen();
    v.fight = false;
    v.tabs.clear();
    v.page.clear();
    v.page_name.clear();
    v.open = v.place = {};
    if (!v.any) return;

    const sFeedEntry& entry = m_Feed.entries()[id];
    const sSubject& subject = m_Subjects[id];
    const int number = m_Feed.SelectedReport();
    const std::string& section = m_Feed.sections()[entry.section].title;
    v.important = entry.important();
    v.tone = feed_tone_class(entry.tone());
    v.kicker = (v.important ? std::string("Important") + DOT : "") + section;
    v.title = entry.title;
    v.tag = entry.tag;
    v.full_title = entry.title;
    v.text.clear();
    if (number < (int)entry.reports.size()) {
        const sFeedReport& report = entry.reports[number];
        v.text = report.text;
        v.fight = subject.fights[number] != nullptr;
        const int current = entry.tab_of(number);
        for (int t = 0; t < entry.num_tabs(); ++t) {
            const auto [first, last] = entry.tab_range(t);
            v.tabs.push_back({entry.tab_label(t), last > first ? std::to_string(last - first + 1) : "",
                              feed_tone_class(entry.tab_tone(t)), t == current});
        }
        v.full_title += DOT + entry.tab_label(current);
        const auto [first, last] = entry.tab_range(current);
        if (last > first) {
            v.page = std::to_string(number - first + 1) + " of " + std::to_string(last - first + 1);
            v.page_name = report.sublabel.empty() ? report.label : report.sublabel;
            v.page_tone = report.tone >= EFeedTone::WARNING ? feed_tone_class(report.tone) : "";
            v.first = number == first;
            v.last = number == last;
            if (!report.sublabel.empty()) v.full_title += DOT + report.sublabel;
            v.full_title += DOT + v.page;
        }
    }

    switch (entry.kind) {
        case EFeedKind::BUILDING:
            v.open = {"Go to " + subject.building->name(), icon_file("map-pin"), "Manage the building: its girls, rooms and money."};
            break;
        case EFeedKind::GIRL:
            v.open = {"Open " + subject.girl->FirstName(), icon_file("girls"), "Her details: stats, skills, traits and jobs."};
            v.place = {"Go to " + subject.building->name(), icon_file("map-pin"), "The building where she works."};
            break;
        case EFeedKind::DUNGEON:
            v.open = {"Open " + subject.girl->FirstName(), icon_file("girls"), "Her details: stats, skills and traits."};
            v.place = {"Open the dungeon", icon_file("dungeon"), "Everyone you keep in the dungeon."};
            break;
        case EFeedKind::GANG:
            v.open = {"Open gangs", icon_file("gangs"), "Your gangs, their members and missions."};
            break;
        case EFeedKind::RIVAL:
        case EFeedKind::TOWN:
            break;
    }
}

void cScreenTurnSummary::show_picture(bool chosen)
{
    // loaded at the size of its place
    const SDL_Rect place = page().area(m_Feed.IsFullscreen() ? "#whole" : "#picture");
    const bool shown = !m_ImageFile.empty() && place.w > 0 && place.h > 0;
    HideWidget(m_MainImageId, !shown);
    if (!shown) return;
    cImageItem* image = GetImage(m_MainImageId);
    if (!chosen && image->GetXPos() == place.x && image->GetYPos() == place.y && image->GetWidth() == place.w && image->GetHeight() == place.h) return;
    image->Place(place.x, place.y, place.w, place.h);
    PrepareImage(m_MainImageId, m_ImageFile);
}

std::string cScreenTurnSummary::pick_image(const sSubject& subject, std::uint64_t key, int report)
{
    const int week = (int)g_Game->get_weeks_played();
    auto found = std::find_if(m_RecentImages.begin(), m_RecentImages.end(), [&](const sRecent& r) {
        return r.Key == key && r.Report == report && r.Week == week;
    });
    if (found != m_RecentImages.end()) return found->Image;
    if (!subject.girl || report >= (int)subject.images.size()) return {};

    // try several times to find an image that has not been used recently
    const std::uint64_t seed = key + 7919u * (std::uint64_t)report + (std::uint64_t)week;
    std::string image_file;
    for (int tries = 0; tries < 5; ++tries) {
        image_file = g_Game->image_lookup().find_image(subject.girl->GetImageFolder().str(), subject.images[report],
                                                       seed + 43 * tries);
        bool recent_use = std::any_of(m_RecentImages.begin(), m_RecentImages.end(), [&](const sRecent& r) {
            return r.Image == image_file;
        });
        if (!recent_use) break;
    }
    m_RecentImages.push_back({key, report, week, image_file});
    if (m_RecentImages.size() > 100) m_RecentImages.pop_front();
    return image_file;
}

void cScreenTurnSummary::go_to(int entry)
{
    if (entry < 0 || entry >= (int)m_Subjects.size()) return;
    const sFeedEntry& item = m_Feed.entries()[entry];
    if (!item.can_go) return;
    // a copy: opening another screen may read the events again
    const sSubject subject = m_Subjects[entry];
    switch (item.kind) {
        case EFeedKind::BUILDING:
            set_active_building(subject.building);
            push_window("Building Management");
            break;
        case EFeedKind::GIRL:
            if (!subject.girl || subject.girl->is_dead()) return;
            set_active_building(subject.building);
            set_active_girl(subject.girl);
            push_window("Girl Details");
            break;
        case EFeedKind::DUNGEON:
            if (!subject.girl || subject.girl->is_dead()) return;
            set_active_girl(subject.girl);
            push_window("Girl Details");
            break;
        case EFeedKind::GANG:
            push_window("Gangs");
            break;
        case EFeedKind::RIVAL:
        case EFeedKind::TOWN:
            break;
    }
}

void cScreenTurnSummary::go_to_place(int entry)
{
    if (entry < 0 || entry >= (int)m_Subjects.size()) return;
    const sSubject subject = m_Subjects[entry];
    switch (m_Feed.entries()[entry].kind) {
        case EFeedKind::GIRL:
            set_active_building(subject.building);
            push_window("Building Management");
            break;
        case EFeedKind::DUNGEON:
            push_window("Dungeon");
            break;
        default:
            break;
    }
}

void cScreenTurnSummary::show_fight()
{
    const int entry = m_Feed.Selected();
    if (entry < 0 || entry >= (int)m_Subjects.size()) return;
    const int report = m_Feed.SelectedReport();
    const auto& fights = m_Subjects[entry].fights;
    if (report < 0 || report >= (int)fights.size() || !fights[report]) return;
    // keep it alive while the messages are pushed
    std::shared_ptr<const CombatReport> fight = fights[report];
    for (const auto& round : fight->rounds) push_message(round, 0);
}
