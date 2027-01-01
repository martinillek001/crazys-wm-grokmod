/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
 * who meet on http://pinkpetal.org     // old site: http://pinkpetal .co.cc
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
#pragma once

#ifndef CRAZYS_WM_MOD_BUILDINGSCREENMANAGEMENT_H
#define CRAZYS_WM_MOD_BUILDINGSCREENMANAGEMENT_H

#include <map>
#include <memory>
#include <utility>
#include <vector>
#include "cGameWindow.h"
#include "Constants.h"

class cJobManager;
class cJobPicker;

class IBuildingScreenManagement : public cGameWindow
{
public:
    IBuildingScreenManagement(BuildingType type, const char * base_file);
    ~IBuildingScreenManagement() override;

    void process() override;
    bool ShowsGirl(const sGirl& girl) override { return selected_girl == &girl; }

    // for tests
    cJobPicker& job_picker() { return *m_JobPicker; }
    bool is_night_shift() const { return Day0Night1; }
    int girl_table_id() const { return girllist_id; }
protected:
    void update_image();
    void ViewSelectedGirl();

    void add_job_filter(EJobFilter filter);
    cJobManager& job_manager();

    int curbrothel_id = -1;        // Current Brothel text
    int girllist_id   = -1;        // Girls listbox
    int jobdesc_id    = -1;        // the job of the selected girl in the active shift

    sGirl* selected_girl = nullptr;

    void set_ids() override;

protected:
    std::string job_change_message(const sGirl& girl, JOBS new_job);
private:
    void OnKeyPress(sKeyPress keysym) override;
    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;

    int girldesc_id;        // Girl Description text
    int firegirl_id;        // Fire Girl button
    int freeslave_id;        // Free Slave Button
    int sellslave_id;        // Sell Slave button
    int viewdetails_id;        // View Details button

    /// What the job list says about a group of jobs, e.g. that the clinic needs a doctor.
    virtual std::string get_job_description(EJobFilter selection);

    void init(bool back) override;

    void free_girls();
    void fire_girls();

    BuildingType m_Type;

    sGirl* m_LastSelection = nullptr;

    std::vector<EJobFilter> m_JobFilters;

    // jobs in the girls table
    /// The keyboard works on the day (Z) or the night (C) job; a click on a job cell picks its shift too.
    void SetShift(bool night);
    void open_job_picker(int row, bool night);
    /// Q and E: the previous or next job of this building in this shift, for all selected girls.
    void step_job(int steps);
    /// W and S: the first job of the previous or next group.
    void step_job_type(int steps);
    void assign_to_selected(JOBS job, bool both_shifts);
    /// The jobs of this building that can be done in the active shift, in the order of the job list.
    std::vector<JOBS> shift_jobs() const;
    std::vector<int> selected_rows();
    void update_job_description();
    void refresh_row(int index);
    /// The rating letters of the day and the night job of the girl in a row, worked out when first drawn.
    const std::pair<std::string, std::string>& row_ratings(int row);

    std::unique_ptr<cJobPicker> m_JobPicker;
    std::map<int, std::pair<std::string, std::string>> m_Ratings;
protected:
    bool Day0Night1 = SHIFT_DAY;

    void assign_job(sGirl& girl, JOBS new_job, int girl_selection, bool fulltime);

    void on_select_girl(int selection);
};

struct CBuildingManagementScreenDispatch: public cInterfaceWindow
{
    CBuildingManagementScreenDispatch();
    void load() {};
    void process() override {}
    void init(bool back) override;
};

// the specialized screens

/// The girls of the arena; the league has a screen of its own.
class cScreenArenaManagement : public IBuildingScreenManagement
{
private:
    void set_ids() override;
public:
    cScreenArenaManagement();
};

class cScreenFarmManagement : public IBuildingScreenManagement
{
public:
    cScreenFarmManagement();
};

class cScreenCasinoManagement : public IBuildingScreenManagement
{
public:
    cScreenCasinoManagement();
};

class cScreenSchoolManagement : public IBuildingScreenManagement
{
public:
    cScreenSchoolManagement();
};

class cScreenWorkshopManagement : public IBuildingScreenManagement
{
public:
    cScreenWorkshopManagement();
};

class cScreenClinicManagement : public IBuildingScreenManagement
{
private:
    std::string get_job_description(EJobFilter selection) override;
public:
    cScreenClinicManagement();
};

class cScreenGirlManagement : public IBuildingScreenManagement
{
public:
    cScreenGirlManagement();
};

class cScreenHouseManagement : public IBuildingScreenManagement
{
public:
    cScreenHouseManagement();
};

/// Stage 4: the girls of the theatre; the repertoire has a screen of its own.
class cScreenTheatreManagement : public IBuildingScreenManagement
{
private:
    void set_ids() override;
public:
    cScreenTheatreManagement();
};


#endif //CRAZYS_WM_MOD_BUILDINGSCREENMANAGEMENT_H
