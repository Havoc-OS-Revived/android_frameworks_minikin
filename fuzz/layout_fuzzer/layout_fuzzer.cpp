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

LayoutPiece buildLayout(const std::string& text, const MinikinPaint& paint) {
    auto utf16 = utf8ToUtf16(text);
    return LayoutPiece(utf16, Range(0, utf16.size()), false /* rtl */, paint,
                       StartHyphenEdit::NO_EDIT, EndHyphenEdit::NO_EDIT);
}

MinikinPaint buildPaint(const std::vector<std::string>& fonts) {
    std::vector<std::shared_ptr<FontFamily>> families;
    for (const auto& fontPath : fonts) {
        families.push_back(buildFontFamily(fontPath));
    }
    auto fc = std::make_shared<FontCollection>(families);
    MinikinPaint paint(fc);
    paint.size = 10.0f;  // make 1em = 10px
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

    auto layoutText = utf8ToUtf16(fdp.ConsumeRandomLengthString());
    Range range(0, layoutText.size());
    std::string text = fdp.ConsumeRandomLengthString();
    float extraAdvance = fdp.ConsumeFloatingPoint<float>();
    bool isRtl = fdp.ConsumeBool();
    /*std::vector<std::string> fonts;// = fdp.ConsumeRemainingBytes();
    while( fdp.remaining_bytes() > 0 )
      fonts.push_back (fdp.ConsumeRandomLengthString());
    if( sizeof(layoutText)==0 || sizeof(text)==0 || sizeof(fonts)==0 )
      return 0;*/
    std::ofstream fontFile;
    std::string font_file_path = "/data/fuzz/x86/layout_fuzzer/data/sample_font.ttf";
    std::string font_file_name = "sample_font.ttf";
    fontFile.open(font_file_path);
    fontFile << data;
    fontFile.close();
    if (checkFuzzDataValidity(font_file_path) == 0) return 0;
    std::vector<std::string> font = {font_file_name};
    // std::vector<std::string> font = { "data/LayoutTestFont.ttf" };
    auto paint = buildPaint(font);

    Layout layout(layoutText, range, Bidi::LTR, paint, StartHyphenEdit::NO_EDIT,
                  EndHyphenEdit::NO_EDIT);
    size_t start = sizeof(layout);
    auto layoutPiece = buildLayout(text, paint);
    layout.appendLayout(layoutPiece, start, extraAdvance);

    return 0;
}