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

#ifndef WM_CCASINO_H
#define WM_CCASINO_H

#include <map>
#include "ArenaBets.h"
#include "buildings/brothel/cBrothel.h"

class cGirlShift;

/*!
 * \brief The casino of stage 2a of the rebuild: the gambling tables, the bar and the shows that used to be part of the
 * brothel. It runs on the brothel's customers, matron (the casino manager), runaways and weekly report; its events go
 * up to teasing (lap dance) and no further, and the escort takes her guests elsewhere.
 */
struct sCasino : public sBrothel
{
    sCasino();

    void auto_assign_job(sGirl& target, std::stringstream& message, bool is_night) override;
    bool offers_job(JOBS job) const override;
    /// the dealers bring the players (a table seats more than a whore serves), the bar and the shows fewer for each
    /// further girl
    sCustomerDraw customer_draw(JOBS job) const override;
    /// the week's report says what each support job brought at the gambling tables
    void OnEndShift(bool is_night) override;
    /// the book of the bets on the arena (ArenaBets.h)
    void OnEndWeek() override;

    void save_xml(tinyxml2::XMLElement& root) const override;
    void load_xml(const tinyxml2::XMLElement& root) override;

    bets::sBook& book() { return m_Book; }
    const bets::sBook& book() const { return m_Book; }

    /// What the girls of a support job brought at the tables in this shift, see casino::support.
    void note_support(JOBS job, int gold) { m_Support[job] += gold; }
private:
    std::map<JOBS, int> m_Support;
    bets::sBook m_Book;
};

/// The spending of the casino's guests (stage 2a of the rebuild). Outside a casino both are 1.
namespace casino {
    /// Stage 2c: on credit, the players stake a fifth more.
    constexpr double CREDIT_STAKES = 1.2;
    /// The shows (singer, pianist, entertainer, sexual entertainer) put the whole hall in a good mood: each kind on
    /// duty this shift adds 10 % to what the guests spend at the tables and the bar, up to 30 %.
    double mood(const cBuilding& building, bool is_night);
    /// The support jobs (the shows, the cook and the waitress) keep the players at the gambling tables. For each table
    /// with a dealer, up to MAX_TABLES, each kind of support brings this much a shift when its girls perform at 100
    /// (at most twice as much). Two girls of one kind share it: a second singer brings no more than one.
    constexpr int SUPPORT_PER_TABLE = 65;
    constexpr int MAX_TABLES = 3;
    /// Whether the job is a support job of the casino.
    bool is_support(JOBS job);
    int tables(const cBuilding& building, bool is_night);
    /// What one girl of a support job brings at the tables in a shift at this performance.
    int support_income(const cBuilding& building, JOBS job, double performance, bool is_night);
    /// Adds it to what she earns in the shift, and says so in her report and in the casino's. Nothing outside a casino.
    void support(cGirlShift& shift, JOBS job);
    /// What the guests drink: the mood, and the waitresses and cooks, who keep them longer at the bar (10 % each kind).
    double bar_spending(const cBuilding& building, bool is_night);
}

#endif //WM_CCASINO_H
