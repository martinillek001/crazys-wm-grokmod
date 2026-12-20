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

#ifndef WM_CCASINO_H
#define WM_CCASINO_H

#include "buildings/brothel/cBrothel.h"

/*!
 * \brief The casino of stage 2a of the rebuild: the gambling tables, the bar and the shows that used to be part of the
 * brothel. It runs on the brothel's customers, matron (the casino manager), runaways and weekly report; its events go
 * up to teasing (lap dance) and no further, and the escort takes her guests elsewhere.
 */
struct sCasino : public sBrothel
{
    sCasino();

    void auto_assign_job(sGirl& target, std::stringstream& message, bool is_night) override;
    bool offers_job(JOBS job) const override;
};

#endif //WM_CCASINO_H
