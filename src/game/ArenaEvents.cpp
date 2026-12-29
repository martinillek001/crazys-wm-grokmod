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

#include "ArenaEvents.h"
#include <algorithm>
#include <cmath>
#include "Factions.h"
#include "Gladiators.h"
#include "IGame.h"
#include "League.h"
#include "ShowFight.h"
#include "TownEvents.h"
#include "cGangManager.hpp"
#include "cGold.h"
#include "cRng.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "character/cPlayer.h"
#include "character/sGirl.h"

extern cRng g_Dice;

namespace arena_events {
namespace {
    using factions::EFaction;
    using factions::ETownEvent;
    using league::sFighter;

    factions::cTownEvents& events() { return g_Game->town_events(); }
    std::string signed_text(int points) { return (points > 0 ? "+" : "") + std::to_string(points); }
    std::string points(const char* who, int points) { return std::string(who) + " " + signed_text(points); }

    /// The fighters of the player who are in the league.
    std::vector<sGirl*> fighters(const cBuilding* only = nullptr) {
        std::vector<sGirl*> all;
        for (const auto& building : g_Game->buildings().buildings()) {
            if (only && building.get() != only) continue;
            building->girls().apply([&](sGirl& girl) {
                if (!girl.is_dead() && league::planned(girl) && g_Game->league().find(girl)) all.push_back(&girl);
            });
        }
        return all;
    }

    bool with_style(const sGirl& girl, std::initializer_list<gladiators::EStyle> styles) {
        return std::find(styles.begin(), styles.end(), gladiators::style(girl)) != styles.end();
    }
    bool liked(const sGirl& girl) { return with_style(girl, {gladiators::WARD, gladiators::IRONCLAD}); }
    bool disliked(const sGirl& girl) { return with_style(girl, {gladiators::ILLUSION, gladiators::BERSERKER}); }

    /// The chance in percent that she wins the preacher over.
    int word(const sGirl& girl) {
        const int style = liked(girl) ? STYLE_LIKED : disliked(girl) ? -STYLE_LIKED : 0;
        return std::clamp((girl.charisma() + girl.spirit()) / 2 + style, SPEAK_LEAST, SPEAK_MOST);
    }

    template<class F> sGirl* best_of(const std::vector<sGirl*>& girls, F&& value) {
        const auto best = std::max_element(girls.begin(), girls.end(), [&](const sGirl* a, const sGirl* b) { return value(*a) < value(*b); });
        return best == girls.end() ? nullptr : *best;
    }

    // ----- the duel
    bool able(const sGirl& girl) {
        return girl.health() >= show::HEALTH_FROM && girl.tiredness() <= show::TOO_TIRED && !gladiators::wounded(girl) && gladiators::away(girl).empty();
    }
    int league_of(const sGirl& girl) { return g_Game->league().find(girl)->League; }

    std::vector<sGirl*> duelists() {
        auto all = fighters();
        all.erase(std::remove_if(all.begin(), all.end(), [](const sGirl* girl) { return !able(*girl) || league_of(*girl) > league::SILVER; }), all.end());
        return all;
    }

    struct sDuelist { sGirl* Girl; double Chance; };
    /// Those with the best chances against her, the best first.
    std::vector<sDuelist> best_duelists(const sFighter& other) {
        const auto opponent = g_Game->league().as_opponent(other);
        std::vector<sDuelist> all;
        for (sGirl* girl : duelists()) all.push_back({girl, gladiators::win_chance(*girl, opponent)});
        std::stable_sort(all.begin(), all.end(), [](const sDuelist& a, const sDuelist& b) { return a.Chance > b.Chance; });
        if (all.size() > DUEL_CHOICES) all.resize(DUEL_CHOICES);
        return all;
    }

    // ----- the answers
    enum EAnswer { PAY, SPEAK, GANG, PREACH, FIGHT, DECLINE };
    struct sChoice {
        EAnswer What;
        std::string Text;
        sGirl* Girl = nullptr;
        double Chance = 0;                  ///< 0..1
    };

    std::vector<sChoice> choices() {
        std::vector<sChoice> all;
        if (events().pending() == ETownEvent::SERMON) {
            if (g_Game->gold().ival() >= events().gold()) {
                all.push_back({PAY, "Give him " + std::to_string(events().gold()) + " gold for the poor (" + points("church", GIFT_CHURCH) + ")"});
            }
            if (auto* girl = best_of(fighters(events().brothel()), word)) {
                all.push_back({SPEAK, "Let " + girl->FullName() + " speak to him (" + gladiators::percent_text(word(*girl) / 100.0) + " that she wins him over)",
                               girl, word(*girl) / 100.0});
            }
            if (g_Game->gang_manager().GetNumGangs() > 0) {
                all.push_back({GANG, "Send a gang to chase him away (" + points("church", GANG_CHURCH) + ", " + points("suspicion", GANG_SUSPICION) + ")"});
            }
            all.push_back({PREACH, "Let him preach (" + std::to_string(SERMON_CROWD) + " percent less from the crowd next week)"});
        } else if (events().pending() == ETownEvent::DUEL) {
            if (const auto* other = g_Game->league().find(events().other())) {
                for (const auto& [girl, chance] : best_duelists(*other)) {
                    all.push_back({FIGHT, "Send " + league::cLeague::full_name(*g_Game->league().find(*girl)) + " (" + gladiators::percent_text(chance) + ")", girl, chance});
                }
            }
            all.push_back({DECLINE, "Decline politely"});
        }
        return all;
    }

    std::string preach(const std::string& before) {
        const std::string name = events().brothel() ? events().brothel()->name() : "your arena";
        events().keep_away(SERMON_CROWD, "A preacher thunders in front of " + name);
        return before + "Next week a part of the crowd will stay at home.";
    }

    std::string speak(sGirl& girl, double chance) {
        auto& town = g_Game->factions();
        if (g_Dice.randomd(1.0) >= chance) {
            town.change(EFaction::CHURCH, LOST_CHURCH, "a quarrel with a preacher");
            girl.AddMessage("She spoke to the preacher in front of the arena. He had an answer for everything.", EImageBaseType::PROFILE, EVENT_WARNING);
            return preach(girl.FullName() + " finds no words against him. He has an answer for everything, and his voice is louder than before. ");
        }
        town.change(EFaction::CHURCH, WON_OVER_CHURCH, "your fighter won a preacher over");
        girl.fame(WON_OVER_FAME);
        events().keep_away(-WON_OVER_CROWD, "People want to see the fighter who won the preacher over");
        girl.AddMessage("She spoke to the preacher in front of the arena, and in the end he gave her his blessing. The people cheered.",
                        EImageBaseType::PROFILE, EVENT_GOODNEWS);
        return girl.FullName() + " asks him who protects the pilgrims on the road, and with what. The people laugh, then they cheer. In the end he "
               "gives her his blessing, and next week more of them will come to see her.";
    }

    std::string duel(sGirl& girl, double chance) {
        const auto* other = g_Game->league().find(events().other());
        const std::string against = other ? other->Name : "her opponent";
        const bool won = g_Dice.randomd(1.0) < chance;
        girl.tiredness(DUEL_TIREDNESS);
        girl.m_Gladiator.Experience = std::min(100.0, gladiators::experience(girl) + DUEL_LESSON);
        girl.AddMessage("She fought against " + against + " at the ball of a countess, with blunt weapons, and " + (won ? "won." : "lost."),
                        EImageBaseType::COMBAT, won ? EVENT_GOODNEWS : EVENT_WARNING);
        if (!won) {
            g_Game->factions().change(EFaction::NOBILITY, DUEL_LOST, "a lost duel at a ball");
            return against + " is faster tonight. " + girl.FullName() + " bows to her, and the lords who had put gold on her do not look at you.";
        }
        g_Game->factions().change(EFaction::NOBILITY, DUEL_NOBILITY, "a duel at a ball");
        g_Game->gold().misc_credit(PURSE);
        girl.fame(DUEL_FAME);
        std::string text = girl.FullName() + " beats " + against + " between the candles, and nobody dances for a while. The countess herself hands her "
                           "the purse of " + std::to_string(PURSE) + " gold.";
        if (g_Game->league().seen_by_nobles(girl, DUEL_PATRON)) text += " One of the guests wants to be her patron.";
        return text;
    }

    std::string sermon_text() {
        const std::string name = events().brothel() ? events().brothel()->name() : "your arena";
        std::string text = "A preacher stands on a cart in front of " + name + ". \"Gold for blood!\" he thunders. \"And you pay to see it!\" The people "
                           "stop, and some of them turn round.";
        std::vector<sGirl*> sinners;
        for (sGirl* girl : fighters(events().brothel())) if (disliked(*girl)) sinners.push_back(girl);
        if (const auto* sinner = best_of(sinners, [](const sGirl& girl) { return girl.fame(); })) {
            text += "\n\nMost of all he rages against " + sinner->FullName() + (gladiators::style(*sinner) == gladiators::ILLUSION
                    ? ": \"She lies to your very eyes, and you clap!\"" : ": \"She howls like a beast, and you clap!\"");
        }
        return text;
    }

    std::string duel_text() {
        const auto& league = g_Game->league();
        const auto* other = league.find(events().other());
        if (!other) return "";
        const auto style = static_cast<gladiators::EStyle>(league.as_opponent(*other).Style);
        const auto owner = league.owner_text(*other);
        return "A countess gives a ball tonight. \"My guests are tired of the dances. " + other->Name + " has promised me to show what she can, with blunt "
               "weapons. Send me one of your fighters against her, and the winner takes a purse of " + std::to_string(PURSE) + " gold.\"\n\n" + other->Name +
               " is " + gladiators::with_article(style) + " of the " + league::name(other->League) + " (" + owner + "). A win brings you " +
               std::to_string(DUEL_NOBILITY) + " points with the nobility, a defeat costs " + std::to_string(-DUEL_LOST) + ". Nobody is hurt, but it is tiring.";
    }
}

cBuilding* arena() {
    cBuilding* best = nullptr;
    std::size_t most = 0;
    for (const auto& building : g_Game->buildings().buildings()) {
        if (building->type() != BuildingType::ARENA) continue;
        if (const auto count = fighters(building.get()).size(); count > most) {
            best = building.get();
            most = count;
        }
    }
    return best;
}

bool duel_possible() { return !duelists().empty(); }

int find_opponent() {
    auto& league = g_Game->league();
    const auto own = duelists();
    if (own.empty()) return 0;
    const int level = league_of(**std::min_element(own.begin(), own.end(), [](const sGirl* a, const sGirl* b) { return league_of(*a) < league_of(*b); }));
    std::vector<int> even;
    int closest = 0;                        // if nobody is about as good as his best one
    double distance = 1;
    for (const auto& [id, fighter] : league.fighters()) {
        if (fighter.League != level || league.owner(fighter) == league::EOwner::PLAYER || league.weeks_wounded(fighter) > 0) continue;
        const double chance = best_duelists(fighter).front().Chance;
        if (chance >= DUEL_EVEN_FROM && chance <= DUEL_EVEN_TO) even.push_back(id);
        if (!closest || std::abs(chance - 0.5) < distance) {
            closest = id;
            distance = std::abs(chance - 0.5);
        }
    }
    return even.empty() ? closest : even[g_Dice.random(static_cast<int>(even.size()))];
}

std::string text() {
    switch (events().pending()) {
        case ETownEvent::SERMON: return sermon_text();
        case ETownEvent::DUEL:   return duel_text();
        default:                 return "";
    }
}

std::vector<std::string> options() {
    std::vector<std::string> all;
    for (auto& choice : choices()) all.push_back(std::move(choice.Text));
    return all;
}

std::string answer(int option) {
    const auto all = choices();
    if (all.empty()) return "";
    const auto& chosen = all[std::clamp(option, 0, static_cast<int>(all.size()) - 1)];
    auto& town = g_Game->factions();
    switch (chosen.What) {
        case PAY:
            g_Game->gold().misc_debit(events().gold());
            town.change(EFaction::CHURCH, GIFT_CHURCH, "donations to the temple");
            return "He weighs the purse and climbs down from his cart. \"The poor will pray for you.\"";
        case SPEAK: return speak(*chosen.Girl, chosen.Chance);
        case GANG:
            town.change(EFaction::CHURCH, GANG_CHURCH, "your gang beat a preacher");
            g_Game->player().suspicion(GANG_SUSPICION, "attacking a preacher");
            return "Your men turn his cart over and send him running. The whole street saw it, and so will the guard and the temple.";
        case PREACH: return preach("He preaches until it is dark. ");
        case FIGHT: return duel(*chosen.Girl, chosen.Chance);
        case DECLINE: break;
    }
    return "The countess will find somebody else for her ball.";
}
}
