/*
 * Copyright 2019-2023, The Pink Petal Development Team.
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

#include <cmath>
#include "character/sGirl.h"
#include "character/cPlayer.h"
#include "character/predicates.h"
#include "character/cCustomers.h"
#include "cGirls.h"
#include "Household.h"
#include "IGame.h"
#include "cGirlGangFight.h"
#include "ArenaKit.h"
#include "Gladiators.h"
#include "League.h"
#include "Races.h"
#include "Stable.h"
#include "sStorage.h"
#include "cInventory.h"
#include "buildings/cBuilding.h"
#include "cArena.h"
#include "buildings/cDungeon.h"
#include "jobs/IBuildingShift.h"
#include "jobs/cBasicJob.h"
#include "jobs/cCrafting.h"
#include "jobs/cJobManager.h"

class CityGuard : public cSimpleJob {
public:
    /// With less health than this the captain sends her home, so that she does not go from one fight to the next.
    static constexpr int MIN_HEALTH = 30;

    CityGuard();
    bool CheckCanWork(cGirlShift& shift) const override;
    void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
};

/// A fight of the arena (Gladiators.h).
class ArenaFight : public cSimpleJob {
public:
    using cSimpleJob::cSimpleJob;

    /// How well she fights by her style, with her fame, her looks and her traits: her rating for the job.
    double GetPerformance(const sGirl& girl, bool estimate) const override;

protected:
    /// Who has ended her career does not come back (League.h).
    sJobValidResult on_is_valid(const sGirl& girl, bool night_shift) const override;
    /// The healer of the arena does not let the wounded in.
    bool CheckCanWork(cGirlShift& shift) const override;
    /// A fight teaches her what her style needs: combat or magic quickly, the stats slowly. A night without a fight
    /// teaches nothing.
    std::vector<sPractice> shift_practice(cGirlShift& shift) const override;
    /// Who met whom, and what the fight costs her. `strength` is hers before the fight.
    void tell_fight(cGirlShift& shift, const gladiators::sStrength& strength, const gladiators::sResult& result,
                    const sArenaOpponent& opponent, const std::string& whose) const;
    void tire(cGirlShift& shift) const;
    /// The crowd comes for `gold` in all, more or less for her fame, her looks and her armor. It pays when all fights of
    /// the shift are known. `ticket`: what a seat costs. `league`: of the fight, league::NUM_LEAGUES for one with a beast.
    void crowd_pays(cGirlShift& shift, double gold, double ticket, int league, bool rivals = false) const;
};

class FightBeasts : public ArenaFight {
public:
    FightBeasts();

    void JobProcessing(sGirl& girl, cGirlShift& shift) const override;

protected:
    bool CheckCanWork(cGirlShift& shift) const override;
    sJobValidResult on_is_valid(const sGirl& girl, bool night_shift) const override;
};

class FightGirls : public ArenaFight {
public:
    FightGirls();

    void JobProcessing(sGirl& girl, cGirlShift& shift) const override;

private:
    void round_of_league(sGirl& girl, cGirlShift& shift, const league::Present& present) const;
    void tournament(sGirl& girl, cGirlShift& shift, const league::Present& present) const;
};

/// The chariot races of the day (Races.h).
class Racer : public cSimpleJob {
public:
    Racer() : cSimpleJob(JOB_RACER, "ArenaRacer.xml") {}

    void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
    double GetPerformance(const sGirl& girl, bool estimate) const override;

protected:
    sJobValidResult on_is_valid(const sGirl& girl, bool night_shift) const override;
    bool CheckCanWork(cGirlShift& shift) const override;
    /// A race teaches her to handle the horses quickly and the rest slowly.
    std::vector<sPractice> shift_practice(cGirlShift& shift) const override;
};

/// She tells the crowd who the fighters are and what it sees, so that it likes styles it did not care for
/// (ArenaBusiness.h). One in an arena.
class AnnouncerJob : public cBasicJob {
public:
    AnnouncerJob() : cBasicJob(JOB_ANNOUNCER, "ArenaAnnouncer.xml") { m_Info.Singleton = true; }

    void DoWork(cGirlShift& shift) const override;
};

class FightTraining : public cSimpleJob {
public:
    FightTraining();

    void JobProcessing(sGirl& girl, cGirlShift& shift) const override;
    double GetPerformance(const sGirl& girl, bool estimate) const override;

    sJobValidResult IsJobValid(const sGirl& girl, bool night_shift) const override;
};

CityGuard::CityGuard() : cSimpleJob(JOB_CITYGUARD, "ArenaCityGuard.xml") {
    m_Info.PrimaryAction = EActivity::FIGHTING;
}

bool CityGuard::CheckCanWork(cGirlShift& shift) const {
    if (shift.girl().health() < MIN_HEALTH) {
        shift.add_text("too-hurt");
        return false;    // not refusing
    }
    return true;
}

/// what the guard pays for a shift: enough to keep her
constexpr int GUARD_PAY = 55;
constexpr int GUARD_PAY_LEGEND = 130;

void CityGuard::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    auto& ss = shift.data().EventMessage;
    int roll_a = shift.d100();
    int enjoy = 0, sus = 0;

    // the captain is glad to have a legend of the arena among his women
    const int pay = girl.has_active_trait(traits::ARENA_LEGEND) ? GUARD_PAY_LEGEND : GUARD_PAY;
    shift.data().Earnings = pay;

    if (roll_a >= 50)
    {
        shift.add_text("event.calm");
        sus -= 5;
    }
    else if (roll_a >= 25)
    {
        int catch_thief = girl.agility() / 2 + shift.uniform(0, girl.constitution() / 2);;
        shift.data().Earnings = pay + catch_thief / 5;
        int chance_catch = std::max(5, std::min(95, 2 * catch_thief - 50));
        if( shift.chance(chance_catch)) {
            if(catch_thief > 80) {
                shift.add_text("event.caught-thief.easy");
            } else {
                shift.add_text("event.caught-thief.hard");
            }
            enjoy += 2;
            sus -= 10;
            shift.data().Earnings += 25;
        } else {
            enjoy -= 2;
            sus += 5;
            shift.add_text("event.lost-thief");
            girl.gain_attribute(STATS::STAT_AGILITY, 0, 1, 33);
            girl.gain_attribute(STATS::STAT_CONSTITUTION, 0, 1, 66);
        }
    }
    else
    {
        auto tempgirl = g_Game->CreateRandomGirl(SpawnReason::ARENA);
        if (tempgirl)        // `J` reworked incase there are no Non-Human Random Girls
        {
            auto outcome = GirlFightsGirl(girl, *tempgirl);
            shift.data().EventImage = EImageBaseType::COMBAT;
            if (outcome == EFightResult::VICTORY)    // she won
            {
                enjoy += 3;
                ss << "${name} ran into some trouble and ended up in a fight. She was able to win.";
                sus -= 20;
                shift.data().Earnings += 25;
                shift.data().Tips += 25;
                girl.enjoyment(EActivity::FIGHTING, 1);
            }
            else  // she lost or it was a draw
            {
                ss << "${name} ran into some trouble and ended up in a fight. She was unable to win the fight.";
                enjoy -= 3;
                girl.enjoyment(EActivity::FIGHTING, -3);
                sus += 10;
                shift.data().Earnings -= 20;
            }
            // the guards do not leave one of theirs in the street: a patrol can end with a wound, not with a death
            if (first_aid(girl)) {
                shift.data().EventType = EVENT_DANGER;
                ss << " She was badly wounded. The other guards bandaged her and carried her home, but it will take "
                      "her weeks to recover.";
            }
        }
        else
        {
            g_LogFile.log(ELogLevel::ERROR, "You have no Random Girls for your girls to fight");
            ss << "There were no criminals around for her to fight.\n \n";
            ss << "(Error: You need a Random Girl to allow WorkCityGuard randomness)";
        }
    }

    shift.data().Enjoyment += enjoy;
    g_Game->player().suspicion(sus);
}

double ArenaFight::GetPerformance(const sGirl& girl, bool estimate) const {
    if (get_info().FreeOnly && girl.is_slave()) return -1000;
    // combat or magic and the stats of her style weigh as much as all of them did together
    return m_PerformanceData.eval(girl, estimate, static_cast<float>(gladiators::skills(girl, gladiators::style(girl))), 4.f);
}

sJobValidResult ArenaFight::on_is_valid(const sGirl& girl, bool night_shift) const {
    if (girl.m_Gladiator.Retired) return {false, "${name} has ended her career in the arena. She does not fight there any more."};
    if (const auto why_not = races::why_not_fight(girl); !why_not.empty()) return {false, why_not};
    return cSimpleJob::on_is_valid(girl, night_shift);
}

void AnnouncerJob::DoWork(cGirlShift& shift) const {
    auto& arena = dynamic_cast<sArena&>(shift.building());
    const int fights = arena.num_girls_on_job(JOB_FIGHTARENAGIRLS, SHIFT_NIGHT) + arena.num_girls_on_job(JOB_FIGHTBEASTS, SHIFT_NIGHT);
    if (fights == 0) {
        shift.add_text("no-fights");
    } else {
        arena.record_announcer(shift.performance());
        shift.add_text("work");
        shift.add_literal(" ");
        add_performance_text(shift);
    }
    shift.data().EventImage = EImageBaseType::ADVERTISE;
}

bool ArenaFight::CheckCanWork(cGirlShift& shift) const {
    const sGirl& girl = shift.girl();
    if (const int weeks = gladiators::weeks_wounded(girl)) {
        shift.add_literal("The healer of the arena does not let ${name} fight before her wound has closed: this week" +
                          std::string(weeks > 1 ? " and the next." : "."));
        return false;    // not refusing
    }
    if (const std::string away = gladiators::away(girl); !away.empty()) {
        shift.add_literal("${name} " + away + ", so she does not fight.");
        return false;    // not refusing
    }
    if (girl.health() < gladiators::TOO_HURT) {
        shift.add_literal("${name} is in no state to fight. The healer of the arena sent her home to recover.");
        return false;
    }
    return true;
}

std::vector<sPractice> ArenaFight::shift_practice(cGirlShift& shift) const {
    if (!gladiators::fought(shift.girl())) return {};
    const auto& style = gladiators::data(gladiators::style_today(shift.girl()));
    return {{style.Magic ? SKILL_MAGIC : SKILL_COMBAT, true}, {style.First}, {style.Second}, {STAT_CONSTITUTION}};
}

void ArenaFight::tell_fight(cGirlShift& shift, const gladiators::sStrength& strength, const gladiators::sResult& result,
                            const sArenaOpponent& opponent, const std::string& whose) const {
    const auto hers = strength.Style, others = gladiators::EStyle(opponent.Style);
    auto& ss = shift.data().EventMessage;
    ss << "${name}, " << gladiators::with_article(hers) << " of strength " << std::lround(result.Hers)
       << " (" << strength.text() << "), met " << opponent.Name;
    if (others != gladiators::NO_STYLE) ss << ", " << gladiators::with_article(others);
    ss << " of strength " << std::lround(result.Others) << whose << ". She had " << gladiators::percent_text(result.Chance)
       << " to win.\n";
    if (strength.Advantage >= 8) ss << gladiators::reason(hers, others) << "\n";
    else if (strength.Advantage <= -8) ss << gladiators::reason(others, hers) << "\n";
    if (result.Again && result.Won) ss << "She was beaten already when her talisman gave her a second breath, and she fought on.\n";
    else if (result.Again) ss << "She had won already when a talisman gave the other one a second breath.\n";
    ss << "\n";
}

void ArenaFight::tire(cGirlShift& shift) const {
    sGirl& girl = shift.girl();
    girl.tiredness(std::max(0, static_cast<int>((300 - shift.performance()) / 10)));    // as Stamina.cpp says
    if (const auto learned = gladiators::practise(girl); !learned.empty()) girl.AddMessage(learned, EImageBaseType::COMBAT, EVENT_GOODNEWS);
}

namespace {
    void tell_wound(cGirlShift& shift, const gladiators::sResult& result, const std::string& does = "fight") {
        if (result.Blessed) {
            shift.data().EventMessage << "\n\nShe was wounded, but the blessing of the church closed the wound at once.";
        }
        if (!result.Wounded) return;
        shift.data().EventType = EVENT_DANGER;
        const bool salve = result.WeeksOut < gladiators::WOUND_WEEKS && !result.Infirmary && !result.Clinic;
        const std::string out = result.WeeksOut == 1 ? "a week" : std::to_string(result.WeeksOut) + " weeks";
        shift.data().EventMessage << "\n\nShe was wounded. The healer closed the wound" << (salve ? " and put your salve on it" : result.Infirmary ? " in the infirmary of your arena" : result.Clinic ? ", your clinic nurses her" : "")
                                  << ", and she can not " << does << " for " << out << ".";
        g_Game->push_message(shift.girl().FullName() + " was wounded in the arena and can not " + does + " for " + out + ".", COLOR_WARNING);
    }

    void tell_pregnancy(cGirlShift& shift) {
        sGirl& girl = shift.girl();
        if (!girl.is_pregnant()) return;
        shift.data().EventMessage << "\n \nAll that fighting proved to be quite exhausting for a pregnant girl"
                                  << (girl.strength() >= 60 ? ", even for one as strong as ${name}.\n" : " like ${name}.\n");
        girl.tiredness(10 - girl.strength() / 20);
    }

    /// One win in ten brings a girl: one of the unique girls who fight in arenas if there are any left, or the loser
    /// herself if she is new here and nobody owns her. The festive cloak wins over more of them, and not only the new ones.
    bool loser_joins(sGirl& girl, cGirlShift& shift, const sArenaOpponent& opponent) {
        const bool lucky = shift.chance(10);
        const bool cloak = kit::has(girl, kit::CLOAK) && opponent.Free && opponent.Experience <= kit::CLOAK_LIMIT &&
                           shift.chance(kit::CLOAK_PERCENT);
        if (!lucky && !cloak) return false;
        auto joins = lucky ? g_Game->GetRandomUniqueGirl(false, false, true) : nullptr;
        const bool unique = joins != nullptr;
        if (!joins && (cloak || (opponent.Free && opponent.Experience <= gladiators::NEWCOMER_LIMIT))) {
            joins = transfers::come_alive(opponent);
            if (joins) g_Game->league().leaves(opponent.Id);
        }
        if (!joins) return false;

        joins->set_stat(STAT_HEALTH, shift.uniform(30, 60));
        joins->set_stat(STAT_TIREDNESS, shift.uniform(50, 100));
        joins->set_status(STATUS_ARENA);
        std::string text;
        if (unique) {
            text = "${name} also beat " + joins->FullName() + ", who had come to the arena to challenge her. ";
        }
        if (unique && shift.chance(10)) {
            joins->set_status(STATUS_SLAVE);
            text += joins->FullName() + "'s owner could not pay you your winnings, so he gave her to you instead. ";
        } else {
            text += joins->FullName() + " put up a good fight, and you offered her a place among your girls. She took it. ";
        }
        joins->AddMessage(joins->FullName() + " lost her fight against your girl " + girl.FullName() + " and is yours now.",
                          EImageBaseType::PROFILE, EVENT_DUNGEON);
        text += g_Game->household().arrive(joins, DUNGEON_NEWARENA);
        shift.data().EventMessage << "\n\n" << text << "\n";
        g_Game->push_message(girl.Interpolate(text), 0);
        return true;
    }
}

void ArenaFight::crowd_pays(cGirlShift& shift, double gold, double ticket, int league, bool rivals) const {
    const sGirl& girl = shift.girl();
    // it likes to see her in armor, her own or the arena's (Outfits.h)
    gold *= gladiators::appeal(girl) * outfits::armor_factor(shift.building(), girl) * shift.uniform(85, 115) / 100.0;
    shift.data().Earnings = static_cast<int>(gold);
    if (auto* arena = dynamic_cast<sArena*>(&shift.building())) {
        arena->record_fight(shift.data(), std::max(1, static_cast<int>(std::lround(gold / ticket))), static_cast<int>(gold), league, rivals);
    }
}

/// percent of the beaten beasts whose skin is the rare raw material of a masterpiece (ArenaKit.h)
constexpr int BEAST_TROPHY = 8;

FightBeasts::FightBeasts() : ArenaFight(JOB_FIGHTBEASTS, "ArenaFightBeasts.xml") {

}

sJobValidResult FightBeasts::on_is_valid(const sGirl& girl, bool night_shift) const {
    if (is_your_daughter(girl)) return {false, "Your daughter does not fight beasts. The league of the arena is open to her."};
    return ArenaFight::on_is_valid(girl, night_shift);
}

bool FightBeasts::CheckCanWork(cGirlShift& shift) const {
    if (!ArenaFight::CheckCanWork(shift)) return false;
    if (g_Game->storage().beasts() < 1) {
        shift.add_text("no-beasts");
        return false;    // not refusing
    }
    return true;
}


void FightBeasts::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    auto& ss = shift.data().EventMessage;

    const bool own_armor = girl.get_num_item_equiped(sInventoryItem::Armor) || kit::wears_armor(girl);
    const bool has_armor = own_armor || shift.chance(100 * outfits::share(shift.building()));
    bool has_wpn =
            girl.get_num_item_equiped(sInventoryItem::Weapon) + girl.get_num_item_equiped(sInventoryItem::SmWeapon) > 0 ||
            kit::grade(girl, kit::WEAPON, gladiators::style(girl)) > 0;

    if (!has_armor) {
        ss << "The crowd can't believe you sent ${name} out to fight without armor";
        if (!has_wpn) {
            ss << " or a weapon.";
        } else {
            ss << ". But at least she had a weapon.";
        }
    } else {
        ss << "${name} came out in armor";
        if (!has_wpn) {
            ss << " but didn't have a weapon.";
        } else {
            ss << " and with a weapon in hand. The crowd felt she was ready for battle.";
        }
    }
    ss << "\n \n";

    int enjoy = 0;

    const auto beast = gladiators::draw_beast();
    const auto strength = gladiators::strength(girl, beast);
    const auto result = gladiators::fight(girl, beast, true);
    tell_fight(shift, strength, result, beast, "");
    tire(shift);
    if (result.Won)
    {
        ss << "She won the fight.";
        enjoy += 3;
        int roll_max = girl.fame() + girl.charisma();
        roll_max /= 4;
        shift.data().Tips = shift.uniform(10, 10 + roll_max);
        girl.fame(2);
        if (shift.chance(BEAST_TROPHY)) {
            g_Game->armory().add_rare(1);
            ss << " Its skin was so fine that the workshop can make a masterpiece of it.";
        }
    } else {
        ss << "${name} was unable to win the fight.";
        enjoy -= 1;
        //Crazy: I feel there needs to be more of a bad outcome for losses added this... Maybe could use some more
        if (girl.is_sex_type_allowed(SKILL_BEASTIALITY) && !is_virgin(girl) && !is_your_daughter(girl)) {
            ss << " So as punishment you allow the beast to have its way with her.";
            enjoy -= 5;
            girl.libido(-2);
            girl.lust_release_spent();
            girl.beastiality(2);
            shift.set_image(EImageBaseType::RAPE_BEAST);
        } else {
            ss << " So you send your men in to cage the beast before it can harm her further.";
            girl.fame(-1);
        }
    }
    tell_wound(shift, result);

    int kills = shift.uniform(0, 2);                 // `J` how many beasts she kills 0-2
    if (g_Game->storage().beasts() < kills)    // or however many there are
        kills = g_Game->storage().beasts();
    if (kills < 0) kills = 0;                // can't gain any
    g_Game->storage().add_to_beasts(-kills);

    tell_pregnancy(shift);

    int roll = shift.d100();
    ss << "\n \n${name}";
    if (roll <= 15) {
        ss << " didn't like fighting beasts today.";
        enjoy -= 3;
    } else if (roll >= 90) {
        ss << " loved fighting beasts today.";
        enjoy += 3;
    } else {
        ss << " had a pleasant time fighting beasts today.";
        enjoy += 1;
    }
    shift.generate_event();

    crowd_pays(shift, gladiators::spectators(result.Hers, result.Others) * sArena::BEAST_TICKET *
                      (result.Won ? gladiators::WINNER_PAY : gladiators::LOSER_PAY), sArena::BEAST_TICKET, league::NUM_LEAGUES);

    girl.enjoyment(EActivity::FIGHTING, enjoy);
}

FightGirls::FightGirls() : ArenaFight(JOB_FIGHTARENAGIRLS, "ArenaFightGirls.xml") {

}

void FightGirls::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    const league::Present present = [&shift](const sGirl& other) {
        return other.m_Building == &shift.building() && gladiators::away(other).empty() && shift.shift().works(other, JOB_FIGHTARENAGIRLS);
    };
    if (g_Game->league().cup_week()) tournament(girl, shift, present);
    else round_of_league(girl, shift, present);
}

void FightGirls::round_of_league(sGirl& girl, cGirlShift& shift, const league::Present& present) const {
    auto& ss = shift.data().EventMessage;
    const auto bout = g_Game->league().fight(girl, present);
    if (!bout) {
        ss << "There was nobody left for ${name} to fight this week, so she had the night off.";
        girl.tiredness(-10);
        shift.generate_event();
        return;
    }
    const auto& result = bout->Result;
    if (bout->First) ss << "It was the first fight of ${name} in the league of the arena. Everybody starts in the qualification.\n\n";
    tell_fight(shift, bout->Strength, result, bout->Opponent, bout->Owner == league::EOwner::PLAYER ? ", who is yours, too" : "");
    tire(shift);

    if (bout->Rivals) ss << "The two are old rivals, and the stands were full of people who had come only for this fight.\n\n";
    if (!bout->House.empty()) {
        ss << "Your house and the one of " << bout->House << " had a bet on this fight, and the whole town wanted to see it. "
           << (result.Won ? "You have won the bet." : "You have lost the bet.") << "\n\n";
    }
    shift.add_line(result.Won ? "victory" : "defeat");
    const int enjoy = result.Won ? shift.uniform(1, 3) : -shift.uniform(1, 3);
    const int fame = result.Won ? shift.uniform(1, 4) : -shift.uniform(0, 2);
    ss << "\n" << bout->Standing;
    if (result.Won && bout->Owner != league::EOwner::PLAYER && bout->Owner != league::EOwner::RIVAL) loser_joins(girl, shift, bout->Opponent);
    tell_wound(shift, result);
    tell_pregnancy(shift);

    if (girl.has_active_trait(traits::EXHIBITIONIST) && shift.chance(15)) {
        ss
                << "A flamboyant fighter, ${name} fights with as little armor and clothing as possible, and sometimes takes something off in the middle of a match, to the enjoyment of many fans.\n";
    }

    if (girl.has_active_trait(traits::IDOL) && shift.chance(15)) {
        ss
                << "${name} has quite the following, and the Arena is almost always packed when she fights.  People just love to watch her in action.\n";
    }

    // Improve girl
    shift.generate_event();
    girl.fame(fame);
    girl.enjoyment(EActivity::FIGHTING, enjoy);

    const auto& pay = league::PAY[bout->League];
    crowd_pays(shift, (result.Won ? pay.Win : pay.Loss) / sArena::OWNER_SHARE, sArena::TICKETS[bout->League], bout->League, bout->Rivals || !bout->House.empty());
}

void FightGirls::tournament(sGirl& girl, cGirlShift& shift, const league::Present& present) const {
    auto& league = g_Game->league();
    auto& ss = shift.data().EventMessage;
    const auto run = league.cup_fight(girl, present);
    if (!run) {
        ss << "It was the night of the big tournament of " << league::organiser_name(league.organiser())
           << ". The league did not fight, and ${name} watched the best sixteen women and had a rest.";
        girl.tiredness(-20);
        shift.generate_event();
        return;
    }
    ss << "${name} was one of the sixteen women in the big tournament of " << league::organiser_name(league.organiser()) << ".\n\n"
       << run->Text << "\n";
    if (run->Won) ss << "She has won the tournament! The prize is " << run->Prize << " gold.";
    else ss << "She earned " << run->Prize << " gold.";
    tire(shift);
    tell_wound(shift, run->Last);
    tell_pregnancy(shift);
    shift.generate_event();
    girl.fame(run->Won ? 15 : 2 * run->Fights);
    girl.enjoyment(EActivity::FIGHTING, run->Won ? 5 : 1);
    shift.data().Earnings = run->Prize;     // she gets her share of it as of any earnings
}

double Racer::GetPerformance(const sGirl& girl, bool estimate) const {
    return m_PerformanceData.eval(girl, estimate, static_cast<float>(races::skills(girl)), 4.f);
}

sJobValidResult Racer::on_is_valid(const sGirl& girl, bool night_shift) const {
    if (const auto why_not = races::why_not_race(girl); !why_not.empty()) return {false, why_not};
    return cSimpleJob::on_is_valid(girl, night_shift);
}

bool Racer::CheckCanWork(cGirlShift& shift) const {
    const sGirl& girl = shift.girl();
    if (const int weeks = gladiators::weeks_wounded(girl)) {
        shift.add_literal("The healer of the arena does not let ${name} race before her wound has closed: this week" +
                          std::string(weeks > 1 ? " and the next." : "."));
        return false;    // not refusing
    }
    if (girl.health() < gladiators::TOO_HURT) {
        shift.add_literal("${name} is in no state to race. The healer of the arena sent her home to recover.");
        return false;
    }
    return true;
}

std::vector<sPractice> Racer::shift_practice(cGirlShift& shift) const {
    // in the week of the big race only the sixteen best race
    const auto* racer = g_Game->races().find(shift.girl());
    if (!racer || racer->RacedWeek != static_cast<int>(g_Game->get_weeks_played())) return {};
    return {{SKILL_ANIMALHANDLING, true}, {STAT_AGILITY}, {STAT_CONFIDENCE}, {STAT_CONSTITUTION}};
}

void Racer::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    auto& league = g_Game->league();
    auto& ss = shift.data().EventMessage;
    const league::Present present = [&shift](const sGirl& other) {
        // the girls of another arena have their shift before or after this one
        return other.m_Building == &shift.building() ? shift.shift().works(other, JOB_RACER) : races::planned(other);
    };
    const auto* result = g_Game->races().race(girl, present);
    if (!result) {
        ss << (league.cup_week() ? std::string("It was the day of the big race of ") + league::organiser_name(league.organiser()) +
                                   ", and ${name} watched the best sixteen women and had a rest."
                                 : "There was no race for ${name} this week, so she had the day off.");
        girl.tiredness(-10);
        shift.generate_event();
        return;
    }
    if (result->First) ss << "It was the first race of ${name}. Everybody starts in the qualification.\n\n";
    const bool won = result->Place == 0;
    if (result->Prize) {
        ss << "${name} was one of the sixteen women in the big race of " << league::organiser_name(league.organiser()) << ".\n\n" << result->Text << "\n";
        if (result->Champion) ss << "She has won the big race! The prize is " << result->Prize << " gold.";
        else ss << "She earned " << result->Prize << " gold.";
    } else {
        ss << "${name} drove in " << races::heat_name(result->League, result->Heat) << " of the " << league::name(result->League) << ".";
        if (result->Substitute) ss << " She took the place of a woman who could not come: she is paid like her, but the race does not count in the table.";
        ss << "\n\n" << result->Text << "\n";
        if (!result->Rival.empty()) ss << "Her old rival " << result->Rival << " raced against her, and the crowd paid a quarter more to see it.\n";
        if (!result->House.empty()) {
            ss << "Your house and the one of " << result->House << " had a bet on this race, and the crowd paid a quarter more to see it. "
               << (result->HouseWon ? "You have won the bet." : "You have lost the bet.") << "\n";
        }
        if (won) shift.add_line("victory");
        else if (result->Place == races::FIELD - 1) shift.add_line("last");
        ss << "\nShe came " << races::place_name(result->Place) << " of four";
        if (result->Points) ss << ": " << result->Points << (result->Points == 1 ? " point." : " points.");
        else ss << ".";
    }
    girl.tiredness(std::max(0, static_cast<int>((300 - shift.performance()) / 10)));    // as Stamina.cpp says
    tell_wound(shift, result->Wound, "race");
    if (result->HorseHurt && result->Horse.empty()) {
        ss << "\n\nOne of her rented horses was hurt. The lender takes it back and brings another one.";
    } else if (result->HorseHurt) {
        ss << "\n\nHer horse " << result->Horse << " was hurt and can not race for " << stable::WEEKS_HURT << " weeks.";
        g_Game->push_message("The horse " + result->Horse + " of " + girl.FullName() + " was hurt and can not race for " + std::to_string(stable::WEEKS_HURT) + " weeks.", COLOR_WARNING);
    }
    shift.generate_event();

    auto* arena = dynamic_cast<sArena*>(&shift.building());
    if (result->Prize) {
        girl.fame(result->Champion ? 15 : 2 * (result->Heat + 1));
        girl.enjoyment(EActivity::PHYSICAL, result->Champion ? 5 : 1);
        shift.data().Earnings = result->Prize;      // she gets her share of it as of any earnings
    } else {
        girl.fame(won ? shift.uniform(1, 4) : result->Place == 1 ? 1 : -shift.uniform(0, 1));
        girl.enjoyment(EActivity::PHYSICAL, won ? shift.uniform(1, 3) : result->Place == races::FIELD - 1 ? -1 : 0);
        const bool main = result->Heat == 0 && result->League < league::QUALIFICATION;
        const double gold = races::PAY[result->League][result->Place] / sArena::OWNER_SHARE * (main ? races::MAIN_PAY : 1.0) *
                            races::appeal(girl) * (result->Rival.empty() && result->House.empty() ? 1.0 : arena::RIVALS_PAY) * shift.uniform(85, 115) / 100.0;
        shift.data().Earnings = static_cast<int>(gold);
        if (arena) arena->record_race(shift.data(), *result, gold);
    }
    if (arena) arena->race_costs(result->Costs);
}

namespace {
    // the veteran who trained a girl for gold in the talk with her is gone; the arena makes the gladiators
    constexpr int GLADIATRIX_COMBAT = 50;
    constexpr int GLADIATRIX_STEP = 44;         // as school::TRAIT_STEP: 23 shifts
}

FightTraining::FightTraining() : cSimpleJob(JOB_FIGHTTRAIN, "ArenaFightTrain.xml") {
}

double FightTraining::GetPerformance(const sGirl& girl, bool estimate) const {
    if (estimate) {
        return (100 - girl.combat()) +
               (100 - girl.magic()) +
               (100 - girl.agility()) +
               (100 - girl.constitution()) +
               (100 - girl.strength());
    }

    return 0.0;
}

sJobValidResult FightTraining::IsJobValid(const sGirl& girl, bool night_shift) const {
    if (girl.combat() + girl.magic() + girl.agility() +
        girl.constitution() + girl.strength() >= 500)
    {
        return {false, "There is nothing more she can learn here, so ${name} takes the rest of the day off."};
    }
    return {true, {}};
}

void FightTraining::JobProcessing(sGirl& girl, cGirlShift& shift) const {
    int enjoy = 0;                                                //
    int train = 0;                                                // main skill trained
    int tcom = girl.combat();                                    // Starting level - train = 1
    int tmag = girl.magic();                                    // Starting level - train = 2
    int tagi = girl.agility();                                    // Starting level - train = 3
    int tcon = girl.constitution();                            // Starting level - train = 4
    int tstr = girl.strength();                                // Starting level - train = 5
    bool gaintrait = false;                                        // posibility of gaining a trait
    int skill = 0;                                                // gian for main skill trained
    int dirtyloss = shift.building().m_Filthiness / 100;                // training time wasted with bad equipment
    int sgCmb = 0, sgMag = 0, sgAgi = 0, sgCns = 0, sgStr = 0;    // gains per skill
    int roll_a = shift.d100();                                     // roll for main skill gain
    int roll_b = shift.d100();                                    // roll for main skill trained
    int roll_c = shift.d100();                                    // roll for enjoyment



    if (roll_a <= 5)       skill = 7;
    else if (roll_a <= 15) skill = 6;
    else if (roll_a <= 30) skill = 5;
    else if (roll_a <= 60) skill = 4;
    else                   skill = 3;
    /* */if (girl.has_active_trait(traits::QUICK_LEARNER)) { skill += 1; }
    else if (girl.has_active_trait(traits::SLOW_LEARNER)) { skill -= 1; }
    skill -= dirtyloss;
    shift.add_literal("The Arena is ");
    if (dirtyloss <= 0) shift.add_literal("clean and tidy.");
    if (dirtyloss == 1) shift.add_literal("dirty and the equipment has not been put back in its place.");
    if (dirtyloss == 2) shift.add_literal("messy. The equipment is damaged and strewn about the building.");
    if (dirtyloss == 3) shift.add_literal("filthy and some of the equipment is broken.");
    if (dirtyloss >= 4) shift.add_literal("in complete disarray and the equipment barely usable.");
    shift.add_literal("\n\n");
    if (skill < 1) skill = 1;    // always at least 1

    do {        // `J` New method of selecting what job to do
        /* */if (roll_b < 20 && tcom < 100) train = 1;    // combat
        else if (roll_b < 40 && tmag < 100) train = 2;    // magic
        else if (roll_b < 60 && tagi < 100) train = 3;    // agility
        else if (roll_b < 80 && tcon < 100) train = 4;    // constitution
        else if (roll_b < 100 && tstr < 100) train = 5;    // strength
        roll_b -= 10;
    } while (train == 0 && roll_b > 0);
    if (train == 0 || shift.chance(5)) gaintrait = true;

    auto& ss = shift.data().EventMessage;

    if (train == 1) { sgCmb = skill; ss << "She trains in general combat techniques.\n"; }  else sgCmb = shift.uniform(0, 1);
    if (train == 2) { sgMag = skill; ss << "She trains to control her magic.\n"; }          else sgMag = shift.uniform(0, 1);
    if (train == 3) { sgAgi = skill; ss << "She trains her agility.\n"; }                   else sgAgi = shift.uniform(0, 1);
    if (train == 4) { sgCns = skill; ss << "She works on her constitution.\n"; }            else sgCns = shift.uniform(0, 1);
    if (train == 5) { sgStr = skill; ss << "She lifts weights to get stronger.\n"; }        else sgStr = shift.uniform(0, 1);

    if (sgCmb + sgMag + sgAgi + sgCns + sgStr > 0)
    {
        ss << "She managed to gain:\n";
        if (sgCmb > 0) { ss << sgCmb << " Combat\n";        girl.combat(sgCmb); }
        if (sgMag > 0) { ss << sgMag << " Magic\n";         girl.magic(sgMag); }
        if (sgAgi > 0) { ss << sgAgi << " Agility\n";       girl.agility(sgAgi); }
        if (sgCns > 0) { ss << sgCns << " Constitution\n";  girl.constitution(sgCns); }
        if (sgStr > 0) { ss << sgStr << " Strength\n";      girl.strength(sgStr); }
    }

    // her first training writes down her experience, or the trait below would make her a veteran
    gladiators::train(girl);
    if (const auto learned = gladiators::practise(girl); !learned.empty()) ss << learned << "\n";
    if (girl.combat() >= GLADIATRIX_COMBAT) {
        cGirls::PossiblyGainNewTrait(girl, traits::GLADIATRIX, GLADIATRIX_STEP, "Her training has turned ${name} into a Gladiatrix.",
                                     EImageBaseType::COMBAT, EVENT_GOODNEWS);
    }

    int trycount = 20;
    while (gaintrait && trycount > 0)    // `J` Try to add a trait
    {
        trycount--;
        switch (shift.uniform(0, 9)) {
            case 0:
                if (girl.lose_trait(traits::FRAGILE)) {
                    ss << "She has had to heal from so many injuries you can't say she is fragile anymore.";
                    gaintrait = false;
                } else if (girl.gain_trait(traits::TOUGH)) {
                    ss << "She has become pretty Tough from her training.";
                    gaintrait = false;
                }
                break;
            case 1:
                if (girl.gain_trait(traits::ADVENTURER)) {
                    ss << "She has been in enough tough spots to consider herself an Adventurer.";
                    gaintrait = false;
                }
                break;
            case 2:
                if (girl.any_active_trait({traits::NERVOUS, traits::MEEK, traits::DEPENDENT})) {
                    if (girl.lose_trait(traits::NERVOUS, 50)) {
                        ss << "She seems to be getting over her Nervousness with her training.";
                        gaintrait = false;
                    } else if (girl.lose_trait(traits::MEEK, 50)) {
                        ss << "She seems to be getting over her Meakness with her training.";
                        gaintrait = false;
                    } else if (girl.lose_trait(traits::DEPENDENT, 50)) {
                        ss << "She seems to be getting over her Dependancy with her training.";
                        gaintrait = false;
                    }
                } else {
                    if (girl.gain_trait(traits::AGGRESSIVE, 50)) {
                        ss << "She is getting rather Aggressive from her enjoyment of combat.";
                        gaintrait = false;
                    } else if (girl.gain_trait(traits::FEARLESS, 50)) {
                        ss << "She is getting rather Fearless from her enjoyment of combat.";
                        gaintrait = false;
                    } else if (girl.gain_trait("Audacity", 50)) {
                        ss << "She is getting rather Audacious from her enjoyment of combat.";
                        gaintrait = false;
                    }
                }
                break;
            case 3:
                if (girl.gain_trait("Strong")) {
                    ss << "She is getting rather Strong from handling heavy weapons and armor.";
                    gaintrait = false;
                }
                break;
            case 4:
                break;
            case 5:

                break;
            case 6:

                break;

            default:
                break;    // no trait gained
        }
    }


    /*

    Small Scars
    Cool Scars
    Horrific Scars
    Bruises
    Idol
    Agile
    Fleet of Foot
    Clumsy
    Strong
    Merciless
    Delicate
    Brawler
    Assassin
    Masochist
    Sadistic
    Tsundere
    Twisted
    Yandere


    Missing Nipple

    Muggle
    Weak Magic
    Strong Magic
    Powerful Magic

    Broken Will
    Iron Will

    Eye Patch
    One Eye

    Shy
    Missing Teeth


    No Arms
    One Arm
    No Hands
    One Hand
    Missing Finger
    Missing Fingers

    No Feet
    No Legs
    One Foot
    One Leg
    Missing Toe
    Missing Toes


    Muscular
    Plump
    Great Figure



    */

    if (girl.is_pregnant()) {
        if (girl.strength() >= 60) {
            ss
                    << "\n \nAll that training proved to be quite exhausting for a pregnant girl, even for one as strong as ${name} .\n";
        } else {
            ss << "\n \nAll that training proved to be quite exhausting for a pregnant girl like ${name} .\n";
        }
        girl.tiredness(10 - girl.strength() / 20);
    }


    //enjoyed the work or not
    /* */if (roll_c <= 10) {
        enjoy -= shift.uniform(1, 3);
        ss << "\n";
    }
    else if (roll_c >= 90) {
        enjoy += shift.uniform(1, 3);
        ss << "\n";
    }
    else /*             */    {
        enjoy += shift.uniform(0, 1);
        ss << "\nOtherwise, the shift passed uneventfully.";
    }
    girl.enjoyment(EActivity::FIGHTING, enjoy);

    shift.building().m_Filthiness += 2;    // fighting is dirty
    shift.data().Wages += (skill * 5); // `J` Pay her more if she learns more

    // Improve stats
    int xp = 5 + skill;

    if (girl.has_active_trait(traits::QUICK_LEARNER)) { xp += 2; }
    else if (girl.has_active_trait(traits::SLOW_LEARNER)) { xp -= 2; }

    girl.exp(shift.uniform(1, xp));
}

class cBlacksmithJob : public GenericCraftingJob {
public:
    cBlacksmithJob();
    void DoWorkEvents(sGirl& girl, cGirlShift& shift) const override;
};

class cCobblerJob : public GenericCraftingJob {
public:
    cCobblerJob();
    void DoWorkEvents(sGirl& girl, cGirlShift& shift) const override;
};

class cJewelerJob : public GenericCraftingJob {
public:
    cJewelerJob();
    void DoWorkEvents(sGirl& girl, cGirlShift& shift) const override;
};


cBlacksmithJob::cBlacksmithJob() :
        GenericCraftingJob(JOB_BLACKSMITH, "ArenaBlacksmith.xml") {

}

void cBlacksmithJob::DoWorkEvents(sGirl& girl, cGirlShift& shift) const {
    int tired = (300 - (int)shift.performance());    // this gets divided in roll_a by (8, 10 or 12) so it will end up around 0-40 tired
    int roll_a = shift.uniform(0, 100) + (shift.performance()- 75) / 20;
    int roll_b = shift.uniform(0, 100);
    if (roll_a <= 10)
    {
        tired /= 8;
        shift.data().Enjoyment -= shift.uniform(0, 3);
        if (roll_b < 10)    // fire
        {
            int fire = std::max(0, shift.rng().bell(-2, 10));
            shift.building().m_Filthiness += fire * 2;
            craft_points(shift) *= (1 - fire * 0.1);
            if (girl.pcfear() > 20) girl.pcfear(fire / 2);    // she is afraid you will get mad at her
            shift.add_literal("She accidentally started a fire");
            if (fire < 3)       shift.add_literal(" but it was quickly put out.");
            else if (fire < 6)  shift.add_literal(" that destroyed several racks of equipment.");
            else if (fire < 10) shift.add_literal(" that destroyed most of the equipment she had made.");
            else                shift.add_literal(" destroying everything she had made.");

            if (fire > 5) g_Game->push_message(girl.FullName() + " accidentally started a large fire while working as a Blacksmith at the Workshop.", COLOR_WARNING);
        }
        else if (roll_b < 30)    // injury
        {
            girl.health(-(1 + shift.uniform(0, 5)));
            craft_points(shift) *= 0.8;
            if (girl.magic() > 50 && girl.mana() > 20)
            {
                girl.mana(-shift.uniform(10, 20));
                shift.add_literal("While trying to enchant an item, the magic rebounded on her.");
            }
            else
                shift.add_literal("She burnt herself in the heat of the forge.");
            if (girl.is_dead())
            {
                shift.add_literal(" It killed her.");
                g_Game->push_message(girl.FullName() + " was killed in an accident while working as a Blacksmith at the Workshop.", COLOR_WARNING);
            }
            else shift.add_literal(".");
        }

        else    // unhappy
        {
            shift.add_literal("She did not like working in the workshop today.");
            girl.happiness(-shift.uniform(0, 11));
        }
    }
    else if (roll_a >= 90)
    {
        tired /= 12;
        craft_points(shift) *= 1.1;
        shift.data().Enjoyment += shift.uniform(0, 3);
        if (roll_b < 50) shift.add_literal("She kept a steady pace of hammer blows by humming a pleasant tune.");
        else             shift.add_literal("She had a great time working today.");
    }
    else
    {
        tired /= 10;
        shift.data().Enjoyment += shift.uniform(0, 2);
        shift.add_literal("The shift passed uneventfully.");
    }
    shift.add_literal("\n\n");
}

cCobblerJob::cCobblerJob() :
        GenericCraftingJob(JOB_COBBLER, "ArenaCobbler.xml") {
}

void cCobblerJob::DoWorkEvents(sGirl& girl, cGirlShift& shift) const {
    auto& ss = shift.data().EventMessage;
    int tired = (300 - (int)shift.performance());    // this gets divided in roll_a by (10, 12 or 14) so it will end up around 0-23 tired
    int roll_a = shift.uniform(0, 100) + (shift.performance() - 75) / 20;
    int roll_b = shift.uniform(0, 100);
    if (roll_a <= 10)
    {
        tired /= 10;
        shift.data().Enjoyment -= shift.uniform(0, 3);
        if (roll_b < 20)    // injury
        {
            girl.health(-shift.uniform(1, 5));
            craft_points(shift) *= 0.8;
            if (girl.magic() > 50 && girl.mana() > 20)
            {
                girl.mana(-shift.uniform(10, 20));
                ss << "While trying to enchant an item, the magic rebounded on her";
            }
            else
                ss << "She hurt herself while making items";
            if (girl.is_dead())
            {
                ss << " killing her.";
                g_Game->push_message(girl.FullName() + " was killed in an accident while working as a Cobbler at the Workshop.", COLOR_WARNING);
            }
            else ss << ".";
        }

        else    // unhappy
        {
            ss << "She did not like";
            ss << shift.rng().select_text({" making shoes today.", " working with animal hides today."});
            girl.happiness(-shift.uniform(0, 11));
        }
    }
    else if (roll_a >= 90)
    {
        tired /= 14;
        craft_points(shift) *= 1.1;
        shift.data().Enjoyment += shift.uniform(0, 3);
        if (roll_b < 50) ss << "She kept a steady pace with her needle work by humming a pleasant tune.";
        else             ss << "She had a great time working today.";
    }
    else
    {
        tired /= 12;
        shift.data().Enjoyment += shift.uniform(0, 2);
        ss << "The shift passed uneventfully.";
    }
    ss << "\n \n";
}

cJewelerJob::cJewelerJob() :
        GenericCraftingJob(JOB_JEWELER, "ArenaJeweler.xml") {
}

void cJewelerJob::DoWorkEvents(sGirl& girl, cGirlShift& shift) const {
    auto& ss = shift.data().EventMessage;
    int tired = (300 - (int)shift.performance());    // this gets divided in roll_a by (8, 10 or 12) so it will end up around 0-40 tired
    int roll_a = shift.uniform(0, 100) + (shift.performance() - 75) / 20;
    int roll_b = shift.uniform(0, 100);
    if (roll_a <= 10)
    {
        tired /= 8;
        shift.data().Enjoyment -= shift.uniform(0, 3);
        if (roll_b < 10)    // fire
        {
            int fire = std::max(0, shift.rng().bell(-2, 10));
            shift.building().m_Filthiness += fire * 2;
            craft_points(shift) *= 1.0 - fire * 0.1;
            if (girl.pcfear() > 20) girl.pcfear(fire / 2);    // she is afraid you will get mad at her
            ss << "She accidentally started a fire";
            /* */if (fire < 3)    ss << " but it was quickly put out.";
            else if (fire < 6)    ss << " that destroyed several racks of equipment.";
            else if (fire < 10)    ss << " that destroyed most of the equipment she had made.";
            else /*          */    ss << " destroying everything she had made.";

            if (fire > 5) g_Game->push_message(girl.FullName() + " accidentally started a large fire while working as a Jeweler at the Workshop.", COLOR_WARNING);
        }
        else if (roll_b < 30)    // injury
        {
            girl.health(-shift.uniform(1, 6));
            craft_points(shift) *= 0.8;
            if (girl.magic() > 50 && girl.mana() > 20)
            {
                girl.mana(-shift.uniform(10, 20));
                ss << "While trying to enchant an item, the magic rebounded on her";
            }
            else
                ss << "She burnt herself in the heat of the forge";
            if (girl.is_dead())
            {
                ss << " killing her.";
                g_Game->push_message(girl.FullName() + " was killed in an accident while working as a Jeweler at the Workshop.", COLOR_WARNING);
            }
            else ss << ".";
        }

        else    // unhappy
        {
            ss << "She did not like working in the workshop today.";
            girl.happiness(-shift.uniform(0, 11));
        }
    }
    else if (roll_a >= 90)
    {
        tired /= 12;
        craft_points(shift) *= 1.1;
        shift.data().Enjoyment += shift.uniform(0, 3);
        if (roll_b < 50) ss << "She kept a steady pace of hammer blows by humming a pleasant tune.";
        else             ss << "She had a great time working today.";
    }
    else
    {
        tired /= 10;
        shift.data().Enjoyment += shift.uniform(0, 2);
        ss << "The shift passed uneventfully.";
    }
    ss << "\n \n";
}



void RegisterArenaJobs(cJobManager& mgr) {
    mgr.register_job(std::make_unique<CityGuard>());
    mgr.register_job(std::make_unique<FightBeasts>());
    mgr.register_job(std::make_unique<FightGirls>());
    mgr.register_job(std::make_unique<FightTraining>());
    mgr.register_job(std::make_unique<Racer>());
    mgr.register_job(std::make_unique<AnnouncerJob>());
    mgr.register_job(std::make_unique<cBlacksmithJob>());
    mgr.register_job(std::make_unique<cCobblerJob>());
    mgr.register_job(std::make_unique<cJewelerJob>());
}
