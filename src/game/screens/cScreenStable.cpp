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


#include "cScreenStable.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include "ArenaBusiness.h"
#include "IGame.h"
#include "League.h"
#include "Races.h"
#include "RmlScreenParts.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "cGold.h"
#include "character/sGirl.h"

using namespace screen_parts;

namespace {
    /// What there is, by the numbers of the page: two breeds, the gear, and from FIRST_HORSE the horses of the player by their number.
    enum ERow { SOUND_ROW, FINE_ROW, CHARIOT_ROW, HARNESS_ROW, FIRST_HORSE };

    std::string capital(std::string text) {
        if (!text.empty()) text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }

    int breed_of(int row) { return row == SOUND_ROW ? stable::SOUND : row == FINE_ROW ? stable::FINE : stable::NO_BREED; }
    int gear_of(int row) { return row == CHARIOT_ROW ? stable::CHARIOT : row == HARNESS_ROW ? stable::HARNESS_GEAR : -1; }

    std::string range(int breed) { return std::to_string(stable::breed(breed).Least) + " to " + std::to_string(stable::breed(breed).Most); }

    std::string weeks(int number) { return count(number, "week", "weeks"); }

    std::string since(const stable::sHorse& horse) { return horse.Weeks == 0 ? "new" : weeks(horse.Weeks) + " with you"; }

    std::string best_part(const stable::sHorse& horse) { return std::string("best ") + races::data(horse.Talent).Part; }

    std::string state(const stable::sHorse& horse) {
        if (horse.hurt()) return "Hurt";
        if (horse.Gift) return "Hers";
        return horse.Girl == 0 ? "Free" : horse.Spare ? "Spare" : "Drives";
    }
}

cScreenStable::cScreenStable() : cGearScreen("Stable") {}

std::vector<sGirl*> cScreenStable::find_people() const {
    std::vector<sGirl*> people;
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) {
            if (!girl.is_dead() && (races::planned(girl) || g_Game->stable().has_anything(girl) || g_Game->stable().wants_horse(girl))) people.push_back(&girl);
        });
    }
    std::stable_sort(people.begin(), people.end(), [](const sGirl* a, const sGirl* b) {
        if (races::planned(*a) != races::planned(*b)) return races::planned(*a);
        return a->m_Racing.Experience > b->m_Racing.Experience;
    });
    return people;
}

void cScreenStable::strip() { g_Game->stable().release(*girl()); }
void cScreenStable::cancel(int place) { if (place >= 0 && place < stable::NUM_GEAR) g_Game->stable().cancel(*girl(), place); }
void cScreenStable::choose_grade(int grade) { if (grade >= 0 && grade < stable::NUM_BREEDS) g_Game->stable().Wishes.Breed = grade; }

void cScreenStable::toggle(int index) {
    auto& wishes = g_Game->stable().Wishes;
    bool* all[] = {&wishes.Spare, &wishes.Gear, &wishes.Buys, &wishes.Breeding, &wishes.Young};
    if (index >= 0 && index < 5) *all[index] = !*all[index];
}

void cScreenStable::run(const std::string& deed) {
    auto& stables = g_Game->stable();
    sGirl& her = *girl();
    const bool spare = deed == "spare";
    if (deed == "give" || spare) {
        if (breed_of(m_Ware)) stables.buy_horse(her, breed_of(m_Ware), spare);
        else if (gear_of(m_Ware) >= 0) stables.buy_gear(her, gear_of(m_Ware));
        else stables.give(her, m_Ware - FIRST_HORSE, spare);
    } else if (deed == "order" && gear_of(m_Ware) >= 0) {
        stables.order(her, gear_of(m_Ware));
    } else if (deed == "sell" && m_Ware >= FIRST_HORSE && stables.sell(m_Ware - FIRST_HORSE)) {
        m_Ware = SOUND_ROW;
    }
}

void cScreenStable::fill() {
    auto& v = m_View;
    v.title = "The Stables";
    v.value_title = "Her strength.";
    v.has_tip = "Her two horses, with their quality.";
    v.store_title = "In the stables";
    show_people();
    show_wishes();
    if (const sGirl* her = girl()) {
        show_woman(*her);
        show_wares(*her);
        show_piece(*her);
    }
}

void cScreenStable::show_people() {
    auto& v = m_View;
    const auto& stables = g_Game->stable();
    for (const sGirl* girl : people()) {
        auto row = person(*girl);
        static const char* leagues[] = {"Gold league", "Silver league", "Bronze league", "Qualification"};
        const auto* place = g_Game->races().find(*girl);
        row.kind = place ? leagues[place->League] : races::planned(*girl) ? "In no league yet" : "Does not race";
        std::string horses;
        int number = 0;
        for (const auto* horse : stables.horses(*girl)) {
            if (horse->Spare || number == 2) continue;
            horses += (number++ ? " \xC2\xB7 " : "") + (horse->hurt() ? horse->Name + " hurt" : horse->text());
        }
        if (races::planned(*girl)) {
            for (; number < 2; ++number) horses += horses.empty() ? "Rented" : " \xC2\xB7 Rented";
            row.value = std::to_string(std::lround(races::strength(*girl).total()));
        }
        row.has = horses.empty() ? "Wants a horse" : horses;
        const auto team = stables.team(*girl);
        row.orders = (team.ChariotWork >= 0) + (team.HarnessWork >= 0);
        v.people.push_back(std::move(row));
    }
    v.people_title = "Your racers (" + std::to_string(people().size()) + ")";
    if (people().empty()) v.nobody = "Nobody races for you. Give a girl of your arena the job of a racer, and she gets her horses here.";
}

void cScreenStable::show_woman(const sGirl& her) {
    auto& v = m_View;
    const auto& stables = g_Game->stable();
    v.strip = "Take it all back";
    v.strip_tip = "Her horses, her chariot and her harness go back to the stables for another racer. She drives rented horses then.";
    v.can_strip = stables.has_anything(her);
    if (!races::planned(her) && stables.wants_horse(her)) {
        v.strength = "She does not race. She wants a horse of her own, and any horse will do. The next one that is free goes to her.";
        for (const auto& horse : stables.horses()) {
            if (horse.Gift && horse.Girl == her.GetID()) v.strength = "She does not race. She wished for a horse of her own, and you gave her " + horse.text() + ". It is hers for good.";
        }
        return;
    }
    const auto strength = races::strength(her);
    const auto team = stables.team(her);
    const auto drive = stables.drive(her);
    v.strength = "Strength " + std::to_string(std::lround(strength.total())) + ": " + strength.text() + ".";

    // the places that have no order have a number that is no gear
    int number = 0;
    const auto add_horse = [&](const stable::sHorse& horse, const char* label) {
        sPlace place;
        place.id = -1;
        place.label = label;
        place.what = horse.text();
        place.note = capital(best_part(horse)) + ", " + since(horse);
        if (horse.hurt()) {
            place.note = "Hurt for " + count(horse.HealedWeek - static_cast<int>(g_Game->get_weeks_played()), "more week", "more weeks");
            place.tone = "text-bad";
        } else if (horse.old()) {
            place.note = "Past its best, it grows weaker";
            place.tone = "text-warn";
        }
        v.places.push_back(std::move(place));
    };
    static const char* horses[] = {"First horse", "Second horse"};
    for (const auto* horse : stables.horses(her)) if (!horse->Spare && number < 2) add_horse(*horse, horses[number++]);
    const int owned = number;
    for (; number < 2; ++number) v.places.push_back({-1, horses[number], "Rented " + std::to_string(stable::RENTED_QUALITY), count(stable::RENT_ONE, "gold", "gold") + " a race", "", ""});
    for (const auto* horse : stables.horses(her)) if (horse->Spare) add_horse(*horse, "Spare horse");

    const auto order_text = [](int done, int gear) { return std::to_string(std::min(100, 100 * done / std::max(1, stable::gear(gear).Work))) + " % done"; };
    v.places.push_back({stable::CHARIOT, "Chariot", "+" + std::to_string(drive.Chariot) + " strength", "Up to +" + std::to_string(stable::STEPS * stable::STEP_POINTS),
                        team.ChariotWork >= 0 ? "a better one, " + order_text(team.ChariotWork, stable::CHARIOT) : "", ""});
    v.places.push_back({stable::HARNESS_GEAR, "Harness", team.Harness ? "Her own" : "None", team.Harness ? "A quarter fewer accidents" : "",
                        team.HarnessWork >= 0 ? order_text(team.HarnessWork, stable::HARNESS_GEAR) : "", ""});

    std::string text = "The horses together are worth " + std::to_string(std::lround(drive.Quality));
    if (owned == 2) {
        text += ", and they have run together in " + std::to_string(std::lround(team.Together)) + " of " + std::to_string(stable::TOGETHER) + " races";
        if (drive.Substitute) text += ". Their harmony waits until both are healthy";
    }
    v.notes.push_back({text + ". A race costs " + std::to_string(drive.cost()) + " gold.", ""});
}

void cScreenStable::show_wares(const sGirl& her) {
    auto& v = m_View;
    const auto& stables = g_Game->stable();
    if (const auto* horse = stables.find(m_Ware - FIRST_HORSE); m_Ware >= FIRST_HORSE && (!horse || (horse->Girl != 0 && horse->Girl != her.GetID()))) m_Ware = SOUND_ROW;
    for (const int id : {SOUND_ROW, FINE_ROW}) {
        const auto& kind = stable::breed(breed_of(id));
        const bool open = stables.why_no_horse(her).empty();
        v.wares.push_back({id, capital(kind.Name), "quality " + range(breed_of(id)), "-", gold_text(kind.Price), "", open ? "For sale" : "-", false, !open, id == m_Ware});
    }
    const auto team = stables.team(her);
    for (const int id : {CHARIOT_ROW, HARNESS_ROW}) {
        const auto& piece = stable::gear(gear_of(id));
        const bool ordered = (id == CHARIOT_ROW ? team.ChariotWork : team.HarnessWork) >= 0;
        const bool done = id == CHARIOT_ROW ? team.Chariot >= stable::STEPS : team.Harness;
        const bool open = stables.why_no_gear(her, gear_of(id)).empty();
        v.wares.push_back({id, capital(piece.Name), id == CHARIOT_ROW ? "+2 strength" : "fewer accidents", gold_text(piece.Materials), gold_text(piece.Price), "",
                           done ? "Has it" : ordered ? "Ordered" : open ? "Available" : "-", ordered, !open, id == m_Ware});
    }
    // the horses of the player: hers, then the free ones
    for (const bool own : {true, false}) {
        for (const auto& horse : stables.horses()) {
            if (own ? horse.Girl != her.GetID() : horse.Girl != 0) continue;
            v.wares.push_back({FIRST_HORSE + horse.Id, horse.text(), races::data(horse.Talent).Part, "-", "-", "", state(horse), own && !horse.hurt(), false, FIRST_HORSE + horse.Id == m_Ware});
        }
    }
}

void cScreenStable::show_piece(const sGirl& her) {
    auto& v = m_View;
    const auto& stables = g_Game->stable();
    const int breed = breed_of(m_Ware), gear = gear_of(m_Ware);
    const std::string why = gear >= 0 ? stables.why_no_gear(her, gear) : stables.why_no_horse(her);
    const bool gift = !races::planned(her) && stables.wants_horse(her);
    const std::string no_spare = !why.empty() ? why : gift ? "She wants only one horse." : "";
    if (!why.empty()) v.ware_notes.push_back({why, "text-warn"});
    const auto no_gold = [](int price) { return std::string(g_Game->gold().ival() < price ? "You do not have so much gold." : ""); };
    const std::string as_spare = "It learns with her two and runs when one of them is hurt, with half of their harmony.";
    if (breed) {
        const auto& kind = stable::breed(breed);
        v.ware = capital(kind.Name);
        v.about = "A quality of " + range(breed) + " for " + gold_text(kind.Price) + " gold. Each is at its best in another part of the race.";
        const auto hers = stables.horses(her);
        if (why.empty() && std::count_if(hers.begin(), hers.end(), [](auto* one) { return !one->Spare; }) == 2) {
            v.ware_notes.push_back({"It replaces the worse one of her two, and a third of their harmony is left.", "text-warn"});
        }
        v.deeds = {{"give", "Buy for " + gold_text(kind.Price), "She gets it at once.", why.empty() ? no_gold(kind.Price) : why, true},
                   {"spare", "Buy as a spare", as_spare, no_spare.empty() ? no_gold(kind.Price) : no_spare, false}};
    } else if (gear >= 0) {
        const auto& piece = stable::gear(gear);
        const int makers = kit::makers(piece.Craft);
        const auto team = stables.team(her);
        const bool ordered = (gear == stable::CHARIOT ? team.ChariotWork : team.HarnessWork) >= 0;
        v.ware = capital(piece.Name);
        v.about = std::string(gear == stable::CHARIOT ? "+2 strength, up to +8 in all." : "A quarter fewer accidents for her and the horses.") + " The workshop needs " +
                  gold_text(piece.Materials) + " gold for the materials and a " + kit::craft_name(piece.Craft) +
                  (makers == 0 ? ", and you have none." : makers == 1 ? "; you have one." : "; you have " + std::to_string(makers) + ".");
        if (ordered) v.ware_notes.push_back({"It is ordered.", "text-good"});
        v.deeds = {{"order", "Order", "The workshop makes it for her before anything it sells. The materials are paid when it is finished.", !why.empty() ? why : ordered ? "It is ordered." : "", true},
                   {"give", "Buy for " + gold_text(piece.Price), "She has it at once, for the full price in the town.", why.empty() ? no_gold(piece.Price) : why, false}};
    } else if (const auto* horse = stables.find(m_Ware - FIRST_HORSE)) {
        const bool free = horse->Girl == 0;
        v.ware = horse->text();
        v.about = capital(best_part(*horse)) + ", " + since(*horse) + "." + (free ? " The town pays " + gold_text(horse->worth()) + " gold for it." : "");
        const std::string no_sale = !free ? "Only a horse that nobody drives can be sold." : horse->hurt() ? "Nobody buys a hurt horse." : "";
        v.deeds = {{"give", "Give her", "A new horse takes the place of the worse one of her two.", !why.empty() ? why : free || horse->Spare ? "" : "She drives it.", true},
                   {"spare", "As a spare", as_spare, !no_spare.empty() ? no_spare : free || !horse->Spare ? "" : "It is her spare horse.", false},
                   {"sell", free ? "Sell for " + gold_text(horse->worth()) : "Sell", "The town pays less for an older horse.", no_sale, false}};
    }
}

void cScreenStable::show_wishes() {
    auto& v = m_View;
    const auto& stables = g_Game->stable();
    const auto& wishes = stables.Wishes;
    const int number = static_cast<int>(stables.horses().size());
    if (!arena::any_has(arena::STABLES)) {
        v.store_note = "Your arena has no stables yet. They cost " + gold_text(arena::equipment_data(arena::STABLES).Price) +
                       " gold in the setup of the arena. Until then your racers rent their horses for " + std::to_string(stable::RENT) + " gold a race.";
    } else {
        v.facts = {{"Horses", std::to_string(number), "A horse races for three years, then it grows weaker."},
                   {"Fodder", gold_text(stable::FODDER * number) + " gold a week", "Two rented horses cost " + std::to_string(stable::RENT) + " gold a race."}};
        v.store_note = "Two horses of the same quality are better than a good and a bad one, and they learn to run together in " + std::to_string(stable::TOGETHER) +
                       " races. After three years a horse grows weaker.";
    }
    v.wishes_title = "For all, without asking you";
    v.grade_title = "Horses";
    v.grades = {{"None", "You buy them yourself.", wishes.Breed == stable::NO_BREED}};
    for (const int breed : {stable::SOUND, stable::FINE}) {
        v.grades.push_back({breed == stable::SOUND ? "Sound" : "Fine", "Every racer gets two horses of this kind for " + gold_text(stable::breed(breed).Price) +
                            " gold each, and a new one when one has grown weak. The old one is sold. " + gold_text(stable::RESERVE) + " gold always stay with you.", wishes.Breed == breed});
    }
    v.grade_note = wishes.Breed == stable::NO_BREED ? "You buy them here." : "Two " + std::string(stable::breed(wishes.Breed).Name) + "s for each racer, quality " + range(wishes.Breed) + ".";
    v.switches = {{"A spare horse for each racer", "It pays for one who wants the big prizes, not for the others.", wishes.Spare},
                  {"Order better chariots and harness", "The workshop makes them.", wishes.Gear},
                  {"Buy the gear in the town", "If nobody of yours makes it.", wishes.Buys},
                  {"Breed horses on the farm", "The best rancher looks after them in one shift a week instead of the beasts.", wishes.Breeding},
                  {"Young horses go to your racers", "They take the place of the worst ones, and the rest is sold.", wishes.Young}};
    std::stringstream ss;
    if (!g_Game->has_building(BuildingType::FARM)) ss << "You have no farm.";
    else if (!wishes.Breeding) ss << "The herd costs " << stable::HERD << " gold a week and one shift of a rancher. It gives a horse every " << stable::SEASON << " weeks.";
    else {
        ss << "The herd has a quality of " << std::lround(stables.herd()) << ". ";
        if (const auto* rancher = stables.herder()) ss << rancher->FullName() << " looks after it. The next horse comes in " << weeks(std::max(1, stables.weeks_to_young())) << ".";
        else ss << "Nobody looks after it: your farm has no rancher.";
    }
    v.more = ss.str();
}
