/*
 * Copyright 2009, 2010, The Pink Petal Development Team.
 * The Pink Petal Devloment Team are defined as the game's coders
 * who meet on http://pinkpetal.org     // old site: http://pinkpetal .co.cc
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

#ifndef WM_ILISTBOX_H
#define WM_ILISTBOX_H

#include <functional>
#include <string>
#include <vector>
#include "interface/cInterfaceObject.h"
#include "interface/sColor.h"
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_rect.h>

class FormattedCellData;

class IListBox : public cUIWidget
{
public:
    // callbacks / hotkeys
    virtual void SetSelectionCallback(std::function<void(int)>) = 0;
    virtual void SetDoubleClickCallback(std::function<void(int)>) = 0;
    virtual void SetArrowHotKeys(SDL_Keycode up, SDL_Keycode down) = 0;

    // Cells that open a picker, e.g. the day and night job of a girl
    /// Makes the cells of `column` look like a drop-down (a chevron, a box under the mouse) and report clicks.
    virtual void SetColumnPicker(const std::string& column, bool picker) = 0;
    /// Called with the row's id and the column when a cell of a picker column is clicked, after the row was
    /// selected. A click on a row that is already selected keeps the other selected rows, so that one picker can
    /// change all of them.
    virtual void SetCellClickCallback(std::function<void(int id, const std::string& column)> callback) = 0;
    /// The picker column that the keyboard works on. Its cells are outlined in the selected rows.
    virtual void SetActiveColumn(const std::string& column) = 0;
    virtual const std::string& GetActiveColumn() const = 0;
    /// A short label on a coloured square before the text of a picker cell, e.g. how well a girl does a job.
    struct sCellBadge {
        std::string text;
        sColor color{0, 0, 0};
    };
    using badge_provider_t = std::function<bool(int id, const std::string& column, sCellBadge& badge)>;
    virtual void SetCellBadgeProvider(badge_provider_t provider) = 0;
    /// Where the cell is on the screen; w and h are 0 if the row is not in view or the column does not exist.
    virtual SDL_Rect GetCellRect(int id, const std::string& column) const = 0;
    /// The row under the mouse (its id), or -1.
    virtual int HoveredRow() const = 0;

    // Content
    virtual void Clear() = 0;

    /// Given a query function that maps column names to cell data, this function
    /// adds a new row to the table.
    virtual void AddRow(int id, const std::function<FormattedCellData(const std::string&)>& query, int color) = 0;

    /// Given a query function that maps column names to cell data, this function
    /// updates a row in the table.
    virtual void UpdateRow(int id, const std::function<FormattedCellData(const std::string&)>& query, int color) = 0;

    /// Add row for any T* that has a GetDetail function
    template<class T>
    void AddRow(int id, const T* source, int color) {
        return AddRow(id, [source](const std::string& column){ return source->GetDetail(column); }, color);
    };

    /// Update row for any T* that has a GetDetail function
    template<class T>
    void UpdateRow(int id, const T* source, int color) {
        return UpdateRow(id, [source](const std::string& column){ return source->GetDetail(column); }, color);
    };

    // Generic Queries
    /// Returns the total number of items in the list box
    virtual int NumItems() const = 0;

    /// Creates a vector that contains the names of all the columns
    virtual std::vector<std::string> GetColumnNames() const = 0;

    // Scrolling
    /// Gets the index of the item that is at the top of the list box.
    virtual int GetTopPosition() const = 0;
    /// Sets the index of the item that is at the top of the list box.
    virtual void SetTopPosition(int pos) = 0;

    // Selection
    /// This function can only be used for single-selection ListBox elements, and will throw a logic error otherwise.
    /// If no element is selected, -1 is returned.
    virtual int GetSelectedID() const = 0;

    /// This function can only be used for single-selection ListBox elements, and will throw a logic error otherwise.
    /// If no element is selected, -1 is returned.
    virtual int GetSelectedIndex() const = 0;

    /// Sets the selected element based on its index in the list box.
    /// If trigger is true, then a `selection_change` event is triggered.
    /// If deselect is true, then all other elements will be deselected.
    virtual void SetSelectedIndex(int index, bool trigger, bool deselect) = 0;

    /// Sets the selected element based on its index in the list box.
    /// If trigger is true, then a `selection_change` event is triggered.
    /// If deselect is true, then all other elements will be deselected.
    virtual void SetSelectedID(int id, bool trigger, bool deselect) = 0;

    /// Returns the number of selected elements.
    virtual int NumSelectedElements() const = 0;

    /// Calls handler for each index that is selected. Returns the number of selected elements.
    /// Don't add or remove any rows from the ListBox in the handler!
    virtual int HandleSelectedIndices(std::function<void(int)> handler) = 0;

protected:
    using cUIWidget::cUIWidget;
};

#endif //WM_ILISTBOX_H
