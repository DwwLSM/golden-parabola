#pragma once
// =============================================================================
// src/app/font_atlas.hpp — Wired stb_truetype UTF-8 CJK+ASCII Font Atlas Renderer
// =============================================================================
// 1. State Invariants:
//    - Loads the SIL OFL subsetted font (`assets/fonts/gp_ui_subset.ttf`,
//      generated & verified by `tools/subset_fonts.py`) via `stb_truetype.h`.
//    - Packs rasterized glyphs into a single 1024x1024 RGBA8 shelf atlas
//      (white RGB + antialiased alpha) compatible across OpenGL 3.3/4.1 Core,
//      WebGL 2, and GLES 3.0 with zero swizzle quirks.
//    - Once visible glyphs are cached, steady-state rendering performs ZERO
//      texture uploads and submits all text in a single batched draw call.
// 2. Ownership & Boundaries:
//    - Owned by AppState on the heap; interacts exclusively with
//      `rhi::IRenderBackend` (no direct GL calls).
// 3. Concurrency & Performance Contract:
//    - Main render thread only; pre-reserved vertex buffer (`quads_`) avoids
//      per-frame heap allocations after warmup.
// 4. Anti-Patterns / Do-Not List:
//    - Do NOT bundle multi-megabyte full CJK fonts; always subset via
//      `tools/subset_fonts.py`.
//    - Do NOT call `stbtt_GetCodepointBitmap` every frame for cached glyphs.
// =============================================================================

#include "core/compat.hpp"
#include "core/math.hpp"
#include "rhi/rhi.hpp"

#if !defined(GP_NO_STB_TRUETYPE_IMPL) && !defined(GP_STBTT_IMPL_DEFINED)
#define GP_STBTT_IMPL_DEFINED 1
#define STB_TRUETYPE_IMPLEMENTATION
#endif
#include <stb_truetype.h>
#ifdef STB_TRUETYPE_IMPLEMENTATION
#undef STB_TRUETYPE_IMPLEMENTATION
#endif

#include <cmath>
#include <cstdio>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace gp::app {

class FontAtlasRenderer {
public:
    static constexpr uint32_t kAtlasW = 1024;
    static constexpr uint32_t kAtlasH = 1024;
    static constexpr float kBakePixelHeight = 28.0f;

    [[nodiscard]] bool init(rhi::IRenderBackend& rhi, const std::string& font_path) {
        std::FILE* fp = std::fopen(font_path.c_str(), "rb");
        if (!fp) {
            std::fprintf(stderr, "[FontAtlas] Cannot open subset font: %s\n", font_path.c_str());
            return false;
        }
        std::fseek(fp, 0, SEEK_END);
        const long sz = std::ftell(fp);
        std::fseek(fp, 0, SEEK_SET);
        if (sz <= 0) {
            std::fclose(fp);
            return false;
        }
        ttf_bytes_.resize(static_cast<std::size_t>(sz));
        const std::size_t rd = std::fread(ttf_bytes_.data(), 1, ttf_bytes_.size(), fp);
        std::fclose(fp);
        if (rd != ttf_bytes_.size()) return false;

        if (!stbtt_InitFont(&font_info_, ttf_bytes_.data(), stbtt_GetFontOffsetForIndex(ttf_bytes_.data(), 0))) {
            std::fprintf(stderr, "[FontAtlas] stbtt_InitFont failed for %s\n", font_path.c_str());
            return false;
        }

        bake_scale_ = stbtt_ScaleForPixelHeight(&font_info_, kBakePixelHeight);
        int asc = 0, desc = 0, lg = 0;
        stbtt_GetFontVMetrics(&font_info_, &asc, &desc, &lg);
        ascent_px_ = static_cast<float>(asc) * bake_scale_;
        line_height_px_ = static_cast<float>(asc - desc + lg) * bake_scale_;

        atlas_rgba_.assign(static_cast<std::size_t>(kAtlasW) * kAtlasH * 4u, 0u);
        texture_ = rhi.create_texture_rgba8(kAtlasW, kAtlasH, atlas_rgba_.data(), true);
        quads_.reserve(8192);
        glyphs_.reserve(1024);

        // Pre-warm printable ASCII so frame 1 is immediately ready
        for (uint32_t cp = 32; cp < 127; ++cp) {
            (void)get_or_rasterize(cp);
        }
        ready_ = texture_.valid();
        return ready_;
    }

    [[nodiscard]] bool ready() const noexcept { return ready_; }

    void begin_batch() noexcept {
        quads_.clear();
    }

    [[nodiscard]] float measure_width(std::string_view utf8, float pixel_size) {
        if (!ready_) return 0.0f;
        const float scale = pixel_size / kBakePixelHeight;
        float w = 0.0f;
        std::size_t i = 0;
        while (i < utf8.size()) {
            const uint32_t cp = decode_utf8(utf8, i);
            if (cp == '\n') break;
            if (const Glyph* g = get_or_rasterize(cp)) {
                w += g->advance * scale;
            }
        }
        return w;
    }

    void draw_text(float x, float y, float pixel_size, std::string_view utf8, Vec4 color, bool drop_shadow = true) {
        if (!ready_ || utf8.empty()) return;
        if (drop_shadow) {
            emit_text_raw(x + 1.5f, y + 1.5f, pixel_size, utf8, {0.02f, 0.04f, 0.03f, color.w * 0.85f});
        }
        emit_text_raw(x, y, pixel_size, utf8, color);
    }

    void draw_text_centered(float cx, float y, float pixel_size, std::string_view utf8, Vec4 color, bool drop_shadow = true) {
        const float w = measure_width(utf8, pixel_size);
        draw_text(cx - w * 0.5f, y, pixel_size, utf8, color, drop_shadow);
    }

    // Multi-line CJK/ASCII wrapping helper; returns final Y coordinate after last line
    float draw_text_wrapped(float x, float y, float max_width, float pixel_size, std::string_view utf8, Vec4 color, bool drop_shadow = true) {
        if (!ready_ || utf8.empty()) return y;
        const float scale = pixel_size / kBakePixelHeight;
        const float line_step = std::fmax(pixel_size * 1.28f, line_height_px_ * scale);

        std::size_t line_start = 0;
        float cur_w = 0.0f;
        float cur_y = y;

        std::size_t i = 0;
        while (i < utf8.size()) {
            const std::size_t prev_i = i;
            const uint32_t cp = decode_utf8(utf8, i);
            if (cp == '\n') {
                draw_text(x, cur_y, pixel_size, utf8.substr(line_start, prev_i - line_start), color, drop_shadow);
                cur_y += line_step;
                line_start = i;
                cur_w = 0.0f;
                continue;
            }
            const Glyph* g = get_or_rasterize(cp);
            const float adv = g ? g->advance * scale : pixel_size * 0.5f;
            if (cur_w + adv > max_width && prev_i > line_start) {
                draw_text(x, cur_y, pixel_size, utf8.substr(line_start, prev_i - line_start), color, drop_shadow);
                cur_y += line_step;
                line_start = prev_i;
                cur_w = adv;
            } else {
                cur_w += adv;
            }
        }
        if (line_start < utf8.size()) {
            draw_text(x, cur_y, pixel_size, utf8.substr(line_start), color, drop_shadow);
            cur_y += line_step;
        }
        return cur_y;
    }

    void flush(rhi::IRenderBackend& rhi, int vp_w, int vp_h) noexcept {
        if (!ready_ || quads_.empty()) return;
        if (atlas_dirty_) {
            rhi.update_texture_rgba8(texture_, kAtlasW, kAtlasH, atlas_rgba_.data());
            atlas_dirty_ = false;
        }
        rhi.draw_textured_triangles(texture_, quads_, vp_w, vp_h);
        quads_.clear();
    }

private:
    struct Glyph {
        float u0{0}, v0{0}, u1{0}, v1{0};
        float xoff{0}, yoff{0};
        float w{0}, h{0};
        float advance{0};
    };

    static uint32_t decode_utf8(std::string_view s, std::size_t& idx) noexcept {
        const uint8_t b0 = static_cast<uint8_t>(s[idx++]);
        if (b0 < 0x80u) return b0;
        if ((b0 & 0xE0u) == 0xC0u && idx < s.size()) {
            const uint8_t b1 = static_cast<uint8_t>(s[idx++]);
            return ((b0 & 0x1Fu) << 6u) | (b1 & 0x3Fu);
        }
        if ((b0 & 0xF0u) == 0xE0u && idx + 1 < s.size()) {
            const uint8_t b1 = static_cast<uint8_t>(s[idx++]);
            const uint8_t b2 = static_cast<uint8_t>(s[idx++]);
            return ((b0 & 0x0Fu) << 12u) | ((b1 & 0x3Fu) << 6u) | (b2 & 0x3Fu);
        }
        if ((b0 & 0xF8u) == 0xF0u && idx + 2 < s.size()) {
            const uint8_t b1 = static_cast<uint8_t>(s[idx++]);
            const uint8_t b2 = static_cast<uint8_t>(s[idx++]);
            const uint8_t b3 = static_cast<uint8_t>(s[idx++]);
            return ((b0 & 0x07u) << 18u) | ((b1 & 0x3Fu) << 12u) | ((b2 & 0x3Fu) << 6u) | (b3 & 0x3Fu);
        }
        return '?';
    }

    const Glyph* get_or_rasterize(uint32_t cp) {
        if (auto it = glyphs_.find(cp); it != glyphs_.end()) {
            return &it->second;
        }
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&font_info_, static_cast<int>(cp), &adv, &lsb);

        int gw = 0, gh = 0, xoff = 0, yoff = 0;
        unsigned char* bmp = stbtt_GetCodepointBitmap(
            &font_info_, 0.0f, bake_scale_, static_cast<int>(cp), &gw, &gh, &xoff, &yoff);

        Glyph g{};
        g.advance = static_cast<float>(adv) * bake_scale_;
        g.xoff = static_cast<float>(xoff);
        g.yoff = static_cast<float>(yoff);
        g.w = static_cast<float>(gw);
        g.h = static_cast<float>(gh);

        if (bmp && gw > 0 && gh > 0) {
            constexpr uint32_t kPad = 2;
            if (shelf_x_ + static_cast<uint32_t>(gw) + kPad >= kAtlasW) {
                shelf_x_ = kPad;
                shelf_y_ += shelf_row_h_ + kPad;
                shelf_row_h_ = 0;
            }
            if (shelf_y_ + static_cast<uint32_t>(gh) + kPad < kAtlasH) {
                for (int row = 0; row < gh; ++row) {
                    const uint32_t dst_y = shelf_y_ + static_cast<uint32_t>(row);
                    for (int col = 0; col < gw; ++col) {
                        const uint32_t dst_x = shelf_x_ + static_cast<uint32_t>(col);
                        const std::size_t off = (static_cast<std::size_t>(dst_y) * kAtlasW + dst_x) * 4u;
                        atlas_rgba_[off + 0] = 255u;
                        atlas_rgba_[off + 1] = 255u;
                        atlas_rgba_[off + 2] = 255u;
                        atlas_rgba_[off + 3] = bmp[row * gw + col];
                    }
                }
                g.u0 = static_cast<float>(shelf_x_) / static_cast<float>(kAtlasW);
                g.v0 = static_cast<float>(shelf_y_) / static_cast<float>(kAtlasH);
                g.u1 = static_cast<float>(shelf_x_ + static_cast<uint32_t>(gw)) / static_cast<float>(kAtlasW);
                g.v1 = static_cast<float>(shelf_y_ + static_cast<uint32_t>(gh)) / static_cast<float>(kAtlasH);

                shelf_x_ += static_cast<uint32_t>(gw) + kPad;
                if (static_cast<uint32_t>(gh) > shelf_row_h_) shelf_row_h_ = static_cast<uint32_t>(gh);
                atlas_dirty_ = true;
            }
        }
        if (bmp) stbtt_FreeBitmap(bmp, nullptr);

        auto [it, _] = glyphs_.emplace(cp, g);
        return &it->second;
    }

    void emit_text_raw(float x, float y, float pixel_size, std::string_view utf8, Vec4 color) {
        const float scale = pixel_size / kBakePixelHeight;
        const float baseline_y = y + ascent_px_ * scale;
        float pen_x = x;

        std::size_t i = 0;
        while (i < utf8.size()) {
            const uint32_t cp = decode_utf8(utf8, i);
            if (cp == '\n') break;
            const Glyph* g = get_or_rasterize(cp);
            if (!g) continue;
            if (g->w > 0.0f && g->h > 0.0f) {
                const float x0 = pen_x + g->xoff * scale;
                const float y0 = baseline_y + g->yoff * scale;
                const float x1 = x0 + g->w * scale;
                const float y1 = y0 + g->h * scale;
                quads_.push_back({{x0, y0}, {g->u0, g->v0}, color});
                quads_.push_back({{x1, y0}, {g->u1, g->v0}, color});
                quads_.push_back({{x1, y1}, {g->u1, g->v1}, color});
                quads_.push_back({{x0, y0}, {g->u0, g->v0}, color});
                quads_.push_back({{x1, y1}, {g->u1, g->v1}, color});
                quads_.push_back({{x0, y1}, {g->u0, g->v1}, color});
            }
            pen_x += g->advance * scale;
        }
    }

    bool ready_{false};
    bool atlas_dirty_{false};
    std::vector<uint8_t> ttf_bytes_;
    stbtt_fontinfo font_info_{};
    float bake_scale_{1.0f};
    float ascent_px_{20.0f};
    float line_height_px_{28.0f};

    std::vector<uint8_t> atlas_rgba_;
    rhi::TextureHandle texture_{};
    uint32_t shelf_x_{2};
    uint32_t shelf_y_{2};
    uint32_t shelf_row_h_{0};

    std::unordered_map<uint32_t, Glyph> glyphs_;
    std::vector<rhi::Vertex2DTex> quads_;
};

} // namespace gp::app
