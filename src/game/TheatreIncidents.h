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

#ifndef WM_THEATRE_INCIDENTS_H
#define WM_THEATRE_INCIDENTS_H

#include <cstdint>
#include <string>
#include <vector>

namespace tinyxml2 { class XMLElement; }

/*!
 * Stage 4c: the incidents of the theatre (the study of the theatre, chapter "Události"). After a week the theatre
 * played, one of four may come to the player:
 *  - the critic of the gazette sees the premiere and writes a review that raises or lowers the interest of the town
 *    for the whole run (an honest one by the grade of the cast and the rehearsal; a dinner with the lead or a bribe
 *    can help);
 *  - a crystal over the stage cracks: the lighting girl tames it (her Magic) or the evening is lost;
 *  - an admirer offers gold for a night with the most famous actress of the cast;
 *  - an actress who plays better or is more famous than the lead wants the lead.
 * The theatre decides whether an incident comes and prepares it (the girls, the sums, the chances); the script
 * (TheatreEvents.lua) shows its words and options and passes the player's answer back, as for the patrons.
 */
namespace theatre::incidents {
    enum class EIncident : int { NONE = -1, CRITIC = 0, CRYSTALS, ADMIRER, JEALOUSY };
    constexpr int COUNT = 4;
    constexpr EIncident ALL[COUNT] = {EIncident::CRITIC, EIncident::CRYSTALS, EIncident::ADMIRER,
                                      EIncident::JEALOUSY};

    /// "critic", "crystals", ... (for the save and the log)
    const char* key(EIncident incident);
    EIncident from_key(const char* key);

    // --- when ----------------------------------------------------------------------------------------------------
    /// the critic comes to a premiere at this chance
    constexpr int CRITIC_CHANCE = 75;
    /// after another week played, an incident that fits comes at this chance, if the last (but the critic) was at
    /// least `PAUSE_WEEKS` ago; the same one comes again at the earliest `REPEAT_WEEKS` later
    constexpr int CHANCE = 20;
    constexpr int PAUSE_WEEKS = 4;
    constexpr int REPEAT_WEEKS = 13;

    // --- the critic ----------------------------------------------------------------------------------------------
    /// His honest verdict on the acting, by the grade of the cast (Establishment.h; the lead counts twice): 2 a rave
    /// from grade A, 1 a fair review from grade C, else 0 a harsh one; a play that opened less than RUSHED_BELOW
    /// percent rehearsed gets one worse.
    constexpr int RAVE_GRADE = 5;
    constexpr int FAIR_GRADE = 3;
    constexpr double RUSHED_BELOW = 80;
    int critic_verdict(int grade, double rehearsed);
    /// the review of the play: -1, 0 or 1 for the verdict 0, 1 or 2
    inline int review_of(int verdict) { return verdict - 1; }
    /// a rave or a harsh review moves the fame of the theatre this much
    constexpr int REVIEW_FAME = 2;
    /// the dinner with the lead: her charm wins him over at (charisma + refinement) / 2 percent, 10 to 90
    int dinner_chance(int charisma, int refinement);
    constexpr int DINNER_TIREDNESS = 5;
    /// the bribe: he takes it at this chance; if not, he writes about it (a harsh review and the fame)
    constexpr int CRITIC_BRIBE = 200;
    constexpr int BRIBE_TAKEN_CHANCE = 70;
    constexpr int BRIBE_EXPOSED_FAME = -3;

    // --- the crystals --------------------------------------------------------------------------------------------
    /// She tames the cracked crystal at 20 + 3/4 of her Magic percent, at most 95.
    int taming_chance(int magic);
    constexpr int TAMED_FAME = 2;           ///< the theatre's and hers: the hall thinks it was part of the show
    constexpr int BURST_FAME = -2;
    constexpr int BURST_HEALTH = -20;
    constexpr int STOPPED_FAME = -1;

    // --- the admirer ---------------------------------------------------------------------------------------------
    /// he comes for an actress of the cast with at least this fame
    constexpr int ADMIRER_FAME = 20;
    /// What he offers for the night: 50 + 3 x (her fame + her beauty), rounded to 10.
    int admirer_offer(int fame, int beauty);
    constexpr int NIGHT_TIREDNESS = 10;
    constexpr int NIGHT_LIBIDO = 50;        ///< she enjoys it from this libido (happiness +3), else -5
    constexpr int OWN_CHOICE_LIBIDO = 60;   ///< left to her, she goes from this libido, and keeps the gold

    // --- the jealousy --------------------------------------------------------------------------------------------
    /// An actress of a supporting role wants the lead when she plays it this much better than the lead, or is this
    /// much more famous.
    constexpr double JEALOUSY_MARGIN = 15;
    constexpr int JEALOUSY_FAME = 20;
    bool wants_the_lead(double her_performance, int her_fame, double lead_performance, int lead_fame);
    constexpr int LEAD_HAPPINESS = 10;      ///< she who gets the lead, and she who loses it (minus)
    constexpr int KEPT_HAPPINESS = -10;
    constexpr int PROMISE_HAPPINESS = 5;

    /// What an incident is about, prepared by the theatre.
    struct sPending {
        EIncident Kind = EIncident::NONE;
        std::uint64_t Girl = 0;     ///< the critic: the lead; the crystals: the lighting girl; the admirer: the
                                    ///< actress he wants; the jealousy: the jealous actress
        std::uint64_t Other = 0;    ///< the jealousy: the lead
        int Gold = 0;               ///< the crystals: an evening's takings; the admirer: his offer
        int Chance = 0;             ///< the critic: the dinner; the crystals: the taming
        int Verdict = 0;            ///< the critic's honest verdict
        bool NextPlay = false;      ///< the jealousy: a next play is in rehearsal, its lead can be promised
    };

    /// When the incidents came (saved with the theatre).
    class cLog {
    public:
        /// The week an incident last came (-1000: never).
        int week_of(EIncident incident) const;
        int last_week() const { return m_LastWeek; }
        void came(EIncident incident, int week);
        /// Whether it may come this week: not too soon after the last one and not too soon after itself; the critic
        /// comes to every premiere.
        bool may_come(EIncident incident, int week) const;

        void save(tinyxml2::XMLElement& el) const;
        void load(const tinyxml2::XMLElement* el);

    private:
        int m_Weeks[COUNT] = {-1000, -1000, -1000, -1000};
        int m_LastWeek = -1000;     ///< of an incident other than the critic
    };

    // --- for the script (implemented with the theatre) --------------------------------------------------------------
    std::string script_text();
    int script_options();
    std::string script_option(int index);
    std::string script_answer(int choice);
}

#endif //WM_THEATRE_INCIDENTS_H
