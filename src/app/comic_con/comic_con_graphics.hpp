#pragma once
// =============================================================================
// src/app/comic_con/comic_con_graphics.hpp — In-RAM 1024x1024 Procedural Mega
//   Comic-Con Signage, Map Directory, Booth Posters & Stage LED Atlas (v0.1.15.0)
// =============================================================================
// 1. State Invariants:
//    - Synthesizes a vibrant 1024x1024 RGBA8 signage atlas purely in C++ RAM
//      using stb_truetype on `assets/fonts/gp_ui_subset.ttf` (with graceful
//      geometric vector fallback when font_path is empty). ZERO external PNGs!
//    - Bottom-up row layout (row 0 = v = 0) ready for OpenGL 3.3 / WebGL 2.
// 2. Ownership & Boundaries:
//    - Pure CPU rasterizer; zero SDL/GL/audio dependencies; testable in gp_tests.
// 3. Concurrency & Performance Contract:
//    - Built ONCE when entering Comic-Con theme (< 12 ms); zero per-frame allocs.
// =============================================================================

#include "app/comic_con/comic_con_types.hpp"

#if !defined(GP_NO_STB_TRUETYPE_IMPL) && !defined(GP_STBTT_IMPL_DEFINED)
#define GP_STBTT_IMPL_DEFINED 1
#define STB_TRUETYPE_IMPLEMENTATION
#endif
#include <stb_truetype.h>
#ifdef STB_TRUETYPE_IMPLEMENTATION
#undef STB_TRUETYPE_IMPLEMENTATION
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace gp::app::comic_con {

struct ProceduralComicConAtlas {
    uint32_t width{1024u};
    uint32_t height{1024u};
    std::vector<uint8_t> pixels; // width * height * 4 RGBA8 (row 0 = bottom / v = 0)
};

namespace detail_gfx {

struct Canvas1024 {
    static constexpr int kW = 1024;
    static constexpr int kH = 1024;
    std::vector<uint8_t> rgba;
    std::vector<uint8_t> font_bytes;
    stbtt_fontinfo font_info{};
    bool has_font{false};

    Canvas1024() : rgba(static_cast<std::size_t>(kW * kH * 4), 255u) {}

    bool load_font(const std::string& path) {
        if (path.empty()) return false;
        std::FILE* fp = std::fopen(path.c_str(), "rb");
        if (!fp) return false;
        std::fseek(fp, 0, SEEK_END);
        const long sz = std::ftell(fp);
        std::fseek(fp, 0, SEEK_SET);
        if (sz <= 0 || sz > 16 * 1024 * 1024) {
            std::fclose(fp);
            return false;
        }
        font_bytes.resize(static_cast<std::size_t>(sz));
        const std::size_t n = std::fread(font_bytes.data(), 1, font_bytes.size(), fp);
        std::fclose(fp);
        if (n != font_bytes.size()) return false;
        has_font = (stbtt_InitFont(&font_info, font_bytes.data(),
                                   stbtt_GetFontOffsetForIndex(font_bytes.data(), 0)) != 0);
        return has_font;
    }

    void blend_px(int x, int y, uint8_t r, uint8_t g, uint8_t b, float a) noexcept {
        if (x < 0 || x >= kW || y < 0 || y >= kH || a <= 0.001f) return;
        const float ca = clamp_val(a, 0.0f, 1.0f);
        const std::size_t idx = (static_cast<std::size_t>(y) * kW + static_cast<std::size_t>(x)) * 4u;
        rgba[idx + 0u] = static_cast<uint8_t>(rgba[idx + 0u] * (1.0f - ca) + r * ca + 0.5f);
        rgba[idx + 1u] = static_cast<uint8_t>(rgba[idx + 1u] * (1.0f - ca) + g * ca + 0.5f);
        rgba[idx + 2u] = static_cast<uint8_t>(rgba[idx + 2u] * (1.0f - ca) + b * ca + 0.5f);
        rgba[idx + 3u] = 255u;
    }

    void fill_rect(int x0, int y0, int x1, int y1, uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) noexcept {
        const int cx0 = std::max(0, x0), cy0 = std::max(0, y0);
        const int cx1 = std::min(kW, x1), cy1 = std::min(kH, y1);
        for (int y = cy0; y < cy1; ++y) {
            for (int x = cx0; x < cx1; ++x) {
                blend_px(x, y, r, g, b, a);
            }
        }
    }

    void fill_grad_v(int x0, int y0, int x1, int y1,
                     uint8_t r0, uint8_t g0, uint8_t b0,
                     uint8_t r1, uint8_t g1, uint8_t b1) noexcept {
        const int cx0 = std::max(0, x0), cy0 = std::max(0, y0);
        const int cx1 = std::min(kW, x1), cy1 = std::min(kH, y1);
        const float inv = (cy1 > cy0) ? (1.0f / static_cast<float>(cy1 - cy0)) : 1.0f;
        for (int y = cy0; y < cy1; ++y) {
            const float t = static_cast<float>(y - cy0) * inv;
            const uint8_t r = static_cast<uint8_t>(r0 + (r1 - r0) * t);
            const uint8_t g = static_cast<uint8_t>(g0 + (g1 - g0) * t);
            const uint8_t b = static_cast<uint8_t>(b0 + (b1 - b0) * t);
            for (int x = cx0; x < cx1; ++x) {
                blend_px(x, y, r, g, b, 1.0f);
            }
        }
    }

    void stroke_rect(int x0, int y0, int x1, int y1, int t, uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) noexcept {
        fill_rect(x0, y0, x1, y0 + t, r, g, b, a);
        fill_rect(x0, y1 - t, x1, y1, r, g, b, a);
        fill_rect(x0, y0, x0 + t, y1, r, g, b, a);
        fill_rect(x1 - t, y0, x1, y1, r, g, b, a);
    }

    void fill_disc(float cx, float cy, float rad, uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) noexcept {
        const int x0 = std::max(0, static_cast<int>(std::floor(cx - rad - 1.5f)));
        const int x1 = std::min(kW - 1, static_cast<int>(std::ceil(cx + rad + 1.5f)));
        const int y0 = std::max(0, static_cast<int>(std::floor(cy - rad - 1.5f)));
        const int y1 = std::min(kH - 1, static_cast<int>(std::ceil(cy + rad + 1.5f)));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
                const float d = std::sqrt(dx * dx + dy * dy);
                const float cov = clamp_val(rad + 0.7f - d, 0.0f, 1.0f);
                if (cov > 0.0f) blend_px(x, y, r, g, b, a * cov);
            }
        }
    }

    void draw_star(float cx, float cy, float rad, uint8_t r, uint8_t g, uint8_t b, float a = 0.95f) noexcept {
        fill_disc(cx, cy, rad * 0.42f, r, g, b, a);
        fill_rect(static_cast<int>(cx - rad), static_cast<int>(cy - 2), static_cast<int>(cx + rad), static_cast<int>(cy + 2), r, g, b, a * 0.85f);
        fill_rect(static_cast<int>(cx - 2), static_cast<int>(cy - rad), static_cast<int>(cx + 2), static_cast<int>(cy + rad), r, g, b, a * 0.85f);
    }

    static bool next_utf8(std::string_view text, std::size_t& i, uint32_t& cp) noexcept {
        if (i >= text.size()) return false;
        const uint8_t b0 = static_cast<uint8_t>(text[i]);
        if (b0 < 0x80u) { cp = b0; i += 1u; return true; }
        if ((b0 & 0xE0u) == 0xC0u && i + 1u < text.size()) {
            cp = ((b0 & 0x1Fu) << 6u) | (static_cast<uint8_t>(text[i + 1u]) & 0x3Fu);
            i += 2u; return true;
        }
        if ((b0 & 0xF0u) == 0xE0u && i + 2u < text.size()) {
            cp = ((b0 & 0x0Fu) << 12u) |
                 ((static_cast<uint8_t>(text[i + 1u]) & 0x3Fu) << 6u) |
                 (static_cast<uint8_t>(text[i + 2u]) & 0x3Fu);
            i += 3u; return true;
        }
        if ((b0 & 0xF8u) == 0xF0u && i + 3u < text.size()) {
            cp = ((b0 & 0x07u) << 18u) |
                 ((static_cast<uint8_t>(text[i + 1u]) & 0x3Fu) << 12u) |
                 ((static_cast<uint8_t>(text[i + 2u]) & 0x3Fu) << 6u) |
                 (static_cast<uint8_t>(text[i + 3u]) & 0x3Fu);
            i += 4u; return true;
        }
        cp = '?'; i += 1u; return true;
    }

    float measure_text(std::string_view text, float px_h) const noexcept {
        if (!has_font) return static_cast<float>(text.size()) * px_h * 0.48f;
        const float scale = stbtt_ScaleForPixelHeight(&font_info, px_h);
        float w = 0.0f;
        std::size_t i = 0u;
        uint32_t cp = 0u;
        while (next_utf8(text, i, cp)) {
            int adv = 0, lsb = 0;
            stbtt_GetCodepointHMetrics(&font_info, static_cast<int>(cp), &adv, &lsb);
            w += static_cast<float>(adv) * scale;
        }
        return w;
    }

    void draw_text(float x, float y_top, float px_h, std::string_view text,
                   uint8_t r, uint8_t g, uint8_t b, float alpha = 0.98f, bool bold = false) noexcept
    {
        if (!has_font) {
            const int n = std::min<int>(20, static_cast<int>(text.size()));
            for (int k = 0; k < n; ++k) {
                fill_rect(static_cast<int>(x) + k * static_cast<int>(px_h * 0.52f),
                          static_cast<int>(y_top + px_h * 0.25f),
                          static_cast<int>(x) + k * static_cast<int>(px_h * 0.52f) + static_cast<int>(px_h * 0.40f),
                          static_cast<int>(y_top + px_h * 0.80f), r, g, b, alpha * 0.85f);
            }
            return;
        }
        const float scale = stbtt_ScaleForPixelHeight(&font_info, px_h);
        int ascent = 0, descent = 0, line_gap = 0;
        stbtt_GetFontVMetrics(&font_info, &ascent, &descent, &line_gap);
        const float baseline = y_top + static_cast<float>(ascent) * scale;
        float cx = x;
        std::size_t i = 0u;
        uint32_t cp = 0u;
        while (next_utf8(text, i, cp)) {
            int adv = 0, lsb = 0;
            stbtt_GetCodepointHMetrics(&font_info, static_cast<int>(cp), &adv, &lsb);
            if (cp > 32u) {
                int bw = 0, bh = 0, xoff = 0, yoff = 0;
                uint8_t* bmp = stbtt_GetCodepointBitmap(&font_info, scale, scale, static_cast<int>(cp),
                                                        &bw, &bh, &xoff, &yoff);
                if (bmp) {
                    const int gx0 = static_cast<int>(std::floor(cx + static_cast<float>(xoff)));
                    const int gy0 = static_cast<int>(std::floor(baseline + static_cast<float>(yoff)));
                    for (int by = 0; by < bh; ++by) {
                        for (int bx = 0; bx < bw; ++bx) {
                            const float cov = static_cast<float>(bmp[by * bw + bx]) / 255.0f;
                            if (cov > 0.02f) {
                                blend_px(gx0 + bx, gy0 + by, r, g, b, cov * alpha);
                                if (bold) blend_px(gx0 + bx + 1, gy0 + by, r, g, b, cov * alpha * 0.78f);
                            }
                        }
                    }
                    stbtt_FreeBitmap(bmp, nullptr);
                }
            }
            cx += static_cast<float>(adv) * scale;
        }
    }

    void draw_text_centered(float xc, float y_top, float px_h, std::string_view text,
                            uint8_t r, uint8_t g, uint8_t b, float alpha = 0.98f, bool bold = false) noexcept
    {
        draw_text(xc - measure_text(text, px_h) * 0.5f, y_top, px_h, text, r, g, b, alpha, bold);
    }

    ProceduralComicConAtlas export_gl_atlas() const {
        ProceduralComicConAtlas out{};
        out.width = static_cast<uint32_t>(kW);
        out.height = static_cast<uint32_t>(kH);
        out.pixels.resize(rgba.size());
        const std::size_t row_bytes = static_cast<std::size_t>(kW) * 4u;
        for (int y = 0; y < kH; ++y) {
            const int src_y = (kH - 1) - y;
            std::copy_n(rgba.data() + static_cast<std::size_t>(src_y) * row_bytes,
                        row_bytes,
                        out.pixels.data() + static_cast<std::size_t>(y) * row_bytes);
        }
        return out;
    }
};

} // namespace detail_gfx

// Synthesize the complete 1024x1024 Mega Comic-Con Signage & Stage LED Atlas
[[nodiscard]] inline ProceduralComicConAtlas generate_comic_con_atlas(const std::string& font_path) {
    detail_gfx::Canvas1024 cv{};
    (void)cv.load_font(font_path);

    // -------------------------------------------------------------------------
    // PANEL 0 [y: 0..348, x: 0..1024]: Giant Main Stage LED Backdrop Screen
    // -------------------------------------------------------------------------
    cv.fill_grad_v(0, 0, 1024, 348, 16, 12, 48, 42, 18, 92);
    // Synthwave glowing horizon bars & equalizer columns
    for (int i = 0; i < 32; ++i) {
        const int bx = 18 + i * 31;
        const int bh = 38 + ((i * 53 + 17) % 105);
        const uint8_t cr = (i % 3 == 0) ? 255 : ((i % 3 == 1) ? 45 : 255);
        const uint8_t cg = (i % 3 == 0) ? 72  : ((i % 3 == 1) ? 235 : 210);
        const uint8_t cb = (i % 3 == 0) ? 185 : ((i % 3 == 1) ? 255 : 58);
        cv.fill_rect(bx, 342 - bh, bx + 22, 342, cr, cg, cb, 0.42f);
        cv.fill_rect(bx, 342 - bh, bx + 22, 348 - bh, 255, 255, 255, 0.85f);
    }
    // Radiant stage halo rings & anime sparkles
    cv.fill_disc(512.0f, 162.0f, 132.0f, 255, 76, 178, 0.18f);
    cv.fill_disc(512.0f, 162.0f,  92.0f, 52, 232, 255, 0.16f);
    cv.draw_star(140.0f,  74.0f, 24.0f, 255, 242, 110, 0.92f);
    cv.draw_star(884.0f,  84.0f, 26.0f,  92, 248, 255, 0.92f);
    cv.draw_star(224.0f, 212.0f, 16.0f, 255, 132, 210, 0.88f);
    cv.draw_star(796.0f, 198.0f, 18.0f, 255, 230,  96, 0.88f);
    cv.stroke_rect(8, 8, 1016, 340, 5, 58, 236, 255, 0.92f);
    cv.stroke_rect(18, 18, 1006, 330, 2, 255, 92, 192, 0.85f);
    cv.draw_text_centered(512.0f,  46.0f, 76.0f, "GP-EXPO 2026", 255, 246, 110, 1.0f, true);
    cv.draw_text_centered(512.0f, 134.0f, 58.0f, "大型漫展 · 主舞台 LIVE", 255, 255, 255, 1.0f, true);
    cv.draw_text_centered(512.0f, 212.0f, 34.0f, "GOLDEN COMIC-CON · COSER SHOWCASE & STAGE", 110, 245, 255, 0.96f, true);

    // -------------------------------------------------------------------------
    // PANEL 1 [y: 348..532, x: 0..512]: Grand Welcome Arch Banner
    // -------------------------------------------------------------------------
    cv.fill_grad_v(0, 348, 512, 532, 18, 42, 118, 32, 82, 168);
    cv.fill_rect(0, 348, 512, 360, 255, 206, 46, 1.0f);
    cv.fill_rect(0, 520, 512, 532, 255, 78, 168, 1.0f);
    cv.draw_star(56.0f, 440.0f, 20.0f, 255, 232, 86, 0.95f);
    cv.draw_star(456.0f, 440.0f, 20.0f, 82, 244, 255, 0.95f);
    cv.draw_text_centered(256.0f, 376.0f, 52.0f, "欢迎来到大型漫展", 255, 248, 138, 1.0f, true);
    cv.draw_text_centered(256.0f, 444.0f, 32.0f, "GP-EXPO · MEGA COMIC-CON", 242, 250, 255, 0.98f, true);

    // -------------------------------------------------------------------------
    // PANEL 2 [y: 348..532, x: 512..1024]: Restroom Corridor Coser Changing Sign
    // -------------------------------------------------------------------------
    cv.fill_grad_v(512, 348, 1024, 532, 24, 34, 46, 16, 24, 34);
    cv.fill_rect(512, 348, 1024, 386, 250, 198, 28, 1.0f);
    cv.stroke_rect(518, 354, 1018, 526, 4, 250, 198, 28, 0.96f);
    cv.draw_text_centered(768.0f, 354.0f, 28.0f, "NOTICE · 洗手间 / COSER 换装区", 22, 24, 28, 1.0f, true);
    cv.draw_text_centered(768.0f, 404.0f, 40.0f, "请勿占坑换装超过 40 分钟！", 255, 245, 230, 1.0f, true);
    cv.draw_text_centered(768.0f, 466.0f, 24.0f, "PLEASE DO NOT OCCUPY STALLS FOR 40 MINUTES", 130, 224, 255, 0.95f, false);

    // -------------------------------------------------------------------------
    // PANEL 3 [y: 532..696, x: 0..512]: Venue Map & Floor Directory Board
    // -------------------------------------------------------------------------
    cv.fill_rect(0, 532, 512, 696, 18, 28, 44, 1.0f);
    cv.stroke_rect(6, 538, 506, 690, 4, 72, 216, 255, 0.95f);
    cv.draw_text_centered(256.0f, 544.0f, 26.0f, "展馆平面导览 · HALL DIRECTORY", 255, 238, 118, 1.0f, true);
    // Schematic color-coded zone map blocks
    cv.fill_rect( 28, 584, 178, 636, 46, 148, 228, 0.90f); // A1-A4 Commercial
    cv.fill_rect(334, 584, 484, 636, 236, 104, 146, 0.90f); // B1-B6 Artist Alley
    cv.fill_rect(192, 580, 320, 622, 162, 76, 238, 0.92f); // Center Stage
    cv.fill_rect( 28, 644, 178, 678, 244, 152, 52, 0.90f); // Food Court
    cv.fill_rect(334, 644, 484, 678, 54, 198, 134, 0.90f); // Vending & Rest
    cv.fill_disc(256.0f, 658.0f, 12.0f, 255, 64, 64, 1.0f); // YOU ARE HERE
    cv.draw_text_centered(103.0f, 598.0f, 20.0f, "A 商业展区", 255, 255, 255, 1.0f, true);
    cv.draw_text_centered(409.0f, 598.0f, 20.0f, "B 同人摊位", 255, 255, 255, 1.0f, true);
    cv.draw_text_centered(256.0f, 590.0f, 20.0f, "主舞台 STAGE", 255, 248, 150, 1.0f, true);
    cv.draw_text_centered(103.0f, 650.0f, 18.0f, "美食街 FOOD", 255, 255, 255, 1.0f, true);
    cv.draw_text_centered(409.0f, 650.0f, 18.0f, "贩卖机 / 休息", 255, 255, 255, 1.0f, true);

    // -------------------------------------------------------------------------
    // PANEL 4 [y: 532..696, x: 512..1024]: Prop Weapon Inspection Desk Sign
    // -------------------------------------------------------------------------
    cv.fill_rect(512, 532, 1024, 696, 238, 186, 26, 1.0f);
    for (int s = 0; s < 14; ++s) {
        cv.fill_rect(516 + s * 36, 536, 534 + s * 36, 554, 24, 24, 28, 1.0f);
        cv.fill_rect(516 + s * 36, 674, 534 + s * 36, 692, 24, 24, 28, 1.0f);
    }
    cv.draw_text_centered(768.0f, 566.0f, 42.0f, "道具武器安检处", 20, 22, 26, 1.0f, true);
    cv.draw_text_centered(768.0f, 622.0f, 26.0f, "PROP WEAPON CHECK · MAX 2.0M FOAM ONLY", 32, 34, 40, 0.96f, true);

    // -------------------------------------------------------------------------
    // PANEL 5 [y: 696..860, x: 0..256]: Aisle Banner A (Commercial)
    // -------------------------------------------------------------------------
    cv.fill_grad_v(0, 696, 256, 860, 18, 96, 206, 14, 58, 142);
    cv.stroke_rect(6, 702, 250, 854, 4, 112, 236, 255, 0.96f);
    cv.draw_text_centered(128.0f, 718.0f, 58.0f, "A1-A4", 255, 242, 92, 1.0f, true);
    cv.draw_text_centered(128.0f, 790.0f, 34.0f, "商业展区", 255, 255, 255, 1.0f, true);

    // -------------------------------------------------------------------------
    // PANEL 6 [y: 696..860, x: 256..512]: Aisle Banner B (Artist Alley)
    // -------------------------------------------------------------------------
    cv.fill_grad_v(256, 696, 512, 860, 206, 46, 116, 132, 24, 86);
    cv.stroke_rect(262, 702, 506, 854, 4, 255, 188, 226, 0.96f);
    cv.draw_text_centered(384.0f, 718.0f, 58.0f, "B1-B6", 255, 244, 128, 1.0f, true);
    cv.draw_text_centered(384.0f, 790.0f, 34.0f, "同人摊位街", 255, 255, 255, 1.0f, true);

    // -------------------------------------------------------------------------
    // PANEL 7 [y: 696..860, x: 512..768]: Maid-Cafe Pop-Up Stall Menu
    // -------------------------------------------------------------------------
    cv.fill_grad_v(512, 696, 768, 860, 255, 134, 186, 255, 188, 218);
    cv.stroke_rect(518, 702, 762, 854, 5, 255, 255, 255, 0.98f);
    cv.draw_text_centered(640.0f, 720.0f, 38.0f, "萌萌女仆快闪", 78, 20, 52, 1.0f, true);
    cv.draw_text_centered(640.0f, 774.0f, 26.0f, "MOE ENERGY CAFE", 255, 255, 255, 1.0f, true);
    cv.draw_text_centered(640.0f, 814.0f, 22.0f, "今日特调 · 能量饮", 92, 24, 58, 0.95f, true);

    // -------------------------------------------------------------------------
    // PANEL 8 [y: 696..860, x: 768..1024]: Food Court Header
    // -------------------------------------------------------------------------
    cv.fill_grad_v(768, 696, 1024, 860, 216, 76, 36, 168, 42, 24);
    cv.stroke_rect(774, 702, 1018, 854, 4, 255, 226, 110, 0.96f);
    cv.draw_text_centered(896.0f, 718.0f, 38.0f, "漫展美食广场", 255, 246, 152, 1.0f, true);
    cv.draw_text_centered(896.0f, 772.0f, 26.0f, "奶茶 · 章鱼烧 · 拉面", 255, 255, 255, 1.0f, true);
    cv.draw_text_centered(896.0f, 814.0f, 20.0f, "FOOD COURT & DRINKS", 255, 222, 158, 0.95f, true);

    // -------------------------------------------------------------------------
    // PANEL 9 [y: 860..1024, x: 0..340]: Mecha & Figure Pavilion Poster
    // -------------------------------------------------------------------------
    cv.fill_grad_v(0, 860, 340, 1024, 16, 26, 46, 28, 52, 86);
    cv.stroke_rect(6, 866, 334, 1018, 4, 64, 232, 255, 0.96f);
    cv.draw_text_centered(170.0f, 882.0f, 40.0f, "MECHA-X 2026", 84, 242, 255, 1.0f, true);
    cv.draw_text_centered(170.0f, 940.0f, 32.0f, "限定机甲手办展", 255, 236, 112, 1.0f, true);

    // -------------------------------------------------------------------------
    // PANEL 10 [y: 860..1024, x: 340..682]: Indie Game Demo Island Poster
    // -------------------------------------------------------------------------
    cv.fill_grad_v(340, 860, 682, 1024, 26, 18, 54, 62, 28, 102);
    cv.stroke_rect(346, 866, 676, 1018, 4, 134, 255, 108, 0.96f);
    cv.draw_text_centered(511.0f, 882.0f, 38.0f, "INDIE PLAYGROUND", 142, 255, 118, 1.0f, true);
    cv.draw_text_centered(511.0f, 940.0f, 32.0f, "独立游戏试玩岛", 255, 255, 255, 1.0f, true);

    // -------------------------------------------------------------------------
    // PANEL 11 [y: 860..1024, x: 682..1024]: Artist Alley & Stamp Rally Poster
    // -------------------------------------------------------------------------
    cv.fill_grad_v(682, 860, 1024, 1024, 246, 236, 218, 232, 214, 192);
    cv.stroke_rect(688, 866, 1018, 1018, 5, 218, 54, 106, 0.96f);
    cv.draw_text_centered(853.0f, 884.0f, 38.0f, "同人社团集章墙", 196, 36, 86, 1.0f, true);
    cv.draw_text_centered(853.0f, 942.0f, 28.0f, "ARTIST ALLEY · 绝不咕咕", 42, 34, 52, 0.96f, true);

    return cv.export_gl_atlas();
}

} // namespace gp::app::comic_con
