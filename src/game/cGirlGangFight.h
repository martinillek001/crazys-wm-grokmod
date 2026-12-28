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

#ifndef __CGIRLGANGFIGHT_H
#define __CGIRLGANGFIGHT_H
#include <vector>

#include <string>

#include "CLog.h"

struct sGirl;
struct sGang;

enum class EGirlEscapeAttemptResult {
    SUBMITS,
    STOPPED_BY_GOONS,
    STOPPED_BY_PLAYER,
    SUCCESS
};

EGirlEscapeAttemptResult AttemptEscape(sGirl& girl);

enum class EAttemptCaptureResult {
    SUBMITS,
    CAPTURED,
    ESCAPED
};

EAttemptCaptureResult AttemptCapture(sGang& gang, sGirl& girl);

// TODO unify this with ECombatResult!
enum class EFightResult {
    VICTORY,
    DRAW,
    DEFEAT
};

EFightResult GangBrawl(sGang& a, sGang& b);
/// Stage 6c: a gang storms a house that several gangs defend together (the garrison and the guard).
EFightResult StormBrawl(sGang& attacker, const std::vector<sGang*>& defenders);
/// How long a fight between two girls lasts at the most.
constexpr int GIRL_FIGHT_ROUNDS = 10;
/// How long a fight between two gangs lasts at the most. With 10 rounds the missions against the men of a rival would be
/// harder than before magic and weapons were made equal (stage 1 of the arena).
constexpr int GANG_FIGHT_ROUNDS = 12;

EFightResult GirlFightsGirl(sGirl& a, sGirl& b);

/// The health that first aid leaves a girl who was beaten to the ground.
constexpr int WOUNDED_HEALTH = 5;

/// Keeps a girl alive whom a fight has just killed or nearly killed, for the fights that must not end with a death: she
/// is left with WOUNDED_HEALTH, tired, bruised and fragile for some weeks. Returns whether she needed it.
bool first_aid(sGirl& girl);


#endif  /* __CGIRLGANGFIGHT_H */