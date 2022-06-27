/******************************************************************************
 *
 * Copyright (C) 2022 The Android Open Source Project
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
#include <fuzzer/FuzzedDataProvider.h>
#include <sys/stat.h>

#include <fstream>
#include <iostream>
#include <string>

#include "BufferUtils.h"
#include "FontTestUtils.h"
#include "FreeTypeMinikinFontForTest.h"
#include "Locale.h"
#include "LocaleListCache.h"
#include "MinikinInternal.h"
#include "UnicodeUtils.h"
#include "minikin/FontCollection.h"
#include "minikin/FontFamily.h"
#include "minikin/FontFileParser.h"
#include "minikin/LocaleList.h"

using namespace minikin;

constexpr FontStyle::Weight Weights[] = {FontStyle::Weight::THIN,   FontStyle::Weight::EXTRA_LIGHT,
                                         FontStyle::Weight::LIGHT,  FontStyle::Weight::NORMAL,
                                         FontStyle::Weight::MEDIUM, FontStyle::Weight::SEMI_BOLD,
                                         FontStyle::Weight::BOLD,   FontStyle::Weight::EXTRA_BOLD,
                                         FontStyle::Weight::BLACK,  FontStyle::Weight::EXTRA_BLACK};
constexpr FontStyle::Slant Slants[] = {FontStyle::Slant::ITALIC, FontStyle::Slant::UPRIGHT};
constexpr FamilyVariant FamilyVariants[] = {FamilyVariant::DEFAULT, FamilyVariant::COMPACT,
                                            FamilyVariant::ELEGANT};

std::vector<uint8_t> writeToBuffer(const std::vector<std::shared_ptr<FontCollection>>& collections,
                                   const std::shared_ptr<FontCollection>& collection) {
    BufferWriter fakeWriter(nullptr);
    collection->writeVector<writeFreeTypeMinikinFontForTest>(&fakeWriter, collections);
    std::vector<uint8_t> buffer(fakeWriter.size());
    BufferWriter writer(buffer.data());
    collection->writeVector<writeFreeTypeMinikinFontForTest>(&writer, collections);
    return buffer;
}

void write_to_file(const uint8_t* ptr, size_t len, std::string& file_path) {
    std::ofstream fontFile;
    fontFile.open(file_path.c_str(), std::ios::out | std::ios ::binary);
    for (int i = 0; i < len; i++) {
        fontFile.put(ptr[i]);
    }
    fontFile.close();
}

int checkFuzzDataValidity(const std::string& font_path, int index = 0) {
    int fd = open(font_path.c_str(), O_RDONLY);
    if (fd == -1) {
        return 0;
    }
    struct stat st = {};
    if (fstat(fd, &st) != 0) {
        return 0;
    }
    auto mFontSize = st.st_size;
    auto mFontData = mmap(NULL, mFontSize, PROT_READ, MAP_SHARED, fd, 0);
    if (mFontData == nullptr) {
        return 0;
    }
    close(fd);
    FT_Library mFtLibrary;
    if (FT_Init_FreeType(&mFtLibrary)) {
        return 0;
    }

    FT_Face mFtFace;
    FT_Open_Args args;
    args.flags = FT_OPEN_MEMORY;
    args.memory_base = static_cast<const FT_Byte*>(mFontData);
    args.memory_size = mFontSize;
    if (FT_Open_Face(mFtLibrary, &args, index, &mFtFace)) {
        return 0;
    }
    return 1;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    FuzzedDataProvider fdp(data, size);
    std::string font_data_dir_path = getTestFontPath("");
    mkdir(font_data_dir_path.c_str(), 0777);
    std::string font_file_name = "sample_font.ttf";
    std::string font_file_path = getTestFontPath(font_file_name);
    write_to_file(data, size, font_file_path);

    if (checkFuzzDataValidity(font_file_path) == 0) {
        return 0;
    }

    std::shared_ptr<FontFamily> family = buildFontFamily(font_file_name);
    std::vector<std::shared_ptr<FontFamily>> families = {family};
    std::shared_ptr<FontCollection> collection(new FontCollection(families));

    auto text = fdp.ConsumeRandomLengthString();
    const FontStyle style = FontStyle(fdp.PickValueInArray(Weights), fdp.PickValueInArray(Slants));
    uint32_t localeListId = fdp.ConsumeIntegral<uint32_t>();
    FamilyVariant familyVariant = fdp.PickValueInArray(FamilyVariants);

    std::vector<minikin::FontCollection::Run> runs =
            collection->itemize(utf8ToUtf16(text), style, localeListId, familyVariant);

    for (auto& run : runs) collection->getBestFont(utf8ToUtf16(text), run, style);

    float value = fdp.ConsumeFloatingPoint<float>();
    const std::unordered_set<minikin::AxisTag>& tagSet = collection->getSupportedTags();

    if (tagSet.size() != 0) {
        for (const auto& tag : tagSet) {
            std::vector<FontVariation> variations = {FontVariation(tag, value)};
            collection->createCollectionWithVariation(variations);
        }
    }

    uint32_t baseCodepoint = fdp.ConsumeIntegral<uint32_t>();
    uint32_t variationSelector = fdp.ConsumeIntegral<uint32_t>();
    collection->hasVariationSelector(baseCodepoint, variationSelector);

    std::vector<std::shared_ptr<FontCollection>> original({collection});
    std::vector<uint8_t> buffer = writeToBuffer(original, collection);
    BufferReader reader(buffer.data());
    collection->readVector<readFreeTypeMinikinFontForTest>(&reader);

    size_t index = fdp.ConsumeIntegral<size_t>();
    family->getFont(index);
    family->getStyle(index);
    family->getFontRef(index);
    family->hasGlyph(baseCodepoint, variationSelector);

    return 0;
}
