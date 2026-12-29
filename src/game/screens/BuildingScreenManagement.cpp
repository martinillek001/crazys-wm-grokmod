#include <algorithm>
#include "BuildingScreenManagement.h"
#include "cJobPicker.h"
#include "interface/cWindowManager.h"
#include "buildings/cBuilding.h"
#include "widgets/IListBox.h"
#include "cTariff.h"
#include "InterfaceProcesses.h"
#include "IGame.h"
#include "FreedomFight.h"
#include "League.h"
#include "buildings/queries.h"
#include "character/cPlayer.h"
#include <sstream>
#include <CLog.h>
#include "jobs/cJobManager.h"
#include "jobs/IGenericJob.h"
#include "cGirls.h"
#include "Family.h"

namespace settings {
    extern const char* USER_ACCOMODATION_FREE;
    extern const char* USER_ACCOMODATION_SLAVE;
}

extern    bool            g_AltKeys;    // New hotkeys --PP

namespace {
    const char* const DAY_COLUMN = "DayJob";
    const char* const NIGHT_COLUMN = "NightJob";

    bool shift_allows(const sJobInfo& info, bool night) {
        return !(info.Shift == EJobShift::DAY && night) && !(info.Shift == EJobShift::NIGHT && !night);
    }
}


IBuildingScreenManagement::IBuildingScreenManagement(BuildingType type, const char * base_file) :
        cGameWindow(base_file), m_Type(type), m_JobPicker(std::make_unique<cJobPicker>())
{
}

IBuildingScreenManagement::~IBuildingScreenManagement() = default;


void IBuildingScreenManagement::process()
{
}

void IBuildingScreenManagement::update_image()
{
    if (selected_girl)    // Draw a girls profile picture and description when selected
    {
        if (m_LastSelection != selected_girl)
        {
            std::stringstream text;
            text << cGirls::GetGirlMood(*selected_girl) << "\n \n" << selected_girl->m_Desc;
            EditTextItem(text.str(), girldesc_id);
            m_LastSelection = selected_girl;
        }
        PrepareImage(m_MainImageId, *selected_girl, EImageBaseType::PORTRAIT);
        HideWidget(m_MainImageId, false);
    }
    else
    {
        EditTextItem("No Girl Selected", girldesc_id);
        HideWidget(m_MainImageId, true);
    }
}

void IBuildingScreenManagement::ViewSelectedGirl()
{
    if (selected_girl)
    {
        if (selected_girl->is_dead()) return;
        reset_cycle_list();

        if(IsMultiSelected(girllist_id)) {
            // if multiple girls are selected, put them into the selection list
            ForAllSelectedItems(girllist_id, [&](int sel) {
                add_to_cycle_list(active_building().get_girl(sel)->shared_from_this());
            });
        } else {
            // if only a single girl is selected, allow iterating over all
            active_building().girls().apply([this](sGirl& g) {
                if (!g.is_dead()) {
                    add_to_cycle_list(g.shared_from_this());
                }
            });
            cycle_to(selected_girl);
        }
        push_window("Girl Details");
    }
}

void IBuildingScreenManagement::on_select_girl(int selection)
{
    if (selection != -1)
    {
        selected_girl = active_building().get_girl(selection);

        bool freefound = false;
        bool slavefound = false;
        ForAllSelectedItems(girllist_id, [&](int sel) {
            if (active_building().get_girl(sel)->is_slave()) slavefound = true;
            if (!active_building().get_girl(sel)->is_slave()) freefound = true;
        });
        DisableWidget(firegirl_id, !freefound);
        DisableWidget(freeslave_id, !slavefound);
        DisableWidget(sellslave_id, !slavefound);

        DisableWidget(viewdetails_id, false);
    }
    else
    {
        DisableWidget(firegirl_id, true);
        DisableWidget(freeslave_id, true);
        DisableWidget(sellslave_id, true);
        DisableWidget(viewdetails_id, true);
        selected_girl = nullptr;
    }

    update_job_description();
    update_image();
}

void IBuildingScreenManagement::set_ids() {
    m_MainImageId = get_id("GirlImage");
    girldesc_id  = get_id("GirlDescription");
    girllist_id  = get_id("GirlList");

    viewdetails_id = get_id("ViewDetailsButton");
    firegirl_id  = get_id("FireButton");
    freeslave_id = get_id("FreeSlaveButton");
    sellslave_id = get_id("SellSlaveButton");

    jobdesc_id     = get_id("JobDescription");
    curbrothel_id  = get_id("CurrentBrothel");

    auto next_week_id = get_id("Next Week");

    SetButtonCallback(next_week_id, [this]() {
        if (!is_ctrl_held()) { AutoSaveGame(); }
        // need to switch the windows first, so that any new events will show up!
        push_window("Turn Summary");
        g_Game->NextWeek();
    });

    SetButtonCallback(get_id("PrevButton"), [this]() {
        cycle_building(-1);
        replace_window("Girl Management");
    });
    SetButtonCallback(get_id("NextButton"), [this]() {
        cycle_building(1);
        replace_window("Girl Management");
    });

    // setting up button callbacks
    SetButtonCallback(viewdetails_id, [this](){
        ViewSelectedGirl();
    });
    SetButtonCallback(firegirl_id, [this](){  fire_girls(); });
    SetButtonCallback(freeslave_id, [this](){  free_girls(); });
    SetButtonCallback(sellslave_id, [this](){  fire_girls(); });

    // the jobs are changed in the table: a click on a job cell opens the job list, the keys work on the active shift
    AddKeyCallback(SDLK_z, [this]() { SetShift(SHIFT_DAY); });
    AddKeyCallback(SDLK_c, [this]() { SetShift(SHIFT_NIGHT); });
    AddKeyCallback(SDLK_e, [this]() { step_job(-1); });
    AddKeyCallback(SDLK_q, [this]() { step_job(1); });
    AddKeyCallback(SDLK_w, [this]() { step_job_type(-1); });
    AddKeyCallback(SDLK_s, [this]() { step_job_type(1); });
    AddKeyCallback(SDLK_RETURN, [this]() {
        int row = GetSelectedItemFromList(girllist_id);
        if (row >= 0) open_job_picker(row, Day0Night1);
    });

    SetListBoxSelectionCallback(girllist_id, [this](int selection) { on_select_girl(selection); });
    SetListBoxDoubleClickCallback(girllist_id, [this](int sel){
        ViewSelectedGirl();
    });
    SetListBoxHotKeys(girllist_id, g_AltKeys ? SDLK_a : SDLK_UP, g_AltKeys ? SDLK_d : SDLK_DOWN);

    IListBox* table = GetListBox(girllist_id);
    table->SetCellClickCallback([this](int row, const std::string& column) {
        open_job_picker(row, column == NIGHT_COLUMN);
    });
    table->SetCellBadgeProvider([this](int row, const std::string& column, IListBox::sCellBadge& badge) {
        const auto& ratings = row_ratings(row);
        badge.text = column == NIGHT_COLUMN ? ratings.second : ratings.first;
        badge.color = job_rating_color(badge.text);
        return !badge.text.empty();
    });
}

const std::pair<std::string, std::string>& IBuildingScreenManagement::row_ratings(int row) {
    auto found = m_Ratings.find(row);
    if (found != m_Ratings.end()) return found->second;
    std::pair<std::string, std::string> ratings;
    if (sGirl* girl = active_building().get_girl(row)) {
        // resting and unset jobs show no rating
        auto letter = [&](JOBS job) {
            return (job == JOB_RESTING || job == JOB_UNSET || job >= NUM_JOBS) ? std::string{} : job_rating(*girl, job).letter;
        };
        ratings = {letter(girl->get_job(false)), letter(girl->get_job(true))};
    }
    return m_Ratings[row] = ratings;
}

std::vector<int> IBuildingScreenManagement::selected_rows() {
    std::vector<int> rows;
    ForAllSelectedItems(girllist_id, [&](int sel) { rows.push_back(sel); });
    return rows;
}

void IBuildingScreenManagement::SetShift(bool night)
{
    Day0Night1 = night;
    GetListBox(girllist_id)->SetActiveColumn(night ? NIGHT_COLUMN : DAY_COLUMN);
    update_job_description();
}

void IBuildingScreenManagement::open_job_picker(int row, bool night)
{
    SetShift(night);
    std::vector<sGirl*> girls;
    for (int sel : selected_rows()) {
        if (sGirl* girl = active_building().get_girl(sel)) girls.push_back(girl);
    }
    // a click on a row that is not selected works on that girl only
    sGirl* clicked = active_building().get_girl(row);
    if (clicked && std::find(girls.begin(), girls.end(), clicked) == girls.end()) girls = {clicked};
    if (girls.empty()) return;

    SDL_Rect anchor = GetListBox(girllist_id)->GetCellRect(row, night ? NIGHT_COLUMN : DAY_COLUMN);
    if (anchor.w == 0) {
        auto* table = GetListBox(girllist_id);
        anchor = SDL_Rect{table->GetXPos(), table->GetYPos(), table->GetWidth(), 0};
    }
    m_JobPicker->Open(std::move(girls), active_building(), night, m_JobFilters, anchor,
                      [this](JOBS job, bool both_shifts) { assign_to_selected(job, both_shifts); },
                      [this](EJobFilter group) { return get_job_description(group); });
}

std::vector<JOBS> IBuildingScreenManagement::shift_jobs() const
{
    std::vector<JOBS> jobs;
    auto& manager = g_Game->job_manager();
    for (EJobFilter filter : m_JobFilters) {
        for (JOBS job : manager.get_filter(filter).Contents) {
            if (manager.get_job_name(job).empty() || !manager.get_job(job)) continue;
            if (!shift_allows(manager.get_job_info(job), Day0Night1)) continue;
            if (std::find(jobs.begin(), jobs.end(), job) == jobs.end()) jobs.push_back(job);
        }
    }
    return jobs;
}

void IBuildingScreenManagement::step_job(int steps)
{
    if (!selected_girl) return;
    auto jobs = shift_jobs();
    if (jobs.empty()) return;
    auto at = std::find(jobs.begin(), jobs.end(), selected_girl->get_job(Day0Night1));
    int index = at == jobs.end() ? (steps > 0 ? -1 : (int)jobs.size()) : (int)(at - jobs.begin());
    index = std::max(0, std::min(index + steps, (int)jobs.size() - 1));
    assign_to_selected(jobs[index], false);
}

void IBuildingScreenManagement::step_job_type(int steps)
{
    if (!selected_girl || m_JobFilters.empty()) return;
    auto& manager = g_Game->job_manager();
    JOBS current = selected_girl->get_job(Day0Night1);
    int group = 0;
    for (int i = 0; i < (int)m_JobFilters.size(); ++i) {
        if (manager.is_in_filter(m_JobFilters[i], current)) { group = i; break; }
    }
    // the first job of the next group that has one for this shift
    for (int i = group + steps; i >= 0 && i < (int)m_JobFilters.size(); i += steps) {
        for (JOBS job : manager.get_filter(m_JobFilters[i]).Contents) {
            if (manager.get_job_name(job).empty() || !manager.get_job(job)) continue;
            if (!shift_allows(manager.get_job_info(job), Day0Night1)) continue;
            assign_to_selected(job, false);
            return;
        }
    }
}

void IBuildingScreenManagement::assign_to_selected(JOBS job, bool both_shifts)
{
    bool fulltime = both_shifts || job_manager().is_full_time(job);
    for (int sel : selected_rows()) {
        if (sGirl* girl = active_building().get_girl(sel)) assign_job(*girl, job, sel, fulltime);
    }
    update_job_description();
}

void IBuildingScreenManagement::assign_job(sGirl& girl, JOBS new_job, int girl_selection, bool fulltime)
{
    EJobShift shift = Day0Night1 ? EJobShift::NIGHT : EJobShift::DAY;
    if(fulltime)
        shift = EJobShift::FULL;

    // the game says why it cannot be done
    if (auto error = job_manager().assign_job(girl, new_job, shift); !error.empty()) {
        g_Game->notify(error, COLOR_WARNING);
        return;
    }
    refresh_row(girl_selection);
}

void IBuildingScreenManagement::refresh_row(int index)
{
    sGirl* girl = active_building().get_girl(index);
    if (!girl) return;
    m_Ratings.erase(index);
    unsigned int color = (girl->health() <= 30 || girl->tiredness() >= 80 || girl->happiness() <= 30) ? COLOR_WARNING : COLOR_NEUTRAL;
    GetListBox(girllist_id)->UpdateRow(index, girl, color);
}

void IBuildingScreenManagement::update_job_description()
{
    if (jobdesc_id < 0) return;
    if (!selected_girl) {
        EditTextItem("", jobdesc_id);
        return;
    }
    JOBS job = selected_girl->get_job(Day0Night1);
    std::stringstream text;
    text << (Day0Night1 ? "Night: " : "Day: ") << job_manager().get_job_name(job);
    if (job != JOB_RESTING && job < NUM_JOBS) {
        text << " (" << job_rating(*selected_girl, job).letter << ")";
    }
    text << ". " << job_manager().get_job_info(job).Description;
    std::string change_msg = job_change_message(*selected_girl, job);
    if (!change_msg.empty()) text << "\n" << change_msg;
    EditTextItem(text.str(), jobdesc_id);
}

std::string IBuildingScreenManagement::job_change_message(const sGirl& girl, JOBS new_job) {
    std::stringstream ss;
    if(girl.get_active_treatment() != JOBS::JOB_UNSET && girl.get_active_treatment() != new_job) {
        ss.str("");
        auto active_treatment = girl.get_active_treatment();
        if (active_treatment == JOB_REHAB )
        {
            ss << "This girl was in Rehab, if you send her somewhere else, she will have to start her Rehab over.";
        } else if (active_treatment == JOB_CUREDISEASES)
        {
            ss << "This girl was getting her disease cured, if you send her somewhere else, she will have to start her treatment over.";
        }
            // conversions
        else if (active_treatment == JOB_SO_STRAIGHT ||
                 active_treatment == JOB_SO_BISEXUAL ||
                 active_treatment == JOB_SO_LESBIAN ||
                 active_treatment == JOB_FAKEORGASM) {
            ss << "This girl was in training for " << job_manager().get_job_name(girl.get_active_treatment())
               << ", if you send her somewhere else, she will have to start her training over.";
        }
            // surgeries
        else
        {
            ss << "This girl was getting ";
            if (active_treatment == JOB_BOOBJOB || active_treatment == JOB_FACELIFT)        ss << "a ";
            else if (active_treatment == JOB_GETABORT || active_treatment == JOB_ASSJOB)    ss << "an ";
            else if (active_treatment == JOB_TUBESTIED)                                     ss << "her ";
            ss << job_manager().get_job_name(girl.get_active_treatment())
               << ", if you send her somewhere else, she will have to start her Surgery over.";
        }
        return ss.str();
    }
    return "";
}

void IBuildingScreenManagement::init(bool back)
{
    Focused();
    m_JobPicker->Close();
    m_Ratings.clear();
    selected_girl = nullptr;

    EditTextItem(active_building().name(), curbrothel_id);
    int selection = GetSelectedItemFromList(girllist_id);

    // clear the lists
    ClearListBox(girllist_id);

    for (int i = 0; i < active_building().num_girls(); i++)    // Add girls to list
    {
        sGirl* gir = active_building().get_girl(i);
        if (selected_girl == gir) selection = i;
        unsigned int item_color = (gir->health() <= 30 || gir->tiredness() >= 80 || gir->happiness() <= 30) ? COLOR_WARNING : COLOR_NEUTRAL;
        GetListBox(girllist_id)->AddRow(i, gir, item_color);
    }

    DisableWidget(firegirl_id, true);
    DisableWidget(freeslave_id, true);
    DisableWidget(sellslave_id, true);
    DisableWidget(viewdetails_id, true);

    if (selection >= 0) while (selection > GetListBoxSize(girllist_id) && selection != -1) selection--;
    SetSelectedItemInList(girllist_id, selection >= 0 ? selection : 0);

    SetShift(Day0Night1);
    update_image();
}

void IBuildingScreenManagement::add_job_filter(EJobFilter filter)
{
    m_JobFilters.push_back(filter);
}

cJobManager& IBuildingScreenManagement::job_manager()
{
    return g_Game->job_manager();
}

void IBuildingScreenManagement::OnKeyPress(SDL_Keysym keysym)
{
    // the open job list takes all keys, so that typing filters it
    if (m_JobPicker->IsOpen()) {
        m_JobPicker->HandleKey(keysym);
        MarkKeyHandled();
        return;
    }

    auto key = keysym.sym;

    // girl list
    if (key == SDLK_SPACE || key == SDLK_KP_ENTER)    {
        ViewSelectedGirl();
    }
    cInterfaceWindowXML::OnKeyPress(keysym);
}

void IBuildingScreenManagement::Draw(const CGraphics& gfx)
{
    cGameWindow::Draw(gfx);
    m_JobPicker->Draw();
}

void IBuildingScreenManagement::MouseClick(int x, int y, bool down)
{
    if (m_JobPicker->IsOpen() && m_JobPicker->HandleClick(x, y, down)) return;
    cGameWindow::MouseClick(x, y, down);
}

void IBuildingScreenManagement::MouseWheel(int x, int y, bool down)
{
    if (m_JobPicker->IsOpen()) {
        m_JobPicker->HandleWheel(x, y, down);
        return;
    }
    cGameWindow::MouseWheel(x, y, down);
}

void IBuildingScreenManagement::UpdateWindow(int x, int y)
{
    if (m_JobPicker->IsOpen()) {
        m_JobPicker->HandleMouseMove(x, y);
        return;
    }
    cGameWindow::UpdateWindow(x, y);
}

std::string IBuildingScreenManagement::get_job_description(EJobFilter selection)
{
    return job_manager().get_filter(selection).Description;
}

void IBuildingScreenManagement::free_girls() {
    std::vector<sGirl*> girls;
    ForAllSelectedItems(girllist_id, [&](int sel){
        sGirl* girl = active_building().get_girl(sel);
        if(!girl->is_dead() && girl->is_slave()) {
            girls.push_back(girl);
        }
    });

    if(girls.empty()) {
        g_LogFile.error("ui", "No living slave girl in selection");
        return;
    }

    std::vector<std::string> options;
    if(girls.size() == 1) {
        options.push_back("Free " + girls.front()->FullName());
        options.emplace_back("Throw a freedom party [100G]");
        options.emplace_back("Keep her as a slave");
    } else {
        options.emplace_back("Just free the slaves");
        options.emplace_back("Throw a freedom party [" + std::to_string(100 * girls.size()) + "G]");
        options.emplace_back("Keep them as slaves");
    }


    std::stringstream ask;
    ask << "You call in ";
    if(girls.size() == 1) {
        ask << girls.front()->FullName() << " because you want to grant her freedom.";
    } else {
        ask << girls.size() << " slaves because you want to grant them their freedom.";
    }

    ask << " Do you want to throw a Freedom Party or just get it over with quickly?";
    g_Game->push_message(ask.str(), COLOR_NEUTRAL);

    input_choice("Is it party time?", std::move(options), [girls=std::move(girls)](int selected) {
        if(selected == 0) {
            cGirls::FreeGirls(girls, false);
        } else if (selected == 1) {
            cGirls::FreeGirls(girls, true);
        }
    });
}

void IBuildingScreenManagement::fire_girls() {
    std::vector<sGirl*> free_girls;
    std::vector<sGirl*> slave_girls;
    std::string wife;
    ForAllSelectedItems(girllist_id, [&](int sel){
        sGirl* girl = active_building().get_girl(sel);
        if(girl->is_dead()) return;
        if(family::is_wife(*girl)) {
            wife = girl->FullName();
        } else if(girl->is_slave()) {
            slave_girls.push_back(girl);
        } else {
            free_girls.push_back(girl);
        }
    });

    if(!wife.empty()) {
        push_notice(wife + " is your wife. To part, talk to her about the two of you.", COLOR_WARNING);
        if(free_girls.empty() && slave_girls.empty()) return;
    }
    if(free_girls.empty() && slave_girls.empty()) {
        g_LogFile.error("ui", "FireGirls called but no live girls selected.");
        return;
    }

    std::string warning;
    for (const sGirl* girl : slave_girls) {
        if (freedom::promised(*girl)) warning = "You have promised " + girl->FullName() + " her freedom. If you sell her, you break your word.";
    }

    std::vector<std::string> options;
    if(!free_girls.empty()) {
        if(free_girls.size() == 1) {
            options.push_back("Fire " + free_girls.front()->FullName());
        } else if(slave_girls.empty()) {
            options.emplace_back("Fire them");
        } else {
            options.emplace_back("Fire the free girls");
        }
    }

    if(!slave_girls.empty()) {
        int price = 0;
        for(const int one : g_Game->league().transfers().sale_prices(slave_girls)) {
            price += one;
        }
        if(slave_girls.size() == 1) {
            options.push_back("Sell " + slave_girls.front()->FullName());
        } else if(free_girls.empty()) {
            options.emplace_back("Sell them");
        } else {
            options.emplace_back("Sell the slaves");
        }
        options.back() += " for " + std::to_string(price);
    }
    options.emplace_back("Do nothing");

    input_choice(warning, options, [free_girls=std::move(free_girls), slave_girls=std::move(slave_girls)](int selected) {
        if(selected == 0) {
            if(!free_girls.empty()) {
                cGirls::FireGirls(free_girls);
            } else {
                cGirls::SellSlaves(slave_girls);
            }
        } else if (selected == 1) {
            if(!free_girls.empty() && !slave_girls.empty()) {
                cGirls::SellSlaves(slave_girls);
            }
            // do nothing
        }
    });
}

void CBuildingManagementScreenDispatch::init(bool back)
{
    auto bt = window_manager().GetActiveBuilding()->type();
    switch(bt) {
    case BuildingType ::BROTHEL:
        replace_window("Girl Management Brothel");
        break;
    case BuildingType::THEATRE:
        replace_window("Girl Management Theatre");
        break;
    case BuildingType::CLINIC:
        replace_window("Girl Management Clinic");
        break;
    case BuildingType::ARENA:
        replace_window("Girl Management Arena");
        break;
    case BuildingType::CASINO:
        replace_window("Girl Management Casino");
        break;
    case BuildingType::HOUSE:
        replace_window("Girl Management House");
        break;
    case BuildingType::FARM:
        replace_window("Girl Management Farm");
        break;
    case BuildingType::SCHOOL:
        replace_window("Girl Management School");
        break;
    case BuildingType::WORKSHOP:
        replace_window("Girl Management Workshop");
        break;
    }
}

CBuildingManagementScreenDispatch::CBuildingManagementScreenDispatch() :
    cInterfaceWindow("BuildingManagementDispatch") {
}


cScreenArenaManagement::cScreenArenaManagement() :
        IBuildingScreenManagement(BuildingType::ARENA, "arena_management_screen.xml")
{
    add_job_filter(JOBFILTER_ARENASTAFF);
    add_job_filter(JOBFILTER_ARENA);
}

void cScreenArenaManagement::set_ids()
{
    IBuildingScreenManagement::set_ids();
    SetButtonHotKey(get_id("LeagueButton"), SDLK_l);
}

// --------------------------------------------------------------------
//                  Farm
// --------------------------------------------------------------------

cScreenFarmManagement::cScreenFarmManagement() :
        IBuildingScreenManagement(BuildingType::FARM, "farm_management_screen.xml")
{
    add_job_filter(JOBFILTER_FARMSTAFF);
    add_job_filter(JOBFILTER_LABORERS);
}



// --------------------------------------------------------------------
//                  School and workshop (stage 2a)
// --------------------------------------------------------------------

cScreenSchoolManagement::cScreenSchoolManagement() :
        IBuildingScreenManagement(BuildingType::SCHOOL, "school_management_screen.xml")
{
    add_job_filter(JOBFILTER_SCHOOL);
}

cScreenWorkshopManagement::cScreenWorkshopManagement() :
        IBuildingScreenManagement(BuildingType::WORKSHOP, "workshop_management_screen.xml")
{
    add_job_filter(JOBFILTER_WORKSHOP);
}

// --------------------------------------------------------------------
//                  Casino
// --------------------------------------------------------------------

cScreenCasinoManagement::cScreenCasinoManagement() :
        IBuildingScreenManagement(BuildingType::CASINO, "casino_management_screen.xml")
{
    add_job_filter(JOBFILTER_CASINO);
}

// --------------------------------------------------------------------
//                  Clinic
// --------------------------------------------------------------------

cScreenClinicManagement::cScreenClinicManagement() :
        IBuildingScreenManagement(BuildingType::CLINIC, "clinic_management_screen.xml")
{
    add_job_filter(JOBFILTER_CLINICSTAFF);
}


std::string cScreenClinicManagement::get_job_description(EJobFilter selection)
{
    std::stringstream jdmessage; jdmessage << job_manager().get_filter(selection).Description;
    if (DoctorNeeded(active_building()))
        jdmessage << "\n*** A Doctor is required to perform any surgeries. ";
    auto& clinic = active_building();
    if ((clinic.num_girls_on_job(JOB_COUNSELOR, 0) < 1 && Num_Patients(clinic, false) > 0) ||
         (clinic.num_girls_on_job(JOB_COUNSELOR, 1) < 1 && Num_Patients(clinic, true) > 0))
        jdmessage << "\n*** A Counselor is required to guide Rehab and Therapy patients. ";
    return jdmessage.str();
}

cScreenGirlManagement::cScreenGirlManagement() :
        IBuildingScreenManagement(BuildingType::BROTHEL, "girl_management_screen.xml")
{
    // add the job filters
    for (unsigned int i = 0; i <= JOBFILTER_BROTHEL; i++)  // temporary limit to job types shown
        add_job_filter((EJobFilter)i);
}


cScreenHouseManagement::cScreenHouseManagement() :
        IBuildingScreenManagement(BuildingType::HOUSE, "house_management_screen.xml")
{
    add_job_filter(JOBFILTER_HOUSE);
    add_job_filter(JOBFILTER_HOUSETTRAINING);
}

// --------------------------------------------------------------------
//                  The theatre (stage 4)
// --------------------------------------------------------------------

cScreenTheatreManagement::cScreenTheatreManagement() :
        IBuildingScreenManagement(BuildingType::THEATRE, "theatre_management_screen.xml")
{
    add_job_filter(JOBFILTER_THEATRE);
}

void cScreenTheatreManagement::set_ids()
{
    IBuildingScreenManagement::set_ids();
    SetButtonHotKey(get_id("RepertoireButton"), SDLK_r);
}
