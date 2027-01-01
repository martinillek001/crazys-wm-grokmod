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
#ifndef __CINTERFACEWINDOW_H
#define __CINTERFACEWINDOW_H

#include "interface/cInterfaceObject.h"
#include "interface/constants.h"
#include "TableCells.h"
#include <vector>
#include <functional>
#include <map>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_video.h>
#include "interface/cSurface.h"
#include <stack>

class IListBox;
class cImageItem;
class cButton;
class cEditBox;
class cTextItem;
class cListBox;
class cCheckBox;
class cScrollBar;
class cSlider;
class cWindowManager;
class sGirl;
class cBuilding;
struct sTooltipContent;

namespace tinyxml2 {
    class XMLElement;
}

/// The order in which Tab visits widgets: rows from top to bottom, and left to right within a row. A widget is in the
/// row of the topmost widget of that row if its top edge is less than half the height of that widget below it.
std::vector<std::size_t> reading_order(const std::vector<SDL_Rect>& rects);

class cInterfaceWindow : public cInterfaceObject
{
public:
    explicit cInterfaceWindow(std::string name);
    ~cInterfaceWindow() override;

    const std::string& name() const { return m_Name; }
    /// sets the name of this window. only valid before it has been registered with the window manager
    void set_name(std::string new_name);

    void CreateWindow(int x, int y, int width, int height, int BorderSize);    // and color options latter
    virtual void UpdateWindow(int x, int y);
    virtual void MouseClick(int x, int y, bool down);
    virtual void MouseWheel(int x, int y, bool down = false);
    virtual void TextInput(const char* text);
    void Draw(const CGraphics& gfx) override;
    /// TODO make this non-virtual
    virtual void OnKeyPress(sKeyPress keysym);
    /// Whether the last call of OnKeyPress found a key callback or widget for the key. Screens that override
    /// OnKeyPress and handle a key themselves without calling the base version leave it false.
    bool WasKeyHandled() const { return m_KeyHandled; }
    void ResetKeyHandled() { m_KeyHandled = false; }
protected:
    /// For screens that handle a key in their own OnKeyPress: the key does not go on to the HUD.
    void MarkKeyHandled() { m_KeyHandled = true; }
    /// Does what the window itself does on this key; false if that is nothing.
    bool HandleKeyCallback(sKeyPress keysym);
public:

    /// Whether the HUD bar is shown above this window. Such a window is laid out below the bar. Set before loading.
    bool HasHud() const { return m_HasHud; }
    void SetHasHud(bool has_hud) { m_HasHud = has_hud; }

    /// For a window that is shown together with another one (the HUD): whether it takes the mouse at (x, y)
    /// instead of the window below. While it captures input (e.g. an open drop-down), it takes the mouse
    /// everywhere and gets the keys first.
    virtual bool WantsMouseAt(int x, int y) const { return false; }
    virtual bool IsCapturingInput() const { return false; }

    /// A tooltip for something that the window draws itself rather than as a widget, such as a building on the town
    /// map. Only asked where no widget has a tooltip. `key` names the thing under the mouse, so that the tooltip waits
    /// again when the mouse moves to another one. Returns false if there is nothing at (x, y).
    virtual bool GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const { return false; }

    /// For a window where Tab goes through things that it draws itself, such as the buildings on the town map,
    /// instead of moving the focus between its widgets. Returns true if it used the key.
    virtual bool OnTabKey(bool backwards) { return false; }

    void Reset();

    void HideWidget(int id, bool hide);
    void DisableWidget(int id, bool disable);
    void DisableWidget(int id){ DisableWidget(id, true);}
    void EnableWidget(int id){ DisableWidget(id, false);}
    bool HasFocus(int id);
    void AddWidget(std::unique_ptr<cUIWidget> widget);

    cUIWidget* GetWidget(int id);
    std::size_t NumWidgets() const;

    // Tooltips
    /// Sets the tooltip of widget `id`. Does nothing if there is no such widget.
    void SetWidgetTooltip(int id, std::string title, std::string body = {});
    /// The topmost visible widget at (x, y) that has a tooltip, or nullptr.
    const cUIWidget* GetTooltipWidgetAt(int x, int y) const;

    // Buttons
    int AddButton(const std::string& OffImage, const std::string& DisabledImage, const std::string& OnImage,
                  int x, int y, int width, int height);
    void SetButtonCallback(int id, std::function<void()>);
    void SetButtonNavigation(int id, std::string target, bool replace = true);
    void SetButtonHotKey(int id, SDL_Keycode key);
    cButton* GetButton(int id);

    // Images
    int AddImage(const std::string& dir, const std::string& filename, int x, int y, int width, int height, int min_width, int min_height);
    void SetImage(int id, std::string image);
    void SetImage(int id, const std::string& dir, const std::string& image);
    cImageItem* GetImage(int id);

    // List Boxes
    void AddToListBox(int listBoxID, int dataID, std::string data, int color = COLOR_NEUTRAL);
    void AddToListBox(int listBoxID, int dataID, CellData value, std::string formatted, int color = COLOR_NEUTRAL);
    void AddToListBox(int listBoxID, int dataID, std::vector<FormattedCellData> data, int color = COLOR_NEUTRAL);

    int GetSelectedItemFromList(int listBoxID);
    std::string GetSelectedTextFromList(int listBoxID); // MYR: For new message summary display in InterfaceProcesses.cpp
    int GetLastSelectedItemFromList(int listBoxID);

    void ForAllSelectedItems(int id, std::function<void(int)> handler);

    void SetSelectedItemInList(int listBoxID, int itemID, bool ev = true, bool DeselectOthers = true);
    void SetSelectedItemText(int listBoxID, int itemID, std::string data);
    void ClearListBox(int ID);
    int ArrowDownListBox(int ID);
    int ArrowUpListBox(int ID);
    bool IsMultiSelected(int ID);    // returns true if list has more than one item selected
    IListBox* GetListBox(int listBoxID);
    cListBox* GetCListBox(int listBoxID);
    void SetListBoxSelectionCallback(int id, std::function<void(int)>);
    void SetListBoxDoubleClickCallback(int id, std::function<void(int)>);
    void SetListBoxHotKeys(int id, SDL_Keycode up, SDL_Keycode down);
    void SetSelectedItemColumnText(int listBoxID, int itemID, std::string data, const std::string& column);
    void SortColumns(int listBoxID, const std::vector<std::string>& column_name);
    void SortListItems(int listBoxID, std::string column_name, bool Desc = false);
    void SetSelectedItemTextColor(int listBoxID, int itemID, const sColor& color);

    cScrollBar* AddScrollBar(int x, int y, int width, int height, int visibleitems);

    // Edit Boxes
    void AddEditBox(int & ID, int x, int y, int width, int height, int BorderSize, int FontSize = 16);
    std::string GetEditBoxText(int ID);
    void SetEditBoxText(int ID, std::string text);
    cEditBox* GetEditBox(int id);
    void SetEditBoxCallback(int id, std::function<void(const std::string&)>);

    // Text Items
    void EditTextItem(std::string text, int ID, bool as_table=false);
    void AddTextItem(int & ID, int x, int y, int width, int height, std::string text, int size = 16, bool force_scrollbar = false, int red = -1, int green = -1, int blue = -1);

    cTextItem* GetTextItem(int id);

    void AddSlider(int & ID, int x, int y, int width, int min = 0, int max = 100, int increment = 5, int value = 0, bool live_update = true);
    int SliderRange(int ID, int min, int max, int value, int increment);  // set min and max values; returns slider value
    int SliderValue(int ID);  // get slider value
    int SliderValue(int ID, int value);  // set slider value, get result (might be different than requested due to out-of-bounds or whatever)
    void SliderMarker(int ID, int value); // set value for a visual "marker" to be shown at, to denote a default or target value or similar
    void SliderMarkerOff(int ID);         // stop showing the marker
    void SetSliderCallback(int id, std::function<void(int)>);
    void SetSliderHotKeys(int id, SDL_Keycode increase, SDL_Keycode decrease);
    cSlider* GetSlider(int ID);

    // Check Boxes
    void AddCheckbox(int & ID, int x, int y, int width, int height, std::string text, int size = 16, bool leftorright = false);
    bool IsCheckboxOn(int ID);
    void SetCheckBox(int ID, bool on);
    void SetCheckBoxCallback(int id, std::function<void(bool)>);
    cCheckBox* GetCheckBox(int id);

    cListBox* AddListBox( int x, int y, int width, int height, int BorderSize, bool enableEvents, bool MultiSelect = false, bool ShowHeaders = false, bool HeaderDiv = true, bool HeaderSort = true, int fontsize = 10, int rowheight = 20);
    int GetListBoxSize(int ID);

    /// Gives the focus to the next list, text field or slider, as screens expect when they open.
    void Focused();
    bool SetFocusTo(cUIWidget* widget);
    /// Moves the keyboard focus to the next (or previous) visible, enabled widget that can take it, in reading order.
    void TabFocus(bool backwards = false);
    cUIWidget* GetFocusedWidget() const { return m_KeyboardFocusWidget; }
    /// Removes the focus from a widget that only gets it from the keyboard (see cUIWidget::IsKeyboardOnlyFocus).
    void ClearKeyboardOnlyFocus();

    void update();
    virtual void process() = 0;
    virtual void init(bool back) {};
    virtual bool IsTransparent() const { return false; }

    void AddKeyCallback(SDL_Keycode key, std::function<void()> callback);

    void push_message(std::string text, int color);
    void push_error(std::string text);
    /// Short feedback that needs no answer, shown as a toast. The first line is the title.
    void push_notice(const std::string& text, int color);

    // initialize the window
    virtual void load(cWindowManager* root);

    CGraphics& GetGraphics();

protected:
    std::vector<std::unique_ptr<cUIWidget>> m_Widgets;
    cUIWidget* m_KeyboardFocusWidget = nullptr;

    std::map<SDL_Keycode, std::function<void()>> m_KeyCallbacks;

    // the windows properties
    cSurface m_Background;
    cSurface m_Border;
    int m_BorderSize;


    // For interacting with the window manager
    cWindowManager& window_manager() const;
    void push_window(const std::string& name) const;
    void replace_window(const std::string& name) const;
    void pop_window() const;
    void pop_to_window(const std::string& target) const;

    bool is_ctrl_held() const;

    // input handling
    void input_integer(std::function<void(int)> callback, int def_value=0, std::string prompt={});
    void input_confirm(std::function<void()> callback, std::string question={}, std::string yes={}, bool danger=false);
    void input_string(std::function<void(const std::string&)> callback, std::string def_value={}, std::string prompt={});
    void input_choice(std::string question, std::vector<std::string> options, std::function<void(int)> callback);
private:
    cWindowManager* m_WindowManager = nullptr;
    bool m_KeyHandled = false;
    bool m_HasHud = false;

    std::string m_Name;     // name of the window
};

class cModalWindow : public cInterfaceWindow {
public:
    cModalWindow();
    bool IsTransparent() const override { return true; }
    void process() override;
    void Draw(const CGraphics& gfx) override;
    /// Only the dialog on top gets the keys and the mouse. Those behind it are not drawn yet, and must not be answered.
    void MouseClick(int x, int y, bool down) override;
    void MouseWheel(int x, int y, bool down) override;
    void OnKeyPress(sKeyPress keysym) override;
    void UpdateWindow(int x, int y) override;
    void TextInput(const char* text) override;
    bool OnTabKey(bool backwards) override;
    /// The first dialog that has not been answered yet, or nullptr.
    cUIWidget* GetTop() const;
    bool Contains(const cUIWidget& widget) const;
private:
    void on_top(const std::function<bool(cUIWidget&)>& handle);
};

#endif
