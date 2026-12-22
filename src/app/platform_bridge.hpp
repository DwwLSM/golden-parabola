#pragma once
// =============================================================================
// src/app/platform_bridge.hpp — Desktop JSON/PNG & Web localStorage/Canvas Seam
// =============================================================================
// 1. State Invariants:
//    - Desktop persists versioned saves to `gp_save.json` and exports CPU
//      Exhibition Cards as PNG via `stb_image_write.h`.
//    - Web persists versioned saves to browser `localStorage` under key
//      `gp_save_v1` and exposes CPU RGBA buffers directly to HTML5 Canvas.
// 2. Ownership & Boundaries:
//    - Thin platform-side I/O adapter; never imported by `src/core/`.
// 3. Concurrency & Performance Contract:
//    - Cold-path only (startup, round finish, manual card save).
// 4. Anti-Patterns / Do-Not List:
//    - NEVER read GPU framebuffer pixels for card export.
// =============================================================================

#include "core/exhibition_card.hpp"
#include "core/save_system.hpp"

#include <SDL3/SDL.h>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

#ifndef GP_NO_STB_IMAGE_WRITE_IMPL
#define STB_IMAGE_WRITE_IMPLEMENTATION
#endif
#include <stb_image_write.h>

#include <cstdio>
#include <ctime>
#include <string>

namespace gp::app {

struct LocalDate {
    int32_t year{2026};
    int32_t month{12};
    int32_t day{22};
};

[[nodiscard]] inline LocalDate current_local_date() noexcept {
    LocalDate d{};
    const std::time_t now = std::time(nullptr);
    std::tm tm_buf{};
#if defined(_WIN32)
    localtime_s(&tm_buf, &now);
#else
    localtime_r(&now, &tm_buf);
#endif
    d.year = tm_buf.tm_year + 1900;
    d.month = tm_buf.tm_mon + 1;
    d.day = tm_buf.tm_mday;
    return d;
}

inline void save_progress_platform(const SaveData& data) {
    const std::string json_str = serialize_save_json(data);
#if defined(__EMSCRIPTEN__)
    EM_ASM({
        try {
            window.localStorage.setItem('gp_save_v1', UTF8ToString($0));
        } catch (e) {}
    }, json_str.c_str());
#else
    if (std::FILE* fp = std::fopen("gp_save.json", "wb")) {
        std::fwrite(json_str.data(), 1, json_str.size(), fp);
        std::fclose(fp);
    }
#endif
}

[[nodiscard]] inline SaveData load_progress_platform() {
#if defined(__EMSCRIPTEN__)
    char* raw = static_cast<char*>(EM_ASM_PTR({
        try {
            var s = window.localStorage.getItem('gp_save_v1');
            if (!s) return 0;
            var len = lengthBytesUTF8(s) + 1;
            var ptr = _malloc(len);
            stringToUTF8(s, ptr, len);
            return ptr;
        } catch (e) {
            return 0;
        }
    }));
    if (raw) {
        std::string txt(raw);
        std::free(raw);
        auto res = deserialize_save_json(txt);
        if (res) return res.value();
    }
    return SaveData{};
#else
    if (std::FILE* fp = std::fopen("gp_save.json", "rb")) {
        std::fseek(fp, 0, SEEK_END);
        const long sz = std::ftell(fp);
        std::fseek(fp, 0, SEEK_SET);
        if (sz > 0) {
            std::string txt(static_cast<std::size_t>(sz), '\0');
            const std::size_t n = std::fread(txt.data(), 1, txt.size(), fp);
            txt.resize(n);
            std::fclose(fp);
            auto res = deserialize_save_json(txt);
            if (res) return res.value();
            return SaveData{};
        }
        std::fclose(fp);
    }
    return SaveData{};
#endif
}

inline bool export_exhibition_card_png(const RgbaImage& img, uint64_t seed, uint32_t round_index) {
    if (img.width == 0 || img.height == 0 || img.pixels.empty()) return false;
#if defined(__EMSCRIPTEN__)
    // Web exports straight from HTML5 Canvas via JS bridge (`gp_web_get_card_rgba`)
    (void)seed;
    (void)round_index;
    return true;
#else
    const std::string fname = "golden_parabola_card_" + std::to_string(seed) + "_r" + std::to_string(round_index) + ".png";
    return stbi_write_png(fname.c_str(),
                          static_cast<int>(img.width),
                          static_cast<int>(img.height),
                          4,
                          img.pixels.data(),
                          static_cast<int>(img.width * 4u)) != 0;
#endif
}

inline void copy_share_link_clipboard(const std::string& query) {
#if defined(__EMSCRIPTEN__)
    EM_ASM({
        try {
            var q = UTF8ToString($0);
            var url = window.location.origin + window.location.pathname + q;
            if (navigator.clipboard) navigator.clipboard.writeText(url);
        } catch (e) {}
    }, query.c_str());
#else
    const std::string url = "https://dwwlsm.github.io/golden-parabola/" + query;
    SDL_SetClipboardText(url.c_str());
#endif
}

} // namespace gp::app
