/*
 * Copyright 2023, The Pink Petal Development Team.
 * The Pink Petal Development Team are defined as the game's coders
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

#include "cDestinationRow.h"
#include <algorithm>
#include "IGame.h"
#include "buildings/cBuildingManager.h"
#include "interface/cInterfaceWindowXML.h"
#include "widgets/cButton.h"
#include "cHud.h"
#include "cKitPainter.h"

namespace {
    constexpr int GAP = 8;                  // between two buttons
    constexpr int DUNGEON_GAP = 24;         // before the dungeon, which is not a building
    constexpr int ROW_GAP = 8;
    constexpr int MIN_ROW = 3;              // so few buttons in each of two rows always fit
    constexpr int MAX_W = 280;              // a long name is shortened

    struct sButtonName {
        const char* name;
        BuildingType type;
        int index;
    };
    const sButtonName BUTTONS[] = {
            {"Brothel0", BuildingType::BROTHEL, 0},
            {"Brothel1", BuildingType::BROTHEL, 1},
            {"Brothel2", BuildingType::BROTHEL, 2},
            {"Brothel3", BuildingType::BROTHEL, 3},
            {"Brothel4", BuildingType::BROTHEL, 4},
            {"Brothel5", BuildingType::BROTHEL, 5},
            {"Brothel6", BuildingType::BROTHEL, 6},
            {"House", BuildingType::HOUSE, 0},
            {"Clinic", BuildingType::CLINIC, 0},
            {"Studio", BuildingType::THEATRE, 0},
            {"Arena", BuildingType::ARENA, 0},
            {"Casino", BuildingType::CASINO, 0},
            {"Farm", BuildingType::FARM, 0},
            {"School", BuildingType::SCHOOL, 0},
            {"Workshop", BuildingType::WORKSHOP, 0},
    };
}

cDestinationRow::cDestinationRow() : m_Paint(std::make_unique<cKitPainter>()) {}
cDestinationRow::~cDestinationRow() = default;

void cDestinationRow::add_buttons(cInterfaceWindowXML& screen) {
    for (const auto& button : BUTTONS) {
        int id = screen.get_id_optional(button.name);
        if (id >= 0) m_Entries.push_back(sEntry{id, button.type, button.index});
    }
    m_Dungeon = screen.get_id_optional("Dungeon");
}

cBuilding* cDestinationRow::building(const sEntry& entry) {
    if (g_Game->buildings().num_buildings(entry.type) <= entry.index) return nullptr;
    return g_Game->buildings().building_with_type(entry.type, entry.index);
}

void cDestinationRow::update(cInterfaceWindowXML& screen, const cBuilding* target, int right) {
    // where the row starts: where the first button is in the XML (they are all there)
    std::vector<int> ids;
    for (const auto& entry : m_Entries) ids.push_back(entry.id);
    if (m_Dungeon >= 0) ids.push_back(m_Dungeon);
    if (ids.empty()) return;
    if (m_Left < 0) {
        cUIWidget* first = screen.GetWidget(ids.front());
        if (!first) return;
        m_Left = first->GetXPos();
        m_Top = first->GetYPos();
    }

    const int gap = kit_px(GAP);
    int x = m_Left;
    int y = m_Top;
    // the XML has room for two rows: with many buildings the buttons get narrower instead of a third row off the screen
    int shown = m_Dungeon >= 0 ? 1 : 0;
    for (const auto& entry : m_Entries) shown += building(entry) ? 1 : 0;
    const int per_row = std::max(1, (shown + 1) / 2);
    const int fit = (right - m_Left - kit_px(DUNGEON_GAP) - (per_row - 1) * gap) / per_row;
    auto place = [&](cButton* button, int extra_gap) {
        const int h = button->GetHeight();
        const int w = std::min(shown > 2 * MIN_ROW ? std::min(fit, kit_px(MAX_W)) : kit_px(MAX_W), m_Paint->ButtonWidth(button->GetLabel(), button->GetIcon(), h));
        if (x > m_Left) x += extra_gap;
        if (x > m_Left && x + w > right) {
            x = m_Left;
            y += h + kit_px(ROW_GAP);
        }
        button->SetPosition(x, y, w, h);
        x += w + gap;
    };

    for (const auto& entry : m_Entries) {
        cButton* button = screen.GetButton(entry.id);
        if (!button) continue;
        cBuilding* owned = building(entry);
        screen.HideWidget(entry.id, owned == nullptr);
        if (!owned) continue;
        button->SetLabel(owned->name(), hud_building_icon(owned->type()), EButtonStyle::NAV);
        button->SetSelected(owned == target);
        place(button, 0);
    }
    if (cButton* dungeon = m_Dungeon >= 0 ? screen.GetButton(m_Dungeon) : nullptr) {
        dungeon->SetSelected(target == nullptr);
        place(dungeon, kit_px(DUNGEON_GAP) - gap);
    }
}

std::string cDestinationRow::rooms_text(const cBuilding* target) {
    if (!target) return "The dungeon has no room limit";
    const int free = target->free_rooms();
    if (free <= 0) return target->name() + " is full";
    return target->name() + ": " + std::to_string(free) + (free == 1 ? " free room" : " free rooms");
}
