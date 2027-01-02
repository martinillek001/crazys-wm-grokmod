/*
 * Copyright 2019-2026, The Pink Petal Development Team.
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

#ifndef WM_CSETTINGSPAGE_H
#define WM_CSETTINGSPAGE_H

#include <string>
#include <vector>
#include "cRmlScreen.h"

/*!
 * \brief A page of settings in groups: the rules of a game, or what belongs to this computer.
 *
 * The groups are on the left. A search looks through all of them. A change is kept here until the player saves it.
 */
class cSettingsPage : public cRmlScreen {
public:
    enum class EKind { SWITCH, NUMBER, CHOICE, TEXT };
    struct sOption { std::string value, name, note; };      // options with notes are below the name, others beside it
    /// A setting. Its values are texts here: "1" or "0" for a switch, "12.5" for a number.
    struct sSetting {
        std::string key, group, name, text;
        EKind kind = EKind::SWITCH;
        std::string value;
        std::string normal = {};        ///< what it is unless the player changes it, or nothing if that is not known
        std::string unit = {};
        double min = 0, max = 0, step = 1;
        bool slider = false;            ///< for numbers from 0 to 100
        bool whole = true;              ///< only whole numbers
        std::vector<sOption> options = {};
        bool off = false;               ///< it does not matter now
        std::string before = {};        ///< what was saved last
    };
    struct sGroup { std::string key, name, text; };

    void init(bool back) override;

    const std::vector<sSetting>& settings() const { return m_Settings; }
    const sSetting& setting(const std::string& key) const { return m_Settings.at(find(key)); }
    /// How many settings have a value that is not saved.
    int num_unsaved() const;
    /// "12.5", without zeros at the end.
    static std::string number_text(double value);

protected:
    explicit cSettingsPage(const char* name);

    virtual std::string title() const = 0;
    virtual std::vector<sGroup> groups() const = 0;
    /// The settings as they are saved, in the order in which they are shown.
    virtual std::vector<sSetting> read() = 0;
    virtual void save() = 0;
    /// After the player has changed a setting: what follows from it.
    virtual void changed(const sSetting& setting) {}
    /// What the button for ready-made settings says. Without a text there is no button.
    virtual std::string load_label() const { return ""; }
    virtual void load_ready_made() {}

    sSetting& mine(const std::string& key) { return m_Settings.at(find(key)); }
    void refresh();
    /// Said below the settings, e.g. what was loaded.
    std::string m_Note;

private:
    struct sNavRow { Rml::String name, info; bool on = false, changed = false; };
    struct sChoice { Rml::String name, note; bool on = false; };
    struct sRow {
        int id = -1;
        Rml::String heading, name, text, kind, value, unit, normal;
        bool on = false, changed = false, off = false, slider = false, wide = false;
        std::vector<sChoice> options;
    };
    /// What the document shows; the names are the same there.
    struct sView {
        bool bare = false;              ///< without the HUD bar
        Rml::String title, search, group, about, note, load;
        std::vector<sNavRow> nav;
        std::vector<sRow> rows;
        int unsaved = 0;
    };

    void setup() override;
    std::string backdrop() const override { return HasHud() ? "" : "menu_soft"; }
    void bind(Rml::DataModelConstructor& model);
    std::size_t find(const std::string& key) const;
    bool valid(int id, EKind kind) const;
    void read_all();
    void set(int id, std::string value);
    void type(int id, const std::string& text);
    void leave_field(int id);
    void add(int id, double steps);
    void leave();

    std::vector<sSetting> m_Settings;
    std::vector<sGroup> m_Groups;
    int m_Group = 0;
    int m_Typing = -1;                  // the setting whose field shows what the player types, not its value
    std::string m_Typed;
    sView m_View;
};

#endif
