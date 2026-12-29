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

#include "SaveFormat.h"
#include "Establishment.h"
#include "Districts.h"
#include "RivalDiplomacy.h"
#include "Factions.h"
#include "TownLots.h"
#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <tinyxml2.h>
#include "Constants.h"
#include "Revision.h"
#include "CLog.h"
#include "xml/util.h"

namespace save_format {
namespace {
    /// The major version that WhoreMaster 7.2.2 and Velvet Crown before 1.0 wrote; their saves have no format number.
    constexpr int LEGACY_MAJOR_VERSION = 7;

    /// The businesses of the districts as stage 3c made them (Rose Street, the Market, Upper Town, Lower Town), before
    /// stage 6b cut the Harbour out of the Market and Lower Town.
    const districts::Counts STAGE_3C_SIZES = {40, 80, 50, 80, 0};

    /// One step of the converter: turns a save of format N into format N + 1 and notes what the player should know.
    using step_fn = std::function<void(tinyxml2::XMLElement& root, std::vector<std::string>& notes)>;

    /// 0 -> 1: Velvet Crown 1.0. The data of the game did not change; the save only gets its format number, and the
    /// version attributes are written anew at the next save.
    void to_velvet_crown_1_0(tinyxml2::XMLElement&, std::vector<std::string>&) {
    }

    // ---- 1 -> 2 ------------------------------------------------------------------------------------------------------

    /// the attributes of a girl that hold the name of a job
    const char* const JOB_ATTRIBUTES[] = {"DayJob", "NightJob", "PrevDayJob", "PrevNightJob", "YesterDayJob",
                                          "YesterNightJob", "AutoRestDayJob", "AutoRestNightJob", "TreatmentKind"};

    /// the jobs that were merged into another one or removed with the community centre, by their old name
    const std::map<std::string, std::string>& renamed_jobs() {
        static const std::map<std::string, std::string> map = {
                {"Hall Whore", "Brothel Whore"},
                {"Strip Club Whore", "Brothel Whore"},
                {"Peep Show", "Brothel Stripper"},
                {"Strip Club Barmaid", "Brothel Barmaid"},
                {"Strip Club Waitress", "Brothel Barmaid"},
                {"Strip Club Stripper", "Casino Stripper"},
                {"Centre Manager", "Free Time"},
                {"Feed Poor", "Free Time"},
                {"Community Service", "Free Time"},
                {"Clean Centre", "Free Time"},
        };
        return map;
    }

    /// the jobs of the casino; before stage 2a the girls did them in a brothel
    const std::set<std::string>& casino_jobs() {
        static const std::set<std::string> jobs = {"Barmaid", "Waitress", "Singer", "Piano", "Escort", "Bar Cook",
                                                   "Game Dealer", "Entertainer", "XXX Entertainer", "Casino Stripper"};
        return jobs;
    }

    /// the counselor and the therapies, which moved from the community centre to the clinic
    const std::set<std::string>& therapy_jobs() {
        static const std::set<std::string> jobs = {"Counselor", "Rehab", "Therapy", "Extreme Therapy",
                                                   "Anger Management"};
        return jobs;
    }

    /// the jobs that any building offers
    bool is_general_job(const std::string& job) {
        return job == "Free Time" || job == "255" || job == "Cleaning" || job == "Security" || job == "Advertising" ||
               job == "Customer Service";
    }

    void rename_jobs(tinyxml2::XMLElement& element) {
        if (std::string(element.Name()) == "Girl") {
            for (const char* attribute : JOB_ATTRIBUTES) {
                const char* value = element.Attribute(attribute);
                if (!value) continue;
                auto found = renamed_jobs().find(value);
                if (found != renamed_jobs().end()) element.SetAttribute(attribute, found->second.c_str());
            }
        }
        for (auto* child = element.FirstChildElement(); child; child = child->NextSiblingElement()) {
            rename_jobs(*child);
        }
    }

    std::string job_of(const tinyxml2::XMLElement& girl, const char* attribute) {
        const char* value = girl.Attribute(attribute);
        return value ? value : "255";
    }

    /// Sets every job attribute of the girl that names one of these jobs to Free Time.
    void reset_jobs(tinyxml2::XMLElement& girl, const std::function<bool(const std::string&)>& which) {
        for (const char* attribute : JOB_ATTRIBUTES) {
            if (std::string(attribute) == "TreatmentKind") continue;
            const char* value = girl.Attribute(attribute);
            if (value && which(value)) girl.SetAttribute(attribute, "Free Time");
        }
    }

    tinyxml2::XMLElement* new_child(tinyxml2::XMLElement& parent, const char* name) {
        auto* child = parent.GetDocument()->NewElement(name);
        parent.InsertEndChild(child);
        return child;
    }

    tinyxml2::XMLElement& girls_of(tinyxml2::XMLElement& building) {
        auto* girls = building.FirstChildElement("Girls");
        if (!girls) girls = new_child(building, "Girls");
        return *girls;
    }

    /// the name the player knows her by
    std::string name_of(const tinyxml2::XMLElement& girl) {
        if (const auto* name_el = girl.FirstChildElement("Name")) {
            if (const char* full = name_el->Attribute("Full")) return full;
        }
        const char* name = girl.Attribute("Name");
        return name ? name : "a girl";
    }

    std::string list_of(const std::vector<std::string>& names) {
        std::string text;
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (i > 0) text += (i + 1 == names.size()) ? " and " : ", ";
            text += names[i];
        }
        return text;
    }

    /// 1 -> 2: stage 2a of the rebuild. The jobs that were merged get their new name; the girls on the jobs of the bar
    /// and the gambling hall move from the brothel to a casino, which the player gets for free; the community centre
    /// is sold, its counselor and patients move to the clinic (or rest in a brothel without one).
    void to_casino(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        rename_jobs(root);

        auto* buildings = root.FirstChildElement("Buildings");
        if (!buildings) return;
        tinyxml2::XMLElement* first_brothel = buildings->FirstChildElement("Brothel");
        tinyxml2::XMLElement* house = buildings->FirstChildElement("House");
        tinyxml2::XMLElement* clinic = buildings->FirstChildElement("Clinic");
        tinyxml2::XMLElement* casino = buildings->FirstChildElement("Casino");

        // the girls of the bar and the gambling hall go to the casino
        std::vector<std::string> moved, stayed;
        for (auto* brothel = buildings->FirstChildElement("Brothel"); brothel;
             brothel = brothel->NextSiblingElement("Brothel")) {
            auto& girls = girls_of(*brothel);
            std::vector<tinyxml2::XMLElement*> to_move;
            for (auto* girl = girls.FirstChildElement("Girl"); girl; girl = girl->NextSiblingElement("Girl")) {
                const std::string day = job_of(*girl, "DayJob"), night = job_of(*girl, "NightJob");
                const bool casino_day = casino_jobs().count(day) > 0, casino_night = casino_jobs().count(night) > 0;
                if (!casino_day && !casino_night) continue;
                // a girl who whores or strips in the brothel on her other shift stays there
                const bool brothel_day = !casino_day && !is_general_job(day);
                const bool brothel_night = !casino_night && !is_general_job(night);
                if (brothel_day || brothel_night) {
                    reset_jobs(*girl, [](const std::string& job) { return casino_jobs().count(job) > 0; });
                    stayed.push_back(name_of(*girl));
                } else {
                    to_move.push_back(girl);
                }
            }
            if (to_move.empty()) continue;
            if (!casino) {
                casino = new_child(*buildings, "Casino");
                casino->SetAttribute("Name", "Casino");
                casino->SetAttribute("BackgroundImage", "Centre.jpg");
                casino->SetAttribute("NumRooms", 20);
                new_child(*casino, "Girls");
            }
            auto& casino_girls = girls_of(*casino);
            for (auto* girl : to_move) {
                // the jobs she had in the brothel are not offered in the casino
                reset_jobs(*girl, [](const std::string& job) {
                    return !casino_jobs().count(job) && !is_general_job(job);
                });
                moved.push_back(name_of(*girl));
                casino_girls.InsertEndChild(girl);
            }
        }
        if (!moved.empty()) {
            notes.push_back("The bar and the gambling hall moved out of the brothel into a new building, the Casino, "
                            "and you got one for free. " + list_of(moved) + (moved.size() == 1 ? " works" : " work") +
                            " there now.");
        }
        if (!stayed.empty()) {
            notes.push_back(list_of(stayed) + (stayed.size() == 1 ? " has" : " have") + " a shift in the bar or the "
                            "gambling hall and another one in the brothel. The bar and the gambling hall moved to the "
                            "Casino, so " + (stayed.size() == 1 ? "she stays" : "they stay") + " in the brothel and "
                            "rest on that shift.");
        }

        // the community centre is sold
        for (auto* centre = buildings->FirstChildElement("Centre"); centre;
             centre = buildings->FirstChildElement("Centre")) {
            std::vector<std::string> to_clinic, to_brothel;
            auto& girls = girls_of(*centre);
            while (auto* girl = girls.FirstChildElement("Girl")) {
                const bool therapy = therapy_jobs().count(job_of(*girl, "DayJob")) ||
                                     therapy_jobs().count(job_of(*girl, "NightJob"));
                // the study: the girls of the centre rest in the house; the counselor and her patients go on in the clinic
                tinyxml2::XMLElement* target = (therapy && clinic) ? clinic : (house ? house : first_brothel);
                if (!target) target = buildings->FirstChildElement();
                if (target == centre) break;
                if (target != clinic) {
                    reset_jobs(*girl, [](const std::string& job) { return !is_general_job(job); });
                    to_brothel.push_back(name_of(*girl));
                } else {
                    to_clinic.push_back(name_of(*girl));
                }
                girls_of(*target).InsertEndChild(girl);
            }
            buildings->DeleteChild(centre);
            if (auto* gold = root.FirstChildElement("Gold")) {
                gold->SetAttribute("value", gold->DoubleAttribute("value", 0) + 5000);
            }
            std::string note = "The Community Centre was closed: its therapies moved to the clinic, and the Casino "
                               "takes its lot in town. You sold the building for 5000 gold.";
            if (!to_clinic.empty()) {
                note += " " + list_of(to_clinic) + (to_clinic.size() == 1 ? " goes" : " go") + " on with the "
                        "therapies in the clinic.";
            }
            if (!to_brothel.empty()) {
                note += " " + list_of(to_brothel) + " moved to your " + (house ? "house" : "brothel") + " and " +
                        (to_brothel.size() == 1 ? "rests" : "rest") + " there.";
            }
            notes.push_back(note);
        }
    }

    // ---- 2 -> 3 ------------------------------------------------------------------------------------------------------

    /// the crafts, which the arena (weapons, shoes, jewellery) and the farm (clothes, other goods) offered before
    const std::set<std::string>& craft_jobs() {
        static const std::set<std::string> jobs = {"Blacksmith", "Cobbler", "Jeweler", "Tailor", "Make Items"};
        return jobs;
    }

    /// 2 -> 3: stage 2a, the workshop. The girls who only craft in the arena or the farm move to a workshop, which the
    /// player gets for free; a girl who has another job there on her other shift stays and rests on the craft's shift.
    void to_workshop(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        auto* buildings = root.FirstChildElement("Buildings");
        if (!buildings) return;
        tinyxml2::XMLElement* workshop = buildings->FirstChildElement("Workshop");

        std::vector<std::string> moved, stayed;
        std::vector<tinyxml2::XMLElement*> sources;
        for (const char* tag : {"Arena", "Farm"}) {
            for (auto* b = buildings->FirstChildElement(tag); b; b = b->NextSiblingElement(tag)) sources.push_back(b);
        }
        for (auto* source : sources) {
            auto& girls = girls_of(*source);
            std::vector<tinyxml2::XMLElement*> to_move;
            for (auto* girl = girls.FirstChildElement("Girl"); girl; girl = girl->NextSiblingElement("Girl")) {
                const std::string day = job_of(*girl, "DayJob"), night = job_of(*girl, "NightJob");
                const bool craft_day = craft_jobs().count(day) > 0, craft_night = craft_jobs().count(night) > 0;
                if (!craft_day && !craft_night) continue;
                const bool other_day = !craft_day && !is_general_job(day);
                const bool other_night = !craft_night && !is_general_job(night);
                if (other_day || other_night) {
                    reset_jobs(*girl, [](const std::string& job) { return craft_jobs().count(job) > 0; });
                    stayed.push_back(name_of(*girl));
                } else {
                    to_move.push_back(girl);
                }
            }
            // the crafts are gone from here, also from the jobs she had before
            for (auto* girl = girls.FirstChildElement("Girl"); girl; girl = girl->NextSiblingElement("Girl")) {
                if (std::find(to_move.begin(), to_move.end(), girl) != to_move.end()) continue;
                reset_jobs(*girl, [](const std::string& job) { return craft_jobs().count(job) > 0; });
            }
            if (to_move.empty()) continue;
            if (!workshop) {
                workshop = new_child(*buildings, "Workshop");
                workshop->SetAttribute("Name", "Workshop");
                workshop->SetAttribute("BackgroundImage", "Brothel5.jpg");
                workshop->SetAttribute("NumRooms", 20);
                new_child(*workshop, "Girls");
            }
            auto& workshop_girls = girls_of(*workshop);
            for (auto* girl : to_move) {
                reset_jobs(*girl, [](const std::string& job) {
                    return !craft_jobs().count(job) && !is_general_job(job);
                });
                moved.push_back(name_of(*girl));
                workshop_girls.InsertEndChild(girl);
            }
        }
        if (!moved.empty()) {
            notes.push_back("The crafts moved out of the arena and the farm into a new building, the Workshop, and you "
                            "got one for free. " + list_of(moved) + (moved.size() == 1 ? " works" : " work") +
                            " there now. A seller in the workshop sells what the girls make.");
        }
        if (!stayed.empty()) {
            notes.push_back(list_of(stayed) + (stayed.size() == 1 ? " has" : " have") + " a shift at a craft and "
                            "another one at a different job. The crafts moved to the Workshop, so " +
                            (stayed.size() == 1 ? "she stays" : "they stay") + " where " +
                            (stayed.size() == 1 ? "she was" : "they were") + " and rest on that shift.");
        }
    }

    // ---- 3 -> 4 ------------------------------------------------------------------------------------------------------

    /// 3 -> 4: stage 2c, the law, debts and slavery. The bank was safe, the moneylender's savings are not: the deposit
    /// becomes gold on hand, for the player to decide. The suspicion no longer goes below 0. The slaves of old saves
    /// keep their papers (they have no origin in the save, so they load as bought at the market).
    void to_law_and_debts(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        const long long bank = root.Int64Attribute("Bank", 0);
        if (bank > 0) {
            if (auto* gold = root.FirstChildElement("Gold")) {
                gold->SetAttribute("value", gold->DoubleAttribute("value", 0) + (double)bank);
                root.SetAttribute("Bank", 0);
                notes.push_back("The bank is gone: a moneylender took its place. He pays 1.5% a week on savings, but "
                                "now and then a debtor does not pay him back. Your " + std::to_string(bank) +
                                " gold from the bank are in your purse now.");
            }
        }
        if (auto* player = root.FirstChildElement("Player")) {
            if (player->IntAttribute("Suspicion", 0) < 0) player->SetAttribute("Suspicion", 0);
        }
    }

    // ---- 4 -> 5 ------------------------------------------------------------------------------------------------------

    /// 4 -> 5: stage R2, the class of a brothel and the standard of the rooms. Every brothel starts as a harbour dive
    /// (the player's decision: no class for free). The rooms of each building are refitted for free to the standard
    /// its girls already live in, so that nobody's accommodation goes down.
    void to_brothel_class(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        auto* buildings = root.FirstChildElement("Buildings");
        if (!buildings) return;
        bool any_brothel = false;
        std::vector<std::string> refitted;
        for (auto* building = buildings->FirstChildElement(); building; building = building->NextSiblingElement()) {
            if (std::string(building->Name()) == "Brothel") any_brothel = true;
            int best = 0;
            if (auto* girls = building->FirstChildElement("Girls")) {
                for (auto* girl = girls->FirstChildElement("Girl"); girl; girl = girl->NextSiblingElement("Girl")) {
                    best = std::max(best, girl->IntAttribute("AccLevel", 0));
                }
            }
            const auto standard = establishment::rooms_for(best);
            if (standard != establishment::ERooms::PLAIN) {
                building->SetAttribute("RoomsStandard", static_cast<int>(standard));
                const char* name = building->Attribute("Name");
                refitted.push_back(name ? name : building->Name());
            }
        }
        if (any_brothel) {
            notes.push_back("Brothels now have a class: yours are dives. A townhouse and a noble salon bring "
                            "richer customers who can pay for your best girls; buy their licence in the building "
                            "setup.");
        }
        if (!refitted.empty()) {
            notes.push_back("The rooms of a building now set the best accommodation of its girls. " + list_of(refitted) +
                            (refitted.size() == 1 ? " got its" : " got their") +
                            " rooms refitted for free, so that nobody has to move to a worse one.");
        }
    }

    // ---- 5 -> 6 ------------------------------------------------------------------------------------------------------

    /// 5 -> 6: stage 3a, rivals with brothels on the map. Each building gets the lot it showed on the map (the brothels
    /// first, in order, then the others), so that nothing moves. The old rivals were numbers without buildings; they
    /// are dropped (the player's decision) and the game puts new ones on the free lots of the brothel street when it
    /// loads (`cRivalManager::after_load`).
    void to_rivals_on_the_map(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        // the lots as stage 3a gave them: seven brothel lots, the workshop and the school on the last two of them
        // (step 11 -> 12 moves them to the town of stage 6b)
        auto stage_3a_lot = [](BuildingType type, const std::set<std::string>& taken) -> std::string {
            auto first_free = [&](const std::vector<std::string>& lots) -> std::string {
                for (const auto& lot : lots) {
                    if (taken.count(lot) == 0) return lot;
                }
                return {};
            };
            switch (type) {
                case BuildingType::BROTHEL:  return first_free(town_lots::stage_3a_brothel_lots());
                case BuildingType::WORKSHOP: return first_free({"brothel_6"});
                case BuildingType::SCHOOL:   return first_free({"brothel_7"});
                default:                     return town_lots::default_lot(type, taken);
            }
        };
        std::set<std::string> taken;
        if (auto* buildings = root.FirstChildElement("Buildings")) {
            // brothels first: before stage 3a, the n-th brothel stood on the n-th lot of the brothel street, and the
            // workshop and the school only on a lot that no brothel took
            for (int pass = 0; pass < 2; ++pass) {
                for (auto* building = buildings->FirstChildElement(); building;
                     building = building->NextSiblingElement()) {
                    BuildingType type;
                    if (!town_lots::type_of_element(building->Name(), type)) continue;
                    if ((type == BuildingType::BROTHEL) != (pass == 0)) continue;
                    if (const char* lot = building->Attribute("Lot")) {
                        taken.insert(lot);
                        continue;
                    }
                    const std::string lot = stage_3a_lot(type, taken);
                    if (lot.empty()) continue;
                    building->SetAttribute("Lot", lot.c_str());
                    taken.insert(lot);
                }
            }
        }

        auto* manager = root.FirstChildElement("Rival_Manager");
        if (!manager) manager = new_child(root, "Rival_Manager");
        bool had_rivals = false;
        if (auto* rivals = manager->FirstChildElement("Rivals")) {
            while (auto* rival = rivals->FirstChildElement("Rival")) {
                had_rivals = true;
                rivals->DeleteChild(rival);
            }
        }
        manager->SetAttribute("NewRivals", true);

        int free_lots = 0;
        for (const auto& lot : town_lots::rival_lots()) {
            if (taken.count(lot) == 0) ++free_lots;
        }
        std::string note = had_rivals ? "Your old rivals have left the city. " : "";
        if (free_lots > 0) {
            note += "Rivals now run brothels on the brothel street: " + std::to_string(free_lots) +
                    (free_lots == 1 ? " of them has" : " of them have") + " moved in. Click their brothels on the "
                    "town map. You can take a rival's brothel by force once its gangs are gone, or buy it when the "
                    "rival is in trouble.";
        } else {
            note += "You own every brothel on the brothel street, so no rival has a place in the city.";
        }
        notes.push_back(note);
    }

    // ---- 6 -> 7 ------------------------------------------------------------------------------------------------------

    /// 6 -> 7: stage 3b, the factions. Everyone starts neutral, the church at half the player's disposition (as in a
    /// new game). The old bribe stays with the officials of the city hall, so the taxes do not change; the raids now
    /// depend on a bribe to the captain of the guard, which starts at 0, and a player who bribed is told so.
    void to_factions(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        if (root.FirstChildElement("Factions")) return;
        int disposition = 0;
        if (auto* player = root.FirstChildElement("Player")) disposition = player->IntAttribute("Disposition", 0);
        auto* factions = new_child(root, "Factions");
        factions->SetAttribute("GuardBribe", 0);
        for (auto which : factions::ALL) {
            auto* faction = new_child(*factions, "Faction");
            faction->SetAttribute("Name", factions::short_name(which));
            // in tenths of a point, as the game keeps them
            const int value = which == factions::EFaction::CHURCH ? std::max(-100, std::min(100, disposition / 2)) : 0;
            faction->SetAttribute("Tenths", value * 10);
            faction->SetAttribute("WeekStart", value * 10);
        }
        // only a player who bribed needs to know: his raids would otherwise rise without a word
        const int bribe = root.IntAttribute("BribeRate", 0);
        if (bribe <= 0) return;
        std::string note = "The town now has factions: the guard, the city hall, the nobility and the church; see "
                           "them in your office. Your bribe of " + std::to_string(bribe) + " gold a week goes to the "
                           "officials of the city hall as before, so your taxes stay the same. The raids now depend "
                           "on a bribe of its own to the captain of the guard: set it at the prison on the town map.";
        notes.push_back(note);
    }

    // ---- 7 -> 8 ------------------------------------------------------------------------------------------------------

    /// 7 -> 8: stage 3c, the districts. The businesses of the player and of each rival are split over the four
    /// districts by their sizes, so that nobody gains or loses any; the gangs extort in the Market, where a business
    /// pays and is noticed as before. A player with businesses is told.
    void to_districts(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        // the town of stage 3c, which had four districts; step 11 -> 12 cuts the Harbour out of it
        const districts::Counts sizes = STAGE_3C_SIZES;
        std::vector<districts::Counts> rivals;
        std::vector<tinyxml2::XMLElement*> rival_elements;
        if (auto* manager = root.FirstChildElement("Rival_Manager")) {
            if (auto* list = manager->FirstChildElement("Rivals")) {
                for (auto* rival = list->FirstChildElement("Rival"); rival; rival = rival->NextSiblingElement("Rival")) {
                    rivals.push_back(districts::split(rival->IntAttribute("BusinessesExtort", 0), sizes));
                    rival_elements.push_back(rival);
                }
            }
        }
        auto* gangs = root.FirstChildElement("Gang_Manager");
        districts::Counts player = districts::split(gangs ? gangs->IntAttribute("BusinessesExtort", 0) : 0, sizes);

        // rounding district by district can put one too many into a district: the rivals' move first
        std::vector<districts::Counts*> pools;
        for (auto& counts : rivals) pools.push_back(&counts);
        pools.push_back(&player);
        districts::settle(pools, sizes);

        for (std::size_t i = 0; i < rival_elements.size(); ++i) {
            rival_elements[i]->DeleteAttribute("BusinessesExtort");
            districts::save_counts(*rival_elements[i], "Businesses-", rivals[i]);
        }
        if (!gangs) return;
        gangs->DeleteAttribute("BusinessesExtort");
        districts::save_counts(*gangs, "Businesses-", player);
        gangs->SetAttribute("ExtortIn", districts::key(districts::DEFAULT_TARGET));

        const int total = districts::total(player);
        if (total <= 0) return;
        std::string note = "The town now has four districts: Rose Street, the Market, Upper Town and Lower Town. Your " +
                           std::to_string(total) + " businesses were spread over them";
        std::string list;
        for (auto district : districts::ALL) {
            if (districts::at(player, district) <= 0) continue;
            list += (list.empty() ? "" : ", ") + std::to_string(districts::at(player, district)) + " " +
                    districts::in(district);
        }
        note += " (" + list + "). Your gangs extort in the Market; click a district's name on the town map to send "
                "them elsewhere.";
        notes.push_back(note);
    }

    // ---- 8 -> 9 ------------------------------------------------------------------------------------------------------

    /// 8 -> 9: stage 3c, diplomacy. Every rival gets a character at random and an attitude: 0, or -20 for the rival at
    /// war with the player (as if the war had just been declared). The player is told when there are rivals.
    void to_diplomacy(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        auto* manager = root.FirstChildElement("Rival_Manager");
        auto* list = manager ? manager->FirstChildElement("Rivals") : nullptr;
        if (!list) return;
        std::string characters;
        for (auto* rival = list->FirstChildElement("Rival"); rival; rival = rival->NextSiblingElement("Rival")) {
            const auto character = diplomacy::random_character();
            rival->SetAttribute("Character", diplomacy::key(character));
            const char* relation = rival->Attribute("Relation");
            const bool war = relation && std::string(relation) == "war";
            diplomacy::cAttitude attitude;
            if (war) attitude.change(diplomacy::WAR, "war");
            attitude.save(*rival);
            if (war) rival->SetAttribute("WarStartGangs", rival->IntAttribute("NumGangs", 0));
            const char* name = rival->Attribute("Name");
            characters += std::string(characters.empty() ? "" : ", ") + (name ? name : "a rival") + " " +
                          diplomacy::key(character);
        }
        if (characters.empty()) return;
        notes.push_back("Your rivals now have characters (" + characters + ") and remember what you do to them, "
                        "most of all in their home districts. A war ends only with a truce: see a rival's card on "
                        "the town map.");
    }

    // ---- 9 -> 10 -----------------------------------------------------------------------------------------------------

    /// the jobs of the film studio, by their old name, and the job of the theatre they became ("Free Time": none)
    const std::map<std::string, std::string>& studio_jobs() {
        static const std::map<std::string, std::string> map = [] {
            std::map<std::string, std::string> result = {
                    {"Executive", "Executive"}, {"Director", "Director"}, {"Promoter", "Herald"},
                    {"Camera Mage", "Lighting"}, {"Crystal Purifier", "Lighting"}, {"Stagehand", "Stagehand"},
                    {"Market Research", "Free Time"}, {"Fluffer", "Free Time"},
            };
            for (const char* film : {"Action", "The Naked Chef", "Comedy", "Horror", "Music", "Teaser Video",
                                     "Film Masturbation", "Film JOI", "Film Strip tease", "Film Foot Job",
                                     "Film Hand Job", "Film Titty Fuck", "Film Anal", "Film Lesbian", "Film Oral Sex",
                                     "Film Sex", "Film Group", "Film Bestiality", "Film Bondage", "Cumslut/Bukkake",
                                     "Face-fuck", "Public Torture", "Film a random scene"}) {
                result[film] = "Free Time";
            }
            return result;
        }();
        return map;
    }

    void rename_studio_jobs(tinyxml2::XMLElement& element) {
        if (std::string(element.Name()) == "Girl") {
            for (const char* attribute : JOB_ATTRIBUTES) {
                if (std::string(attribute) == "TreatmentKind") continue;
                const char* value = element.Attribute(attribute);
                if (!value) continue;
                auto found = studio_jobs().find(value);
                if (found != studio_jobs().end()) element.SetAttribute(attribute, found->second.c_str());
            }
        }
        for (auto* child = element.FirstChildElement(); child; child = child->NextSiblingElement()) {
            rename_studio_jobs(*child);
        }
    }

    /// 9 -> 10: stage 4, the theatre. The film studio becomes a theatre with a hall of 30 seats and no play yet; the
    /// films, their audiences and the settings of the films are gone. The crew keeps its work under the new names
    /// (the promoter cries the plays as the herald, the camera mages and crystal purifiers light the stage); the jobs
    /// of the theatre are full time, and there is one director and at most one herald. The actresses of the films and
    /// the girls on jobs that are gone get free time.
    void to_theatre(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        if (auto* movies = root.FirstChildElement("Movies")) root.DeleteChild(movies);
        if (auto* settings = root.FirstChildElement("Settings")) {
            for (auto* entry = settings->FirstChildElement(); entry;) {
                auto* following = entry->NextSiblingElement();
                const char* name = entry->Attribute("Name");
                const std::string key = name ? name : "";
                if (key.rfind("movies.", 0) == 0 || key == "user.movies.auto") settings->DeleteChild(entry);
                entry = following;
            }
        }

        auto* buildings = root.FirstChildElement("Buildings");
        for (auto* studio = buildings ? buildings->FirstChildElement("MovieStudio") : nullptr; studio;
             studio = buildings->FirstChildElement("MovieStudio")) {
            studio->SetName("Theatre");
            std::vector<std::string> kept, freed;
            std::set<std::string> singles;
            auto& girls = girls_of(*studio);
            for (auto* girl = girls.FirstChildElement("Girl"); girl; girl = girl->NextSiblingElement("Girl")) {
                // the studio had its girls work at night and rest by day
                std::string old_job = job_of(*girl, "NightJob");
                if (old_job == "Free Time" || old_job == "255") old_job = job_of(*girl, "DayJob");
                auto found = studio_jobs().find(old_job);
                const std::string job = found != studio_jobs().end() ? found->second : old_job;
                const bool theatre_job = job == "Executive" || job == "Director" || job == "Herald" ||
                                         job == "Lighting" || job == "Stagehand";
                const bool single = job == "Director" || job == "Herald";
                if (theatre_job && !(single && singles.count(job) > 0)) {
                    if (single) singles.insert(job);
                    girl->SetAttribute("DayJob", job.c_str());
                    girl->SetAttribute("NightJob", job.c_str());
                    kept.push_back(name_of(*girl) + " (" + job + ")");
                } else {
                    const bool worked = old_job != "Free Time" && old_job != "255";
                    girl->SetAttribute("DayJob", "Free Time");
                    girl->SetAttribute("NightJob", "Free Time");
                    if (worked) freed.push_back(name_of(*girl));
                }
            }
            std::string note = "The film studio became a theatre: a hall of 30 seats for plays, from farces to shows "
                               "that end in bed. The films are gone. Choose the first play in the Repertoire of the "
                               "theatre and make your girls its actresses.";
            if (!kept.empty()) note += " " + list_of(kept) + " kept " + (kept.size() == 1 ? "her" : "their") + " work.";
            if (!freed.empty()) {
                note += " " + list_of(freed) + (freed.size() == 1 ? " has" : " have") + " free time until you give " +
                        (freed.size() == 1 ? "her" : "them") + " a job in the theatre.";
            }
            notes.push_back(note);
        }
        // the jobs she had before and goes back to after a rest, everywhere
        rename_studio_jobs(root);
    }

    /// 10 -> 11: stage 5b, the rivals' girls are real girls. A rival had only a number of girls: it keeps the number
    /// (`GirlsToCreate`) and an empty list, and after loading the game makes as many random girls for it, as good as
    /// the class of its house asks for (`cRivalManager::after_load`).
    void to_real_rival_girls(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        auto* manager = root.FirstChildElement("Rival_Manager");
        auto* rivals = manager ? manager->FirstChildElement("Rivals") : nullptr;
        int total = 0;
        for (auto* rival = rivals ? rivals->FirstChildElement("Rival") : nullptr; rival;
             rival = rival->NextSiblingElement("Rival")) {
            const int girls = std::max(0, rival->IntAttribute("NumGirls", 0));
            rival->SetAttribute("GirlsToCreate", girls);
            if (!rival->FirstChildElement("Girls")) new_child(*rival, "Girls");
            total += girls;
        }
        if (total > 0) {
            notes.push_back("The girls of your rivals are real girls now: each house has as many as it had, and they "
                            "buy more at the slave market. Click a rival's house on the town map to see its girls.");
        }
    }

    // ---- 11 -> 12 ----------------------------------------------------------------------------------------------------

    /// The lot each class of brothel belongs on, the best first.
    const char* const RIVAL_LOTS_BY_RANK[] = {"brothel_5", "brothel_4", "brothel_3", "brothel_2"};

    /// 11 -> 12: stage 6b, the town of five districts.
    ///  - The Harbour is cut out of the Market (80 -> 70) and Lower Town (80 -> 50): every holder hands it an eighth of
    ///    his Market and three eighths of his Lower Town, so that nobody loses a business.
    ///  - The brothels on the rival lots (the rivals' and those the player took over) swap lots so that the class fits
    ///    the district: the salon to brothel_5 (Upper Town), the townhouse to brothel_4 (the Market), the dives to
    ///    brothel_3 (the Harbour) and brothel_2 (Lower Town). Where the classes do not fit (two salons, say), the
    ///    higher class gets the better lot, then the one with more rooms. A brothel keeps its rooms.
    ///  - The workshop and the school move to lots of their own. The two brothel lots they stood on are gone from the
    ///    map (Martin's decision: the town sells no brothels); a brothel of the player still on one of them (a game
    ///    from before stage 2a) moves to a free rival lot, else it stays off the map.
    ///  - The fear stays in the districts that existed; the Harbour starts at none.
    void to_five_districts(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        using districts::EDistrict;
        // the businesses: an eighth of the Market and three eighths of Lower Town, rounded, to the Harbour
        std::vector<tinyxml2::XMLElement*> holders;
        auto* gangs = root.FirstChildElement("Gang_Manager");
        auto* manager = root.FirstChildElement("Rival_Manager");
        auto* rival_list = manager ? manager->FirstChildElement("Rivals") : nullptr;
        for (auto* rival = rival_list ? rival_list->FirstChildElement("Rival") : nullptr; rival;
             rival = rival->NextSiblingElement("Rival")) {
            holders.push_back(rival);
        }
        if (gangs) holders.push_back(gangs);
        std::vector<districts::Counts> counts(holders.size());
        std::vector<districts::Counts*> pools;
        int player_moved = 0;
        for (std::size_t i = 0; i < holders.size(); ++i) {
            auto& c = counts[i];
            districts::load_counts(*holders[i], "Businesses-", c);
            const int market = districts::at(c, EDistrict::MARKET);
            const int lower = districts::at(c, EDistrict::LOWER_TOWN);
            const int from_market = (market * 10 + 40) / 80;
            const int from_lower = (lower * 30 + 40) / 80;
            districts::at(c, EDistrict::MARKET) -= from_market;
            districts::at(c, EDistrict::LOWER_TOWN) -= from_lower;
            districts::at(c, EDistrict::HARBOUR) += from_market + from_lower;
            pools.push_back(&c);
        }
        // rounding up can put one too many into a district: the rivals' move first, as in step 7 -> 8
        districts::settle(pools);
        for (std::size_t i = 0; i < holders.size(); ++i) {
            if (holders[i] == gangs) player_moved = districts::at(counts[i], EDistrict::HARBOUR);
            districts::save_counts(*holders[i], "Businesses-", counts[i]);
        }

        // the brothels on the rival lots: the rivals' and the player's
        struct sHolder {
            tinyxml2::XMLElement* el;
            bool rival;
            int rank;           // the class, 0 a dive to 2 a salon
            int rooms;
            std::string lot;
        };
        std::vector<sHolder> brothels;
        const auto& rival_lots = town_lots::rival_lots();
        auto on_rival_lot = [&](const char* lot) {
            return lot && std::find(rival_lots.begin(), rival_lots.end(), lot) != rival_lots.end();
        };
        for (auto* rival = rival_list ? rival_list->FirstChildElement("Rival") : nullptr; rival;
             rival = rival->NextSiblingElement("Rival")) {
            const char* lot = rival->Attribute("Lot");
            if (!on_rival_lot(lot)) continue;
            // the rooms went with the lot when the rival came; it keeps them now
            const int rooms = rival->IntAttribute("Rooms", town_lots::brothel_lot(lot).Rooms);
            rival->SetAttribute("Rooms", rooms);
            brothels.push_back({rival, true, rival->IntAttribute("Class", 0), rooms, lot});
        }
        auto* buildings = root.FirstChildElement("Buildings");
        std::vector<tinyxml2::XMLElement*> stranded;    // the player's brothels on the two lots that are gone
        std::vector<std::string> moved_buildings;
        for (auto* building = buildings ? buildings->FirstChildElement() : nullptr; building;
             building = building->NextSiblingElement()) {
            BuildingType type;
            if (!town_lots::type_of_element(building->Name(), type)) continue;
            const char* lot = building->Attribute("Lot");
            const std::string name = building->Attribute("Name") ? building->Attribute("Name") : building->Name();
            if (type == BuildingType::WORKSHOP || type == BuildingType::SCHOOL) {
                const char* own = type == BuildingType::WORKSHOP ? "workshop" : "school";
                if (!lot || std::string(lot) != own) {
                    building->SetAttribute("Lot", own);
                    moved_buildings.push_back(name);
                }
                continue;
            }
            if (type != BuildingType::BROTHEL || !lot) continue;
            if (on_rival_lot(lot)) {
                brothels.push_back({building, false, building->IntAttribute("Class", 0),
                                    building->IntAttribute("NumRooms", 0), lot});
            } else if (std::string(lot) == "brothel_6" || std::string(lot) == "brothel_7") {
                stranded.push_back(building);
            }
        }
        // the higher class first, then more rooms, then the rivals before the player (they had the lot first)
        std::stable_sort(brothels.begin(), brothels.end(), [](const sHolder& a, const sHolder& b) {
            if (a.rank != b.rank) return a.rank > b.rank;
            return a.rooms > b.rooms;
        });
        std::set<std::string> given;
        auto best_free = [&](int rank, const std::string& own = {}) -> std::string {
            // its own lot if that fits its class (two dives do not swap), else a lot of its class, else the best left
            if (!own.empty() && given.count(own) == 0 && static_cast<int>(town_lots::class_of_lot(own)) == rank) {
                return own;
            }
            for (const char* lot : RIVAL_LOTS_BY_RANK) {
                if (given.count(lot) == 0 && static_cast<int>(town_lots::class_of_lot(lot)) == rank) return lot;
            }
            for (const char* lot : RIVAL_LOTS_BY_RANK) {
                if (given.count(lot) == 0) return lot;
            }
            return {};
        };
        int rivals_moved = 0;
        for (auto& b : brothels) {
            const std::string lot = best_free(b.rank, b.lot);
            given.insert(lot);
            if (lot != b.lot) {
                b.el->SetAttribute("Lot", lot.c_str());
                if (b.rival) ++rivals_moved;
                else moved_buildings.push_back(b.el->Attribute("Name") ? b.el->Attribute("Name") : "Your brothel");
            }
        }
        // a brothel of the player on a lot that is gone takes a free rival lot, if one is left
        int off_map = 0;
        for (auto* building : stranded) {
            const std::string lot = best_free(building->IntAttribute("Class", 0));
            if (lot.empty()) {
                ++off_map;
                continue;
            }
            given.insert(lot);
            building->SetAttribute("Lot", lot.c_str());
            moved_buildings.push_back(building->Attribute("Name") ? building->Attribute("Name") : "Your brothel");
        }

        // nothing the player would notice (a new game saved before its first week, say): no note
        if (player_moved <= 0 && rivals_moved <= 0 && moved_buildings.empty() && off_map <= 0) return;
        std::string note = "The town now has five districts: the Harbour, by the river, was cut out of the Market and "
                           "Lower Town.";
        if (player_moved > 0) {
            note += " " + std::to_string(player_moved) + " of your businesses there now count in the Harbour.";
        }
        if (rivals_moved > 0) note += " Every rival now keeps its brothel in the district that fits its class.";
        if (!moved_buildings.empty()) {
            note += " " + list_of(moved_buildings) +
                    (moved_buildings.size() == 1 ? " stands on a new lot." : " stand on new lots.");
        }
        if (off_map > 0) {
            note += " The old brothel lots of Rose Street are gone: " + std::to_string(off_map) +
                    (off_map == 1 ? " brothel of yours stands" : " brothels of yours stand") +
                    " off the map; reach them from the other screens.";
        }
        notes.push_back(note);
    }

    // ---- 12 -> 13 ----------------------------------------------------------------------------------------------------

    /// 12 -> 13: the living prison. Nothing was known about the prisoners. A slave in prison could only be the
    /// player's; a free woman may have been anyone's and becomes a thief from the town. Both have four weeks left.
    void to_living_prison(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        auto* girls = root.FirstChildElement("PrisonGirls");
        if (!girls || !girls->FirstChildElement("Girl")) return;
        // the bit of STATUS_SLAVE in the attribute "States"
        constexpr unsigned SLAVE_BIT = 1u << STATUS_SLAVE;
        auto* prison = new_child(root, "Prison");
        std::vector<std::string> slaves;
        for (auto* girl = girls->FirstChildElement("Girl"); girl; girl = girl->NextSiblingElement("Girl")) {
            const bool slave = (girl->UnsignedAttribute("States", 0) & SLAVE_BIT) != 0;
            if (slave) slaves.push_back(name_of(*girl));
            const char* id = girl->Attribute("ID");
            if (!id) continue;      // the game makes the same record for her when it needs one
            auto* record = new_child(*prison, "Prisoner");
            record->SetAttribute("ID", id);
            record->SetAttribute("Offence", slave ? "court" : "theft");
            record->SetAttribute("Origin", slave ? "player" : "town");
            record->SetAttribute("Weeks", 4);
        }
        notes.push_back("The town prison has changed: everyone there sits for a time and then goes back to where she "
                        "belongs, and you can make offers to free women and buy slaves nobody owns." +
                        (slaves.empty() ? std::string() : " " + list_of(slaves) + (slaves.size() == 1 ? " comes" : " come") +
                         " back to you in four weeks, or sooner if you pay."));
    }

    // ---- 13 -> 14 ----------------------------------------------------------------------------------------------------

    /// the courses of the school by their old name
    const std::map<std::string, std::string>& renamed_courses() {
        static const std::map<std::string, std::string> map = {
                {"Etiquette", "Service Course"},
                {"Rhetoric", "Medicine Course"},
                {"Dance", "Stage Course"},
                {"Fitness", "Crafts Course"},
        };
        return map;
    }

    /// The jobs a girl may have now, in the shifts or remembered for after a rest, a treatment or a tiring week.
    const char* const LATER_JOB_ATTRIBUTES[] = {"TiringDayJob", "TiringNightJob", "StayDayJob", "StayNightJob"};

    /// Renames the jobs of every girl in the save, wherever she is.
    void rename_farm_and_school_jobs(tinyxml2::XMLElement& element) {
        if (std::string(element.Name()) == "Girl") {
            auto rename = [&](const char* attribute) {
                const char* value = element.Attribute(attribute);
                if (!value) return;
                const std::string old_name = value;
                const auto course = renamed_courses().find(old_name);
                const std::string name = course != renamed_courses().end() ? course->second : farm_job_successor(old_name);
                if (name != old_name) element.SetAttribute(attribute, name.c_str());
            };
            for (const char* attribute : JOB_ATTRIBUTES) {
                if (std::string(attribute) != "TreatmentKind") rename(attribute);
            }
            for (const char* attribute : LATER_JOB_ATTRIBUTES) rename(attribute);
        }
        for (auto* child = element.FirstChildElement(); child; child = child->NextSiblingElement()) {
            rename_farm_and_school_jobs(*child);
        }
    }

    /// 13 -> 14: the rebuild of the farm, the school and the player's house.
    ///  - The jobs of the farm that are gone go on under the job that took over their work (`farm_job_successor`).
    ///  - The four courses of the school keep their students and teach a trade now.
    ///  - The first recruiter of the house stands at the city gate now and keeps her room; the others get free time.
    void to_rebuilt_jobs(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        auto now = [](const tinyxml2::XMLElement& girl) {
            return std::vector<std::string>{job_of(girl, "DayJob"), job_of(girl, "NightJob"),
                                            job_of(girl, "AutoRestDayJob"), job_of(girl, "AutoRestNightJob")};
        };
        std::vector<std::string> farm, students, idle;
        std::string recruiter;
        auto* buildings = root.FirstChildElement("Buildings");
        for (auto* building = buildings ? buildings->FirstChildElement() : nullptr; building;
             building = building->NextSiblingElement()) {
            auto& girls = girls_of(*building);
            for (auto* girl = girls.FirstChildElement("Girl"); girl; girl = girl->NextSiblingElement("Girl")) {
                const auto jobs = now(*girl);
                auto any = [&](const std::function<bool(const std::string&)>& which) {
                    return std::any_of(jobs.begin(), jobs.end(), which);
                };
                if (any([](const std::string& job) { return farm_job_successor(job) != job; })) farm.push_back(name_of(*girl));
                if (any([](const std::string& job) { return renamed_courses().count(job) > 0; })) students.push_back(name_of(*girl));
                auto recruits = [](const std::string& job) { return job == "Recruiter"; };
                if (!any(recruits)) continue;
                if (recruiter.empty()) {
                    recruiter = name_of(*girl);
                    continue;
                }
                idle.push_back(name_of(*girl));
                reset_jobs(*girl, recruits);
            }
        }
        rename_farm_and_school_jobs(root);

        if (!farm.empty()) {
            notes.push_back("The farm has seven jobs now instead of seventeen. The farmer also bakes, the shepherd milks, "
                            "butchers and looks after the animals, the gardener finds the herbs and the brewer makes the "
                            "potions. " + list_of(farm) + (farm.size() == 1 ? " has a new job there." : " have new jobs there."));
        }
        if (!students.empty()) {
            notes.push_back("The courses of the school teach a trade now, and two attributes with it: service, medicine, the "
                            "stage and the crafts. Look at the courses of " + list_of(students) + ".");
        }
        if (!recruiter.empty()) {
            notes.push_back("The recruiter stands at the city gate now, one for all your buildings: " + recruiter +
                            " goes there. You choose her at the city gate on the town map." +
                            (idle.empty() ? std::string() : " " + list_of(idle) + (idle.size() == 1 ? " has" : " have") +
                             " free time now."));
        }
    }

    // ---- 14 -> 15 ----------------------------------------------------------------------------------------------------

    /// Changes every job a girl has now or gets back later.
    void change_jobs(tinyxml2::XMLElement& girl, const std::string& from, const char* to) {
        auto change = [&](const char* attribute) {
            const char* value = girl.Attribute(attribute);
            if (value && from == value) girl.SetAttribute(attribute, to);
        };
        for (const char* attribute : JOB_ATTRIBUTES) {
            if (std::string(attribute) != "TreatmentKind") change(attribute);
        }
        for (const char* attribute : LATER_JOB_ATTRIBUTES) change(attribute);
    }

    bool now_works_as(const tinyxml2::XMLElement& girl, const std::string& job) {
        for (const char* attribute : {"DayJob", "NightJob", "AutoRestDayJob", "AutoRestNightJob", "StayDayJob", "StayNightJob"}) {
            if (job_of(girl, attribute) == job) return true;
        }
        return false;
    }

    bool has_trait(const tinyxml2::XMLElement& girl, const std::string& trait) {
        const auto* traits = girl.FirstChildElement("Traits");
        for (auto* it = traits ? traits->FirstChildElement("Trait") : nullptr; it; it = it->NextSiblingElement("Trait")) {
            const char* name = it->Attribute("Name");
            if (name && trait == name) return true;
        }
        return false;
    }

    /// How much she knows of what the onboarding teaches.
    int basics_of(const tinyxml2::XMLElement& girl) {
        static const std::set<std::string> basics = {"NormalSex", "Anal", "BDSM", "Beastiality", "Footjob", "Handjob",
                                                     "Lesbian", "TittySex", "OralSex", "Group", "Performance", "Strip"};
        const auto* stats = girl.FirstChildElement("Stats");
        int sum = 0;
        for (auto* it = stats ? stats->FirstChildElement("Skill") : nullptr; it; it = it->NextSiblingElement("Skill")) {
            const char* name = it->Attribute("Name");
            if (name && basics.count(name)) sum += it->IntAttribute("Value", 0);
        }
        return sum;
    }

    /// 14 -> 15: the household.
    ///  - Personal Training becomes the onboarding, the House Pet gets free time, wherever the job is remembered.
    ///  - The best Mistress of the house stays, the others get free time.
    ///  - The player's daughter does not warm his bed.
    ///  - Who was recruited or born to a girl of the player's moves from the dungeon into the house, while there is room.
    void to_household(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        std::vector<std::string> trainees, idle, moved;
        std::function<void(tinyxml2::XMLElement&)> visit = [&](tinyxml2::XMLElement& element) {
            if (std::string(element.Name()) == "Girl") {
                if (now_works_as(element, "Personal Training")) trainees.push_back(name_of(element));
                if (now_works_as(element, "House Pet")) idle.push_back(name_of(element));
                change_jobs(element, "Personal Training", "Practice Skills");
                change_jobs(element, "House Pet", "Free Time");
                if (now_works_as(element, "Bed Warmer") && has_trait(element, "Your Daughter")) {
                    idle.push_back(name_of(element));
                    change_jobs(element, "Bed Warmer", "Free Time");
                }
            }
            for (auto* child = element.FirstChildElement(); child; child = child->NextSiblingElement()) visit(*child);
        };
        visit(root);

        int count = 0;
        auto* buildings = root.FirstChildElement("Buildings");
        if (auto* house = buildings ? buildings->FirstChildElement("House") : nullptr) {
            auto& girls = girls_of(*house);
            tinyxml2::XMLElement* mistress = nullptr;
            for (auto* girl = girls.FirstChildElement("Girl"); girl; girl = girl->NextSiblingElement("Girl")) {
                ++count;
                if (!now_works_as(*girl, "Mistress")) continue;
                tinyxml2::XMLElement* leaves = girl;
                if (!mistress || basics_of(*girl) > basics_of(*mistress)) std::swap(leaves, mistress);
                if (!leaves) continue;
                idle.push_back(name_of(*leaves));
                change_jobs(*leaves, "Mistress", "Free Time");
            }

            int rooms = house->IntAttribute("NumRooms", 0) - count;
            auto* dungeon = root.FirstChildElement("Dungeon");
            auto* prisoners = dungeon ? dungeon->FirstChildElement("Dungeon_Girls") : nullptr;
            for (auto* prisoner = prisoners ? prisoners->FirstChildElement("Girl") : nullptr; prisoner && rooms > 0;) {
                auto* next = prisoner->NextSiblingElement("Girl");
                auto* data = prisoner->FirstChildElement("Dungeon_Data");
                const int reason = data ? data->IntAttribute("Reason", -1) : -1;
                if (reason == DUNGEON_RECRUITED || reason == DUNGEON_KID) {
                    moved.push_back(name_of(*prisoner));
                    prisoner->DeleteChild(data);
                    const char* job = has_trait(*prisoner, "Your Daughter") ? "Free Time" : "Practice Skills";
                    prisoner->SetAttribute("DayJob", job);
                    prisoner->SetAttribute("NightJob", job);
                    girls.InsertEndChild(prisoner);
                    --rooms;
                }
                prisoner = next;
            }
        }

        // without a girl in the house, there is nothing to explain yet
        if (count == 0 && trainees.empty() && idle.empty() && moved.empty()) return;
        std::string note = "Your house is a household now, with room for three of five positions: the Head Girl saves you "
                           "taxes, the Mistress teaches the new girls, the best hostess leads your feasts, and a Scribe "
                           "leaves you more time. You give lessons yourself when you talk to a girl.";
        if (!trainees.empty()) {
            note += " The personal training is over: " + list_of(trainees) + (trainees.size() == 1 ? " is" : " are") +
                    " in the onboarding now.";
        }
        if (!idle.empty()) note += " " + list_of(idle) + (idle.size() == 1 ? " has" : " have") + " free time now.";
        if (!moved.empty()) {
            note += " " + list_of(moved) + (moved.size() == 1 ? " has" : " have") + " moved from your dungeon into your house.";
        }
        notes.push_back(note);
    }

    int stat_of(const tinyxml2::XMLElement& girl, const std::string& stat) {
        const auto* stats = girl.FirstChildElement("Stats");
        for (auto* it = stats ? stats->FirstChildElement("Stat") : nullptr; it; it = it->NextSiblingElement("Stat")) {
            const char* name = it->Attribute("Name");
            if (name && stat == name) return it->IntAttribute("Value", 0);
        }
        return 0;
    }

    /// 15 -> 16: the family. The Bed Warmers get free time; the one of the house who loves the player most is his favourite.
    void to_family(tinyxml2::XMLElement& root, std::vector<std::string>& notes) {
        std::vector<std::string> idle;
        const tinyxml2::XMLElement* favourite = nullptr;
        std::function<void(tinyxml2::XMLElement&, bool)> visit = [&](tinyxml2::XMLElement& element, bool in_house) {
            const std::string kind = element.Name();
            if (kind == "Girl") {
                if (now_works_as(element, "Bed Warmer")) {
                    idle.push_back(name_of(element));
                    if (in_house && element.Attribute("ID") &&
                        (!favourite || stat_of(element, "PCLove") > stat_of(*favourite, "PCLove"))) favourite = &element;
                }
                change_jobs(element, "Bed Warmer", "Free Time");
            }
            if (kind == "House") in_house = true;
            for (auto* child = element.FirstChildElement(); child; child = child->NextSiblingElement()) visit(*child, in_house);
        };
        visit(root, false);
        if (idle.empty()) return;

        std::string note = "Nobody works in your bed any more: " + list_of(idle) + (idle.size() == 1 ? " has" : " have") +
                           " free time now. You can invite a girl for an evening instead, and she may become your favourite, or your wife.";
        if (favourite) {
            auto* family = root.FirstChildElement("Family");
            if (!family) family = &PushNewElement(root, "Family");
            family->SetAttribute("Favourite", favourite->Attribute("ID"));
            family->SetAttribute("RoomBefore", favourite->IntAttribute("AccLevel", 0));
            note += " " + name_of(*favourite) + " is your favourite.";
        }
        notes.push_back(note);
    }

    /// The steps, in order: STEPS[n] turns format n into format n + 1. Add a step whenever CURRENT is raised.
    const std::vector<step_fn>& steps() {
        static const std::vector<step_fn> list = {
                to_velvet_crown_1_0,
                to_casino,
                to_workshop,
                to_law_and_debts,
                to_brothel_class,
                to_rivals_on_the_map,
                to_factions,
                to_districts,
                to_diplomacy,
                to_theatre,
                to_real_rival_girls,
                to_five_districts,
                to_living_prison,
                to_rebuilt_jobs,
                to_household,
                to_family,
        };
        return list;
    }
}

int format_of(const tinyxml2::XMLElement& root) {
    if (std::string(root.Name()) != "Root") return -1;
    int format = -1;
    if (root.QueryIntAttribute("SaveFormat", &format) == tinyxml2::XML_SUCCESS) {
        return format >= 0 ? format : -1;
    }
    // older saves have no format number, only the version of the game that wrote them
    if (root.IntAttribute("MajorVersion", -1) == LEGACY_MAJOR_VERSION) return 0;
    return -1;
}

sReport upgrade(tinyxml2::XMLElement& root) {
    static_assert(CURRENT >= 0, "the save format cannot be negative");
    if (steps().size() != static_cast<std::size_t>(CURRENT)) {
        throw std::logic_error("save_format: every format below CURRENT needs a step in SaveFormat.cpp");
    }

    sReport report;
    report.From = format_of(root);
    if (report.From < 0) {
        throw std::runtime_error("This is not a save of Velvet Crown or WhoreMaster 7.2.2, so it cannot be loaded.");
    }
    if (report.From > CURRENT) {
        throw std::runtime_error("This save was made by a newer version of Velvet Crown. Update the game to load it.");
    }

    for (int format = report.From; format < CURRENT; ++format) {
        g_LogFile.info("save", "Converting the save from format ", format, " to ", format + 1);
        steps()[format](root, report.Notes);
        root.SetAttribute("SaveFormat", format + 1);
    }
    return report;
}

void stamp(tinyxml2::XMLElement& root) {
    root.SetAttribute("SaveFormat", CURRENT);
    root.SetAttribute("MajorVersion", g_MajorVersion);
    root.SetAttribute("MinorVersion", g_MinorVersion);
    root.SetAttribute("PatchVersion", g_PatchVersion);
    root.SetAttribute("ApproxRevision", VERSION_STRING);
}
}
