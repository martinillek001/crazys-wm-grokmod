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

#include "ArenaBusiness.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <tinyxml2.h>
#include <vector>
#include "Admirers.h"
#include "Establishment.h"
#include "Factions.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "cGold.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/src/arena/cArena.h"
#include "character/sGirl.h"

namespace arena {

namespace {
    const std::array<sClassData, NUM_CLASSES> CLASSES = {{
            {"Courtyard", 60, 35, 5, 0, 0, league::BRONZE, 1.0,
             "A yard with sand and a rope around it. The qualification and the bronze league fight here."},
            {"City Arena", 35, 50, 15, 6000, STANDS | INFIRMARY, league::SILVER, 1.0,
             "The silver league fights here, too, and more of the crowd has money."},
            {"Colosseum", 15, 50, 35, 20000, FENCE | BOXES, league::GOLD, 1.15,
             "The gold league and the big tournament are held here, and every fight brings 15% more."},
    }};

    constexpr EGroup LIKED_BY[gladiators::NUM_STYLES] = {RICH, MIDDLE, MIDDLE, POOR, POOR, MIDDLE, MIDDLE, RICH};
    constexpr double STYLES_OF[] = {2, 4, 2};
    /// How strongly the crowd shows what it likes.
    constexpr double TASTE = 0.25;

    EClass next(EClass c) { return static_cast<EClass>(std::min(NUM_CLASSES - 1, static_cast<int>(c) + 1)); }

    std::string joined(const std::vector<std::string>& names) {
        std::string text;
        for (std::size_t i = 0; i < names.size(); ++i) text += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
        return text;
    }

    std::string lower(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    std::string capital(std::string text) {
        if (!text.empty()) text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }

    std::string missing_text(const sBusiness& business, unsigned needs) {
        std::vector<std::string> names;
        for (const EEquipment e : ALL_EQUIPMENT) {
            if ((needs & e) && !business.has(e)) names.push_back(lower(equipment_data(e).Name));
        }
        return joined(names);
    }

    std::string with_article(EClass c) { return "a " + lower(class_data(c).Name); }
}

const sClassData& class_data(EClass c) { return CLASSES.at(static_cast<std::size_t>(c)); }

const sEquipmentData& equipment_data(EEquipment e) {
    static const sEquipmentData STANDS_DATA = {"Stands", 3000,
            "The crowd pays in full for the best four fights of a night, not for three. A city arena needs them."};
    static const sEquipmentData INFIRMARY_DATA = {"Infirmary", 2500,
            "Once in four weeks a wounded fighter is back a week sooner. A city arena needs it."};
    static const sEquipmentData FENCE_DATA = {"Rune fence", 4000,
            "It keeps spells and broken blades away from the crowd. It earns nothing by itself, but the city hall does not "
            "allow a colosseum without it."};
    static const sEquipmentData BOXES_DATA = {"Boxes", 6000,
            "A second noble can be the patron of one of your fighters. A colosseum needs them."};
    static const sEquipmentData STABLES_DATA = {"Stables", 4000,
            "Your racers can have horses and chariots of their own. No class needs them."};
    return e == STABLES ? STABLES_DATA : e == STANDS ? STANDS_DATA : e == INFIRMARY ? INFIRMARY_DATA : e == FENCE ? FENCE_DATA : BOXES_DATA;
}

void sBusiness::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("ArenaClass", static_cast<int>(Class));
    if (Equipment) el.SetAttribute("ArenaEquipment", Equipment);
    if (InfirmaryFree) el.SetAttribute("InfirmaryFree", InfirmaryFree);
    if (Admirers) el.SetAttribute("Admirers", Admirers);
}

void sBusiness::load(const tinyxml2::XMLElement& el) {
    constexpr unsigned ALL = STANDS | INFIRMARY | FENCE | BOXES | STABLES;
    // an arena from before the classes keeps what it earned
    const bool old = !el.Attribute("ArenaClass");
    Class = static_cast<EClass>(std::clamp(el.IntAttribute("ArenaClass", static_cast<int>(EClass::CITY)), 0, NUM_CLASSES - 1));
    Equipment = el.UnsignedAttribute("ArenaEquipment", old ? STANDS | INFIRMARY : 0) & ALL;
    InfirmaryFree = el.IntAttribute("InfirmaryFree", 0);
    Admirers = std::clamp(el.IntAttribute("Admirers", admirers::NOBODY), 0, admirers::NUM_WHO - 1);
}

sBusiness* of(cBuilding& building) {
    auto* arena = dynamic_cast<sArena*>(&building);
    return arena ? &arena->business() : nullptr;
}

const sBusiness* of(const cBuilding& building) { return of(const_cast<cBuilding&>(building)); }

bool any_has(EEquipment e) {
    const auto& all = g_Game->buildings().buildings();
    return std::any_of(all.begin(), all.end(), [e](const auto& building) {
        const auto* business = of(*building);
        return business && business->has(e);
    });
}

// ---------------------------------------------------------------------------------------------------------------------
//  Buying
// ---------------------------------------------------------------------------------------------------------------------
int licence_price(const cBuilding& building) {
    const auto* business = of(building);
    if (!business || business->Class == EClass::COLOSSEUM) return 0;
    const int city_hall = g_Game->factions().standing(factions::EFaction::CITY_HALL);
    return class_data(next(business->Class)).Licence * factions::licence_percent(city_hall) / 100 *
           (100 - g_Game->league().licence_discount()) / 100;
}

std::string why_not_upgrade(const cBuilding& building) {
    const auto* business = of(building);
    if (!business) return "This is no arena.";
    if (business->Class == EClass::COLOSSEUM) return "This is already a colosseum.";
    const EClass target = next(business->Class);
    if (const auto missing = missing_text(*business, class_data(target).Needs); !missing.empty()) {
        return capital(with_article(target)) + " needs " + missing + " first.";
    }
    if (target == EClass::COLOSSEUM) {
        const auto tier = g_Game->factions().tier(factions::EFaction::CITY_HALL);
        if (tier == factions::ETier::HOSTILE || tier == factions::ETier::ENEMY) {
            return "The city hall is " + std::string(factions::tier_name(tier)) + " to you and will not license a colosseum. "
                   "Bribes to the officials win it over.";
        }
    }
    const int price = licence_price(building);
    if (!g_Game->gold().afford(price)) {
        return "The licence for " + with_article(target) + " costs " + std::to_string(price) + " gold.";
    }
    return "";
}

bool upgrade(cBuilding& building) {
    if (!why_not_upgrade(building).empty()) return false;
    if (!g_Game->gold().brothel_cost(licence_price(building))) return false;
    g_Game->league().licence_bought();
    auto& business = *of(building);
    business.Class = next(business.Class);
    return true;
}

std::string why_not_buy(const cBuilding& building, EEquipment e) {
    const auto* business = of(building);
    if (!business) return "This is no arena.";
    const auto& what = equipment_data(e);
    if (business->has(e)) return "Your arena has this already.";
    if (!g_Game->gold().afford(what.Price)) return std::string(what.Name) + ": " + std::to_string(what.Price) + " gold.";
    return "";
}

bool buy(cBuilding& building, EEquipment e) {
    if (!why_not_buy(building, e).empty()) return false;
    if (!g_Game->gold().brothel_cost(equipment_data(e).Price)) return false;
    of(building)->Equipment |= e;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The crowd
// ---------------------------------------------------------------------------------------------------------------------
sCrowd crowd(const cBuilding& building) {
    sCrowd result;
    const auto* business = of(building);
    if (!business) return result;
    const auto& data = class_data(business->Class);
    result = {data.Poor, data.Middle, data.Rich, establishment::advertising_shift(static_cast<double>(building.m_AdvertisingBudget))};
    establishment::more_rich(result.Posters, result.Poor, result.Middle, result.Rich);
    return result;
}

EGroup liked_by(int style) { return LIKED_BY[std::clamp(style, 0, gladiators::NUM_STYLES - 1)]; }

double style_factor(const sCrowd& crowd, int style) {
    if (style < 0 || style >= gladiators::NUM_STYLES) return 1.0;
    const EGroup group = LIKED_BY[style];
    const double part = (group == POOR ? crowd.Poor : group == MIDDLE ? crowd.Middle : crowd.Rich) / 100.0 / STYLES_OF[group];
    return 1.0 + std::clamp(TASTE * (gladiators::NUM_STYLES * part - 1.0), -STYLE_LIMIT, STYLE_LIMIT);
}

std::string styles_text(const sCrowd& crowd, bool best) {
    static const char* names[gladiators::NUM_STYLES] = {"swordswomen", "ironclads", "netfighters", "berserkers", "fire mages",
                                                        "ice mages", "ward mages", "illusionists"};
    double most = style_factor(crowd, 0);
    for (int style = 1; style < gladiators::NUM_STYLES; ++style) {
        most = best ? std::max(most, style_factor(crowd, style)) : std::min(most, style_factor(crowd, style));
    }
    std::vector<std::string> liked;
    for (int style = 0; style < gladiators::NUM_STYLES; ++style) {
        if (std::abs(style_factor(crowd, style) - most) < 0.001) liked.emplace_back(names[style]);
    }
    return joined(liked);
}

double class_factor(EClass c, int league) {
    const auto& data = class_data(c);
    // the best league is number 0
    return data.Pay * (league < data.League ? ELSEWHERE_PERCENT / 100.0 : 1.0);
}

double posters_factor(const sCrowd& crowd) { return 1.0 + POSTER_PAY * crowd.Posters; }

double announcer_points(double performance) { return STYLE_LIMIT * std::clamp(performance / ANNOUNCER_BEST, 0.0, 1.0); }

bool has_announcer(const cBuilding& building) { return building.num_girls_on_job(JOB_ANNOUNCER, SHIFT_NIGHT) > 0; }

double fame_factor() { return 1.0 + LEGEND_PAY * std::min(LEGENDS, g_Game->league().own_legends()); }

bool infirmary_takes(const sGirl& girl) {
    auto* business = girl.m_Building ? of(*girl.m_Building) : nullptr;
    const int week = static_cast<int>(g_Game->get_weeks_played());
    if (!business || !business->has(INFIRMARY) || business->InfirmaryFree > week) return false;
    business->InfirmaryFree = week + INFIRMARY_WEEKS;
    return true;
}

const cBuilding* host() {
    for (const auto& building : g_Game->buildings().buildings()) {
        const auto* business = of(*building);
        if (business && business->Class == EClass::COLOSSEUM) return building.get();
    }
    return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
//  The texts
// ---------------------------------------------------------------------------------------------------------------------
std::string class_text(const cBuilding& building) {
    const auto& business = *of(building);
    const auto& data = class_data(business.Class);
    std::stringstream ss;
    ss << data.Name << ": " << data.Poor << "% poor, " << data.Middle << "% middle class, " << data.Rich << "% rich.\n";
    if (business.Class == EClass::COLOSSEUM) {
        ss << "Every fight brings 15% more. The big tournament is held here and brings " << GATE << " gold at the gate.";
        return ss.str();
    }
    ss << "Fights of the " << (business.Class == EClass::COURTYARD ? "silver and gold" : "gold") << " league pay 15% less here.\n";
    const EClass target = next(business.Class);
    const auto missing = missing_text(business, class_data(target).Needs);
    ss << "Next: " << class_data(target).Name << " for " << licence_price(building) << " gold" << (missing.empty() ? "" : ", " + missing) << ".";
    return ss.str();
}

std::string equipment_text(const cBuilding& building) {
    const auto& business = *of(building);
    std::vector<std::string> here, open;
    for (const EEquipment e : ALL_EQUIPMENT) {
        const auto& what = equipment_data(e);
        if (business.has(e)) here.push_back(lower(what.Name));
        else open.push_back(lower(what.Name) + " (" + std::to_string(what.Price) + ")");
    }
    std::string text = here.empty() ? "" : "Here: " + joined(here) + ".";
    if (!open.empty()) text += (text.empty() ? "" : "\n") + std::string("For gold: ") + joined(open) + ".";
    return text;
}

std::string crowd_text(const cBuilding& building) {
    const auto who = crowd(building);
    std::string text = "This crowd likes " + styles_text(who, true) + " best and " + styles_text(who, false) + " least.";
    if (building.m_AdvertisingGold > 0) {
        text += " Last week the guests of the posters paid " + std::to_string(building.m_AdvertisingGold) + " gold more.";
    }
    return text;
}

} // namespace arena
