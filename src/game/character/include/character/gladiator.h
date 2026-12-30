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

#ifndef WM_CHARACTER_GLADIATOR_H
#define WM_CHARACTER_GLADIATOR_H

#include <string>

namespace tinyxml2 {
    class XMLElement;
}

/// The woman (or the beast) that a girl of the arena fights next. She exists only as these numbers.
struct sArenaOpponent {
    int Id = 0;                 ///< in the league (League.h); 0 for somebody from outside of it
    std::string Name;           ///< empty: nobody is chosen yet
    int Style = 0;              ///< gladiators::EStyle
    double Skills = 0;          ///< 0..100
    double Experience = 0;      ///< 0..100
    int Gear = 0;               ///< what her weapon and armor add
    bool Free = false;          ///< nobody owns her, so she may join the player
    bool Guarded = false;       ///< no style has an advantage over her: the accessory of her style (ArenaKit.h)
    bool SecondBreath = false;  ///< the talisman: a fight she loses may be fought again
    int Week = 0;               ///< the week in which the arena chose her
};

/// The kit of a fighter, made for her or bought for her (ArenaKit.h). None of it is an item of her inventory.
struct sArenaKit {
    static constexpr int SLOTS = 3;             ///< kit::ESlot
    struct sPiece {
        int Grade = 0;          ///< kit::EGrade; 0 for none
        bool Magic = false;     ///< a focus or a robe instead of a weapon or armor
    };
    struct sOrder {
        int What = 0;           ///< the grade or the accessory; 0 for no order
        int Done = 0;           ///< the craft points that are in it already
    };
    sPiece Pieces[2];           ///< the weapon and the armor
    int Accessory = 0;          ///< kit::EAccessory
    int AccessoryStyle = -1;    ///< gladiators::EStyle, for the accessory of a style
    int Evenings = 0;           ///< how many evenings of fights the accessory still lasts
    sOrder Orders[SLOTS];
    int Drinks = 0;             ///< kit::EDrinks: when she gets a draught
    int DrinkWeek = -1;         ///< the week in which she got the last one
    int WornWeek = -1;          ///< the week in which she fought last

    bool empty() const;
    void save(tinyxml2::XMLElement& gladiator) const;
    void load(const tinyxml2::XMLElement& gladiator);
};

/// What the arena knows of a girl: her style, her experience and her next fight (Gladiators.h).
struct sGladiator {
    int Style = -1;             ///< gladiators::EStyle; below 0 until she fights, trains or the player chooses
    int NewStyle = -1;          ///< the style she learns, below 0 for none
    int StyleWeeks = 0;         ///< how long she still learns it
    int StyleWeek = -1;         ///< the last week that counted
    int Second = -1;            ///< her second style, below 0 for none
    int SecondWeeks = 0;        ///< how long she still learns it; 0 when she can use it
    int SecondWeek = -1;        ///< the last week that counted
    int FoughtStyle = -1;       ///< the style of her last fight; not saved, it is for the shift she fights in
    double Experience = -1;     ///< 0..100; below 0 until she fights or trains
    int Tactics = 0;            ///< gladiators::ETactics
    int StageWeek = -1;         ///< the week in which she plays herself in the theatre and does not fight (HeroPlay.h)
    bool EveningOffer = false;  ///< she has won the big tournament, and the player has not said yet how she spends the week after it
    int EveningWeek = -1;       ///< the week of her evening in a brothel of the player, in which she does not fight (WinnersEvening.h)
    std::string EveningAt;      ///< and the name of the brothel
    int FedWeek = -1;           ///< the last week in which she had the hearty food of the farm (Kitchen.h)
    int MetWeek = -1;           ///< the last week in which she met her admirers (Admirers.h),
    int Guests = 0;             ///< and how many of them come to a brothel or a casino of the player in the week after it
    bool InTime = false;        ///< her escort brought her home in time from it (ArenaWatch.h)
    int FreedomFrom = -1;       ///< she fights for her freedom since she had won so many fights; below 0 for no promise (FreedomFight.h)
    int HealedWeek = 0;         ///< a wound keeps her out of the arena until this week
    int Wins = 0;
    int Losses = 0;
    bool Retired = false;       ///< she has ended her career and does not fight any more (League.h)
    sArenaOpponent Opponent;
    sArenaKit Kit;

    void save(tinyxml2::XMLElement& girl) const;
    void load(const tinyxml2::XMLElement& girl);
};

#endif // WM_CHARACTER_GLADIATOR_H
