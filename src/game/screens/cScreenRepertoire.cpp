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

#include "cScreenRepertoire.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include "buildings/theatre/cTheatre.h"
#include "character/sGirl.h"
#include "character/willingness.h"
#include "interface/TableCells.h"
#include "interface/constants.h"
#include "jobs/cJobManager.h"
#include "Establishment.h"
#include "IGame.h"
#include "Factions.h"
#include "HeroPlay.h"
#include "TheatrePatrons.h"

using namespace theatre;

namespace {
    std::string percent(double value) {
        return std::to_string(static_cast<int>(std::lround(value))) + "%";
    }

    std::string quoted(const sPlay& play) {
        return "\"" + play.Title + "\" (" + play.kind() + ")";
    }

    const char* content_of(int intensity) {
        switch (intensity) {
            case 0: return "Clean";
            case 1: return "Flirting";
            case 2: return "Teasing";
            case 3: return "Caresses";
            default: return "Sex";
        }
    }

    std::string role_name(int role) {
        return role == 0 ? "Lead" : "Role " + std::to_string(role + 1);
    }

    FormattedCellData grade_cell(double performance) {
        const int grade = establishment::grade_of(performance);
        return FormattedCellData{static_cast<int>(performance), establishment::grade_letter(grade)};
    }

    FormattedCellData learning_cell(const sGirl& girl) {
        return mk_percent(static_cast<int>(std::lround(100 * learning(girl))));
    }

    FormattedCellData refuse_cell(const sGirl& girl, EGenre genre) {
        const auto result = willingness::evaluate(girl, role_demand(genre));
        if (willingness::is_forced(girl)) {
            const bool against = result.MissingExact + result.FearMissing > 0;
            return FormattedCellData{0, against ? "forced" : "0%"};
        }
        return mk_percent(result.Chance);
    }

    std::string part_in(const sPlay* play, std::uint64_t id) {
        if (!play) return {};
        const int role = play->role_of(id);
        if (role >= 0) return role == 0 ? "lead" : "role " + std::to_string(role + 1);
        if (play->Understudy == id) return "understudy";
        return {};
    }

    sGirl* director_of(sTheatre& theatre) {
        return theatre.girls().get_first_girl([](const sGirl& girl) {
            return !girl.is_dead() && girl.m_DayJob == JOB_DIRECTOR;
        });
    }

    /// Which patrons of the theatre love the genre and which cannot sit through it, and how many could still come.
    std::string patrons_of(const sTheatre& th, EGenre genre_id) {
        namespace tp = theatre::patrons;
        std::vector<std::string> love, beyond;
        for (const auto& m : th.patrons().members()) {
            if (m.Patron < 0 || m.Patron >= static_cast<int>(tp::all().size())) continue;
            const tp::sPatron& p = tp::all()[m.Patron];
            const int points = tp::genre_points(p, genre_id);
            if (points > 0) love.push_back(p.Name);
            else if (points < 0) beyond.push_back(p.Name);
        }
        const auto names = [](const std::vector<std::string>& list) {
            std::string text;
            for (std::size_t i = 0; i < list.size(); ++i) {
                text += (i == 0 ? "" : (i + 1 == list.size() ? " and " : ", ")) + list[i];
            }
            return text;
        };
        std::stringstream ss;
        if (!love.empty() || !beyond.empty()) {
            ss << "Your patrons: ";
            if (!love.empty()) ss << names(love) << (love.size() == 1 ? " loves" : " love") << " it";
            if (!love.empty() && !beyond.empty()) ss << "; ";
            if (!beyond.empty()) ss << names(beyond) << " cannot sit through it";
            ss << ". ";
        }
        const int week = g_Game ? static_cast<int>(g_Game->get_weeks_played()) : 0;
        const int lovers = th.patrons().could_come(genre_id, week, true);
        const int others = th.patrons().could_come(genre_id, week, false) - lovers;
        ss << "Of those who may still come, " << lovers << (lovers == 1 ? " loves" : " love") << " it, " << others
           << (others == 1 ? " more sits" : " more sit") << " through it.";
        return ss.str();
    }
}

cScreenRepertoire::cScreenRepertoire() = default;

sTheatre* cScreenRepertoire::theatre() const {
    return dynamic_cast<sTheatre*>(&active_building());
}

sPlay* cScreenRepertoire::shown_play() const {
    sTheatre* th = theatre();
    if (!th) return nullptr;
    return m_ShowNext ? th->next() : th->current();
}

void cScreenRepertoire::setup_callbacks() {
    SetButtonCallback(m_ExpandBtn_id, [this]() {
        if (!theatre()->expand_hall()) {
            push_message("You cannot pay for ten more seats.", COLOR_WARNING);
        }
        update_hall();
    });
    SetButtonCallback(m_PremiereBtn_id, [this]() {
        theatre()->premiere();
        m_ShowNext = false;
        init(false);
    });
    SetButtonCallback(m_ChooseBtn_id, [this]() {
        const int sel = GetSelectedItemFromList(m_OffersList_id);
        if (sel < 0 || sel >= static_cast<int>(theatre()->offers().size())) return;
        const sPlay& offer = theatre()->offers()[sel];
        const sGirl* champion = heroplay::girl_of(offer);
        if (!champion) {
            choose_offer(sel, false);
            return;
        }
        // the only question about it: she plays or she fights
        input_choice("Should " + champion->FullName() + " play herself in the week of the premiere? Many more people come, and she becomes more famous, "
                     "but she does not fight that week. In the week of the big tournament she fights, and plays a week later.",
                     {"She plays herself", "An actress plays her", "Not this play"}, [this, sel](int choice) {
            if (choice == 0 || choice == 1) choose_offer(sel, choice == 0);
        });
    });
    SetButtonCallback(m_ShowCurrentBtn_id, [this]() { m_ShowNext = false; update_cast(); update_buttons(); });
    SetButtonCallback(m_ShowNextBtn_id, [this]() { m_ShowNext = true; update_cast(); update_buttons(); });
    SetButtonCallback(m_AssignBtn_id, [this]() { cast_selected(); });
    SetButtonCallback(m_RemoveBtn_id, [this]() { remove_selected(); });
    SetButtonCallback(m_AutoCastBtn_id, [this]() {
        if (sPlay* play = shown_play()) theatre()->auto_cast(*play);
        update_cast();
        update_buttons();
    });

    SetListBoxSelectionCallback(m_OffersList_id, [this](int) { update_offer_text(); update_buttons(); });
    SetListBoxSelectionCallback(m_CastList_id, [this](int) { update_buttons(); });
    SetListBoxSelectionCallback(m_ActressList_id, [this](int) { update_buttons(); });
}

void cScreenRepertoire::choose_offer(int index, bool guest) {
    sTheatre& th = *theatre();
    const bool heroic = index < static_cast<int>(th.offers().size()) && th.offers()[index].heroic();
    if (!th.choose_offer(index, guest)) {
        push_message(heroic ? "She wants " + std::to_string(heroplay::STORY_PRICE) + " gold for her story, and you do not have it."
                            : std::string("The city hall will not grant the licence for sex on the stage now."), COLOR_WARNING);
        return;
    }
    th.auto_cast(*th.next());
    m_ShowNext = true;
    init(false);
}

void cScreenRepertoire::init(bool back) {
    Focused();
    sTheatre* th = theatre();
    if (!th) return;
    if (m_ShowNext && !th->next()) m_ShowNext = false;
    if (!m_ShowNext && !th->current()) m_ShowNext = th->next() != nullptr;
    EditTextItem(th->name(), m_TheatreName_id);
    update_hall();
    update_plays();
    update_offers();
    update_cast();
    update_patrons();
    update_buttons();
}

void cScreenRepertoire::update_patrons() {
    namespace tp = theatre::patrons;
    const sTheatre& th = *theatre();
    std::stringstream ss;
    ss << "The nobility: " << factions::standing_text(g_Game->factions().standing(factions::EFaction::NOBILITY));
    if (const int noble = th.last_week().Nobility; noble > 0) {
        ss << ", " << noble / 10 << "." << noble % 10 << " points from here last week";
    }
    ss << ". A cast of grade C or better and content patrons win it over.\n";
    const auto& members = th.patrons().members();
    if (members.empty()) {
        ss << "No patron supports the theatre yet. Patrons hear of a theatre with fame " << tp::OFFER_FAME << " (now "
           << static_cast<int>(th.m_Fame) << ") and come after a performance they saw. Each loves a genre and a type of actress.";
    }
    for (const auto& m : members) {
        if (m.Patron < 0 || m.Patron >= static_cast<int>(tp::all().size())) continue;
        const tp::sPatron& p = tp::all()[m.Patron];
        ss << p.Name << " (" << genre(p.Genre).Name;
        if (tp::type_name(p.Likes)[0]) ss << ", " << tp::type_name(p.Likes);
        if (tp::type_name(p.Dislikes)[0]) ss << ", not " << tp::type_name(p.Dislikes);
        ss << ", grade " << establishment::grade_letter(p.Grade) << "): " << tp::mood_text(m.Attitude) << " "
           << m.Attitude;
        if (m.LastGift > 0) ss << ", gave " << m.LastGift << " gold";
        ss << "\n";
    }
    EditTextItem(ss.str(), m_PatronsTxt_id);
}

void cScreenRepertoire::update_hall() {
    const sTheatre& th = *theatre();
    std::stringstream ss;
    const auto upkeep_text = [](int seats) {
        const int upkeep = hall_upkeep(seats);
        return upkeep > 0 ? "upkeep " + std::to_string(upkeep) + " gold a week" : std::string("no upkeep");
    };
    ss << "Hall: " << th.seats() << " seats, " << EVENINGS << " evenings a week, " << upkeep_text(th.seats())
       << ". Fame: " << static_cast<int>(th.m_Fame) << ".";
    if (th.can_expand()) {
        ss << "\nWith " << th.seats() + SEATS_STEP << " seats: " << upkeep_text(th.seats() + SEATS_STEP) << ", "
           << th.expansion_cost() << " gold to build.";
        // whether they would sell: how many wanted to come last week
        if (const auto& week = th.last_week(); week.Played) {
            const int unseated = static_cast<int>(std::lround(week.Show.Demand)) - week.Show.Capacity;
            if (unseated > 0) ss << " Last week " << unseated << " people found no seat.";
            else ss << " Last week " << week.Show.Capacity - week.Show.Spectators << " seats stayed empty.";
        }
    } else {
        ss << "\nThe hall cannot grow any more.";
    }
    EditTextItem(ss.str(), m_HallTxt_id);
    DisableWidget(m_ExpandBtn_id, !th.can_expand());
}

void cScreenRepertoire::update_plays() {
    sTheatre& th = *theatre();
    std::stringstream ss;
    if (const sPlay* play = th.current()) {
        ss << quoted(*play) << ", " << play->Roles << " roles, played " << play->Weeks << " week"
           << (play->Weeks == 1 ? "" : "s") << ", " << percent(play->Rehearsed) << " polished.";
        if (play->Weeks > 0) {
            ss << "\nLast week: " << play->Spectators << " of " << th.seats() * EVENINGS << " seats, " << play->Revenue
               << " gold. In all: " << play->TotalSpectators << " spectators, " << play->TotalRevenue << " gold.";
        }
        if (!th.may_play(*play)) {
            ss << "\nThe city hall has withdrawn the licence: it is not played until the city hall grants it again.";
        } else if (play->info().Licence > 0) {
            ss << "\nThe city hall wants " << play->info().Licence << " gold a week for the licence.";
        }
    } else {
        ss << "Nothing is playing. Choose a play on offer and rehearse it.";
    }
    EditTextItem(ss.str(), m_CurrentTxt_id);

    ss.str("");
    if (const sPlay* play = th.next()) {
        ss << quoted(*play) << ": " << percent(play->Rehearsed) << " learned";
        if (th.last_week().Rehearsal > 0) ss << " (+" << percent(th.last_week().Rehearsal) << " last week)";
        ss << ".\nIt can open from " << PREMIERE_FROM << "% and opens by itself at 100%.";
        if (!play->fully_cast()) ss << " Some roles have nobody.";
        if (!th.may_play(*play)) ss << " It cannot open without the licence of the city hall.";
    } else {
        ss << "Nothing is in rehearsal.";
    }
    EditTextItem(ss.str(), m_NextTxt_id);
}

void cScreenRepertoire::update_offers() {
    const int selected = GetSelectedItemFromList(m_OffersList_id);
    ClearListBox(m_OffersList_id);
    const auto& offers = theatre()->offers();
    for (int i = 0; i < static_cast<int>(offers.size()); ++i) {
        const sPlay& offer = offers[i];
        const int takings = theatre()->estimate(offer).Revenue - offer.info().Licence;
        AddToListBox(m_OffersList_id, i, std::vector<FormattedCellData>{
                mk_text(offer.kind()), mk_text(offer.Title), mk_num(offer.Roles),
                FormattedCellData{offer.info().Intensity, content_of(offer.info().Intensity)},
                mk_percent(offer.Difficulty), mk_percent(offer.Effects), mk_num(takings)});
    }
    if (selected >= 0 && selected < static_cast<int>(offers.size())) {
        SetSelectedItemInList(m_OffersList_id, selected, false);
    }
    update_offer_text();
}

void cScreenRepertoire::update_offer_text() {
    const int sel = GetSelectedItemFromList(m_OffersList_id);
    sTheatre& th = *theatre();
    if (sel < 0 || sel >= static_cast<int>(th.offers().size())) {
        EditTextItem("Pick a play on offer to see what it asks for.", m_OfferTxt_id);
        return;
    }
    const sPlay& offer = th.offers()[sel];
    const sGenre& info = offer.info();
    std::stringstream ss;
    if (offer.heroic()) {
        const sGirl* champion = heroplay::girl_of(offer);
        ss << "The story of " << offer.About << ", who won the big tournament of the arena. " << offer.Roles << " roles. The town wants to see it: "
           << std::lround(100 * heroplay::INTEREST) << "% more interest. ";
        if (champion) ss << "While it is played, she becomes more famous and " << std::lround(100 * heroplay::CROWD) << "% more people come to her fights.";
        else ss << "She is not yours, so she wants " << heroplay::STORY_PRICE << " gold for her story.";
        ss << " You can rehearse such a play once a year.";
    } else {
        ss << info.Description << " " << offer.Roles << " roles.";
    }
    if (info.ChurchTenths > 0) {
        ss << " The church minds it: " << (info.ChurchTenths % 10 ? std::to_string(info.ChurchTenths / 10) + "." +
                                           std::to_string(info.ChurchTenths % 10)
                                         : std::to_string(info.ChurchTenths / 10))
           << " of its standing a week it is played.";
    }
    if (info.Licence > 0) {
        const int standing = g_Game->factions().standing(factions::EFaction::CITY_HALL);
        ss << " It needs a licence of the city hall, " << info.Licence << " gold a week: ";
        if (th.licensed()) ss << "the theatre holds it.";
        else if (th.licence_available()) ss << "the city hall grants it (standing " << standing << ").";
        else ss << "the city hall grants it only from a standing of " << LICENCE_FROM << ", now " << standing << ".";
    }
    if (const sPlay* next = th.next()) {
        ss << " Rehearsing it drops " << quoted(*next);
        if (next->Rehearsed > 0) ss << ", " << percent(next->Rehearsed) << " learned";
        ss << ".";
    }

    // how long your theatre would rehearse it: the best actresses for its roles and the director
    sGirl* director = director_of(th);
    if (!director) {
        ss << "\nWithout a director nothing is rehearsed.";
    } else {
        std::vector<std::pair<double, double>> cast;      // performance, learning
        for (sGirl* girl : th.actresses()) {
            cast.emplace_back(theatre_role_performance(*girl, offer.Genre, true), learning(*girl));
        }
        std::sort(cast.begin(), cast.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        double sum = 0;
        for (int i = 0; i < offer.Roles && i < static_cast<int>(cast.size()); ++i) sum += cast[i].second;
        const double director_performance = g_Game->job_manager().get_job(JOB_DIRECTOR)->GetPerformance(*director, true);
        const double gain = rehearsal_gain(offer, sum / offer.Roles, director_tempo(*director, director_performance));
        if (gain <= 0) {
            ss << "\nYou have no actresses to rehearse it.";
        } else {
            ss << "\nWith your best actresses it can open in " << static_cast<int>(std::ceil(PREMIERE_FROM / gain))
               << " weeks and is fully learned in " << static_cast<int>(std::ceil(100 / gain)) << ".";
        }
        if (static_cast<int>(cast.size()) < offer.Roles) {
            ss << " You have " << cast.size() << " actresses for its " << offer.Roles << " roles.";
        }
    }

    // the overview (stage 4d): what the town would make of it, and the patrons
    const sShowResult show = th.estimate(offer);
    ss.precision(1);
    ss << std::fixed << "\nWith them (grade " << establishment::grade_letter(establishment::grade_of(2 * show.Quality))
       << ") and your crew: about " << show.Spectators << " of " << show.Capacity << " seats at " << show.Ticket
       << " gold, " << show.Revenue << " gold in its first week";
    ss.precision(0);
    if (info.Licence > 0) ss << " (less " << info.Licence << " for the licence)";
    ss << ". Interest falls " << std::lround(100 * info.Decay) << "% a week.";
    const double fullness = fame_fullness(show.Spectators, show.Capacity);
    if (fullness < EMPTY_HOUSE) ss << " So empty a hall costs the theatre fame.";
    else if (fullness >= 0.95) ss << " A full house raises the fame of the theatre.";
    ss << "\n" << patrons_of(th, offer.Genre);
    EditTextItem(ss.str(), m_OfferTxt_id);
}

void cScreenRepertoire::update_cast() {
    sTheatre& th = *theatre();
    const int selected_role = GetSelectedItemFromList(m_CastList_id);
    const int selected_actress = GetSelectedItemFromList(m_ActressList_id);
    ClearListBox(m_CastList_id);
    ClearListBox(m_ActressList_id);
    m_Actresses = th.actresses();

    sPlay* play = shown_play();
    if (!play) {
        EditTextItem("Cast: no play", m_CastHeading_id);
        EditTextItem("Choose a play on offer to rehearse it.", m_CastTxt_id);
        return;
    }
    EditTextItem(std::string(m_ShowNext ? "Cast in rehearsal: " : "Cast now playing: ") + quoted(*play),
                 m_CastHeading_id);
    play->Cast.resize(play->Roles, 0);

    auto girl_of = [&](std::uint64_t id) -> sGirl* {
        if (id == 0) return nullptr;
        return th.girls().get_first_girl([id](const sGirl& girl) { return girl.GetID() == id; });
    };
    auto add_row = [&](int row, const std::string& role, std::uint64_t id) {
        sGirl* girl = girl_of(id);
        if (!girl) {
            AddToListBox(m_CastList_id, row, std::vector<FormattedCellData>{
                    mk_text(role), mk_text("-"), mk_text(""), mk_text(""), mk_text("")}, COLOR_WARNING);
            return;
        }
        AddToListBox(m_CastList_id, row, std::vector<FormattedCellData>{
                mk_text(role), mk_text(girl->FullName()),
                grade_cell(theatre_role_performance(*girl, play->Genre, true)),
                learning_cell(*girl), refuse_cell(*girl, play->Genre)});
    };
    int empty = 0;
    for (int role = 0; role < play->Roles; ++role) {
        add_row(role, role_name(role), play->Cast[role]);
        if (play->Cast[role] == 0) ++empty;
    }
    add_row(play->Roles, "Understudy", play->Understudy);
    if (selected_role >= 0 && selected_role <= play->Roles) SetSelectedItemInList(m_CastList_id, selected_role, false);

    for (int i = 0; i < static_cast<int>(m_Actresses.size()); ++i) {
        const sGirl& girl = *m_Actresses[i];
        AddToListBox(m_ActressList_id, i, std::vector<FormattedCellData>{
                mk_text(girl.FullName()), grade_cell(theatre_role_performance(girl, play->Genre, true)),
                learning_cell(girl), refuse_cell(girl, play->Genre),
                mk_text(theatre::patrons::types_text(girl.m_FetishTypes)), mk_text(part_in(th.current(), girl.GetID())),
                mk_text(part_in(th.next(), girl.GetID()))},
                play->in_cast(girl.GetID()) ? COLOR_NEUTRAL2 : COLOR_NEUTRAL);
    }
    if (selected_actress >= 0 && selected_actress < static_cast<int>(m_Actresses.size())) {
        SetSelectedItemInList(m_ActressList_id, selected_actress, false);
    }

    std::stringstream ss;
    if (empty > 0) ss << empty << " of the " << play->Roles << " roles have nobody. ";
    if (m_Actresses.empty()) ss << "Only the girls on the Actress job can be cast.";
    else ss << "Only the girls on the Actress job can be cast. One girl can play in both plays: she rehearses by day "
               "and plays at night.";
    EditTextItem(ss.str(), m_CastTxt_id);
}

void cScreenRepertoire::update_buttons() {
    sTheatre& th = *theatre();
    DisableWidget(m_PremiereBtn_id, !th.can_premiere());
    DisableWidget(m_ChooseBtn_id, !th.may_choose(GetSelectedItemFromList(m_OffersList_id)));
    DisableWidget(m_ShowCurrentBtn_id, !th.current() || !m_ShowNext);
    DisableWidget(m_ShowNextBtn_id, !th.next() || m_ShowNext);
    const sPlay* play = shown_play();
    const int role = GetSelectedItemFromList(m_CastList_id);
    const int actress = GetSelectedItemFromList(m_ActressList_id);
    DisableWidget(m_AssignBtn_id, !play || role < 0 || actress < 0);
    DisableWidget(m_RemoveBtn_id, !play || role < 0);
    DisableWidget(m_AutoCastBtn_id, !play);
}

void cScreenRepertoire::cast_selected() {
    sPlay* play = shown_play();
    const int role = GetSelectedItemFromList(m_CastList_id);
    const int actress = GetSelectedItemFromList(m_ActressList_id);
    if (!play || role < 0 || actress < 0 || actress >= static_cast<int>(m_Actresses.size())) return;
    const auto id = m_Actresses[actress]->GetID();
    if (role < play->Roles) {
        play->cast(role, id);
    } else {
        play->remove_girl(id);
        play->Understudy = id;
    }
    update_cast();
    update_plays();
    update_buttons();
}

void cScreenRepertoire::remove_selected() {
    sPlay* play = shown_play();
    const int role = GetSelectedItemFromList(m_CastList_id);
    if (!play || role < 0) return;
    if (role < play->Roles) {
        play->Cast[role] = 0;
    } else {
        play->Understudy = 0;
    }
    update_cast();
    update_plays();
    update_buttons();
}

std::shared_ptr<cInterfaceWindow> screens::cRepertoireScreenBase::create() {
    return std::make_shared<cScreenRepertoire>();
}
