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
#include "buildings/cBuildingManager.h"
#include "cScreenTown.h"
#include "interface/cWindowManager.h"
#include "interface/CGraphics.h"
#include "interface/cTheme.h"
#include "interface/cTooltip.h"
#include "widgets/cImageItem.h"
#include <RmlUi/Core/Element.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_timer.h>
#include "sConfig.h"
#include "cGangs.h"
#include "cGangManager.hpp"
#include "cObjectiveManager.hpp"
#include "IGame.h"
#include "Law.h"
#include "Prison.h"
#include "Factions.h"
#include "Meeting.h"
#include "Moneylender.h"
#include "buildings/cDungeon.h"
#include <algorithm>
#include <cstdio>
#include <utility>
#include <sstream>
#include "cGirls.h"
#include "character/sGirl.h"
#include "InterfaceProcesses.h"
#include "WeekEnd.h"
#include "cGold.h"
#include "cRival.h"
#include "Fear.h"
#include "Parade.h"
#include "TownFeasts.h"
#include "Church.h"
#include "Takeover.h"
#include "RivalGirls.h"
#include "Recruiting.h"
#include "Residence.h"
#include "Stamina.h"
#include "cScreenItemManagement.h"
#include "cScreenRivalGirls.h"
#include "TownLots.h"
#include "BuildingLinks.h"
#include "cShop.h"
#include "sStorage.h"
#include "Districts.h"
#include "Establishment.h"
#include "cTaxes.h"
#include "character/cGirlPool.h"
#include "character/cPlayer.h"

extern cConfig cfg;

namespace settings {
    extern const char* TAXES_RATE;
    extern const char* TAXES_MINIMUM;
    extern const char* WORLD_ENCOUNTER_CHANCE;
    extern const char* WORLD_ENCOUNTER_UNIQUE;
}

struct static_brothel_data {
    int    price;
    int business;
    BrothelCreationData data;
};

// the buildings the town sells: price, required # of businesses owned, starting rooms
// Stage 2a: no building needs extorted businesses any more, and the town sells no more brothels. Stage 3a: the
// brothels of the rivals can be taken over (Takeover.h); the buildings remember their lot (TownLots.h).
static static_brothel_data brothel_data[] = {
        { 15000, 0, 20, "Centre.jpg", BuildingType::CASINO },
        { 10000, 0, 20, "Farm.png", BuildingType::FARM },
        { 15000, 0, 20, "Arena.png", BuildingType::ARENA },
        { 20000, 0, 20, "Movies.jpg", BuildingType::THEATRE },
        { 15000, 0, 20, "Clinic.jpg", BuildingType::CLINIC },
        // stage 2a: the school and the workshop; stage 6b: on lots of their own, with placeholder art
        { 10000, 0, 20, "Brothel6.jpg", BuildingType::SCHOOL },
        { 10000, 0, 20, "Brothel5.jpg", BuildingType::WORKSHOP }
};

namespace {
    /// 1234567 -> "1,234,567"
    std::string with_thousands(long value)
    {
        std::string digits = std::to_string(value < 0 ? -value : value);
        std::string result;
        for (std::size_t i = 0; i < digits.size(); ++i) {
            if (i > 0 && (digits.size() - i) % 3 == 0) result += ',';
            result += digits[i];
        }
        return value < 0 ? "-" + result : result;
    }

    const sColor TEXT_100{0xF2, 0xEC, 0xE4};
    const sColor GAIN{0x4C, 0xBF, 0x82};
    const sColor LOSS{0xEF, 0x6B, 0x6F};
    const sColor WARNING{0xEE, 0x8A, 0x3C};
    const sColor BRASS{0xD9, 0xA4, 0x41};

    // the map's thresholds for status badges; they only decide what is shown
    constexpr int FILTH_BADGE = 50;
    constexpr int SECURITY_BADGE = 10;
    /// stage 5b: the girls of a rival that its card shows
    constexpr int BEST_GIRLS = 3;

    enum ETownAction {
        ACT_MANAGE, ACT_GIRLS, ACT_SETUP, ACT_MAKE_ACTIVE, ACT_BUY, ACT_OPEN, ACT_WALK,
        ACT_DEPOSIT, ACT_WITHDRAW, ACT_BORROW, ACT_REPAY, ACT_GIVE_SLAVES, ACT_GIVE_BUILDING, ACT_BRIBE, ACT_STOP_BRIBES,
        ACT_DONATE_50, ACT_DONATE_200, ACT_DONATE_500, ACT_PAPERS,
        ACT_WAR, ACT_BUYOUT, ACT_GUARD_BRIBE, ACT_STOP_GUARD_BRIBE, ACT_EXTORT_HERE,
        ACT_BUY_BEAST, ACT_BUY_BEASTS,
        ACT_RANSOM, ACT_ACCEPT_TRUCE, ACT_GIFT, ACT_TRIBUTARY, ACT_ALLIANCE, ACT_RIVAL_GIRLS,
        ACT_SEND_RECRUITER, ACT_CALL_RECRUITER, ACT_HOUSE_BET
    };

    /// Stage 2c: the slaves the moneylender takes against the debt (the ones who live in a building), dearest first.
    std::vector<sGirl*> moneylender_slaves()
    {
        std::vector<sGirl*> slaves;
        for (auto& building : g_Game->buildings().buildings()) {
            building->girls().apply([&](sGirl& girl) {
                if (girl.is_slave() && !girl.is_dead()) slaves.push_back(&girl);
            });
        }
        const auto& lender = g_Game->moneylender();
        std::stable_sort(slaves.begin(), slaves.end(), [&](sGirl* a, sGirl* b) {
            return lender.slave_value(*a) > lender.slave_value(*b);
        });
        return slaves;
    }

    /// Stage 2c: the buildings the moneylender takes against the debt (empty ones, and not the last brothel).
    std::vector<cBuilding*> moneylender_buildings()
    {
        std::vector<cBuilding*> taken;
        for (auto& building : g_Game->buildings().buildings()) {
            if (g_Game->moneylender().can_take(*building)) taken.push_back(building.get());
        }
        return taken;
    }

    /// "20% a week": how often a recruiter at the city gate brings a girl.
    std::string recruiter_chance(const sGirl& girl)
    {
        return std::to_string(recruiting::week_chance(girl)) + "% a week";
    }

    /// The slot in brothel_data of a lot where the town sells a building, -1 for the others.
    int slot_of(const std::string& lot) {
        // stage 6b: the school and the workshop on lots of their own
        static const char* const LOTS[] = {"centre", "farm", "arena", "studio", "clinic", "school", "workshop"};
        for (int i = 0; i < (int)(sizeof(LOTS) / sizeof(LOTS[0])); ++i) {
            if (lot == LOTS[i]) return i;
        }
        return -1;
    }

    /// "Slow Rabbit Dogs'" and "Knotted Gang's".
    std::string possessive(const std::string& name) {
        return name + (!name.empty() && (name.back() == 's' || name.back() == 'S') ? "'" : "'s");
    }

    /// Stage 3a: roughly how many, for what the player knows of a rival ("about 20").
    std::string about(int count) {
        if (count <= 0) return "none";
        if (count < 5) return std::to_string(count);
        return "about " + std::to_string((count + 2) / 5 * 5);
    }

    /// Stage 3a: what the player knows of a rival's purse.
    std::string purse(const cRival& rival) {
        if (rival.m_InTrouble) return "in trouble";
        if (rival.m_Gold < 10000) return "poor";
        if (rival.m_Gold < 40000) return "comfortable";
        return "rich";
    }

    struct sTypeText {
        const char* name;
        const char* icon;
        const char* medallion;
        const char* description;
    };

    sTypeText type_text(BuildingType type) {
        switch (type) {
            case BuildingType::BROTHEL: return {"Brothel", "b-brothel", "brothel",
                "Girls serve customers here: in the bedrooms, the massage rooms, on the stage and at the bar."};
            case BuildingType::CASINO:  return {"Casino", "b-centre", "centre",
                "Girls run the gambling tables, the bar and the shows here. Nothing goes further than a lap dance."};
            case BuildingType::FARM:    return {"Farm", "b-farm", "farm",
                "Girls grow crops, raise animals and make food, drinks and goods here."};
            case BuildingType::ARENA:   return {"Arena", "b-arena", "arena",
                "Girls fight here to entertain the crowds, and train their combat skills."};
            case BuildingType::THEATRE: return {"Theatre", "b-studio", "studio",
                "Girls act in plays here, from farces for the whole town to shows that end in bed."};
            case BuildingType::CLINIC:  return {"Clinic", "b-clinic", "clinic",
                "Doctors and nurses treat your girls here, and surgeons can change their bodies."};
            case BuildingType::HOUSE:   return {"House", "b-house", "house",
                "Your home. Girls keep house here, get used to you and your trade, and prepare feasts for the nobility."};
            case BuildingType::SCHOOL:  return {"Courtesan School", "b-school", "school",
                "Girls learn a trade here: service, medicine, the stage, the crafts or magic, and two attributes with it. A "
                "teacher takes four students; without one, a tutor comes for a fee."};
            case BuildingType::WORKSHOP: return {"Workshop", "b-workshop", "workshop",
                "Girls make weapons, shoes, jewellery, clothes and other goods here, and sellers sell them."};
        }
        return {"Building", "b-brothel", "brothel", ""};
    }

    sTownLotAction action(int id, std::string label, std::string key, SDL_Keycode code, bool enabled = true) {
        sTownLotAction result;
        result.id = id;
        result.label = std::move(label);
        result.key = std::move(key);
        result.keycode = code;
        result.enabled = enabled;
        return result;
    }

    /// Something went badly last week, e.g. an attack, a girl who ran away or got hurt.
    bool had_danger(const cBuilding& building) {
        if (building.m_Events.HasDanger()) return true;
        bool danger = false;
        building.girls().visit([&](const sGirl& girl) { danger = danger || girl.GetEvents().HasDanger(); });
        return danger;
    }
}

cScreenTown::cScreenTown() : cRmlScreen("Town", "town.rml") {}

cScreenTown::~cScreenTown() = default;

void cScreenTown::bind(Rml::DataModelConstructor& model)
{
    if (auto fact = model.RegisterStruct<sFact>()) {
        fact.RegisterMember("label", &sFact::label);
        fact.RegisterMember("value", &sFact::value);
        fact.RegisterMember("color", &sFact::color);
    }
    model.RegisterArray<std::vector<sFact>>();
    if (auto note = model.RegisterStruct<sNote>()) {
        note.RegisterMember("title", &sNote::title);
        note.RegisterMember("text", &sNote::text);
    }
    model.RegisterArray<std::vector<sNote>>();
    if (auto badge = model.RegisterStruct<sBadge>()) {
        badge.RegisterMember("icon", &sBadge::icon);
        badge.RegisterMember("text", &sBadge::text);
    }
    model.RegisterArray<std::vector<sBadge>>();
    if (auto action = model.RegisterStruct<sAction>()) {
        action.RegisterMember("label", &sAction::label);
        action.RegisterMember("key", &sAction::key);
        action.RegisterMember("off", &sAction::off);
    }
    model.RegisterArray<std::vector<sAction>>();
    if (auto overlay = model.RegisterStruct<sOverlay>()) {
        overlay.RegisterMember("label", &sOverlay::label);
        overlay.RegisterMember("icon", &sOverlay::icon);
        overlay.RegisterMember("title", &sOverlay::title);
        overlay.RegisterMember("tip", &sOverlay::tip);
    }
    model.RegisterArray<std::vector<sOverlay>>();
    if (auto owner = model.RegisterStruct<sKeyEntry>()) {
        owner.RegisterMember("label", &sKeyEntry::label);
        owner.RegisterMember("color", &sKeyEntry::color);
    }
    model.RegisterArray<std::vector<sKeyEntry>>();

    auto& v = m_View;
    for (auto [name, value] : {std::pair{"title", &v.title}, {"about", &v.about}, {"medal", &v.medal}, {"description", &v.description},
                               {"list_title", &v.list_title}, {"need", &v.need}, {"requirement", &v.requirement}, {"caption", &v.caption}}) {
        model.Bind(name, value);
    }
    for (auto [name, value] : {std::pair{"open", &v.open}, {"left", &v.left}, {"mine", &v.mine}, {"names", &v.names}, {"can_walk", &v.can_walk},
                               {"girl", &v.girl}, {"no_life", &v.no_life}}) {
        model.Bind(name, value);
    }
    model.Bind("facts", &v.facts);
    model.Bind("list", &v.list);
    model.Bind("notes", &v.notes);
    model.Bind("badges", &v.badges);
    model.Bind("actions", &v.actions);
    model.Bind("overlays", &v.overlays);
    model.Bind("overlay", &v.overlay);
    model.Bind("light", &v.light);
    model.Bind("owners", &v.owners);
}

void cScreenTown::setup()
{
    for (int i = 0; i < TOWN_OVERLAY_COUNT; ++i) {
        const auto& text = town_overlay_text(ETownOverlay(i));
        m_View.overlays.push_back({text.label, text.icon ? screen_parts::icon_file(text.icon) : "", i == 0 ? "Names only" : text.label,
                                   std::string(text.tooltip) + "\nV shows the next one, Shift+V only the names."});
    }
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("close", [this](action) { m_Map->CloseCard(); });
    page().OnAction("act", [this](action a) { m_Map->RunAction(a.number()); });
    page().OnAction("show", [this](action a) { m_Map->SetOverlay(ETownOverlay(a.number())); });
    page().OnAction("names", [this](action) {
        m_Map->SetShowNames(!m_Map->ShowNames());
        // the choice is kept with the settings of the interface
        cfg.set_value("interface.town-names", m_Map->ShowNames());
        cfg.save();
    });
    page().OnAction("walk", [this](action) { walk(); });
    page().OnAction("zoom", [this](action a) { zoom(a.number()); });
    page().OnAction("light", [this](action a) { choose_light(a.number()); });
    page().OnAction("active", [this](action) { show_active(); });

    // Escape closes the card first, see cTownMap::Key
    on_key(SDLK_ESCAPE, [this]() { go_back(); });
    on_key(SDLK_N, []() { end_week(); });
}

void cScreenTown::walk()
{
    do_walk();
    g_Game->DoWalkAround();
    refresh();
}

void cScreenTown::zoom(int steps)
{
    const SDL_Rect& vp = m_Map->camera().viewport();
    m_Map->camera().Step(steps, vp.x + vp.w / 2.f, vp.y + vp.h / 2.f, SDL_GetTicks());
}

void cScreenTown::choose_light(int light)
{
    if (m_View.no_life) return;
    cfg.set_value("interface.living-town", light != LIGHT_OFF);
    if (light != LIGHT_OFF) cfg.set_value("interface.town-light", light);
    cfg.save();
    update_viewport();
    show();
}

void cScreenTown::show_active()
{
    for (int i = 0; i < (int)m_Map->layout().lots.size(); ++i) {
        if (m_Map->info(i).active) m_Map->CenterOnLot(i);
    }
}

bool cScreenTown::card_covers(bool left)
{
    const sTownLot& lot = m_Map->layout().lots[m_Map->Selected()];
    SDL_Rect place = m_Map->LotScreenRect(m_Map->Selected());
    if (lot.kind == ETownLotKind::DISTRICT) {
        // its name; the district itself may be larger than the screen
        const SDL_FPoint at = m_Map->camera().ToScreen(lot.x, lot.y);
        place = SDL_Rect{(int)at.x - 1, (int)at.y, 2, 2};
    } else {
        // the picture of a building has free ground around it
        place.x += place.w / 6;
        place.w -= place.w / 3;
    }
    // the same distance to the edge on both sides
    const SDL_Rect card = page().area("#card");
    const int edge = std::min(card.x, GetGraphics().GetWidth() - card.x - card.w);
    return left ? place.x < edge + card.w : place.x + place.w > GetGraphics().GetWidth() - edge - card.w;
}

void cScreenTown::show()
{
    auto css = [](const sColor& color) {
        char text[8];
        std::snprintf(text, sizeof(text), "#%02X%02X%02X", color.r, color.g, color.b);
        return std::string(text);
    };
    auto& v = m_View;
    v.overlay = (int)m_Map->Overlay();
    v.caption = town_overlay_text(m_Map->Overlay()).caption;
    v.names = m_Map->ShowNames();
    v.owners.clear();
    if (m_Map->Overlay() == ETownOverlay::DISTRICTS) {
        for (const auto& entry : m_Map->DistrictKey()) v.owners.push_back({entry.label, css(entry.color)});
    }

    v.open = m_Map->IsCardOpen();
    if (v.open) {
        const sTownLotInfo& info = m_Map->info(m_Map->Selected());
        v.title = info.title;
        // e.g. "Brothel · Active building"; a building for sale is called by its type already
        v.about = info.type == info.title ? std::string() : info.type;
        if (!info.status.empty()) v.about += (v.about.empty() ? "" : " \u00B7 ") + info.status;
        v.mine = info.state == ETownLotState::OWNED;
        const bool for_sale = info.state == ETownLotState::FOR_SALE || info.state == ETownLotState::LOCKED;
        v.medal = "../../Themes/Default/Kit/medallion_" + info.medallion + (v.mine ? "_owned" : for_sale ? "_free" : "_neutral") + "@2x.png";
        v.description = info.description;
        v.facts.clear();
        for (const auto& fact : info.facts) v.facts.push_back({fact.label, fact.value, css(fact.color)});
        v.list_title = info.list_title;
        v.list.clear();
        for (const auto& line : info.list) v.list.push_back({line.label, line.value, css(line.color)});
        v.notes.clear();
        for (const auto& note : info.notes) v.notes.push_back({note.title, note.text});
        v.badges.clear();
        for (auto badge : info.badges) {
            v.badges.push_back({"../../Themes/Default/Kit/" + std::string(town_badge_image(badge)) + "@2x.png", town_badge_text(badge)});
        }
        v.need = info.need;
        v.requirement = info.requirement;
        v.actions.clear();
        for (const auto& action : info.actions) v.actions.push_back({action.label, action.key, !action.enabled});
    }
    page().Refresh();

    const int shown = std::exchange(m_Shown, m_Map->Selected());
    if (!v.open) return;
    // another building: from the top, and at the right again if that is free
    if (shown != m_Shown) {
        if (auto* body = page().query("#about-it")) body->SetScrollTop(0);
        v.left = card_covers(false) && !card_covers(true);
        page().Refresh();
    }
}

cBuilding& init_building(const static_brothel_data* data) {
    cBuilding& building = g_Game->buildings().AddBuilding( data->data);
    g_Game->gold().brothel_cost(data->price);
    return building;
}

void cScreenTown::update_viewport()
{
    if (!m_Map) {
        m_Map = std::make_unique<cTownMap>(window_manager().GetTheme().get_image("TownMap", "town_map.xml"));
        m_Map->SetCallbacks([this](const sTownLot& lot) { return lot_info(lot); },
                            [this](const sTownLot& lot, int act) { on_lot_action(lot, act); });
        m_Map->SetKeyCallback([this]() { return district_key(); });
        m_Map->SetShowNames(cfg.town_names());
        m_Map->SetChangeCallback([this]() { show(); });
    }
    // without a graphics card, the effects would be too slow
    const char* renderer = SDL_GetRendererName(window_manager().GetGraphics().GetRenderer());
    m_View.no_life = !LivesAnywhere && (!renderer || std::string(renderer) == SDL_SOFTWARE_RENDERER);
    const int light = std::clamp(cfg.town_light(), 0, 2);
    m_View.light = cfg.living_town() && !m_View.no_life ? light : LIGHT_OFF;
    m_Map->SetLight(ETownLight(light));
    m_Map->SetLiving(m_View.light != LIGHT_OFF);
    m_Map->SetDate(g_Game->date().year, g_Game->date().month, g_Game->date().day);
    std::vector<std::pair<std::string, bool>> feasts;
    for (const auto& feast : town_feasts::this_week()) feasts.emplace_back(feast.Where, feast.Fireworks);
    m_Map->SetFeasts(feasts);
    const CGraphics& gfx = window_manager().GetGraphics();
    // the map fills the screen below the HUD
    const int top = HasHud() ? window_manager().GetTheme().hud_height() : 0;
    m_Map->SetViewport(SDL_Rect{0, top, gfx.GetWidth(), gfx.GetHeight() - top});
}

void cScreenTown::init(bool back)
{
    // a new visit starts on the map; coming back (from an amount prompt) keeps the card with fresh numbers
    if (!back && m_Map) m_Map->CloseCard();
    refresh();
}

void cScreenTown::refresh()
{
    m_View.can_walk = g_Game->CanWalkAround();
    update_viewport();
    m_Map->Refresh();

    // the size of the picture a script may show: it chooses the picture by it
    m_View.girl = true;
    page().Refresh();
    place_picture();
    HideWidget(m_MainImageId, true);
    m_View.girl = false;
    page().Refresh();
}

namespace {
    /// Stage 3a: the card of a rival's brothel: what the player knows of the rival, and war or a purchase. Stage 3c: its
    /// character and attitude, and the deals: a truce, a gift, a tributary.
    void fill_rival(const cRival& rival, sTownLotInfo& info) {
        auto add_fact = [&](std::string label, std::string value, sColor color = TEXT_100) {
            info.facts.push_back(sTownFact{std::move(label), std::move(value), color});
        };
        const auto& rivals = g_Game->rivals();
        const auto& data = establishment::class_data(rival.m_Class);
        const long price = takeover::buyout_price(rival);
        const std::string why_not = takeover::why_not_buy(rival);
        const bool tributary = rival.m_Relation == ERivalRelation::TRIBUTARY;
        const bool for_sale = rival.m_InTrouble || tributary;

        info.icon = "b-brothel";
        info.medallion = "brothel";
        info.look = (int)rival.m_Class;
        info.title = rival.m_BrothelName;
        info.type = data.Name;
        switch (rival.m_Relation) {
            case ERivalRelation::WAR:       info.status = "At war with you: " + rival.m_Name; break;
            case ERivalRelation::TRUCE:     info.status = "Truce: " + rival.m_Name; break;
            case ERivalRelation::TRIBUTARY: info.status = "Your tributary: " + rival.m_Name; break;
            case ERivalRelation::ALLIED:    info.status = "Your ally: " + rival.m_Name; break;
            default:                        info.status = "Rival: " + rival.m_Name; break;
        }
        if (for_sale) {
            // for sale: the map shows the price under its name
            info.state = why_not.empty() ? ETownLotState::FOR_SALE : ETownLotState::LOCKED;
            // the map shows the type of a lot for sale as its name: the card then needs the class in its status
            info.type = rival.m_BrothelName;
            info.status = std::string(data.Name) + " \u00B7 " + info.status + (rival.m_InTrouble ? ", in trouble" : "");
            info.price = with_thousands(price);
            if (!why_not.empty()) {
                info.lock_text = "Needs " + with_thousands(price - std::max(0L, (long)g_Game->gold().ival())) +
                                 " more gold";
                info.requirement = why_not;
            }
        } else {
            info.state = ETownLotState::RIVAL;
        }

        // what it does now, and why it thinks of the player as it does
        if (tributary) {
            info.description = "Pays you a tenth of its income, leaves you alone and sells you the house with the "
                               "girls who stay. A war would break your word.";
        } else if (rival.m_InTrouble) {
            info.description = "Cannot pay its gangs and girls: sells the house for half its worth and the girls "
                               "who stay for half their market price, or becomes your tributary.";
        } else if (rival.at_war() && rival.m_OffersTruce) {
            const int ceded = rival.businesses() / diplomacy::CEDED_DIVISOR;
            info.description = "Is losing the war and offers a truce: " + std::to_string(ceded) +
                               (ceded == 1 ? " business" : " businesses") + " for " +
                               std::to_string(diplomacy::TRUCE_WEEKS) + " weeks of peace.";
        } else if (rival.at_war()) {
            info.description = "Its gangs come for you anywhere: keep a gang on guard. Your sabotage hits only " +
                               rival.m_Name + ", and storms the house once only its garrison is left.";
        } else if (rival.m_Relation == ERivalRelation::ALLIED) {
            info.description = "Sends half its gangs against " + rival.m_AllyAgainst + " each week and keeps "
                               "what it takes, until " + rival.m_AllyAgainst + " falls or you make a truce with it.";
        } else if (rival.m_Relation == ERivalRelation::TRUCE) {
            info.description = "Neither of you attacks the other for " + std::to_string(rival.m_TruceWeeks) +
                               (rival.m_TruceWeeks == 1 ? " more week" : " more weeks") +
                               ". A war now would break your word.";
        } else if (rival.m_Stance == diplomacy::EStance::REVENGE) {
            // stage 5a: the stance of the week
            info.description = "Wants revenge for " + cRivalManager::revenge_reason(rival) + ": a gang comes for you "
                               "each week until you leave " + rival.m_Name + " alone for " +
                               std::to_string(diplomacy::revenge_weeks(rival.m_Character)) + " weeks.";
        } else if (rival.m_Stance == diplomacy::EStance::RETREAT) {
            info.description = "Has lost too many men: its gangs guard the house and attack nobody.";
        } else {
            info.description = diplomacy::description(rival.m_Character);
        }
        const std::string reasons = rival.m_Attitude.reasons_text(2);
        if (!reasons.empty()) info.description += " It remembers: " + reasons + ".";

        sColor attitude = TEXT_100;
        switch (rival.m_Attitude.tier()) {
            case factions::ETier::ALLY:
            case factions::ETier::FAVOURABLE: attitude = GAIN; break;
            case factions::ETier::HOSTILE: attitude = WARNING; break;
            case factions::ETier::ENEMY: attitude = LOSS; break;
            default: break;
        }
        add_fact("Owner", rival.m_Name);
        add_fact("Character", diplomacy::name(rival.m_Character));
        add_fact("Attitude", rival.m_Attitude.text(), attitude);
        // stage 5d: the church judges the rivals too
        const int church_standing = church::standing(rival);
        add_fact("Church", church::text(rival), church_standing <= factions::HOSTILE_FROM ? GAIN
                                               : church_standing >= factions::FAVOURABLE_FROM ? WARNING : TEXT_100);
        // stage 5a: what it does this week
        const sColor stance = rival.m_Stance == diplomacy::EStance::REVENGE ? LOSS
                            : rival.m_Stance == diplomacy::EStance::RETREAT ? GAIN : TEXT_100;
        add_fact("Stance", diplomacy::stance_name(rival.m_Stance), stance);
        // stage 6c: at war, how many of them guard the house
        const int garrison = takeover::garrison(rival);
        add_fact("Gangs", std::to_string(rival.m_NumGangs) +
                          (garrison > 0 ? " \u00B7 " + std::to_string(garrison) + " guard the house" : std::string()),
                 rival.m_NumGangs > 0 ? WARNING : GAIN);
        // stage 5b: its girls are real girls, and the player can see them
        add_fact("Girls", std::to_string(rival.num_girls()));
        add_fact("Businesses", std::to_string(rival.businesses()));
        add_fact("Gold", purse(rival), rival.m_InTrouble ? GAIN : TEXT_100);
        add_fact("Rooms", std::to_string(rival.m_Rooms));
        if (for_sale) {
            add_fact("Price", with_thousands(price) + " gold", why_not.empty() ? GAIN : LOSS);
            // the study of 25 December: the girls who stay are part of the price
            const int staying = takeover::girls_bought(rival);
            add_fact("The house", with_thousands(takeover::house_price(rival)) + " gold");
            add_fact(staying == 1 ? "1 girl stays" : std::to_string(staying) + " girls stay",
                     with_thousands(takeover::girls_price(rival)) + " gold");
        }

        // stage 5b: its best girls, and a button for all of them below the deals
        info.list_title = rival.num_girls() > 0 ? "Its best girls" : "";
        for (const sGirl* girl : rival_girls::best(rival.m_Girls, rival.m_Class, BEST_GIRLS)) {
            info.list.push_back(sTownFact{girl->FullName(),
                                          std::string(establishment::grade_letter(rival_girls::grade(*girl))) +
                                          " \u00B7 " + (girl->is_slave() ? "slave" : "free") + " \u00B7 " +
                                          std::to_string(rival_girls::weekly_income(*girl, rival.m_Class)) + " a week",
                                          TEXT_100});
        }

        // the deals, at most three; the first is the one that the state calls for
        static const char* const KEYS[] = {"Enter", "2", "3", "4"};
        static const SDL_Keycode CODES[] = {SDLK_1, SDLK_2, SDLK_3, SDLK_4};
        auto add_action = [&](int id, std::string label, const std::string& why_not_now) {
            const std::size_t i = info.actions.size();
            if (i >= 3) return;
            info.actions.push_back(action(id, std::move(label), KEYS[i], CODES[i], why_not_now.empty()));
            // a war is not declared with the key that only confirms
            if (id == ACT_WAR) {
                info.actions.back().careful = true;
                if (i == 0) info.actions.back().key = "1";
            }
            // the reason the first deal cannot be made, unless the price already explains itself
            if (i == 0 && !why_not_now.empty() && info.requirement.empty()) info.requirement = why_not_now;
        };
        if (for_sale) add_action(ACT_BUYOUT, "Buy for " + with_thousands(price) + " gold", why_not);
        if (rival.m_InTrouble && !tributary) {
            add_action(ACT_TRIBUTARY, "Take as tributary", rivals.why_not_tributary(rival));
        }
        switch (rival.m_Relation) {
            case ERivalRelation::WAR:
                if (rival.m_OffersTruce) {
                    add_action(ACT_ACCEPT_TRUCE, "Accept the truce", rivals.why_not_accept_truce(rival));
                } else {
                    add_action(ACT_RANSOM, "Offer a truce for " + with_thousands(rivals.ransom(rival)) + " gold",
                               rivals.why_not_ransom(rival));
                }
                break;
            case ERivalRelation::TRUCE:
                add_action(ACT_WAR, "Break the truce", rivals.why_not_war(rival));
                break;
            case ERivalRelation::TRIBUTARY:
                add_action(ACT_WAR, "Declare war", rivals.why_not_war(rival));
                break;
            case ERivalRelation::ALLIED:
                // no war on it while the common war lasts (one war at a time)
                add_action(ACT_GIFT, "Send a gift (" + std::to_string(diplomacy::GIFT_GOLD) + " gold)",
                           rivals.why_not_gift(rival));
                break;
            default:
                // at war with another rival: the alliance first, as the war cannot be declared
                if (rivals.enemy()) {
                    add_action(ACT_ALLIANCE, "Ask for help (" + with_thousands(rivals.war_chest(rival)) + " gold)",
                               rivals.why_not_alliance(rival));
                    add_action(ACT_GIFT, "Send a gift (" + std::to_string(diplomacy::GIFT_GOLD) + " gold)",
                               rivals.why_not_gift(rival));
                } else {
                    add_action(ACT_WAR, "Declare war", rivals.why_not_war(rival));
                    add_action(ACT_GIFT, "Send a gift (" + std::to_string(diplomacy::GIFT_GOLD) + " gold)",
                               rivals.why_not_gift(rival));
                }
                break;
        }
        // stage 8 of the arena: a bet on a fight between two of their women
        const std::string bet = houses::text(rival);
        if (!bet.empty()) info.description = "Your bet: " + bet + " " + info.description;
        // a click tells him why it does not bet now
        if (houses::possible() && !for_sale) add_action(ACT_HOUSE_BET, "Bet on a fight or race", bet);
        // stage 5b: all its girls, on a screen of their own
        if (rival.num_girls() > 0) {
            const std::size_t i = info.actions.size();
            info.actions.push_back(action(ACT_RIVAL_GIRLS, "Its girls", KEYS[i], CODES[i]));
        }
    }
}

namespace {
    const sColor NOBODY{0x8A, 0x84, 0x94};

    /// Stage 6b: the colour of a rival in the Districts overlay. It belongs to the lot, so that it stays when another
    /// rival takes the lot over; none is the gold of "yours" or the blue of "for sale", and they differ in lightness
    /// as well as in hue (the Okabe-Ito colours that a colour-blind player tells apart best).
    sColor rival_color(const std::string& lot) {
        if (lot == "brothel_2") return sColor{0xD5, 0x5E, 0x00};    // vermillion
        if (lot == "brothel_3") return sColor{0x00, 0x9E, 0x73};    // bluish green
        if (lot == "brothel_4") return sColor{0xCC, 0x79, 0xA7};    // reddish purple
        if (lot == "brothel_5") return sColor{0x6A, 0x4C, 0x9C};    // violet
        return sColor{0xC0, 0xC0, 0xC0};
    }

    /// Stage 6b: what a district's brothels see of their guests, e.g. "More rich (+10)", or "" for none.
    std::string guest_text(districts::EDistrict district) {
        const int shift = districts::data(district).GuestShift;
        if (shift > 0) return "More rich (+" + std::to_string(shift) + ")";
        if (shift < 0) return "More poor (+" + std::to_string(-shift) + ")";
        return {};
    }

    /// Stage 3c: the card of a district: who holds what there, what a business pays, and the extortion.
    sTownLotInfo district_info(districts::EDistrict district) {
        using districts::EDistrict;
        sTownLotInfo info;
        auto add_fact = [&](std::string label, std::string value, sColor color = TEXT_100) {
            info.facts.push_back(sTownFact{std::move(label), std::move(value), color});
        };
        const auto& data = districts::data(district);
        const auto& gangs = g_Game->gang_manager();
        const bool target = gangs.extortion_target() == district;
        info.state = ETownLotState::SERVICE;
        info.icon = "flag";
        switch (district) {
            case EDistrict::ROSE_STREET: info.medallion = "district_rose"; break;
            case EDistrict::MARKET:      info.medallion = "district_market"; break;
            case EDistrict::UPPER_TOWN:  info.medallion = "district_upper"; break;
            case EDistrict::LOWER_TOWN:  info.medallion = "district_lower"; break;
            case EDistrict::HARBOUR:     info.medallion = "district_harbour"; break;
        }
        info.title = data.Name;
        info.type = "District";
        info.status = target ? "Your gangs extort here" : "";
        info.marked = target;
        info.lock_text = districts::control_text(district);
        // stage 6b: five districts, a rival's brothel in each but Rose Street
        switch (district) {
            case EDistrict::ROSE_STREET:
                info.description = "The pleasure quarter, home of the Golden Rose. Whoever holds more than half of a "
                                   "district gets its brothels' guests: 10% more for their own, 10% fewer for the "
                                   "others'.";
                break;
            case EDistrict::MARKET:
                info.description = "Shops, the temple, the moneylender and the casino. Plain businesses: they pay 10 "
                                   "gold a week, and only the guard minds the rackets.";
                break;
            case EDistrict::UPPER_TOWN:
                info.description = "The city hall and the rich. A business pays twice as much, but the guard notices "
                                   "twice as much, and the nobility minds: a point a week for every 25 businesses you "
                                   "hold here. Its brothels get more rich guests.";
                break;
            case EDistrict::LOWER_TOWN:
                info.description = "The city gate, the prison, the workshops and the poor. A business pays half, and "
                                   "the guard notices half. Whoever holds more than half of it gets its poor: your "
                                   "recruiting gangs find 2 more men. Its brothels get more poor guests.";
                break;
            case EDistrict::HARBOUR:
                info.description = "The docks and the slave market by the river: sailors, dockers and smugglers. A "
                                   "business pays 10 gold a week, and only the guard minds the rackets.";
                break;
        }
        // stage 6b: its colour in the Districts overlay, by who holds most of it
        if (districts::player_majority(district)) info.tint = BRASS;
        else info.tint = NOBODY;
        for (const auto& rival : g_Game->rivals().GetRivals()) {
            if (districts::at(rival->m_Businesses, district) >= districts::majority(district)) {
                info.tint = rival_color(rival->m_Lot);
            }
        }

        const int size = data.Businesses;
        const int yours = gangs.businesses(district);
        add_fact("Yours", std::to_string(yours) + " of " + std::to_string(size),
                 districts::player_majority(district) ? GAIN : TEXT_100);
        add_fact("Free", std::to_string(districts::free_businesses(district)));
        // stage 5d: how much the district fears the player
        add_fact("Your fear", std::to_string(g_Game->fear().value(district)) +
                              (fear::feared(district) ? " (feared)" : std::string()),
                 fear::feared(district) ? WARNING : TEXT_100);
        for (const auto& rival : g_Game->rivals().GetRivals()) {
            const int theirs = districts::at(rival->m_Businesses, district);
            if (theirs <= 0) continue;
            add_fact(rival->m_Name, std::to_string(theirs), theirs >= districts::majority(district) ? LOSS : TEXT_100);
        }
        add_fact("A business pays", std::to_string(data.Income) + " gold a week");
        add_fact("The guard notices",
                 data.SuspicionPercent > 100 ? "Twice as much" : (data.SuspicionPercent < 100 ? "Half as much" : "As usual"),
                 data.SuspicionPercent > 100 ? WARNING : TEXT_100);
        add_fact("Majority", std::to_string(districts::majority(district)) + " businesses");
        add_fact("Guests for you", std::to_string(districts::guests_limit(district)) + " a shift");
        const std::string guests = guest_text(district);
        if (!guests.empty()) add_fact("Brothel guests", guests);
        // stage 8 of the arena: the winner of the big tournament went through it
        if (const int weeks = parade::weeks_left(district)) {
            add_fact("Parade, " + std::to_string(weeks) + (weeks == 1 ? " week" : " weeks"), "+" + std::to_string(parade::GUESTS) + "% guests", GAIN);
        }

        info.actions.push_back(action(ACT_EXTORT_HERE, target ? "Your gangs extort here" : "Extort here", "Enter",
                                      SDLK_1, !target));
        return info;
    }
}

sTownLotInfo cScreenTown::lot_info(const sTownLot& lot) const
{
    // stage 3c: the label of a district
    districts::EDistrict district;
    if (districts::of_label(lot.name, district)) return district_info(district);
    sTownLotInfo info = building_info(lot);
    // and the district of every building in the town
    if (info.state != ETownLotState::HIDDEN && districts::of_lot(lot.name, district)) {
        info.facts.push_back(sTownFact{"District", districts::name(district), TEXT_100});
        // stage 6b: a brothel in Upper or Lower Town gets other guests
        if (lot.kind == ETownLotKind::BROTHEL) {
            info.facts.push_back(sTownFact{"Most guests", std::to_string(districts::guests_limit(district)) +
                                                          " a shift", TEXT_100});
        }
        const std::string guests = guest_text(district);
        if (lot.kind == ETownLotKind::BROTHEL && !guests.empty()) {
            info.facts.push_back(sTownFact{"Guests", guests, TEXT_100});
        }
        // the district changes nothing for the other houses with guests
        const cBuilding* building = g_Game->buildings().building_on(lot.name);
        const int slot = slot_of(lot.name);
        if (building ? links::town_guests(building->type())
                     : slot >= 0 && links::town_guests(brothel_data[slot].data.type)) {
            info.facts.push_back(sTownFact{"Guests", "From all the town", TEXT_100});
        }
    }
    return info;
}

void cScreenTown::choose_bet_fighter(const std::string& lot)
{
    const cRival* rival = g_Game->rivals().rival_on(lot);
    if (!rival) return;
    const auto pairs = houses::choice(*rival);
    std::vector<std::string> options;
    for (const auto& pair : pairs) options.push_back(houses::text(pair));
    options.emplace_back("No bet");
    input_choice(houses::question(*rival), options, [this, lot, pairs](int choice) {
        if (choice >= 0 && choice < static_cast<int>(pairs.size())) choose_bet_stake(lot, pairs[choice]);
    });
}

void cScreenTown::choose_bet_stake(const std::string& lot, const houses::sPair& pair)
{
    const cRival* rival = g_Game->rivals().rival_on(lot);
    if (!rival) return;
    const auto stakes = houses::stakes(*rival, pair);
    std::vector<std::string> options;
    for (const auto& stake : stakes) options.push_back(stake.Text);
    options.emplace_back("No bet");
    const std::string nothing = stakes.empty() ? "\n\nYou two have nothing to bet that is worth about the same, or not enough gold." : "";
    input_choice(houses::question(*rival, pair) + nothing, options, [this, lot, pair, stakes](int choice) {
        cRival* rival = g_Game->rivals().rival_on(lot);
        if (!rival || choice < 0 || choice >= static_cast<int>(stakes.size())) return;
        const std::string result = houses::make(*rival, pair, stakes[choice]);
        if (!result.empty()) push_notice(result, COLOR_POSITIVE);
        m_Map->Refresh();
    });
}

std::vector<sTownKeyEntry> cScreenTown::district_key() const
{
    // stage 6b: the key of the Districts overlay: the player, the rivals by their lots, and nobody
    std::vector<sTownKeyEntry> key{{BRASS, "You"}};
    for (const auto& rival : g_Game->rivals().GetRivals()) key.push_back({rival_color(rival->m_Lot), rival->m_Name});
    key.push_back({NOBODY, "Nobody"});
    return key;
}

sTownLotInfo cScreenTown::building_info(const sTownLot& lot) const
{
    sTownLotInfo info;
    const int slot = slot_of(lot.name);
    cBuilding* active = window_manager().GetActiveBuilding();

    auto add_fact = [&](std::string label, std::string value, sColor color = TEXT_100) {
        info.facts.push_back(sTownFact{std::move(label), std::move(value), color});
    };
    // stage 3b: how a faction stands to the player, coloured by its tier
    auto add_faction_fact = [&](factions::EFaction faction) {
        const int standing = g_Game->factions().standing(faction);
        sColor color = TEXT_100;
        switch (factions::tier_of(standing)) {
            case factions::ETier::ALLY:
            case factions::ETier::FAVOURABLE: color = GAIN; break;
            case factions::ETier::HOSTILE: color = WARNING; break;
            case factions::ETier::ENEMY: color = LOSS; break;
            default: break;
        }
        add_fact(factions::short_name(faction), factions::standing_text(standing), color);
    };
    auto fill_owned = [&](cBuilding& building) {
        auto text = type_text(building.type());
        info.state = ETownLotState::OWNED;
        info.icon = text.icon;
        info.medallion = text.medallion;
        info.look = (int)building.brothel_class();
        info.title = building.name();
        info.type = text.name;
        info.active = &building == active;
        info.status = info.active ? "Active building" : "Yours";
        info.description = text.description;

        const long profit = building.week_profit();
        add_fact("Girls / rooms", std::to_string(building.num_girls()) + " / " + std::to_string(building.num_rooms()));
        add_fact("Profit last week", (profit > 0 ? "+" : "") + with_thousands(profit),
                 profit > 0 ? GAIN : (profit < 0 ? LOSS : TEXT_100));
        if (building.goods_worth() > 0) {
            add_fact("Of it in gold", with_thousands(building.cash_profit()));
            add_fact("Goods made", with_thousands(building.goods_worth()));
        }
        add_fact("Filth", std::to_string(building.filthiness()),
                 building.filthiness() >= FILTH_BADGE ? WARNING : TEXT_100);
        const bool low_security = building.type() == BuildingType::BROTHEL && building.num_girls() > 0 &&
                                  building.security() < SECURITY_BADGE;
        add_fact("Security", std::to_string(building.security()), low_security ? WARNING : TEXT_100);

        info.stats.known = true;
        info.stats.profit = profit;
        info.stats.filth = building.filthiness();
        info.stats.filth_high = building.filthiness() >= FILTH_BADGE;
        info.stats.security = building.security();
        info.stats.security_low = low_security;
        info.stats.girls = building.num_girls();
        info.stats.rooms = building.num_rooms();

        const std::string gave = links::last_week(building);
        if (!gave.empty()) {
            info.notes.push_back({building.type() == BuildingType::BROTHEL ? "With your other buildings"
                                                                           : "What it gives the others", gave});
        }
        info.need = building_need(building);
        if (had_danger(building)) info.badges.push_back(ETownBadge::CRITICAL);
        if (profit < 0) info.badges.push_back(ETownBadge::LOSS);
        if (building.filthiness() >= FILTH_BADGE) info.badges.push_back(ETownBadge::FILTH);
        if (low_security) info.badges.push_back(ETownBadge::SECURITY_LOW);

        info.actions.push_back(action(ACT_MANAGE, "Manage", "Enter", SDLK_1));
        info.actions.push_back(action(ACT_GIRLS, "Girls", "2", SDLK_2));
        info.actions.push_back(action(ACT_SETUP, "Setup", "3", SDLK_3));
        if (!info.active) info.actions.push_back(action(ACT_MAKE_ACTIVE, "Set active", "4", SDLK_4));
    };

    // stage 3a: every building remembers its lot
    if (cBuilding* building = g_Game->buildings().building_on(lot.name)) {
        fill_owned(*building);
        if (lot.name == "player_house") info.title = residence::is_residence(*building) ? "Your Residence" : "Your House";
        // Tab goes through the brothel street first and shows the house last
        info.order = town_lots::order_of(lot.name);
        return info;
    }
    if (lot.name == "player_house") return info;

    // stage 3a: the brothel of a rival
    if (const cRival* rival = g_Game->rivals().rival_on(lot.name)) {
        fill_rival(*rival, info);
        return info;
    }

    if (slot >= 0) {
        const auto& data = brothel_data[slot];
        const auto type = data.data.type;
        // the town sells each of these buildings once
        if (g_Game->buildings().num_buildings(type) > 0) return info;

        auto text = type_text(type);
        const long gold = g_Game->gold().ival();
        const int businesses = g_Game->gang_manager().GetNumBusinessExtorted();
        const bool rich = g_Game->gold().afford(data.price);
        const bool enough = businesses >= data.business;
        info.state = rich && enough ? ETownLotState::FOR_SALE : ETownLotState::LOCKED;
        info.icon = text.icon;
        info.medallion = text.medallion;
        info.title = text.name;
        info.type = text.name;
        info.status = "For sale";
        info.description = text.description;
        info.price = with_thousands(data.price);
        add_fact("Price", with_thousands(data.price) + " gold", rich ? GAIN : LOSS);
        add_fact("Businesses", data.business > 0 ? std::to_string(businesses) + " of " + std::to_string(data.business)
                                                 : "none needed", enough ? GAIN : LOSS);
        add_fact("Rooms", std::to_string(data.data.rooms));
        add_fact("Your gold", with_thousands(gold));
        const auto& outline = links::outline(type);
        add_fact(outline.High > 0 ? "8 girls earn a week" : "A week", links::earns_text(outline),
                 outline.High > 0 ? TEXT_100 : WARNING);
        info.notes.push_back({"What it gives the others", outline.Gives});
        info.notes.push_back({"Who works there", outline.Needs});

        if (!enough) {
            info.lock_text = "Needs " + std::to_string(data.business - businesses) + " more businesses";
        } else if (!rich) {
            info.lock_text = "Needs " + with_thousands(data.price - gold) + " more gold";
        }
        if (!rich || !enough) {
            std::string need;
            if (!rich) need = with_thousands(data.price - gold) + " more gold";
            if (!enough) {
                need += (need.empty() ? "" : " and ") + std::string("control of ") +
                        std::to_string(data.business - businesses) + " more businesses";
            }
            info.requirement = "You need " + need + " to buy it.";
            if (!enough) info.requirement += " Gangs that extort businesses win you more.";
        }
        info.actions.push_back(action(ACT_BUY, "Buy for " + with_thousands(data.price) + " gold", "Enter", SDLK_1,
                                      info.state == ETownLotState::FOR_SALE));
        return info;
    }

    // the places of the town
    struct sPlace { const char* lot; const char* title; const char* icon; const char* medallion; const char* action;
                    const char* description; };
    static const sPlace places[] = {
            {"shop", "Shop", "b-shop", "shop", "Open the shop",
             "Buy and sell items, and hand them out to your girls. It also has a few beasts for the arena."},
            {"slave_market", "Slave Market", "b-slave-market", "slave_market", "See the slaves",
             "Buy slaves to work in your buildings."},
            {"town_hall", "Mayor's Office", "b-mayor", "town_hall", "Set bribes\u2026",
             "Bribes to the officials win the city hall over: lower taxes, cheaper licences, a kinder judge, the "
             "complaints buried. Fewer raids cost a bribe to the captain, at the prison."},
            {"bank", "Moneylender", "b-bank", "bank", "Deposit\u2026",
             "Savings earn 1.5% a week, at some risk. Loans cost 4% a week, with no term. Above 10,000 gold of debt "
             "come reminders, a collector, then an assassin."},
            {"prison", "Prison", "b-prison", "prison", "Visit the prison",
             "Make free prisoners an offer, buy slaves nobody owns and get your own people out. The captain of the guard sits here too: "
             "a bribe each week wins the guard over and makes the raids rarer."},
            {"city_gate", "City Gate", "b-gate", "city_gate", "Walk around town",
             "Women who look for work come to town here. Walk around town once a week, and send one of your free girls to "
             "talk to them: a recruiter stands here day and night."},
            {"temple", "Temple", "b-temple", "temple", "Give 50",
             "The priests judge everyone in town by their deeds and preach against the worst: their guests stay away. "
             "A gift to the temple wins the church over, once a week."},
    };
    for (const auto& place : places) {
        if (lot.name != place.lot) continue;
        info.state = ETownLotState::SERVICE;
        info.icon = place.icon;
        info.medallion = place.medallion;
        info.title = place.title;
        info.type = "Town";
        info.description = place.description;
        if (lot.name == "bank") {
            // stage 2c: the moneylender keeps the savings and lends to the player
            const sMoneylender& lender = g_Game->moneylender();
            const long banked = g_Game->GetBankMoney();
            const long on_hand = g_Game->gold().ival();
            const long owed = lender.Debt;
            if (owed > 0) info.status = "You owe " + with_thousands(owed) + " gold";
            else info.status = with_thousands(banked) + " gold saved";
            add_fact("Savings", with_thousands(banked) + " gold", BRASS);
            add_fact("On hand", with_thousands(on_hand) + " gold", on_hand < 0 ? LOSS : TEXT_100);
            add_fact("Interest", "+" + with_thousands(banked * moneylender::SAVINGS_RATE_PERMILLE / 1000) + " a week",
                     banked > 0 ? GAIN : TEXT_100);
            if (owed > 0) {
                const bool near = owed >= moneylender::DEBT_WARNING;
                add_fact("You owe", with_thousands(owed) + " / " + with_thousands(moneylender::DEBT_LIMIT),
                         LOSS);
                add_fact("Interest due", with_thousands(lender.interest()) + " this week", TEXT_100);
                add_fact("Moneylender", lender.Step == 0 && near ? "Near his limit" : moneylender::step_name(lender.Step),
                         lender.Step > 0 ? LOSS : near ? WARNING : TEXT_100);
                if (lender.Step > 0) info.badges.push_back(ETownBadge::CRITICAL);
            } else {
                add_fact("You may borrow", with_thousands(lender.limit()) + " gold");
            }
            // the amounts start at all of it, so Enter twice moves everything
            info.actions.push_back(action(ACT_DEPOSIT, place.action, "Enter", SDLK_1, on_hand > 0));
            info.actions.push_back(action(ACT_WITHDRAW, "Withdraw\u2026", "2", SDLK_2, banked > 0));
            info.actions.push_back(action(ACT_BORROW, "Borrow\u2026", "3", SDLK_3, !lender.owes()));
            info.actions.push_back(action(ACT_REPAY, "Repay\u2026", "4", SDLK_4, lender.owes() && on_hand > 0));
            info.actions.push_back(action(ACT_GIVE_SLAVES, "Give slaves\u2026", "5", SDLK_5,
                                          lender.owes() && !moneylender_slaves().empty()));
            info.actions.push_back(action(ACT_GIVE_BUILDING, "Give a building\u2026", "6", SDLK_6,
                                          lender.owes() && !moneylender_buildings().empty()));
        } else if (lot.name == "town_hall") {
            const int influence = g_Game->GetInfluence();
            const int bribes = g_Game->GetBribeRate();
            info.status = "Your influence " + std::to_string(influence) + "%";
            // stage 3b: the city hall's standing first, next to the bribes that win it over
            add_faction_fact(factions::EFaction::CITY_HALL);
            add_fact("Bribes", bribes > 0 ? with_thousands(bribes) + " gold a week" : "None");
            add_fact("Your influence", std::to_string(influence) + "%", influence > 0 ? GAIN : TEXT_100);
            const double tax = effective_tax_rate(g_Game->settings().get_float(settings::TAXES_RATE),
                                                  g_Game->settings().get_float(settings::TAXES_MINIMUM), influence);
            add_fact("Taxes", std::to_string((int)std::lround(tax * 100)) + "% of income");
            // stage 3b: a city hall on your side buries the complaints, and the suspicion falls faster
            const int fade = law::suspicion_fade_now();
            add_fact("Suspicion falls", std::to_string(fade) + "% a week",
                     fade > factions::SUSPICION_FADE_PERCENT ? GAIN : TEXT_100);
            // the rivals with the most influence
            std::vector<std::pair<int, std::string>> rivals;
            for (auto& rival : g_Game->rivals().GetRivals()) {
                if (rival->m_Influence > 0) rivals.emplace_back(rival->m_Influence, rival->m_Name);
            }
            std::sort(rivals.begin(), rivals.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
            if (rivals.empty()) {
                add_fact("Rivals", "No influence");
            } else {
                add_fact("Strongest rival", rivals.front().second + " " + std::to_string(rivals.front().first) + "%",
                         WARNING);
            }
            info.actions.push_back(action(ACT_BRIBE, place.action, "Enter", SDLK_1));
            info.actions.push_back(action(ACT_STOP_BRIBES, "Stop bribes", "2", SDLK_2, bribes > 0));
        } else if (lot.name == "temple") {
            // stage 6b: the temple has a building of its own on the market square; the donations and the church's
            // standing moved here from the town hall, the rules did not change
            const bool can_donate = g_Game->CanDonateToTemple();
            const int church = g_Game->factions().standing(factions::EFaction::CHURCH);
            add_faction_fact(factions::EFaction::CHURCH);
            add_fact("Donation", can_donate ? "None this week" : "You gave this week", can_donate ? TEXT_100 : GAIN);
            // who the priests preach against now: anyone whose deeds turned the church hostile, the player too
            std::string preached;
            if (factions::sermon_percent(church) > 0) preached = "you";
            for (const auto& rival : g_Game->rivals().GetRivals()) {
                if (church::sermon_percent(*rival) <= 0) continue;
                preached += (preached.empty() ? "" : ", ") + rival->m_Name;
            }
            add_fact("Sermons against", preached.empty() ? "Nobody" : preached, preached.empty() ? TEXT_100 : WARNING);
            info.status = preached.empty() ? "The priests preach peace" : "The priests preach against " + preached;
            // the church's standing with every rival, as on the rival's own card
            info.list_title = g_Game->rivals().GetRivals().empty() ? "" : "The church and your rivals";
            for (const auto& rival : g_Game->rivals().GetRivals()) {
                const int standing = church::standing(*rival);
                sColor color = TEXT_100;
                switch (factions::tier_of(standing)) {
                    case factions::ETier::ALLY:
                    case factions::ETier::FAVOURABLE: color = GAIN; break;
                    case factions::ETier::HOSTILE: color = WARNING; break;
                    case factions::ETier::ENEMY: color = LOSS; break;
                    default: break;
                }
                info.list.push_back(sTownFact{rival->m_Name, church::text(*rival), color});
            }
            const long on_hand = g_Game->gold().ival();
            info.actions.push_back(action(ACT_DONATE_50, "Give 50", "Enter", SDLK_1, can_donate && on_hand >= 50));
            info.actions.push_back(action(ACT_DONATE_200, "Give 200", "2", SDLK_2, can_donate && on_hand >= 200));
            info.actions.push_back(action(ACT_DONATE_500, "Give 500", "3", SDLK_3, can_donate && on_hand >= 500));
        } else if (lot.name == "slave_market") {
            // stage 2c: papers for the slaves you branded yourself
            const auto illegal = law::illegal_slaves();
            if (illegal.empty()) {
                add_fact("Without papers", "None of your slaves");
            } else {
                long cost = 0;
                for (sGirl* girl : illegal) cost += law::papers_cost(*girl);
                info.status = std::to_string(illegal.size()) + (illegal.size() == 1 ? " slave" : " slaves") +
                              " without papers";
                add_fact("Without papers", std::to_string(illegal.size()) + (illegal.size() == 1 ? " slave" : " slaves"),
                         WARNING);
                add_fact("Papers for all", with_thousands(cost) + " gold");
            }
            info.actions.push_back(action(ACT_OPEN, place.action, "Enter", SDLK_1));
            info.actions.push_back(action(ACT_PAPERS, "Buy papers\u2026", "2", SDLK_2, !illegal.empty()));
        } else if (lot.name == "prison") {
            const int prisoners = (int)g_Game->GetPrison().num();
            info.status = prisoners == 0 ? "No prisoners" : std::to_string(prisoners) + (prisoners == 1 ? " prisoner"
                                                                                                         : " prisoners");
            // who can be had
            int offers = 0, sales = 0, own = 0, theirs = 0;
            g_Game->GetPrison().apply([&](sGirl& girl) {
                if (prison::rival_of(girl)) ++theirs;
                if (prison::can_be_offered(girl)) ++offers;
                else if (prison::for_sale(girl)) ++sales;
                else if (g_Game->prison().record(girl).players()) ++own;
            });
            for (const auto& men : g_Game->prison().gang_men()) if (men.players()) own += men.Men;
            add_fact("Free women to ask", offers > 0 ? std::to_string(offers) : "None");
            add_fact("Slaves for sale", sales > 0 ? std::to_string(sales) : "None");
            if (g_Game->prison().auction().Girl) add_fact("Auction", "This week", WARNING);
            if (theirs > 0) add_fact("Rivals' girls", std::to_string(theirs));
            if (own > 0) add_fact("Your own people", std::to_string(own), WARNING);
            // stage 3b: the captain of the guard, his bribe and the raids
            const int bribe = g_Game->factions().guard_bribe();
            add_faction_fact(factions::EFaction::GUARD);
            add_fact("Captain's bribe", bribe > 0 ? with_thousands(bribe) + " gold a week" : "None");
            const int chance = law::raid_chance_now();
            add_fact("Suspicion", std::to_string(g_Game->player().suspicion()));
            add_fact("Raids", chance > 0 ? std::to_string(chance) + "% a week" : "None now", chance > 0 ? LOSS : TEXT_100);
            info.actions.push_back(action(ACT_OPEN, place.action, "Enter", SDLK_1));
            info.actions.push_back(action(ACT_GUARD_BRIBE, "Set his bribe\u2026", "2", SDLK_2));
            info.actions.push_back(action(ACT_STOP_GUARD_BRIBE, "Stop his bribe", "3", SDLK_3, bribe > 0));
        } else if (lot.name == "city_gate") {
            const bool can_walk = g_Game->CanWalkAround();
            info.status = can_walk ? "You can walk this week" : "Already walked this week";
            if (can_walk) info.badges.push_back(ETownBadge::WALK);
            info.actions.push_back(action(ACT_WALK, place.action, "Enter", SDLK_1, can_walk));
            // the recruiter: one of the player's girls, from any building
            const auto recruiter = recruiting::recruiter();
            add_fact("Recruiter", recruiter ? recruiter->FullName() : "None");
            if (recruiter) {
                if (recruiter->m_Building) add_fact("Lives in", recruiter->m_Building->name());
                add_fact("Brings you a girl", recruiter_chance(*recruiter));
            }
            info.actions.push_back(action(ACT_SEND_RECRUITER, recruiter ? "Send another\u2026" : "Send a recruiter\u2026", "2", SDLK_2,
                                          !recruiting::candidates().empty()));
            if (recruiter) info.actions.push_back(action(ACT_CALL_RECRUITER, "Call her back", "3", SDLK_3));
        } else {
            info.actions.push_back(action(ACT_OPEN, place.action, "Enter", SDLK_1));
            if (lot.name == "shop") {
                // beasts for the arena, a few a week
                const int left = g_Game->shop().beasts();
                const long on_hand = g_Game->gold().ival();
                add_fact("Beasts for sale", left > 0 ? std::to_string(left) + " this week" : "None left this week",
                         left > 0 ? TEXT_100 : WARNING);
                add_fact("Yours", std::to_string(g_Game->storage().beasts()));
                auto offer = [&](int act, int amount, const char* key, SDL_Keycode code) {
                    const int cost = amount * cShop::BEAST_PRICE;
                    info.actions.push_back(action(act, "Buy " + std::to_string(amount) + " for " + std::to_string(cost), key,
                                                  code, on_hand >= cost));
                };
                if (left > 0) offer(ACT_BUY_BEAST, 1, "2", SDLK_2);
                if (left > 1) offer(ACT_BUY_BEASTS, left, "3", SDLK_3);
            }
        }
        return info;
    }
    return info;
}

void cScreenTown::on_lot_action(const sTownLot& lot, int act)
{
    const int slot = slot_of(lot.name);
    cBuilding* building = g_Game->buildings().building_on(lot.name);
    cRival* rival = g_Game->rivals().rival_on(lot.name);
    switch (act) {
        case ACT_MANAGE:
            if (!building) return;
            set_active_building(building);
            m_Map->CloseCard();
            // as the Buildings page of the HUD: over the office, where its "Your Office" (Escape) goes back to
            window_manager().PopToWindow("Player's Office");
            push_window("Building Management");
            return;
        case ACT_GIRLS:
            if (!building) return;
            set_active_building(building);
            m_Map->CloseCard();
            // over the town, so that Back comes back here
            push_window("Girl Management");
            return;
        case ACT_RIVAL_GIRLS:
            // stage 5b: over the town, so that Back comes back here
            if (!rival) return;
            cScreenRivalGirls::show(rival->m_Lot);
            push_window("Rival Girls");
            return;
        case ACT_SETUP:
            if (!building) return;
            set_active_building(building);
            m_Map->CloseCard();
            push_window("Building Setup");
            return;
        case ACT_MAKE_ACTIVE:
            if (!building) return;
            set_active_building(building);
            m_Map->Refresh();
            return;
        case ACT_BUY:
            if (slot >= 0) buy_building(slot, lot.name);
            return;
        case ACT_EXTORT_HERE: {
            districts::EDistrict district;
            if (!districts::of_label(lot.name, district)) return;
            g_Game->gang_manager().extortion_target(district);
            push_notice(std::string("Your gangs on Acquire territory now extort ") + districts::in(district) + ".",
                        COLOR_POSITIVE);
            m_Map->Refresh();
            return;
        }
        case ACT_WAR: {
            if (!rival || !g_Game->rivals().why_not_war(*rival).empty()) {
                m_Map->Refresh();
                return;
            }
            const bool breach = rival->at_peace_by_word();
            g_Game->rivals().declare_war(*rival);
            if (breach) {
                push_notice("You broke your word to " + rival->m_Name + ". You are at war, and no rival will deal with "
                            "you for half a year.", COLOR_WARNING);
            } else {
                push_notice("You are at war with " + rival->m_Name + ". Your sabotage hits only " + rival->m_Name +
                            " and your extortion takes " + possessive(rival->m_Name) + " businesses first. " +
                            possessive(rival->m_Name) + " gangs will come for you: keep a gang on guard. Only a "
                            "truce ends the war.", COLOR_WARNING);
            }
            m_Map->Refresh();
            return;
        }
        case ACT_RANSOM: {
            if (!rival || !g_Game->rivals().why_not_ransom(*rival).empty()) {
                m_Map->Refresh();
                return;
            }
            const int ransom = g_Game->rivals().ransom(*rival);
            g_Game->rivals().pay_ransom(*rival);
            push_notice("You paid " + rival->m_Name + " " + with_thousands(ransom) + " gold. A truce for " +
                        std::to_string(diplomacy::TRUCE_WEEKS) + " weeks: neither of you attacks the other.",
                        COLOR_POSITIVE);
            m_Map->Refresh();
            return;
        }
        case ACT_ACCEPT_TRUCE: {
            if (!rival || !g_Game->rivals().why_not_accept_truce(*rival).empty()) {
                m_Map->Refresh();
                return;
            }
            const int ceded = g_Game->rivals().accept_truce(*rival);
            push_notice(rival->m_Name + " hands you " + std::to_string(ceded) +
                        (ceded == 1 ? " business" : " businesses") + ". A truce for " +
                        std::to_string(diplomacy::TRUCE_WEEKS) + " weeks: neither of you attacks the other.",
                        COLOR_POSITIVE);
            m_Map->Refresh();
            return;
        }
        case ACT_HOUSE_BET:
            if (!rival) return;
            if (const std::string why_not = houses::why_not(*rival); !why_not.empty()) push_notice(why_not, COLOR_NEUTRAL);
            else choose_bet_fighter(rival->m_Lot);
            return;
        case ACT_GIFT:
            if (!rival || !g_Game->rivals().why_not_gift(*rival).empty()) {
                m_Map->Refresh();
                return;
            }
            g_Game->rivals().send_gift(*rival);
            push_notice(rival->m_Name + " takes your " + std::to_string(diplomacy::GIFT_GOLD) + " gold and thinks "
                        "better of you: " + rival->m_Attitude.text() + ".", COLOR_POSITIVE);
            m_Map->Refresh();
            return;
        case ACT_ALLIANCE: {
            if (!rival || !g_Game->rivals().why_not_alliance(*rival).empty()) {
                m_Map->Refresh();
                return;
            }
            const int chest = g_Game->rivals().war_chest(*rival);
            g_Game->rivals().make_alliance(*rival);
            push_notice(rival->m_Name + " takes your " + with_thousands(chest) + " gold and joins you against " +
                        rival->m_AllyAgainst + ": each week it sends half its gangs.", COLOR_POSITIVE);
            m_Map->Refresh();
            return;
        }
        case ACT_TRIBUTARY:
            if (!rival || !g_Game->rivals().why_not_tributary(*rival).empty()) {
                m_Map->Refresh();
                return;
            }
            g_Game->rivals().take_as_tributary(*rival);
            push_notice(rival->m_Name + " is your tributary: it pays you a tenth of its income each week, leaves you "
                        "alone, and keeps " + rival->m_BrothelName + " for sale: the price follows its girls.",
                        COLOR_POSITIVE);
            m_Map->Refresh();
            return;
        case ACT_BUYOUT: {
            if (!rival || !takeover::why_not_buy(*rival).empty()) {
                m_Map->Refresh();
                return;
            }
            cBuilding& bought = takeover::buy(*rival);
            push_notice("You bought " + bought.name() + ". Click it on the map to manage it.", COLOR_POSITIVE);
            refresh();
            return;
        }
        case ACT_WALK:
            m_Map->CloseCard();
            do_walk();
            g_Game->DoWalkAround();
            refresh();
            return;
        case ACT_DEPOSIT:
            input_integer([this](int amount) { deposit(amount); }, std::max(0, (int)g_Game->gold().ival()),
                          "How much gold do you take to the bank?");
            return;
        case ACT_WITHDRAW:
            input_integer([this](int amount) { withdraw(amount); }, (int)g_Game->GetBankMoney(),
                          "How much gold do you take out of the bank?");
            return;
        case ACT_BORROW:
            input_integer([this](int amount) { borrow(amount); }, (int)g_Game->moneylender().limit(),
                          "How much gold do you borrow? The moneylender lends you up to " + with_thousands(g_Game->moneylender().limit()) + " gold.");
            return;
        case ACT_REPAY: {
            const auto& lender = g_Game->moneylender();
            const long owed = lender.Debt;
            input_integer([this](int amount) { repay(amount); },
                          (int)std::max(0L, std::min<long>(owed, g_Game->gold().ival())),
                          "How much gold do you pay back? You owe " + with_thousands(owed) + " gold.");
            return;
        }
        case ACT_GIVE_SLAVES:
            give_slaves();
            return;
        case ACT_SEND_RECRUITER:
            send_recruiter();
            return;
        case ACT_CALL_RECRUITER:
            if (const auto girl = recruiting::recruiter()) {
                recruiting::call_back();
                push_notice(girl->FullName() + " comes back from the gate. She has no job now.", COLOR_NEUTRAL);
            }
            m_Map->Refresh();
            return;
        case ACT_GIVE_BUILDING:
            give_building();
            return;
        case ACT_BRIBE:
            input_integer([this](int amount) {
                if (amount >= 0) g_Game->SetBribeRate(amount);
                m_Map->Refresh();
            }, g_Game->GetBribeRate(), "How much gold do you pay the town's officials every week?");
            return;
        case ACT_STOP_BRIBES:
            g_Game->SetBribeRate(0);
            m_Map->Refresh();
            return;
        case ACT_GUARD_BRIBE:
            input_integer([this](int amount) {
                if (amount >= 0) g_Game->factions().guard_bribe(amount);
                m_Map->Refresh();
            }, g_Game->factions().guard_bribe(), "How much gold do you pay the town guard every week?");
            return;
        case ACT_STOP_GUARD_BRIBE:
            g_Game->factions().guard_bribe(0);
            m_Map->Refresh();
            return;
        case ACT_DONATE_50:
        case ACT_DONATE_200:
        case ACT_DONATE_500: {
            const int amount = act == ACT_DONATE_50 ? 50 : (act == ACT_DONATE_200 ? 200 : 500);
            const int gained = g_Game->DonateToTemple(amount);
            if (gained > 0) {
                push_notice("The priests thank you for " + std::to_string(amount) + " gold. Your disposition rises by " +
                            std::to_string(gained) + ".", COLOR_POSITIVE);
            } else {
                push_notice("You cannot donate now.", COLOR_WARNING);
            }
            m_Map->Refresh();
            return;
        }
        case ACT_PAPERS:
            buy_papers();
            return;
        case ACT_BUY_BEAST:
        case ACT_BUY_BEASTS:
            g_Game->shop().buy_beasts(act == ACT_BUY_BEAST ? 1 : g_Game->shop().beasts());
            m_Map->Refresh();
            return;
        case ACT_OPEN:
            m_Map->CloseCard();
            if (lot.name == "shop") {
                cScreenItemManagement::show_shop_next();
                push_window("Item Management");
            } else if (lot.name == "slave_market") {
                push_window("Slave Market");
            } else if (lot.name == "prison") {
                push_window("Prison");
            }
            return;
        default:
            return;
    }
}

void cScreenTown::buy_papers()
{
    auto illegal = law::illegal_slaves();
    if (illegal.empty()) return;
    std::vector<std::string> options;
    long all = 0;
    for (sGirl* girl : illegal) all += law::papers_cost(*girl);
    options.push_back("Papers for all " + std::to_string(illegal.size()) + " for " + with_thousands(all) + " gold");
    for (sGirl* girl : illegal) {
        options.push_back(girl->FullName() + " for " + with_thousands(law::papers_cost(*girl)) + " gold");
    }
    options.emplace_back("Not now");
    std::vector<std::uint64_t> ids;
    for (sGirl* girl : illegal) ids.push_back(girl->GetID());
    input_choice("Papers make a slave legal: the guard can no longer take her away, and she sells for her full price.",
                 std::move(options), [this, ids](int selected) {
        if (selected < 0 || selected > (int)ids.size()) return;
        std::vector<std::uint64_t> chosen;
        if (selected == 0) chosen = ids;
        else chosen.push_back(ids[selected - 1]);
        int bought = 0;
        long paid = 0;
        for (auto id : chosen) {
            auto girl = g_Game->FindGirlByID(id);
            if (!girl) {
                for (auto& prisoner : g_Game->dungeon().girls()) {
                    if (prisoner.m_Girl && prisoner.m_Girl->GetID() == id) girl = prisoner.m_Girl;
                }
            }
            if (!girl) continue;
            const int cost = law::papers_cost(*girl);
            if (law::buy_papers(*girl)) { ++bought; paid += cost; }
        }
        if (bought > 0) {
            push_notice("You buy papers for " + std::to_string(bought) + (bought == 1 ? " slave" : " slaves") +
                        " for " + with_thousands(paid) + " gold.", COLOR_POSITIVE);
        } else {
            push_notice("You cannot pay for the papers.", COLOR_WARNING);
        }
        m_Map->Refresh();
    });
}

void cScreenTown::borrow(long amount)
{
    auto& lender = g_Game->moneylender();
    if (amount > 0) {
        const long limit = lender.limit();
        if (lender.borrow(amount)) {
            push_notice("The moneylender counts out " + with_thousands(amount) + " gold. He wants " +
                        with_thousands(lender.interest()) + " interest a week; pay the rest back when you like. Never "
                        "owe him more than " + with_thousands(moneylender::DEBT_LIMIT) + ": then come reminders, his "
                        "collector and, in the end, an assassin.", COLOR_POSITIVE);
        } else if (lender.owes()) {
            push_notice("He lends you nothing more until you have paid what you owe.", COLOR_WARNING);
        } else {
            push_notice("He lends you at most " + with_thousands(limit) + " gold: four times what you earn in a week, and never "
                        "more than " + with_thousands(moneylender::DEBT_LIMIT) + ".",
                        COLOR_WARNING);
        }
    }
    m_Map->Refresh();
}

void cScreenTown::repay(long amount)
{
    auto& lender = g_Game->moneylender();
    if (amount > 0) {
        const long paid = lender.repay(amount);
        if (paid <= 0) {
            push_notice("You have no gold to pay him with.", COLOR_WARNING);
        } else if (!lender.owes()) {
            push_notice("You pay the moneylender " + with_thousands(paid) + " gold. You owe him nothing now.",
                        COLOR_POSITIVE);
        } else {
            push_notice("You pay the moneylender " + with_thousands(paid) + " gold. You still owe him " +
                        with_thousands(lender.Debt) + ".", COLOR_NEUTRAL);
        }
    }
    m_Map->Refresh();
}

void cScreenTown::give_slaves()
{
    auto slaves = moneylender_slaves();
    const auto& lender = g_Game->moneylender();
    if (slaves.empty() || !lender.owes()) return;
    // the dearest ones first; a long list would not fit the window
    if (slaves.size() > 10) slaves.resize(10);
    std::vector<std::string> options;
    std::vector<std::uint64_t> ids;
    for (sGirl* girl : slaves) {
        options.push_back(girl->FullName() + " for " + with_thousands(lender.slave_value(*girl)) + " gold");
        ids.push_back(girl->GetID());
    }
    options.emplace_back("Not now");
    input_choice("You owe " + with_thousands(lender.Debt) + " gold. The moneylender takes a slave "
                 "for seven tenths of her price.", std::move(options), [this, ids](int selected) {
        if (selected < 0 || selected >= (int)ids.size()) return;
        auto girl = g_Game->FindGirlByID(ids[selected]);
        auto& lender = g_Game->moneylender();
        if (!girl) return;
        const long value = lender.slave_value(*girl);
        const std::string name = girl->FullName();
        if (lender.settle_with_slave(*girl)) {
            std::string text = "The moneylender's men take " + name + " away. Her " + with_thousands(value) +
                               " gold go against your debt";
            if (lender.owes()) text += "; you still owe " + with_thousands(lender.Debt) + " gold.";
            else text += ", and you owe him nothing now.";
            push_notice(text, COLOR_NEUTRAL);
        }
        m_Map->Refresh();
    });
}

void cScreenTown::send_recruiter()
{
    auto girls = recruiting::candidates();
    if (girls.empty()) return;
    // the best ones first; a long list would not fit the window
    if (girls.size() > 10) girls.resize(10);
    std::vector<std::string> options;
    std::vector<std::uint64_t> ids;
    for (const auto& girl : girls) {
        options.push_back(girl->FullName() + ": " + recruiter_chance(*girl) + ", now " +
                          get_job_name(stamina::planned(*girl, false)));
        ids.push_back(girl->GetID());
    }
    options.emplace_back("Not now");
    input_choice("Who shall stand at the city gate, day and night? How often would she bring a girl?", std::move(options),
                 [this, ids](int selected) {
        if (selected < 0 || selected >= (int)ids.size()) return;
        auto girl = g_Game->FindGirlByID(ids[selected]);
        if (!girl) return;
        const std::string error = recruiting::send(*girl);
        push_notice(error.empty() ? girl->FullName() + " goes to the city gate." : error,
                    error.empty() ? COLOR_POSITIVE : COLOR_WARNING);
        m_Map->Refresh();
    });
}

void cScreenTown::give_building()
{
    auto taken = moneylender_buildings();
    const auto& lender = g_Game->moneylender();
    if (taken.empty() || !lender.owes()) return;
    std::vector<std::string> options;
    std::vector<int> ids;
    for (cBuilding* building : taken) {
        options.push_back(building->name() + " for " + with_thousands(lender.building_value(*building)) + " gold");
        ids.push_back((int)g_Game->buildings().find(building));
    }
    options.emplace_back("Not now");
    input_choice("You owe " + with_thousands(lender.Debt) + " gold. The moneylender takes an empty "
                 "building for half its price. It is gone for good.", std::move(options), [this, ids](int selected) {
        if (selected < 0 || selected >= (int)ids.size()) return;
        if (ids[selected] >= g_Game->buildings().num_buildings()) return;
        cBuilding* building = &g_Game->buildings().get_building(ids[selected]);
        auto& lender = g_Game->moneylender();
        const long value = lender.building_value(*building);
        const std::string name = building->name();
        const bool was_active = window_manager().GetActiveBuilding() == building;
        if (lender.settle_with_building(*building)) {
            if (was_active) set_active_building(&g_Game->buildings().get_building(0));
            std::string text = "The moneylender takes " + name + ". Its " + with_thousands(value) +
                               " gold go against your debt";
            if (lender.owes()) text += "; you still owe " + with_thousands(lender.Debt) + " gold.";
            else text += ", and you owe him nothing now.";
            push_notice(text, COLOR_NEUTRAL);
        }
        m_Map->Refresh();
    });
}

void cScreenTown::deposit(long amount)
{
    if (amount <= 0) {
        m_Map->Refresh();
        return;
    }
    if (g_Game->gold().misc_debit(amount)) g_Game->DepositInBank(amount);
    else push_notice("You don't have that much gold", COLOR_WARNING);
    m_Map->Refresh();
}

void cScreenTown::withdraw(long amount)
{
    if (amount <= 0) {
        m_Map->Refresh();
        return;
    }
    if (amount <= g_Game->GetBankMoney()) {
        g_Game->WithdrawFromBank(amount);
        g_Game->gold().misc_credit(amount);
    } else {
        push_notice("Your account doesn't have that much gold", COLOR_WARNING);
    }
    m_Map->Refresh();
}

void cScreenTown::open_place(const std::string& name)
{
    int lot = m_Map->layout().index_of(name);
    if (lot < 0) return;
    m_Map->Refresh();
    m_Map->CenterOnLot(lot);
    m_Map->Select(lot);
}

void open_town_place(const std::string& name)
{
    window_manager().PopToWindow("Player's Office");
    window_manager().push("Town");
    if (auto* town = dynamic_cast<cScreenTown*>(window_manager().GetWindow())) town->open_place(name);
}

void cScreenTown::buy_building(int slot, const std::string& lot)
{
    static_brothel_data* data = brothel_data + slot;
    // the card showed the price, the rooms and the requirements; its button only works if they are met
    if (!g_Game->gold().afford(data->price) || g_Game->gang_manager().GetNumBusinessExtorted() < data->business ||
        data->data.type == BuildingType::BROTHEL) {
        m_Map->Refresh();
        return;
    }
    // the objective to buy a new building (it used to be a brothel, which the town no longer sells)
    if (g_Game->get_objective() && g_Game->get_objective()->m_Objective == OBJECTIVE_GETNEXTBROTHEL)
        g_Game->objective_manager().PassObjective();
    cBuilding& building = init_building(data);
    building.set_lot(lot);
    push_notice("You bought the " + std::string(type_text(data->data.type).name) + "\nIt has " +
                std::to_string(data->data.rooms) + " rooms. Click it on the map to manage it.", COLOR_POSITIVE);
    refresh();
}

void cScreenTown::process()
{
    // TODO figure out a way to display the event graphics!
    HideWidget(m_MainImageId, true);

    // arrows and WASD move the map while they are held
    const std::uint32_t now = SDL_GetTicks();
    const float seconds = m_LastFrame ? (float)(now - m_LastFrame) / 1000.f : 0.f;
    m_LastFrame = now;
    if (!m_Map) return;
    const bool* keys = SDL_GetKeyboardState(nullptr);
    if (!keys) return;
    float dx = (float)((keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) - (keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]));
    float dy = (float)((keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) - (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]));
    m_Map->PanHeld(dx, dy, seconds, keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]);
}

void cScreenTown::Draw(const CGraphics& gfx)
{
    if (!m_Map) return;
    m_Map->Draw(SDL_GetTicks());
    // the map may have moved the building under its card
    if (m_View.open && card_covers(m_View.left) && !card_covers(!m_View.left)) {
        m_View.left = !m_View.left;
        page().Refresh();
    }
    // the frame of the picture that a script shows
    const bool girl = !GetImage(m_MainImageId)->IsHidden();
    if (girl != m_View.girl) {
        m_View.girl = girl;
        page().Refresh();
    }
    for (auto& widget : m_Widgets) widget->Draw(gfx);
}

void cScreenTown::MouseClick(int x, int y, bool down)
{
    // what is pressed on the page is released there, and the same for the map
    if (down) m_ClickOnPage = !m_Map || page().Covers(x, y);
    if (m_ClickOnPage) cRmlScreen::MouseClick(x, y, down);
    else if (down) m_Map->MouseDown(x, y, SDL_GetTicks());
    else m_Map->MouseUp(x, y, SDL_GetTicks());
}

void cScreenTown::MouseWheel(int x, int y, bool down)
{
    if (!m_Map || page().Covers(x, y)) cRmlScreen::MouseWheel(x, y, down);
    else m_Map->Wheel(x, y, down, SDL_GetTicks());
}

void cScreenTown::UpdateWindow(int x, int y)
{
    if (!m_Map) return;
    if (!m_Map->IsPressed()) {
        cRmlScreen::UpdateWindow(x, y);
        if (page().Covers(x, y)) {
            m_Map->ClearHover();
            return;
        }
    }
    m_Map->MouseMove(x, y);
}

void cScreenTown::OnKeyPress(sKeyPress keysym)
{
    // the map first: Escape closes the card before it leaves the screen
    if (m_Map && m_Map->Key(keysym, SDL_GetTicks())) {
        MarkKeyHandled();
        return;
    }
    cRmlScreen::OnKeyPress(keysym);
}

bool cScreenTown::OnTabKey(bool backwards)
{
    return m_Map && m_Map->SelectNextOwned(backwards);
}

bool cScreenTown::GetCustomTooltip(int x, int y, const void*& key, sTooltipContent& content) const
{
    if (!m_Map || page().Covers(x, y)) return cRmlScreen::GetCustomTooltip(x, y, key, content);
    return m_Map->TooltipAt(x, y, key, content);
}

std::string cScreenTown::walk_no_luck()
{
    if (m_first_walk)
    {
        m_first_walk = false;
        return    R"(Your father once called this "talent spotting" - wandering though town, looking for new girls. "Willing, desperate or vulnerable" is how he put it. Not that any of those qualities are in evidence today, reminding you of another of your father's sayings - the one about patience. It's probably the only time he ever used the word "virtue".)";
    }
    switch (g_Dice % 8)
    {
    case 1: return  "Married. Married. Bodyguard. Already works for you. Married. Hideous. Not a woman. Married. Escorted. Married... Might as well go home, there's nothing happening out here.";
    case 2: return    "It's not a bad life, if you can get paid for hanging around on street corners and eyeing up the pretty girls. Not a single decent prospect in the bunch of them, mind. Every silver lining has a cloud...";
    case 3: return    "You've walked and walked and walked, and the prettiest thing you've seen all day turned out not to be female. It's time to go home...";
    case 4: return    "When the weather is bad, the hunting is good. Get them cold and wet enough and girls too proud to spread their legs suddenly can't get their knickers off fast enough, if the job only comes with room and board. The down side is that you spend far too much time walking in the rain when everyone sane is warm inside. Time to head home for a mug of cocoa and a nice hot trollop.";
    case 5: return    "There's a bit of skirt over there with a lovely figure, and had a face that was pretty, ninety years ago. Over yonder, a sweet young thing frolicking through the marketplace. She's being ever so daring, spending her daddy's gold, and hasn't yet realised that there's a dozen of her daddy's goons keeping a discreet eye on her.  It's like that everywhere today. Maybe tomorrow will be better.";
    default:return    "The city is quiet. The same old streets; the same old faces.";
    }
    // I don't think this should happen, hence the overly dramatic prose
    return "The sky is filled with thunder, and portals are opening all over Crossgate. You've seen five rains of frogs so far and three madmen speaking in tongues. In the marketplace a mechanical contraption materialised which walked like a man and declaimed alien poetry for half an hour before bursting into flames and collapsing. And the only thing all day that looked female and and attractive turned out to be some otherwordly species of carnivorous plant, and had to be destroyed by the town guard. The only good thing about this day is that it's over. It's time to go home.";
}

void cScreenTown::do_walk()
{
    if (!g_Game->CanWalkAround())
    {
        push_notice("Already walked this week\nYou can walk around town once a week.", COLOR_WARNING);
        return;
    }
    // most of the time, you're not going to find anyone unless you're cheating, of course.
    bool found = g_Dice.percent(g_Game->settings().get_percent(settings::WORLD_ENCOUNTER_CHANCE));
    // special condition: first weeks, so you can actually start the game
    if(g_Game->get_weeks_played() < 2) {
        found = true;
    }
    if (!found && !g_Game->allow_cheats())
    {
        push_message(walk_no_luck(), COLOR_NEUTRAL);
        return;
    }

    m_MeetingGirl = nullptr;
    if(g_Dice.percent( g_Game->settings().get_percent(settings::WORLD_ENCOUNTER_UNIQUE) )) {
        m_MeetingGirl = g_Game->GetRandomUniqueGirl(false, false, false, false, false);
    }

    // if we don't want or can't find a unique girl, get a random one
    if(!m_MeetingGirl) {
        m_MeetingGirl = g_Game->CreateRandomGirl(SpawnReason::MEETING);
    }

    if (m_MeetingGirl == nullptr)
    {
        push_message(walk_no_luck(), COLOR_WARNING);
        return;
    }

    // The picture of the girl is not shown here: She has not been met yet, the scripts start with the guard at the
    // brothel entrance and only later get to her. (Showing the picture now gave away the girl before the story
    // had even started.) The scripts show her with wm.UpdateImage when she appears.
    HideWidget(m_MainImageId, true);

    meeting::run(m_MeetingGirl, "girl:meet:town");
}

sGirl* cScreenTown::get_image_girl() {
    return m_MeetingGirl.get();
}
