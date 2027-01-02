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

#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "RmlScreenParts.h"
#include "cRmlScreen.h"

class cBuilding;
struct sGirl;

/// How urgent something is. The attention list shows dangers first, then warnings, then the rest.
enum class EOfficeTone { INFO, WARNING, DANGER };

/// Something the player can do from the office, e.g. open a girl.
struct sOfficeAction {
    Rml::String label;
    Rml::String icon;
    Rml::String tip;                ///< what it does
    std::function<void()> run;
    bool off = false;               ///< cannot be done now
};

/// A line of "Needs your attention".
struct sOfficeAlert {
    EOfficeTone tone = EOfficeTone::INFO;
    Rml::String look;               ///< the class of the tone
    Rml::String icon;
    Rml::String title;              ///< e.g. "Ivy is badly hurt"
    Rml::String detail;             ///< e.g. "Health 22 · The Golden Rose"
    std::vector<sOfficeAction> actions;
};

/// A row of "Your buildings".
struct sOfficeBuilding {
    Rml::String name;
    Rml::String icon;
    Rml::String type;               ///< e.g. "Brothel"
    Rml::String rooms;              ///< e.g. "3 / 20"
    bool active = false;
    int girls = 0;
    int filth = 0;
    int security = 0;
    long profit = 0;
    Rml::String profit_text, profit_tone;
    bool dirty = false;             ///< filthy enough to show it
    bool unsafe = false;            ///< security low enough to show it
    bool danger = false;            ///< something dangerous happened there last week
    bool losing = false;
};

/// What a building earned or cost, with a bar.
struct sOfficeMoney {
    Rml::String label;
    long value = 0;
    Rml::String text;
    int width = 0;                  ///< of the bar, in percent of the largest of all
};

/// The money of the buildings last week.
struct sOfficeFinance {
    long income = 0;
    long expenses = 0;
    long profit = 0;
    long goods = 0;                 ///< the part of the income that is goods for the store, not gold
    std::vector<sOfficeMoney> income_by;        ///< largest first
    std::vector<sOfficeMoney> expenses_by;      ///< largest first
};

/// A line of a card: a label on the left, a value on the right.
struct sOfficeLine {
    Rml::String label;
    Rml::String value;
    Rml::String tone;               ///< the class of the value
    Rml::String tip;
};

/// A card at the right, e.g. the objective or the gangs.
struct sOfficeCard {
    Rml::String kicker;             ///< e.g. "Objective"
    Rml::String icon;
    Rml::String title;              ///< the main fact, e.g. "3 on missions"
    Rml::String title_tone;
    Rml::String subtitle;
    Rml::String tip;                ///< over the title
    Rml::String window, window_tip; ///< the screen that its "Open" opens, if there is one
    std::vector<sOfficeLine> lines;
    int progress = -1;              ///< in percent, or -1 for no bar
    Rml::String progress_text;
    std::vector<sOfficeAction> actions;     ///< buttons at the bottom
};

/// A step of the guide for a new game, e.g. "Hire a gang". It is done when the game shows that the player did it.
struct sOfficeGuideStep {
    Rml::String title;
    Rml::String text;               ///< why, and where to do it
    bool done = false;
    bool now = false;               ///< the first one that is not done
    std::vector<sOfficeAction> actions;
};

/// The name of a key in the title row, e.g. "F4 Slave market".
struct sOfficeKey {
    Rml::String key;
    Rml::String label;
    Rml::String tip;
    std::function<void()> run;
};

struct sOfficeContent {
    Rml::String note;               ///< e.g. "Week 12 · 7 buildings · 39 girls"
    std::vector<sOfficeKey> keys;
    std::vector<sOfficeAlert> alerts;
    std::vector<sOfficeBuilding> buildings;
    sOfficeFinance finance;
    /// The first steps of a new game. If there are any, they are shown instead of "Last week", which is still empty.
    std::vector<sOfficeGuideStep> guide;
    std::vector<sOfficeCard> cards;
};

/*!
 * \brief The office: an overview of the empire.
 * \details What needs the player first (hurt girls, filthy buildings, money lost, free rooms, ...), each with buttons
 * that go where it can be fixed; the buildings with their girls, filth, security and profit; the money of last week;
 * and cards for the objective, the gangs, the dungeon, the player and the town.
 */
class cScreenPlayerOffice : public cRmlScreen
{
public:
    cScreenPlayerOffice();

    void init(bool back) override;
    void process() override;
    /// Shows the woman a guest of the house talks about beside the question in the middle of the screen, see Audience.h.
    void ShowVisitor(const sGirl* girl) override;
    bool ShowsGirl(const sGirl& girl) override { return m_Visitor == &girl; }
    bool IsGirlVisible(const sGirl& girl) override { return ShowsGirl(girl); }

    /// Reads the game again.
    void refresh();

    /// What the office shows now.
    const sOfficeContent& content() const { return m_Content; }
    /// The line of the attention list that Enter acts on: picked with the arrow keys, else the first.
    int current() const { return m_Current; }

private:
    void setup() override;
    void bind(Rml::DataModelConstructor& model);

    void buy_interactions(int num);
    std::vector<long long> signature() const;
    void pick(int alert);
    /// Does what a button does. By value: it may read the game again and replace the buttons.
    static void run(std::function<void()> action) { if (action) action(); }

    sOfficeContent build();
    void build_buildings(sOfficeContent& content);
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

    sOfficeContent m_Content;
    std::vector<long long> m_Signature;
    int m_Current = 0;
    const sGirl* m_Visitor = nullptr;   // whose picture is shown; only for comparing
    // for the document
    bool m_HasVisitor = false;
    int m_GuideDone = 0;
    Rml::String m_Income, m_Expenses, m_Profit, m_ProfitTone, m_MoneyNote, m_Week, m_Total, m_TotalRooms;
};
