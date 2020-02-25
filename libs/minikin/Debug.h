/*
 * Copyright (C) 2018 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef MINIKIN_DEBUG_H
#define MINIKIN_DEBUG_H

#include <string>
#include <vector>

#include "MinikinInternal.h"

namespace minikin {

inline uint16_t readU16(const uint8_t* data, size_t offset) {
    return data[offset] << 8 | data[offset + 1];
}

std::string getFontName(const Font& font) {
    HbBlob nameTable(font.baseFont(), MinikinFont::MakeTag('n', 'a', 'm', 'e'));
    if (nameTable.get() == nullptr) {
        return "[ UNKNOWN ]";
    }
    const uint8_t* p = nameTable.get();
    uint16_t numRecord = readU16(p, 2);
    uint16_t stringOffset = readU16(p, 4);
    for (size_t i = 0; i < numRecord; ++i) {
        uint16_t plt = readU16(p, 6 + 12 * i);
        uint16_t enc = readU16(p, 6 + 12 * i + 2);
        uint16_t lng = readU16(p, 6 + 12 * i + 4);
        uint16_t name = readU16(p, 6 + 12 * i + 6);
        if (!(plt == 3 && enc == 1 && name == 1 && lng == 0x0409)) {
            continue;
        }
        uint16_t length = readU16(p, 6 + 12 * i + 8);
        uint16_t offset = readU16(p, 6 + 12 * i + 10);

        std::vector<uint8_t> buffer;
        for (int j = 0; j < length; j += 2) {
            uint16_t c = readU16(p, stringOffset + offset + j);
            if (c < 0x00080) {
                buffer.push_back(c & 0xFF);
            } else if (c < 0x00800) {
                buffer.push_back(0xC0 + ((c >> 6) & 0x1F));
                buffer.push_back(0x80 + (c & 0x3F));
            } else {
                buffer.push_back(0xE0 + ((c >> 12) & 0x0F));
                buffer.push_back(0x80 + ((c >> 6) & 0x3F));
                buffer.push_back(0x80 + (c & 0x3F));
            }
        }
        return std::string(buffer.begin(), buffer.end());
    }
    return "[ NOT FOUND ]";
}

}  // namespace minikin

#endif  // MINIKIN_DEBUG_H
