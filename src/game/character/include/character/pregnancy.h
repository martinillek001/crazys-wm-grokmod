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

#ifndef WM_PREGNANCY_H
#define WM_PREGNANCY_H

#include <string>
#include "utils/sPercent.h"

class sGirl;
class sChild;
class ICharacter;

/// The global anti-preg setting ("user.antipreg").
enum class EAntiPregMode {
    PER_GIRL,   ///< each girl's own "Use Anti-Preg" setting decides (default)
    ALL_ON,     ///< every girl uses anti-preg
    ALL_OFF     ///< no girl uses anti-preg
};

/// The mode that corresponds to the value of the setting. Unknown values mean PER_GIRL.
EAntiPregMode anti_preg_mode_from_string(const std::string& value);
const char* anti_preg_mode_name(EAntiPregMode mode);

/// Whether the girl would use anti-preg, given her own setting, the global mode and whether anti-preg is suppressed
/// for her at the moment. This does not look at the stock of potions.
bool wants_anti_preg(bool girl_setting, EAntiPregMode mode, bool suppressed = false);

/// The global mode of the current game.
EAntiPregMode anti_preg_mode();

/// Whether the girl uses anti-preg, according to her own setting and the global setting. All anti-preg checks
/// should use this instead of reading girl.m_UseAntiPreg directly.
bool girl_uses_anti_preg(const sGirl& girl);

/// Temporarily stops a girl from using anti-preg, e.g. because she has no access to it or forgets it.
/// The suppression ends when the object is destroyed. Suppressions can be nested.
class ScopedAntiPregSuppression {
public:
    ScopedAntiPregSuppression();
    ~ScopedAntiPregSuppression();
    ScopedAntiPregSuppression(const ScopedAntiPregSuppression&) = delete;
    ScopedAntiPregSuppression& operator=(const ScopedAntiPregSuppression&) = delete;
};

/// Whether sex could make a girl pregnant now.
enum class EPregnancyOutlook {
    CANNOT,         ///< she is pregnant, was so a short time ago, or is barren
    PROTECTED,      ///< she uses anti-preg, and there is a potion for her
    NO_POTION,      ///< she uses anti-preg, but there is no potion for her where she is
    NOT_USING       ///< she does not use anti-preg
};
/// This only looks: unlike fertility(), it does not take a potion.
EPregnancyOutlook pregnancy_outlook(const sGirl& girl);
/// She can, and nothing protects her.
bool may_get_pregnant(const sGirl& girl);

int fertility(const sGirl& girl);

/// The chance (in percent, 0-100) that a girl with the given fertility (in percent) gets pregnant from one or more
/// partners, each of which has the given base chance (the "pregnancy.chance.*" settings) to impregnate her.
/// The result is scaled by 'factor'. The base chance of the partner is a fraction of the girl's fertility,
/// so e.g. 25% fertility and 25% partner chance results in 6.25%.
double pregnancy_chance(double fertility, sPercent partner_chance, double factor = 1.0, int num_partners = 1);
void create_pregnancy(sGirl& girl, int num_children, int type, const ICharacter& father);
void handle_children(sGirl& girl, std::string& summary, bool PlayerControlled);

#endif //WM_PREGNANCY_H
