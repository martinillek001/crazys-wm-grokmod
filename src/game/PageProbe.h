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

#ifndef WM_PAGEPROBE_H
#define WM_PAGEPROBE_H

// Looks at a screen that is an RmlUi document and clicks on it, for tests. What to look at is said with selectors such
// as "#release" or "#row-0 .name".

#include "doctest.h"
#include <string>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementText.h>
#include <SDL3/SDL.h>
#include "interface/cWindowManager.h"
#include "InterfaceProcesses.h"
#include "widgets/cRmlPage.h"

namespace test_game {
    class cPageProbe {
    public:
        explicit cPageProbe(cRmlPage& page) : m_Page(page) {}

        SDL_Rect area(const std::string& what) { return m_Page.area(what); }
        bool shown(const std::string& what) { return area(what).w > 0; }
        bool has_class(const std::string& what, const char* name) { return element(what)->IsClassSet(name); }
        bool disabled(const std::string& what) { return has_class(what, "disabled"); }
        std::string tip(const std::string& what) { return element(what)->GetAttribute<Rml::String>("tip", ""); }
        /// The text of an element, without the parts that are not shown.
        std::string text(const std::string& what) { return text_of(m_Page.query(what)); }

        void click(const std::string& what, int times = 1) {
            CAPTURE(what);
            m_Page.ScrollTo(what);
            const SDL_Rect at = area(what);
            REQUIRE(at.w > 0);
            const int x = at.x + at.w / 2, y = at.y + at.h / 2;
            window_manager().UpdateMouseMovement(x, y);
            for (int i = 0; i < times; ++i) {
                window_manager().OnMouseClick(x, y, true);
                window_manager().OnMouseClick(x, y, false);
            }
            window_manager().UpdateCurrent();
        }

    private:
        Rml::Element* element(const std::string& what) {
            auto* found = m_Page.query(what);
            REQUIRE_MESSAGE(found, what);
            return found;
        }
        static std::string text_of(Rml::Element* element) {
            if (!element || !element->IsVisible()) return "";
            if (auto* words = rmlui_dynamic_cast<Rml::ElementText*>(element)) return words->GetText();
            std::string all;
            for (int i = 0; i < element->GetNumChildren(); ++i) all += text_of(element->GetChild(i));
            return all;
        }
        cRmlPage& m_Page;
    };
}

#endif
