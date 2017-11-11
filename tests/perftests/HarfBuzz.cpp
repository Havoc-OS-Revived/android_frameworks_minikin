/*
 * Copyright (C) 2017 The Android Open Source Project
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

#include <hb-ot.h>
#include <hb.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/mman.h>

#include <benchmark/benchmark.h>

#include "MinikinFontForTest.h"

namespace minikin {

const char FONT_PATH[] = "/system/fonts/NotoSansCJK-Regular.ttc";

std::pair<const char*, size_t> prepareFont(const std::string& fontPath) {
    int fd = open(fontPath.c_str(), O_RDONLY);
    struct stat st = {};
    fstat(fd, &st);
    void* data = mmap(nullptr, st.st_size, PROT_READ, MAP_SHARED, fd, 0);
    close(fd);
    return std::make_pair(reinterpret_cast<const char*>(data), st.st_size);
}

static void BM_HarfBuzz_hb_face_t_creation(benchmark::State& state) {
    const char* data;
    size_t size;
    std::tie(data, size) = prepareFont(FONT_PATH);

    hb_blob_t* blob = hb_blob_create(data, size, HB_MEMORY_MODE_READONLY, nullptr, nullptr);

    while (state.KeepRunning()) {
        hb_face_t* face = hb_face_create(blob, 0);
        hb_face_destroy(face);
    }
    hb_blob_destroy(blob);
}

BENCHMARK(BM_HarfBuzz_hb_face_t_creation);

static void BM_HarfBuzz_hb_font_t_set_funcs(benchmark::State& state) {
    const char* data;
    size_t size;
    std::tie(data, size) = prepareFont(FONT_PATH);

    hb_blob_t* blob = hb_blob_create(data, size, HB_MEMORY_MODE_READONLY, nullptr, nullptr);
    hb_face_t* face = hb_face_create(blob, 0);
    hb_blob_destroy(blob);

    hb_font_t* font = hb_font_create(face);
    hb_face_destroy(face);

    while (state.KeepRunning()) {
        hb_ot_font_set_funcs(font);
    }
    hb_font_destroy(font);
}

BENCHMARK(BM_HarfBuzz_hb_font_t_set_funcs);

static void BM_HarfBuzz_hb_font_t_creation(benchmark::State& state) {
    const char* data;
    size_t size;
    std::tie(data, size) = prepareFont(FONT_PATH);

    hb_blob_t* blob = hb_blob_create(data, size, HB_MEMORY_MODE_READONLY, nullptr, nullptr);
    hb_face_t* face = hb_face_create(blob, 0);
    hb_blob_destroy(blob);


    while (state.KeepRunning()) {
        hb_font_t* font = hb_font_create(face);
        hb_font_destroy(font);
    }

    hb_face_destroy(face);
}

BENCHMARK(BM_HarfBuzz_hb_font_t_creation);

}  // namespace minikin
