/******************************************************************************
 *
 * Copyright (C) 2020 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at:
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 *****************************************************************************
 */
#include <fcntl.h>
#include <ft2build.h>
#include <fuzzer/FuzzedDataProvider.h>
#include <log/log.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <fstream>
#include <iostream>
#include <string>
#include FT_OUTLINE_H

#include "FontTestUtils.h"
#include "UnicodeUtils.h"
#include "minikin/FontCollection.h"
#include "minikin/Layout.h"
#include "minikin/LayoutCore.h"
#include "minikin/LayoutPieces.h"
#include "minikin/Measurement.h"
using namespace minikin;

LayoutPiece buildLayout(const std::string& text, const MinikinPaint& paint, bool isRtl,
                        StartHyphenEdit startHyphen_value, EndHyphenEdit endHyphen_value) {
    auto utf16 = utf8ToUtf16(text);
    return LayoutPiece(utf16, Range(0, utf16.size()), isRtl /* rtl */, paint, startHyphen_value,
                       endHyphen_value);
}

MinikinPaint buildPaint(const std::vector<std::string>& fonts, float em_size) {
    std::vector<std::shared_ptr<FontFamily>> families;
    for (const auto& fontPath : fonts) {
        families.push_back(buildFontFamily(fontPath));
    }
    auto fc = std::make_shared<FontCollection>(families);
    MinikinPaint paint(fc);
    paint.size = em_size;
    return paint;
}

int checkFuzzDataValidity(const std::string& font_path, int index = 0) {
    int fd = open(font_path.c_str(), O_RDONLY);
    if (fd == -1) {
        // std::cout<<"Open failed: %s\n", font_path.c_str();
        return 0;
    }
    struct stat st = {};
    if (fstat(fd, &st) != 0) {
        // std::cout<<"Open failed: %s\n", font_path.c_str();
        return 0;
    }
    auto mFontSize = st.st_size;
    auto mFontData = mmap(NULL, mFontSize, PROT_READ, MAP_SHARED, fd, 0);
    if (mFontData == nullptr) return 0;
    close(fd);
    FT_Library mFtLibrary;
    if (FT_Init_FreeType(&mFtLibrary)) {
        // std::cout<<"Failed to initialize FreeType\n";
        return 0;
    }

    FT_Face mFtFace;
    FT_Open_Args args;
    args.flags = FT_OPEN_MEMORY;
    args.memory_base = static_cast<const FT_Byte*>(mFontData);
    args.memory_size = mFontSize;
    if (FT_Open_Face(mFtLibrary, &args, index, &mFtFace)) {
        // std::cout<<"Failed to open FT_Face\n";
        return 0;
    }
    return 1;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    FuzzedDataProvider fdp(data, size);

    const int MAX_STR_LEN = 64;

    float extraAdvance = fdp.ConsumeFloatingPoint<float>();
    float em_size = fdp.ConsumeFloatingPoint<float>();
    bool isRtl = fdp.ConsumeBool();
    const std::vector<Bidi> Bidi_Values = {Bidi::DEFAULT_LTR, Bidi::DEFAULT_RTL, Bidi::LTR,
                                           Bidi::FORCE_LTR,   Bidi::RTL,         Bidi::FORCE_RTL};
    int bidi_index = fdp.ConsumeIntegralInRange(0, int(sizeof(Bidi_Values)));
    auto bidi_value = Bidi_Values[bidi_index];
    const std::vector<StartHyphenEdit> StartHyphenEdit_Values = {
            StartHyphenEdit::NO_EDIT, StartHyphenEdit::INSERT_HYPHEN, StartHyphenEdit::INSERT_ZWJ};
    int startHyphen_index = fdp.ConsumeIntegralInRange(0, int(sizeof(StartHyphenEdit_Values)));
    auto startHyphen_value = StartHyphenEdit_Values[startHyphen_index];
    const std::vector<EndHyphenEdit> EndHyphenEdit_Values = {
            EndHyphenEdit::NO_EDIT,
            EndHyphenEdit::REPLACE_WITH_HYPHEN,
            EndHyphenEdit::INSERT_HYPHEN,
            EndHyphenEdit::INSERT_ARMENIAN_HYPHEN,
            EndHyphenEdit::INSERT_MAQAF,
            EndHyphenEdit::INSERT_UCAS_HYPHEN,
            EndHyphenEdit::INSERT_ZWJ_AND_HYPHEN,
    };
    int endHyphen_index = fdp.ConsumeIntegralInRange(0, int(sizeof(EndHyphenEdit_Values)));
    auto endHyphen_value = EndHyphenEdit_Values[endHyphen_index];
    std::string text = fdp.ConsumeRandomLengthString(MAX_STR_LEN);
    auto layoutText = utf8ToUtf16(fdp.ConsumeRandomLengthString(MAX_STR_LEN));
    Range range(0, layoutText.size());
    std::ofstream fontFile;

    std::string font_file_name = "sample_font.ttf";
    std::string font_file_path = getTestFontPath(font_file_name);
    fontFile.open(font_file_path);
    fontFile << data;
    fontFile.close();
    if (checkFuzzDataValidity(font_file_path) == 0) return 0;
    std::vector<std::string> font = {font_file_name};
    // std::vector<std::string> font = { "data/LayoutTestFont.ttf" };
    auto paint = buildPaint(font, em_size);

    Layout layout(layoutText, range, Bidi_Values[bidi_index], paint, startHyphen_value,
                  EndHyphenEdit_Values[endHyphen_index]);
    size_t start = sizeof(layout);
    auto layoutPiece = buildLayout(text, paint, isRtl, startHyphen_value, endHyphen_value);
    layout.appendLayout(layoutPiece, start, extraAdvance);

    return 0;
}
