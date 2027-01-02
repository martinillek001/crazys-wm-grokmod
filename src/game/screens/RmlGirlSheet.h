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
#ifndef WM_RMLGIRLSHEET_H
#define WM_RMLGIRLSHEET_H

#include <cmath>
#include "RmlScreenParts.h"

/// The sheet of a girl (cGirlSheet.h) in an RmlUi document; sheet.rcss is its look.
namespace screen_parts {
    /// A line of her sheet, see sSheetRow.
    struct sEntry {
        Rml::String kind, label, value, grade, tone, tip, change, change_tone;      ///< `change`: since last week, or empty
        int percent = 0, cap = -1;
    };
    struct sSection {
        Rml::String title, text, note;
        int columns = 1;
        std::vector<sChip> chips;
        std::vector<sEntry> entries;
    };
    /// A line beside her sheet: what it costs, for example.
    struct sFact { Rml::String label, value, tone; };
    /// Where she can go. `full`: not there, now.
    struct sPlace {
        Rml::String name, icon, free, tone;
        bool on = false, full = false;
    };

    /// After register_parts.
    inline void register_sheet(Rml::DataModelConstructor& model) {
        if(auto entry = model.RegisterStruct<sEntry>()) {
            entry.RegisterMember("kind", &sEntry::kind);
            entry.RegisterMember("label", &sEntry::label);
            entry.RegisterMember("value", &sEntry::value);
            entry.RegisterMember("grade", &sEntry::grade);
            entry.RegisterMember("tone", &sEntry::tone);
            entry.RegisterMember("tip", &sEntry::tip);
            entry.RegisterMember("change", &sEntry::change);
            entry.RegisterMember("change_tone", &sEntry::change_tone);
            entry.RegisterMember("percent", &sEntry::percent);
            entry.RegisterMember("cap", &sEntry::cap);
        }
        model.RegisterArray<std::vector<sEntry>>();
        if(auto section = model.RegisterStruct<sSection>()) {
            section.RegisterMember("title", &sSection::title);
            section.RegisterMember("text", &sSection::text);
            section.RegisterMember("note", &sSection::note);
            section.RegisterMember("columns", &sSection::columns);
            section.RegisterMember("chips", &sSection::chips);
            section.RegisterMember("entries", &sSection::entries);
        }
        model.RegisterArray<std::vector<sSection>>();
        if(auto place = model.RegisterStruct<sPlace>()) {
            place.RegisterMember("name", &sPlace::name);
            place.RegisterMember("icon", &sPlace::icon);
            place.RegisterMember("free", &sPlace::free);
            place.RegisterMember("tone", &sPlace::tone);
            place.RegisterMember("on", &sPlace::on);
            place.RegisterMember("full", &sPlace::full);
        }
        model.RegisterArray<std::vector<sPlace>>();
        if(auto fact = model.RegisterStruct<sFact>()) {
            fact.RegisterMember("label", &sFact::label);
            fact.RegisterMember("value", &sFact::value);
            fact.RegisterMember("tone", &sFact::tone);
        }
        model.RegisterArray<std::vector<sFact>>();
    }

    inline const char* kind_name(sSheetRow::EKind kind) {
        switch(kind) {
            case sSheetRow::BAR:   return "bar";
            case sSheetRow::GRADE: return "grade";
            case sSheetRow::TEXT:  return "text";
            case sSheetRow::FACT:  break;
        }
        return "fact";
    }

    /// What the document shows of a page.
    inline std::vector<sSection> sheet_sections(const sSheetPage& page) {
        std::vector<sSection> sections;
        for(const auto& part : page.sections) {
            sSection section{part.title, part.text, part.note, part.columns};
            for(const auto& chip : part.chips) section.chips.push_back({chip.label, chip_class(chip.tone), chip.tooltip});
            for(const auto& row : part.rows) {
                sEntry entry{kind_name(row.kind), row.label, row.value, row.grade, tone_class(row.tone), row.tooltip};
                entry.percent = int(std::lround(100 * std::clamp(row.fraction, 0.f, 1.f)));
                if(row.cap >= 0 && row.cap < 1) entry.cap = int(std::lround(100 * row.cap));
                if(row.change != 0) {
                    entry.change = (row.change > 0 ? "+" : "\xE2\x88\x92") + std::to_string(std::abs(row.change));
                    entry.change_tone = (row.change > 0) != row.rising_is_bad ? "text-good" : "text-bad";
                }
                section.entries.push_back(std::move(entry));
            }
            sections.push_back(std::move(section));
        }
        return sections;
    }
}

#endif
