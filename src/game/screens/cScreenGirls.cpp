/*
 * Copyright 2019-2026, The Pink Petal Development Team.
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
#include "cScreenGirls.h"

#include <utility>
#include <variant>
#include "FreedomFight.h"
#include "Family.h"
#include "IGame.h"
#include "League.h"
#include "cGirls.h"
#include "cHud.h"
#include "cJobPicker.h"
#include "buildings/cBuilding.h"
#include "buildings/queries.h"
#include "character/predicates.h"
#include "character/sGirl.h"
#include "interface/cWindowManager.h"
#include "jobs/IGenericJob.h"
#include "jobs/cJobManager.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"

using namespace screen_parts;

namespace {
    // from here on a girl needs attention
    constexpr int LOW_HEALTH = 30;
    constexpr int UNHAPPY = 30;
    constexpr int EXHAUSTED = 80;
    constexpr int REFUSES_OFTEN = 30;

    constexpr const char* DOT = " \xC2\xB7 ";

    struct sColumn { const char* detail; const char* label; const char* name; };
    constexpr sColumn AGE{"Age", "Age", "Age"}, LOOKS{"Looks", "Looks", "Looks: the average of beauty and charisma"},
            SEX{"SexAverage", "Sex", "Sex skills: their average"}, CHARISMA{"STAT_Charisma", "Char.", "Charisma"},
            CONSTITUTION{"STAT_Constitution", "Const.", "Constitution"}, INTELLIGENCE{"STAT_Intelligence", "Int.", "Intelligence"},
            SERVICE{"SKILL_Service", "Serv.", "Service"};

    /// What is special about the screen of a kind of building.
    struct sKind {
        std::vector<EJobFilter> jobs;
        std::vector<sColumn> columns;
    };

    sKind kind_of(BuildingType type) {
        switch(type) {
            case BuildingType::ARENA:
                return {{JOBFILTER_ARENASTAFF, JOBFILTER_ARENA},
                        {AGE, CONSTITUTION, {"SKILL_Magic", "Magic", "Magic"}, {"SKILL_Combat", "Comb.", "Combat"}}};
            case BuildingType::CASINO:
                return {{JOBFILTER_CASINO}, {AGE, LOOKS, SERVICE, CHARISMA}};
            case BuildingType::CLINIC:
                return {{JOBFILTER_CLINICSTAFF}, {AGE, INTELLIGENCE, {"SKILL_Medicine", "Med.", "Medicine"}}};
            case BuildingType::FARM:
                return {{JOBFILTER_FARMSTAFF, JOBFILTER_LABORERS},
                        {AGE, {"SKILL_Farming", "Farm", "Farming"}, {"SKILL_Crafting", "Craft", "Crafting"},
                         {"SKILL_AnimalHandling", "Anim.", "Animal handling"}}};
            case BuildingType::HOUSE:
                return {{JOBFILTER_HOUSE, JOBFILTER_HOUSETTRAINING},
                        {AGE, {"SO", "Likes", "Whom she likes: L women, S men, B both"}, {"STAT_PCLove", "Love", "How much she loves you"}, SEX}};
            case BuildingType::SCHOOL:
                return {{JOBFILTER_SCHOOL},
                        {AGE, {"STAT_Refinement", "Ref.", "Refinement"}, {"STAT_Beauty", "Beau.", "Beauty"}, CHARISMA}};
            case BuildingType::THEATRE:
                return {{JOBFILTER_THEATRE},
                        {AGE, LOOKS, {"STAT_Fame", "Fame", "Fame"}, {"SKILL_Performance", "Perf.", "Performance"}, {"STAT_Level", "Level", "Level"}}};
            case BuildingType::WORKSHOP:
                return {{JOBFILTER_WORKSHOP}, {AGE, {"SKILL_Crafting", "Craft", "Crafting"}, INTELLIGENCE, SERVICE}};
            case BuildingType::BROTHEL:
                break;
        }
        sKind brothel{{}, {AGE, LOOKS, CONSTITUTION, SEX}};
        for(int i = 0; i <= JOBFILTER_BROTHEL; ++i) brothel.jobs.push_back(EJobFilter(i));
        return brothel;
    }

    std::string column_name(const sColumn& column) {
        const std::string name = column.name;
        return name.substr(0, name.find(':'));
    }

    /// The jobs of the theatre take the whole day, so that there is one column for them.
    bool has_shifts(BuildingType type) { return type != BuildingType::THEATRE; }

    /// "Mela Ross", "Mela Ross and Kira Moon", "Mela Ross, Kira Moon and 3 more"
    std::string names(const std::vector<sGirl*>& girls) {
        std::string text;
        const int shown = girls.size() > 3 ? 2 : int(girls.size());
        for(int i = 0; i < shown; ++i) {
            if(i > 0) text += i + 1 == int(girls.size()) ? " and " : ", ";
            text += girls[i]->FullName();
        }
        if(shown < int(girls.size())) text += " and " + std::to_string(girls.size() - shown) + " more";
        return text;
    }

    std::string group_note(EJobFilter group, cBuilding& building) {
        std::string text = g_Game->job_manager().get_filter(group).Description;
        if(building.type() != BuildingType::CLINIC) return text;
        if(DoctorNeeded(building)) text += "\n*** A Doctor is required to perform any surgeries. ";
        for(bool night : {false, true}) {
            if(building.num_girls_on_job(JOB_COUNSELOR, night) < 1 && Num_Patients(building, night) > 0) {
                text += "\n*** A Counselor is required to guide Rehab and Therapy patients. ";
                break;
            }
        }
        return text;
    }

    /// What she loses if she does not go on with her treatment.
    std::string treatment_warning(const sGirl& girl, JOBS job) {
        const JOBS treatment = girl.get_active_treatment();
        if(treatment == JOB_UNSET || treatment == job) return "";
        const std::string& name = g_Game->job_manager().get_job_name(treatment);
        return "Her treatment (" + name + ") is interrupted. If she does not go back to it, she has to start it again.";
    }

    std::vector<sChip> attention_chips(const sGirl& girl, int refuse) {
        if(girl.is_dead()) return {{"Dead", "bad"}};
        std::vector<sChip> chips;
        if(girl.health() <= LOW_HEALTH) chips.push_back({"Low health", "bad"});
        if(has_disease(girl)) chips.push_back({"Diseased", "bad"});
        if(girl.tiredness() >= EXHAUSTED) chips.push_back({"Exhausted", "warn"});
        if(girl.happiness() <= UNHAPPY) chips.push_back({"Unhappy", "warn"});
        if(refuse >= REFUSES_OFTEN) chips.push_back({"Often refuses", "warn"});
        return chips;
    }

    sStat stat(const char* label, int value, bool high_is_bad = false) {
        value = std::clamp(value, 0, 100);
        return {label, value, tone(high_is_bad ? 100 - value : value)};
    }
}

cScreenGirls::cScreenGirls() : cRmlScreen("Girl Management", "girls.rml"), m_JobPicker(std::make_unique<cJobPicker>()) {}
cScreenGirls::~cScreenGirls() = default;

void cScreenGirls::bind(Rml::DataModelConstructor& model)
{
    register_parts(model);
    if(auto job = model.RegisterStruct<sJob>()) {
        job.RegisterMember("text", &sJob::text);
        job.RegisterMember("letter", &sJob::letter);
        job.RegisterMember("css", &sJob::css);
        job.RegisterMember("tip", &sJob::tip);
        job.RegisterMember("night", &sJob::night);
    }
    model.RegisterArray<std::vector<sJob>>();
    if(auto number = model.RegisterStruct<sNumber>()) {
        number.RegisterMember("text", &sNumber::text);
        number.RegisterMember("label", &sNumber::label);
    }
    model.RegisterArray<std::vector<sNumber>>();
    if(auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("id", &sRow::id);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("letters", &sRow::letters);
        row.RegisterMember("face", &sRow::face);
        row.RegisterMember("chips", &sRow::chips);
        row.RegisterMember("jobs", &sRow::jobs);
        row.RegisterMember("stats", &sRow::stats);
        row.RegisterMember("refuse", &sRow::refuse);
        row.RegisterMember("refuse_tone", &sRow::refuse_tone);
        row.RegisterMember("numbers", &sRow::numbers);
        row.RegisterMember("chosen", &sRow::chosen);
    }
    model.RegisterArray<std::vector<sRow>>();
    if(auto head = model.RegisterStruct<sHead>()) {
        head.RegisterMember("id", &sHead::id);
        head.RegisterMember("label", &sHead::label);
        head.RegisterMember("tip", &sHead::tip);
    }
    model.RegisterArray<std::vector<sHead>>();
    if(auto tab = model.RegisterStruct<sTab>()) {
        tab.RegisterMember("label", &sTab::label);
        tab.RegisterMember("count", &sTab::count);
    }
    model.RegisterArray<std::vector<sTab>>();
    if(auto link = model.RegisterStruct<sLink>()) {
        link.RegisterMember("label", &sLink::label);
        link.RegisterMember("icon", &sLink::icon);
        link.RegisterMember("key", &sLink::key);
        link.RegisterMember("tip", &sLink::tip);
    }
    model.RegisterArray<std::vector<sLink>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"building", &v.building}, {"about", &v.about}, {"icon", &v.icon}, {"search", &v.search}, {"sort", &v.sort},
                              {"nobody", &v.nobody}, {"free_rooms", &v.free_rooms}, {"kind", &v.kind}, {"name", &v.name},
                              {"warning", &v.warning}, {"note", &v.note}, {"mood", &v.mood}, {"details_not", &v.details_not},
                              {"free_not", &v.free_not}, {"sell_not", &v.sell_not}, {"fire_not", &v.fire_not},
                              {"sell_text", &v.sell_text}, {"fire_text", &v.fire_text}}) {
        model.Bind(name, value);
    }
    model.Bind("down", &v.down);
    model.Bind("tab", &v.tab);
    model.Bind("num_chosen", &v.num_chosen);
    model.Bind("tabs", &v.tabs);
    model.Bind("job_heads", &v.job_heads);
    model.Bind("stat_heads", &v.stat_heads);
    model.Bind("number_heads", &v.number_heads);
    model.Bind("links", &v.links);
    model.Bind("rows", &v.rows);
    model.Bind("chips", &v.chips);
    model.Bind("traits", &v.traits);
    model.Bind("stats", &v.stats);
    model.Bind("facts", &v.facts);
    model.Bind("shifts", &v.shifts);
}

void cScreenGirls::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    page().OnAction("building", [this](action a) { cycle_building(a.number()); init(false); });
    page().OnAction("link", [this](action a) {
        if(a.number() >= 0 && a.number() < int(m_View.links.size())) push_window(m_View.links[a.number()].window);
    });
    page().OnAction("transfer", [this](action) { push_window("Transfer Screen"); });
    page().OnAction("market", [this](action) { push_window("Slave Market"); });
    page().OnAction("tab", [this](action a) { m_View.tab = a.number(); refresh(); });
    page().OnAction("filter", [this](action) { refresh(); });
    page().OnAction("sort_by", [this](action a) {
        // the first click shows who needs attention, or who is the best
        const std::string by = a.text();
        if(m_View.sort == by) m_View.down = !m_View.down;
        else m_View.down = by != "name" && by != "day" && by != "night" && by != "stat0" && by != "stat1" && by != "number0";
        m_View.sort = by;
        refresh();
    });
    page().OnAction("choose", [this](action a) { click_row(a); });
    page().OnAction("toggle", [this](action a) { choose(a.number(), true); });
    page().OnAction("all", [this](action) {
        const bool all = std::all_of(m_View.rows.begin(), m_View.rows.end(), [](const sRow& row) { return row.chosen; });
        m_Chosen.clear();
        if(!all) for(const auto& row : m_View.rows) m_Chosen.insert(row.girl);
        refresh();
    });
    page().OnAction("job", [this](action a) {
        // the job of a girl who is not chosen changes for her only
        const int id = a.number();
        if(id < 0 || id >= int(m_Rows.size())) return;
        if(!m_Chosen.count(m_Rows[id].girl)) choose(id);
        open_job_picker(job_cell_name(id, a.number(1) != 0), a.number(1) != 0);
    });
    // so that two quick clicks there do not open the details
    page().OnAction("nothing", [](action) {});
    page().OnAction("shift", [this](action a) { open_job_picker(a.number() != 0 ? "#shifts .night" : "#shifts .day", a.number() != 0); });
    page().OnAction("details", [this](action a) { view_details(a.number()); });
    page().OnAction("free", [this](action) { free_girls(); });
    page().OnAction("sell", [this](action) { sell_girls(); });
    page().OnAction("fire", [this](action) { fire_girls(); });

    on_key(SDLK_ESCAPE, [this]() { go_back(); });
    for(auto key : {SDLK_UP, SDLK_A}) on_key(key, [this]() { step(-1); });
    for(auto key : {SDLK_DOWN, SDLK_D}) on_key(key, [this]() { step(1); });
    for(auto key : {SDLK_SPACE, SDLK_KP_ENTER}) on_key(key, [this]() { view_details(-1); });
    on_key(SDLK_RETURN, [this]() {
        if(m_Cursor < 0) return;
        page().ScrollTo("#row-" + std::to_string(m_Cursor));
        open_job_picker(job_cell_name(m_Cursor, m_Night), m_Night);
    });
    on_key(SDLK_Z, [this]() { set_shift(SHIFT_DAY); });
    on_key(SDLK_C, [this]() { set_shift(SHIFT_NIGHT); });
    on_key(SDLK_E, [this]() { step_job(-1); });
    on_key(SDLK_Q, [this]() { step_job(1); });
    on_key(SDLK_W, [this]() { step_job_type(-1); });
    on_key(SDLK_S, [this]() { step_job_type(1); });
    for(auto key : {SDLK_L, SDLK_R}) on_key(key, [this, key]() {
        for(const auto& link : m_View.links) if(link.key == (key == SDLK_L ? "L" : "R")) { push_window(link.window); return; }
    });
}

std::string cScreenGirls::job_cell_name(int row, bool night) { return "#row-" + std::to_string(row) + (night ? " .night" : " .day"); }

// ---------------------------------------------------------------------------------------------------------------------
//  What the screen shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenGirls::init(bool back)
{
    m_JobPicker->Close();
    page().Blur();
    auto& building = active_building();
    auto& v = m_View;
    if(m_Building != &building || !back) {
        m_Chosen.clear();
        v.search.clear();
        v.tab = ALL;
    }
    if(m_Building != &building) {
        m_Building = &building;
        v.sort.clear();
        m_Night = !has_shifts(building.type());
    }

    const auto kind = kind_of(building.type());
    m_JobFilters = kind.jobs;
    v.job_heads.clear();
    if(has_shifts(building.type())) v.job_heads = {{"day", "Day job", ""}, {"night", "Night job", ""}};
    else v.job_heads = {{"night", "Job", ""}};
    v.stat_heads = {{"stat0", "Health", ""}, {"stat1", "Happiness", ""}, {"stat2", "Tiredness", ""}};
    v.number_heads.clear();
    for(const auto& column : kind.columns) v.number_heads.push_back({"number" + std::to_string(v.number_heads.size()), column.label, column.name});
    v.links.clear();
    if(building.type() == BuildingType::ARENA) {
        v.links = {{"League", icon_file("list"), "League", "L", "Where your fighters stand, whom they fight next, and the tables of all leagues."},
                   {"Kit", icon_file("items"), "Kit", "", "Weapons, armor, accessories and draughts for your fighters: order them in the workshop or buy them in the town."}};
    } else if(building.type() == BuildingType::THEATRE) {
        v.links = {{"Repertoire", icon_file("list"), "Repertoire", "R", "The plays of your theatre."}};
    }

    read_girls();
    // the one who was shown last, e.g. in her details
    const auto last = selected_girl();
    if(back && last && last->m_Building == &building && !m_Chosen.count(last->GetID())) m_Chosen = {last->GetID()};
    if(m_Chosen.empty() && !m_Rows.empty()) m_Chosen = {m_Rows.front().girl};
    m_Cursor = -1;
    for(const auto& row : m_Rows) if(m_Cursor < 0 && m_Chosen.count(row.girl)) m_Cursor = row.id;
    refresh();
    if(m_Cursor >= 0) page().ScrollTo("#row-" + std::to_string(m_Cursor));
}

void cScreenGirls::read_girls()
{
    auto& building = active_building();
    m_Rows.clear();
    for(int i = 0; i < building.num_girls(); ++i) m_Rows.push_back(read_girl(*building.get_girl(i), i));
    // those who are gone are not chosen any more
    std::set<std::uint64_t> here;
    for(const auto& row : m_Rows) if(m_Chosen.count(row.girl)) here.insert(row.girl);
    m_Chosen = std::move(here);

    auto& v = m_View;
    v.building = building.name();
    v.about = std::string(get_building_type_name(building.type())) + DOT + count(building.num_rooms(), "room", "rooms") + DOT +
              count(building.num_girls(), "girl", "girls");
    v.icon = icon_file(hud_building_icon(building.type()));
    v.free_rooms = building.free_rooms() > 0 ? count(building.free_rooms(), "free room", "free rooms") : "";
    auto number = [&](bool sRow::* what) { return int(std::count_if(m_Rows.begin(), m_Rows.end(), [&](const sRow& row) { return row.*what; })); };
    const int all = int(m_Rows.size()), slaves = number(&sRow::slave);
    v.tabs = {{"All", all}, {"Needs attention", number(&sRow::attention)}, {"Slaves", slaves}, {"Free", all - slaves}, {"Day off", number(&sRow::resting)}};
}

cScreenGirls::sJob cScreenGirls::read_job(const sGirl& girl, bool night) const
{
    const JOBS job = girl.get_job(night);
    sJob result;
    result.night = night ? 1 : 0;
    result.text = girl.GetDetail(night ? "NightJob" : "DayJob").fmt_;
    const bool rests = job == JOB_RESTING || job == JOB_UNSET || job >= NUM_JOBS;
    result.letter = rests ? "" : job_rating(girl, job).letter;
    result.css = std::string("job ") + (night ? "night" : "day") + (rests ? " rests" : "");
    result.tip = rests ? "Click to give her work." : g_Game->job_manager().get_job_info(job).Description;
    return result;
}

cScreenGirls::sRow cScreenGirls::read_girl(sGirl& girl, int id) const
{
    sRow row;
    row.id = id;
    row.girl = girl.GetID();
    row.name = girl.FullName();
    row.letters = initials(row.name);
    row.face = int(girl.GetID() % NUM_FACES);
    row.slave = girl.is_slave();
    row.resting = girl.get_job(false) == JOB_RESTING && girl.get_job(true) == JOB_RESTING;
    row.refuse = girl.job_refuse_chance();
    row.refuse_tone = row.refuse >= REFUSES_OFTEN ? "text-warn" : "";
    row.chips = attention_chips(girl, row.refuse);
    row.attention = !row.chips.empty();
    if(girl.is_slave()) row.chips.push_back({"Slave", "slave"});
    if(girl.is_pregnant()) row.chips.push_back({"Pregnant", "info"});
    if(is_addict(girl)) row.chips.push_back({"Addict", "warn"});
    if(has_shifts(m_Building->type())) row.jobs.push_back(read_job(girl, false));
    row.jobs.push_back(read_job(girl, true));
    row.stats = {stat("Health", girl.health()), stat("Happiness", girl.happiness()), stat("Tiredness", girl.tiredness(), true)};
    for(const auto& column : kind_of(m_Building->type()).columns) {
        const auto data = girl.GetDetail(column.detail);
        const int* value = std::get_if<int>(&data.val_);
        const std::string text = data.fmt_;
        row.numbers.push_back({!text.empty() && text.back() == '%' ? text.substr(0, text.size() - 1) : text,
                               value ? *value : text.empty() ? 0 : int(text.front())});
    }
    return row;
}

void cScreenGirls::refresh()
{
    fill_rows();
    fill_card();
    page().Refresh();
    update_image();
}

void cScreenGirls::fill_rows()
{
    auto& v = m_View;
    v.rows.clear();
    const std::string search = lower(v.search);
    for(auto& row : m_Rows) {
        row.chosen = m_Chosen.count(row.girl) > 0;
        for(auto& job : row.jobs) {
            const bool active = row.id == m_Cursor && job.night == int(m_Night);
            const auto mark = job.css.find(" active");
            if(active && mark == std::string::npos) job.css += " active";
            else if(!active && mark != std::string::npos) job.css.erase(mark);
        }
        if((v.tab == ATTENTION && !row.attention) || (v.tab == SLAVES && !row.slave) || (v.tab == FREE && row.slave) || (v.tab == DAY_OFF && !row.resting)) continue;
        if(!search.empty()) {
            std::string text = row.name;
            for(const auto& job : row.jobs) text += " " + job.text;
            if(lower(text).find(search) == std::string::npos) continue;
        }
        v.rows.push_back(row);
    }

    auto sort_by = [&](auto value) {
        std::stable_sort(v.rows.begin(), v.rows.end(), [&](const sRow& a, const sRow& b) { return v.down ? value(b) < value(a) : value(a) < value(b); });
    };
    const int column = v.sort.empty() ? 0 : v.sort.back() - '0';
    if(v.sort == "name") sort_by([](const sRow& row) { return lower(row.name); });
    else if(v.sort == "day") sort_by([](const sRow& row) { return row.jobs.front().text; });
    else if(v.sort == "night") sort_by([](const sRow& row) { return row.jobs.back().text; });
    else if(v.sort == "refuse") sort_by([](const sRow& row) { return row.refuse; });
    else if(v.sort.rfind("stat", 0) == 0) sort_by([&](const sRow& row) { return row.stats[column].value; });
    else if(v.sort.rfind("number", 0) == 0) sort_by([&](const sRow& row) { return row.numbers[column].value; });

    v.num_chosen = int(m_Chosen.size());
    v.nobody = m_Rows.empty() ? "Nobody is here yet." : !search.empty() ? "Nobody fits your search." : v.tab == ATTENTION ? "All is well: nobody needs your attention." :
               "Nobody of this kind is here.";
}

void cScreenGirls::fill_card()
{
    auto& v = m_View;
    for(auto* chips : {&v.chips, &v.traits}) chips->clear();
    v.stats.clear();
    v.facts.clear();
    v.shifts.clear();
    v.warning.clear();
    v.note.clear();
    v.mood.clear();
    v.kind = "none";
    m_Girl = nullptr;
    const auto girls = chosen();
    if(girls.empty()) return;
    if(girls.size() == 1) fill_girl(*girls.front());
    else fill_many(girls);
    fill_actions(girls);
}

void cScreenGirls::fill_girl(sGirl& girl)
{
    auto& v = m_View;
    v.kind = "girl";
    m_Girl = girl.shared_from_this();
    const auto& row = *std::find_if(m_Rows.begin(), m_Rows.end(), [&](const sRow& one) { return one.girl == girl.GetID(); });
    v.name = row.name;
    v.chips = row.chips;
    if(girl.is_pregnant()) {
        const int weeks = girl.get_preg_duration() - girl.m_WeeksPreg;
        const auto chip = std::find_if(v.chips.begin(), v.chips.end(), [](const sChip& one) { return one.text == "Pregnant"; });
        if(chip != v.chips.end()) chip->text = std::string(girl.carrying_players_child() ? "Your child" : "Child") + " in " + count(weeks, "week", "weeks");
    } else if(girl.m_PregCooldown > 0) {
        v.chips.push_back({"Can't get pregnant for " + count(girl.m_PregCooldown, "week", "weeks"), ""});
    } else if(is_virgin(girl)) {
        v.chips.push_back({"Virgin", ""});
    }
    v.chips.push_back({"Level " + std::to_string(girl.level()), ""});

    v.shifts = row.jobs;
    const JOBS job = girl.get_job(m_Night);
    v.note = g_Game->job_manager().get_job_info(job).Description;
    v.warning = treatment_warning(girl, job);
    v.stats = row.stats;
    v.stats.push_back(stat("Obedience", girl.obedience()));
    const auto columns = kind_of(m_Building->type()).columns;
    for(std::size_t i = 0; i < columns.size(); ++i) v.facts.push_back({row.numbers[i].text, 0, column_name(columns[i])});
    v.facts.push_back({std::to_string(row.refuse) + " %", 0, "Refuses"});
    for(const auto& info : girl.get_trait_info()) {
        if(info.active && info.trait) v.traits.push_back({info.trait->display_name(), info.type == traits::sTraitInfo::DYNAMIC ? "info" : "", info.trait->desc()});
    }
    v.mood = cGirls::GetGirlMood(girl) + (girl.m_Desc.empty() ? "" : "\n" + girl.m_Desc);
}

void cScreenGirls::fill_many(const std::vector<sGirl*>& girls)
{
    auto& v = m_View;
    const int number = int(girls.size());
    v.kind = "many";
    v.name = std::to_string(number) + " girls";
    v.note = names(girls) + ".";
    const int slaves = int(std::count_if(girls.begin(), girls.end(), [](const sGirl* girl) { return girl->is_slave(); }));
    if(slaves > 0) v.chips.push_back({count(slaves, "slave", "slaves"), "slave"});
    if(slaves < number) v.chips.push_back({count(number - slaves, "free girl", "free girls"), ""});
    for(const auto& head : v.job_heads) {
        const bool night = head.id == "night";
        sJob job = read_job(*girls.front(), night);
        // each of them has a mark of her own
        job.letter.clear();
        std::set<JOBS> different;
        for(const auto* girl : girls) different.insert(girl->get_job(night));
        if(different.size() > 1) {
            job.text = std::to_string(different.size()) + " different jobs";
            job.css = night ? "job night" : "job day";
            job.tip = "Click to give all of them the same job.";
        }
        v.shifts.push_back(job);
    }
    auto average = [&](auto value) {
        int sum = 0;
        for(const auto* girl : girls) sum += value(*girl);
        return sum / number;
    };
    v.stats = {stat("Health", average([](const sGirl& girl) { return girl.health(); })),
               stat("Happiness", average([](const sGirl& girl) { return girl.happiness(); })),
               stat("Tiredness", average([](const sGirl& girl) { return girl.tiredness(); }), true),
               stat("Obedience", average([](const sGirl& girl) { return girl.obedience(); }))};
}

void cScreenGirls::fill_actions(const std::vector<sGirl*>& girls)
{
    auto& v = m_View;
    const bool one = girls.size() == 1;
    v.details_not = std::all_of(girls.begin(), girls.end(), [](const sGirl* girl) { return girl->is_dead(); }) ? "She is dead." : "";
    const auto slaves = chosen_slaves();
    const auto to_fire = chosen_to_fire();
    v.free_not = v.sell_not = slaves.empty() ? one ? "She is not a slave." : "None of them is a slave." : "";
    if(!slaves.empty()) {
        for(auto* girl : slaves) cGirls::UpdateAskPrice(*girl, false);
        int gold = 0;
        for(const int price : g_Game->league().transfers().sale_prices(slaves)) gold += price;
        v.sell_text = (one ? "She brings " : slaves.size() == 1 ? "One slave brings " : std::to_string(slaves.size()) + " slaves bring ") +
                      std::to_string(gold) + " gold.";
    } else {
        v.sell_text.clear();
    }
    v.fire_not.clear();
    v.fire_text.clear();
    if(!to_fire.empty()) v.fire_text = one ? "She leaves you for good." : to_fire.size() == 1 ? "One free girl leaves you for good." :
                                       std::to_string(to_fire.size()) + " free girls leave you for good.";
    else if(one && family::is_wife(*girls.front())) v.fire_not = "She is your wife. To part, talk to her about the two of you.";
    else v.fire_not = one && girls.front()->is_dead() ? "She is dead." : "Slaves are sold, not fired.";
}

void cScreenGirls::update_image()
{
    if(!m_Girl) {
        HideWidget(m_MainImageId, true);
        return;
    }
    place_picture();
    UpdateImage(EImageBaseType::PORTRAIT);
}

// ---------------------------------------------------------------------------------------------------------------------
//  Who is chosen
// ---------------------------------------------------------------------------------------------------------------------

std::vector<sGirl*> cScreenGirls::chosen() const
{
    std::vector<sGirl*> girls;
    auto& building = active_building();
    for(int i = 0; i < building.num_girls(); ++i) {
        sGirl* girl = building.get_girl(i);
        if(m_Chosen.count(girl->GetID())) girls.push_back(girl);
    }
    return girls;
}

std::vector<sGirl*> cScreenGirls::chosen_slaves() const
{
    auto girls = chosen();
    girls.erase(std::remove_if(girls.begin(), girls.end(), [](const sGirl* girl) { return girl->is_dead() || !girl->is_slave(); }), girls.end());
    return girls;
}

std::vector<sGirl*> cScreenGirls::chosen_to_fire() const
{
    auto girls = chosen();
    girls.erase(std::remove_if(girls.begin(), girls.end(), [](const sGirl* girl) {
        return girl->is_dead() || girl->is_slave() || family::is_wife(*girl);
    }), girls.end());
    return girls;
}

void cScreenGirls::choose(int id, bool add)
{
    if(id < 0 || id >= int(m_Rows.size())) return;
    const auto girl = m_Rows[id].girl;
    if(!add) m_Chosen = {girl};
    else if(!m_Chosen.erase(girl)) m_Chosen.insert(girl);
    m_Cursor = id;
    refresh();
}

void cScreenGirls::click_row(const cRmlPage::sAction& action)
{
    const auto& rows = m_View.rows;
    auto row_of = [&](int id) { return std::find_if(rows.begin(), rows.end(), [&](const sRow& row) { return row.id == id; }); };
    const auto from = row_of(m_Cursor), to = row_of(action.number());
    if(action.shift && from != rows.end() && to != rows.end()) {
        for(auto row = std::min(from, to); row <= std::max(from, to); ++row) m_Chosen.insert(row->girl);
        m_Cursor = action.number();
        refresh();
    } else {
        choose(action.number(), action.ctrl);
    }
}

void cScreenGirls::step(int direction)
{
    const auto& rows = m_View.rows;
    if(rows.empty()) return;
    const auto now = std::find_if(rows.begin(), rows.end(), [&](const sRow& row) { return row.id == m_Cursor; });
    const int last = int(rows.size()) - 1;
    const auto& next = rows[now == rows.end() ? (direction > 0 ? 0 : last) : std::clamp(int(now - rows.begin()) + direction, 0, last)];
    if(!window_manager().IsShiftHeld()) m_Chosen.clear();
    m_Chosen.insert(next.girl);
    m_Cursor = next.id;
    refresh();
    page().ScrollTo("#row-" + std::to_string(m_Cursor));
}

void cScreenGirls::view_details(int id)
{
    if(id >= 0 && id < int(m_Rows.size()) && !m_Chosen.count(m_Rows[id].girl)) choose(id);
    auto& building = active_building();
    sGirl* first = nullptr;
    for(auto* girl : chosen()) if(!first && !girl->is_dead()) first = girl;
    if(!first) return;
    // the details go through the chosen ones, or through all in the table if only one is chosen
    reset_cycle_list();
    for(const auto& row : m_View.rows) {
        sGirl* girl = building.get_girl(row.id);
        if(!girl->is_dead() && (m_Chosen.size() == 1 || row.chosen)) add_to_cycle_list(girl->shared_from_this());
    }
    if(id >= 0 && !building.get_girl(id)->is_dead()) first = building.get_girl(id);
    if(!cycle_to(first)) {
        // the search does not show her
        reset_cycle_list();
        add_to_cycle_list(first->shared_from_this());
    }
    push_window("Girl Details");
}

// ---------------------------------------------------------------------------------------------------------------------
//  Jobs
// ---------------------------------------------------------------------------------------------------------------------

void cScreenGirls::set_shift(bool night)
{
    if(!has_shifts(active_building().type())) return;
    m_Night = night;
    refresh();
}

void cScreenGirls::open_job_picker(const std::string& anchor, bool night)
{
    set_shift(night);
    auto girls = chosen();
    if(girls.empty()) return;
    const SDL_Rect cell = page().area(anchor);
    auto& building = active_building();
    m_JobPicker->Open(std::move(girls), building, night, m_JobFilters, cell.w > 0 ? cell : page().area("#rows"),
                      [this](JOBS job, bool both_shifts) { assign(job, both_shifts); },
                      [&building](EJobFilter group) { return group_note(group, building); });
}

bool cScreenGirls::fits_shift(JOBS job) const
{
    auto& manager = g_Game->job_manager();
    if(manager.get_job_name(job).empty() || !manager.get_job(job)) return false;
    return manager.get_job_info(job).Shift != (m_Night ? EJobShift::DAY : EJobShift::NIGHT);
}

void cScreenGirls::step_job(int steps)
{
    if(m_Cursor < 0) return;
    std::vector<JOBS> jobs;
    for(EJobFilter filter : m_JobFilters) {
        for(JOBS job : g_Game->job_manager().get_filter(filter).Contents) {
            if(fits_shift(job) && std::find(jobs.begin(), jobs.end(), job) == jobs.end()) jobs.push_back(job);
        }
    }
    if(jobs.empty()) return;
    const auto at = std::find(jobs.begin(), jobs.end(), active_building().get_girl(m_Cursor)->get_job(m_Night));
    const int index = at == jobs.end() ? (steps > 0 ? -1 : int(jobs.size())) : int(at - jobs.begin());
    assign(jobs[std::clamp(index + steps, 0, int(jobs.size()) - 1)], false);
}

void cScreenGirls::step_job_type(int steps)
{
    if(m_Cursor < 0) return;
    auto& manager = g_Game->job_manager();
    const JOBS current = active_building().get_girl(m_Cursor)->get_job(m_Night);
    const auto group = std::find_if(m_JobFilters.begin(), m_JobFilters.end(), [&](EJobFilter filter) { return manager.is_in_filter(filter, current); });
    // the first job of the next group that has one for this shift
    for(int i = (group == m_JobFilters.end() ? 0 : int(group - m_JobFilters.begin())) + steps; i >= 0 && i < int(m_JobFilters.size()); i += steps) {
        for(JOBS job : manager.get_filter(m_JobFilters[i]).Contents) {
            if(!fits_shift(job)) continue;
            assign(job, false);
            return;
        }
    }
}

void cScreenGirls::assign(JOBS job, bool both_shifts)
{
    auto& manager = g_Game->job_manager();
    const EJobShift shift = both_shifts || manager.is_full_time(job) ? EJobShift::FULL : m_Night ? EJobShift::NIGHT : EJobShift::DAY;
    for(sGirl* girl : chosen()) {
        // the game says why it cannot be done
        if(const auto error = manager.assign_job(*girl, job, shift); !error.empty()) g_Game->notify(error, COLOR_WARNING);
    }
    read_girls();
    refresh();
}

// ---------------------------------------------------------------------------------------------------------------------
//  Those who leave
// ---------------------------------------------------------------------------------------------------------------------

void cScreenGirls::free_girls()
{
    auto girls = chosen_slaves();
    if(girls.empty()) return;
    const bool one = girls.size() == 1;
    input_choice("You want to grant " + names(girls) + (one ? " her" : " their") + " freedom. Do you throw a party for it?",
                 {one ? "Just free her" : "Just free them", "Throw a freedom party [" + std::to_string(100 * girls.size()) + "G]",
                  one ? "Keep her as a slave" : "Keep them as slaves"},
                 [this, girls](int selected) {
        if(selected != 0 && selected != 1) return;
        cGirls::FreeGirls(girls, selected == 1);
        init(true);
    });
}

void cScreenGirls::sell_girls()
{
    const auto girls = chosen_slaves();
    if(girls.empty()) return;
    std::string question = "Sell " + names(girls) + "?\n" + std::string(m_View.sell_text);
    for(const auto* girl : girls) {
        if(freedom::promised(*girl)) question += "\nYou have promised " + girl->FullName() + " her freedom. If you sell her, you break your word.";
    }
    input_confirm([this, girls]() {
        cGirls::SellSlaves(girls);
        init(true);
    }, question, "Sell", true);
}

void cScreenGirls::fire_girls()
{
    const auto girls = chosen_to_fire();
    if(girls.empty()) return;
    input_confirm([this, girls]() {
        cGirls::FireGirls(girls);
        init(true);
    }, "Fire " + names(girls) + "?\n" + std::string(m_View.fire_text), "Fire", true);
}

// ---------------------------------------------------------------------------------------------------------------------
//  The open job list
// ---------------------------------------------------------------------------------------------------------------------

void cScreenGirls::Draw(const CGraphics& gfx)
{
    cRmlScreen::Draw(gfx);
    m_JobPicker->Draw();
}

void cScreenGirls::MouseClick(int x, int y, bool down)
{
    if(m_JobPicker->IsOpen() && m_JobPicker->HandleClick(x, y, down)) return;
    cRmlScreen::MouseClick(x, y, down);
}

void cScreenGirls::MouseWheel(int x, int y, bool down)
{
    if(m_JobPicker->IsOpen()) m_JobPicker->HandleWheel(x, y, down);
    else cRmlScreen::MouseWheel(x, y, down);
}

void cScreenGirls::UpdateWindow(int x, int y)
{
    if(m_JobPicker->IsOpen()) m_JobPicker->HandleMouseMove(x, y);
    else cRmlScreen::UpdateWindow(x, y);
}

void cScreenGirls::OnKeyPress(sKeyPress key)
{
    if(!m_JobPicker->IsOpen()) {
        cRmlScreen::OnKeyPress(key);
        return;
    }
    // it takes all keys, so that typing filters it
    m_JobPicker->HandleKey(key);
    MarkKeyHandled();
}

void cScreenGirls::TextInput(const char* text) { if(!m_JobPicker->IsOpen()) cRmlScreen::TextInput(text); }

bool cScreenGirls::OnTabKey(bool backwards) { return m_JobPicker->IsOpen() || cRmlScreen::OnTabKey(backwards); }

bool cScreenGirls::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    return !m_JobPicker->IsOpen() && cRmlScreen::GetCustomTooltip(x, y, key, content);
}
