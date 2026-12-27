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

#pragma once

#ifndef __CHOUSE_H
#define __CHOUSE_H

#include "buildings/cBuilding.h"
#include "Feasts.h"
#include "Residence.h"

// defines a single House
struct sHouse : public cBuilding
{
    sHouse();                         // constructor
    ~sHouse();                        // destructor

    void auto_assign_job(sGirl& target, std::stringstream& message, bool is_night) override;
    /// She rests on if her old position is taken by now.
    bool handle_back_to_work(sGirl& girl, std::stringstream& ss, bool is_night) override;

    /// the feasts for the nobility that the hostesses prepare
    feasts::cFeasts& feasts() { return m_Feasts; }
    const feasts::cFeasts& feasts() const { return m_Feasts; }
    /// what the player has made of his house
    residence::cResidence& residence() { return m_Residence; }
    const residence::cResidence& residence() const { return m_Residence; }

    bool has_baths() const override { return m_Residence.has(residence::GARDEN); }

    void load_xml(const tinyxml2::XMLElement& root) override;
    void save_xml(tinyxml2::XMLElement& root) const override;

private:
    feasts::cFeasts m_Feasts;
    residence::cResidence m_Residence;
};


#endif  /* __CHOUSE_H */
