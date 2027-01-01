/*
* Copyright 2009, 2010, The Pink Petal Development Team.
* The Pink Petal Devloment Team are defined as the game's coders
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
#ifndef __CWINDOWMANAGER_H
#define __CWINDOWMANAGER_H

#include "interface/KeyPress.h"
#include <stack>
#include <vector>
#include <memory>
#include <functional>
#include <map>
#include <mutex>
#include <thread>
#include <cstdint>
#include "interface/fwd.hpp"
#include "interface/cTooltip.h"
#include "interface/cToast.h"
#include "interface/sDialogPicture.h"

class cModalWindow;
class cDialog;
class cRmlUi;
struct sDialog;
class cUIKit;
class cBuilding;
class sGirl;

/*!
 * \brief Manages the game's ui by handling the windows that are show.
 */
class cWindowManager
{
public:
    cWindowManager(CGraphics*, std::unique_ptr<cTheme> theme);
    ~cWindowManager();

    void add_window(std::shared_ptr<cInterfaceWindow> win);
    /// There is a window of this name, so that push() can open it.
    bool HasWindow(const std::string& name) const { return windows.count(name) != 0; }

    // navigation
    void push(const std::string& window_name);
    /// replaces the top window with a new window. Differs from push/pop in that the window in the lower layer will never
    /// be initialized.
    void replace(const std::string& window_name);

    // remove function from the stack
    void Pop();
    void PopAll();

    void PopToWindow(const std::string& window_name);

    void UpdateCurrent();
    // user interaction
    // this function is called when a key is pressed
    void OnKeyEvent(sKeyPress key, bool down);
    void UpdateMouseMovement(int x, int y);
    /// The mouse left the game window, so no tooltip should show.
    void OnMouseLeave();
    void OnMouseClick(int x, int y, bool down);
    void OnMouseWheel(int x, int y, bool mouseWheelDown = false);
    void OnTextInput(const char* text);
    // Enable and/or disable text input. Internally, this counts the number of enables, and only
    // disables text input if there is no UI element left that requests it.
    void EnableTextInput();
    void DisableTextInput();

    cInterfaceWindow* GetWindow(bool allow_model=true);
    void Draw();

    CGraphics& GetGraphics();
    const cTheme& GetTheme() const;
    /// For changing the layout area while a screen is loaded (see cTheme::set_layout_area).
    cTheme& EditTheme();

    // HUD
    /// Sets the window that is drawn as the HUD bar above every window that has HasHud() set, and loads it.
    void SetHud(std::shared_ptr<cInterfaceWindow> hud);
    cInterfaceWindow* GetHud() const { return m_Hud.get(); }
    /// The HUD is drawn: the screen at the bottom of the visible windows has it.
    bool IsHudShown() const;
    /// The HUD is drawn and takes input: no dialog or menu is open above its screen.
    bool IsHudActive() const;
    /// The images of the new interface (panels, tooltips, toasts), loaded when first needed.
    cUIKit& GetUIKit();

    // tooltips
    /// Milliseconds the mouse has to rest on a widget before its tooltip shows.
    void SetTooltipDelay(std::uint32_t delay_ms);
    /// The tooltip for the widget under the mouse if it is due to show now, otherwise an empty one.
    sTooltipContent GetVisibleTooltip();

    // keyboard focus
    /// True after Tab, until the mouse is clicked or another window opens. Enter and Space only press the focused
    /// button while its ring can be seen.
    bool IsFocusRingVisible() const { return m_FocusVisible; }

    cBuilding* GetActiveBuilding() const;
    void SetActiveBuilding(cBuilding*);

    // dialogs (see cDialog). Those that are opened while another one is open wait behind it.
    /// Asks for a whole number. Like InputString and InputConfirm, it only calls back if the player does not cancel, and
    /// after the dialog is gone.
    void InputInteger(std::function<void(int)> callback, int def_value, std::string prompt = {});
    /// `yes` is what the button says; `danger` if it cannot be taken back.
    void InputConfirm(std::function<void()> callback, std::string question = {}, std::string yes = {}, bool danger = false);
    void InputString(std::function<void(const std::string&)> callback, std::string def_value,
                     std::string prompt);
    /// "(500 gold)" at the end of an option is shown as its price.
    /// Esc takes the option `way_back`, if there is one.
    void InputChoice(std::string question, std::vector<std::string> options, std::function<void(int)> callback,
                     sDialogPicture picture = {}, int way_back = -1);
    /// The dialog that waits for the player, or nullptr.
    cDialog* GetDialog() const;

    // For the dialogs: how they end.
    /// How wide the words of the current story are, in dp.
    float GetStoryWidth() const { return m_StoryWidth; }
    void SetStoryWidth(float width) { m_StoryWidth = width; }
    void AnswerDialog(std::string line, const std::function<void()>& callback);
    void CloseDialog(const cDialog& dialog);

    /// RmlUi with the fonts and the renderer of the game, set up when first needed.
    std::shared_ptr<cRmlUi> GetRmlUi();

    // message box
    // Messages and toasts may come from another thread, e.g. while a game is loaded in the background. They wait then
    // until the next UpdateCurrent(), because only the main thread may touch the windows.
    void PushMessage(std::string text, int color, std::function<void()> cb = {}, sDialogPicture picture = {});
    void PushError(std::string text);

    // toasts: short messages in the bottom right corner that do not block the game
    void PushToast(EToastKind kind, std::string title, std::string text = {});
    /// A message as a toast: its first line becomes the title. `color` is one of the message box colours.
    void PushNotice(const std::string& message, int color);
    /// The toasts that are on the screen, oldest first.
    std::vector<sToast> GetVisibleToasts() const;
    /// Every toast also goes into this log, so that it can be read again later (the HUD's bell).
    const cToastLog& GetToastLog() const { return m_ToastLog; }
    void MarkToastsRead() { m_ToastLog.MarkRead(); }
    /// Takes the toasts off the screen, e.g. because the player reads them in the log. The log keeps them.
    void DismissToasts();
    /// Empties the log, e.g. when another game starts.
    void ClearToastLog() { m_ToastLog.Clear(); }
    /// Tells when a toast came, e.g. "Week 3", for the log. Without it, entries have no stamp.
    void SetToastStamp(std::function<std::string()> stamp) { m_ToastStamp = std::move(stamp); }

    std::shared_ptr<cModalWindow> GetModalWindow();

    // girl selection
    std::shared_ptr<sGirl> GetActiveGirl() const;
    void AddToCycleList(std::shared_ptr<sGirl> girl);
    void ResetCycleList();
    void CycleGirlsForward();
    void CycleGirlsBackward();
    bool RemoveActiveGirlFromCycle();

    // key state functions
    bool IsCtrlHeld() const;
    bool IsShiftHeld() const;
private:
    // what other threads want to show; the main thread does it in UpdateCurrent()
    const std::thread::id m_MainThread = std::this_thread::get_id();
    std::mutex m_PostponedMutex;
    std::vector<std::function<void()>> m_Postponed;
    /// Called from another thread, this keeps `action` for the main thread and returns true.
    bool PostponeToMainThread(std::function<void()> action);
    void RunPostponed();

    void PushDialog(sDialog dialog, std::function<void(int, const std::string&)> on_answer);
    /// The message that is just being closed, so that the next dialog can still show it.
    std::string m_LastLine;
    float m_StoryWidth = 0;
    std::shared_ptr<cRmlUi> m_RmlUi;

    // normal windows
    std::vector<std::shared_ptr<cInterfaceWindow>> m_WindowStack;

    // map of known window names
    std::map<std::string, std::shared_ptr<cInterfaceWindow>> windows;

    // the currently selected building
    cBuilding* m_ActiveBuilding = nullptr;

    // the active girl list.
    std::vector<std::shared_ptr<sGirl>> m_GirlCycleList;
    int m_SelectedGirlIndex;

    // pointer to the graphics engine
    CGraphics* m_GFX;

    // The theme folder. This is where all xml screens will be loaded from
    std::unique_ptr<cTheme> m_Theme;

    // counter to allow recursive enabling/disabling of text input
    int m_TextInputEnabled = 0;

    // keep track of the state of control keys
    bool m_IsCtrlHeld = false;
    bool m_IsShiftHeld = false;

    // the last known mouse position; negative if the mouse is outside of the window
    int m_MouseX = -1;
    int m_MouseY = -1;

    // tooltips
    std::unique_ptr<cUIKit> m_UIKit;
    std::unique_ptr<cTooltipView> m_TooltipView;
    cTooltipTimer m_TooltipTimer;
    void DrawTooltip();

    // toasts
    cToastQueue m_Toasts;
    cToastLog m_ToastLog;
    std::function<std::string()> m_ToastStamp;
    std::unique_ptr<cToastView> m_ToastView;
    /// A dialog is where the toasts would be.
    bool IsBottomTaken() const;
    std::vector<SDL_Rect> m_ToastRects;     // where the toasts were drawn last
    bool m_ClickOnToast = false;            // a click that started on a toast also ends there
    int ToastAt(int x, int y) const;
    void DrawToasts();

    // HUD
    std::shared_ptr<cInterfaceWindow> m_Hud;
    bool m_ClickOnHud = false;              // a click that started on the HUD also ends there
    /// The bottom of the windows that are drawn: the last window that is not transparent.
    cInterfaceWindow* BaseWindow() const;
    bool HudTakesMouseAt(int x, int y) const;

    // keyboard focus
    bool m_FocusVisible = false;
    bool HandleFocusKey(const sKeyPress& key);
    void DrawFocusRing();
};


#endif
