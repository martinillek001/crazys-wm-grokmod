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

#ifndef WM_CRMLPAGE_H
#define WM_CRMLPAGE_H

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Variant.h>
#include "interface/cInterfaceObject.h"

class cRmlUi;
class cWindowManager;
struct sTooltipContent;
namespace Rml { class Context; class ElementDocument; class Element; class Event; }

/*!
 * \brief A widget that shows a document of Resources/Interface/Rml, such as the contents of a whole screen.
 *
 * The screen binds its data to the names in the document, says what the buttons do with `OnAction`, and calls
 * `Refresh` when the data has changed. In the document:
 *  - `data-event-click="name(args)"` calls the action `name`, unless the element has the class "disabled". Actions run
 *    after RmlUi is done with the mouse or the key, so that they may open and close windows.
 *  - `tip` and `tip-title` are the text and the title of a tooltip, and `tip-key` is the key shown in it.
 *  - `tab-index: auto` lets Tab stop at an element, and Enter and Space press it then.
 */
class cRmlPage : public cUIWidget {
public:
    struct sAction {
        Rml::VariantList args;
        bool ctrl = false;
        bool shift = false;
        int number(std::size_t index = 0) const { return index < args.size() ? args[index].Get<int>() : -1; }
        std::string text(std::size_t index = 0) const { return index < args.size() ? args[index].Get<Rml::String>() : std::string{}; }
    };
    using action_t = std::function<void(const sAction&)>;
    using bind_t = std::function<void(Rml::DataModelConstructor&)>;

    /// `file` is loaded when it is needed first.
    cRmlPage(cWindowManager& manager, cInterfaceWindow* parent, int id, std::string file);
    ~cRmlPage() override;

    /// Binds the data of the data model "page". Before the first Refresh().
    void OnBind(bind_t bind) { m_Bind = std::move(bind); }
    void OnAction(const std::string& name, action_t action) { m_Actions[name] = std::move(action); }

    /// Shows what has changed in the data.
    void Refresh();
    /// For a page that opens again: no open text field, no focus from the last time.
    void Blur();

    /// Gives the key to the document if it is for a text field or for what Tab has marked.
    bool HandleKey(const sKeyPress& key);
    bool HandleTab(bool backwards);
    void HandleText(const char* text);
    bool IsTyping() const;
    bool GetTooltip(int x, int y, const void*& key, sTooltipContent& content) const;

    /// An element by its id, or nullptr.
    Rml::Element* find(const std::string& id);
    /// The first element that fits a selector such as ".row.selected", or nullptr.
    Rml::Element* query(const std::string& selector);
    /// Where an element is on the screen, in pixels. Empty if it is not shown.
    SDL_Rect area(const std::string& selector);
    /// Whether there is anything at this point of the screen. For a page over something else that takes the mouse too: its
    /// body needs `pointer-events: none`, and what is on it `pointer-events: auto`.
    bool Covers(int x, int y) const;
    /// Scrolls as far as needed to show the element.
    void ScrollTo(const std::string& selector);

    /// Loads a picture that fills an element of the page. Returns the name to use for it in the document, or an empty
    /// string. It stays until it is removed or the page ends.
    std::string AddPicture(const std::string& file, const std::string& selector);
    void RemovePicture(const std::string& name);

private:
    void DrawWidget(const CGraphics& gfx) override;
    void HandleMouseMove(bool over, int x, int y) override;
    bool HandleClick(int x, int y, bool press) override;
    bool HandleMouseWheel(bool down) override;
    /// Runs the actions that RmlUi has asked for, and turns text input on or off.
    void Settle();
    void Open();

    cWindowManager& m_Manager;
    std::shared_ptr<cRmlUi> m_Rml;
    std::string m_File;
    bind_t m_Bind;
    std::map<std::string, action_t> m_Actions;
    std::vector<std::pair<std::string, sAction>> m_Waiting;
    Rml::Context* m_Context = nullptr;
    Rml::ElementDocument* m_Document = nullptr;
    Rml::DataModelHandle m_Model;
    std::vector<std::string> m_Pictures;
    bool m_Typing = false;
};

#endif
