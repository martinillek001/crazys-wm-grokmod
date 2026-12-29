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

#pragma once

#include <vector>
#include "ScreenBase.h"

struct sTheatre;
class sGirl;
namespace theatre {
    struct sPlay;
}

/**
 * Stage 4: the repertoire of the theatre. The hall and its expansion, the play now playing, the play in rehearsal and
 * the plays on offer; and the cast of one of the two plays, with the actresses of the theatre to cast in it.
 */
class cScreenRepertoire : public screens::cRepertoireScreenBase
{
public:
    cScreenRepertoire();

    void init(bool back) override;

private:
    void setup_callbacks() override;

    sTheatre* theatre() const;
    /// The play whose cast is shown: the next one or the current one.
    theatre::sPlay* shown_play() const;

    void choose_offer(int index, bool guest);
    void update_hall();
    void update_plays();
    void update_offers();
    void update_offer_text();
    void update_cast();
    void update_patrons();
    void update_buttons();

    void cast_selected();
    void remove_selected();

    bool m_ShowNext = true;
    std::vector<sGirl*> m_Actresses;
};
