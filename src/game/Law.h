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
    /// branding a free girl raises the suspicion by this, plus a tenth of her fame (stage 3b: 6, it was 3)
    constexpr int BRAND_SUSPICION = 6;
    /// the chance that a raid finds an illegal slave, in your buildings and in the dungeon
    constexpr int SEARCH_CHANCE = 20;
    constexpr int SEARCH_CHANCE_DUNGEON = 40;
    /// the fine for each illegal slave the guard takes away
    constexpr int CONFISCATION_FINE = 300;
    /// an illegal slave who gets away gives you away, even with nothing to tell (stage 3b: one with something to tell
    /// testifies instead, see `testify`)
    constexpr int INFORMER_SUSPICION = 10;
    /// a girl without anything to tell who escapes from the dungeon
    constexpr int ESCAPE_SUSPICION = 15;
    /// from this many times on, torture may leave lasting harm (a 20% chance each time); from the second number on,
    /// her will stays broken for good
    constexpr int LASTING_HARM_FROM = 3;
    constexpr int LASTING_HARM_CHANCE = 20;
    constexpr int BROKEN_FOR_GOOD_FROM = 6;
    /// the other girls fear you a little more after each torture, at most this much a week
    constexpr int TORTURE_FEAR_PER_WEEK = 3;

    // --- stage 3b: crimes in the dungeon ---------------------------------------------------------------------------
    // The law protects free girls and slaves without papers alike; a lawful slave is her master's to punish, and only
    // the church minds that. A girl from the catacombs counts as a lawful slave: nobody in town misses her.
    // The suspicion rises at once with each crime. The guard and the city hall learn at once only of what cannot be
    // hidden (a free girl's death, an unregistered brand); of the rest, when a victim testifies.
    /// suspicion: kidnapping (also catching a free runaway), torture, forced sex. (The study had torture 5, forced sex
    /// 4 and the brand 10: with them, a cruel player who bribes the captain went to court even at a girl a month.)
    constexpr int KIDNAP_SUSPICION = 4;
    constexpr int TORTURE_SUSPICION = 3;
    constexpr int FORCED_SEX_SUSPICION = 3;
    /// suspicion: a death in the dungeon, plus a tenth of her fame (a lawful slave's without the fame)
    constexpr int DEATH_SUSPICION = 25;
    constexpr int DEATH_SUSPICION_LEGAL = 2;
    /// suspicion: a customer tortured or dead in the dungeon (a free man)
    constexpr int CUSTOMER_TORTURE_SUSPICION = 2;
    constexpr int CUSTOMER_DEATH_SUSPICION = 10;
    /// torture, forced sex and tortured customers together raise the suspicion by at most this much a week
    constexpr int VIOLENCE_SUSPICION_CAP = 12;

    /// standing: an unregistered brand shows at once (the tattoo's tracking spell, the city hall's register)
    constexpr int BRAND_GUARD = -8;
    constexpr int BRAND_CITY_HALL = -10;
    constexpr int BRAND_CHURCH = -5;
    constexpr int BRAND_NOBILITY = -3;
    /// standing: a free girl's death cannot be hidden: it keeps the guard and the city hall hostile for about 13 weeks,
    /// and a second death within 8 weeks makes them enemies (with the 5% fading a week). A lawful slave's costs little.
    constexpr int DEATH_GUARD = -36;
    constexpr int DEATH_CITY_HALL = -36;
    constexpr int DEATH_CHURCH = -10;
    constexpr int DEATH_GUARD_LEGAL = -2;
    constexpr int DEATH_CHURCH_LEGAL = -5;
    /// standing: a customer's death
    constexpr int CUSTOMER_DEATH_GUARD = -10;
    constexpr int CUSTOMER_DEATH_CITY_HALL = -5;
    constexpr int CUSTOMER_DEATH_CHURCH = -5;
    /// the church judges all cruelty: to girls the law protects, to lawful slaves (at most `SLAVE_CRUELTY_CAP` points
    /// a week) and to customers
    constexpr int TORTURE_CHURCH = -4;
    constexpr int TORTURE_CHURCH_LEGAL = -2;
    constexpr int FORCED_SEX_CHURCH = -4;
    constexpr int FORCED_SEX_CHURCH_LEGAL = -2;
    constexpr int CUSTOMER_TORTURE_CHURCH = -2;
    constexpr int SLAVE_CRUELTY_CAP = 6;

    /// A victim who gets out of your hands alive while the law protects her tells the guard what was done to her: the
    /// suspicion rises by 10 and 2 for each act (at most 20); the guard loses 3 for each torture or forced sex, 5 for
    /// the kidnapping and 5 for the brand (at most 20); the city hall 2 for each torture or forced sex and 5 for the
    /// brand (at most 12). Always less than her death would cost.
    constexpr int TESTIMONY_SUSPICION = 10;
    constexpr int TESTIMONY_SUSPICION_PER_ACT = 2;
    constexpr int TESTIMONY_SUSPICION_MAX = 20;
    constexpr int TESTIMONY_GUARD_PER_ACT = -3;
    constexpr int TESTIMONY_GUARD_KIDNAP = -5;
    constexpr int TESTIMONY_GUARD_BRAND = -5;
    constexpr int TESTIMONY_GUARD_MAX = -20;
    constexpr int TESTIMONY_CITY_HALL_PER_ACT = -2;
    constexpr int TESTIMONY_CITY_HALL_BRAND = -5;
    constexpr int TESTIMONY_CITY_HALL_MAX = -12;

    /// the illegal brand is forgotten after this many weeks: she counts as a lawful slave from then on
    constexpr int ILLEGAL_BRAND_WEEKS = 26;

    /// the player's evil: torture by himself and by a torturer, and a death in the dungeon, for girls the law
    /// protects, lawful slaves and customers. Forced sex adds none.
    constexpr int EVIL_TORTURE = 6;
    constexpr int EVIL_TORTURE_LEGAL = 2;
    constexpr int EVIL_TORTURE_CUSTOMER = 4;
    constexpr int EVIL_TORTURER = 3;
    constexpr int EVIL_TORTURER_LEGAL = 1;
    constexpr int EVIL_DEATH = 15;
    constexpr int EVIL_DEATH_LEGAL = 5;
    constexpr int EVIL_DEATH_CUSTOMER = 8;

    /// evidence for the court: a free girl's death for this many weeks (a testimony and torture for the four weeks
    /// of the suspicion's notes); with it, the fine is this many percent
    constexpr int DEATH_EVIDENCE_WEEKS = 8;
    constexpr int DEATH_FINE_PERCENT = 150;

    // --- the court -----------------------------------------------------------------------------------------------
    /// A raid above this suspicion that finds slaves without papers, or torture of the last weeks, ends in court.
    constexpr int COURT_LEVEL = 60;
    /// the court's fine: this many weeks of the average profit, at least `COURT_MIN_FINE`
    constexpr int COURT_FINE_WEEKS = 10;
    constexpr long COURT_MIN_FINE = 2000;
    /// ...and at most this much (Martin, 22 December: a rich player's fine grew until only a sacrifice made sense);
    /// a death makes it `DEATH_FINE_PERCENT` percent of that
    constexpr long COURT_MAX_FINE = 25000;
    /// The town knows that a girl went to prison for what the player did: these standings fall on top of the sentence.
    constexpr int SCAPEGOAT_CHURCH = -15;
    constexpr int SCAPEGOAT_NOBILITY = -10;
    constexpr int SCAPEGOAT_CITY_HALL = -5;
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

    /// How much the suspicion falls this week: `percent` of it (a tenth without friends at the city hall, see
    /// `factions::suspicion_fade_percent`), at least 2 (but never below 0).
    int weekly_decay(int suspicion, int percent = 10);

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
    /// rival is a criminal (penal slave, legal); a girl from the catacombs is nobody's concern (stage 3b: a legal
    /// slave from the market, though the black-market mage still wants his fee); anyone else becomes an illegal slave.
    ESlaveOrigin origin_of_branding(const sGirl& girl, int dungeon_reason);
    /// Whether branding her needs the black-market tattoo mage: a free girl, or one from the catacombs.
    bool brand_needs_mage(const sGirl& girl, int dungeon_reason);
    /// Notes that she was branded with this origin. An illegal brand raises the suspicion by `BRAND_SUSPICION` and a
    /// tenth of her fame, and (stage 3b) shows at once: the guard, the city hall, the church and the nobility hold it
    /// against you, it goes into her record and she carries the temporary trait of the unregistered brand for
    /// `ILLEGAL_BRAND_WEEKS` weeks.
    void branded(sGirl& girl, ESlaveOrigin origin);
    /// What branding her would cost with the law, for the dungeon's button: empty if nothing.
    std::string branding_cost_text(const sGirl& girl, int dungeon_reason);
    /// The player's illegal slaves, in the buildings and in the dungeon.
    std::vector<sGirl*> illegal_slaves();
    /// A raid searches for illegal slaves: those it finds go free and each costs `CONFISCATION_FINE` and (stage 3b)
    /// `factions::CONFISCATION_GUARD` with the guard. Says what happened in `ss` and returns how many were taken away.
    int search(std::stringstream& ss);
    /// What papers for an illegal slave cost at the slave market: what she sells for without them (half of her price).
    int papers_cost(sGirl& girl);
    /// Buys papers for her: she becomes a legal slave (stage 3b: the brand is forgotten, see `forget_brand`). False if
    /// she needs none or the player cannot pay.
    bool buy_papers(sGirl& girl);
    /// After a torture: counts it, may leave lasting traits and scars, raises the suspicion (girls the law protects;
    /// stage 3b: within the weekly cap, and into her record), tells the church and scares the other girls. Returns a
    /// text about lasting harm, or nothing.
    std::string after_torture(sGirl& girl, bool injured);

    // --- stage 3b: crimes in the dungeon ---------------------------------------------------------------------------
    /// Whether the law protects her: a free girl or a slave without papers, but not a girl from the catacombs.
    bool protected_by_law(const sGirl& girl);
    /// Raises the suspicion of violence (torture, forced sex, tortured customers) by `n`, within
    /// `VIOLENCE_SUSPICION_CAP` a week. Returns how much it rose.
    int violence_suspicion(int n, const char* source);
    /// The church minds cruelty to a lawful slave (`points` < 0), at most `SLAVE_CRUELTY_CAP` a week.
    void slave_cruelty(int points);
    /// Your men took her by force (a kidnapping, or a runaway caught): a crime if the law protects her.
    void kidnapped(sGirl& girl);
    /// The player forced her into sex. Counts once a week for each girl: the suspicion and her record if the law
    /// protects her, the church either way. Adds no evil.
    void forced_sex(sGirl& girl);
    /// A customer was tortured in the dungeon, or died there.
    void customer_tortured();
    void customer_died();
    /// A girl died in the dungeon: the suspicion, the factions and the player's evil, by whether the law protected her.
    /// Returns the message for the player.
    std::string girl_died(sGirl& girl);

    /// What a victim's testimony costs.
    struct sTestimony {
        int Suspicion = 0;
        int Guard = 0;
        int CityHall = 0;
    };
    sTestimony testimony_cost(int tortures, int forced_sex, bool kidnapped, bool branded);
    sTestimony testimony_cost(const sGirl& girl);
    /// Whether she would testify against the player: the law protects her and she has something to tell.
    bool will_testify(const sGirl& girl);
    /// She is out of the player's hands alive (escaped, set free by the guard, sold, given to the court): she tells
    /// the guard what was done to her, and her record is cleared. Returns whether she did. (A slave the player sets
    /// free does not: setting a slave free never hurts him.)
    bool testify(sGirl& girl);
    /// She becomes a lawful slave from the market: the brand is forgotten, and with it her record.
    void forget_brand(sGirl& girl);
    /// She is set free: her brand and her record are forgotten (setting a slave free never hurts you).
    void forget_record(sGirl& girl);
    /// Once a week: slaves without papers whose unregistered brand has run out become lawful slaves.
    void expire_brands();

    /// Whether a free girl died in the dungeon in the last `DEATH_EVIDENCE_WEEKS` weeks.
    bool death_evidence();
    /// Whether the court has evidence: a girl the law protects tortured, or a testimony, in the last four weeks, or a
    /// free girl's death in the last `DEATH_EVIDENCE_WEEKS` (the weeks of the testimony and the death are saved).
    bool court_evidence();
    /// The court's fine for the player: `COURT_FINE_WEEKS` times the average weekly profit, at least `COURT_MIN_FINE`;
    /// with evidence of a death, `DEATH_FINE_PERCENT` of that.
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
                        const std::vector<std::pair<std::string, int>>& sources, int guard = 0, int city_hall = 0);

    // --- stage 3b: the law of the game now ---------------------------------------------------------------------
    /// The influence of the rival who can set the guard on the player: none while the rivals leave him alone, or
    /// when the city hall is his ally.
    int rival_influence_now();
    /// The raid chance of the game now: the player's suspicion, the bribe to the captain, the guard's standing and
    /// the rival's influence.
    int raid_chance_now();
    /// How many percent of the suspicion fall this week, by the city hall's standing now.
    int suspicion_fade_now();
    /// `warning_text` and `explain` for the game now.
    std::string warning_now();
    std::string explain_now();
}

#endif //WM_LAW_H
