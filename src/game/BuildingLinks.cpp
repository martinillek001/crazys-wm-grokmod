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

#include "ArenaWatch.h"
#include "BuildingLinks.h"
#include <algorithm>
#include <cmath>
#include "Admirers.h"
#include "ArenaKit.h"
#include "ArenaBets.h"
#include "ArenaPatients.h"
#include "Factions.h"
#include "Feasts.h"
#include "Family.h"
#include "Audience.h"
#include "Household.h"
#include "Residence.h"
#include "Scholarship.h"
#include "HeroPlay.h"
#include "IGame.h"
#include "Stable.h"
#include "Kitchen.h"
#include "Outfits.h"
#include "Trophies.h"
#include "WinnersEvening.h"
#include "FreedomFight.h"
#include "HouseBets.h"
#include "Stamina.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "buildings/theatre/cTheatre.h"

namespace links {
namespace {
    std::string count(int n, const char* one, const char* many) {
        return std::to_string(n) + " " + (n == 1 ? one : many);
    }

    std::string thousands(int value) {
        const std::string digits = std::to_string(value);
        return value < 1000 ? digits : digits.substr(0, digits.size() - 3) + "," + digits.substr(digits.size() - 3);
    }

    /// The girls on a job in either shift.
    int workers(const cBuilding& building, JOBS job) {
        int n = 0;
        building.girls().visit([&](const sGirl& girl) {
            n += !girl.is_dead() && (girl.m_DayJob == job || girl.m_NightJob == job);
        });
        return n;
    }

    /// The buildings that wait for outfits of this craft.
    std::string waiting(const cBuilding& workshop, JOBS craft, const char* who) {
        const int orders = outfits::orders(craft);
        if (orders == 0 || workers(workshop, craft) > 0) return "";
        return " Your buildings wait for " + std::to_string(orders) + (craft == JOB_BLACKSMITH ? " suits of armor" : " outfits") +
               ": it has no " + who + ".";
    }

    /// The fighters who wait for a craft that no girl of yours has.
    std::string fighters_wait() {
        std::string crafts;
        int orders = 0, racers = 0;
        for (const JOBS craft : {JOB_BLACKSMITH, JOB_MAKEITEM, JOB_TAILOR, JOB_COBBLER, JOB_JEWELER, JOB_BREWER}) {
            const int gear = g_Game->stable().orders(craft), waiting = kit::orders(craft) + gear;
            if (waiting == 0 || kit::makers(craft) > 0) continue;
            orders += waiting;
            racers += gear;
            crafts += (crafts.empty() ? "" : ", ") + kit::craft_name(craft);
        }
        if (orders == 0) return "";
        return count(orders, "order", "orders") + (racers == 0 ? " for the kit of your fighters " : racers == orders ? " for the chariots of your racers " : " for your fighters and racers ") + (orders == 1 ? "waits" : "wait") +
               ". You have no " + crafts + ".";
    }

    std::string brothel(const cBuilding& building) {
        std::string text;
        if (building.m_Given.Guests > 0) {
            text = "Your casino sent it " + count(building.m_Given.Guests, "rich guest", "rich guests") + " last week.";
        }
        if (building.m_Given.Admirers > 0) {
            text += (text.empty() ? "" : " ") + count(building.m_Given.Admirers, "rich guest", "rich guests") + " came last week to see " +
                    building.m_Given.Winner + ", who won the big tournament, for " + thousands(building.m_Given.Admirers * evening::SEAT) + " gold.";
        }
        if (building.m_Given.Fans > 0) {
            text += (text.empty() ? "" : " ") + count(building.m_Given.Fans, "rich admirer", "rich admirers") + " of your fighters came last week.";
        }
        if (building.m_Given.Parade > 0) {
            text += (text.empty() ? "" : " ") + count(building.m_Given.Parade, "guest", "guests") + " more came last week after the parade of your winner.";
        }
        if (outfits::wears(building)) {
            const int need = outfits::needed(building);
            if (need > 0) {
                text += (text.empty() ? "" : " ") + count(outfits::owned(building), "girl", "girls") + " of " +
                        std::to_string(need) + " work in gowns, for up to " + std::to_string(outfits::BONUS) + " % more.";
            }
        }
        return text;
    }

    std::string farm(const cBuilding& building) {
        std::string text;
        if (building.m_FoodEaten > 0) {
            text = "It fed " + count(std::max(1, building.m_FoodEaten / kitchen::RATION), "girl", "girls") +
                   " last week and saved you " + std::to_string(kitchen::saves(building.m_FoodEaten)) + " gold.";
        }
        if (building.m_Given.Fighters > 0) {
            text += (text.empty() ? "" : " ") + count(building.m_Given.Fighters, "fighter", "fighters") + " had hearty food.";
        }
        if (const int beasts = building.m_Produce[produce::BEASTS]) {
            text += (text.empty() ? "It bred " : " It bred ") + count(beasts, "beast", "beasts") + ".";
        }
        const auto& stable = g_Game->stable();
        if (stable.Wishes.Breeding) {
            text += std::string(text.empty() ? "" : " ") + (stable.herder() ? "The next horse comes in " + count(std::max(1, stable.weeks_to_young()), "week", "weeks") + "."
                                                                            : std::string("Its horses have no rancher."));
        }
        return text;
    }

    std::string workshop(const cBuilding& building) {
        std::string text;
        for (int i = 0; i < outfits::NUM_OUTFITS; ++i) {
            if (building.m_OutfitsMade[i] == 0) continue;
            text += (text.empty() ? "" : ", ") + outfits::text(static_cast<outfits::EOutfit>(i), building.m_OutfitsMade[i]);
        }
        if (!text.empty()) text = "It made " + text + " for your other buildings last week.";
        if (building.m_KitMade > 0) {
            text += (text.empty() ? "" : " ") + std::string("It made ") + count(building.m_KitMade, "piece", "pieces") + " for your fighters.";
        }
        text += waiting(building, JOB_TAILOR, "tailor");
        text += waiting(building, JOB_BLACKSMITH, "blacksmith");
        if (!text.empty() && text.front() == ' ') text.erase(0, 1);
        return text;
    }

    std::string clinic(const cBuilding& building) {
        const auto& given = building.m_Given;
        const std::string fighters = patients::last_week(building);
        if (given.Girls == 0 && given.Cured == 0) return fighters;
        std::string text = "Last week it cared for " + count(given.Girls, "of your girls", "of your girls");
        const int shifts = static_cast<int>(std::lround(given.Tiredness / -stamina::FREE_SHIFT));
        if (shifts > 0) text += " and saved them " + count(shifts, "shift", "shifts") + " of rest";
        text += ".";
        if (given.Cured > 0) text += " It cured " + count(given.Cured, "disease", "diseases") + ".";
        return text + (fighters.empty() ? "" : " " + fighters);
    }

    std::string theatre(const cBuilding& building) {
        const auto* house = dynamic_cast<const sTheatre*>(&building);
        if (!house) return "";
        const auto& week = house->last_week();
        std::string play;
        if (const auto* current = house->current(); current && week.Heroic) {
            play = "Its play about " + current->About + (week.Guest ? ", who played herself," : "") + " drew " +
                   std::to_string(std::lround(100 * (heroplay::INTEREST + (week.Guest ? heroplay::GUEST : 0)))) + " % more of the town.";
        }
        if (week.Nobility <= 0) return play;
        const int tenths = week.Nobility;
        if (!play.empty()) {
            return "Last week its play won you " + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " points of favour with the nobility. " + play;
        }
        return "Last week its play won you " + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) +
               " points of favour with the nobility. A friendly nobility sends your brothels rich guests and patrons.";
    }

    std::string arena(const cBuilding& building) {
        std::string wait = fighters_wait();
        if (const int gold = building.m_Given.Bettors) {
            wait = "Bettors of your casino paid it " + thousands(gold) + " gold more last week." + (wait.empty() ? "" : " " + wait);
        }
        building.girls().visit([&](const sGirl& girl) {
            if (girl.is_dead() || !heroplay::played(girl)) return;
            wait = "The play about " + girl.FullName() + " draws " + std::to_string(std::lround(100 * heroplay::CROWD)) +
                   " % more people to her fights." + (wait.empty() ? "" : " " + wait);
        });
        if (const std::string free = freedom::status(building); !free.empty()) wait = free + (wait.empty() ? "" : " " + wait);
        if (const int fans = building.m_Given.Fans, men = building.m_Given.Men; fans > 0 || men > 0) {
            const std::string come = fans == 0 ? "" : count(fans, "admirer comes", "admirers come") + " to your other buildings this week";
            const std::string join = men == 0 ? "" : count(men, "poor man", "poor men") + " joined your gangs";
            wait = come + (come.empty() || join.empty() ? "" : ", and ") + join + "." + (wait.empty() ? "" : " " + wait);
        }
        if (const std::string bets = houses::status(); !bets.empty()) wait = bets + (wait.empty() ? "" : " " + wait);
        if (const std::string gangs = arena_watch::status(); !gangs.empty()) wait = gangs + (wait.empty() ? "" : " " + wait);
        const int guards = workers(building, JOB_CITYGUARD);
        if (guards == 0) return wait;
        const int points = std::min(factions::CITY_GUARD_MAX_POINTS, arena_watch::guards(building) * factions::CITY_GUARD_POINTS);
        return count(guards, "girl", "girls") + " on patrol with the city guard: +" + count(points, "point", "points") +
               " a week with the captain" + (wait.empty() ? ", and less suspicion." : ". " + wait);     // the card has seven lines
    }

    std::string school(const cBuilding& building) {
        int students = 0;
        for (JOBS course : {JOB_COURSE_SERVICE, JOB_COURSE_MEDICINE, JOB_COURSE_STAGE, JOB_COURSE_CRAFTS, JOB_COURSE_MAGIC}) students += workers(building, course);
        std::string scholar;
        if (const auto* grant = scholarship::of(building); grant && grant->active()) {
            scholar = grant->Pupil.Name + " learns on your scholarship and fights in your arena in " + count(std::max(1, grant->WeeksLeft), "week", "weeks") + ".";
        } else if (grant && grant->Fighters > 0) {
            scholar = "Its scholarships have given your arena " + count(grant->Fighters, "fighter", "fighters") + ".";
        }
        if (students == 0) return scholar;
        const std::string courses = count(students, "girl", "girls") + " in its courses. ";
        if (!scholar.empty()) return courses + scholar;
        return courses + "A trade takes about two months: a nurse for your clinic, an actress, a waitress or a smith.";
    }

    /// Who runs the household, and what it did last week.
    std::string house(const cBuilding& building) {
        std::string who;
        for (auto [job, what] : {std::pair{JOB_HEADGIRL, "runs your house"}, std::pair{JOB_MISTRESS, "teaches"},
                                 std::pair{JOB_SCRIBE, "writes your letters"}, std::pair{JOB_BODYGUARD, "guards you"}}) {
            const sGirl* girl = building.girls().get_first_girl(
                    [job = job](const sGirl& g) { return g.m_DayJob == job || g.m_NightJob == job; });
            if (girl) who += (who.empty() ? "" : ", ") + girl->FullName() + " " + what;
        }
        std::string text = who.empty() ? "" : who + ".";
        auto add = [&](const std::string& more) { if (!more.empty()) text += (text.empty() ? "" : " ") + more; };
        const sGirl* wife = g_Game->family().wife();
        const sGirl* favourite = g_Game->family().favourite();
        if (wife) add(wife->FullName() + " is your wife.");
        if (favourite && favourite != wife) add(favourite->FullName() + " is your favourite.");
        if (const int students = workers(building, JOB_TRAINING)) {
            add(count(students, "new girl", "new girls") + " in the onboarding.");
        }
        if (const long saved = g_Game->household().saved_last_week()) {
            add("Your housekeeper saved you " + thousands((int)saved) + " gold last week.");
        }
        add(trophies::card());
        add(feasts::text(building));
        if (residence::is_residence(building)) {
            const std::string wings = residence::wings(building);
            add("It is a residence" + (wings.empty() ? "." : " with " + wings + "."));
            auto& audiences = g_Game->audiences();
            if (std::any_of(std::begin(audience::LETTERS), std::end(audience::LETTERS),
                            [&](audience::EGuest kind) { return audiences.why_no_letter(kind).empty(); })) {
                add("You can write a letter in your study.");
            }
        }
        return text;
    }
}

const sOutline& outline(BuildingType type) {
    static const sOutline brothel{"Gold for everything else. A good name brings women who ask you for work.",
                                  "Whores, and a girl each for cleaning and security.", 900, 4000};
    static const sOutline casino{"Every other rich guest who wins goes on to your brothel. Women in debt sell themselves to you.",
                                 "Dealers first, then barmaids, a bookmaker, waitresses, singers and strippers.", 900, 2300};
    static const sOutline farm{"Food for your girls, who eat for 10 gold a week each. Beasts and horses for the arena, drinks for the bars.",
                               "Brewers first. Farmers and shepherds feed your girls, a rancher breeds beasts for a marketer to sell.", 1300, 3200};
    static const sOutline arena{"Girls on patrol win over the city guard and calm the suspicion. Fights win you girls.",
                                "Fighters with a combat or a magic of 60 or more, for one shift each. A wound costs two weeks.", 2200, 6400};
    static const sOutline theatre{"The favour of the nobility: rich guests for your brothels, and patrons for your girls. A play about a champion fills it.",
                                  "A director, four actresses, a girl each for the lights, the sets and the streets.", 200, 900};
    static const sOutline clinic{"It cares for the tired and the hurt in all your buildings, cures diseases and does surgery. Wounded fighters pay.",
                                 "A nurse and a doctor. The doctor can be one of the town, for 200 gold a week.", -200, 0};
    static const sOutline house{"New girls start here. Your household saves you taxes and time, and its feasts win over the nobility.",
                                "New girls and a Mistress. A Head Girl for a big business, a Scribe, or hostesses and a cook for a feast every four weeks.", -500, -300};
    static const sOutline school{"Girls with a trade for every building: nurses, actresses, waitresses and smiths. A scholarship makes a fighter for your arena.",
                                 "Students, and a teacher for every four of them.", -600, -300};
    static const sOutline workshop{"Costumes for the theatre, gowns for a townhouse or a salon, the kit of the arena. Who wears "
                                   "them earns 10 % more.",
                                   "Girls good at crafting, in several crafts, and a seller for every four.", 2200, 4400};
    switch (type) {
        case BuildingType::CASINO:   return casino;
        case BuildingType::FARM:     return farm;
        case BuildingType::ARENA:    return arena;
        case BuildingType::THEATRE:  return theatre;
        case BuildingType::CLINIC:   return clinic;
        case BuildingType::HOUSE:    return house;
        case BuildingType::SCHOOL:   return school;
        case BuildingType::WORKSHOP: return workshop;
        default:                     return brothel;
    }
}

std::string earns_text(const sOutline& outline) {
    if (outline.High <= 0) return "Costs " + thousands(-outline.High) + " to " + thousands(-outline.Low);
    return thousands(outline.Low) + " to " + thousands(outline.High);
}

bool town_guests(BuildingType type) {
    return type == BuildingType::CASINO || type == BuildingType::THEATRE || type == BuildingType::ARENA;
}

std::string last_week(const cBuilding& building) {
    if (building.num_girls() == 0) return outline(building.type()).Gives;
    std::string text;
    switch (building.type()) {
        case BuildingType::BROTHEL: return brothel(building);
        case BuildingType::CASINO:
            if (building.m_Given.Guests > 0) {
                text = "Last week " + count(building.m_Given.Guests, "rich guest", "rich guests") +
                       " went on from its tables to your brothels.";
            }
            if (building.m_Given.Fans > 0) {
                text += (text.empty() ? "" : " ") + count(building.m_Given.Fans, "admirer", "admirers") + " of your fighters came to play last week.";
            }
            if (const std::string bets = bets::last_week(building); !bets.empty()) text += (text.empty() ? "" : " ") + bets;
            break;
        case BuildingType::FARM:     text = farm(building); break;
        case BuildingType::WORKSHOP: text = workshop(building); break;
        case BuildingType::CLINIC:   text = clinic(building); break;
        case BuildingType::THEATRE:  text = theatre(building); break;
        case BuildingType::ARENA:    text = arena(building); break;
        case BuildingType::SCHOOL:   text = school(building); break;
        case BuildingType::HOUSE:    text = house(building); break;
        default: break;
    }
    return text.empty() ? outline(building.type()).Gives : text;
}
}
