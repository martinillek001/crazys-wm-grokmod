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
#ifndef WM_RMLSCREENPARTS_H
#define WM_RMLSCREENPARTS_H

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>
#include <RmlUi/Core/DataModelHandle.h>
#include "cGirlSheet.h"

/// What the screens that are RmlUi documents have in common: small labels, values with a bar, and their texts.
namespace screen_parts {
    // from here on a value is good, or at least not bad
    constexpr int GOOD = 60;
    constexpr int FAIR = 25;
    constexpr int NUM_FACES = 6;        // colours of .face in screen.rcss

    /// A small label; `tone` is a class of .chip in screen.rcss.
    struct sChip { Rml::String text, tone, tip; };
    /// A value from 0 to 100 with a bar.
    struct sStat { Rml::String label; int value = 0; Rml::String tone; };

    /// Makes both known to the document, and lists of them. Before they are bound or used in another struct.
    inline void register_parts(Rml::DataModelConstructor& model) {
        if(auto chip = model.RegisterStruct<sChip>()) {
            chip.RegisterMember("text", &sChip::text);
            chip.RegisterMember("tone", &sChip::tone);
            chip.RegisterMember("tip", &sChip::tip);
        }
        model.RegisterArray<std::vector<sChip>>();
        if(auto stat = model.RegisterStruct<sStat>()) {
            stat.RegisterMember("label", &sStat::label);
            stat.RegisterMember("value", &sStat::value);
            stat.RegisterMember("tone", &sStat::tone);
        }
        model.RegisterArray<std::vector<sStat>>();
    }

    inline const char* tone(int value) { return value >= GOOD ? "good" : value >= FAIR ? "warn" : "bad"; }

    inline std::string lower(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        return text;
    }

    /// "Aria Lune" -> "AL"
    inline std::string initials(const std::string& name) {
        std::string first, last;
        for(std::size_t i = 0; i < name.size();) {
            // a letter may take more than one byte
            std::size_t length = 1;
            while(i + length < name.size() && (static_cast<unsigned char>(name[i + length]) & 0xC0) == 0x80) ++length;
            if(name[i] != ' ' && (i == 0 || name[i - 1] == ' ')) (first.empty() ? first : last) = name.substr(i, length);
            i += length;
        }
        return first + last;
    }

    inline std::string count(int number, const std::string& one, const std::string& many) {
        return std::to_string(number) + " " + (number == 1 ? one : many);
    }

    /// The classes of a value and of a small label of a sheet, see cGirlSheet.h.
    inline const char* tone_class(ESheetTone tone) {
        switch(tone) {
            case ESheetTone::GOOD:    return "text-good";
            case ESheetTone::WARNING: return "text-warn";
            case ESheetTone::DANGER:  return "text-bad";
            case ESheetTone::BRASS:   return "brass";
            case ESheetTone::MUTED:   return "text-none";
            default:                  return "";
        }
    }
    inline const char* chip_class(ESheetTone tone) {
        switch(tone) {
            case ESheetTone::WARNING: return "warn";
            case ESheetTone::DANGER:  return "bad";
            case ESheetTone::INFO:    return "info";
            case ESheetTone::BRASS:   return "worn";
            default:                  return "";
        }
    }

    /// "1 250": easier to read than without the gap.
    inline std::string gold_text(int gold) {
        std::string text = std::to_string(std::abs(gold));
        for(int i = int(text.size()) - 3; i > 0; i -= 3) text.insert(i, " ");
        return (gold < 0 ? "\xE2\x88\x92" : "") + text;
    }

    /// The colour of a number of free rooms.
    inline const char* room_tone(int free) { return free <= 0 ? "text-bad" : free <= 2 ? "text-warn" : "text-good"; }

    inline std::string icon_file(const std::string& icon) { return "../../Themes/Default/KitIcons/" + icon + "@2x.png"; }
}

#endif
