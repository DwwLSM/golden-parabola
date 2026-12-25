#pragma once
// =============================================================================
// src/app/school_graphics.hpp — In-RAM 512x512 Procedural 90s School Graphics
//   Atlas (Randomized Chalkboards, Retro Plaques, Motto Banners, Bulletin Board
//   & Time-of-Day Wall Clock — ZERO External Image Files!)
// =============================================================================
// 1. State Invariants:
//    - Generates a crisp 512x512 RGBA8 texture atlas purely in C++ memory
//      combining procedural chalk/cloth/paper shading, vector diagrams
//      (quadratic parabola curve, axes, stars, doodles, clock hands), and
//      authentic Chinese/ASCII typography rasterized via stb_truetype from
//      the already-bundled `assets/fonts/gp_ui_subset.ttf` (with graceful
//      vector-stroke fallback when font_path is empty).
//    - Pixels are stored bottom-up (row 0 = v = 0) for direct OpenGL 3.3 /
//      WebGL 2 / GLES 3.0 `glTexImage2D` upload.
// 2. Ownership & Boundaries:
//    - Pure CPU rasterizer + MeshData builder (zero SDL/GL/audio deps);
//      directly exercised by headless C++23 unit tests in `tests/test_core.cpp`.
// 3. Concurrency & Performance Contract:
//    - Built ONLY on round start or school configuration switch (< 3 ms);
//      zero per-frame allocations.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER load external PNG/JPG signage files.
//    - NEVER write out-of-bounds pixels (all drawing primitives clamp strictly).
// =============================================================================

#include "app/mesh_builder.hpp"
#include "core/exterior_venue.hpp"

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

namespace gp::app::school_gfx {

struct ProceduralSchoolAtlas {
    uint32_t width{512u};
    uint32_t height{512u};
    std::vector<uint8_t> pixels; // width * height * 4 RGBA8 (row 0 = bottom / v = 0)
};

namespace detail {

struct Canvas512 {
    static constexpr int kW = 512;
    static constexpr int kH = 512;
    std::vector<uint8_t> rgba; // top-down working buffer (y=0 top -> flipped on export)
    std::vector<uint8_t> font_bytes;
    stbtt_fontinfo font_info{};
    bool has_font{false};

    Canvas512() : rgba(static_cast<std::size_t>(kW * kH * 4), 255u) {}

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
                const float d = std::sqrt((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy));
                const float cov = clamp_val(rad + 0.7f - d, 0.0f, 1.0f);
                if (cov > 0.0f) blend_px(x, y, r, g, b, a * cov);
            }
        }
    }

    void stroke_circle(float cx, float cy, float rad, float half_w, uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) noexcept {
        const int x0 = std::max(0, static_cast<int>(std::floor(cx - rad - half_w - 2.0f)));
        const int x1 = std::min(kW - 1, static_cast<int>(std::ceil(cx + rad + half_w + 2.0f)));
        const int y0 = std::max(0, static_cast<int>(std::floor(cy - rad - half_w - 2.0f)));
        const int y1 = std::min(kH - 1, static_cast<int>(std::ceil(cy + rad + half_w + 2.0f)));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float d = std::fabs(std::sqrt((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy)) - rad);
                const float cov = clamp_val(half_w + 0.65f - d, 0.0f, 1.0f);
                if (cov > 0.0f) blend_px(x, y, r, g, b, a * cov);
            }
        }
    }

    void draw_line(float x0, float y0, float x1, float y1, float thick, uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) noexcept {
        const float dx = x1 - x0;
        const float dy = y1 - y0;
        const float len = std::sqrt(dx * dx + dy * dy);
        const int steps = std::max(1, static_cast<int>(std::ceil(len * 1.4f)));
        for (int i = 0; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            fill_disc(x0 + dx * t, y0 + dy * t, thick * 0.5f, r, g, b, a);
        }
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
                   uint8_t r, uint8_t g, uint8_t b, float alpha = 0.96f, bool bold = false) noexcept
    {
        if (!has_font) {
            // Crisp geometric placeholder bars if running headless without a font file
            const int n = std::min<int>(18, static_cast<int>(text.size()));
            for (int k = 0; k < n; ++k) {
                fill_rect(static_cast<int>(x) + k * static_cast<int>(px_h * 0.55f),
                          static_cast<int>(y_top + px_h * 0.25f),
                          static_cast<int>(x) + k * static_cast<int>(px_h * 0.55f) + static_cast<int>(px_h * 0.42f),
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
                                if (bold) blend_px(gx0 + bx + 1, gy0 + by, r, g, b, cov * alpha * 0.72f);
                            }
                        }
                    }
                    stbtt_FreeBitmap(bmp, nullptr);
                }
            }
            cx += static_cast<float>(adv) * scale;
        }
    }

    void draw_text_centered(float x_center, float y_top, float px_h, std::string_view text,
                            uint8_t r, uint8_t g, uint8_t b, float alpha = 0.96f, bool bold = false) noexcept
    {
        const float tw = measure_text(text, px_h);
        draw_text(x_center - tw * 0.5f, y_top, px_h, text, r, g, b, alpha, bold);
    }

    ProceduralSchoolAtlas export_gl_atlas() const {
        ProceduralSchoolAtlas out{};
        out.width = static_cast<uint32_t>(kW);
        out.height = static_cast<uint32_t>(kH);
        out.pixels.resize(rgba.size());
        // Flip top-down working canvas into bottom-up OpenGL RGBA8 texture (row 0 = v = 0)
        for (int y = 0; y < kH; ++y) {
            const int dst_y = kH - 1 - y;
            std::copy_n(&rgba[static_cast<std::size_t>(y) * kW * 4u],
                        static_cast<std::size_t>(kW * 4),
                        &out.pixels[static_cast<std::size_t>(dst_y) * kW * 4u]);
        }
        return out;
    }
};

} // namespace detail

// =============================================================================
// Generate Full 512x512 Procedural Retro 90s School Atlas (Zero External Assets!)
// =============================================================================
[[nodiscard]] inline ProceduralSchoolAtlas generate_school_atlas(
    SchoolTimeMood mood,
    SchoolChalkboardKind chalkboard,
    uint8_t motto_variant,
    const std::string& font_path = "")
{
    detail::Canvas512 cv{};
    (void)cv.load_font(font_path);

    // -------------------------------------------------------------------------
    // Region 1: Green Chalkboard (x: 0..512, y: 0..240)
    // -------------------------------------------------------------------------
    cv.fill_rect(0, 0, 512, 240, 26, 66, 44);
    // Subtle dusty chalk grain & horizontal felt-eraser smears
    for (int y = 4; y < 236; ++y) {
        for (int x = 4; x < 508; x += 2) {
            const float smear = std::sin(x * 0.045f + y * 0.08f) * std::cos(y * 0.14f);
            if (smear > 0.35f) {
                cv.blend_px(x, y, 180, 205, 185, 0.07f * (smear - 0.35f));
            }
        }
    }
    cv.stroke_rect(4, 4, 508, 236, 2, 210, 224, 212, 0.35f);

    if (chalkboard == SchoolChalkboardKind::GaokaoCountdown) {
        cv.draw_text_centered(256.0f, 16.0f, 30.0f, "高三（2）班 · 距离高考", 246, 248, 240, 0.96f, true);
        cv.draw_line(54.0f, 54.0f, 458.0f, 54.0f, 2.2f, 236, 240, 230, 0.72f);
        cv.stroke_circle(165.0f, 140.0f, 66.0f, 3.2f, 248, 108, 96, 0.92f);
        cv.draw_text_centered(165.0f, 104.0f, 62.0f, "100", 252, 224, 92, 0.98f, true);
        cv.draw_text_centered(165.0f, 168.0f, 26.0f, "天", 252, 240, 220, 0.96f, true);
        cv.draw_text(266.0f, 84.0f, 26.0f, "y = ax^2 + bx + c", 240, 246, 242, 0.94f, false);
        cv.draw_text(266.0f, 126.0f, 26.0f, "少壮不努力", 252, 220, 120, 0.92f, true);
        cv.draw_text(266.0f, 162.0f, 26.0f, "全力以赴！", 148, 238, 182, 0.94f, true);
        // Little chalk parabola sketch bottom right
        for (int s = 0; s < 36; ++s) {
            const float t0 = static_cast<float>(s) / 36.0f;
            const float t1 = static_cast<float>(s + 1) / 36.0f;
            const float px0 = 266.0f + t0 * 196.0f, py0 = 222.0f - 4.0f * t0 * (1.0f - t0) * 32.0f;
            const float px1 = 266.0f + t1 * 196.0f, py1 = 222.0f - 4.0f * t1 * (1.0f - t1) * 32.0f;
            cv.draw_line(px0, py0, px1, py1, 2.2f, 252, 226, 108, 0.85f);
        }
    } else if (chalkboard == SchoolChalkboardKind::ParabolaMath) {
        cv.draw_text_centered(256.0f, 14.0f, 28.0f, "二次函数 · 黄金抛物线", 248, 250, 242, 0.96f, true);
        cv.draw_text(28.0f, 64.0f, 26.0f, "y = ax^2 + bx + c", 252, 228, 102, 0.96f, true);
        cv.draw_text(28.0f, 104.0f, 22.0f, "a < 0  开口向下", 184, 244, 214, 0.92f, false);
        cv.draw_text(28.0f, 140.0f, 22.0f, "顶点: (-b/2a, h)", 236, 242, 238, 0.90f, false);
        cv.draw_text(28.0f, 178.0f, 22.0f, "入射角 <= 20° 静音!", 252, 162, 134, 0.94f, true);
        // Clean X/Y coordinate axes + bright golden chalk parabola!
        cv.draw_line(274.0f, 214.0f, 486.0f, 214.0f, 2.4f, 234, 242, 236, 0.88f);
        cv.draw_line(296.0f, 226.0f, 296.0f, 68.0f,  2.4f, 234, 242, 236, 0.88f);
        for (int s = 0; s < 44; ++s) {
            const float t0 = static_cast<float>(s) / 44.0f;
            const float t1 = static_cast<float>(s + 1) / 44.0f;
            const float px0 = 296.0f + t0 * 176.0f;
            const float py0 = 214.0f - 4.0f * t0 * (1.0f - t0) * 124.0f;
            const float px1 = 296.0f + t1 * 176.0f;
            const float py1 = 214.0f - 4.0f * t1 * (1.0f - t1) * 124.0f;
            cv.draw_line(px0, py0, px1, py1, 3.6f, 252, 222, 84, 0.95f);
        }
        cv.fill_disc(384.0f, 90.0f, 5.5f, 252, 106, 98, 0.95f);
    } else if (chalkboard == SchoolChalkboardKind::DutyRoster) {
        cv.draw_text_centered(256.0f, 14.0f, 28.0f, "高三（2）班 · 卫生值日表", 248, 250, 242, 0.96f, true);
        // Structured 4-column x 3-row chalk grid
        cv.stroke_rect(26, 56, 486, 220, 2, 228, 238, 230, 0.82f);
        cv.draw_line(26.0f, 102.0f, 486.0f, 102.0f, 2.0f, 228, 238, 230, 0.78f);
        cv.draw_line(26.0f, 160.0f, 486.0f, 160.0f, 2.0f, 228, 238, 230, 0.65f);
        cv.draw_line(142.0f, 56.0f, 142.0f, 220.0f, 2.0f, 228, 238, 230, 0.72f);
        cv.draw_line(258.0f, 56.0f, 258.0f, 220.0f, 2.0f, 228, 238, 230, 0.72f);
        cv.draw_line(374.0f, 56.0f, 374.0f, 220.0f, 2.0f, 228, 238, 230, 0.72f);
        cv.draw_text_centered( 84.0f, 66.0f, 22.0f, "擦黑板", 252, 228, 108, 0.96f, true);
        cv.draw_text_centered(200.0f, 66.0f, 22.0f, "扫教室", 252, 228, 108, 0.96f, true);
        cv.draw_text_centered(316.0f, 66.0f, 22.0f, "倒垃圾", 252, 228, 108, 0.96f, true);
        cv.draw_text_centered(430.0f, 66.0f, 22.0f, "卫生评比", 252, 162, 140, 0.96f, true);
        cv.draw_text_centered( 84.0f, 118.0f, 22.0f, "一组", 238, 246, 240, 0.92f);
        cv.draw_text_centered(200.0f, 118.0f, 22.0f, "二组", 238, 246, 240, 0.92f);
        cv.draw_text_centered(316.0f, 118.0f, 22.0f, "三组", 238, 246, 240, 0.92f);
        cv.draw_text_centered(430.0f, 118.0f, 24.0f, "★★★", 252, 218, 86, 0.96f);
        cv.draw_text_centered( 84.0f, 176.0f, 22.0f, "四组", 238, 246, 240, 0.92f);
        cv.draw_text_centered(200.0f, 176.0f, 22.0f, "五组", 238, 246, 240, 0.92f);
        cv.draw_text_centered(316.0f, 176.0f, 22.0f, "六组", 238, 246, 240, 0.92f);
        cv.draw_text_centered(430.0f, 176.0f, 22.0f, "优秀!", 140, 242, 180, 0.96f, true);
    } else {
        // Playful Student Chalk Doodles!
        cv.draw_text(28.0f, 16.0f, 28.0f, "课间涂鸦 · 黄金抛物线!", 252, 228, 108, 0.96f, true);
        // Cute chalk stick-figure hero on left
        cv.stroke_circle(84.0f, 104.0f, 18.0f, 2.8f, 246, 250, 244, 0.94f);
        cv.draw_line(84.0f, 122.0f, 84.0f, 178.0f, 3.0f, 246, 250, 244, 0.94f);
        cv.draw_line(84.0f, 140.0f, 118.0f, 134.0f, 2.8f, 246, 250, 244, 0.94f);
        cv.draw_line(84.0f, 140.0f, 56.0f, 156.0f, 2.8f, 246, 250, 244, 0.94f);
        cv.draw_line(84.0f, 178.0f, 64.0f, 214.0f, 2.8f, 246, 250, 244, 0.94f);
        cv.draw_line(84.0f, 178.0f, 104.0f, 214.0f, 2.8f, 246, 250, 244, 0.94f);
        // Dashed golden parabola arc to a little target bucket!
        for (int s = 0; s < 16; ++s) {
            if (s % 2 == 1) continue;
            const float t0 = static_cast<float>(s) / 16.0f;
            const float t1 = static_cast<float>(s + 1) / 16.0f;
            cv.draw_line(118.0f + t0 * 176.0f, 152.0f - 4.0f * t0 * (1.0f - t0) * 66.0f,
                         118.0f + t1 * 176.0f, 152.0f - 4.0f * t1 * (1.0f - t1) * 66.0f,
                         3.4f, 252, 224, 88, 0.96f);
        }
        cv.stroke_rect(286, 154, 336, 214, 3, 180, 238, 252, 0.90f);
        // Smiling chalk sun & paper plane doodle on right
        cv.stroke_circle(438.0f, 76.0f, 22.0f, 2.6f, 252, 224, 92, 0.94f);
        cv.draw_line(356.0f, 118.0f, 444.0f, 134.0f, 2.6f, 242, 248, 244, 0.92f);
        cv.draw_line(356.0f, 118.0f, 412.0f, 152.0f, 2.6f, 242, 248, 244, 0.92f);
        cv.draw_line(412.0f, 152.0f, 444.0f, 134.0f, 2.6f, 242, 248, 244, 0.92f);
        cv.draw_text(330.0f, 178.0f, 24.0f, "走廊禁止奔跑!", 252, 136, 126, 0.95f, true);
    }

    // -------------------------------------------------------------------------
    // Region 2: Red Classroom Motto Banner (x: 0..256, y: 248..304)
    // -------------------------------------------------------------------------
    cv.fill_rect(0, 248, 256, 304, 178, 26, 28);
    cv.stroke_rect(4, 252, 252, 300, 2, 248, 212, 72, 0.92f);
    static constexpr const char* kMottos[3] = {
        "好好学习  天天向上",
        "走廊禁止奔跑",
        "向前一小步 文明一大步"
    };
    cv.draw_text_centered(128.0f, 262.0f, 24.0f, kMottos[motto_variant % 3u], 254, 226, 86, 0.98f, true);

    // -------------------------------------------------------------------------
    // Region 3: Retro Tuck Shop Signboard (x: 0..256, y: 312..368)
    // -------------------------------------------------------------------------
    cv.fill_rect(0, 312, 256, 368, 188, 34, 30);
    cv.stroke_rect(3, 315, 253, 365, 3, 252, 238, 186, 0.96f);
    cv.draw_text_centered(128.0f, 323.0f, 26.0f, "校园小卖部", 254, 228, 76, 0.98f, true);
    cv.draw_text_centered(128.0f, 349.0f, 13.0f, "汽水 · 酸梅汤 · 冰棍 · 零食", 254, 244, 224, 0.94f, false);

    // -------------------------------------------------------------------------
    // Region 4: Classroom Lintel Plaque (x: 0..128, y: 376..436)
    // -------------------------------------------------------------------------
    cv.fill_rect(0, 376, 128, 436, 24, 88, 50);
    cv.stroke_rect(4, 380, 124, 432, 2, 244, 248, 238, 0.92f);
    cv.draw_text_centered(64.0f, 392.0f, 22.0f, "高三（2）班", 254, 228, 86, 0.98f, true);

    // -------------------------------------------------------------------------
    // Region 5: Restroom Exterior Plaque (x: 132..256, y: 376..436)
    // -------------------------------------------------------------------------
    cv.fill_rect(132, 376, 256, 436, 26, 78, 162);
    cv.stroke_rect(136, 380, 252, 432, 2, 244, 248, 254, 0.94f);
    // Crisp white male stick icon + label
    cv.fill_disc(154.0f, 395.0f, 5.0f, 248, 250, 255);
    cv.fill_rect(149, 402, 160, 417, 248, 250, 255);
    cv.fill_rect(150, 417, 154, 426, 248, 250, 255);
    cv.fill_rect(155, 417, 159, 426, 248, 250, 255);
    cv.draw_text(168.0f, 393.0f, 21.0f, "男洗手间", 250, 252, 255, 0.98f, true);

    // -------------------------------------------------------------------------
    // Region 6: Hallway Bulletin Board (x: 264..512, y: 248..504)
    // -------------------------------------------------------------------------
    cv.fill_rect(264, 248, 512, 504, 34, 86, 56);
    cv.stroke_rect(268, 252, 508, 500, 3, 212, 184, 128, 0.85f);
    // Red header strip: 光荣榜 · 校园公告
    cv.fill_rect(274, 258, 502, 294, 182, 34, 32);
    cv.draw_text_centered(388.0f, 264.0f, 22.0f, "光荣榜 · 校园公告", 254, 232, 110, 0.98f, true);

    // 4 Colorful Pinned Notices with pushpins!
    // Notice 1 (Yellow): Exam / Honor Roll
    cv.fill_rect(278, 304, 382, 402, 250, 240, 182);
    cv.fill_disc(330.0f, 311.0f, 4.5f, 212, 42, 38);
    cv.draw_text_centered(330.0f, 320.0f, 16.0f, "卫生模范", 172, 36, 32, 0.95f, true);
    cv.draw_text(286.0f, 344.0f, 13.0f, "高三(2)班 ★", 46, 54, 52, 0.92f);
    cv.draw_text(286.0f, 364.0f, 13.0f, "男厕静音奖", 46, 54, 52, 0.92f);
    cv.draw_text(286.0f, 382.0f, 12.0f, "SSS 抛物线", 184, 96, 18, 0.94f, true);

    // Notice 2 (Pink): Recess / Tuck Shop Notice
    cv.fill_rect(392, 304, 498, 394, 252, 218, 216);
    cv.fill_disc(445.0f, 311.0f, 4.5f, 34, 122, 214);
    cv.draw_text_centered(445.0f, 320.0f, 16.0f, "课间通知", 156, 28, 52, 0.95f, true);
    cv.draw_text(400.0f, 344.0f, 13.0f, "小卖部上新", 52, 44, 48, 0.92f);
    cv.draw_text(400.0f, 364.0f, 13.0f, "冰袋酸梅汤", 52, 44, 48, 0.92f);

    // Notice 3 (Sky Blue): Class Timetable Grid
    cv.fill_rect(278, 412, 386, 494, 210, 238, 250);
    cv.fill_disc(332.0f, 419.0f, 4.5f, 44, 168, 72);
    cv.draw_text_centered(332.0f, 425.0f, 14.0f, "课程表", 24, 72, 128, 0.95f, true);
    for (int gy = 446; gy <= 486; gy += 12) {
        cv.draw_line(286.0f, static_cast<float>(gy), 378.0f, static_cast<float>(gy), 1.2f, 88, 128, 158, 0.72f);
    }
    for (int gx = 308; gx <= 360; gx += 24) {
        cv.draw_line(static_cast<float>(gx), 446.0f, static_cast<float>(gx), 486.0f, 1.2f, 88, 128, 158, 0.72f);
    }

    // Notice 4 (Cream): Sports / Safety Reminder
    cv.fill_rect(396, 404, 498, 494, 246, 244, 234);
    cv.fill_disc(447.0f, 411.0f, 4.5f, 232, 162, 24);
    cv.draw_text_centered(447.0f, 420.0f, 15.0f, "安全提示", 184, 42, 34, 0.95f, true);
    cv.draw_text(404.0f, 444.0f, 13.0f, "走廊禁奔跑", 48, 52, 50, 0.92f);
    cv.draw_text(404.0f, 464.0f, 13.0f, "勤洗手!", 26, 118, 72, 0.94f, true);

    // -------------------------------------------------------------------------
    // Region 7: Classroom Wall Clock Dial (x: 0..64, y: 444..508)
    //           Reflects active time-of-day mood (14:35 / 10:15 / 18:50)!
    // -------------------------------------------------------------------------
    cv.fill_rect(0, 444, 64, 508, 220, 214, 198);
    cv.fill_disc(32.0f, 476.0f, 29.0f, 52, 46, 42);
    cv.fill_disc(32.0f, 476.0f, 25.5f, 250, 248, 242);
    for (int h = 0; h < 12; ++h) {
        const float a = static_cast<float>(h) * (kTwoPi / 12.0f);
        const float ca = std::cos(a), sa = std::sin(a);
        const float r0 = (h % 3 == 0) ? 18.0f : 20.5f;
        cv.draw_line(32.0f + sa * r0, 476.0f - ca * r0, 32.0f + sa * 23.5f, 476.0f - ca * 23.5f,
                     (h % 3 == 0) ? 2.2f : 1.3f, 40, 42, 46);
    }
    float hour_val = 14.58f; // 14:35 Sunlit Afternoon
    float min_val  = 35.0f;
    if (mood == SchoolTimeMood::RainyRecess) { hour_val = 10.25f; min_val = 15.0f; }
    else if (mood == SchoolTimeMood::EveningDusk) { hour_val = 18.83f; min_val = 50.0f; }
    const float h_ang = (hour_val / 12.0f) * kTwoPi;
    const float m_ang = (min_val  / 60.0f) * kTwoPi;
    cv.draw_line(32.0f, 476.0f, 32.0f + std::sin(h_ang) * 12.5f, 476.0f - std::cos(h_ang) * 12.5f, 2.8f, 30, 32, 36);
    cv.draw_line(32.0f, 476.0f, 32.0f + std::sin(m_ang) * 18.0f, 476.0f - std::cos(m_ang) * 18.0f, 2.0f, 30, 32, 36);
    cv.fill_disc(32.0f, 476.0f, 2.6f, 212, 42, 36);

    return cv.export_gl_atlas();
}

// =============================================================================
// Textured 3D Quads for All Procedural Retro 90s School Graphics (door_pose space!)
// =============================================================================
[[nodiscard]] inline MeshData build_school_graphics_panels_mesh() {
    MeshData m;
    const Vec4 white{1.0f, 1.0f, 1.0f, 1.0f};

    // Helper: emits CCW quad with exact atlas pixel rect [px0..px1] x [py0..py1] (top-down pixels -> OpenGL v)
    auto add_atlas_quad = [&](Vec3 bl, Vec3 br, Vec3 tr, Vec3 tl,
                              float px0, float py0, float px1, float py1) {
        const float u0 = px0 / 512.0f;
        const float u1 = px1 / 512.0f;
        const float v_top = 1.0f - (py0 / 512.0f);
        const float v_bot = 1.0f - (py1 / 512.0f);
        const Vec3 n = normalize_safe(cross(br - bl, tl - bl), {0.0f, 0.0f, 1.0f});
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({bl, n, white, {u0, v_bot}});
        m.vertices.push_back({br, n, white, {u1, v_bot}});
        m.vertices.push_back({tr, n, white, {u1, v_top}});
        m.vertices.push_back({tl, n, white, {u0, v_top}});
        m.indices.push_back(base + 0u); m.indices.push_back(base + 1u); m.indices.push_back(base + 2u);
        m.indices.push_back(base + 0u); m.indices.push_back(base + 2u); m.indices.push_back(base + 3u);
    };

    // 1. Classroom Green Chalkboard (x = -5.684, facing +X into classroom: left = +Z (6.84), right = -Z (3.56)!)
    add_atlas_quad(
        {-5.684f, 1.07f, 6.84f}, {-5.684f, 1.07f, 3.56f},
        {-5.684f, 2.21f, 3.56f}, {-5.684f, 2.21f, 6.84f},
        2.0f, 2.0f, 510.0f, 238.0f);

    // 2. Classroom Red Motto Banner above chalkboard (x = -5.688, facing +X)
    add_atlas_quad(
        {-5.688f, 2.36f, 6.52f}, {-5.688f, 2.36f, 3.88f},
        {-5.688f, 2.65f, 3.88f}, {-5.688f, 2.65f, 6.52f},
        1.0f, 249.0f, 255.0f, 303.0f);

    // 3. Retro Tuck Shop Signboard (z = 0.200, facing +Z into hallway; viewer looks -Z so left = -X, right = +X!)
    add_atlas_quad(
        {1.66f, 2.49f, 0.200f}, {4.34f, 2.49f, 0.200f},
        {4.34f, 2.83f, 0.200f}, {1.66f, 2.83f, 0.200f},
        1.0f, 313.0f, 255.0f, 367.0f);

    // 4. Classroom Lintel Plaque ("高三（2）班", z = 2.714, facing -Z toward hallway; viewer looks +Z so left = +X, right = -X!)
    add_atlas_quad(
        {-2.24f, 2.40f, 2.714f}, {-3.26f, 2.40f, 2.714f},
        {-3.26f, 2.65f, 2.714f}, {-2.24f, 2.65f, 2.714f},
        1.0f, 377.0f, 127.0f, 435.0f);

    // 5. Restroom Exterior Plaque ("男洗手间", z = 0.122, facing +Z into hallway; viewer looks -Z so left = -X, right = +X!)
    add_atlas_quad(
        {-0.42f, 2.33f, 0.122f}, {0.42f, 2.33f, 0.122f},
        { 0.42f, 2.55f, 0.122f}, {-0.42f, 2.55f, 0.122f},
        133.0f, 377.0f, 255.0f, 435.0f);

    // 6. Hallway Bulletin Board ("光荣榜 · 校园公告", z = 0.138, facing +Z into hallway; left = -X, right = +X!)
    add_atlas_quad(
        {4.86f, 1.18f, 0.138f}, {6.24f, 1.18f, 0.138f},
        {6.24f, 2.06f, 0.138f}, {4.86f, 2.06f, 0.138f},
        265.0f, 249.0f, 511.0f, 503.0f);

    // 7. Classroom Wall Clock Face (x = -5.680, facing +X, mounted high right of chalkboard)
    add_atlas_quad(
        {-5.680f, 2.36f, 7.26f}, {-5.680f, 2.36f, 6.86f},
        {-5.680f, 2.76f, 6.86f}, {-5.680f, 2.76f, 7.26f},
        2.0f, 446.0f, 62.0f, 506.0f);

    return m;
}

} // namespace gp::app::school_gfx
