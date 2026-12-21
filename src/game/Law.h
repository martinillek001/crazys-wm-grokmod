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

#ifndef WM_LAW_H
#define WM_LAW_H

#include <string>
#include <utility>
#include <vector>
#include <sstream>
#include "Constants.h"

class sGirl;

/*!
 * Stage 2c: the law. Suspicion is the guard's short-term attention (0 to 100): it rises with crimes, falls by a tenth
 * each week and starts raids above `RAID_THRESHOLD`. The long-term relation with the guard comes with the factions.
 */
namespace law {
    /// no raids at or below this suspicion
    constexpr int RAID_THRESHOLD = 20;
    /// the weekly report warns from this suspicion on
    constexpr int WARNING_LEVEL = 30;
    /// above this suspicion, a raid also arrests a gang on a criminal mission
    constexpr int GANG_ARREST_LEVEL = 60;
    /// a raid lowers the suspicion by this much, so that raids do not come every week
    constexpr int RAID_RELIEF = 10;
    /// the weekly suspicion of a racket: one point for every this many extorted businesses
    constexpr int BUSINESSES_PER_POINT = 25;

    // --- slaves without papers -----------------------------------------------------------------------------------
    /// a black-market tattoo mage brands a free girl for this much, unless one of your torturers has enough magic
    constexpr int BRAND_COST = 150;
    /// the magic a torturer needs to brand girls herself
    constexpr int MAGE_MAGIC = 50;
    /// branding a free girl raises the suspicion by this, plus a tenth of her fame
    constexpr int BRAND_SUSPICION = 3;
    /// the chance that a raid finds an illegal slave, in your buildings and in the dungeon
    constexpr int SEARCH_CHANCE = 20;
    constexpr int SEARCH_CHANCE_DUNGEON = 40;
    /// the fine for each illegal slave the guard takes away
    constexpr int CONFISCATION_FINE = 300;
    /// an illegal slave who gets away, or leaves when freed, tells the guard about you
    constexpr int INFORMER_SUSPICION = 10;
    /// torturing a free girl or an illegal slave; a death in the dungeon (a legal slave's death raises it less)
    constexpr int TORTURE_SUSPICION = 2;
    constexpr int DEATH_SUSPICION = 5;
    constexpr int DEATH_SUSPICION_LEGAL = 2;
    /// from this many times on, torture may leave lasting harm (a 20% chance each time); from the second number on,
    /// her will stays broken for good
    constexpr int LASTING_HARM_FROM = 3;
    constexpr int LASTING_HARM_CHANCE = 20;
    constexpr int BROKEN_FOR_GOOD_FROM = 6;
    /// the other girls fear you a little more after each torture, at most this much a week
    constexpr int TORTURE_FEAR_PER_WEEK = 3;

    // --- the court -----------------------------------------------------------------------------------------------
    /// A raid above this suspicion that finds slaves without papers, or torture of the last weeks, ends in court.
    constexpr int COURT_LEVEL = 60;
    /// the court's fine: this many weeks of the average profit, at least `COURT_MIN_FINE`
    constexpr int COURT_FINE_WEEKS = 10;
    constexpr long COURT_MIN_FINE = 2000;
    /// a bribed judge looks away with this chance, plus half the city hall's standing (stage 3b; 5% to 95%)
    constexpr int JUDGE_BRIBE_CHANCE = 50;
    /// when the bribe fails, the court closes your biggest brothel for this many weeks
    constexpr int COURT_CLOSED_WEEKS = 2;
    /// after the court, the guard leaves you alone for a while
    constexpr int AFTER_COURT_SUSPICION = 20;
    enum ECourtChoice { PAY_FINE = 0, GIVE_GIRL = 1, BRIBE_JUDGE = 2 };

    // --- the rivals ---------------------------------------------------------------------------------------------
    /// The rivals leave the player alone until this week, and also for 4 weeks after his first gang; from week 26
    /// on, they come anyway.
    constexpr int RIVAL_PROTECTION_WEEKS = 13;
    constexpr int RIVAL_PROTECTION_AFTER_GANG = 4;
    constexpr int RIVAL_PROTECTION_MAX = 26;
    /// The week from which the rivals may attack, by the week of the first gang (-1: none yet).
    int rival_protection_end(int first_gang_week);
    /// What a rival takes at most: the average weekly profit, from 45 to 2 000 gold.
    long theft_cap(long average_profit);
    /// How many businesses a rival's sabotage destroys at most: a tenth of them, at least 1.
    int sabotage_cap(int businesses);

    /// How much the suspicion falls this week: a tenth of it, at least 2 (but never below 0).
    int weekly_decay(int suspicion);

    /// The bribe's effect on the raid chance, in percent of the chance without bribes: 100 * 100 / (100 + bribe).
    /// A bribe of 100 gold a week halves the raids, 300 leave a quarter of them.
    int bribe_factor(int bribe);

    /*!
     * The chance of a raid this week, in percent: (suspicion - 20) scaled by the bribe to the captain and by the
     * standing of the guard (stage 3b: `factions::raid_percent`), plus a quarter of the influence of a rival who wants
     * to stitch you up. No raid at or below `RAID_THRESHOLD`.
     */
    int raid_chance(int suspicion, int bribe, int rival_influence, int guard = 0);

    /// The weekly suspicion of the extorted businesses.
    int racket_suspicion(int businesses);

    /// Text for the weekly report and the office: suspicion, raid chance and how bribes help. Empty below the warning.
    std::string warning_text(int suspicion, int bribe, int rival_influence, int guard = 0);

    // --- the game side of the law -------------------------------------------------------------------------------
    /// Whether one of your torturers has the magic (`MAGE_MAGIC`) to brand girls herself, for free.
    bool has_own_tattoo_mage();
    /// The origin a prisoner gets when you brand her: a customer who hurt your girls, would not pay or spied for a
    /// rival is a criminal (penal slave, legal); anyone else becomes an illegal slave.
    ESlaveOrigin origin_of_branding(int dungeon_reason);
    /// Notes that she was branded with this origin. An illegal brand raises the suspicion by `BRAND_SUSPICION` and a
    /// tenth of her fame.
    void branded(sGirl& girl, ESlaveOrigin origin);
    /// The player's illegal slaves, in the buildings and in the dungeon.
    std::vector<sGirl*> illegal_slaves();
    /// A raid searches for illegal slaves: those it finds go free and each costs `CONFISCATION_FINE` and (stage 3b)
    /// `factions::CONFISCATION_GUARD` with the guard. Says what happened in `ss` and returns how many were taken away.
    int search(std::stringstream& ss);
    /// What papers for an illegal slave cost at the slave market: what she sells for without them (half of her price).
    int papers_cost(sGirl& girl);
    /// Buys papers for her: she becomes a legal slave. False if she needs none or the player cannot pay.
    bool buy_papers(sGirl& girl);
    /// After a torture: counts it, may leave lasting traits and scars, raises the suspicion (free girls and illegal
    /// slaves) and scares the other girls. Returns a text about lasting harm, or nothing.
    std::string after_torture(sGirl& girl, bool injured);

    /// Whether a girl was tortured in a way that raised the suspicion (a free girl or an illegal slave) in the last
    /// four weeks: evidence for the court.
    bool torture_evidence();
    /// The court's fine for the player: `COURT_FINE_WEEKS` times the average weekly profit, at least `COURT_MIN_FINE`.
    long court_fine();
    /// The girl the player may give up to the court: his dearest slave without papers, or else his dearest slave.
    sGirl* scapegoat();
    /// The chance that a bribed judge looks away, in percent.
    int judge_bribe_chance();
    /// The court's sentence, as the player chose: pays the fine, gives up the scapegoat (she goes to prison) or
    /// bribes the judge (half the fine; when it fails, the full fine as well and the biggest brothel is closed for
    /// two weeks). The suspicion falls to `AFTER_COURT_SUSPICION`. Returns what happened, for the player.
    std::string sentence(int choice);

    /// Explains the suspicion for the office: the raid chance, what raised the suspicion lately and what bribes do.
    std::string explain(int suspicion, int bribe, int rival_influence,
                        const std::vector<std::pair<std::string, int>>& sources, int guard = 0);

    // --- stage 3b: the law of the game now ---------------------------------------------------------------------
    /// The influence of the rival who can set the guard on the player: none while the rivals leave him alone, or
    /// when the city hall is his ally.
    int rival_influence_now();
    /// The raid chance of the game now: the player's suspicion, the bribe to the captain, the guard's standing and
    /// the rival's influence.
    int raid_chance_now();
    /// `warning_text` and `explain` for the game now.
    std::string warning_now();
    std::string explain_now();
}

#endif //WM_LAW_H
