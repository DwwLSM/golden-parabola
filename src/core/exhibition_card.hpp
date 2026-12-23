#pragma once
// =============================================================================
// src/core/exhibition_card.hpp — Pure CPU RGBA Software Renderer for Art Cards
// =============================================================================
// 1. State Invariants:
//    - Output buffer is ALWAYS `kWidth * kHeight * 4` bytes (480 x 640 RGBA8).
//    - Rendering happens 100% on CPU from recorded impact points & decibel
//      history; ZERO GPU FBO or glReadPixels readbacks anywhere!
//    - Every card embeds the fair input tag (`[Desktop]` / `[Touch]`), seed,
//      drink ID, Style Rank, trajectory art, dB waveform, and optional red
//      `[PROPERTY SPONSORED]` stamp when rescue ad was used.
// 2. Ownership & Boundaries:
//    - Pure headless CPU rasterizer in src/core/. Desktop writes PNG via
//      stb_image_write.h; Web copies RGBA directly onto an HTML5 Canvas.
// 3. Concurrency & Performance Contract:
//    - Called once at end-of-round (cold path); takes < 2 ms on CPU.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER rely on WebGL preserveDrawingBuffer or GPU readback for cards.
// =============================================================================

#include "compat.hpp"
#include "math.hpp"
#include "style_meter.hpp"
#include "urinal_sdf.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace gp {

struct CardTrajectoryDot {
    float norm_x{0.5f}; // [0, 1] across urinal canvas
    float norm_y{0.5f}; // [0, 1] top-to-bottom
    HitZone zone{HitZone::SilentSide};
    bool masked{false};
};

struct CardDecibelSample {
    float raw_db{28.0f};
    float penalized_db{28.0f};
    bool masked{false};
};

struct ExhibitionCardInput {
    uint64_t seed{0};
    uint32_t round_index{1};
    int64_t score{0};
    StyleRank rank{StyleRank::B};
    std::string fair_tag{"[Desktop]"};
    std::string drink_id{"tap_water"};
    bool sponsored_stamp{false};
    bool daily_toilet{false};
    bool unwashed_escape{false};
    bool clean_wash_exit{false};
    Vec4 stream_color{0.96f, 0.78f, 0.18f, 1.0f};
    ExhibitionArtMeta art_meta{};
    std::vector<CardTrajectoryDot> dots;
    std::vector<CardDecibelSample> db_wave;
};

struct RgbaImage {
    uint32_t width{0};
    uint32_t height{0};
    std::vector<uint8_t> pixels; // RGBA8 tightly packed
};

namespace card_detail {

struct Color8 {
    uint8_t r, g, b, a;
};

// Minimal 5x7 uppercase ASCII + digits + punctuation bitmap font (zero external font dependency)
inline std::array<uint8_t, 7> glyph_5x7(char c) noexcept {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    switch (c) {
        case 'A': return {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
        case 'B': return {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E};
        case 'C': return {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
        case 'D': return {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C};
        case 'E': return {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
        case 'F': return {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10};
        case 'G': return {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F};
        case 'H': return {0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
        case 'I': return {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E};
        case 'J': return {0x07,0x02,0x02,0x02,0x12,0x12,0x0C};
        case 'K': return {0x11,0x12,0x14,0x18,0x14,0x12,0x11};
        case 'L': return {0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
        case 'M': return {0x11,0x1B,0x15,0x15,0x11,0x11,0x11};
        case 'N': return {0x11,0x19,0x15,0x13,0x11,0x11,0x11};
        case 'O': return {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
        case 'P': return {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
        case 'Q': return {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D};
        case 'R': return {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
        case 'S': return {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
        case 'T': return {0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
        case 'U': return {0x11,0x11,0x11,0x11,0x11,0x11,0x0E};
        case 'V': return {0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
        case 'W': return {0x11,0x11,0x11,0x15,0x15,0x1B,0x11};
        case 'X': return {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11};
        case 'Y': return {0x11,0x11,0x0A,0x04,0x04,0x04,0x04};
        case 'Z': return {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F};
        case '0': return {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E};
        case '1': return {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E};
        case '2': return {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F};
        case '3': return {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E};
        case '4': return {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02};
        case '5': return {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E};
        case '6': return {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E};
        case '7': return {0x1F,0x01,0x02,0x04,0x08,0x08,0x08};
        case '8': return {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E};
        case '9': return {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C};
        case '.': return {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C};
        case ',': return {0x00,0x00,0x00,0x00,0x04,0x04,0x08};
        case ':': return {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00};
        case '-': return {0x00,0x00,0x00,0x1F,0x00,0x00,0x00};
        case '_': return {0x00,0x00,0x00,0x00,0x00,0x00,0x1F};
        case '[': return {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E};
        case ']': return {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E};
        case '!': return {0x04,0x04,0x04,0x04,0x04,0x00,0x04};
        case '#': return {0x0A,0x1F,0x0A,0x0A,0x1F,0x0A,0x00};
        case '/': return {0x01,0x02,0x02,0x04,0x08,0x08,0x10};
        case ' ':
        default:  return {0x00,0x00,0x00,0x00,0x00,0x00,0x00};
    }
}

class Canvas {
public:
    Canvas(uint32_t w, uint32_t h) : img_{w, h, std::vector<uint8_t>(static_cast<std::size_t>(w) * h * 4u, 255u)} {}

    void blend_px(int x, int y, Color8 c) noexcept {
        if (x < 0 || y < 0 || x >= static_cast<int>(img_.width) || y >= static_cast<int>(img_.height)) return;
        const std::size_t idx = (static_cast<std::size_t>(y) * img_.width + static_cast<std::size_t>(x)) * 4u;
        const float a = static_cast<float>(c.a) / 255.0f;
        const float inv = 1.0f - a;
        img_.pixels[idx + 0] = static_cast<uint8_t>(c.r * a + img_.pixels[idx + 0] * inv);
        img_.pixels[idx + 1] = static_cast<uint8_t>(c.g * a + img_.pixels[idx + 1] * inv);
        img_.pixels[idx + 2] = static_cast<uint8_t>(c.b * a + img_.pixels[idx + 2] * inv);
        img_.pixels[idx + 3] = 255u;
    }

    void fill_rect(int x, int y, int w, int h, Color8 c) noexcept {
        for (int yy = y; yy < y + h; ++yy) {
            for (int xx = x; xx < x + w; ++xx) {
                blend_px(xx, yy, c);
            }
        }
    }

    void stroke_rect(int x, int y, int w, int h, int t, Color8 c) noexcept {
        fill_rect(x, y, w, t, c);
        fill_rect(x, y + h - t, w, t, c);
        fill_rect(x, y, t, h, c);
        fill_rect(x + w - t, y, t, h, c);
    }

    void fill_circle(int cx, int cy, int r, Color8 c) noexcept {
        const int r2 = r * r;
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (dx * dx + dy * dy <= r2) {
                    blend_px(cx + dx, cy + dy, c);
                }
            }
        }
    }

    void draw_line(int x0, int y0, int x1, int y1, Color8 c) noexcept {
        int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
        int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;
        for (;;) {
            blend_px(x0, y0, c);
            if (x0 == x1 && y0 == y1) break;
            const int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }

    void draw_text(int x, int y, std::string_view text, int scale, Color8 c) noexcept {
        int cur_x = x;
        for (char ch : text) {
            const auto g = glyph_5x7(ch);
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if ((g[static_cast<std::size_t>(row)] & (1u << (4 - col))) != 0u) {
                        fill_rect(cur_x + col * scale, y + row * scale, scale, scale, c);
                    }
                }
            }
            cur_x += 6 * scale;
        }
    }

    [[nodiscard]] RgbaImage release() noexcept { return std::move(img_); }

private:
    RgbaImage img_;
};

} // namespace card_detail

[[nodiscard]] inline RgbaImage render_exhibition_card_cpu(const ExhibitionCardInput& in) {
    using namespace card_detail;
    constexpr uint32_t kW = 480;
    constexpr uint32_t kH = 640;

    Canvas cv(kW, kH);

    // 1. Museum archival warm ivory paper + cool institutional matte frame
    cv.fill_rect(0, 0, kW, kH, Color8{244, 241, 232, 255});
    cv.stroke_rect(12, 12, kW - 24, kH - 24, 3, Color8{46, 62, 54, 255});
    cv.stroke_rect(20, 20, kW - 40, kH - 40, 1, Color8{148, 164, 154, 255});

    // Header Museum Plaque
    cv.draw_text(34, 34, "CONTEMPORARY FLUID ART EXHIBITION", 2, Color8{42, 58, 50, 255});
    cv.fill_rect(34, 54, kW - 68, 2, Color8{180, 190, 182, 255});

    // 2. Central Abstract Art Canvas (Urinal Minimalist Projection)
    const int art_x = 34;
    const int art_y = 68;
    const int art_w = kW - 68;
    const int art_h = 310;
    cv.fill_rect(art_x, art_y, art_w, art_h, Color8{232, 238, 233, 255});
    cv.stroke_rect(art_x, art_y, art_w, art_h, 2, Color8{110, 128, 118, 255});

    // Subtle institutional square tile grid
    for (int gx = art_x + 32; gx < art_x + art_w; gx += 32) {
        cv.fill_rect(gx, art_y + 2, 1, art_h - 4, Color8{214, 224, 217, 255});
    }
    for (int gy = art_y + 32; gy < art_y + art_h; gy += 32) {
        cv.fill_rect(art_x + 2, gy, art_w - 4, 1, Color8{214, 224, 217, 255});
    }

    // Minimalist porcelain urinal silhouette & water pit circle
    const int u_cx = art_x + art_w / 2;
    const int u_cy = art_y + art_h / 2;
    cv.fill_circle(u_cx, u_cy - 10, 108, Color8{248, 249, 250, 255});
    cv.fill_circle(u_cx, u_cy + 58, 42, Color8{206, 228, 236, 255});

    // Stream impact trajectory painting
    const uint8_t sr = static_cast<uint8_t>(clamp_val(in.stream_color.x * 255.0f, 0.0f, 255.0f));
    const uint8_t sg = static_cast<uint8_t>(clamp_val(in.stream_color.y * 255.0f, 0.0f, 255.0f));
    const uint8_t sb = static_cast<uint8_t>(clamp_val(in.stream_color.z * 255.0f, 0.0f, 255.0f));

    int prev_x = -1, prev_y = -1;
    for (const auto& d : in.dots) {
        const int px = art_x + 24 + static_cast<int>(clamp_val(d.norm_x, 0.0f, 1.0f) * static_cast<float>(art_w - 48));
        const int py = art_y + 24 + static_cast<int>(clamp_val(d.norm_y, 0.0f, 1.0f) * static_cast<float>(art_h - 48));
        Color8 col{sr, sg, sb, 180};
        int rad = 4;
        if (d.zone == HitZone::BonusRing) {
            col = Color8{245, 165, 22, 225};
            rad = 7;
        } else if (d.zone == HitZone::TargetFly) {
            col = Color8{56, 198, 92, 230};
            rad = 6;
        } else if (d.zone == HitZone::FloorOut) {
            col = Color8{212, 68, 62, 200};
            rad = 6;
        } else if (d.masked) {
            col = Color8{255, 196, 48, 210};
            rad = 5;
        }
        cv.fill_circle(px, py, rad, col);
        if (prev_x >= 0) {
            cv.draw_line(prev_x, prev_y, px, py, Color8{col.r, col.g, col.b, 120});
        }
        prev_x = px;
        prev_y = py;
    }

    // Style Rank Seal (top-right inside artwork)
    cv.fill_rect(art_x + art_w - 86, art_y + 12, 74, 48, Color8{34, 48, 42, 240});
    cv.stroke_rect(art_x + art_w - 86, art_y + 12, 74, 48, 2, Color8{242, 196, 56, 255});
    cv.draw_text(art_x + art_w - 74, art_y + 24, style_rank_label(in.rank), 3, Color8{250, 210, 62, 255});

    // Optional Property-Sponsored Red Stamp (honest fairness disclosure!)
    if (in.sponsored_stamp) {
        cv.stroke_rect(art_x + 14, art_y + 14, 186, 30, 2, Color8{198, 42, 42, 220});
        cv.draw_text(art_x + 22, art_y + 23, "PROPERTY SPONSORED", 1, Color8{198, 42, 42, 235});
    }

    // Optional Unwashed Escape or Hygiene Certified comedy badge!
    if (in.unwashed_escape) {
        cv.fill_rect(art_x + 14, art_y + art_h - 42, 174, 28, Color8{178, 36, 32, 228});
        cv.stroke_rect(art_x + 14, art_y + art_h - 42, 174, 28, 2, Color8{255, 224, 130, 240});
        cv.draw_text(art_x + 22, art_y + art_h - 32, "UNWASHED ESCAPE!", 1, Color8{255, 245, 220, 255});
    } else if (in.clean_wash_exit) {
        cv.fill_rect(art_x + 14, art_y + art_h - 42, 178, 28, Color8{26, 132, 76, 222});
        cv.stroke_rect(art_x + 14, art_y + art_h - 42, 178, 28, 2, Color8{158, 248, 192, 240});
        cv.draw_text(art_x + 22, art_y + art_h - 32, "HYGIENE CERTIFIED", 1, Color8{236, 255, 244, 255});
    }

    // 3. Acoustic Decibel Waveform Strip (Raw dB vs Masked Penalized dB)
    const int wave_x = 34;
    const int wave_y = 392;
    const int wave_w = kW - 68;
    const int wave_h = 84;
    cv.fill_rect(wave_x, wave_y, wave_w, wave_h, Color8{26, 36, 32, 255});
    cv.stroke_rect(wave_x, wave_y, wave_w, wave_h, 1, Color8{92, 118, 104, 255});
    cv.draw_text(wave_x + 8, wave_y + 6, "ACOUSTIC DB CURVE (RAW / MASKED)", 1, Color8{166, 196, 178, 255});

    if (!in.db_wave.empty()) {
        const std::size_t n = in.db_wave.size();
        for (std::size_t i = 0; i < n; ++i) {
            const int x = wave_x + 8 + static_cast<int>((static_cast<float>(i) / static_cast<float>(std::max<std::size_t>(1, n - 1))) * static_cast<float>(wave_w - 16));
            const float raw_norm = clamp_val((in.db_wave[i].raw_db - 28.0f) / 60.0f, 0.0f, 1.0f);
            const float pen_norm = clamp_val((in.db_wave[i].penalized_db - 28.0f) / 60.0f, 0.0f, 1.0f);
            const int base_y = wave_y + wave_h - 8;
            const int h_raw = static_cast<int>(raw_norm * 56.0f);
            const int h_pen = static_cast<int>(pen_norm * 56.0f);

            if (in.db_wave[i].masked) {
                cv.fill_rect(x, wave_y + 20, 2, wave_h - 28, Color8{245, 190, 42, 48});
            }
            cv.fill_rect(x, base_y - h_raw, 2, h_raw, Color8{102, 134, 120, 180});
            cv.fill_rect(x, base_y - h_pen, 2, h_pen, Color8{246, 206, 68, 255});
        }
    }

    // 4. Museum Label Footer (Title, Critique, Score, Seed, Drink, Fair Tag)
    const int foot_y = 492;
    std::string title_line = in.art_meta.title_ascii;
    if (title_line.size() > 33) title_line.resize(33);
    cv.draw_text(34, foot_y, title_line, 2, Color8{32, 44, 38, 255});

    std::string crit_line = in.art_meta.critique_ascii;
    if (crit_line.size() > 54) crit_line.resize(54);
    cv.draw_text(34, foot_y + 24, crit_line, 1, Color8{92, 106, 98, 255});

    cv.fill_rect(34, foot_y + 42, kW - 68, 1, Color8{186, 194, 188, 255});

    const std::string score_line = "SCORE: " + std::to_string(in.score) + "   ROUND " + std::to_string(in.round_index);
    cv.draw_text(34, foot_y + 54, score_line, 2, Color8{36, 52, 44, 255});

    std::string meta_line = in.fair_tag + "  DRINK:" + in.drink_id;
    if (in.daily_toilet) meta_line += "  [DAILY]";
    if (meta_line.size() > 58) meta_line.resize(58);
    cv.draw_text(34, foot_y + 80, meta_line, 1, Color8{78, 94, 86, 255});

    const std::string seed_line = "SEED: V1/" + std::to_string(in.seed) + "   GOLDEN PARABOLA";
    cv.draw_text(34, foot_y + 98, seed_line, 1, Color8{118, 130, 122, 255});

    return cv.release();
}

} // namespace gp
