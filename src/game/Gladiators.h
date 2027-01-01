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

#ifndef WM_GLADIATORS_H
#define WM_GLADIATORS_H

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "Constants.h"
#include "character/gladiator.h"

class cBuilding;
struct sGirl;
struct sInventoryItem;

/*!
 * \brief The fights of the arena: eight styles, experience and a strength that the player sees in parts.
 * \details The arena does not use the blows and spells of Combat, which the gangs, the catacombs and the guard use. A
 * fighter has one number:
 *
 *   strength = skills x (50 % + half her experience) + her kit + the advantage of her style + tactics - tired
 *
 * Her skills are 35 % combat, or magic for the four styles of magic, 25 % and 20 % the two stats of her style and 20 %
 * constitution, all without what her gear adds, or it would count twice. The difference of two strengths is her chance
 * to win: 10 more is 64 %, 20 more is 76 %, 30 more is 85 %. Every fight has a winner, and nobody dies.
 *
 * An experienced fighter can learn a second style and takes the better of the two into each fight.
 *
 * She gets her experience only in fights: a new girl uses half of what she can, after a year about 86 %.
 */
namespace gladiators {
    enum EStyle { NO_STYLE = -1, SWORD, IRONCLAD, NET, BERSERKER, FIRE, ICE, WARD, ILLUSION, NUM_STYLES };

    struct sStyle {
        const char* Id;             ///< in the save
        const char* Name;           ///< "ice mage"
        const char* Article;        ///< "an"
        bool Magic;                 ///< she fights with magic instead of combat
        STATS First, Second;        ///< 25 % and 20 % of her skills
        const char* Fights;         ///< "a staff and a winter cloak"
    };
    const sStyle& data(EStyle style);
    const char* style_id(int style);                ///< in the save; empty for none
    int style_from(const char* id);                 ///< NO_STYLE for an unknown one
    std::string with_article(EStyle style);         ///< "an ice mage"

    /// What her style adds to her strength against the other style: -8, -4, 0, 4 or 8.
    int advantage(EStyle hers, EStyle others);
    /// The same between these two, where the accessory of a style takes away what is bad for it (ArenaKit.h).
    int advantage(const sArenaOpponent& hers, const sArenaOpponent& others);
    const char* advantage_text(int points);         ///< "very good for her", "bad for her"
    /// Why the first beats the second, for the big advantages; empty for the others.
    std::string reason(EStyle winner, EStyle loser);

    // ---------------------------------------------------------------------------------------------------------------
    //  Her style
    // ---------------------------------------------------------------------------------------------------------------
    constexpr int LEARN_WEEKS = 4;
    double skills(const sGirl& girl, EStyle style);     ///< 0..100
    /// A number of her own for what is hers by chance and never changes, from her name. Her ID would not do: it counts the
    /// girls of the games played before this one, too.
    std::uint64_t lot(const sGirl& girl);
    EStyle suggested(const sGirl& girl);                ///< the style that suits her best
    EStyle style(const sGirl& girl);                    ///< the one she has, or the suggested one
    /// The player chooses. Before her first fight she just takes the style, later she learns it for LEARN_WEEKS weeks of
    /// fights or training. Her own style ends the learning.
    void choose_style(sGirl& girl, EStyle style);
    /// A shift of fights or training: a week of learning, once a week. Returns true when she has the new style now.
    bool practise_style(sGirl& girl);

    // ---------------------------------------------------------------------------------------------------------------
    //  Her second style
    // ---------------------------------------------------------------------------------------------------------------
    // A Doctore in her arena teaches the four styles of the weapons, the player's school the four of magic: a teacher who
    // knows enough of it, or a mage from the town for a fee. Her kit is made for both of her styles.
    constexpr int SECOND_FROM = 60;                     ///< the experience it takes
    constexpr int SECOND_WEEKS = 13;                    ///< of fights or training
    constexpr int MAGIC_TEACHER = 60;                   ///< the magic of a teacher in the school who can teach it
    constexpr int MAGIC_FEE = 40;                       ///< gold a week for the mage from the town
    EStyle second_style(const sGirl& girl);             ///< the one she can use, or NO_STYLE
    /// Why she can not begin to learn it; empty if she can.
    std::string why_not_second(const sGirl& girl, EStyle style);
    void choose_second(sGirl& girl, EStyle style);      ///< NO_STYLE ends the learning
    bool magic_is_free();                               ///< a teacher of the player's school can teach it
    /// Who is missing for the second style she learns: "It waits: no Doctore works in her arena."; empty if nobody is.
    std::string second_waits(const sGirl& girl);
    /// A shift of fights or training for what she learns, her own style or the second one, each once a week. Returns what
    /// to tell the player when she has learned something: "She has learned a new style and fights as an ice mage now."
    std::string practise(sGirl& girl);
    /// A lesson of the magic course in the player's school is training for a mage: MAGIC_STEP of experience up to
    /// TRAINING_LIMIT, and a week for the style of magic that she learns. Returns what to tell the player.
    constexpr double MAGIC_STEP = 1.0;
    std::string magic_lesson(sGirl& girl);
    /// The better one of her styles in this fight.
    EStyle style(const sGirl& girl, const sArenaOpponent& opponent);
    /// The style in which she has fought this week, or else her own.
    EStyle style_today(const sGirl& girl);

    enum ETactics { CAREFUL = -1, NORMAL = 0, ALL_OUT = 1 };
    constexpr int TACTICS_POINTS = 4;                   ///< what the tactics add or take
    const char* tactics_text(int tactics);

    // ---------------------------------------------------------------------------------------------------------------
    //  Her experience
    // ---------------------------------------------------------------------------------------------------------------
    constexpr double GLADIATRIX_EXPERIENCE = 30;        ///< a Gladiatrix of an old save, or one who comes as one
    constexpr double TRAINING_LIMIT = 15;               ///< training alone does not bring her further
    constexpr double TRAINING_STEP = 0.5;               ///< a shift
    constexpr double DOCTORE_FROM = 80;                 ///< a doctore of this experience teaches what she knows
    constexpr double DOCTORE_BONUS = 0.25;
    constexpr double LEGEND_BONUS = 0.40;               ///< the same from one who has ended her career (League.h)
    double experience(const sGirl& girl);
    /// Before her first fight or training: writes down what style() and experience() say.
    void settle(sGirl& girl);
    /// What a fight gives her. `lead` is how much stronger the other one is.
    double experience_gain(double experience, bool won, double lead);
    void train(sGirl& girl);

    // ---------------------------------------------------------------------------------------------------------------
    //  Her gear
    // ---------------------------------------------------------------------------------------------------------------
    constexpr int MASTER_FROM = 50;                     ///< the experience a masterpiece needs
    /// The best weapon and armor she has, of her own or of her kit, with their grades (kit::EGrade) and what these add to
    /// her strength (kit::POINTS). An item of her own is graded by what it does for her style.
    struct sGear {
        const sInventoryItem* Weapon = nullptr;     ///< nullptr for one of her kit, too
        const sInventoryItem* Armor = nullptr;
        int WeaponGrade = 0;
        int ArmorGrade = 0;
        int WeaponPoints = 0;
        int ArmorPoints = 0;
    };
    sGear gear(const sGirl& girl, EStyle style);
    int weapon_grade(const sInventoryItem& item, EStyle style);
    int armor_grade(const sInventoryItem& item, EStyle style);

    // ---------------------------------------------------------------------------------------------------------------
    //  Her strength
    // ---------------------------------------------------------------------------------------------------------------
    struct sStrength {
        EStyle Style = NO_STYLE;
        double Skills = 0;          ///< 0..100
        double Experience = 0;      ///< 0..100
        int Weapon = 0;
        int Armor = 0;
        int Accessory = 0;          ///< the grip or focus made to measure
        int Draught = 0;
        int Food = 0;               ///< the hearty food of the farm (Kitchen.h)
        int Advantage = 0;
        int Tactics = 0;
        int Scouts = 0;             ///< her opponent was watched by a gang of the player (ArenaWatch.h)
        int Admirers = 0;           ///< what an evening with her admirers takes (Admirers.h), below 0
        double Tired = 0;           ///< what tiredness, wounds and a mage's empty mana take

        double used() const;        ///< the part of her skills that she uses, 50..100 %
        double total() const;
        /// "31 skills (60 at 52 %) + 8 gear + 4 style - 3 tired"
        std::string text() const;
    };
    /// Against nobody in particular, so without the advantage of her style.
    sStrength strength(const sGirl& girl);
    sStrength strength(const sGirl& girl, EStyle style);        ///< as she would be in this style
    /// In the better one of her styles.
    sStrength strength(const sGirl& girl, const sArenaOpponent& opponent);
    sStrength strength(const sGirl& girl, EStyle style, const sArenaOpponent& opponent);
    double strength(const sArenaOpponent& opponent);
    /// The chance to win, 0..1, for one who is `lead` stronger.
    double win_chance(double lead);
    /// The same when a talisman of the second breath lets her or the other one fight a part of the lost fights again.
    double win_chance(double lead, bool hers, bool others);
    double win_chance(const sGirl& girl, const sArenaOpponent& opponent);

    // ---------------------------------------------------------------------------------------------------------------
    //  Her opponents
    // ---------------------------------------------------------------------------------------------------------------
    /// The women of the arena are of four levels, one for the qualification and each league (League.h).
    enum ELevel { NEWCOMER, BRONZE, SILVER, GOLD, NUM_LEVELS };
    constexpr int NEWCOMER_LIMIT = 20;                  ///< the most experience of a newcomer
    sArenaOpponent draw_opponent(ELevel level);
    /// About `mean`, two thirds of the time not more than `spread` away.
    double around(double mean, double spread);
    /// The one she fights next: the league chooses her, and she waits until the fight. Without a name if there is none, in
    /// the week of the big tournament.
    const sArenaOpponent& opponent(sGirl& girl);
    /// A beast has no style, no experience and no gear.
    sArenaOpponent draw_beast();
    /// The weakest and the strongest beast.
    constexpr int WEAKEST_BEAST = 25;
    constexpr int STRONGEST_BEAST = 65;

    // ---------------------------------------------------------------------------------------------------------------
    //  The fight
    // ---------------------------------------------------------------------------------------------------------------
    constexpr int WOUND_WEEKS = 2;                      ///< a wounded fighter misses so many fights
    constexpr int TOO_HURT = 20;                        ///< with less health the arena does not let her in
    struct sResult {
        bool Won = false;
        bool Wounded = false;
        bool Blessed = false;       ///< she was wounded, and the blessing of the church healed her at once
        bool Again = false;         ///< a talisman gave the winner a second breath when she was beaten already
        bool Clinic = false;        ///< a clinic of the player heals the wound a week sooner (ArenaPatients.h)
        bool Infirmary = false;     ///< or the infirmary of her arena
        int WeeksOut = 0;           ///< how many weeks the wound costs her
        double Chance = 0;          ///< 0..1, before the fight
        double Hers = 0;            ///< the strengths
        double Others = 0;
        EStyle Style = NO_STYLE;    ///< in which she fought
    };
    /// Every fight has a winner. She gains experience and bruises, and may get a wound that keeps her out of the arena for
    /// WOUND_WEEKS weeks. She never dies. `beast`: half the experience.
    sResult fight(sGirl& girl, const sArenaOpponent& opponent, bool beast);
    /// The parts of it that come after the winner is known. What she learns; `lead` is how much stronger the other one is
    /// and `part` how much of it counts.
    void learn(sGirl& girl, bool won, double lead, double part = 1.0);
    /// Her bruises and maybe a wound, by `result.Won`; says in the result whether she is wounded.
    void suffer(sGirl& girl, sResult& result);
    /// She has got a wound in the arena: the blessing, the clinic, the infirmary and the salve help her, or she is out for
    /// WOUND_WEEKS weeks.
    void wound(sGirl& girl, sResult& result);
    bool wounded(const sGirl& girl);
    int weeks_wounded(const sGirl& girl);
    /// Whether she stands on the stage of a theatre this week, so she does not fight.
    bool on_stage(const sGirl& girl);
    /// Why she is not in the arena this week though she could fight: she plays herself in the theatre, or a brothel of the
    /// player gives the evening of the winner. Empty if she is there.
    std::string away(const sGirl& girl);
    /// Whether she has fought this week.
    bool fought(const sGirl& girl);
    /// The chance of a wound, 0..1; without a style in her own.
    double wound_chance(const sGirl& girl, bool won, EStyle style = NO_STYLE);

    /// Whether the job is a fight of the arena.
    bool is_fight(JOBS job);
    /// What to expect of the next fight in this job.
    struct sOutlook {
        double Wins = 0;            ///< 0..1
        double Wound = 0;           ///< 0..1
        bool Rests = false;         ///< it is the week of the big tournament and she is not in it
    };
    sOutlook outlook(sGirl& girl, JOBS job);
    std::string percent_text(double chance);            ///< "about 64 %", "under 1 %"

    /// How many come to see a fight between these two strengths, and how much more or fewer because of her: her fame, her
    /// looks and her traits (`work.fightarena`).
    double spectators(double hers, double others);
    double appeal(const sGirl& girl);
    /// The winner's side gets more of the crowd's gold than the loser's.
    constexpr double WINNER_PAY = 1.37;
    constexpr double LOSER_PAY = 0.63;
}

#endif // WM_GLADIATORS_H
