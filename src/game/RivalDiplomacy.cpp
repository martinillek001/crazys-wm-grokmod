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

#include "RivalDiplomacy.h"
#include <algorithm>
#include <cstdlib>
#include <tinyxml2.h>
#include "cRng.h"
#include "xml/util.h"

extern cRng g_Dice;

namespace diplomacy {

const char* name(ECharacter character) {
    switch (character) {
        case ECharacter::PREDATORY: return "Predatory";
        case ECharacter::VENGEFUL:  return "Vengeful";
        case ECharacter::CAUTIOUS:  return "Cautious";
    }
    return "Cautious";
}

const char* key(ECharacter character) {
    switch (character) {
        case ECharacter::PREDATORY: return "predatory";
        case ECharacter::VENGEFUL:  return "vengeful";
        case ECharacter::CAUTIOUS:  return "cautious";
    }
    return "cautious";
}

bool by_key(const std::string& text, ECharacter& character) {
    for (ECharacter c : ALL_CHARACTERS) {
        if (text == key(c)) {
            character = c;
            return true;
        }
    }
    return false;
}

const char* description(ECharacter character) {
    switch (character) {
        case ECharacter::PREDATORY:
            return "Grabs territory fast and goes for the weak: twice as often for you while you have fewer gangs.";
        case ECharacter::VENGEFUL:
            return "Takes every blow twice as hard and holds a grudge: its revenge lasts 8 weeks. Once hostile, it "
                   "comes for you anywhere.";
        case ECharacter::CAUTIOUS:
            return "Avoids a fight: rarely comes for you, takes revenge only at war, pulls back early and takes a "
                   "cheap truce.";
    }
    return "";
}

ECharacter random_character() {
    return ALL_CHARACTERS[g_Dice % CHARACTERS];
}

int ransom_percent(ECharacter character) {
    switch (character) {
        case ECharacter::PREDATORY: return 150;
        case ECharacter::CAUTIOUS:  return 50;
        default:                    return 100;
    }
}

int losing_percent(ECharacter character) {
    switch (character) {
        case ECharacter::PREDATORY: return 33;
        case ECharacter::CAUTIOUS:  return 67;
        default:                    return 50;
    }
}

const char* stance_name(EStance stance) {
    switch (stance) {
        case EStance::REVENGE: return "Revenge";
        case EStance::RETREAT: return "Retreat";
        default:               return "Expansion";
    }
}

const char* stance_key(EStance stance) {
    switch (stance) {
        case EStance::REVENGE: return "revenge";
        case EStance::RETREAT: return "retreat";
        default:               return "expansion";
    }
}

bool stance_by_key(const std::string& key, EStance& stance) {
    for (EStance candidate : {EStance::EXPANSION, EStance::REVENGE, EStance::RETREAT}) {
        if (key == stance_key(candidate)) {
            stance = candidate;
            return true;
        }
    }
    return false;
}

int revenge_weeks(ECharacter character) {
    return character == ECharacter::VENGEFUL ? GRUDGE_WEEKS : REVENGE_WEEKS;
}

EStance stance(const sStanceInput& input) {
    // the blows have cost it its gangs, or it cannot pay them: it pulls back, whatever it would like to do
    if (input.InTrouble) return EStance::RETREAT;
    if (input.GangsBefore > 0 && input.Gangs * 100 <= input.GangsBefore * losing_percent(input.Character))
        return EStance::RETREAT;
    if (input.AtWar) return EStance::REVENGE;
    // a deal keeps the peace, and a cautious rival fights back only at war
    if (input.AtPeace || input.Character == ECharacter::CAUTIOUS) return EStance::EXPANSION;
    // a blow of the last weeks calls for revenge, unless the rival thinks well of the player (his gifts)
    if (input.WeeksSinceHit >= 0 && input.WeeksSinceHit <= revenge_weeks(input.Character) &&
        static_cast<int>(input.Attitude) <= static_cast<int>(factions::ETier::NEUTRAL))
        return EStance::REVENGE;
    return EStance::EXPANSION;
}

int tribute(int weekly_income) {
    return std::max(MIN_TRIBUTE, std::min(MAX_TRIBUTE, weekly_income * TRIBUTE_PERCENT / 100));
}

int difficulty_points(const ECharacter* character) {
    if (!character) return 2;
    switch (*character) {
        case ECharacter::PREDATORY: return 3;
        case ECharacter::CAUTIOUS:  return 1;
        default:                    return 2;
    }
}

EDifficulty difficulty(int points) {
    if (points <= 6) return EDifficulty::EASY;
    if (points <= 9) return EDifficulty::NORMAL;
    return EDifficulty::HARD;
}

const char* difficulty_name(EDifficulty difficulty) {
    switch (difficulty) {
        case EDifficulty::EASY: return "Easy";
        case EDifficulty::HARD: return "Hard";
        default:                return "Normal";
    }
}

int player_weight(factions::ETier tier) {
    switch (tier) {
        case factions::ETier::ENEMY:      return 6;
        case factions::ETier::HOSTILE:    return 4;
        case factions::ETier::FAVOURABLE: return 1;
        case factions::ETier::ALLY:       return 0;
        default:                          return 2;
    }
}

namespace {
    constexpr int MIN_TENTHS = factions::MIN_STANDING * 10;
    constexpr int MAX_TENTHS = factions::MAX_STANDING * 10;
    /// a reason smaller than half a point is forgotten
    constexpr int FORGOTTEN_TENTHS = 5;
}

std::string tenths_text(int tenths) {
    std::string text = std::to_string(tenths / 10);
    if (tenths % 10 != 0) text += "." + std::to_string(std::abs(tenths % 10));
    return text;
}

int cAttitude::points() const {
    return factions::to_points(m_Tenths);
}

int cAttitude::change(int amount, const std::string& reason) {
    const int before = m_Tenths;
    change_tenths(amount * 10, reason);
    return factions::to_points(m_Tenths) - factions::to_points(before);
}

int cAttitude::change_tenths(int tenths, const std::string& reason) {
    const int before = m_Tenths;
    m_Tenths = std::max(MIN_TENTHS, std::min(MAX_TENTHS, m_Tenths + tenths));
    const int moved = m_Tenths - before;
    if (moved != 0) m_Reasons[reason] += moved;
    return moved;
}

int cAttitude::offend(int amount, const std::string& reason, bool vengeful) {
    m_Offended = true;
    if (vengeful) {
        amount *= VENGEFUL_FACTOR;
        m_Grudge = GRUDGE_WEEKS;
    }
    return change(amount, reason);
}

void cAttitude::week_end(bool at_war) {
    const bool offended = m_Offended;
    m_Offended = false;
    if (offended) return;
    if (m_Grudge > 0) {
        --m_Grudge;
        return;
    }
    if (at_war || m_Tenths == 0) return;
    const int before = m_Tenths;
    m_Tenths += factions::drift_tenths(m_Tenths);
    // the reasons fade with it, so that they keep explaining it
    for (auto it = m_Reasons.begin(); it != m_Reasons.end();) {
        it->second = (int)((long long)it->second * m_Tenths / before);
        if (std::abs(it->second) < FORGOTTEN_TENTHS) it = m_Reasons.erase(it);
        else ++it;
    }
}

std::vector<std::pair<std::string, int>> cAttitude::reasons(int count) const {
    std::vector<std::pair<std::string, int>> list;
    for (const auto& reason : m_Reasons) {
        const int points = factions::to_points(reason.second);
        if (points != 0) list.emplace_back(reason.first, points);
    }
    std::stable_sort(list.begin(), list.end(), [](const auto& a, const auto& b) {
        return std::abs(a.second) > std::abs(b.second);
    });
    if ((int)list.size() > count) list.resize(count);
    return list;
}

std::string cAttitude::reasons_text(int count) const {
    std::string text;
    for (const auto& reason : reasons(count)) {
        if (!text.empty()) text += ", ";
        text += reason.first + " " + (reason.second > 0 ? "+" : "") + std::to_string(reason.second);
    }
    return text;
}

void cAttitude::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("Attitude", m_Tenths);
    if (m_Offended) el.SetAttribute("Offended", true);
    if (m_Grudge > 0) el.SetAttribute("Grudge", m_Grudge);
    if (m_Reasons.empty()) return;
    auto& reasons = PushNewElement(el, "AttitudeReasons");
    for (const auto& reason : m_Reasons) {
        auto& node = PushNewElement(reasons, "Reason");
        node.SetAttribute("Text", reason.first.c_str());
        node.SetAttribute("Tenths", reason.second);
    }
}

void cAttitude::load(const tinyxml2::XMLElement& el) {
    m_Tenths = std::max(MIN_TENTHS, std::min(MAX_TENTHS, el.IntAttribute("Attitude", 0)));
    m_Offended = el.BoolAttribute("Offended", false);
    m_Grudge = std::max(0, el.IntAttribute("Grudge", 0));
    m_Reasons.clear();
    if (const auto* reasons = el.FirstChildElement("AttitudeReasons")) {
        for (auto* node = reasons->FirstChildElement("Reason"); node; node = node->NextSiblingElement("Reason")) {
            const char* text = node->Attribute("Text");
            if (text) m_Reasons[text] = node->IntAttribute("Tenths", 0);
        }
    }
}

}
