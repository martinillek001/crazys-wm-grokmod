/*
 * Copyright 2019-2026, The Pink Petal Development Team.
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

#include "cScreenBuildingSetup.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include "Admirers.h"
#include "ArenaBets.h"
#include "ArenaBusiness.h"
#include "ArenaPatients.h"
#include "Audience.h"
#include "Establishment.h"
#include "Feasts.h"
#include "Household.h"
#include "IGame.h"
#include "Kitchen.h"
#include "Outfits.h"
#include "Residence.h"
#include "Scholarship.h"
#include "ShowFight.h"
#include "Trophies.h"
#include "cGirls.h"
#include "cGold.h"
#include "cTariff.h"
#include "sStorage.h"
#include "buildings/AutoRest.h"
#include "buildings/cBuilding.h"
#include "buildings/cBuildingManager.h"
#include "interface/cWindowManager.h"

using namespace screen_parts;

namespace {
    std::string capital(std::string text) {
        if(!text.empty()) text[0] = char(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }
    std::string price(long gold) { return gold_text(int(gold)); }
    constexpr int ADVERT_STEP = 50;
}

const std::vector<cScreenBuildingSetup::sOffer>& cScreenBuildingSetup::offers()
{
    static const std::vector<sOffer> all = {
            {SKILL_NORMALSEX, "Normal sex", true}, {SKILL_ORALSEX, "Oral sex", false}, {SKILL_TITTYSEX, "Titty sex", false},
            {SKILL_HANDJOB, "Handjob", false}, {SKILL_FOOTJOB, "Footjob", false}, {SKILL_ANAL, "Anal", false},
            {SKILL_LESBIAN, "Lesbian", false}, {SKILL_GROUP, "Group sex", true}, {SKILL_BDSM, "BDSM", true},
            {SKILL_BEASTIALITY, "Bestiality", false}, {SKILL_STRIP, "Strip", false}};
    return all;
}

cScreenBuildingSetup::cScreenBuildingSetup() : cRmlScreen("Building Setup", "building_setup.rml") {}

void cScreenBuildingSetup::bind(Rml::DataModelConstructor& model)
{
    register_building_rows(model);
    if(auto line = model.RegisterStruct<sLine>()) {
        line.RegisterMember("id", &sLine::id);
        line.RegisterMember("label", &sLine::label);
        line.RegisterMember("text", &sLine::text);
        line.RegisterMember("button", &sLine::button);
        line.RegisterMember("icon", &sLine::icon);
        line.RegisterMember("on", &sLine::on);
        line.RegisterMember("disabled", &sLine::disabled);
    }
    model.RegisterArray<std::vector<sLine>>();
    if(auto card = model.RegisterStruct<sCard>()) {
        card.RegisterMember("id", &sCard::id);
        card.RegisterMember("title", &sCard::title);
        card.RegisterMember("icon", &sCard::icon);
        card.RegisterMember("text", &sCard::text);
        card.RegisterMember("things", &sCard::things);
        card.RegisterMember("choices", &sCard::choices);
        card.RegisterMember("switches", &sCard::switches);
    }
    model.RegisterArray<std::vector<sCard>>();
    if(auto offer = model.RegisterStruct<sOfferRow>()) {
        offer.RegisterMember("id", &sOfferRow::id);
        offer.RegisterMember("label", &sOfferRow::label);
        offer.RegisterMember("on", &sOfferRow::on);
        offer.RegisterMember("pregnancy", &sOfferRow::pregnancy);
    }
    model.RegisterArray<std::vector<sOfferRow>>();

    auto& v = m_View;
    for(auto [name, value] : {std::pair{"about", &v.about}, {"name", &v.name}, {"kind", &v.kind}, {"posters", &v.posters}, {"advert_text", &v.advert_text},
                              {"advert_result", &v.advert_result}, {"refused", &v.refused}}) {
        model.Bind(name, value);
    }
    for(auto [name, value] : {std::pair{"advertises", &v.advertises}, {"can_advertise", &v.can_advertise}, {"rests", &v.rests}}) model.Bind(name, value);
    for(auto [name, value] : {std::pair{"advert", &v.advert}, {"rest_from", &v.rest_from}, {"rest_to", &v.rest_to}, {"offered", &v.offered}}) model.Bind(name, value);
    model.Bind("rows", &v.rows);
    model.Bind("left", &v.left);
    model.Bind("right", &v.right);
    model.Bind("offers", &v.offers);
}

void cScreenBuildingSetup::setup()
{
    using action = const cRmlPage::sAction&;
    page().OnBind([this](Rml::DataModelConstructor& model) { bind(model); });
    page().OnAction("choose", [this](action a) { choose(a.number()); });
    page().OnAction("manage", [this](action a) { choose(a.number()); push_window("Girl Management"); });
    page().OnAction("run", [this](action a) { run(a.text()); });
    page().OnAction("offer", [this](action a) { offer(a.number()); });
    page().OnAction("offer_all", [this](action) { offer_all(); });
    page().OnAction("advertise", [this](action a) { advertise(a.number()); });
    page().OnAction("rest_from", [this](action a) { rest(true, a.number()); });
    page().OnAction("rest_to", [this](action a) { rest(false, a.number()); });
    page().OnAction("rests", [this](action) {
        auto& building = active_building();
        building.set_auto_rest_girls(!building.auto_rest_girls());
        building.apply_auto_rest();         // at once, so that the list of the girls fits the switch
        refresh();
    });
    page().OnAction("back", [this](action) { go_back(); });

    on_key(SDLK_ESCAPE, [this]() { go_back(); });
    for(auto key : {SDLK_UP, SDLK_A}) on_key(key, [this]() { step(-1); });
    for(auto key : {SDLK_DOWN, SDLK_D}) on_key(key, [this]() { step(1); });
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the screen shows
// ---------------------------------------------------------------------------------------------------------------------

void cScreenBuildingSetup::init(bool back)
{
    page().Blur();
    refresh();
    if(!back) page().ScrollTo("#row-" + std::to_string(g_Game->buildings().find(&active_building())));
}

void cScreenBuildingSetup::refresh()
{
    auto& v = m_View;
    const cBuilding& building = active_building();
    v.rows = building_rows(building);
    v.about = buildings_text();
    v.name = building.name();
    v.kind = get_building_type_name(building.type());

    v.left.clear();
    v.right.clear();
    rooms_card();
    switch(building.type()) {
        case BuildingType::BROTHEL: brothel_cards(); break;
        case BuildingType::ARENA:   arena_cards(); break;
        case BuildingType::CASINO:  casino_cards(); break;
        case BuildingType::CLINIC:  clinic_cards(); break;
        case BuildingType::SCHOOL:  school_cards(); break;
        case BuildingType::FARM:    farm_cards(); break;
        case BuildingType::HOUSE:   house_cards(); break;
        default: break;
    }
    supplies_card();
    potions_card();

    // nobody advertises a house
    v.advertises = building.type() != BuildingType::HOUSE;
    v.can_advertise = establishment::can_advertise(building);
    v.posters = building.type() == BuildingType::ARENA ? "Posters" : "Advertising";
    v.advert = v.can_advertise ? building.m_AdvertisingBudget : 0;
    v.advert_text = price(g_Game->tariff().advertising_costs(v.advert)) + " gold a week";
    if((building.type() == BuildingType::BROTHEL || building.type() == BuildingType::ARENA) && v.advert > 0) {
        v.advert_text += ", +" + std::to_string(establishment::advertising_shift(double(v.advert))) + "% rich guests";
    }
    v.advert_result = establishment::advertising_result(building);

    v.rests = building.auto_rest_girls();
    v.rest_from = building.auto_rest_start();
    v.rest_to = building.auto_rest_end();

    v.offers.clear();
    v.offered = 0;
    for(const auto& what : offers()) {
        const bool on = building.is_sex_type_allowed(what.Skill);
        v.offers.push_back({int(v.offers.size()), what.Name, on, what.Pregnancy});
        v.offered += on;
    }
    v.refused = building.m_RejectCustomersRestrict == 0 ? "" :
                count(building.m_RejectCustomersRestrict, "guest was", "guests were") + " turned away last week because of this.";
    page().Refresh();
}

cScreenBuildingSetup::sCard& cScreenBuildingSetup::card(std::vector<sCard>& column, const char* id, const char* title, const char* icon, std::string text)
{
    sCard card;
    card.id = id;
    card.title = title;
    card.icon = icon_file(icon);
    while(!text.empty() && text.back() == '\n') text.pop_back();
    card.text = std::move(text);
    column.push_back(std::move(card));
    return column.back();
}

void cScreenBuildingSetup::rooms_card()
{
    using namespace establishment;
    const cBuilding& building = active_building();
    const int rooms = building.num_rooms(), most = max_rooms(building);
    const auto& standard = rooms_data(building.rooms_standard());
    std::string text = count(rooms, "room", "rooms") + (rooms <= most ? " of at most " + std::to_string(most) : std::string()) + ", " +
                       std::to_string(std::max(0, building.free_rooms())) + " free. " + standard.Name + ": accommodation up to " +
                       cGirls::Accommodation(standard.MaxAccommodation) + ".";
    auto& rooms_card = card(m_View.left, "rooms", "Rooms", "rooms", text);

    if(rooms < most) {
        const auto why_not = why_not_build_rooms(building);
        rooms_card.things.push_back({"build", "Build " + count(rooms_to_build(building), "room", "rooms"),
                                     why_not.empty() ? "More girls can live and work here." : why_not, price(new_rooms_cost(building)), icon_file("gold"), false,
                                     !why_not.empty(), [this]() {
            auto& building = active_building();
            const auto why_not = why_not_build_rooms(building);
            if(!build_rooms(building)) tell(false, "", why_not);
            else refresh();
        }});
    } else {
        std::string more = "No more can be built.";
        if(building.type() == BuildingType::BROTHEL && building.brothel_class() != EClass::SALON) {
            const auto& next = class_data(next_class(building.brothel_class()));
            more = "A " + std::string(next.Name) + " can have " + std::to_string(next.MaxRooms) + ".";
        } else if(building.type() == BuildingType::HOUSE && !residence::is_residence(building)) {
            more = "A residence can have " + std::to_string(residence::ROOMS) + ".";
        }
        rooms_card.things.push_back({"build", "As many rooms as it can have", more, "", "", false, true, {}});
    }
    if(building.rooms_standard() == ERooms::LUXURY) return;
    const auto why_not = why_not_refit(building);
    const std::string better = rooms_data(static_cast<ERooms>(static_cast<int>(building.rooms_standard()) + 1)).Name;
    rooms_card.things.push_back({"refit", "Refit to " + better, why_not.empty() ? "Better accommodation, and a customer pays more for a girl in a better room." : why_not,
                                 price(refit_cost(building)), icon_file("gold"), false, !why_not.empty(), [this]() {
        auto& building = active_building();
        const int cost = refit_cost(building);
        const auto why_not = why_not_refit(building);
        const bool done = refit_rooms(building);
        tell(done, "You pay " + std::to_string(cost) + " gold: the rooms of " + building.name() + " are " + rooms_data(building.rooms_standard()).Name + " now.", why_not);
    }});
}

void cScreenBuildingSetup::potions_card()
{
    const auto& potions = active_building().m_AntiPreg;
    const int each = g_Game->tariff().anti_preg_price(1);
    auto& potions_card = card(m_View.right, "potions", "Anti-pregnancy potions", "heal", std::to_string(potions.Potions) + " in stock, " +
                              std::to_string(potions.Used) + " used last week. " + std::to_string(each) + " gold each. Girls use them so that they do not get pregnant at work.");
    for(int amount : {10, 20}) {
        potions_card.things.push_back({"potions-" + std::to_string(amount), "Buy " + std::to_string(amount), "", price(g_Game->tariff().anti_preg_price(amount)), icon_file("gold"),
                                       false, false, [this, amount]() {
            buy_anti_preg_potions(active_building().m_AntiPreg, amount);
            refresh();
        }});
    }
    potions_card.switches.push_back({"auto-potions", "Buy them as they are needed", "At the normal price up to the number in stock, beyond it at five times the price. "
                                     "The stock itself is not used up.", "", "", potions.AutoBuy, false, [this]() {
        auto& potions = active_building().m_AntiPreg;
        potions.AutoBuy = !potions.AutoBuy;
        refresh();
    }});
}

/// What the building buys and sells by itself.
void cScreenBuildingSetup::supplies_card()
{
    const cBuilding& building = active_building();
    const bool wears = outfits::wears(building);
    if(!wears && !building.can_auto_sell() && !building.can_buy_beasts()) return;
    std::string text;
    if(wears) {
        if(const int need = outfits::needed(building)) {
            text = "It has " + std::to_string(std::min(outfits::owned(building), need)) + " of the " + outfits::text(outfits::kind_of(building), need) +
                   " it needs. Your workshop makes them, or you buy them in the town.";
        } else if(building.type() == BuildingType::THEATRE) text = "It has no play that needs costumes yet.";
    }
    auto& supplies = card(m_View.right, "supplies", building.can_auto_sell() ? "Sale" : "Supplies", building.can_auto_sell() ? "sell" : "items", text);
    if(wears) {
        struct sOutfit { const char *id, *label, *text; };
        static constexpr sOutfit OUTFITS[] = {       // by outfits::EOutfit
                {"costumes", "Buy costumes in the town", "160 gold each, at the end of the week, for what the next play lacks. In costume the show earns 10% more and pleases the nobility. "
                                                         "A tailor in your workshop makes one for 65 gold."},
                {"gowns", "Buy gowns in the town", "160 gold each, at the end of the week. A gown lasts six weeks, and her guests pay 10% more. A tailor in your workshop makes one for 65 gold."},
                {"armor", "Buy armor in the town", "160 gold each, for fighters who own none. It lasts six weeks, the crowd pays 10% more, and a third of the wounds heal. "
                                                   "A blacksmith in your workshop makes it for 65 gold."}};
        static_assert(outfits::COSTUME == 0 && outfits::GOWN == 1 && outfits::ARMOR == 2);
        const auto& what = OUTFITS[outfits::kind_of(building)];
        supplies.switches.push_back({what.id, what.label, what.text, "", "", building.buy_outfits(), false, [this]() {
            active_building().set_buy_outfits(!active_building().buy_outfits());
            refresh();
        }});
    }
    if(building.can_buy_beasts()) {
        supplies.switches.push_back({"beasts", "Buy beasts from the shop", "120 gold each, for what the fights of a shift lack. The shop has five a week. Without it, only beasts "
                                     "from your farm and your gangs are fought.", "", "", building.buy_beasts(), false, [this]() {
            active_building().set_buy_beasts(!active_building().buy_beasts());
            refresh();
        }});
    }
    if(building.can_auto_sell()) {
        supplies.switches.push_back({"auto-sell", "Automatic sale", "What the girls make here is sold at the end of the week. The town pays in full for 1,500 gold a week of one kind, "
                                     "then half, then a quarter. Beasts stay in the store.", "", "", building.auto_sell(), false, [this]() {
            active_building().set_auto_sell(!active_building().auto_sell());
            refresh();
        }});
    }
}

void cScreenBuildingSetup::brothel_cards()
{
    using namespace establishment;
    const cBuilding& building = active_building();
    const auto mine = building.brothel_class();
    const auto& data = class_data(mine);
    std::string text = std::string(data.Name) + ": " + std::to_string(data.Poor) + "% poor, " + std::to_string(data.Middle) + "% middle class, " + std::to_string(data.Rich) + "% rich. ";
    if(data.MinGrade > 0) {
        text += "They pay " + std::to_string(int(std::lround((data.PriceFactor - 1) * 100))) + "% more for a girl, and a quarter less for each grade below " + grade_letter(data.MinGrade) + ".";
    } else {
        text += "They pay any girl in full and do not mind the dirt.";
    }
    if(mine == EClass::SALON) text += " It is the best class.";
    auto& class_card = card(m_View.left, "class", "Class", "crown", text);
    if(mine != EClass::SALON) {
        const auto& next = class_data(next_class(mine));
        const auto why_not = why_not_upgrade(building);
        class_card.things.push_back({"upgrade", "Rise to a " + std::string(next.Name), why_not.empty() ? "Up to " + count(next.MaxRooms, "room", "rooms") + ". " + next.Description : why_not,
                                     price(licence_price(building)), icon_file("gold"), false, !why_not.empty(), [this]() {
            auto& building = active_building();
            const auto why_not = why_not_upgrade(building);
            const bool done = establishment::upgrade(building);
            const auto& data = class_data(building.brothel_class());
            tell(done, "You buy the licence: " + building.name() + " is a " + data.Name + " now. " + data.Description, why_not);
        }});
    }
    if(mine != EClass::DIVE) {
        class_card.things.push_back({"step-down", "Step down a class", "The licence is lost: to rise again, you buy it anew.", "Step down", "", false, false, [this]() { step_down(); }});
    }

    auto& equipment = card(m_View.left, "equipment", "Equipment", "buy");
    for(EEquipment e : {BATHS, PARLOURS}) {
        const auto& what = equipment_data(e);
        const bool here = building.has_equipment(e);
        const auto why_not = here ? std::string() : why_not_buy(building, e);
        equipment.things.push_back({e == BATHS ? "baths" : "parlours", capital(what.Name), std::string(what.Effect) + (why_not.empty() ? "" : " " + why_not), here ? "" : price(what.Price), icon_file("gold"),
                                    here, !why_not.empty(), [this, e]() {
            auto& building = active_building();
            const auto why_not = why_not_buy(building, e);
            const bool done = buy_equipment(building, e);
            tell(done, "You buy " + std::string(equipment_data(e).Name) + " for " + building.name() + ". " + equipment_data(e).Effect, why_not);
        }});
    }
}

void cScreenBuildingSetup::arena_cards()
{
    using namespace arena;
    const cBuilding& building = active_building();
    const auto& business = *arena::of(building);
    auto& class_card = card(m_View.left, "class", "Class", "crown", class_text(building));
    if(business.Class != EClass::COLOSSEUM) {
        const auto& next = class_data(static_cast<EClass>(static_cast<int>(business.Class) + 1));
        const auto why_not = why_not_upgrade(building);
        class_card.things.push_back({"upgrade", "Rise to a " + std::string(next.Name), why_not.empty() ? std::string(next.Description) : why_not,
                                     price(licence_price(building)), icon_file("gold"), false, !why_not.empty(), [this]() {
            auto& building = active_building();
            const auto why_not = why_not_upgrade(building);
            const bool done = arena::upgrade(building);
            const auto& data = class_data(arena::of(building)->Class);
            tell(done, "You buy the licence: " + building.name() + " is a " + data.Name + " now. " + data.Description, why_not);
        }});
    }
    auto& equipment = card(m_View.left, "equipment", "Equipment", "buy");
    for(EEquipment e : ALL_EQUIPMENT) {
        const auto& what = equipment_data(e);
        const bool here = business.has(e), afford = g_Game->gold().afford(what.Price);
        equipment.things.push_back({"equipment-" + std::to_string(equipment.things.size()), capital(what.Name), std::string(what.Effect) + (here || afford ? "" : " You do not have the gold."),
                                    here ? "" : price(what.Price), icon_file("gold"), here, !here && !afford, [this, e]() {
            auto& building = active_building();
            const auto why_not = why_not_buy(building, e);
            const bool done = arena::buy(building, e);
            tell(done, "You buy for " + building.name() + ": " + equipment_data(e).Name + ". " + equipment_data(e).Effect, "You do not have the gold. " + why_not);
        }});
    }
    auto& admirers_card = card(m_View.right, "admirers", "The admirers of your fighters", "girls", admirers::question(building));
    for(int who = 0; who < admirers::NUM_WHO; ++who) {
        static constexpr const char* NAMES[] = {"Nobody", "All but my strongest", "All of them"};
        admirers_card.choices.push_back({"admirers-" + std::to_string(who), NAMES[who], "", "", "", business.Admirers == who, false, [this, who]() {
            if(auto* arena = arena::of(active_building())) arena->Admirers = who;
            refresh();
        }});
    }
}

void cScreenBuildingSetup::casino_cards()
{
    const cBuilding& building = active_building();
    const auto* book = bets::of(building);
    if(!book) return;
    const auto week = bets::last_week(building), noble = bets::noble_status(building);
    auto& bets_card = card(m_View.left, "bets", "Bets on the arena", "b-arena", bets::book_text(building));
    bets_card.switches.push_back({"margin", "High margin", "The book keeps 15% of the bets, not 8%, but the town bets 40% less. Fewer guests stay for a game, and your arena gains less. "
                                  "Good if you have no arena or few bookmakers.", "", "", book->High, false, [this]() {
        if(auto* book = bets::of(active_building())) book->High = !book->High;
        refresh();
    }});
    card(m_View.left, "book", "The last week of the book", "week",
         (week.empty() ? std::string("No bets yet. Before a big tournament or race a noble may come with a large sum.") : week) + (noble.empty() ? "" : "\n" + noble));
    auto& tables = card(m_View.right, "tables", "The tables", "coins");
    tables.switches.push_back({"credit", "Play on credit", "A fifth more players, who stake a fifth more, and twice as many women in debt who sell themselves to you. The guard notices: "
                               "+1 suspicion a week.", "", "", building.play_on_credit(), false, [this]() {
        active_building().set_play_on_credit(!active_building().play_on_credit());
        refresh();
    }});
}

void cScreenBuildingSetup::clinic_cards()
{
    const cBuilding& building = active_building();
    auto& doctor = card(m_View.left, "doctor", "Doctor", "health", "Without a doctor the clinic treats nobody. One of the town helps out when you have none of your own on a shift.");
    doctor.switches.push_back({"town-doctor", "Hire a doctor of the town", "For 200 gold a week she treats one patient in each shift without a doctor of yours, and visits a sick girl and the "
                               "eight worst off in all your buildings.", "", "", building.town_doctor(), false, [this]() {
        active_building().set_town_doctor(!active_building().town_doctor());
        refresh();
    }});
    const auto* ward = patients::of(building);
    if(!ward) return;
    const auto week = patients::last_week(building);
    auto& beds = card(m_View.left, "beds", "Fighters of the arena", "b-arena", patients::ward_text(building) + (week.empty() ? "" : "\n" + week) +
                      "\nYour own fighters always have a bed. Others pay for theirs, by their league: 200, 100, 60 and 40 gold, and a famous one 300. They remember it for half a year, "
                      "and join you more easily.");
    static constexpr const char* NAMES[] = {"Nobody else", "Those of the gold and the silver league", "Every wounded fighter"};
    for(int who = patients::NOBODY; who <= patients::EVERYBODY; ++who) {
        beds.choices.push_back({"beds-" + std::to_string(who), NAMES[who], "", "", "", ward->Beds == who, false, [this, who]() {
            if(auto* ward = patients::of(active_building())) ward->Beds = who;
            refresh();
        }});
    }
}

void cScreenBuildingSetup::school_cards()
{
    const cBuilding& building = active_building();
    auto& grant = card(m_View.left, "scholarship", "A scholarship for the arena", "girls", scholarship::status(building));
    const bool active = scholarship::of(building) && scholarship::of(building)->active();
    const auto why_not = active ? std::string() : scholarship::why_not(building);
    grant.things.push_back({"scholar", active ? "End her scholarship" : "Pay for a gifted girl", active ? "She leaves, and what you have paid is lost." : why_not.empty() ?
                            "You pay for her lessons for " + std::to_string(scholarship::WEEKS) + " weeks. Then she fights for you with a contract for a year." : why_not,
                            active ? "End" : "Choose", "", false, !why_not.empty(), [this]() { choose_scholar(); }});
    card(m_View.left, "mages", "The mages of the arena", "star", scholarship::magic_text(building));
}

void cScreenBuildingSetup::farm_cards()
{
    const cBuilding& building = active_building();
    const int eaters = kitchen::eaters(), fighters = kitchen::fighters();
    card(m_View.left, "food", "Food for your girls", "food", "Your " + std::to_string(eaters) + (eaters == 1 ? " girl eats " : " girls eat ") + std::to_string(eaters * kitchen::RATION) +
         " units of food a week. Your store has " + std::to_string(g_Game->storage().food()) + " now. What it lacks is bought in the town.");
    auto& hearty = card(m_View.left, "hearty-food", "Food for the fighters", "b-arena", fighters == 0 ? std::string("You have no fighters in an arena who could eat it.")
         : "It costs " + std::to_string(kitchen::HEARTY) + " units more for each fighter, worth " + std::to_string(kitchen::worth(kitchen::HEARTY)) + " gold at the market: " +
           std::to_string(fighters * kitchen::HEARTY) + " for " + (fighters == 1 ? "the one" : "all " + std::to_string(fighters)) + ".");
    hearty.switches.push_back({"hearty", "Hearty food for the fighters", "At the end of a week each fighter eats it from your store, if there is enough. For a week: 2 more strength, a fifth fewer "
                               "wounds, and a tournament tires her less.", "", "", building.feeds_fighters(), false, [this]() {
        active_building().set_feeds_fighters(!active_building().feeds_fighters());
        refresh();
    }});
}

void cScreenBuildingSetup::house_cards()
{
    residence_card();
    const cBuilding& building = active_building();
    auto& household = g_Game->household();
    auto& onboarding = card(m_View.left, "onboarding", "After the onboarding", "transfer", "New girls learn here for four to eight weeks. Then they go to:");
    const auto target = [&](const cBuilding* to, const std::string& id, const std::string& name) {
        onboarding.choices.push_back({"target-" + id, name, "", "", "", household.after_onboarding() == to, false, [this, to]() {
            g_Game->household().after_onboarding(to);
            refresh();
        }});
    };
    int id = 0;
    for(const auto& other : g_Game->buildings().buildings()) {
        if(other->type() != BuildingType::HOUSE && !other->lot().empty()) target(other.get(), std::to_string(id++), other->name());
    }
    target(nullptr, "stay", "Nowhere: they stay in your house");

    const auto* feasts = feasts::of(building);
    if(!feasts) return;
    const auto* mine = residence::of(building);
    auto& feast = card(m_View.right, "feasts", "Feasts", "food", feasts->weeks() == 0 ? std::string("Your next feast is for:") :
                       "Your hostesses prepare one for " + feasts::name(feasts->guests()) + ". The one after it is for:");
    for(const auto& guests : feasts::everyone()) {
        const bool on = feasts->open() == guests;
        const auto why_not = on ? std::string() : feasts->why_not(guests);
        feast.choices.push_back({"guests-" + std::to_string(feast.choices.size()), capital(feasts::name(guests)), on ? feasts::describe(guests, feasts->grand()) : why_not, "", "",
                                 on, !why_not.empty(), [this, guests]() {
            if(auto* feasts = feasts::of(active_building())) feasts->invite(guests);
            refresh();
        }});
    }
    if(mine && mine->has(residence::GREAT_HALL)) {
        feast.switches.push_back({"grand", "Grand feasts", "In your great hall. They cost twice as much, and the favour they win or lose is half as much again. After an excellent one the nobility is "
                                  "twice as likely to send you a gift.", "", "", feasts->grand(), false, [this]() {
            if(auto* feasts = feasts::of(active_building())) feasts->grand(!feasts->grand());
            refresh();
        }});
    }
    auto& fight = card(m_View.right, "show", "A show fight at your feasts", "b-arena", "Two fighters meet with blunt weapons, but not for the poor of the church. It costs both " +
                       std::to_string(show::TIREDNESS) + " tiredness. The best become more famous, and a noble may become the patron of one of them. Novices learn from it. "
                       "Your bodyguard takes the place of one of them.");
    for(auto [who, name] : {std::pair{show::NOBODY, "Nobody"}, {show::BEST, "My best two"}, {show::NOVICES, "Two novices"}}) {
        fight.choices.push_back({"show-" + std::to_string(int(who)), name, show::text(who), "", "", feasts->show() == who, false, [this, who = who]() {
            if(auto* feasts = feasts::of(active_building())) feasts->show(who);
            refresh();
        }});
    }
}

void cScreenBuildingSetup::residence_card()
{
    using namespace residence;
    const cBuilding& building = active_building();
    const auto* mine = residence::of(building);
    if(!mine) return;
    if(!mine->built()) {
        auto& house = card(m_View.left, "residence", "Residence", "b-house", "Your house has room for three of the five positions and " + std::to_string(HOUSE_ROOMS) + " rooms. A residence has room "
                           "for four and " + std::to_string(ROOMS) + " rooms, and you can add wings to it.");
        const auto why_not = why_not_rebuild(building);
        house.things.push_back({"rebuild", "Rebuild your house", why_not.empty() ? "And " + std::to_string(UPKEEP) + " gold a week from then on." : why_not, price(PRICE), icon_file("gold"), false,
                                !why_not.empty(), [this]() { rebuild_house(); }});
    } else {
        std::string text = "Room for four positions, for " + std::to_string(UPKEEP) + " gold a week.";
        if(const auto letter = g_Game->audiences().letter()) text += std::string(" You wrote to ") + audience::addressee(*letter) + ".";
        auto& house = card(m_View.left, "residence", "Residence", "b-house", text);
        for(EWing wing : ALL_WINGS) {
            const auto& what = residence::data(wing);
            const bool here = mine->has(wing);
            const auto why_not = here ? std::string() : why_not_build(building, wing);
            house.things.push_back({"wing-" + std::to_string(house.things.size()), capital(what.Name), std::string(what.Effect) + (why_not.empty() ? "" : " You do not have the gold."), here ? "" : price(what.Price),
                                    icon_file("gold"), here, !why_not.empty(), [this, wing]() { add_wing(wing); }});
        }
        if(mine->has(STUDY)) {
            house.things.push_back({"letter", "Write a letter", "You choose who comes to talk to you at the end of the week. One letter in four weeks; the same guest once in eight.", "Write", "", false, false,
                                    [this]() { write_letter(); }});
        }
        if(mine->has(CHAPEL)) {
            house.switches.push_back({"mass", "A mass in your chapel every week", "For 100 gold. It brings you 3 points with the church.", "", "", mine->masses(), false, [this]() {
                if(auto* mine = residence::of(active_building())) mine->masses(!mine->masses());
                refresh();
            }});
        }
    }
    const auto cups = trophies::text();
    card(m_View.left, "trophies", "Trophies of the arena", "star", cups.empty() ? "The cup of each big tournament your fighters win hangs here, and the weapon of each who ends her career." : cups);
}

// ---------------------------------------------------------------------------------------------------------------------
//  What the player does
// ---------------------------------------------------------------------------------------------------------------------

void cScreenBuildingSetup::run(const std::string& id)
{
    for(const auto* column : {&m_View.left, &m_View.right}) {
        for(const auto& card : *column) {
            for(const auto* lines : {&card.things, &card.choices, &card.switches}) {
                for(const auto& line : *lines) {
                    if(line.id != id || !line.run) continue;
                    const auto run = line.run;      // it makes the cards anew
                    run();
                    return;
                }
            }
        }
    }
}

void cScreenBuildingSetup::choose(int id)
{
    auto& buildings = g_Game->buildings();
    if(id < 0 || id >= buildings.num_buildings()) return;
    set_active_building(&buildings.get_building(id));
    refresh();
    page().ScrollTo("#row-" + std::to_string(id));
}

void cScreenBuildingSetup::step(int direction)
{
    auto& buildings = g_Game->buildings();
    choose(std::clamp(int(buildings.find(&active_building())) + direction, 0, buildings.num_buildings() - 1));
}

void cScreenBuildingSetup::tell(bool done, const std::string& success, const std::string& failure)
{
    push_message(done ? success : failure, done ? COLOR_POSITIVE : COLOR_WARNING);
    refresh();
}

void cScreenBuildingSetup::offer(int id)
{
    if(id < 0 || id >= int(offers().size())) return;
    auto& building = active_building();
    const auto skill = offers()[id].Skill;
    building.set_sex_type_allowed(skill, !building.is_sex_type_allowed(skill));
    refresh();
}

void cScreenBuildingSetup::offer_all()
{
    for(const auto& what : offers()) active_building().set_sex_type_allowed(what.Skill, true);
    refresh();
}

void cScreenBuildingSetup::advertise(int gold)
{
    // showing a value asks for it too
    if(gold == m_View.advert || !m_View.can_advertise) return;
    active_building().m_AdvertisingBudget = std::clamp(gold, 0, 2000) / ADVERT_STEP * ADVERT_STEP;
    refresh();
}

void cScreenBuildingSetup::rest(bool from, int percent)
{
    auto& building = active_building();
    if(percent == (from ? building.auto_rest_start() : building.auto_rest_end())) return;
    // the other one gives way
    if(from) building.set_auto_rest_thresholds(percent, building.auto_rest_end(), false);
    else building.set_auto_rest_thresholds(building.auto_rest_start(), percent, true);
    refresh();
}

void cScreenBuildingSetup::step_down()
{
    using namespace establishment;
    const auto& building = active_building();
    const auto& lower = class_data(previous_class(building.brothel_class()));
    input_choice("Make " + building.name() + " a " + lower.Name + " again? The licence is lost: to rise again, you buy it anew.", {"Step down", "Keep the class"}, [this](int choice) {
        if(choice == 0) downgrade(active_building());
        refresh();
    });
}

void cScreenBuildingSetup::rebuild_house()
{
    using namespace residence;
    input_choice("A residence costs " + std::to_string(PRICE) + " gold, and " + std::to_string(UPKEEP) + " gold a week from then on. It has room for four positions and for " +
                 std::to_string(ROOMS) + " rooms. Then you can add a great hall, a study, a chapel, a garden with baths and a trophy hall. You cannot go back.",
                 {"Rebuild your house", "Not now"}, [this](int choice) {
        if(choice != 0) return;
        auto& building = active_building();
        const auto why_not = why_not_rebuild(building);
        tell(rebuild(building), "You pay " + std::to_string(PRICE) + " gold. Your house is a residence now.", why_not);
    });
}

void cScreenBuildingSetup::add_wing(unsigned id)
{
    using namespace residence;
    const auto wing = static_cast<EWing>(id);
    const std::string name = residence::data(wing).Name;
    input_choice("The " + name + " costs " + std::to_string(residence::data(wing).Price) + " gold, once. " + residence::data(wing).Effect, {"Build it", "Not now"}, [this, wing, name](int answer) {
        if(answer != 0) return;
        auto& building = active_building();
        const auto why_not = why_not_build(building, wing);
        tell(residence::build(building, wing), "Your residence has a " + name + " now.", why_not);
    });
}

void cScreenBuildingSetup::write_letter()
{
    auto& audiences = g_Game->audiences();
    std::vector<audience::EGuest> kinds;
    std::vector<std::string> options;
    for(audience::EGuest kind : audience::LETTERS) {
        const std::string why_not = audiences.why_no_letter(kind);
        kinds.push_back(kind);
        options.push_back(std::string("To ") + audience::addressee(kind) + (why_not.empty() ? "" : " (" + why_not + ")"));
    }
    options.emplace_back("Not now");
    input_choice(household::scribe_finds_out() ? "Your scribe writes it for you. Your guest comes at the end of the week."
                                               : "It costs you an interaction. Your guest comes at the end of the week.",
                 options, [this, kinds](int choice) {
        if(choice < 0 || choice >= (int)kinds.size()) return;
        const std::string why_not = g_Game->audiences().why_no_letter(kinds[choice]);
        if(g_Game->audiences().write_letter(kinds[choice])) {
            push_message(std::string("Your letter goes to ") + audience::addressee(kinds[choice]) + ".", COLOR_POSITIVE);
        } else {
            push_message("You cannot write this letter now: " + why_not + ".", COLOR_WARNING);
        }
        refresh();
    });
}

void cScreenBuildingSetup::choose_scholar()
{
    auto& building = active_building();
    const auto* grant = scholarship::of(building);
    if(!grant) return;
    if(grant->active()) {
        input_choice(grant->Pupil.Name + " still learns for " + count(grant->WeeksLeft, "week", "weeks") + ". If you end her scholarship, she leaves, and the " +
                     std::to_string(grant->Paid) + " gold you have paid is lost.", {"Let her learn", "End her scholarship"}, [this](int choice) {
            if(choice != 1) return;
            scholarship::end(active_building());
            refresh();
        });
        return;
    }
    std::vector<std::string> options;
    for(const auto& woman : scholarship::candidates(building)) options.push_back(scholarship::woman_text(woman) + ", " + scholarship::wish_text(woman));
    options.emplace_back("Nobody now");
    input_choice("For whom do you pay " + std::to_string(scholarship::FEE) + " gold a week? She learns for " + std::to_string(scholarship::WEEKS) + " weeks, " +
                 std::to_string(int(std::lround(scholarship::ALONE * scholarship::WEEKS))) + " points of skills alone or " +
                 std::to_string(int(std::lround(scholarship::TAUGHT * scholarship::WEEKS))) + " with a teacher who has a free place. Then she moves into your arena, free, with a contract "
                 "for a year. She stays longer if she has what she wants.", options, [this](int choice) {
        if(scholarship::give(active_building(), choice)) refresh();
    });
}
