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
#include <functional>
#include <stdexcept>
#include <tinyxml2.h>
#include "Revision.h"
#include "CLog.h"

namespace save_format {
namespace {
    /// The major version that WhoreMaster 7.2.2 and Velvet Crown before 1.0 wrote; their saves have no format number.
    constexpr int LEGACY_MAJOR_VERSION = 7;

    /// One step of the converter: turns a save of format N into format N + 1 and notes what the player should know.
    using step_fn = std::function<void(tinyxml2::XMLElement& root, std::vector<std::string>& notes)>;

    /// 0 -> 1: Velvet Crown 1.0. The data of the game did not change; the save only gets its format number, and the
    /// version attributes are written anew at the next save.
    void to_velvet_crown_1_0(tinyxml2::XMLElement&, std::vector<std::string>&) {
    }

    /// The steps, in order: STEPS[n] turns format n into format n + 1. Add a step whenever CURRENT is raised.
    const std::vector<step_fn>& steps() {
        static const std::vector<step_fn> list = {
                to_velvet_crown_1_0,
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
