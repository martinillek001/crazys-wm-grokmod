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
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "cGold.h"
#include "character/sGirl.h"
#include "interface/TableCells.h"
#include "interface/constants.h"

namespace {
    /// The rows of the offers: two breeds, the gear, and from FIRST_HORSE the horses of the player by their number.
    enum ERow { SOUND_ROW, FINE_ROW, CHARIOT_ROW, HARNESS_ROW, FIRST_HORSE };

    std::string capital(std::string text) {
        if (!text.empty()) text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }

    int breed_of(int row) { return row == SOUND_ROW ? stable::SOUND : row == FINE_ROW ? stable::FINE : stable::NO_BREED; }
    int gear_of(int row) { return row == CHARIOT_ROW ? stable::CHARIOT : row == HARNESS_ROW ? stable::HARNESS_GEAR : -1; }

    std::string range(int breed) { return std::to_string(stable::breed(breed).Least) + " to " + std::to_string(stable::breed(breed).Most); }

    std::string weeks(int count) { return std::to_string(count) + (count == 1 ? " week" : " weeks"); }

    std::string since(const stable::sHorse& horse) { return horse.Weeks == 0 ? "new" : weeks(horse.Weeks) + " with you"; }

    std::string best_part(const stable::sHorse& horse) { return std::string("best ") + races::data(horse.Talent).Part; }

    std::string state(const stable::sHorse& horse) {
        if (horse.hurt()) return "Hurt, " + weeks(horse.HealedWeek - static_cast<int>(g_Game->get_weeks_played()));
        if (horse.Gift) return "Hers";
        return horse.Girl == 0 ? "Free" : horse.Spare ? "Spare" : "Drives";
    }
}

void cScreenStable::setup_callbacks() {
    SetListBoxSelectionCallback(m_RacerList_id, [this](int id) {
        if (id < 0 || id >= static_cast<int>(m_Racers.size())) return;
        m_Girl = id;
        update_woman();
        update_offers();
    });
    SetListBoxSelectionCallback(m_OfferList_id, [this](int id) {
        if (id < 0) return;
        m_Piece = id;
        update_piece();
    });
    const auto give = [this](bool spare) {
        if (!girl()) return;
        auto& stables = g_Game->stable();
        if (breed_of(m_Piece)) stables.buy_horse(*girl(), breed_of(m_Piece), spare);
        else if (gear_of(m_Piece) >= 0) stables.buy_gear(*girl(), gear_of(m_Piece));
        else stables.give(*girl(), m_Piece - FIRST_HORSE, spare);
        update();
    };
    SetButtonCallback(m_GiveBtn_id, [give]() { give(false); });
    SetButtonCallback(m_SpareBtn_id, [give]() { give(true); });
    SetButtonCallback(m_OrderBtn_id, [this]() {
        if (!girl() || gear_of(m_Piece) < 0) return;
        g_Game->stable().order(*girl(), gear_of(m_Piece));
        update();
    });
    SetButtonCallback(m_CancelBtn_id, [this]() {
        if (!girl() || gear_of(m_Piece) < 0) return;
        g_Game->stable().cancel(*girl(), gear_of(m_Piece));
        update();
    });
    SetButtonCallback(m_SellBtn_id, [this]() {
        if (m_Piece < FIRST_HORSE || !g_Game->stable().sell(m_Piece - FIRST_HORSE)) return;
        m_Piece = SOUND_ROW;
        update();
    });
    SetButtonCallback(m_ReleaseBtn_id, [this]() {
        if (!girl()) return;
        g_Game->stable().release(*girl());
        update();
    });
    SetButtonCallback(m_BreedBtn_id, [this]() {
        input_choice("Which horses do your racers get without asking you?",
                     {"None: I buy them myself", "Sound ones, 800 gold each", "Fine ones, 1600 gold each"}, [this](int choice) {
            if (choice < 0 || choice >= stable::NUM_BREEDS) return;
            g_Game->stable().Wishes.Breed = choice;
            update_wishes();
        });
    });
    SetCheckBoxCallback(m_SpareToggle_id, [](bool on) { g_Game->stable().Wishes.Spare = on; });
    SetCheckBoxCallback(m_GearToggle_id, [](bool on) { g_Game->stable().Wishes.Gear = on; });
    SetCheckBoxCallback(m_BuysToggle_id, [](bool on) { g_Game->stable().Wishes.Buys = on; });
    SetCheckBoxCallback(m_HerdToggle_id, [this](bool on) {
        g_Game->stable().Wishes.Breeding = on;
        update_wishes();
    });
    SetCheckBoxCallback(m_YoungToggle_id, [](bool on) { g_Game->stable().Wishes.Young = on; });
}

sGirl* cScreenStable::girl() const {
    return m_Girl >= 0 && m_Girl < static_cast<int>(m_Racers.size()) ? m_Racers[m_Girl] : nullptr;
}

void cScreenStable::init(bool back) {
    Focused();
    const sGirl* before = girl();
    m_Racers.clear();
    for (const auto& building : g_Game->buildings().buildings()) {
        building->girls().apply([&](sGirl& girl) {
            if (!girl.is_dead() && (races::planned(girl) || g_Game->stable().has_anything(girl) || g_Game->stable().wants_horse(girl))) m_Racers.push_back(&girl);
        });
    }
    std::stable_sort(m_Racers.begin(), m_Racers.end(), [](const sGirl* a, const sGirl* b) {
        if (races::planned(*a) != races::planned(*b)) return races::planned(*a);
        return a->m_Racing.Experience > b->m_Racing.Experience;
    });
    const auto found = std::find(m_Racers.begin(), m_Racers.end(), before);
    m_Girl = found == m_Racers.end() ? 0 : static_cast<int>(found - m_Racers.begin());
    update();
}

void cScreenStable::update() {
    const auto& stables = g_Game->stable();
    std::stringstream ss;
    if (!arena::any_has(arena::STABLES)) {
        ss << "Your arena has no stables yet. They cost " << arena::equipment_data(arena::STABLES).Price
           << " gold in the setup of the arena. Until then your racers rent their horses for " << stable::RENT << " gold a race.";
    } else {
        const auto count = stables.horses().size();
        ss << "You have " << count << (count == 1 ? " horse" : " horses") << ", and the fodder costs " << stable::FODDER * count << " gold a week. Two rented ones cost "
           << stable::RENT << " gold a race. A horse races for three years, then it grows weaker. Two of the same quality are better than a good and a bad one, and they learn to run together in "
           << stable::TOGETHER << " races.";
    }
    EditTextItem(ss.str(), m_StoreTxt_id);
    update_racers();
    update_woman();
    update_offers();
    update_wishes();
}

void cScreenStable::update_racers() {
    ClearListBox(m_RacerList_id);
    const auto& stables = g_Game->stable();
    for (int i = 0; i < static_cast<int>(m_Racers.size()); ++i) {
        const sGirl& girl = *m_Racers[i];
        const auto* place = g_Game->races().find(girl);
        static const char* leagues[] = {"Gold", "Silver", "Bronze", "Qualif."};
        FormattedCellData horses[2] = {FormattedCellData{0, "Rented"}, FormattedCellData{0, "Rented"}};
        int count = 0;
        for (const auto* horse : stables.horses(girl)) {
            if (horse->Spare || count == 2) continue;
            horses[count++] = {static_cast<int>(std::lround(horse->Quality)), horse->hurt() ? "Hurt" : horse->text()};
        }
        const auto team = stables.team(girl);
        AddToListBox(m_RacerList_id, i, std::vector<FormattedCellData>{
                mk_text(girl.FullName()), FormattedCellData{place ? place->League : 9, place ? leagues[place->League] : "-"},
                mk_num(static_cast<int>(std::lround(races::strength(girl).total()))), horses[0], horses[1],
                FormattedCellData{team.Chariot, "+" + std::to_string(stable::STEP_POINTS * team.Chariot)},
                FormattedCellData{static_cast<int>(team.Together), count == 2 ? std::to_string(std::lround(team.Together)) + "/" + std::to_string(stable::TOGETHER) : "-"}});
    }
    EditTextItem(m_Racers.empty() ? std::string("Nobody Races for You") : "Your Racers (" + std::to_string(m_Racers.size()) + ")", m_RacersHeading_id);
    if (girl()) SetSelectedItemInList(m_RacerList_id, m_Girl, false);
}

void cScreenStable::update_woman() {
    const sGirl* her = girl();
    const auto& stables = g_Game->stable();
    DisableWidget(m_ReleaseBtn_id, !her || !stables.has_anything(*her));
    if (!her) {
        EditTextItem("", m_WomanHeading_id);
        EditTextItem("Give a girl of your arena the job of a racer, and she gets her horses here.", m_WomanTxt_id);
        return;
    }
    if (!races::planned(*her) && stables.wants_horse(*her)) {
        std::string text = "She does not race. She wants a horse of her own, and any horse will do. The next one that is free goes to her.";
        for (const auto& horse : stables.horses()) {
            if (horse.Gift && horse.Girl == her->GetID()) text = "She does not race. She wished for a horse of her own, and you gave her " + horse.text() + ". It is hers for good.";
        }
        EditTextItem(her->FullName(), m_WomanHeading_id);
        EditTextItem(text, m_WomanTxt_id);
        return;
    }
    const auto strength = races::strength(*her);
    const auto team = stables.team(*her);
    const auto drive = stables.drive(*her);
    std::stringstream ss;
    ss << "Strength " << std::lround(strength.total()) << ": " << strength.text() << ".\n";
    const auto hers = stables.horses(*her);
    int count = 0;
    for (const auto* horse : hers) {
        count += !horse->Spare;
        ss << (horse->Spare ? "Spare horse: " : "Horse: ") << horse->text() << ", " << best_part(*horse) << ", " << since(*horse);
        if (horse->hurt()) ss << ". It is hurt for " << weeks(horse->HealedWeek - static_cast<int>(g_Game->get_weeks_played())) << " more";
        if (horse->old()) ss << ". It is past its best and grows weaker";
        ss << ".\n";
    }
    if (count < 2) ss << (count == 0 ? "She rents two horses" : "She rents a second horse") << " of quality " << stable::RENTED_QUALITY << " for " << (count == 0 ? stable::RENT : stable::RENT_ONE) << " gold a race.\n";
    ss << "Together they are worth " << std::lround(drive.Quality);
    if (count == 2) {
        ss << ", and they have run together in " << std::lround(team.Together) << " of " << stable::TOGETHER << " races";
        if (drive.Substitute) ss << ". Their harmony waits until both are healthy";
    }
    ss << ".\nChariot: +" << drive.Chariot << " of " << stable::STEPS * stable::STEP_POINTS << (team.ChariotWork >= 0 ? ", a better one is ordered" : "")
       << ". Harness: " << (team.Harness ? "a quarter fewer accidents" : team.HarnessWork >= 0 ? "ordered" : "none") << ".\nA race costs " << drive.cost() << " gold.";
    EditTextItem(her->FullName(), m_WomanHeading_id);
    EditTextItem(ss.str(), m_WomanTxt_id);
}

void cScreenStable::update_offers() {
    ClearListBox(m_OfferList_id);
    const sGirl* her = girl();
    const auto& stables = g_Game->stable();
    EditTextItem(her ? "For " + her->FullName() : std::string("What There Is"), m_OfferHeading_id);
    for (const int row : {SOUND_ROW, FINE_ROW}) {
        const auto& kind = stable::breed(breed_of(row));
        AddToListBox(m_OfferList_id, row, std::vector<FormattedCellData>{
                mk_text(capital(kind.Name)), mk_text("quality " + range(breed_of(row))), FormattedCellData{0, "-"}, mk_num(kind.Price),
                mk_text(her && stables.why_no_horse(*her).empty() ? "For sale" : "-")});
    }
    for (const int row : {CHARIOT_ROW, HARNESS_ROW}) {
        const auto& piece = stable::gear(gear_of(row));
        std::string can = "-";
        bool ordered = false;
        if (her) {
            const auto team = stables.team(*her);
            ordered = (row == CHARIOT_ROW ? team.ChariotWork : team.HarnessWork) >= 0;
            const bool done = row == CHARIOT_ROW ? team.Chariot >= stable::STEPS : team.Harness;
            can = done ? "Has it" : ordered ? "Ordered" : stables.why_no_gear(*her, gear_of(row)).empty() ? "Available" : "-";
        }
        AddToListBox(m_OfferList_id, row, std::vector<FormattedCellData>{
                mk_text(capital(piece.Name)), mk_text(row == CHARIOT_ROW ? "+2 strength" : "a quarter fewer accidents"), mk_num(piece.Materials), mk_num(piece.Price),
                mk_text(can)}, ordered ? COLOR_POSITIVE : COLOR_NEUTRAL);
    }
    // the horses of the player: hers, then the free ones
    for (const bool own : {true, false}) {
        for (const auto& horse : stables.horses()) {
            if (own ? !her || horse.Girl != her->GetID() : horse.Girl != 0) continue;
            AddToListBox(m_OfferList_id, FIRST_HORSE + horse.Id, std::vector<FormattedCellData>{
                    mk_text(horse.text()), mk_text(best_part(horse)), FormattedCellData{0, "-"}, FormattedCellData{0, "-"}, mk_text(state(horse))},
                    own ? COLOR_POSITIVE : COLOR_NEUTRAL);
        }
    }
    if (const auto* horse = stables.find(m_Piece - FIRST_HORSE); m_Piece > FIRST_HORSE && (!horse || (horse->Girl != 0 && (!her || horse->Girl != her->GetID())))) m_Piece = SOUND_ROW;
    SetSelectedItemInList(m_OfferList_id, m_Piece, false);
    update_piece();
}

void cScreenStable::update_piece() {
    const sGirl* her = girl();
    const auto& stables = g_Game->stable();
    const auto* horse = m_Piece > FIRST_HORSE ? stables.find(m_Piece - FIRST_HORSE) : nullptr;
    const int breed = breed_of(m_Piece), gear = gear_of(m_Piece);
    const std::string why = !her ? "" : gear >= 0 ? stables.why_no_gear(*her, gear) : stables.why_no_horse(*her);
    std::stringstream ss;
    const bool gift = her && !races::planned(*her) && stables.wants_horse(*her);
    bool give = her && why.empty(), spare = give && gear < 0 && !gift, order = false, cancel = false;
    if (breed) {
        const auto& kind = stable::breed(breed);
        ss << capital(kind.Name) << ": a quality of " << range(breed) << " for " << kind.Price << " gold. Each is at its best in another part of the race.";
        give &= g_Game->gold().ival() >= kind.Price;
        spare &= give;
        if (her && why.empty()) {
            const auto hers = stables.horses(*her);
            if (std::count_if(hers.begin(), hers.end(), [](auto* one) { return !one->Spare; }) == 2) ss << "\nIt replaces the worse one of her two, and a third of their harmony is left.";
        }
    } else if (gear >= 0) {
        const auto& piece = stable::gear(gear);
        const int makers = kit::makers(piece.Craft);
        const auto team = her ? stables.team(*her) : stable::sTeam{};
        cancel = (gear == stable::CHARIOT ? team.ChariotWork : team.HarnessWork) >= 0;
        order = give && !cancel;
        give &= g_Game->gold().ival() >= piece.Price;
        ss << capital(piece.Name) << ": " << (gear == stable::CHARIOT ? "+2 strength, up to +8 in all." : "a quarter fewer accidents for her and the horses.")
           << "\nThe workshop needs " << piece.Materials << " gold for the materials and a " << kit::craft_name(piece.Craft)
           << (makers == 0 ? ", and you have none." : makers == 1 ? "; you have one." : "; you have " + std::to_string(makers) + ".");
    } else if (horse) {
        ss << horse->text() << ", " << best_part(*horse) << ", " << since(*horse) << ".";
        if (horse->Girl == 0) ss << " The town pays " << horse->worth() << " gold for it.";
        give &= horse->Girl == 0 || horse->Spare;
        spare &= horse->Girl == 0 || !horse->Spare;
    }
    if (!why.empty()) ss << "\n" << why;
    EditTextItem(ss.str(), m_OfferTxt_id);
    DisableWidget(m_GiveBtn_id, !give);
    DisableWidget(m_SpareBtn_id, !spare);
    DisableWidget(m_OrderBtn_id, !order);
    DisableWidget(m_CancelBtn_id, !cancel);
    DisableWidget(m_SellBtn_id, !horse || horse->Girl != 0 || horse->hurt());
}

void cScreenStable::update_wishes() {
    const auto& wishes = g_Game->stable().Wishes;
    EditTextItem(wishes.Breed == stable::NO_BREED ? "By hand: you buy them here." : "Two " + std::string(stable::breed(wishes.Breed).Name) + "s for each racer, quality " + range(wishes.Breed) + ".", m_BreedTxt_id);
    SetCheckBox(m_SpareToggle_id, wishes.Spare);
    SetCheckBox(m_GearToggle_id, wishes.Gear);
    SetCheckBox(m_BuysToggle_id, wishes.Buys);
    SetCheckBox(m_HerdToggle_id, wishes.Breeding);
    SetCheckBox(m_YoungToggle_id, wishes.Young);
    const auto& stables = g_Game->stable();
    std::stringstream ss;
    if (!g_Game->has_building(BuildingType::FARM)) ss << "You have no farm.";
    else if (!wishes.Breeding) ss << "The herd costs " << stable::HERD << " gold a week and one shift of a rancher. It gives a horse every " << stable::SEASON << " weeks.";
    else {
        ss << "The herd has a quality of " << std::lround(stables.herd()) << ". ";
        if (const auto* rancher = stables.herder()) ss << rancher->FullName() << " looks after it. The next horse comes in " << weeks(std::max(1, stables.weeks_to_young())) << ".";
        else ss << "Nobody looks after it: your farm has no rancher.";
    }
    EditTextItem(ss.str(), m_HerdTxt_id);
}

std::shared_ptr<cInterfaceWindow> screens::cStableScreenBase::create() {
    return std::make_shared<cScreenStable>();
}
