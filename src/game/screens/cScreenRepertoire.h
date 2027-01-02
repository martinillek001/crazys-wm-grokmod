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
#ifndef WM_CSCREENREPERTOIRE_H
#define WM_CSCREENREPERTOIRE_H

#include <string>
#include <utility>
#include <vector>
#include "Theatre.h"
#include "cRmlScreen.h"

struct sTheatre;
struct sGirl;

/// The repertoire of the theatre. On the left the hall and the patrons; at the top the play now playing, the play in
/// rehearsal and the plays on offer. Below them is what the chosen one of the three is about: the cast of the play and
/// the actresses who can be cast in it, or the offers and what the town would make of them.
class cScreenRepertoire : public cRmlScreen {
public:
    enum EShown { CURRENT = 0, NEXT, OFFERS };

    cScreenRepertoire();
    void init(bool back) override;

    EShown shown() const { return m_Shown; }
    /// The chosen role (the understudy comes after the last one) and the chosen offer; -1 for none.
    int role() const { return m_Role; }
    int offer() const { return m_Offer; }

private:
    struct sFact { Rml::String label, value, tone, tip; };
    struct sCard { Rml::String head, title, kind, bar_text, note, note_tone; int bar = -1; bool any = false, on = false, next = false; std::vector<sFact> facts; };
    struct sPatronRow { Rml::String name, wants, mood, tone, gift; int attitude = 0; };
    /// A role of the play with its actress, or an actress.
    struct sRow { Rml::String role, name, letters, rating, learning, refuse, refuse_tone, types, now, next; int face = 0; bool chosen = false, empty = false, here = false; };
    struct sOfferRow { Rml::String title, kind, roles, content, work, effects, takings; bool chosen = false, off = false; };
    struct sNote { Rml::String text, tone; };
    /// What the document shows; the names are the same there.
    struct sView {
        Rml::String name, hall_note, expand, expand_not, nobility, no_patrons;
        std::vector<sFact> hall;
        std::vector<sPatronRow> patrons;
        std::vector<sCard> cards;
        Rml::String premiere_not;
        int shown = 0;

        Rml::String cast_title, cast_note, role_name, sort;
        bool has_play = false, down = false, can_remove = false;
        std::vector<sRow> roles, actresses;

        std::vector<sOfferRow> offers;
        Rml::String offer_title, offer_kind, offer_about, offer_not, offer_patrons;
        std::vector<sFact> offer_facts;
        std::vector<sNote> offer_notes;
        bool has_offer = false;
    };

    void setup() override;
    void bind(Rml::DataModelConstructor& model);
    sTheatre* theatre() const;
    /// The play whose cast is shown, or nullptr.
    theatre::sPlay* shown_play() const;

    void refresh();
    void show_theatre();
    void show_cards();
    void show_cast();
    void show_offers();
    void show_offer();

    void show(EShown what);
    void step(int direction);
    void sort_by(const std::string& column);
    void choose_role(int role);
    void cast(int actress);
    void remove();
    void auto_cast();
    void expand();
    void premiere();
    /// Asks what has to be asked before the chosen offer is rehearsed.
    void rehearse();
    void ask_champion(int index);
    void choose_offer(int index, bool guest);
    /// The first role that nobody plays, or `otherwise`.
    int empty_role(int otherwise) const;

    EShown m_Shown = NEXT;
    int m_Role = 0;
    int m_Offer = -1;
    const sTheatre* m_Theatre = nullptr;    ///< the one that was shown last
    std::vector<sGirl*> m_Actresses;        ///< in the order of their rows
    std::vector<int> m_Takings;             ///< of the offers, in their first week
    sView m_View;
};

#endif
