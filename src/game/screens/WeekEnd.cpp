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

#include "WeekEnd.h"
#include <vector>
#include "Audience.h"
#include "IGame.h"
#include "InterfaceProcesses.h"
#include "interface/cInterfaceWindow.h"
#include "interface/cWindowManager.h"

namespace {
    void receive(int id) {
        // the office shows the guest beside the talk, and what comes of it
        window_manager().PopToWindow("Player's Office");
        g_Game->audiences().receive(id);
    }

    void play_week(bool save) {
        if (save) AutoSaveGame();
        cWindowManager& wm = window_manager();
        cInterfaceWindow* screen = wm.GetWindow(false);
        if (screen && screen->name() == "Turn Summary") {
            // the report shows the new week
            g_Game->NextWeek();
            screen->init(true);
            return;
        }
        // switch to the report first, so that the events of the new week show up there
        wm.push("Turn Summary");
        g_Game->NextWeek();
    }
}

std::string waiting_guests() {
    std::string text;
    for (const auto& guest : g_Game->audiences().waiting()) {
        text += (text.empty() ? "" : "; ") + audience::cAudiences::title(guest);
    }
    return text;
}

void receive_guests() {
    const auto& guests = g_Game->audiences().waiting();
    if (guests.empty()) return;
    std::vector<int> ids;
    std::vector<std::string> options;
    for (const auto& guest : guests) {
        ids.push_back(guest.Id);
        options.push_back(audience::cAudiences::title(guest));
    }
    options.emplace_back("Not now");
    window_manager().InputChoice("Whom do you receive?", std::move(options), [ids](int choice) {
        if (choice >= 0 && choice < (int)ids.size()) receive(ids[choice]);
    }, {}, (int)ids.size());
}

void end_week() {
    const bool save = !window_manager().IsCtrlHeld();
    const auto& guests = g_Game->audiences().waiting();
    if (guests.empty()) return play_week(save);

    const bool one = guests.size() == 1;
    window_manager().InputChoice(
            (one ? "Somebody still waits in your house: " : std::to_string(guests.size()) + " guests still wait in your house: ") +
            waiting_guests() + ". When the week ends, " + (one ? "this guest leaves" : "they leave") + " without an answer.",
            {one ? "Receive the guest first" : "Receive them first", "End the week anyway", "Back"},
            [save](int choice) {
                if (choice == 1) return play_week(save);
                if (choice != 0) return;
                const auto& now = g_Game->audiences().waiting();
                if (now.size() == 1) receive(now.front().Id);
                else receive_guests();
            }, {}, 2);
}
