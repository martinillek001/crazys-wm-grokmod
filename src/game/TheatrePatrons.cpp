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

#include "TheatrePatrons.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <tinyxml2.h>
#include "CLog.h"
#include "Establishment.h"
#include "utils/DirPath.h"
#include "xml/util.h"

namespace theatre {
namespace patrons {
namespace {
    int grade_from(const char* text) {
        const std::string value = text ? text : "C";
        if (value == "A") return 5;
        if (value == "B") return 4;
        return 3;
    }

    Fetishs type_from(const char* text, const std::string& patron) {
        if (!text || !*text) return FETISH_TRYANYTHING;
        try {
            return get_fetish_id(text);
        } catch (const std::exception&) {
            g_LogFile.error("theatre", "Unknown type of actress '", text, "' of the patron ", patron);
            return FETISH_TRYANYTHING;
        }
    }

    /// For the sentences: "likes elegant actresses".
    const char* type_adjective(Fetishs type) {
        switch (type) {
            case FETISH_BIGBOOBS:       return "busty";
            case FETISH_SMALLBOOBS:     return "flat-chested";
            case FETISH_SEXY:           return "sexy";
            case FETISH_CUTEGIRLS:      return "cute";
            case FETISH_FIGURE:         return "shapely";
            case FETISH_ARSE:           return "full-hipped";
            case FETISH_COOLGIRLS:      return "cool";
            case FETISH_ELEGANT:        return "elegant";
            case FETISH_NERDYGIRLS:     return "nerdy";
            case FETISH_DANGEROUSGIRLS: return "dangerous";
            case FETISH_NONHUMAN:       return "nonhuman";
            case FETISH_FREAKYGIRLS:    return "freaky";
            case FETISH_TALLGIRLS:      return "tall";
            case FETISH_SHORTGIRLS:     return "short";
            case FETISH_FATGIRLS:       return "plump";
            default:                    return "any";
        }
    }

    /// The types a patron can care about: all but "try anything", "a specific girl", the lolita and the futa.
    bool counts(Fetishs type) {
        return type >= FETISH_BIGBOOBS && type < NUM_FETISH && type != FETISH_LOLITA && type != FETISH_FUTAGIRLS;
    }
}

std::vector<sPatron> load(const tinyxml2::XMLElement& root) {
    std::vector<sPatron> result;
    for (const auto& el : IterateChildElements(root, "Patron")) {
        sPatron p;
        p.Name = el.Attribute("Name") ? el.Attribute("Name") : "";
        p.Description = el.Attribute("Description") ? el.Attribute("Description") : "";
        p.Female = el.BoolAttribute("Female", false);
        const sGenre* g = genre_by_key(el.Attribute("Genre") ? el.Attribute("Genre") : "");
        if (!g) {
            g_LogFile.error("theatre", "The patron ", p.Name, " loves an unknown genre");
            continue;
        }
        p.Genre = g->Genre;
        p.MaxIntensity = std::max(g->Intensity, el.IntAttribute("MaxIntensity", g->Intensity));
        p.Likes = type_from(el.Attribute("Likes"), p.Name);
        p.Dislikes = type_from(el.Attribute("Dislikes"), p.Name);
        p.Grade = grade_from(el.Attribute("Grade"));
        p.Budget = std::max(0, el.IntAttribute("Budget", 100));
        if (const auto* intro = el.FirstChildElement("Intro")) p.Intro = intro->GetText() ? intro->GetText() : "";
        result.push_back(std::move(p));
    }
    return result;
}

const std::vector<sPatron>& all() {
    static std::vector<sPatron> patrons = []() {
        DirPath path = DirPath() << "Resources" << "Data" << "TheatrePatrons.xml";
        tinyxml2::XMLDocument doc;
        if (doc.LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS || !doc.RootElement()) {
            g_LogFile.error("theatre", "Could not load ", path.str());
            return std::vector<sPatron>{};
        }
        return load(*doc.RootElement());
    }();
    return patrons;
}

int index_of(const std::string& name) {
    const auto& list = all();
    for (int i = 0; i < static_cast<int>(list.size()); ++i) {
        if (list[i].Name == name) return i;
    }
    return -1;
}

// ---- the rules --------------------------------------------------------------------------------------------------

int genre_points(const sPatron& patron, EGenre g) {
    if (g == patron.Genre) return FAVOURITE_GENRE;
    if (genre(g).Intensity > patron.MaxIntensity) return BEYOND_LIMIT;
    return 0;
}

int grade_points(const sPatron& patron, int grade) {
    const int difference = grade - patron.Grade;
    return difference >= 0 ? GRADE_ABOVE * difference : -GRADE_BELOW * difference;
}

double type_share(const std::vector<std::set<Fetishs>>& cast, Fetishs type) {
    if (cast.empty() || !counts(type)) return 0;
    double total = 0, matching = 0;
    for (std::size_t role = 0; role < cast.size(); ++role) {
        const double weight = role == 0 ? 2 : 1;
        total += weight;
        if (cast[role].count(type)) matching += weight;
    }
    return matching / total;
}

int stale_points(EGenre g, int weeks) {
    const double lost = 1.0 - std::pow(1.0 - genre(g).Decay, std::max(0, weeks));
    return -static_cast<int>(std::lround(STALE_PLAY * lost));
}

int rate(const sPatron& patron, EGenre genre, int grade, const std::vector<std::set<Fetishs>>& cast, int mood,
         int weeks) {
    double rating = genre_points(patron, genre) + grade_points(patron, grade) + stale_points(genre, weeks);
    rating += LIKED_CAST * type_share(cast, patron.Likes) + DISLIKED_CAST * type_share(cast, patron.Dislikes);
    rating += std::max(-MOOD, std::min(MOOD, mood));
    return static_cast<int>(std::lround(rating));
}

int next_attitude(int attitude, int rating) {
    // a fifth of the rating, rounded away from zero, so that a rating of 3 still counts
    const int change = rating >= 0 ? (rating + ATTITUDE_DIVISOR / 2) / ATTITUDE_DIVISOR
                                    : -((-rating + ATTITUDE_DIVISOR / 2) / ATTITUDE_DIVISOR);
    return std::max(MIN_ATTITUDE, std::min(MAX_ATTITUDE, attitude + change));
}

int weekly_gift(const sPatron& patron, int attitude) {
    if (attitude < GIFT_FROM) return 0;
    return patron.Budget * std::min(attitude, MAX_ATTITUDE) / 100;
}

int evening_level(const sPatron& patron) {
    return std::min(patron.MaxIntensity, std::max(1, genre(patron.Genre).Intensity));
}

const char* evening_text(const sPatron& patron) {
    switch (evening_level(patron)) {
        case 4:  return patron.Female ? "the night in her bed" : "the night in his bed";
        case 3:  return patron.Female ? "a private dance for her alone" : "a private dance for him alone";
        default: return patron.Female ? "dinner and an evening of conversation at her house"
                                      : "dinner and an evening of conversation at his house";
    }
}

double audience_share(bool lead, int fame) {
    fame = std::max(0, std::min(100, fame));
    if (lead) return LEAD_GIFT + fame / 2500.0;
    if (fame > STAR_FAME) return STAR_GIFT + fame / 5000.0;
    return 0;
}

const char* type_name(Fetishs type) {
    switch (type) {
        case FETISH_BIGBOOBS:       return "Busty";
        case FETISH_SMALLBOOBS:     return "Flat";
        case FETISH_SEXY:           return "Sexy";
        case FETISH_CUTEGIRLS:      return "Cute";
        case FETISH_FIGURE:         return "Shapely";
        case FETISH_ARSE:           return "Full Hips";
        case FETISH_COOLGIRLS:      return "Cool";
        case FETISH_ELEGANT:        return "Elegant";
        case FETISH_NERDYGIRLS:     return "Nerdy";
        case FETISH_DANGEROUSGIRLS: return "Dangerous";
        case FETISH_NONHUMAN:       return "Nonhuman";
        case FETISH_FREAKYGIRLS:    return "Freaky";
        case FETISH_TALLGIRLS:      return "Tall";
        case FETISH_SHORTGIRLS:     return "Short";
        case FETISH_FATGIRLS:       return "Plump";
        default:                    return "";
    }
}

std::string types_text(const std::set<Fetishs>& types) {
    std::string text;
    for (Fetishs type : types) {
        if (!counts(type)) continue;
        if (!text.empty()) text += ", ";
        text += type_name(type);
    }
    return text;
}

const char* mood_text(int attitude) {
    if (attitude >= EVENING_FROM) return "delighted";
    if (attitude >= CONTENT_FROM) return "very pleased";
    if (attitude >= GIFT_FROM) return "pleased";
    if (attitude >= 0) return "lukewarm";
    return "displeased";
}

std::string taste_text(const sPatron& patron) {
    std::stringstream ss;
    ss << "loves " << genre(patron.Genre).Name;
    if (counts(patron.Likes)) ss << " and " << type_adjective(patron.Likes) << " actresses";
    if (counts(patron.Dislikes)) ss << ", cannot stand " << type_adjective(patron.Dislikes) << " ones";
    ss << ", expects grade " << establishment::grade_letter(patron.Grade);
    return ss.str();
}

// ---- the patrons of one theatre ---------------------------------------------------------------------------------

sMember* cBoard::member(int patron) {
    for (auto& m : m_Members) {
        if (m.Patron == patron) return &m;
    }
    return nullptr;
}

bool cBoard::is_member(int patron) const {
    return std::any_of(m_Members.begin(), m_Members.end(), [patron](const sMember& m) { return m.Patron == patron; });
}

void cBoard::join(int patron, int week) {
    if (patron < 0 || is_member(patron)) return;
    sMember m;
    m.Patron = patron;
    m.Since = week;
    m_Members.push_back(m);
}

void cBoard::leave(int patron) {
    m_Members.erase(std::remove_if(m_Members.begin(), m_Members.end(),
                                   [patron](const sMember& m) { return m.Patron == patron; }), m_Members.end());
}

void cBoard::refuse(int patron, int week) {
    for (auto& r : m_Refused) {
        if (r.first == patron) {
            r.second = week + REFUSED_WEEKS;
            return;
        }
    }
    m_Refused.emplace_back(patron, week + REFUSED_WEEKS);
}

int cBoard::refused_until(int patron) const {
    for (const auto& r : m_Refused) {
        if (r.first == patron) return r.second;
    }
    return -1000;
}

bool cBoard::may_offer(int fame, int week) const {
    return fame >= OFFER_FAME && static_cast<int>(m_Members.size()) < MAX_PATRONS &&
           week - m_LastOffer >= OFFER_EVERY_WEEKS && m_Question.Kind == EQuestion::NONE;
}

int cBoard::candidate(EGenre g, int week, int roll) const {
    const auto& list = all();
    std::vector<std::pair<int, int>> weights;
    int total = 0;
    for (int i = 0; i < static_cast<int>(list.size()); ++i) {
        if (!may_come(i, g, week)) continue;
        const int weight = list[i].Genre == g ? 3 : 1;
        weights.emplace_back(i, weight);
        total += weight;
    }
    if (total == 0) return -1;
    int target = std::max(0, std::min(999, roll)) * total / 1000;
    for (const auto& w : weights) {
        if (target < w.second) return w.first;
        target -= w.second;
    }
    return weights.back().first;
}

int cBoard::could_come(EGenre g, int week, bool loving) const {
    const auto& list = all();
    int count = 0;
    for (int i = 0; i < static_cast<int>(list.size()); ++i) {
        if (may_come(i, g, week) && (!loving || list[i].Genre == g)) ++count;
    }
    return count;
}

bool cBoard::may_come(int patron, EGenre g, int week) const {
    return !is_member(patron) && refused_until(patron) <= week && genre(g).Intensity <= all()[patron].MaxIntensity;
}

void cBoard::save(tinyxml2::XMLElement& el) const {
    el.SetAttribute("LastOffer", m_LastOffer);
    for (const auto& m : m_Members) {
        const sPatron* p = m.Patron >= 0 && m.Patron < static_cast<int>(all().size()) ? &all()[m.Patron] : nullptr;
        if (!p) continue;
        auto& child = PushNewElement(el, "Member");
        child.SetAttribute("Name", p->Name.c_str());
        child.SetAttribute("Attitude", m.Attitude);
        child.SetAttribute("Since", m.Since);
        child.SetAttribute("LastRating", m.LastRating);
        child.SetAttribute("LastGift", m.LastGift);
        child.SetAttribute("LastEvening", m.LastEvening);
    }
    for (const auto& r : m_Refused) {
        if (r.first < 0 || r.first >= static_cast<int>(all().size())) continue;
        auto& child = PushNewElement(el, "Refused");
        child.SetAttribute("Name", all()[r.first].Name.c_str());
        child.SetAttribute("Until", r.second);
    }
}

void cBoard::load(const tinyxml2::XMLElement* el) {
    m_Members.clear();
    m_Refused.clear();
    m_LastOffer = -1000;
    m_Question = {};
    if (!el) return;
    m_LastOffer = el->IntAttribute("LastOffer", -1000);
    for (const auto& child : IterateChildElements(*el, "Member")) {
        const int index = index_of(child.Attribute("Name") ? child.Attribute("Name") : "");
        if (index < 0 || is_member(index)) continue;
        sMember m;
        m.Patron = index;
        m.Attitude = std::max(MIN_ATTITUDE, std::min(MAX_ATTITUDE, child.IntAttribute("Attitude", START_ATTITUDE)));
        m.Since = child.IntAttribute("Since", 0);
        m.LastRating = child.IntAttribute("LastRating", 0);
        m.LastGift = child.IntAttribute("LastGift", 0);
        m.LastEvening = child.IntAttribute("LastEvening", -1000);
        m_Members.push_back(m);
    }
    for (const auto& child : IterateChildElements(*el, "Refused")) {
        const int index = index_of(child.Attribute("Name") ? child.Attribute("Name") : "");
        if (index >= 0) m_Refused.emplace_back(index, child.IntAttribute("Until", 0));
    }
}
}
}
