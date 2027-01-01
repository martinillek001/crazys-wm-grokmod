/*
 * Copyright 2009-2023, The Pink Petal Development Team.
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

#include "buildings/cBuilding.h"
#include "buildings/AutoRest.h"
#include "cScreenBuildingSetup.h"
#include "ArenaBets.h"
#include "ArenaBusiness.h"
#include "ArenaPatients.h"
#include "Establishment.h"
#include "Feasts.h"
#include "Household.h"
#include "Kitchen.h"
#include "sStorage.h"
#include "Audience.h"
#include "Admirers.h"
#include "ShowFight.h"
#include "Trophies.h"
#include "Residence.h"
#include "Scholarship.h"
#include "buildings/cBuildingManager.h"
#include <algorithm>
#include <cmath>
#include "cGirls.h"
#include "interface/cWindowManager.h"
#include "widgets/cButton.h"
#include "cGold.h"
#include "cTariff.h"
#include "IGame.h"
#include "Outfits.h"
#include "CLog.h"

static std::stringstream ss;

cScreenBuildingSetup::cScreenBuildingSetup() = default;

void cScreenBuildingSetup::setup_callbacks()
{
    SetButtonCallback(m_BuildRoomsBtn_id, [this](){ buy_rooms(); });
    SetButtonCallback(m_RefitRoomsBtn_id, [this](){ refit_rooms(); });
    SetButtonCallback(m_UpgradeClassBtn_id, [this](){ upgrade_class(); });
    SetButtonCallback(m_DowngradeClassBtn_id, [this](){ downgrade_class(); });
    SetButtonCallback(m_ArenaEquipmentBtn_id, [this](){ equip_arena(); });
    SetButtonCallback(m_BuyBathsBtn_id, [this](){ buy_equipment(establishment::BATHS); });
    SetButtonCallback(m_BuyParloursBtn_id, [this](){ buy_equipment(establishment::PARLOURS); });
    SetButtonCallback(m_OnboardingTargetBtn_id, [this](){ next_onboarding_target(); });
    SetButtonCallback(m_FeastGuestsBtn_id, [this](){ next_feast_guests(); });
    SetButtonCallback(m_ResidenceBtn_id, [this](){ extend_house(); });
    SetButtonCallback(m_LetterBtn_id, [this](){ write_letter(); });
    SetButtonCallback(m_ShowFightBtn_id, [this](){ choose_show_fight(); });
    SetButtonCallback(m_AdmirersBtn_id, [this](){ choose_admirers(); });
    SetCheckBoxCallback(m_GrandFeastToggle_id, [this](bool on) {
        if (auto* feasts = feasts::of(active_building())) feasts->grand(on);
        update_class_widgets();
    });
    SetCheckBoxCallback(m_MassToggle_id, [this](bool on) {
        if (auto* residence = residence::of(active_building())) residence->masses(on);
    });
    SetButtonCallback(m_10PotionsBtn_id, [this](){ buy_potions(10); });
    SetButtonCallback(m_20PotionsBtn_id, [this](){ buy_potions(20); });

    m_SexTypeAllowedMap = { {m_ProhibitAnalToggle_id, SKILL_ANAL}, {m_ProhibitBdsmtoggle_id, SKILL_BDSM},
                            {m_ProhibitBeastToggle_id, SKILL_BEASTIALITY}, {m_ProhibitFootJobToggle_id, SKILL_FOOTJOB},
                            {m_ProhibitGroupToggle_id, SKILL_GROUP}, {m_ProhibitHandJobToggle_id, SKILL_HANDJOB},
                            {m_ProhibitLesbianToggle_id, SKILL_LESBIAN}, {m_ProhibitNormalToggle_id, SKILL_NORMALSEX},
                            {m_ProhibitOralToggle_id, SKILL_ORALSEX}, {m_ProhibitStripToggle_id, SKILL_STRIP},
                            {m_ProhibitTittyToggle_id, SKILL_TITTYSEX}};

    for(const auto& data : m_SexTypeAllowedMap) {
        SetCheckBoxCallback(data.id, [this, skill=data.skill](bool on){ set_sex_type_allowed(skill, on); });
    }

    SetCheckBoxCallback(m_AutoBuyPotionToggle_id, [this](bool on) {
        active_building().m_AntiPreg.AutoBuy = on;
    });

    // stage 2c: only casinos let their players play on credit
    SetCheckBoxCallback(m_PlayOnCreditToggle_id, [this](bool on) {
        active_building().set_play_on_credit(on);
    });

    // the casino's book of the bets on the arena
    SetCheckBoxCallback(m_HighMarginToggle_id, [this](bool on) {
        if (auto* book = bets::of(active_building())) book->High = on;
        update_class_widgets();
    });
    SetButtonCallback(m_FighterBedsBtn_id, [this](){ choose_beds(); });
    SetButtonCallback(m_ScholarshipBtn_id, [this](){ choose_scholar(); });

    // the workshop and the farm sell what they make by themselves
    SetCheckBoxCallback(m_AutoSellToggle_id, [this](bool on) {
        active_building().set_auto_sell(on);
    });

    // and the farm feeds the fighters of the arena
    SetCheckBoxCallback(m_HeartyFoodToggle_id, [this](bool on) {
        active_building().set_feeds_fighters(on);
        update_class_widgets();
    });

    // the clinic can hire a doctor of the town
    SetCheckBoxCallback(m_TownDoctorToggle_id, [this](bool on) {
        active_building().set_town_doctor(on);
    });

    // stage 3 of the buildings: what the workshop does not make for the others can be bought in the town
    for (int id : {m_CostumesToggle_id, m_GownsToggle_id, m_ArmorToggle_id}) {
        SetCheckBoxCallback(id, [this](bool on) { active_building().set_buy_outfits(on); });
    }
    // and the beasts of the arena in the shop
    SetCheckBoxCallback(m_BeastsToggle_id, [this](bool on) { active_building().set_buy_beasts(on); });

    SetCheckBoxCallback(m_AutoRestGirlsToggle_id, [this](bool on) {
        active_building().set_auto_rest_girls(on);
        // take effect right away, so the girl list matches the switch
        active_building().apply_auto_rest();
        update_auto_rest_widgets();
    });

    // the sliders count in steps of auto_rest::THRESHOLD_STEP percent
    SetSliderCallback(m_AutoRestStartSlider_id, [this](int value) {
        auto& building = active_building();
        building.set_auto_rest_thresholds(value * auto_rest::THRESHOLD_STEP, building.auto_rest_end(), false);
        update_auto_rest_widgets();
    });
    SetSliderCallback(m_AutoRestEndSlider_id, [this](int value) {
        auto& building = active_building();
        building.set_auto_rest_thresholds(building.auto_rest_start(), value * auto_rest::THRESHOLD_STEP, true);
        update_auto_rest_widgets();
    });

    SetSliderCallback(m_AdvertisingSlider_id, [this](int value) {
        active_building().m_AdvertisingBudget = value * 50;
        update_advertising_text();
    });
}

void cScreenBuildingSetup::update_advertising_text()
{
    const cBuilding& building = active_building();
    const bool can = establishment::can_advertise(building);
    const int budget = can ? building.m_AdvertisingBudget : 0;
    std::string text = "Advertising Budget: " + std::to_string(g_Game->tariff().advertising_costs(budget)) + " gold / week";
    if ((building.type() == BuildingType::BROTHEL || building.type() == BuildingType::ARENA) && budget > 0) {
        text += " (+" + std::to_string(establishment::advertising_shift(double(budget))) + " % rich guests)";
    }
    EditTextItem(text, m_AdvertisingValue_id);
    EditTextItem(establishment::advertising_result(building), m_AdvertisingResult_id);
}

void cScreenBuildingSetup::update_auto_rest_widgets()
{
    const cBuilding& building = active_building();
    // a threshold may have pushed the other one; move its slider without triggering its callback
    SliderValue(m_AutoRestStartSlider_id, building.auto_rest_start() / auto_rest::THRESHOLD_STEP);
    SliderValue(m_AutoRestEndSlider_id, building.auto_rest_end() / auto_rest::THRESHOLD_STEP);
    EditTextItem("Rest at: " + std::to_string(building.auto_rest_start()) + "% tiredness", m_AutoRestStartValue_id);
    EditTextItem("Back to work at: " + std::to_string(building.auto_rest_end()) + "%", m_AutoRestEndValue_id);
}

void cScreenBuildingSetup::init(bool back)
{;
    Focused();

    int advert = 0;
    std::string brothel;
    cBuilding& building = active_building();
    brothel = building.name();

    advert = building.m_AdvertisingBudget / 50;

    // setup check boxes
    SetCheckBox(m_AutoBuyPotionToggle_id, building.m_AntiPreg.AutoBuy);
    SetCheckBox(m_AutoRestGirlsToggle_id, building.auto_rest_girls());
    SetCheckBox(m_PlayOnCreditToggle_id, building.play_on_credit());
    HideWidget(m_PlayOnCreditToggle_id, building.type() != BuildingType::CASINO);
    SetCheckBox(m_AutoSellToggle_id, building.auto_sell());
    HideWidget(m_AutoSellToggle_id, !building.can_auto_sell());
    SetCheckBox(m_TownDoctorToggle_id, building.town_doctor());
    HideWidget(m_TownDoctorToggle_id, !building.can_hire_doctor());
    for (auto [id, what] : {std::pair{m_CostumesToggle_id, outfits::COSTUME}, std::pair{m_GownsToggle_id, outfits::GOWN},
                            std::pair{m_ArmorToggle_id, outfits::ARMOR}}) {
        SetCheckBox(id, building.buy_outfits());
        HideWidget(id, !outfits::wears(building) || outfits::kind_of(building) != what);
    }
    SetCheckBox(m_BeastsToggle_id, building.buy_beasts());
    HideWidget(m_BeastsToggle_id, !building.can_buy_beasts());
    SliderRange(m_AutoRestStartSlider_id, auto_rest::MIN_START_TIREDNESS / auto_rest::THRESHOLD_STEP,
                auto_rest::MAX_START_TIREDNESS / auto_rest::THRESHOLD_STEP,
                building.auto_rest_start() / auto_rest::THRESHOLD_STEP, 1);
    SliderRange(m_AutoRestEndSlider_id, 0, (auto_rest::MAX_START_TIREDNESS - auto_rest::THRESHOLD_STEP) / auto_rest::THRESHOLD_STEP,
                building.auto_rest_end() / auto_rest::THRESHOLD_STEP, 1);
    update_auto_rest_widgets();
    for(const auto& data : m_SexTypeAllowedMap) {
        SetCheckBox(data.id, !building.is_sex_type_allowed(data.skill));
    }

    if (m_Gold_id >= 0)
    {
        ss.str(""); ss << "Gold: " << g_Game->gold().ival();
        EditTextItem(ss.str(), m_Gold_id);
    }

    EditTextItem(brothel, m_CurrentBrothel_id);
    ss.str("");    ss << g_Game->tariff().anti_preg_price(1) << " gold each.";
    EditTextItem(ss.str(), m_PotionCost_id);

    // let's limit advertising budget to multiples of 50 gold from 0 - 2000
    SliderRange(m_AdvertisingSlider_id, 0, (2000 / 50), advert, 4);  // set slider min/max range
    DisableWidget(m_AdvertisingSlider_id, !establishment::can_advertise(building));
    update_advertising_text();

    ss.str("");    ss << "In stock: " << building.m_AntiPreg.Potions << "\nUsed last week: " << building.m_AntiPreg.Used;
    EditTextItem(ss.str(), m_AvailablePotions_id);

    update_rooms_widgets();
    update_class_widgets();
}

int cScreenBuildingSetup::new_rooms_cost() const
{
    return establishment::new_rooms_cost(active_building());
}

void cScreenBuildingSetup::update_rooms_widgets()
{
    using namespace establishment;
    const cBuilding& building = active_building();
    const int rooms = building.m_NumRooms;
    const int maxrooms = max_rooms(building);
    const auto& standard = rooms_data(building.rooms_standard());

    ss.str("");
    ss << "Rooms: " << rooms;
    if (rooms <= maxrooms) ss << " of at most " << maxrooms;
    if (rooms < maxrooms) ss << "; " << rooms_to_build(building) << " more cost " << new_rooms_cost() << " gold.\n";
    else if (building.type() == BuildingType::BROTHEL && building.brothel_class() != EClass::SALON) {
        const auto& next = class_data(next_class(building.brothel_class()));
        ss << "; a " << next.Name << " can have " << next.MaxRooms << ".\n";
    }
    else if (building.type() == BuildingType::HOUSE && !residence::is_residence(building)) {
        ss << "; a residence can have " << residence::ROOMS << ".\n";
    }
    else ss << "; no more can be built.\n";
    ss << standard.Name << ": accommodation up to " << cGirls::Accommodation(standard.MaxAccommodation) << ".\n";
    if (building.rooms_standard() == ERooms::LUXURY) {
        ss << "The rooms cannot be better.";
    } else {
        ss << "Refit to " << rooms_data(static_cast<ERooms>(static_cast<int>(building.rooms_standard()) + 1)).Name
           << ": " << refit_cost(building) << " gold.";
    }
    EditTextItem(ss.str(), m_RoomAddCost_id);
    DisableWidget(m_BuildRoomsBtn_id, rooms >= maxrooms);
    const std::string no_rooms = why_not_build_rooms(building);
    SetWidgetTooltip(m_BuildRoomsBtn_id, "Build rooms", no_rooms.empty() ?
            std::to_string(rooms_to_build(building)) + " more rooms for " + std::to_string(new_rooms_cost()) +
            " gold. More rooms let more girls live and work here." : no_rooms);

    const std::string why_not = why_not_refit(building);
    DisableWidget(m_RefitRoomsBtn_id, !why_not.empty());
    SetWidgetTooltip(m_RefitRoomsBtn_id, "Refit the rooms", why_not.empty() ?
            "Refit all " + std::to_string(rooms) + " rooms one standard up for " +
            std::to_string(refit_cost(building)) + " gold. A customer pays more for a girl in a better room." :
            why_not);
}

void cScreenBuildingSetup::update_class_widgets()
{
    using namespace establishment;
    const cBuilding& building = active_building();
    const bool brothel = building.type() == BuildingType::BROTHEL;
    const bool arena = building.type() == BuildingType::ARENA;
    for (int id : {m_UpgradeClassBtn_id, m_DowngradeClassBtn_id, m_BuyBathsBtn_id, m_BuyParloursBtn_id}) {
        HideWidget(id, !brothel);
    }
    HideWidget(m_ArenaEquipmentBtn_id, !arena);
    HideWidget(m_AdmirersBtn_id, !arena);
    const bool house = building.type() == BuildingType::HOUSE;
    HideWidget(m_OnboardingTargetBtn_id, !house);
    HideWidget(m_FeastGuestsBtn_id, !house);
    HideWidget(m_ShowFightBtn_id, !house);
    HideWidget(m_HighMarginToggle_id, building.type() != BuildingType::CASINO);
    HideWidget(m_FighterBedsBtn_id, building.type() != BuildingType::CLINIC);
    HideWidget(m_ScholarshipBtn_id, building.type() != BuildingType::SCHOOL);
    HideWidget(m_HeartyFoodToggle_id, building.type() != BuildingType::FARM);
    update_residence_widgets();
    EditTextItem(house ? "Onboarding" : "Class", m_ClassHeading_id);
    EditTextItem(house ? "Feasts" : "Equipment", m_EquipmentHeading_id);
    if (house) {
        const cBuilding* target = g_Game->household().after_onboarding();
        EditTextItem("New girls learn here for four to eight weeks. Then they " +
                     (target ? "go to " + target->name() + "." : std::string("stay in your house.")), m_ClassInfo_id);
        if (const auto* feasts = feasts::of(building)) {
            const std::string text = feasts->weeks() == 0
                    ? "Your next feast is for "
                    : "Your hostesses prepare one for " + feasts::name(feasts->guests()) + ". The one after it is for ";
            const std::string fight = show::text(feasts->show());
            EditTextItem(text + feasts::name(feasts->open()) + ". " + feasts::describe(feasts->open(), feasts->grand()), m_EquipmentInfo_id);
            GetButton(m_ShowFightBtn_id)->SetLabel(feasts->show() == show::BEST ? "Fight: best two" : feasts->show() == show::NOVICES ? "Fight: novices"
                                                   : "Show fight", "b-arena");
            SetWidgetTooltip(m_ShowFightBtn_id, "A show fight at your feasts",
                             std::string("Two of your fighters meet with blunt weapons in front of your guests, but not of the poor of the church. Now: ") +
                             show::name(feasts->show()) + "." + (fight.empty() ? "" : " " + fight));
        }
        return;
    }
    if (arena) {
        update_arena_widgets();
        return;
    }
    if (building.type() == BuildingType::CASINO) {
        update_book_widgets();
        return;
    }
    if (building.type() == BuildingType::CLINIC) {
        update_ward_widgets();
        return;
    }
    if (building.type() == BuildingType::SCHOOL) {
        update_school_widgets();
        return;
    }
    if (building.type() == BuildingType::FARM) {
        update_farm_widgets();
        return;
    }
    if (!brothel) {
        std::string info = "Only a brothel or an arena has a class.";
        if (outfits::wears(building)) {
            const auto what = outfits::kind_of(building);
            const int need = outfits::needed(building);
            if (need == 0) {
                info += "\nIt has no play that needs costumes yet.";
            } else {
                info += "\nIt has " + std::to_string(std::min(outfits::owned(building), need)) + " of the " +
                        outfits::text(what, need) + " it needs. Your workshop makes them, or you buy them in the town.";
            }
        }
        EditTextItem(info, m_ClassInfo_id);
        EditTextItem("Only a brothel has baths and private parlours.", m_EquipmentInfo_id);
        return;
    }

    const auto& data = class_data(building.brothel_class());
    ss.str("");
    ss << data.Name << ": " << data.Poor << "% poor, " << data.Middle << "% middle class, " << data.Rich
       << "% rich.\n";
    if (data.MinGrade > 0) {
        ss << "+" << int(std::lround((data.PriceFactor - 1) * 100)) << "% a girl, a quarter less each grade below "
           << grade_letter(data.MinGrade) << ".\n";
    } else {
        ss << "They pay any girl in full and do not mind the dirt.\n";
    }
    if (building.brothel_class() == EClass::SALON) {
        ss << "The best class.";
    } else {
        const auto& next = class_data(next_class(building.brothel_class()));
        ss << "Next: " << next.Name << ", licence " << licence_price(building) << " gold";
        if (next.Needs) ss << ", needs " << equipment_data(static_cast<EEquipment>(next.Needs)).Name;
        ss << ".";
    }
    EditTextItem(ss.str(), m_ClassInfo_id);

    const std::string why_not = why_not_upgrade(building);
    DisableWidget(m_UpgradeClassBtn_id, !why_not.empty());
    if (why_not.empty()) {
        const auto& next = class_data(next_class(building.brothel_class()));
        SetWidgetTooltip(m_UpgradeClassBtn_id, "Rise a class", "A " + std::string(next.Name) + " for " +
                         std::to_string(licence_price(building)) + " gold, once. It can have " +
                         std::to_string(next.MaxRooms) + " rooms. " + next.Description);
    } else {
        SetWidgetTooltip(m_UpgradeClassBtn_id, "Rise a class", why_not);
    }
    DisableWidget(m_DowngradeClassBtn_id, building.brothel_class() == EClass::DIVE);

    ss.str("");
    for (EEquipment e : {BATHS, PARLOURS}) {
        const auto& item = equipment_data(e);
        ss << item.Name << ": ";
        if (building.has_equipment(e)) ss << "yes.\n";
        else ss << "not yet, " << item.Price << " gold.\n";
    }
    EditTextItem(ss.str(), m_EquipmentInfo_id);
    for (auto [e, id] : {std::pair{BATHS, m_BuyBathsBtn_id}, std::pair{PARLOURS, m_BuyParloursBtn_id}}) {
        const std::string reason = why_not_buy(building, e);
        DisableWidget(id, !reason.empty());
        SetWidgetTooltip(id, std::string("Buy ") + equipment_data(e).Name,
                         reason.empty() ? std::string(equipment_data(e).Effect) : reason);
    }
}

void cScreenBuildingSetup::update_book_widgets()
{
    const cBuilding& building = active_building();
    const auto* book = bets::of(building);
    if (!book) return;
    EditTextItem("Bets on the arena", m_ClassHeading_id);
    EditTextItem("The last week of the book", m_EquipmentHeading_id);
    EditTextItem(bets::book_text(building), m_ClassInfo_id);
    SetCheckBox(m_HighMarginToggle_id, book->High);
    const std::string week = bets::last_week(building), noble = bets::noble_status(building);
    EditTextItem((week.empty() ? std::string("No bets yet. Before a big tournament or race a noble may come with a large sum.") : week) +
                 (noble.empty() ? "" : "\n" + noble), m_EquipmentInfo_id);
}

void cScreenBuildingSetup::update_farm_widgets()
{
    const cBuilding& building = active_building();
    SetCheckBox(m_HeartyFoodToggle_id, building.feeds_fighters());
    EditTextItem("Food for your girls", m_ClassHeading_id);
    EditTextItem("Food for the fighters", m_EquipmentHeading_id);
    const int eaters = kitchen::eaters(), fighters = kitchen::fighters();
    EditTextItem("Your " + std::to_string(eaters) + (eaters == 1 ? " girl eats " : " girls eat ") + std::to_string(eaters * kitchen::RATION) +
                 " units of food a week. Your store has " + std::to_string(g_Game->storage().food()) + " now. What it lacks is bought in the town.",
                 m_ClassInfo_id);
    EditTextItem(fighters == 0 ? std::string("You have no fighters in an arena who could eat it.")
                 : "It costs " + std::to_string(kitchen::HEARTY) + " units more for each fighter, worth " + std::to_string(kitchen::worth(kitchen::HEARTY)) +
                   " gold at the market: " + std::to_string(fighters * kitchen::HEARTY) + " for " + (fighters == 1 ? "the one" : "all " + std::to_string(fighters)) +
                   ". They are stronger and hurt less, and a tournament tires them less.", m_EquipmentInfo_id);
}

void cScreenBuildingSetup::update_ward_widgets()
{
    const cBuilding& building = active_building();
    EditTextItem("Doctor", m_ClassHeading_id);
    EditTextItem("Fighters of the arena", m_EquipmentHeading_id);
    EditTextItem("Without a doctor the clinic treats nobody. One of the town helps out when you have none of your own on a shift.", m_ClassInfo_id);
    const std::string week = patients::last_week(building);
    EditTextItem(patients::ward_text(building) + (week.empty() ? "" : "\n" + week), m_EquipmentInfo_id);
}

void cScreenBuildingSetup::choose_beds()
{
    if (!patients::of(active_building())) return;
    input_choice("Your own fighters always have a bed. Others pay for theirs, by their league: 200, 100, 60 and 40 gold, and a famous one 300. "
                 "They remember it for half a year, and join you more easily.",
                 {"Nobody else", "Those of the gold and the silver league", "Every wounded fighter"}, [this](int choice) {
        if (choice < patients::NOBODY || choice > patients::EVERYBODY) return;
        if (auto* ward = patients::of(active_building())) ward->Beds = choice;
        update_class_widgets();
    });
}

void cScreenBuildingSetup::update_school_widgets()
{
    const cBuilding& building = active_building();
    EditTextItem("A scholarship for the arena", m_ClassHeading_id);
    EditTextItem("The mages of the arena", m_EquipmentHeading_id);
    EditTextItem(scholarship::status(building), m_ClassInfo_id);
    EditTextItem(scholarship::magic_text(building), m_EquipmentInfo_id);
}

void cScreenBuildingSetup::choose_show_fight()
{
    const auto effect = [](show::EWho who) {
        const auto two = show::pair(who);
        return two ? " (now +" + std::to_string(two->quality()) + " for the feast)" : std::string(" (you do not have them now)");
    };
    input_choice("Who fights at your feasts, with blunt weapons? It costs both fighters " + std::to_string(show::TIREDNESS) + " tiredness, beside their fight in the league. "
                 "The best make a better show and become more famous, and a noble may become the patron of one of them. Novices learn from it. "
                 "Your bodyguard takes the place of one of them.",
                 {"Nobody", "My best two" + effect(show::BEST), "Two novices" + effect(show::NOVICES)}, [this](int choice) {
        if (choice < show::NOBODY || choice > show::NOVICES) return;
        if (auto* feasts = feasts::of(active_building())) feasts->show(show::EWho(choice));
        update_class_widgets();
    });
}

void cScreenBuildingSetup::choose_scholar()
{
    auto& building = active_building();
    const auto* grant = scholarship::of(building);
    if (!grant) return;
    if (grant->active()) {
        input_choice(grant->Pupil.Name + " still learns for " + std::to_string(grant->WeeksLeft) + (grant->WeeksLeft == 1 ? " week." : " weeks.") +
                     " If you end her scholarship, she leaves, and the " + std::to_string(grant->Paid) + " gold you have paid is lost.",
                     {"Let her learn", "End her scholarship"}, [this](int choice) {
            if (choice != 1) return;
            scholarship::end(active_building());
            init(false);
        });
        return;
    }
    if (const auto why_not = scholarship::why_not(building); !why_not.empty()) {
        push_notice(why_not, COLOR_WARNING);
        return;
    }
    std::vector<std::string> options;
    for (const auto& woman : scholarship::candidates(building)) options.push_back(scholarship::woman_text(woman) + ", " + scholarship::wish_text(woman));
    options.emplace_back("Nobody now");
    input_choice("For whom do you pay " + std::to_string(scholarship::FEE) + " gold a week? She learns for " + std::to_string(scholarship::WEEKS) +
                 " weeks, " + std::to_string(int(std::lround(scholarship::ALONE * scholarship::WEEKS))) + " points of skills alone or " +
                 std::to_string(int(std::lround(scholarship::TAUGHT * scholarship::WEEKS))) + " with a teacher who has a free place. "
                 "Then she moves into your arena, free, with a contract for a year. She stays longer if she has what she wants.", options, [this](int choice) {
        if (scholarship::give(active_building(), choice)) init(false);
    });
}

void cScreenBuildingSetup::update_residence_widgets()
{
    using namespace residence;
    const cBuilding& building = active_building();
    const cResidence* mine = residence::of(building);
    // nobody advertises a house, so it has something else in this place
    for (int id : {m_AdvertisingSlider_id, m_AdvertisingValue_id, m_AdvertisingResult_id}) HideWidget(id, mine != nullptr);
    for (int id : {m_ResidenceInfo_id, m_ResidenceBtn_id}) HideWidget(id, !mine);
    HideWidget(m_LetterBtn_id, !mine || !mine->has(STUDY));
    HideWidget(m_GrandFeastToggle_id, !mine || !mine->has(GREAT_HALL));
    HideWidget(m_MassToggle_id, !mine || !mine->has(CHAPEL));
    EditTextItem(mine ? "Residence" : building.type() == BuildingType::ARENA ? "Posters" : "Advertising", m_AdvertisingHeading_id);
    if (!mine) return;

    if (const auto* feasts = feasts::of(building)) SetCheckBox(m_GrandFeastToggle_id, feasts->grand());
    SetCheckBox(m_MassToggle_id, mine->masses());
    if (!mine->built()) {
        EditTextItem("Your house has room for three of the five positions and " + std::to_string(HOUSE_ROOMS) + " rooms. A residence has room "
                     "for four and " + std::to_string(ROOMS) + " rooms, and you can add wings to it.", m_ResidenceInfo_id);
    } else {
        const std::string built = wings(building);
        std::string text = "Room for four positions, for " + std::to_string(UPKEEP) + " gold a week. " +
                           (built.empty() ? std::string("It has no wings yet.") : "It has " + built + ".");
        if (const auto letter = g_Game->audiences().letter()) text += std::string(" You wrote to ") + audience::addressee(*letter) + ".";
        EditTextItem(text, m_ResidenceInfo_id);
    }
    const std::string cups = trophies::text();
    SetWidgetTooltip(m_ResidenceInfo_id, "Trophies of the arena", cups.empty() ?
                     "The cup of each big tournament your fighters win hangs here, and the weapon of each who ends her career." : cups);
    const bool complete = mine->built() && std::all_of(std::begin(ALL_WINGS), std::end(ALL_WINGS), [&](EWing wing) { return mine->has(wing); });
    GetButton(m_ResidenceBtn_id)->SetLabel(mine->built() ? "Add a wing" : "Rebuild", "b-house");
    DisableWidget(m_ResidenceBtn_id, complete);
    SetWidgetTooltip(m_ResidenceBtn_id, "Rebuild your house", complete ? "Your residence has every wing." :
                     mine->built() ? "Add a wing: a great hall, a study, a chapel, a garden with baths or a trophy hall." :
                     "Make it a residence for " + std::to_string(PRICE) + " gold, and " + std::to_string(UPKEEP) + " gold a week.");
}

void cScreenBuildingSetup::extend_house()
{
    using namespace residence;
    auto& building = active_building();
    if (!is_residence(building)) {
        input_choice("A residence costs " + std::to_string(PRICE) + " gold, and " + std::to_string(UPKEEP) + " gold a week from then on. "
                     "It has room for four positions and for " + std::to_string(ROOMS) + " rooms. Then you can add a great hall, "
                     "a study, a chapel, a garden with baths and a trophy hall. You cannot go back.", {"Rebuild your house", "Not now"}, [this](int choice) {
            if (choice != 0) return;
            auto& building = active_building();
            const std::string why_not = why_not_rebuild(building);
            if (rebuild(building)) push_message("You pay " + std::to_string(PRICE) + " gold. Your house is a residence now.", COLOR_POSITIVE);
            else push_message(why_not, COLOR_WARNING);
            init(false);
        });
        return;
    }
    std::vector<EWing> open;
    std::vector<std::string> options;
    for (EWing wing : ALL_WINGS) {
        if (residence::of(building)->has(wing)) continue;
        open.push_back(wing);
        options.push_back(std::string("A ") + data(wing).Name + " for " + std::to_string(data(wing).Price) + " gold");
    }
    options.emplace_back("Not now");
    input_choice("What do you add to your residence?", options, [this, open](int choice) {
        if (choice < 0 || choice >= (int)open.size()) return;
        const EWing wing = open[choice];
        const std::string name = data(wing).Name;
        input_choice("The " + name + " costs " + std::to_string(data(wing).Price) + " gold, once. " + data(wing).Effect,
                     {"Build it", "Not now"}, [this, wing, name](int answer) {
            if (answer != 0) return;
            auto& building = active_building();
            const std::string why_not = why_not_build(building, wing);
            if (residence::build(building, wing)) push_message("Your residence has a " + name + " now.", COLOR_POSITIVE);
            else push_message(why_not, COLOR_WARNING);
            init(false);
        });
    });
}

void cScreenBuildingSetup::write_letter()
{
    auto& audiences = g_Game->audiences();
    std::vector<audience::EGuest> kinds;
    std::vector<std::string> options;
    for (audience::EGuest kind : audience::LETTERS) {
        const std::string why_not = audiences.why_no_letter(kind);
        kinds.push_back(kind);
        options.push_back(std::string("To ") + audience::addressee(kind) + (why_not.empty() ? "" : " (" + why_not + ")"));
    }
    options.emplace_back("Not now");
    input_choice(household::scribe_finds_out() ? "Your scribe writes it for you. Your guest comes at the end of the week."
                                               : "It costs you an interaction. Your guest comes at the end of the week.",
                 options, [this, kinds](int choice) {
        if (choice < 0 || choice >= (int)kinds.size()) return;
        const std::string why_not = g_Game->audiences().why_no_letter(kinds[choice]);
        if (g_Game->audiences().write_letter(kinds[choice])) {
            push_message(std::string("Your letter goes to ") + audience::addressee(kinds[choice]) + ".", COLOR_POSITIVE);
        } else {
            push_message("You cannot write this letter now: " + why_not + ".", COLOR_WARNING);
        }
        init(false);
    });
}

void cScreenBuildingSetup::next_onboarding_target()
{
    auto& household = g_Game->household();
    // the other buildings in their order, and at last your house itself
    std::vector<const cBuilding*> targets;
    for (const auto& building : g_Game->buildings().buildings()) {
        if (building->type() != BuildingType::HOUSE && !building->lot().empty()) targets.push_back(building.get());
    }
    targets.push_back(nullptr);
    auto at = std::find(targets.begin(), targets.end(), household.after_onboarding());
    if (at == targets.end() || ++at == targets.end()) at = targets.begin();
    household.after_onboarding(*at);
    update_class_widgets();
}

void cScreenBuildingSetup::next_feast_guests()
{
    auto* feasts = feasts::of(active_building());
    if (!feasts) return;
    const auto everyone = feasts::everyone();
    const auto now = std::find(everyone.begin(), everyone.end(), feasts->open());
    // the next ones who would come; the nobility always would
    const std::size_t start = now == everyone.end() ? 0 : now - everyone.begin();
    for (std::size_t i = 1; i <= everyone.size(); ++i) {
        if (feasts->invite(everyone[(start + i) % everyone.size()])) break;
    }
    update_class_widgets();
}

void cScreenBuildingSetup::refit_rooms()
{
    auto& building = active_building();
    const int cost = establishment::refit_cost(building);
    if (establishment::refit_rooms(building)) {
        push_message("You pay " + std::to_string(cost) + " gold: the rooms of " + building.name() + " are " +
                     establishment::rooms_data(building.rooms_standard()).Name + " now.", COLOR_POSITIVE);
    } else {
        push_message(establishment::why_not_refit(building), COLOR_WARNING);
    }
    init(false);
}

void cScreenBuildingSetup::update_arena_widgets()
{
    using namespace arena;
    const cBuilding& building = active_building();
    const auto& business = *arena::of(building);
    EditTextItem(class_text(building), m_ClassInfo_id);
    std::string text = equipment_text(building);
    if (const int need = outfits::needed(building)) {
        text += "\nArmor for " + std::to_string(std::min(outfits::owned(building), need)) + " of the " + std::to_string(need) +
                (need == 1 ? " fighter who has" : " fighters who have") + " none.";
    }
    EditTextItem(text, m_EquipmentInfo_id);

    HideWidget(m_UpgradeClassBtn_id, business.Class == EClass::COLOSSEUM);
    const std::string why_not = why_not_upgrade(building);
    DisableWidget(m_UpgradeClassBtn_id, !why_not.empty());
    if (why_not.empty()) {
        const auto& next = class_data(static_cast<EClass>(static_cast<int>(business.Class) + 1));
        SetWidgetTooltip(m_UpgradeClassBtn_id, "Rise a class", std::string("A ") + next.Name + " for " + std::to_string(licence_price(building)) +
                         " gold, once. " + next.Description);
    } else {
        SetWidgetTooltip(m_UpgradeClassBtn_id, "Rise a class", why_not);
    }
    const auto who = static_cast<admirers::EWho>(business.Admirers);
    GetButton(m_AdmirersBtn_id)->SetLabel(who == admirers::ALL ? "Admirers: all" : who == admirers::ALL_BUT_BEST ? "Admirers: all but 1" : "Admirers: none", "girls");
    SetWidgetTooltip(m_AdmirersBtn_id, "The admirers of your fighters",
                     std::string("After her fight she meets them, and they go on to your brothel, your casino or your gangs. Now: ") + admirers::name(who) + ".");
    DisableWidget(m_ArenaEquipmentBtn_id, std::all_of(std::begin(ALL_EQUIPMENT), std::end(ALL_EQUIPMENT), [&](EEquipment e) { return business.has(e); }));
}

void cScreenBuildingSetup::choose_admirers()
{
    const auto* business = arena::of(active_building());
    if (!business) return;
    std::vector<std::string> options = {"Nobody", "All but my strongest", "All of them"};
    options.at(business->Admirers) += " (as now)";
    input_choice(admirers::question(active_building()), options, [this](int choice) {
        if (choice < admirers::NOBODY || choice >= admirers::NUM_WHO) return;
        if (auto* arena = arena::of(active_building())) arena->Admirers = choice;
        update_class_widgets();
    });
}

void cScreenBuildingSetup::equip_arena()
{
    using namespace arena;
    std::vector<EEquipment> open;
    std::vector<std::string> options;
    std::string question = "What do you buy for your arena?";
    for (EEquipment e : ALL_EQUIPMENT) {
        if (arena::of(active_building())->has(e)) continue;
        const auto& what = equipment_data(e);
        open.push_back(e);
        options.push_back(std::string(what.Name) + " for " + std::to_string(what.Price) + " gold");
        question += std::string("\n") + what.Name + ": " + what.Effect;
    }
    options.emplace_back("Not now");
    input_choice(question, options, [this, open](int choice) {
        if (choice < 0 || choice >= (int)open.size()) return;
        auto& building = active_building();
        const auto& what = equipment_data(open[choice]);
        const std::string why_not = why_not_buy(building, open[choice]);
        if (arena::buy(building, open[choice])) push_message("You buy for " + building.name() + ": " + what.Name + ". " + what.Effect, COLOR_POSITIVE);
        else push_message("You do not have the gold. " + why_not, COLOR_WARNING);
        init(false);
    });
}

void cScreenBuildingSetup::upgrade_class()
{
    auto& building = active_building();
    if (const auto* business = arena::of(building)) {
        const std::string why_not = arena::why_not_upgrade(building);
        if (arena::upgrade(building)) {
            const auto& data = arena::class_data(business->Class);
            push_message("You buy the licence: " + building.name() + " is a " + data.Name + " now. " + data.Description, COLOR_POSITIVE);
        } else {
            push_message(why_not, COLOR_WARNING);
        }
        init(false);
        return;
    }
    if (establishment::upgrade(building)) {
        const auto& data = establishment::class_data(building.brothel_class());
        push_message("You buy the licence: " + building.name() + " is a " + data.Name + " now. " + data.Description,
                     COLOR_POSITIVE);
    } else {
        push_message(establishment::why_not_upgrade(building), COLOR_WARNING);
    }
    init(false);
}

void cScreenBuildingSetup::downgrade_class()
{
    auto& building = active_building();
    const auto& lower = establishment::class_data(establishment::previous_class(building.brothel_class()));
    input_choice("Make " + building.name() + " a " + lower.Name + " again? The licence is lost: to rise again, "
                 "you buy it anew.", {"Step down", "Keep the class"}, [this](int choice) {
        if (choice == 0) establishment::downgrade(active_building());
        init(false);
    });
}

void cScreenBuildingSetup::buy_equipment(unsigned equipment)
{
    auto& building = active_building();
    const auto e = static_cast<establishment::EEquipment>(equipment);
    const auto& item = establishment::equipment_data(e);
    if (establishment::buy_equipment(building, e)) {
        push_message("You buy " + std::string(item.Name) + " for " + building.name() + ". " + item.Effect,
                     COLOR_POSITIVE);
    } else {
        push_message(establishment::why_not_buy(building, e), COLOR_WARNING);
    }
    init(false);
}

void cScreenBuildingSetup::buy_potions(int amount)
{
    buy_anti_preg_potions(active_building().m_AntiPreg, amount);
    init(false);
}

void cScreenBuildingSetup::buy_rooms()
{
    auto& building = active_building();
    if (!establishment::build_rooms(building))
    {
        push_message(establishment::why_not_build_rooms(building), COLOR_WARNING);
    }
    init(false);
}

void cScreenBuildingSetup::set_sex_type_allowed(SKILLS sex_type, bool is_forbidden)
{
    active_building().set_sex_type_allowed(sex_type, !is_forbidden);
}

std::shared_ptr<cInterfaceWindow> screens::cBuildingSetupScreenBase::create() {
    return std::make_shared<cScreenBuildingSetup>();
}
