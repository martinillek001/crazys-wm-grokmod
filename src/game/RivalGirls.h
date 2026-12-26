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

#ifndef WM_RIVALGIRLS_H
#define WM_RIVALGIRLS_H

#include <memory>
#include <vector>
#include "Constants.h"
#include "Establishment.h"

class sGirl;
class cGirlPool;

/*!
 * Stage 5b: the girls of a rival are real girls, made from the same files as the player's.
 *
 * They live in the rival's pool (`cRival::m_Girls`): each earns the rival a week what a whore of her performance
 * earns in a brothel of its class, by the curve of the job analysis (`income::multiplier`) and the price the guests
 * of the class pay (`establishment::price_factor`), times WORK_PERCENT. Her room costs the rival what it costs the
 * player (`cGirls::AccommodationCost`), at the accommodation of the class. The rival minds its economy: it buys the
 * girls who leave the slave market at the market price if they pay for themselves soon enough, lets go of a girl who
 * does not earn her room, and takes a better class only if its girls earn more there (see cRivalManager).
 *
 * The study of 25 December (Martin's decision): a rival's girl has a job, the whore of its brothel, and the work makes
 * her better by the rules that make a girl of the player better (`work_week`), with fewer customers
 * (CUSTOMERS_PERCENT). So a rival's house grows better with the weeks, and its girls dearer: their grade, their fame
 * and their obedience are what the market pays for. What she earns the rival still comes from the formula above, with
 * her performance of the week.
 */
namespace rival_girls {
    /// What a whore earns a week at grade C (the `Income Base` of Whore.xml).
    constexpr int WHORE_BASE = 170;
    /// The share of that a rival's girl earns: she tires, falls ill and the customers are not always there.
    constexpr int WORK_PERCENT = 30;
    /// A rival buys a girl only if she pays her price back in this many weeks.
    constexpr int PAYBACK_WEEKS = 26;
    /// A full house buys a girl only if she earns at least this many percent of its weakest slave, whom it sells.
    constexpr int BETTER_PERCENT = 125;
    /// The share of slaves among the girls a rival starts with; the others are free.
    constexpr int SLAVE_PERCENT = 50;
    /// A new girl whose body keeps her below the grade of the house (the caps of her skills) makes way for another one,
    /// up to this many times.
    constexpr int NEW_GIRL_TRIES = 10;
    /// The girls a new rival starts with: 6 in a dive, 9 in a townhouse and 12 in a salon, half of what it had before
    /// the study of 25 December (12, 18 and 25). It fills its rooms as the player does: with the girls it buys at the
    /// slave market and the ones its gangs bring.
    constexpr int start_girls(establishment::EClass c) {
        return c == establishment::EClass::SALON ? 12 : c == establishment::EClass::TOWNHOUSE ? 9 : 6;
    }
    /// The job of a rival's girl.
    constexpr JOBS JOB = JOB_WHOREBROTHEL;
    /// The shifts of her week, as in the player's houses: the day and the night.
    constexpr int SHIFTS = 2;
    /// Of the customers she can take in a shift (`cGirls::customers_per_shift`), each comes to her with this chance.
    /// It sets the pace at which the rivals' girls get better. The player's whores served 57 to 60 % of theirs over
    /// two years of the study's games; with 60 a rival's girl kept their pace, and two thirds of the rivals' girls
    /// were of grade A after two years, for a full house of a rival keeps its girls while the player keeps buying new
    /// ones. Martin, 25 December: slower. With 20 the houses of the rivals are as good as the player's after two
    /// years (the mean grade of their girls; measured with 15, 20, 30, 40 and 60).
    constexpr int CUSTOMERS_PERCENT = 20;

    /// Her performance as a whore, rested and healthy.
    double performance(const sGirl& girl);
    /// Her grade as a whore: 0 below E, 1 E, ... (see `establishment::grade_of`).
    int grade(const sGirl& girl);
    /// The most the guests of a class pay for a girl, as the multiplier M of the curve: a dive pays at most for grade C
    /// (M 1), a townhouse for grade A (M 2), the nobility any price.
    double max_multiplier(establishment::EClass c);
    /// What she earns a rival with a brothel of this class a week.
    int weekly_income(const sGirl& girl, establishment::EClass c);
    /// What all the girls of the pool earn a week.
    int weekly_income(const cGirlPool& girls, establishment::EClass c);
    /// The accommodation of the girls in a house of this class: very poor in a dive, comfortable in a townhouse, nice
    /// in a salon.
    int accommodation(establishment::EClass c);
    /// What her room costs the rival a week, as it costs the player (`cGirls::AccommodationCost`): 10 a level of her
    /// accommodation and 10, a free girl 15 more.
    int upkeep(const sGirl& girl, establishment::EClass c);
    /// What the rooms of all the girls of the pool cost a week.
    int upkeep(const cGirlPool& girls, establishment::EClass c);
    /// What she earns the rival a week above her room.
    int net_income(const sGirl& girl, establishment::EClass c);
    /// What all the girls of the pool earn above their rooms.
    int net_income(const cGirlPool& girls, establishment::EClass c);
    /// The girl who earns the least above her room (nullptr for an empty pool); `slaves_only` for the one the rival
    /// can sell.
    sGirl* weakest(cGirlPool& girls, establishment::EClass c, bool slaves_only = false);
    /// The `count` girls who earn the most, the best first.
    std::vector<const sGirl*> best(const cGirlPool& girls, establishment::EClass c, int count);
    /// A random girl for the house of a rival of this class, as good as the class asks for (grade E in a dive, D in a
    /// townhouse, C in a salon: `takeover::train_for_class`); a slave or free. Without a game, nullptr.
    std::shared_ptr<sGirl> new_girl(establishment::EClass c, bool slave);
    /// Whether a rival buys a girl who earns this much above her room at this price: she pays it back in
    /// PAYBACK_WEEKS.
    bool pays_back(int net_income, int price);

    /// What a week of work brought a rival's girl.
    struct sWorkWeek {
        int Customers = 0;      ///< the customers she served (a group counts as one)
        int Levels = 0;         ///< the levels she gained
    };
    /// A week of her job, by the rules of the player's whore:
    ///  - the customers who come to her ask for an act by the odds of the player's customers (`sCustomer::wishes`),
    ///    and each teaches her as he teaches a girl of the player (`cGirls::customer_teaches`): the skill of the act,
    ///    some service and experience; how happy he leaves makes her known (`cGirls::fame_from_customer`), and a
    ///    virgin does not stay one;
    ///  - each shift she practises the act she did most and what the job itself trains, and the job may give her its
    ///    traits (the `<Gains>` of Whore.xml);
    ///  - she gains levels for her experience (`cGirls::LevelUp`), the work becomes a habit
    ///    (`obedience::update_weekly`), and the week ends for her as for any girl (`cGirls::EndDayGirls`).
    /// It leaves the rest of a shift in the player's house out: her health, her tiredness and her mood, pregnancy
    /// and diseases, and the money, which the formula of `weekly_income` gives the rival. The messages the rules
    /// write for the player about his own girl are dropped. Uses g_Dice; without a game it does nothing.
    sWorkWeek work_week(sGirl& girl);
}

#endif //WM_RIVALGIRLS_H
