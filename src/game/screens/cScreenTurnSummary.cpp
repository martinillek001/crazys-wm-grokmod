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
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cWindowManager.h"
#include "jobs/cJobManager.h"
#include "widgets/cButton.h"
#include "widgets/cImageItem.h"
#include "cHud.h"

std::string get_objective();    // the text of the objective, as the office shows it

namespace {
    int summarysortorder = 0;    // the order girls get sorted in the summary lists

    const sColor TEXT_100{0xF2, 0xEC, 0xE4};
    const sColor BRASS{0xD9, 0xA4, 0x41};
    const sColor GAIN{0x4C, 0xBF, 0x82};
    const sColor LOSS{0xEF, 0x6B, 0x6F};
    const sColor WARN{0xEE, 0x8A, 0x3C};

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

bool is_sex_job(JOBS job) {
    switch (job)
    {
    case JOB_XXXENTERTAINMENT:
    case JOB_CASINOSTRIPPER:
    case JOB_BROTHELSTRIPPER:
    case JOB_MASSEUSE:
    case JOB_WHOREBROTHEL:
    case JOB_WHORESTREETS:
    case JOB_ESCORT:
    case JOB_PATRONMISTRESS:
        return true;
    default:
        return false;
    }
}

EventRating brothel_rating(const sGirl& g) {
    bool sexjob = is_sex_job((JOBS)g.m_DayJob) || is_sex_job((JOBS)g.m_NightJob);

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

    std::string plural(int count, const char* one, const char* many) {
        return std::to_string(count) + " " + (count == 1 ? one : many);
    }
}

cScreenTurnSummary::cScreenTurnSummary() = default;
cScreenTurnSummary::~cScreenTurnSummary() = default;

void cScreenTurnSummary::setup_callbacks()
{
    m_Feed = std::make_unique<cSummaryFeed>();
    m_Feed->SetCallbacks([this](int entry, int report) { on_select(entry, report); },
                         [this](int entry) { go_to(entry); });

    SetButtonCallback(m_OpenBtn_id, [this]() { go_to(m_Feed->Selected()); });
    SetButtonHotKey(m_OpenBtn_id, SDLK_SPACE);
    SetButtonCallback(m_PlaceBtn_id, [this]() { go_to_place(m_Feed->Selected()); });
    SetButtonCallback(m_FightBtn_id, [this]() { show_fight(); });

    // sorts the girls of a clinic by treatment, and those of a theatre by job
    AddKeyCallback(SDLK_o, [this]() {
        summarysortorder = summarysortorder == 0 ? 1 : 0;
        rebuild(false);
    });
}

void cScreenTurnSummary::init(bool back)
{
    Focused();
    const int week = (int)g_Game->get_weeks_played();
    // coming back from a girl or a building keeps the filter and the selection
    rebuild(!back || week != m_Week);
}

void cScreenTurnSummary::process()
{
    if (!m_Feed) return;
    // the screen opens before the week is played, so that the week's messages show above it; read the new events
    if ((int)g_Game->get_weeks_played() != m_Week) rebuild(true);
    update_area();
    place_widgets();
}

void cScreenTurnSummary::update_area()
{
    const CGraphics& gfx = window_manager().GetGraphics();
    const int top = HasHud() ? window_manager().GetTheme().hud_height() : 0;
    SDL_Rect area{0, top, gfx.GetWidth(), gfx.GetHeight() - top};
    const SDL_Rect& now = m_Feed->Area();
    if (area.x != now.x || area.y != now.y || area.w != now.w || area.h != now.h) {
        m_Feed->SetArea(area);
        m_ImagePlaced = {0, 0, 0, 0};
    }
}

void cScreenTurnSummary::rebuild(bool reset)
{
    update_area();
    m_Week = (int)g_Game->get_weeks_played();
    m_Subjects.clear();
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
        subject.gang = g;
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
    std::vector<sFeedStat> stats;
    stats.push_back(sFeedStat{"Building profit", (profit > 0 ? "+" : "") + format_hud_gold(profit),
                              profit > 0 ? GAIN : (profit < 0 ? LOSS : TEXT_100),
                              "The gold your buildings earned last week, minus what they cost. Taxes, gangs, shopping "
                              "and goods still in your store are not in it."});
    if (goods > 0) {
        stats.push_back(sFeedStat{"Goods made", format_hud_gold(goods), TEXT_100,
                                  "What the goods your buildings made for your store last week are worth. They are gold "
                                  "only when they are sold."});
    }
    stats.push_back(sFeedStat{"Customers", format_hud_gold(customers), TEXT_100,
                              "Customers who came to your buildings last week."});
    stats.push_back(sFeedStat{"Need attention", std::to_string(attention), attention > 0 ? WARN : GAIN,
                              "Entries with a warning or a danger. They come first in the list."});
    if (sObjective* objective = g_Game->get_objective()) {
        std::string value = objective->m_Limit > 0 ? plural(objective->m_Limit, "week left", "weeks left") : "In progress";
        stats.push_back(sFeedStat{"Objective", value, BRASS, get_objective()});
    }

    std::string heading = m_Week > 0 ? "Week " + std::to_string(m_Week) + " Summary" : "Week Summary";
    std::string note = plural((int)entries.size(), "entry", "entries");
    if (attention > 0) note += " \xC2\xB7 " + std::to_string(attention) + " need attention";
    m_Feed->SetContent(std::move(heading), std::move(note), std::move(stats), std::move(sections), std::move(entries),
                       reset);
}

void cScreenTurnSummary::on_select(int entry, int report)
{
    m_ImageFile.clear();
    m_ImagePlaced = {0, 0, 0, 0};
    m_Feed->SetPictureNote("");
    const bool valid = entry >= 0 && entry < (int)m_Subjects.size() && entry < (int)m_Feed->entries().size();

    std::string open_label;
    std::string open_icon;
    std::string open_text;
    std::string place_label;
    std::string place_icon;
    std::string place_text;
    bool fight = false;
    if (valid) {
        const sSubject& subject = m_Subjects[entry];
        const sFeedEntry& item = m_Feed->entries()[entry];
        if (report >= 0 && report < (int)item.reports.size()) {
            if (item.reports[report].picture) {
                if (subject.girl) {
                    m_ImageFile = pick_image(subject, item.key, report);
                } else if (subject.building) {
                    m_ImageFile = window_manager().GetTheme().get_image("Backdrops", subject.building->background_image());
                }
                if (m_ImageFile.empty()) m_Feed->SetPictureNote("No picture for this report");
            }
            fight = report < (int)subject.fights.size() && subject.fights[report] != nullptr;
        }
        switch (item.kind) {
            case EFeedKind::BUILDING:
                open_label = "Go to " + subject.building->name();
                open_icon = "map-pin";
                open_text = "Manage the building: its girls, rooms and money.";
                break;
            case EFeedKind::GIRL:
                open_label = "Open " + subject.girl->FirstName();
                open_icon = "girls";
                open_text = "Her details: stats, skills, traits and jobs.";
                place_label = "Go to " + subject.building->name();
                place_icon = "map-pin";
                place_text = "The building where she works.";
                break;
            case EFeedKind::DUNGEON:
                open_label = "Open " + subject.girl->FirstName();
                open_icon = "girls";
                open_text = "Her details: stats, skills and traits.";
                place_label = "Open the dungeon";
                place_icon = "dungeon";
                place_text = "Everyone you keep in the dungeon.";
                break;
            case EFeedKind::GANG:
                open_label = "Open gangs";
                open_icon = "gangs";
                open_text = "Your gangs, their members and missions.";
                break;
            case EFeedKind::RIVAL:
            case EFeedKind::TOWN:
                break;
        }
    }

    auto set_button = [this](int id, const std::string& label, const std::string& icon, const std::string& text) {
        if (id < 0) return;
        HideWidget(id, label.empty());
        if (label.empty()) return;
        if (cButton* button = GetButton(id)) button->SetLabel(label, icon, EButtonStyle::SECONDARY);
        SetWidgetTooltip(id, label, text);
    };
    set_button(m_OpenBtn_id, open_label, open_icon, open_text);
    set_button(m_PlaceBtn_id, place_label, place_icon, place_text);
    HideWidget(m_FightBtn_id, !fight);
    place_widgets();
}

void cScreenTurnSummary::ShowVisitor(const sGirl* girl)
{
    m_ShowsVisitor = girl != nullptr;
    if (girl) {
        // on the right, beside the question, which is in the middle of the screen
        const SDL_Rect row = m_Feed->ButtonRow();
        if (cImageItem* image = GetImage(m_EventImage_id); image && row.w > 0) {
            const int w = row.w * 2 / 3, h = std::min(w * 4 / 3, row.y - m_Feed->Area().y - 16);
            image->SetPosition(row.x + row.w - w, row.y - h - 8, w, h);
        }
        PrepareImage(m_EventImage_id, *girl, EImageBaseType::PROFILE);
        HideWidget(m_EventImage_id, false);
    } else {
        // back to the picture of the report
        m_ImagePlaced = SDL_Rect{0, 0, 0, 0};
        place_widgets();
    }
}

void cScreenTurnSummary::place_widgets()
{
    if (!m_Feed) return;
    const cTheme& theme = window_manager().GetTheme();

    // the picture, loaded at the size of its place
    if (cImageItem* image = m_ShowsVisitor ? nullptr : GetImage(m_EventImage_id)) {
        const SDL_Rect r = m_Feed->ImageRect();
        const bool show = r.w > 0 && r.h > 0 && !m_ImageFile.empty();
        HideWidget(m_EventImage_id, !show);
        const bool moved = r.x != m_ImagePlaced.x || r.y != m_ImagePlaced.y || r.w != m_ImagePlaced.w || r.h != m_ImagePlaced.h;
        if (show && moved) {
            image->SetPosition(r.x, r.y, r.w, r.h);
            PrepareImage(m_EventImage_id, m_ImageFile);
            m_ImagePlaced = r;
        }
    }

    // the buttons share their row
    const SDL_Rect row = m_Feed->ButtonRow();
    std::vector<int> shown;
    for (int id : {m_OpenBtn_id, m_PlaceBtn_id, m_FightBtn_id}) {
        cUIWidget* widget = id >= 0 ? GetWidget(id) : nullptr;
        if (widget && !widget->IsHidden()) shown.push_back(id);
    }
    if (!shown.empty() && row.w > 0) {
        const int gap = theme.ui_px(12);
        const int n = (int)shown.size();
        const int w = (row.w - gap * (n - 1)) / n;
        for (int i = 0; i < n; ++i) GetWidget(shown[i])->SetPosition(row.x + i * (w + gap), row.y, w, row.h);
    }
    const SDL_Rect cont = m_Feed->ContinueRect();
    if (cUIWidget* button = m_ContinueBtn_id >= 0 ? GetWidget(m_ContinueBtn_id) : nullptr) {
        if (cont.w > 0) button->SetPosition(cont.x, cont.y, cont.w, cont.h);
    }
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
    if (!m_Feed || entry < 0 || entry >= (int)m_Subjects.size()) return;
    const sFeedEntry& item = m_Feed->entries()[entry];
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
    if (!m_Feed || entry < 0 || entry >= (int)m_Subjects.size()) return;
    const sSubject subject = m_Subjects[entry];
    switch (m_Feed->entries()[entry].kind) {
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
    const int entry = m_Feed ? m_Feed->Selected() : -1;
    if (entry < 0 || entry >= (int)m_Subjects.size()) return;
    const int report = m_Feed->SelectedReport();
    const auto& fights = m_Subjects[entry].fights;
    if (report < 0 || report >= (int)fights.size() || !fights[report]) return;
    // keep it alive while the messages are pushed
    std::shared_ptr<const CombatReport> fight = fights[report];
    for (const auto& round : fight->rounds) push_message(round, 0);
}

bool cScreenTurnSummary::widget_at(int x, int y) const
{
    for (const auto& widget : m_Widgets) {
        if (widget->get_id() == m_EventImage_id || widget->IsHidden()) continue;
        if (widget->IsOver(x, y)) return true;
    }
    return false;
}

void cScreenTurnSummary::Draw(const CGraphics& gfx)
{
    if (!m_Feed) {
        cTurnSummaryBase::Draw(gfx);
        return;
    }
    // a question of the week lies above the summary, so process() is not called yet: show the new week behind it
    if ((int)g_Game->get_weeks_played() != m_Week) rebuild(true);
    place_widgets();
    m_Feed->Draw();
    if (m_Feed->IsFullscreen()) {
        // only the picture, over a dark screen
        m_Feed->DrawBackdrop();
        cImageItem* image = GetImage(m_EventImage_id);
        if (image && !image->IsHidden()) {
            const SDL_Rect box = m_Feed->ImageRect();
            if (image->m_Image && box.w > 0 && box.h > 0) {
                // a still picture grows to fill the screen, up to a point
                const int w = image->m_Image.GetWidth();
                const int h = image->m_Image.GetHeight();
                const float scale = std::min({(float)box.w / (float)w, (float)box.h / (float)h, 2.5f});
                const int dw = (int)((float)w * scale);
                const int dh = (int)((float)h * scale);
                image->m_Image.DrawScaled(box.x + (box.w - dw) / 2, box.y + (box.h - dh) / 2, dw, dh);
            } else {
                image->Draw(gfx);
            }
        }
        m_Feed->DrawOverlay();
        return;
    }
    for (auto& widget : m_Widgets) widget->Draw(gfx);
    m_Feed->DrawOverlay();
}

void cScreenTurnSummary::MouseClick(int x, int y, bool down)
{
    if (!m_Feed) {
        cTurnSummaryBase::MouseClick(x, y, down);
        return;
    }
    const std::uint32_t now = SDL_GetTicks();
    if (down) {
        if (m_Feed->IsFullscreen()) {
            m_ClickOnWidget = false;
            m_Feed->MouseDown(x, y, now);
            return;
        }
        m_ClickOnWidget = widget_at(x, y);
        if (m_ClickOnWidget || !m_Feed->MouseDown(x, y, now)) cTurnSummaryBase::MouseClick(x, y, down);
        return;
    }
    if (m_ClickOnWidget) {
        m_ClickOnWidget = false;
        cTurnSummaryBase::MouseClick(x, y, down);
        return;
    }
    if (!m_Feed->MouseUp(x, y, now)) cTurnSummaryBase::MouseClick(x, y, down);
}

void cScreenTurnSummary::MouseWheel(int x, int y, bool down)
{
    if (m_Feed && (m_Feed->IsFullscreen() || !widget_at(x, y)) && m_Feed->Wheel(x, y, down)) return;
    cTurnSummaryBase::MouseWheel(x, y, down);
}

void cScreenTurnSummary::UpdateWindow(int x, int y)
{
    cTurnSummaryBase::UpdateWindow(x, y);
    if (!m_Feed) return;
    if (!m_Feed->IsFullscreen() && widget_at(x, y)) m_Feed->MouseMove(-1, -1);
    else m_Feed->MouseMove(x, y);
}

void cScreenTurnSummary::OnKeyPress(SDL_Keysym keysym)
{
    // the feed first: e.g. Escape closes the picture before it leaves the screen
    if (m_Feed && m_Feed->Key(keysym)) {
        MarkKeyHandled();
        return;
    }
    cTurnSummaryBase::OnKeyPress(keysym);
}

bool cScreenTurnSummary::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    if (!m_Feed || widget_at(x, y)) return false;
    return m_Feed->TooltipAt(x, y, key, content);
}

std::shared_ptr<cInterfaceWindow> screens::cTurnSummaryBase::create() {
    return std::make_shared<cScreenTurnSummary>();
}
