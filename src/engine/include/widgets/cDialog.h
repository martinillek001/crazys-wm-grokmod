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

#ifndef WM_CDIALOG_H
#define WM_CDIALOG_H

#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "interface/cInterfaceObject.h"
#include "interface/sDialogPicture.h"

class cInterfaceWindow;
class cRmlUi;
class cWindowManager;

/// What a dialog says and asks.
struct sDialog {
    enum EKind {
        MESSAGE,    // something to read
        CHOICE,     // one of several options
        TEXT,       // a text to type in
        NUMBER,     // a whole number to type in
        CONFIRM     // yes or no; only yes is an answer
    };
    EKind kind = MESSAGE;
    std::string title;      // where it is asked, or whom it is about
    std::string before;     // what was said just before, for context
    std::string text;
    std::string question;   // below the text, above the options
    int color = 0;          // COLOR_NEUTRAL, COLOR_WARNING, ...
    std::vector<std::string> options;
    int way_back = -1;      // the option that Esc takes, if any
    std::string value;      // what the text field starts with
    std::string yes = "OK"; // the button that answers
    bool danger = false;    // a yes cannot be taken back
    sDialogPicture picture;
    bool follows = false;   // right after another dialog
};

/*!
 * \brief A dialog window: a message, a choice, or a question with a text field. It is laid out and drawn by RmlUi, see
 * Resources/Interface/Rml.
 *
 * The window manager makes them, see cWindowManager::PushMessage, InputChoice, InputInteger, InputString and
 * InputConfirm.
 */
class cDialog : public cUIWidget {
public:
    /// The number of the option that was chosen (0 for the other kinds), and the text that was typed in.
    using answer_t = std::function<void(int option, const std::string& value)>;

    cDialog(cWindowManager& manager, cInterfaceWindow* parent, sDialog dialog, answer_t on_answer);
    ~cDialog() override;

    const sDialog& content() const { return m_Dialog; }
    /// A message or a choice is at the left of the screen, not at the right.
    bool IsLeft() const;
    /// The option or button that Enter takes, or -1.
    int marked() const;
    /// Sets what is in the text field.
    void SetValue(const std::string& value);
    /// Answers as if the player had chosen `option`, or confirmed what is in the text field.
    void Answer(int option = 0);
    /// Closes the dialog without an answer.
    void Cancel();
    /// Where the elements of a CSS selector are on the screen, in the order of the document; for the tests.
    std::vector<SDL_Rect> Find(const std::string& selector);

    bool IsOver(int x, int y) const override { return true; }
    /// Tab marks the next option or button.
    bool OnTab(bool backwards);
private:
    struct sView;

    void DrawWidget(const CGraphics& gfx) override;
    void HandleMouseMove(bool over, int x, int y) override;
    bool HandleClick(int x, int y, bool press) override;
    bool HandleKeyPress(sKeyPress key) override;
    bool HandleMouseWheel(bool down) override;
    void HandleTextInput(const char* text) override;

    /// Loads the window when it is needed for the first time: a dialog may wait behind others for a while.
    sView& view();
    void mark(int index);
    int num_marks() const;
    /// Makes room for what does not fit on the screen: a lower picture, and a list of answers that scrolls.
    void Fit();
    /// Scrolls a long text on by a page, or closes the message if it was read to the end.
    void Advance();
    /// Does what the player clicked on.
    void Settle();

    cWindowManager& m_Manager;
    sDialog m_Dialog;
    answer_t m_OnAnswer;
    std::shared_ptr<cRmlUi> m_Rml;
    std::unique_ptr<sView> m_View;
};

#endif
