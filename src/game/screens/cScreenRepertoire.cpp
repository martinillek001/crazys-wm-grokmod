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
#include <functional>
#include <sstream>
#include "buildings/theatre/cTheatre.h"
#include "character/sGirl.h"
#include "character/willingness.h"
#include "jobs/cJobManager.h"
#include "cGold.h"
#include "Establishment.h"
#include "IGame.h"
#include "Factions.h"
#include "HeroPlay.h"
#include "RmlScreenParts.h"
#include "TheatrePatrons.h"

using namespace theatre;
using namespace screen_parts;

namespace {
    std::string percent(double value) { return std::to_string(static_cast<int>(std::lround(value))) + " %"; }

    std::string quoted(const sPlay& play) { return "\"" + play.Title + "\""; }

    std::string weeks_text(int weeks) { return count(weeks, "week", "weeks"); }

    std::string tenths_text(int tenths) {
        return std::to_string(tenths / 10) + (tenths % 10 ? "." + std::to_string(tenths % 10) : "");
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

    std::string role_name(int role, int roles) {
        if (role >= roles) return "Understudy";
        return role == 0 ? "Lead" : "Role " + std::to_string(role + 1);
    }

    std::string letter_of(double performance) { return establishment::grade_letter(establishment::grade_of(performance)); }

    /// How likely she refuses a role of the genre.
    struct sRefusal { int chance = 0; std::string text; };
    sRefusal refusal(const sGirl& girl, EGenre genre) {
        const auto result = willingness::evaluate(girl, role_demand(genre));
        if (willingness::is_forced(girl)) {
            const bool against = result.MissingExact + result.FearMissing > 0;
            return {0, against ? "forced" : "0 %"};
        }
        return {static_cast<int>(result.Chance), percent(result.Chance)};
    }

    std::string part_in(const sPlay* play, std::uint64_t id) {
        if (!play || !play->in_cast(id)) return {};
        const int role = play->role_of(id);
        return role_name(role < 0 ? play->Roles : role, play->Roles);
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

cScreenRepertoire::cScreenRepertoire() : cRmlScreen("Repertoire", "repertoire.rml") {}

sTheatre* cScreenRepertoire::theatre() const { return dynamic_cast<sTheatre*>(&active_building()); }

sPlay* cScreenRepertoire::shown_play() const {
    sTheatre* th = theatre();
    if (!th || m_Shown == OFFERS) return nullptr;
    return m_Shown == NEXT ? th->next() : th->current();
}

void cScreenRepertoire::bind(Rml::DataModelConstructor& model) {
    if (auto fact = model.RegisterStruct<sFact>()) {
        fact.RegisterMember("label", &sFact::label);
        fact.RegisterMember("value", &sFact::value);
        fact.RegisterMember("tone", &sFact::tone);
        fact.RegisterMember("tip", &sFact::tip);
    }
    model.RegisterArray<std::vector<sFact>>();
    if (auto card = model.RegisterStruct<sCard>()) {
        card.RegisterMember("head", &sCard::head);
        card.RegisterMember("title", &sCard::title);
        card.RegisterMember("kind", &sCard::kind);
        card.RegisterMember("bar_text", &sCard::bar_text);
        card.RegisterMember("note", &sCard::note);
        card.RegisterMember("note_tone", &sCard::note_tone);
        card.RegisterMember("bar", &sCard::bar);
        card.RegisterMember("any", &sCard::any);
        card.RegisterMember("on", &sCard::on);
        card.RegisterMember("next", &sCard::next);
        card.RegisterMember("facts", &sCard::facts);
    }
    model.RegisterArray<std::vector<sCard>>();
    if (auto patron = model.RegisterStruct<sPatronRow>()) {
        patron.RegisterMember("name", &sPatronRow::name);
        patron.RegisterMember("wants", &sPatronRow::wants);
        patron.RegisterMember("mood", &sPatronRow::mood);
        patron.RegisterMember("tone", &sPatronRow::tone);
        patron.RegisterMember("gift", &sPatronRow::gift);
        patron.RegisterMember("attitude", &sPatronRow::attitude);
    }
    model.RegisterArray<std::vector<sPatronRow>>();
    if (auto row = model.RegisterStruct<sRow>()) {
        row.RegisterMember("role", &sRow::role);
        row.RegisterMember("name", &sRow::name);
        row.RegisterMember("letters", &sRow::letters);
        row.RegisterMember("rating", &sRow::rating);
        row.RegisterMember("learning", &sRow::learning);
        row.RegisterMember("refuse", &sRow::refuse);
        row.RegisterMember("refuse_tone", &sRow::refuse_tone);
        row.RegisterMember("types", &sRow::types);
        row.RegisterMember("now", &sRow::now);
        row.RegisterMember("next", &sRow::next);
        row.RegisterMember("face", &sRow::face);
        row.RegisterMember("chosen", &sRow::chosen);
        row.RegisterMember("empty", &sRow::empty);
        row.RegisterMember("here", &sRow::here);
    }
    model.RegisterArray<std::vector<sRow>>();
    if (auto offer = model.RegisterStruct<sOfferRow>()) {
        offer.RegisterMember("title", &sOfferRow::title);
        offer.RegisterMember("kind", &sOfferRow::kind);
        offer.RegisterMember("roles", &sOfferRow::roles);
        offer.RegisterMember("content", &sOfferRow::content);
        offer.RegisterMember("work", &sOfferRow::work);
        offer.RegisterMember("effects", &sOfferRow::effects);
        offer.RegisterMember("takings", &sOfferRow::takings);
        offer.RegisterMember("chosen", &sOfferRow::chosen);
        offer.RegisterMember("off", &sOfferRow::off);
    }
    model.RegisterArray<std::vector<sOfferRow>>();
    if (auto note = model.RegisterStruct<sNote>()) {
        note.RegisterMember("text", &sNote::text);
        note.RegisterMember("tone", &sNote::tone);
    }
    model.RegisterArray<std::vector<sNote>>();

    auto& v = m_View;
    for (auto [name, value] : {std::pair{"name", &v.name}, {"hall_note", &v.hall_note}, {"expand", &v.expand}, {"expand_not", &v.expand_not},
                               {"nobility", &v.nobility}, {"no_patrons", &v.no_patrons}, {"premiere_not", &v.premiere_not}, {"cast_title", &v.cast_title},
                               {"cast_note", &v.cast_note}, {"role_name", &v.role_name}, {"sort", &v.sort}, {"offer_title", &v.offer_title},
                               {"offer_kind", &v.offer_kind}, {"offer_about", &v.offer_about}, {"offer_not", &v.offer_not}, {"offer_patrons", &v.offer_patrons}}) {
        model.Bind(name, value);
    }
    for (auto [name, value] : {std::pair{"has_play", &v.has_play}, {"down", &v.down}, {"can_remove", &v.can_remove}, {"has_offer", &v.has_offer}}) model.Bind(name, value);
    model.Bind("shown", &v.shown);
    model.Bind("hall", &v.hall);
    model.Bind("patrons", &v.patrons);
    model.Bind("cards", &v.cards);
    model.Bind("roles", &v.roles);
    model.Bind("actresses", &v.actresses);
    model.Bind("offers", &v.offers);
    model.Bind("offer_facts", &v.offer_facts);
    model.Bind("offer_notes", &v.offer_notes);
}

void cScreenRepertoire::setup() {
    m_View.sort = "rating";
    m_View.down = true;

    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("back", [this](action) { go_back(); });
    page().OnAction("expand", [this](action) { expand(); });
    page().OnAction("show", [this](action a) { show(EShown(a.number())); });
    page().OnAction("premiere", [this](action) { premiere(); });
    page().OnAction("role", [this](action a) { choose_role(a.number()); });
    page().OnAction("cast", [this](action a) { cast(a.number()); });
    page().OnAction("remove", [this](action) { remove(); });
    page().OnAction("fill", [this](action) { auto_cast(); });
    page().OnAction("sort_by", [this](action a) { sort_by(a.text()); });
    page().OnAction("offer", [this](action a) { m_Offer = a.number(); refresh(); });
    page().OnAction("rehearse", [this](action) { rehearse(); });

    on_key(SDLK_ESCAPE, [this]() { go_back(); });
    on_key(SDLK_1, [this]() { show(CURRENT); });
    on_key(SDLK_2, [this]() { show(NEXT); });
    on_key(SDLK_3, [this]() { show(OFFERS); });
    for (auto key : {SDLK_UP, SDLK_W}) on_key(key, [this]() { step(-1); });
    for (auto key : {SDLK_DOWN, SDLK_S}) on_key(key, [this]() { step(1); });
    on_key(SDLK_F, [this]() { auto_cast(); });
    on_key(SDLK_DELETE, [this]() { remove(); });
    for (auto key : {SDLK_RETURN, SDLK_KP_ENTER}) on_key(key, [this]() { rehearse(); });
}

void cScreenRepertoire::init(bool back) {
    page().Blur();
    sTheatre* th = theatre();
    if (!th) return;
    if (!back || th != m_Theatre) {
        // what is in rehearsal needs the player most; without any play, one has to be chosen
        m_Theatre = th;
        m_Shown = th->next() ? NEXT : th->current() ? CURRENT : OFFERS;
        m_Offer = -1;
        m_Role = empty_role(0);
    }
    refresh();
}

int cScreenRepertoire::empty_role(int otherwise) const {
    const sPlay* play = shown_play();
    if (!play) return otherwise;
    for (int role = 0; role < play->Roles; ++role) {
        if (role >= static_cast<int>(play->Cast.size()) || play->Cast[role] == 0) return role;
    }
    return otherwise;
}

void cScreenRepertoire::show(EShown what) {
    sTheatre& th = *theatre();
    if ((what == CURRENT && !th.current()) || (what == NEXT && !th.next())) what = OFFERS;
    if (what != m_Shown) {
        m_Shown = what;
        m_Role = empty_role(0);
    }
    refresh();
}

void cScreenRepertoire::step(int direction) {
    if (m_Shown == OFFERS) {
        m_Offer = std::clamp(m_Offer + direction, 0, std::max(0, static_cast<int>(theatre()->offers().size()) - 1));
        refresh();
        page().ScrollTo("#offer-" + std::to_string(m_Offer));
    } else if (const sPlay* play = shown_play()) {
        choose_role(std::clamp(m_Role + direction, 0, play->Roles));
        page().ScrollTo("#role-" + std::to_string(m_Role));
    }
}

void cScreenRepertoire::sort_by(const std::string& column) {
    auto& v = m_View;
    v.down = v.sort == column ? !v.down : column != "name" && column != "refuse";     // the best first
    v.sort = column;
    refresh();
}

void cScreenRepertoire::choose_role(int role) {
    m_Role = role;
    refresh();
}

void cScreenRepertoire::cast(int actress) {
    sPlay* play = shown_play();
    if (!play || m_Role < 0 || m_Role > play->Roles || actress < 0 || actress >= static_cast<int>(m_Actresses.size())) return;
    const auto id = m_Actresses[actress]->GetID();
    if (m_Role < play->Roles) {
        play->cast(m_Role, id);
    } else {
        play->remove_girl(id);
        play->Understudy = id;
    }
    m_Role = empty_role(m_Role);
    refresh();
}

void cScreenRepertoire::remove() {
    sPlay* play = shown_play();
    if (!play || m_Role < 0 || m_Role > play->Roles) return;
    (m_Role < play->Roles ? play->Cast[m_Role] : play->Understudy) = 0;
    refresh();
}

void cScreenRepertoire::auto_cast() {
    sPlay* play = shown_play();
    if (!play) return;
    theatre()->auto_cast(*play);
    refresh();
}

void cScreenRepertoire::expand() {
    if (!theatre()->expand_hall()) push_message("You cannot pay for ten more seats.", COLOR_WARNING);
    refresh();
}

void cScreenRepertoire::premiere() {
    if (!theatre()->can_premiere()) return;
    theatre()->premiere();
    m_Shown = CURRENT;
    m_Offer = -1;       // there are new ones
    m_Role = 0;
    refresh();
}

void cScreenRepertoire::rehearse() {
    sTheatre& th = *theatre();
    const int index = m_Offer;
    if (m_Shown != OFFERS || !th.may_choose(index)) return;
    const sPlay* next = th.next();
    if (!next || next->Rehearsed < 1) {
        ask_champion(index);
        return;
    }
    input_confirm([this, index]() { ask_champion(index); },
                  "Drop " + quoted(*next) + "? It is " + percent(next->Rehearsed) + " learned, and all of it is lost.", "Drop it", true);
}

void cScreenRepertoire::ask_champion(int index) {
    const sGirl* champion = heroplay::girl_of(theatre()->offers().at(index));
    if (!champion) {
        choose_offer(index, false);
        return;
    }
    // the only question about it: she plays or she fights
    input_choice("Should " + champion->FullName() + " play herself in the week of the premiere? Many more people come, and she becomes more famous, "
                 "but she does not fight that week. In the week of the big tournament she fights, and plays a week later.",
                 {"She plays herself", "An actress plays her", "Not this play"}, [this, index](int choice) {
        if (choice == 0 || choice == 1) choose_offer(index, choice == 0);
    });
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
    m_Shown = NEXT;
    m_Offer = -1;
    m_Role = empty_role(0);
    refresh();
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the page shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenRepertoire::refresh() {
    sTheatre* th = theatre();
    if (!th) return;
    if ((m_Shown == NEXT && !th->next()) || (m_Shown == CURRENT && !th->current())) m_Shown = OFFERS;
    m_View.shown = m_Shown;
    show_theatre();
    show_offers();
    show_cards();
    show_cast();
    page().Refresh();
}

void cScreenRepertoire::show_theatre() {
    namespace tp = theatre::patrons;
    sTheatre& th = *theatre();
    auto& v = m_View;
    v.name = th.name();
    const auto upkeep_text = [](int seats) {
        const int upkeep = hall_upkeep(seats);
        return upkeep > 0 ? gold_text(upkeep) + " gold a week" : std::string("None");
    };
    v.hall = {{"Seats", std::to_string(th.seats()), "", "The theatre plays " + std::to_string(EVENINGS) + " evenings a week, so that " +
                                                        std::to_string(th.seats() * EVENINGS) + " people can see a play in a week."},
              {"Upkeep", upkeep_text(th.seats()), "", "The first " + std::to_string(FREE_SEATS) + " seats cost nothing, each one above them " + std::to_string(SEAT_UPKEEP) + " gold a week."},
              {"Fame", std::to_string(static_cast<int>(th.m_Fame)), "", "A famous theatre draws more people. A full house raises its fame, an empty one costs it."}};
    v.hall_note.clear();
    v.expand.clear();
    v.expand_not.clear();
    if (th.can_expand()) {
        v.expand = count(SEATS_STEP, "more seat", "more seats") + " for " + gold_text(th.expansion_cost()) + " gold";
        if (!g_Game->gold().afford(th.expansion_cost())) v.expand_not = "You do not have so much gold.";
        // whether they would sell: how many wanted to come last week
        if (const auto& week = th.last_week(); week.Played) {
            const int unseated = static_cast<int>(std::lround(week.Show.Demand)) - week.Show.Capacity;
            v.hall_note = unseated > 0 ? "Last week " + count(unseated, "person", "people") + " found no seat."
                                       : "Last week " + count(week.Show.Capacity - week.Show.Spectators, "seat", "seats") + " stayed empty.";
        }
        if (hall_upkeep(th.seats() + SEATS_STEP) > hall_upkeep(th.seats())) {
            v.hall_note += (v.hall_note.empty() ? "" : " ") + std::string("A larger hall costs ") + upkeep_text(th.seats() + SEATS_STEP) + ".";
        }
    } else {
        v.hall_note = "The hall cannot grow any more.";
    }

    v.nobility = factions::standing_text(g_Game->factions().standing(factions::EFaction::NOBILITY));
    if (const int noble = th.last_week().Nobility; noble > 0) v.nobility += ", +" + tenths_text(noble) + " last week";
    v.patrons.clear();
    for (const auto& m : th.patrons().members()) {
        if (m.Patron < 0 || m.Patron >= static_cast<int>(tp::all().size())) continue;
        const tp::sPatron& p = tp::all()[m.Patron];
        sPatronRow row;
        row.name = p.Name;
        row.wants = genre(p.Genre).Name;
        if (tp::type_name(p.Likes)[0]) row.wants += std::string(", ") + tp::type_name(p.Likes);
        if (tp::type_name(p.Dislikes)[0]) row.wants += std::string(", not ") + tp::type_name(p.Dislikes);
        row.wants += std::string(", grade ") + establishment::grade_letter(p.Grade);
        row.mood = tp::mood_text(m.Attitude);
        row.attitude = m.Attitude;
        row.tone = m.Attitude >= tp::GIFT_FROM ? "text-good" : m.Attitude >= 0 ? "text-warn" : "text-bad";
        if (m.LastGift > 0) row.gift = "Gave " + gold_text(m.LastGift) + " gold";
        v.patrons.push_back(std::move(row));
    }
    v.no_patrons.clear();
    if (v.patrons.empty()) {
        v.no_patrons = "No patron supports the theatre yet. Patrons hear of a theatre with fame " + std::to_string(tp::OFFER_FAME) +
                       " and come after a performance they saw. Each loves a genre and a type of actress.";
    }
}

void cScreenRepertoire::show_cards() {
    sTheatre& th = *theatre();
    auto& v = m_View;
    sCard now, next, offers;
    now.head = "Now playing";
    next.head = "In rehearsal";
    offers.head = "Plays on offer";
    if (const sPlay* play = th.current()) {
        now.any = true;
        now.title = play->Title;
        now.kind = play->kind();
        now.bar = static_cast<int>(std::lround(play->Rehearsed));
        now.bar_text = percent(play->Rehearsed) + " polished";
        now.facts.push_back({"Played", weeks_text(play->Weeks), "", ""});
        if (play->Weeks > 0) {
            now.facts.push_back({"Last week", std::to_string(play->Spectators) + " of " + std::to_string(th.seats() * EVENINGS) + " seats, " + gold_text(play->Revenue) + " gold", "", ""});
            now.facts.push_back({"In all", gold_text(play->TotalSpectators) + " people, " + gold_text(play->TotalRevenue) + " gold", "", ""});
        }
        if (!th.may_play(*play)) {
            now.note = "The city hall has withdrawn the licence. It is not played until it is granted again.";
            now.note_tone = "text-bad";
        } else if (play->info().Licence > 0) {
            now.note = "The licence costs " + gold_text(play->info().Licence) + " gold a week.";
        }
    } else {
        now.note = "Nothing is playing. Choose a play on offer and rehearse it.";
    }

    next.next = true;
    v.premiere_not.clear();
    if (const sPlay* play = th.next()) {
        next.any = true;
        next.title = play->Title;
        next.kind = play->kind();
        next.bar = static_cast<int>(std::lround(play->Rehearsed));
        next.bar_text = percent(play->Rehearsed) + " learned";
        if (th.last_week().Rehearsal > 0) next.bar_text += ", +" + percent(th.last_week().Rehearsal) + " last week";
        next.note = "It opens by itself at 100 %.";
        if (!play->fully_cast()) {
            next.note = "Some roles have nobody.";
            next.note_tone = "text-warn";
        }
        if (!th.may_play(*play)) v.premiere_not = "It cannot open without the licence of the city hall.";
        else if (play->Rehearsed < PREMIERE_FROM) v.premiere_not = "It can open from " + percent(PREMIERE_FROM) + " learned.";
        else if (!th.can_premiere()) v.premiere_not = "Nobody plays the lead.";
        if (!th.may_play(*play)) {
            next.note = v.premiere_not;
            next.note_tone = "text-bad";
        } else if (!director_of(th)) {
            next.note = "Without a director nothing is rehearsed.";
            next.note_tone = "text-bad";
        }
    } else {
        next.note = "Nothing is in rehearsal.";
        if (th.current()) next.note += " The town loses interest in a play each week, so have the next one ready.";
    }

    offers.any = true;
    offers.title = count(static_cast<int>(th.offers().size()), "play", "plays");
    if (!m_Takings.empty()) {
        const int best = static_cast<int>(std::max_element(m_Takings.begin(), m_Takings.end()) - m_Takings.begin());
        offers.facts.push_back({"Best", th.offers()[best].Title, "", ""});
        offers.facts.push_back({"Takings", gold_text(m_Takings[best]) + " gold in its first week", "", ""});
    }
    offers.note = th.next() ? "A new one takes the place of the play in rehearsal." : "Choose the next play here.";
    if (!th.next()) offers.note_tone = "text-warn";
    v.cards = {std::move(now), std::move(next), std::move(offers)};
    v.cards[m_Shown].on = true;
}

void cScreenRepertoire::show_cast() {
    sTheatre& th = *theatre();
    auto& v = m_View;
    v.roles.clear();
    v.actresses.clear();
    m_Actresses = th.actresses();
    sPlay* play = shown_play();
    v.has_play = play != nullptr;
    v.can_remove = false;
    if (!play) return;
    play->Cast.resize(play->Roles, 0);
    m_Role = std::clamp(m_Role, 0, play->Roles);

    const auto fill = [&](sRow& row, const sGirl& girl) {
        row.name = girl.FullName();
        row.letters = initials(girl.FullName());
        row.face = static_cast<int>(girl.GetID() % NUM_FACES);
        row.rating = letter_of(theatre_role_performance(girl, play->Genre, true));
        row.learning = percent(100 * learning(girl));
        const auto refuse = refusal(girl, play->Genre);
        row.refuse = refuse.text;
        row.refuse_tone = refuse.chance >= 50 ? "text-bad" : refuse.chance >= 20 ? "text-warn" : "";
    };
    int empty = 0;
    for (int role = 0; role <= play->Roles; ++role) {
        sRow row;
        row.role = role_name(role, play->Roles);
        row.chosen = role == m_Role;
        const auto id = role < play->Roles ? play->Cast[role] : play->Understudy;
        const sGirl* girl = id == 0 ? nullptr : th.girls().get_first_girl([id](const sGirl& g) { return g.GetID() == id; });
        if (girl) {
            fill(row, *girl);
        } else {
            row.empty = true;
            row.name = "Nobody";
            if (role < play->Roles) ++empty;
        }
        if (row.chosen) v.can_remove = girl != nullptr;
        v.roles.push_back(std::move(row));
    }

    struct sKey { double rating, learning; int refuse; };
    const auto key_of = [&](const sGirl* girl) {
        return sKey{theatre_role_performance(*girl, play->Genre, true), learning(*girl), refusal(*girl, play->Genre).chance};
    };
    std::vector<std::pair<sGirl*, sKey>> sorted;
    for (sGirl* girl : m_Actresses) sorted.emplace_back(girl, key_of(girl));
    std::stable_sort(sorted.begin(), sorted.end(), [&](const auto& left, const auto& right) {
        const auto& a = v.down ? right : left;
        const auto& b = v.down ? left : right;
        if (v.sort == "rating") return a.second.rating < b.second.rating;
        if (v.sort == "learning") return a.second.learning < b.second.learning;
        if (v.sort == "refuse") return a.second.refuse < b.second.refuse;
        return a.first->FullName() < b.first->FullName();
    });
    std::transform(sorted.begin(), sorted.end(), m_Actresses.begin(), [](const auto& entry) { return entry.first; });
    for (const sGirl* girl : m_Actresses) {
        sRow row;
        fill(row, *girl);
        row.types = theatre::patrons::types_text(girl->m_FetishTypes);
        row.now = part_in(th.current(), girl->GetID());
        row.next = part_in(th.next(), girl->GetID());
        row.here = play->in_cast(girl->GetID());
        v.actresses.push_back(std::move(row));
    }

    v.cast_title = play->Title;
    v.role_name = role_name(m_Role, play->Roles);
    if (m_Actresses.empty()) v.cast_note = "Nobody can be cast: only the girls on the Actress job play.";
    else if (empty > 0) v.cast_note = std::to_string(empty) + " of the " + std::to_string(play->Roles) + " roles " + (empty == 1 ? "has" : "have") + " nobody.";
    else v.cast_note = "All " + std::to_string(play->Roles) + " roles are cast.";
}

void cScreenRepertoire::show_offers() {
    sTheatre& th = *theatre();
    auto& v = m_View;
    const auto& offers = th.offers();
    m_Takings.clear();
    for (const auto& offer : offers) m_Takings.push_back(th.estimate(offer).Revenue - offer.info().Licence);
    if (m_Offer < 0 || m_Offer >= static_cast<int>(offers.size())) {
        // the one that brings most, of those that can be played
        m_Offer = -1;
        for (int i = 0; i < static_cast<int>(offers.size()); ++i) {
            if (th.may_choose(i) && (m_Offer < 0 || m_Takings[i] > m_Takings[m_Offer])) m_Offer = i;
        }
    }
    v.offers.clear();
    for (int i = 0; i < static_cast<int>(offers.size()); ++i) {
        const sPlay& offer = offers[i];
        v.offers.push_back({offer.Title, offer.kind(), std::to_string(offer.Roles), content_of(offer.info().Intensity), percent(offer.Difficulty),
                            percent(offer.Effects), gold_text(m_Takings[i]), i == m_Offer, !th.may_choose(i)});
    }
    show_offer();
}

void cScreenRepertoire::show_offer() {
    sTheatre& th = *theatre();
    auto& v = m_View;
    v.has_offer = m_Offer >= 0;
    v.offer_facts.clear();
    v.offer_notes.clear();
    v.offer_not.clear();
    if (!v.has_offer) return;
    const sPlay& offer = th.offers()[m_Offer];
    const sGenre& info = offer.info();
    const auto note = [&v](std::string text, const char* tone = "") { v.offer_notes.push_back({std::move(text), tone}); };

    v.offer_title = offer.Title;
    v.offer_kind = offer.kind();
    if (offer.heroic()) {
        v.offer_about = "The story of " + offer.About + ", who won the big tournament of the arena. The town wants to see it: " +
                        std::to_string(std::lround(100 * heroplay::INTEREST)) + " % more interest. You can rehearse such a play once a year.";
        if (heroplay::girl_of(offer)) {
            note("While it is played, she becomes more famous and " + std::to_string(std::lround(100 * heroplay::CROWD)) + " % more people come to her fights.", "text-good");
        } else {
            note("She is not yours, so she wants " + gold_text(heroplay::STORY_PRICE) + " gold for her story.", "text-warn");
        }
    } else {
        v.offer_about = info.Description;
    }

    // what the town would make of it (stage 4d)
    const sShowResult show = th.estimate(offer);
    std::stringstream ticket;
    ticket.precision(1);
    ticket << std::fixed << show.Ticket;
    v.offer_facts.push_back({"First week", gold_text(show.Revenue) + " gold", "brass", "With your best actresses, your crew and a play that is fully learned, before the licence."});
    v.offer_facts.push_back({"People", std::to_string(show.Spectators) + " of " + std::to_string(show.Capacity) + " seats", "", "A ticket is " + ticket.str() + " gold."});
    v.offer_facts.push_back({"Cast", "Grade " + letter_of(2 * show.Quality), "", "How good your best actresses would be in it."});
    v.offer_facts.push_back({"Interest", "\xE2\x88\x92" + percent(100 * info.Decay) + " a week", "", "The town loses interest the longer a play runs."});

    // how long your theatre would rehearse it: the best actresses for its roles and the director
    if (sGirl* director = director_of(th)) {
        std::vector<std::pair<double, double>> cast;      // performance, learning
        for (sGirl* girl : th.actresses()) cast.emplace_back(theatre_role_performance(*girl, offer.Genre, true), learning(*girl));
        std::sort(cast.begin(), cast.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        double sum = 0;
        for (int i = 0; i < offer.Roles && i < static_cast<int>(cast.size()); ++i) sum += cast[i].second;
        const double performance = g_Game->job_manager().get_job(JOB_DIRECTOR)->GetPerformance(*director, true);
        const double gain = rehearsal_gain(offer, sum / offer.Roles, director_tempo(*director, performance));
        if (gain <= 0) {
            note("You have no actresses to rehearse it.", "text-bad");
        } else {
            v.offer_facts.push_back({"Opens in", weeks_text(static_cast<int>(std::ceil(PREMIERE_FROM / gain))), "", "It can open from " + percent(PREMIERE_FROM) + " learned."});
            v.offer_facts.push_back({"Learned in", weeks_text(static_cast<int>(std::ceil(100 / gain))), "", ""});
            if (static_cast<int>(cast.size()) < offer.Roles) {
                note("You have " + count(static_cast<int>(cast.size()), "actress", "actresses") + " for its " + std::to_string(offer.Roles) + " roles.", "text-warn");
            }
        }
    } else {
        note("Without a director nothing is rehearsed.", "text-bad");
    }

    if (info.Licence > 0) {
        const int standing = g_Game->factions().standing(factions::EFaction::CITY_HALL);
        std::string text = "It needs a licence of the city hall for " + gold_text(info.Licence) + " gold a week: ";
        if (th.licensed()) text += "the theatre holds it.";
        else if (th.licence_available()) text += "the city hall grants it (standing " + std::to_string(standing) + ").";
        else text += "the city hall grants it only from a standing of " + std::to_string(LICENCE_FROM) + ", now " + std::to_string(standing) + ".";
        if (!th.may_choose(m_Offer)) v.offer_not = "The city hall does not grant the licence now.";
        note(text, v.offer_not.empty() ? "" : "text-bad");
    }
    if (info.ChurchTenths > 0) note("The church minds it: " + tenths_text(info.ChurchTenths) + " of its standing each week it is played.", "text-warn");
    const double fullness = fame_fullness(show.Spectators, show.Capacity);
    if (fullness < EMPTY_HOUSE) note("So empty a hall costs the theatre fame.", "text-warn");
    else if (fullness >= 0.95) note("A full house raises the fame of the theatre.", "text-good");
    if (const sPlay* next = th.next()) {
        note("Rehearsing it drops " + quoted(*next) + (next->Rehearsed >= 1 ? ", " + percent(next->Rehearsed) + " learned." : "."), "text-warn");
    }
    v.offer_patrons = patrons_of(th, offer.Genre);
}
