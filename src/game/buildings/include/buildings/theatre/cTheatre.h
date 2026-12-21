/*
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

#ifndef WM_CTHEATRE_H
#define WM_CTHEATRE_H

#include <map>
#include <memory>
#include <optional>
#include <vector>
#include "buildings/cBuilding.h"
#include "jobs/IBuildingShift.h"
#include "Theatre.h"

/**
 * Stage 4: the theatre (see Theatre.h for the rules). It has rooms for its girls like any building and a hall of its
 * own, which starts at 30 seats and grows by 10 for the price of five rooms. It plays the current play at night and
 * rehearses the next one by day; the jobs tell it during the shift who worked and how well, and at the end of the
 * shift it works out the rehearsal or the show.
 */
struct sTheatre : public cBuilding
{
    sTheatre();
    ~sTheatre() override;

    void auto_assign_job(sGirl& target, std::stringstream& message, bool is_night) override;
    void OnBeginWeek() override;
    void OnEndShift(bool is_night) override;
    std::string meet_no_luck() const override;

    void load_xml(const tinyxml2::XMLElement& root) override;
    void save_xml(tinyxml2::XMLElement& root) const override;

    // --- the hall ------------------------------------------------------------------------------------------------
    int seats() const { return m_Seats; }
    /// The price of ten more seats: five rooms of this building.
    int expansion_cost() const;
    bool can_expand() const { return m_Seats < theatre::MAX_SEATS; }
    /// Pays for ten more seats; false if the hall is at its largest or the player cannot pay.
    bool expand_hall();

    // --- the repertoire ------------------------------------------------------------------------------------------
    const theatre::sPlay* current() const { return m_Current ? &*m_Current : nullptr; }
    theatre::sPlay* current() { return m_Current ? &*m_Current : nullptr; }
    const theatre::sPlay* next() const { return m_Next ? &*m_Next : nullptr; }
    theatre::sPlay* next() { return m_Next ? &*m_Next : nullptr; }
    const std::vector<theatre::sPlay>& offers() const { return m_Offers; }
    /// The offer becomes the next play; a play in rehearsal is dropped. The offer is replaced by a new one of its genre.
    void choose_offer(int index);
    /// Whether the next play can open now.
    bool can_premiere() const;
    /// The next play opens: it becomes the current play and the current one closes.
    void premiere();
    /// Fills the empty roles of the play (and the understudy) with the best actresses who do not play in it yet.
    void auto_cast(theatre::sPlay& play);
    /// The actresses of the theatre: the girls on the Actress job.
    std::vector<sGirl*> actresses();

    // --- what the jobs report during a shift ---------------------------------------------------------------------
    /// Whether the shift running now (or the last one) is the night shift: the actress plays the current play then.
    bool night_shift() { return shift().IsNightShift(); }
    void record_director(const sGirl& director, double performance);
    void record_herald(double performance);
    void record_light(double points) { m_LightPoints += points; }
    void record_sets(double points) { m_SetPoints += points; }
    void record_rehearsal(const sGirl& actress);
    void record_role(const sGirl& actress, double performance);

    /// What happened at the last performances, for the screen.
    struct sWeekReport {
        bool Played = false;
        theatre::sShowResult Show;
        int Upkeep = 0;
        int Licence = 0;
        double Rehearsal = 0;           ///< percent the next play gained
    };
    const sWeekReport& last_week() const { return m_LastWeek; }

private:
    void end_day();
    void end_night();
    /// The girls of the plays who no longer live in the theatre lose their roles.
    void drop_missing_girls();

    int m_Seats = theatre::START_SEATS;
    std::optional<theatre::sPlay> m_Current;
    std::optional<theatre::sPlay> m_Next;
    std::vector<theatre::sPlay> m_Offers;

    // the shift
    double m_DirectorPerformance = -1;          ///< -1: no director this shift
    double m_DirectorTempo = 0;
    double m_DirectorBonus = 0;
    double m_HeraldPerformance = -1;            ///< by day, used at night
    double m_LightPoints = 0;
    double m_SetPoints = 0;
    std::map<std::uint64_t, double> m_Rehearsed;    ///< actress -> her learning
    std::map<std::uint64_t, double> m_Played;       ///< actress -> her performance

    sWeekReport m_LastWeek;
};

/// How well she plays a role of this genre (the performance of the Actress job for the genre).
double theatre_role_performance(const sGirl& girl, theatre::EGenre genre, bool estimate);

#endif //WM_CTHEATRE_H
