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

#pragma once

#include <memory>
#include <vector>
#include "ScreenBase.h"

class cOfficeView;
class cBuilding;
struct sGirl;
struct sOfficeAlert;
struct sOfficeCard;
struct sOfficeContent;
struct sOfficeGuideStep;

/*!
 * \brief The office: an overview of the empire.
 * \details What needs the player first (hurt girls, filthy buildings, money lost, free rooms, ...), each with buttons
 * that go where it can be fixed; the buildings with their girls, filth, security and profit; the money of last week;
 * and cards for the objective, the gangs, the dungeon and the player. The view (cOfficeView) draws it; this screen
 * reads the game and says what the buttons do. The game is the same as before: only the way it is shown changed.
 */
class cScreenPlayerOffice : public screens::cPlayerOfficeScreenBase
{
public:
    cScreenPlayerOffice();
    ~cScreenPlayerOffice() override;

    void init(bool back) override;
    void process() override;

    void Draw(const CGraphics& gfx) override;
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void UpdateWindow(int x, int y) override;
    void OnKeyPress(sKeyPress keysym) override;
    bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const override;
    void ShowVisitor(const sGirl* girl) override;
    bool ShowsGirl(const sGirl& girl) override { return m_Visitor == &girl; }
    bool IsGirlVisible(const sGirl& girl) override { return ShowsGirl(girl); }

    /// Reads the game again.
    void refresh();

    // for tests
    cOfficeView& view() { return *m_View; }
    int buy_button() const { return m_BuyInteract_id; }
    int buy10_button() const { return m_BuyInteract10_id; }
    int summary_button() const { return m_TurnSummary_id; }
    int rules_button() const { return m_Settings_id; }
    int menu_button() const { return m_Menu_id; }

private:
    void setup_callbacks() override;

    void buy_interactions(int num);
    void update_area();
    void place_widgets();
    bool widget_at(int x, int y) const;
    std::vector<long long> signature() const;

    sOfficeContent build();
    std::vector<sOfficeAlert> build_alerts();
    /// The first steps of a new game, while no week has been played; empty afterwards.
    std::vector<sOfficeGuideStep> build_guide();
    /// As the Next Week button: saves, then plays the week and shows its summary.
    void next_week();
    sOfficeCard objective_card();
    sOfficeCard gangs_card();
    sOfficeCard dungeon_card();
    sOfficeCard player_card();
    /// Stage 3b: how the guard, the city hall, the nobility and the church stand to the player, the suspicion and the
    /// raids.
    sOfficeCard town_card();
    /// stage 5d: how far the player is from ruling the town
    sOfficeCard rule_card();

    // what the buttons do
    void open_girl(const std::shared_ptr<sGirl>& girl, cBuilding* building);
    void open_girls(cBuilding* building);
    void manage(cBuilding* building);
    void open_summary(bool important);
    void open_town(const char* place);
    void walk_around();

    std::unique_ptr<cOfficeView> m_View;
    std::vector<long long> m_Signature;
    bool m_ClickOnWidget = false;
private:
    const sGirl* m_Visitor = nullptr;   // whose picture is shown; only for comparing
};
