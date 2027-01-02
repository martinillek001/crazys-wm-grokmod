/*
 * Copyright 2026, The Pink Petal Development Team.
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

#include "cItemCard.h"
#include <algorithm>
#include <array>
#include "IGame.h"
#include "TownDemand.h"
#include "cInventory.h"
#include "Inventory.h"
#include "character/sGirl.h"
#include "character/sAttribute.h"
#include "traits/ITraitsManager.h"
#include "traits/ITraitSpec.h"
#include "traits/ITraitsCollection.h"

namespace {
    const char* const ARROW = " \xE2\x86\x92 ";       // " -> "

    std::string signed_number(int value) {
        return value > 0 ? "+" + std::to_string(value) : "\xE2\x88\x92" + std::to_string(-value);
    }

    /// Stats where more is not simply better or worse.
    bool neutral_stat(STATS stat) {
        switch (stat) {
            case STAT_AGE: case STAT_LIBIDO: case STAT_LUST: case STAT_MORALITY: case STAT_REFINEMENT:
            case STAT_DIGNITY: case STAT_LACTATION: case STAT_SPIRIT:
                return true;
            default:
                return false;
        }
    }
    bool rising_is_bad(STATS stat) { return stat == STAT_TIREDNESS || stat == STAT_PCFEAR; }

    ESheetTone tone_of(int delta, bool neutral, bool bad_when_rising) {
        if (delta == 0 || neutral) return ESheetTone::NEUTRAL;
        return (delta > 0) != bad_when_rising ? ESheetTone::GOOD : ESheetTone::DANGER;
    }

    std::string rarity_name(Item_Rarity rarity) {
        switch (rarity) {
            case Item_Rarity::COMMON:         return "Common";
            case Item_Rarity::SHOP50:         return "Shop, often";
            case Item_Rarity::SHOP25:         return "Shop, sometimes";
            case Item_Rarity::SHOP05:         return "Shop, rare";
            case Item_Rarity::CATACOMB15:     return "Catacombs";
            case Item_Rarity::CATACOMB05:     return "Catacombs, rare";
            case Item_Rarity::CATACOMB01:     return "Catacombs, very rare";
            case Item_Rarity::SCRIPTONLY:     return "Special";
            case Item_Rarity::SCRIPTORREWARD: return "Reward";
            default:                          return "";
        }
    }

    std::string trait_description(const std::string& name) {
        if (const auto* spec = g_Game->traits().lookup(name.c_str())) return spec->desc();
        return {};
    }

    /// How the traits that an item gives or takes would change her stats and skills, and which traits do it.
    struct sTraitChanges {
        std::array<int, NUM_STATS> stats{};
        std::array<int, NUM_SKILLS> skills{};
        std::array<std::string, NUM_STATS> stat_sources;
        std::array<std::string, NUM_SKILLS> skill_sources;
    };
    void add_source(std::string& sources, int amount, const std::string& trait) {
        sources += (sources.empty() ? "" : ", ") + signed_number(amount) + " from " + trait;
    }
    sTraitChanges trait_changes(const sInventoryItem& item, const sGirl& girl) {
        sTraitChanges changes;
        for (const auto& effect : item.m_Effects) {
            if (effect.m_Affects != sEffect::Trait || item.repeats_effect(effect) || item.chance_of(effect) < 100) continue;
            const ITraitSpec* spec = g_Game->traits().lookup(effect.m_Trait.c_str());
            if (!spec) continue;
            const bool has = girl.has_active_trait(effect.m_Trait.c_str());
            int sign = 0;
            if (effect.m_Amount == 1 && !has) sign = 1;
            else if (effect.m_Amount != 1 && has) sign = -1;
            if (sign == 0) continue;
            // the trait's own effects, as the traits screen shows them
            auto collection = g_Game->traits().create_collection();
            collection->add_permanent_trait(spec);
            collection->update();
            for (int stat = 0; stat < NUM_STATS; ++stat) {
                int amount = sign * collection->stat_effects()[stat];
                if (amount == 0) continue;
                changes.stats[stat] += amount;
                add_source(changes.stat_sources[stat], amount, effect.m_Trait);
            }
            for (int skill = 0; skill < NUM_SKILLS; ++skill) {
                int amount = sign * collection->skill_effects()[skill];
                if (amount == 0) continue;
                changes.skills[skill] += amount;
                add_source(changes.skill_sources[skill], amount, effect.m_Trait);
            }
        }
        return changes;
    }

    bool consumed(const sInventoryItem& item) {
        return item.m_Type == sInventoryItem::Food || item.m_Type == sInventoryItem::Makeup;
    }
}

std::string attribute_label(const sAttribute& attribute) {
    return attribute.Name.rfind("PC", 0) == 0 ? attribute.Name.substr(2) : attribute.Name;
}

std::string item_type_name(int type) {
    switch (type) {
        case sInventoryItem::Ring:        return "Ring";
        case sInventoryItem::Dress:       return "Dress";
        case sInventoryItem::Shoes:       return "Shoes";
        case sInventoryItem::Food:        return "Consumable";
        case sInventoryItem::Necklace:    return "Necklace";
        case sInventoryItem::Weapon:      return "Large weapon";
        case sInventoryItem::Makeup:      return "Makeup";
        case sInventoryItem::Armor:       return "Armor";
        case sInventoryItem::Misc:        return "Misc";
        case sInventoryItem::Armband:     return "Armband";
        case sInventoryItem::SmWeapon:    return "Small weapon";
        case sInventoryItem::Underwear:   return "Underwear";
        case sInventoryItem::Hat:         return "Hat";
        case sInventoryItem::Helmet:      return "Helmet";
        case sInventoryItem::Glasses:     return "Glasses";
        case sInventoryItem::Swimsuit:    return "Swimsuit";
        case sInventoryItem::Combatshoes: return "Combat shoes";
        case sInventoryItem::Shield:      return "Shield";
        default:                          return "Item";
    }
}

sGirlSheet build_item_card(const sItemCardContext& context) {
    sGirlSheet sheet;
    if (!context.item) return sheet;
    const sInventoryItem& item = *context.item;
    const sGirl* girl = context.girl;
    const bool use_up = consumed(item);
    const bool misc = item.m_Type == sInventoryItem::Misc;
    const int worn = (girl && context.girl_has_it) ? girl->inventory().num_equipped(&item) : 0;
    const std::string name = girl ? girl->FirstName() : std::string{};

    sSheetPage page;
    page.name = item.m_Name;

    // what it is and what it costs
    sSheetSection facts;
    facts.columns = 2;
    facts.chips.push_back({item_type_name(item.m_Type), ESheetTone::MUTED, ""});
    std::string rarity = rarity_name(item.m_Rarity);
    if (!rarity.empty()) facts.chips.push_back({rarity, ESheetTone::INFO, "Where it can be found."});
    if (worn > 0) {
        facts.chips.push_back({worn > 1 ? "Worn \xC3\x97" + std::to_string(worn) : "Worn", ESheetTone::BRASS,
                               name + " has it on."});
    }
    if (use_up) facts.chips.push_back({"Used up", ESheetTone::WARNING, "It is gone once she uses it."});
    if (item.m_Special == sInventoryItem::Temporary) {
        facts.chips.push_back({"Wears off", ESheetTone::WARNING, "Its effect on stats and skills does not last."});
    }

    sSheetRow price;
    price.label = "Price";
    price.value = std::to_string(item.m_Cost) + " gold";
    facts.rows.push_back(price);
    sSheetRow sell;
    sell.label = "Sells for";
    const auto kind = town_demand::kind_of(item);
    sell.value = std::to_string(int(g_Game->town_demand().offer(item))) + " gold";
    if (g_Game->town_demand().sated(kind)) {
        sell.tone = ESheetTone::WARNING;
        sell.tooltip = std::string("The town has bought a lot this week (") + town_demand::name(kind) +
                       "), so it pays less for more. Next week it pays in full again.";
    }
    facts.rows.push_back(sell);
    if (!context.count_label.empty()) {
        sSheetRow count;
        count.label = context.count_label;
        count.value = context.count_value;
        facts.rows.push_back(count);
    }
    if (item.m_Badness > 0) {
        sSheetRow badness;
        badness.label = "Badness";
        badness.value = std::to_string(item.m_Badness);
        badness.tone = item.m_Badness >= 20 ? ESheetTone::DANGER : ESheetTone::NEUTRAL;
        badness.tooltip = "How much girls dislike it. From 20 up, getting it does not make a girl happier, and she "
                          "is glad to give it back.";
        facts.rows.push_back(badness);
    }
    page.sections.push_back(std::move(facts));

    // what it does, for her if there is a girl: before and after
    sSheetSection effects;
    effects.icon = "bolt";
    if (!girl || misc) {
        effects.title = "Effects";
    } else if (worn > 0) {
        effects.title = name + " wears it";
    } else if (use_up) {
        effects.title = "If " + name + " uses it";
    } else {
        effects.title = "If " + name + " puts it on";
    }
    // without the item for a girl who wears it, with it for a girl who would put it on
    const bool preview = girl && !misc && worn == 0;
    sTraitChanges traits;
    if (preview) traits = trait_changes(item, *girl);
    std::array<bool, NUM_STATS> stat_shown{};
    std::array<bool, NUM_SKILLS> skill_shown{};
    // a row for a stat or skill: her value now and after, with what the item and its traits add
    auto preview_row = [&](sSheetRow& row, const sAttribute& info, int now, int from_item, int from_traits,
                           const std::string& sources) {
        int after = std::clamp(now + from_item + from_traits, info.Min, info.Max);
        row.value = std::to_string(now) + ARROW + std::to_string(after);
        std::string why = from_item != 0 ? signed_number(from_item) + " from the item" : std::string{};
        if (!sources.empty()) why += (why.empty() ? "" : ", ") + sources;
        row.tooltip = attribute_label(info) + ": " + why + (after != now + from_item + from_traits ?
                      ". " + std::to_string(after) + " is as far as it goes." : ".");
    };
    for (const auto& effect : item.m_Effects) {
        if (item.repeats_effect(effect)) continue;
        sSheetRow row;
        int delta = effect.m_Amount;
        switch (effect.m_Affects) {
            case sEffect::Stat:
            case sEffect::Skill: {
                const bool is_stat = effect.m_Affects == sEffect::Stat;
                const sAttribute& info = is_stat ? get_all_stats()[effect.m_EffectID] : get_all_skills()[effect.m_EffectID];
                row.label = attribute_label(info);
                const bool neutral = is_stat && neutral_stat((STATS)effect.m_EffectID);
                const bool bad = is_stat && rising_is_bad((STATS)effect.m_EffectID);
                row.tone = tone_of(delta, neutral, bad);
                if (girl && !misc) {
                    int now = is_stat ? girl->get_stat((STATS)effect.m_EffectID) : girl->get_skill(effect.m_EffectID);
                    if (preview) {
                        int id = effect.m_EffectID;
                        int from_traits = 0;
                        std::string sources;
                        // a stat or skill that several effects change: the traits count once
                        bool& shown = is_stat ? stat_shown[id] : skill_shown[id];
                        if (!shown) {
                            from_traits = is_stat ? traits.stats[id] : traits.skills[id];
                            sources = is_stat ? traits.stat_sources[id] : traits.skill_sources[id];
                            shown = true;
                        }
                        preview_row(row, info, now, delta, from_traits, sources);
                        row.tone = tone_of(delta + from_traits, neutral, bad);
                    } else {
                        row.value = signed_number(delta) + "  \xC2\xB7  now " + std::to_string(now);
                        row.tooltip = "The item adds " + signed_number(delta) + " " + attribute_label(info) + ".";
                        if (std::any_of(item.m_Effects.begin(), item.m_Effects.end(),
                                        [](const sEffect& e) { return e.m_Affects == sEffect::Trait; })) {
                            row.tooltip += " The traits it gives may add more.";
                        }
                    }
                } else {
                    row.value = signed_number(delta);
                }
                break;
            }
            case sEffect::Enjoy:
                row.label = std::string("Enjoys ") + get_activity_name((EActivity)effect.m_EffectID);
                row.value = signed_number(delta);
                row.tone = tone_of(delta, false, false);
                break;
            case sEffect::Trait:
                if (effect.m_Amount == 1) {
                    row.label = "Gains trait";
                    row.tone = ESheetTone::INFO;
                } else if (effect.m_Amount == 0) {
                    row.label = "Loses trait";
                    row.tone = ESheetTone::INFO;
                } else {
                    row.label = "Blocks trait";
                    row.tone = ESheetTone::INFO;
                }
                row.value = effect.m_Trait;
                if (effect.m_Duration > 0) row.value += " (" + std::to_string(effect.m_Duration) + " weeks)";
                row.tooltip = trait_description(effect.m_Trait);
                if (girl && effect.m_Amount == 1 && worn == 0 && girl->has_active_trait(effect.m_Trait.c_str())) {
                    row.tooltip = name + " already has it. " + row.tooltip;
                }
                break;
            case sEffect::GirlStatus:
                row.label = effect.m_Amount >= 1 ? "Makes her" : "Cures";
                row.value = get_status_name((STATUS)effect.m_EffectID);
                row.tone = effect.m_Amount >= 1 ? ESheetTone::WARNING : ESheetTone::GOOD;
                break;
            case sEffect::Nothing:
                continue;
        }
        if (const int chance = item.chance_of(effect); chance < 100) row.value += "  (" + std::to_string(chance) + "%)";
        effects.rows.push_back(std::move(row));
    }
    if (preview) {
        for (int stat = 0; stat < NUM_STATS; ++stat) {
            if (stat_shown[stat] || traits.stats[stat] == 0) continue;
            const sAttribute& info = get_all_stats()[stat];
            sSheetRow row;
            row.label = attribute_label(info);
            preview_row(row, info, girl->get_stat((STATS)stat), 0, traits.stats[stat], traits.stat_sources[stat]);
            row.tone = tone_of(traits.stats[stat], neutral_stat((STATS)stat), rising_is_bad((STATS)stat));
            effects.rows.push_back(std::move(row));
        }
        for (int skill = 0; skill < NUM_SKILLS; ++skill) {
            if (skill_shown[skill] || traits.skills[skill] == 0) continue;
            const sAttribute& info = get_all_skills()[skill];
            sSheetRow row;
            row.label = attribute_label(info);
            preview_row(row, info, girl->get_skill(skill), 0, traits.skills[skill], traits.skill_sources[skill]);
            row.tone = tone_of(traits.skills[skill], false, false);
            effects.rows.push_back(std::move(row));
        }
    }
    if (effects.rows.size() > 8) effects.columns = 2;
    std::vector<std::string> notes;
    if (girl && !misc && preview) notes.push_back("Her values now, and after; with what the traits it gives add.");
    if (misc) notes.push_back("Misc items cannot be put on.");
    if (std::any_of(item.m_Effects.begin(), item.m_Effects.end(), [&](const sEffect& e) { return item.chance_of(e) < 100; })) {
        notes.push_back("A percentage is the chance that it works.");
    }
    if (effects.rows.empty()) notes.push_back("It changes nothing about her.");
    for (const auto& note : notes) effects.note += (effects.note.empty() ? "" : " ") + note;
    page.sections.push_back(std::move(effects));

    // giving it to her
    if (girl && !context.girl_has_it) {
        sSheetSection gift;
        gift.title = "Giving it to " + name;
        gift.icon = "give-item";
        gift.columns = 2;
        if (item.m_Badness < 20) {
            int happiness = g_Game->inventory_manager().HappinessFromItem(&item);
            gift.rows.push_back(sSheetRow{sSheetRow::FACT, "Happiness", signed_number(happiness), "", 0, false, 0.f,
                                          -1.f, ESheetTone::GOOD, ""});
            gift.rows.push_back(sSheetRow{sSheetRow::FACT, "Love", signed_number(happiness + 1), "", 0, false, 0.f,
                                          -1.f, ESheetTone::GOOD, ""});
            gift.rows.push_back(sSheetRow{sSheetRow::FACT, "Fear", signed_number(-1), "", 0, false, 0.f, -1.f,
                                          ESheetTone::GOOD, ""});
            if (!girl->m_ObedienceTracker.Rewarded) {
                gift.rows.push_back(sSheetRow{sSheetRow::FACT, "Obedience", signed_number(item.m_Cost >= 100 ? 2 : 1),
                                              "", 0, false, 0.f, -1.f, ESheetTone::GOOD,
                                              "Only for her first good gift of the week."});
                gift.note = "Obedience only for her first good gift of the week.";
            } else {
                gift.note = "No obedience: she already had a good gift this week.";
            }
        } else {
            gift.text = name + " dislikes it: getting it does not make her happier.";
        }
        if (context.auto_use && !misc) {
            gift.note += std::string(gift.note.empty() ? "" : " ") + (use_up ? "She uses it right away (Auto Use)."
                                                                             : "She puts it on right away (Auto Use).");
        }
        page.sections.push_back(std::move(gift));
    }

    // taking it back from her
    if (girl && context.girl_has_it && context.other_side_takes) {
        sSheetSection take;
        take.title = "Taking it from " + name;
        take.icon = "give-item";
        take.columns = 2;
        if (item.m_Badness >= 20) {
            take.rows.push_back(sSheetRow{sSheetRow::FACT, "Happiness", signed_number(5), "", 0, false, 0.f, -1.f,
                                          ESheetTone::GOOD, "She is glad to be rid of it."});
        } else {
            int happiness = g_Game->inventory_manager().HappinessFromItem(&item);
            take.rows.push_back(sSheetRow{sSheetRow::FACT, "Happiness", signed_number(-happiness), "", 0, false, 0.f,
                                          -1.f, ESheetTone::DANGER, "She is sad to see it go."});
        }
        if (worn > 0) take.note = "She takes it off first.";
        page.sections.push_back(std::move(take));
    }

    if (!item.m_Desc.empty()) {
        sSheetSection desc;
        desc.title = "Description";
        desc.icon = "info";
        desc.text = item.m_Desc;
        page.sections.push_back(std::move(desc));
    }

    sheet.pages.push_back(std::move(page));
    return sheet;
}
