// =============================================================================
// src/app/urban_circuit/urban_circuit_builder.cpp — 5th Venue "Urban Circuit"
//   Expanded 210m x 195m Modern Metropolis, Multi-Tier Skyscrapers w/ Ground
//   Commercial Podiums, 8 Seamlessly Enterable Walk-In Shops, Physical City-Edge
//   Boundaries, Sleek Anime Sports Coupe, 7 Deadly Sins Clues & Dawn Overpass
// =============================================================================

#include "app/urban_circuit/urban_circuit_builder.hpp"
#include "app/mega_venues/interior_mapping.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gp::app::urban_circuit {

namespace {

using namespace gp::app::mega_venues;

inline void add_sphere(MeshData& m, Vec3 c, float r, int slices, int stacks, Vec4 col) {
    m.add_ellipsoid(c, {r, r, r}, stacks, slices, col);
}

inline Vec4 lerp_col4(Vec4 a, Vec4 b, float t) noexcept {
    return {lerp_f(a.x, b.x, t), lerp_f(a.y, b.y, t), lerp_f(a.z, b.z, t), lerp_f(a.w, b.w, t)};
}

// Minimal 5x7 uppercase bitmap font for crisp procedural neon signage (zero external font I/O)
inline uint8_t glyph_row(char ch, int row) noexcept {
    if (row < 0 || row >= 7) return 0u;
    switch (ch) {
        case '0': { static constexpr uint8_t g[7]{0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; return g[row]; }
        case '1': { static constexpr uint8_t g[7]{0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; return g[row]; }
        case '2': { static constexpr uint8_t g[7]{0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}; return g[row]; }
        case '3': { static constexpr uint8_t g[7]{0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; return g[row]; }
        case '4': { static constexpr uint8_t g[7]{0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; return g[row]; }
        case '5': { static constexpr uint8_t g[7]{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}; return g[row]; }
        case '6': { static constexpr uint8_t g[7]{0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}; return g[row]; }
        case '7': { static constexpr uint8_t g[7]{0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; return g[row]; }
        case '8': { static constexpr uint8_t g[7]{0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; return g[row]; }
        case '9': { static constexpr uint8_t g[7]{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}; return g[row]; }
        case 'A': { static constexpr uint8_t g[7]{0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
        case 'B': { static constexpr uint8_t g[7]{0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; return g[row]; }
        case 'C': { static constexpr uint8_t g[7]{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; return g[row]; }
        case 'D': { static constexpr uint8_t g[7]{0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}; return g[row]; }
        case 'E': { static constexpr uint8_t g[7]{0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; return g[row]; }
        case 'F': { static constexpr uint8_t g[7]{0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; return g[row]; }
        case 'G': { static constexpr uint8_t g[7]{0x0E,0x11,0x10,0x17,0x11,0x11,0x0E}; return g[row]; }
        case 'H': { static constexpr uint8_t g[7]{0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
        case 'I': { static constexpr uint8_t g[7]{0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; return g[row]; }
        case 'J': { static constexpr uint8_t g[7]{0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; return g[row]; }
        case 'K': { static constexpr uint8_t g[7]{0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g[row]; }
        case 'L': { static constexpr uint8_t g[7]{0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g[row]; }
        case 'M': { static constexpr uint8_t g[7]{0x11,0x1B,0x15,0x11,0x11,0x11,0x11}; return g[row]; }
        case 'N': { static constexpr uint8_t g[7]{0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g[row]; }
        case 'O': { static constexpr uint8_t g[7]{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
        case 'P': { static constexpr uint8_t g[7]{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g[row]; }
        case 'Q': { static constexpr uint8_t g[7]{0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; return g[row]; }
        case 'R': { static constexpr uint8_t g[7]{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; return g[row]; }
        case 'S': { static constexpr uint8_t g[7]{0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; return g[row]; }
        case 'T': { static constexpr uint8_t g[7]{0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; return g[row]; }
        case 'U': { static constexpr uint8_t g[7]{0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
        case 'V': { static constexpr uint8_t g[7]{0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; return g[row]; }
        case 'W': { static constexpr uint8_t g[7]{0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; return g[row]; }
        case 'X': { static constexpr uint8_t g[7]{0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; return g[row]; }
        case 'Y': { static constexpr uint8_t g[7]{0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; return g[row]; }
        case 'Z': { static constexpr uint8_t g[7]{0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; return g[row]; }
        case ':': { static constexpr uint8_t g[7]{0x00,0x04,0x04,0x00,0x04,0x04,0x00}; return g[row]; }
        case '+': { static constexpr uint8_t g[7]{0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; return g[row]; }
        case '&': { static constexpr uint8_t g[7]{0x0C,0x12,0x14,0x08,0x15,0x12,0x0D}; return g[row]; }
        case '?': { static constexpr uint8_t g[7]{0x0E,0x11,0x01,0x06,0x04,0x00,0x04}; return g[row]; }
        case '!': { static constexpr uint8_t g[7]{0x04,0x04,0x04,0x04,0x04,0x00,0x04}; return g[row]; }
        case '\'': { static constexpr uint8_t g[7]{0x04,0x04,0x08,0x00,0x00,0x00,0x00}; return g[row]; }
        case '-': { static constexpr uint8_t g[7]{0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; return g[row]; }
        default: return 0u;
    }
}

inline constexpr int kSignAtlasW = 1024;
inline constexpr int kSignAtlasH = 512;

inline void put_px(std::vector<uint8_t>& buf, int w, int h, int x, int y,
                   uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255u) noexcept {
    if (x < 0 || x >= w || y < 0 || y >= h) return;
    const int gl_y = (h - 1) - y;
    const std::size_t idx = static_cast<std::size_t>((gl_y * w + x) * 4);
    buf[idx + 0] = r;
    buf[idx + 1] = g;
    buf[idx + 2] = b;
    buf[idx + 3] = a;
}

inline void fill_rect(std::vector<uint8_t>& buf, int w, int h, int x0, int y0, int x1, int y1,
                      uint8_t r, uint8_t g, uint8_t b) noexcept {
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            put_px(buf, w, h, x, y, r, g, b, 255u);
        }
    }
}

inline void draw_text_centered(std::vector<uint8_t>& buf, int w, int h,
                               int rx0, int ry0, int rx1, int ry1,
                               const char* text, int scale,
                               uint8_t r, uint8_t g, uint8_t b) noexcept {
    const int len = static_cast<int>(std::strlen(text));
    const int tw = len * 6 * scale - scale;
    const int th = 7 * scale;
    const int sx = rx0 + ((rx1 - rx0) - tw) / 2;
    const int sy = ry0 + ((ry1 - ry0) - th) / 2;
    for (int i = 0; i < len; ++i) {
        const char ch = text[i];
        const int cx = sx + i * 6 * scale;
        for (int row = 0; row < 7; ++row) {
            const uint8_t bits = glyph_row(ch, row);
            for (int col = 0; col < 5; ++col) {
                if ((bits & (1u << (4 - col))) == 0u) continue;
                for (int dy = 0; dy < scale; ++dy) {
                    for (int dx = 0; dx < scale; ++dx) {
                        put_px(buf, w, h, cx + col * scale + dx, sy + row * scale + dy, r, g, b, 255u);
                    }
                }
            }
        }
    }
}

inline void draw_sign_tile(std::vector<uint8_t>& buf, int atlas_w, int atlas_h,
                           int col, int row,
                           uint8_t bg_r, uint8_t bg_g, uint8_t bg_b,
                           uint8_t br_r, uint8_t br_g, uint8_t br_b,
                           uint8_t tx_r, uint8_t tx_g, uint8_t tx_b,
                           const char* line1, const char* line2 = nullptr) noexcept {
    const int tw = atlas_w / 4; // 256 px per tile across 4 columns
    const int th = atlas_h / 8; // 64 px per tile across 8 rows (0..3 normal, 4..7 uncanny)
    const int x0 = col * tw;
    const int y0 = row * th;
    const int x1 = x0 + tw;
    const int y1 = y0 + th;
    fill_rect(buf, atlas_w, atlas_h, x0, y0, x1, y1, bg_r, bg_g, bg_b);
    fill_rect(buf, atlas_w, atlas_h, x0 + 3, y0 + 3, x1 - 3, y0 + 7, br_r, br_g, br_b);
    fill_rect(buf, atlas_w, atlas_h, x0 + 3, y1 - 7, x1 - 3, y1 - 3, br_r, br_g, br_b);
    fill_rect(buf, atlas_w, atlas_h, x0 + 3, y0 + 3, x0 + 7, y1 - 3, br_r, br_g, br_b);
    fill_rect(buf, atlas_w, atlas_h, x1 - 7, y0 + 3, x1 - 3, y1 - 3, br_r, br_g, br_b);
    const int l1_len = static_cast<int>(std::strlen(line1));
    const int s1 = (l1_len >= 13) ? 2 : 3;
    if (line2 && line2[0] != '\0') {
        draw_text_centered(buf, atlas_w, atlas_h, x0 + 8, y0 + 7, x1 - 8, y0 + th / 2 + 2, line1, s1, tx_r, tx_g, tx_b);
        draw_text_centered(buf, atlas_w, atlas_h, x0 + 8, y0 + th / 2 + 1, x1 - 8, y1 - 7, line2, 2, br_r, br_g, br_b);
    } else {
        draw_text_centered(buf, atlas_w, atlas_h, x0 + 8, y0 + 8, x1 - 8, y1 - 8, line1, s1, tx_r, tx_g, tx_b);
    }
}

// Rectangular 1024x512 textured sign quad helpers (top half v in [0.5..1.0], bottom half uncanny)
inline void add_urban_sign_xy(MeshData& sg, float x0, float x1, float y0, float y1, float z,
                              bool face_neg_z, int tile_col, int tile_row,
                              bool allow_uncanny_flicker = true) {
    const float u0 = static_cast<float>(tile_col * 256) / static_cast<float>(kSignAtlasW);
    const float u1 = static_cast<float>((tile_col + 1) * 256) / static_cast<float>(kSignAtlasW);
    const float v_top = 1.0f - static_cast<float>(tile_row * 64) / static_cast<float>(kSignAtlasH);
    const float v_bot = 1.0f - static_cast<float>((tile_row + 1) * 64) / static_cast<float>(kSignAtlasH);
    const Vec4 tint{1.0f, 1.0f, 1.0f, allow_uncanny_flicker ? 0.96f : 1.0f};
    const Vec3 n{0.0f, 0.0f, face_neg_z ? -1.0f : 1.0f};
    const uint32_t b = static_cast<uint32_t>(sg.vertices.size());
    if (face_neg_z) {
        sg.vertices.push_back({{x1, y0, z}, n, tint, {u0, v_bot}});
        sg.vertices.push_back({{x0, y0, z}, n, tint, {u1, v_bot}});
        sg.vertices.push_back({{x0, y1, z}, n, tint, {u1, v_top}});
        sg.vertices.push_back({{x1, y1, z}, n, tint, {u0, v_top}});
    } else {
        sg.vertices.push_back({{x0, y0, z}, n, tint, {u0, v_bot}});
        sg.vertices.push_back({{x1, y0, z}, n, tint, {u1, v_bot}});
        sg.vertices.push_back({{x1, y1, z}, n, tint, {u1, v_top}});
        sg.vertices.push_back({{x0, y1, z}, n, tint, {u0, v_top}});
    }
    sg.indices.push_back(b + 0u); sg.indices.push_back(b + 1u); sg.indices.push_back(b + 2u);
    sg.indices.push_back(b + 0u); sg.indices.push_back(b + 2u); sg.indices.push_back(b + 3u);
}

inline void add_urban_sign_zy(MeshData& sg, float x, float z0, float z1, float y0, float y1,
                              bool face_pos_x, int tile_col, int tile_row,
                              bool allow_uncanny_flicker = true) {
    const float u0 = static_cast<float>(tile_col * 256) / static_cast<float>(kSignAtlasW);
    const float u1 = static_cast<float>((tile_col + 1) * 256) / static_cast<float>(kSignAtlasW);
    const float v_top = 1.0f - static_cast<float>(tile_row * 64) / static_cast<float>(kSignAtlasH);
    const float v_bot = 1.0f - static_cast<float>((tile_row + 1) * 64) / static_cast<float>(kSignAtlasH);
    const Vec4 tint{1.0f, 1.0f, 1.0f, allow_uncanny_flicker ? 0.96f : 1.0f};
    const Vec3 n{face_pos_x ? 1.0f : -1.0f, 0.0f, 0.0f};
    const uint32_t b = static_cast<uint32_t>(sg.vertices.size());
    if (face_pos_x) {
        sg.vertices.push_back({{x, y0, z1}, n, tint, {u0, v_bot}});
        sg.vertices.push_back({{x, y0, z0}, n, tint, {u1, v_bot}});
        sg.vertices.push_back({{x, y1, z0}, n, tint, {u1, v_top}});
        sg.vertices.push_back({{x, y1, z1}, n, tint, {u0, v_top}});
    } else {
        sg.vertices.push_back({{x, y0, z0}, n, tint, {u0, v_bot}});
        sg.vertices.push_back({{x, y0, z1}, n, tint, {u1, v_bot}});
        sg.vertices.push_back({{x, y1, z1}, n, tint, {u1, v_top}});
        sg.vertices.push_back({{x, y1, z0}, n, tint, {u0, v_top}});
    }
    sg.indices.push_back(b + 0u); sg.indices.push_back(b + 1u); sg.indices.push_back(b + 2u);
    sg.indices.push_back(b + 0u); sg.indices.push_back(b + 2u); sg.indices.push_back(b + 3u);
}

// Helper: Parked static curbside car
inline void add_parked_street_car(MeshData& op, MeshData& tr, float cx, float cz, float yaw, Vec4 body_col) {
    const float sy = std::sin(yaw);
    const float cy = std::cos(yaw);
    auto xf = [&](Vec3 p) noexcept -> Vec3 {
        return {cx + p.x * cy + p.z * sy, p.y, cz - p.x * sy + p.z * cy};
    };
    auto add_part = [&](MeshData& m, Vec3 c, Vec3 h, Vec4 col) {
        const Vec3 p0 = xf({c.x - h.x, c.y - h.y, c.z - h.z});
        const Vec3 p1 = xf({c.x + h.x, c.y - h.y, c.z - h.z});
        const Vec3 p2 = xf({c.x + h.x, c.y - h.y, c.z + h.z});
        const Vec3 p3 = xf({c.x - h.x, c.y - h.y, c.z + h.z});
        const Vec3 p4 = xf({c.x - h.x, c.y + h.y, c.z - h.z});
        const Vec3 p5 = xf({c.x + h.x, c.y + h.y, c.z - h.z});
        const Vec3 p6 = xf({c.x + h.x, c.y + h.y, c.z + h.z});
        const Vec3 p7 = xf({c.x - h.x, c.y + h.y, c.z + h.z});
        auto quad = [&](Vec3 a, Vec3 b, Vec3 d, Vec3 e) {
            const Vec3 n = normalize_safe(cross(b - a, d - a), {0.0f, 1.0f, 0.0f});
            const uint32_t base = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({a, n, col, {0.0f, 0.0f}});
            m.vertices.push_back({b, n, col, {1.0f, 0.0f}});
            m.vertices.push_back({d, n, col, {1.0f, 1.0f}});
            m.vertices.push_back({e, n, col, {0.0f, 1.0f}});
            m.indices.push_back(base + 0u); m.indices.push_back(base + 1u); m.indices.push_back(base + 2u);
            m.indices.push_back(base + 0u); m.indices.push_back(base + 2u); m.indices.push_back(base + 3u);
        };
        quad(p4, p7, p6, p5);
        quad(p0, p1, p2, p3);
        quad(p3, p2, p6, p7);
        quad(p1, p0, p4, p5);
        quad(p2, p1, p5, p6);
        quad(p0, p3, p7, p4);
    };
    const Vec4 trim_c{0.14f, 0.15f, 0.19f, 1.0f};
    const Vec4 glass_c{0.16f, 0.24f, 0.34f, 0.78f};
    const Vec4 head_c{1.00f, 0.96f, 0.80f, 1.0f};
    const Vec4 tail_c{0.96f, 0.16f, 0.18f, 1.0f};
    add_part(op, {0.0f, 0.24f, 0.0f},  {0.84f, 0.08f, 1.98f}, trim_c);
    add_part(op, {0.0f, 0.56f, 0.0f},  {0.86f, 0.25f, 1.96f}, body_col);
    add_part(op, {0.0f, 0.98f, -0.14f},{0.72f, 0.21f, 0.92f}, body_col);
    add_part(tr, {0.0f, 0.96f, -0.12f},{0.73f, 0.16f, 0.95f}, glass_c);
    add_part(op, {-0.58f, 0.60f, 1.97f}, {0.20f, 0.08f, 0.03f}, head_c);
    add_part(op, { 0.58f, 0.60f, 1.97f}, {0.20f, 0.08f, 0.03f}, head_c);
    add_part(op, { 0.00f, 0.64f,-1.97f}, {0.72f, 0.07f, 0.03f}, tail_c);
    for (float wx : {-0.84f, 0.84f}) {
        for (float wz : {-1.26f, 1.24f}) {
            add_part(op, {wx, 0.30f, wz}, {0.11f, 0.28f, 0.28f}, trim_c);
        }
    }
}

inline void add_streetlamp(MeshData& op, float x, float z, float arm_dir_x, float arm_dir_z) {
    const Vec4 pole_c{0.24f, 0.27f, 0.33f, 1.0f};
    const Vec4 glow_c{1.00f, 0.93f, 0.74f, 1.0f};
    op.add_box({x, 0.18f, z}, {0.18f, 0.18f, 0.18f}, pole_c);
    op.add_box({x, 3.40f, z}, {0.08f, 3.25f, 0.08f}, pole_c);
    const float ax = x + arm_dir_x * 0.95f;
    const float az = z + arm_dir_z * 0.95f;
    op.add_box({x + arm_dir_x * 0.50f, 6.55f, z + arm_dir_z * 0.50f},
               {std::fabs(arm_dir_x) * 0.54f + 0.06f, 0.06f, std::fabs(arm_dir_z) * 0.54f + 0.06f}, pole_c);
    op.add_box({ax, 6.44f, az}, {0.28f, 0.07f, 0.18f}, pole_c);
    op.add_box({ax, 6.36f, az}, {0.24f, 0.04f, 0.14f}, glow_c);
}

inline void add_sidewalk_tree(MeshData& op, float x, float z, float scale, Pcg32& rng) {
    const Vec4 curb_c{0.62f, 0.64f, 0.66f, 1.0f};
    const Vec4 soil_c{0.28f, 0.22f, 0.17f, 1.0f};
    const Vec4 trunk_c{0.34f, 0.24f, 0.18f, 1.0f};
    const float tint = rng.next_range_f(-0.04f, 0.05f);
    const Vec4 leaf_a{clamp_val(0.22f + tint, 0.14f, 0.34f), clamp_val(0.56f + tint, 0.42f, 0.68f), 0.28f, 1.0f};
    const Vec4 leaf_b{clamp_val(0.30f + tint, 0.18f, 0.42f), clamp_val(0.64f + tint, 0.48f, 0.76f), 0.32f, 1.0f};
    op.add_box({x, 0.22f, z}, {0.78f, 0.22f, 0.78f}, curb_c);
    op.add_box({x, 0.44f, z}, {0.62f, 0.03f, 0.62f}, soil_c);
    op.add_tapered_limb({x, 0.40f, z}, {x, 2.65f * scale, z}, 0.17f * scale, 0.10f * scale, 6, trunk_c, true);
    add_sphere(op, {x, 3.45f * scale, z}, 1.18f * scale, 8, 6, leaf_a);
    add_sphere(op, {x + 0.60f * scale, 3.05f * scale, z + 0.40f * scale}, 0.80f * scale, 7, 5, leaf_b);
    add_sphere(op, {x - 0.56f * scale, 3.15f * scale, z - 0.34f * scale}, 0.74f * scale, 7, 5, leaf_b);
}

inline void add_bollard_pair(MeshData& op, float x, float z, bool with_bin) {
    op.add_box({x, 0.44f, z}, {0.07f, 0.44f, 0.07f}, {0.26f, 0.29f, 0.35f, 1.0f});
    op.add_box({x, 0.70f, z}, {0.075f, 0.06f, 0.075f}, {0.98f, 0.78f, 0.16f, 1.0f});
    if (with_bin) {
        op.add_box({x + 0.55f, 0.48f, z}, {0.24f, 0.48f, 0.24f}, {0.28f, 0.44f, 0.56f, 1.0f});
        op.add_box({x + 0.55f, 0.98f, z}, {0.26f, 0.05f, 0.26f}, {0.18f, 0.22f, 0.28f, 1.0f});
    }
}

inline void add_roadwork_barricade(MeshData& op, float cx, float cz, float half_w, bool along_x) {
    const Vec4 conc{0.66f, 0.68f, 0.70f, 1.0f};
    const Vec4 warn_y{0.98f, 0.78f, 0.16f, 1.0f};
    const Vec4 warn_r{0.94f, 0.22f, 0.20f, 1.0f};
    const Vec4 dark{0.15f, 0.16f, 0.19f, 1.0f};
    if (along_x) {
        op.add_box({cx, 0.55f, cz}, {half_w, 0.55f, 0.38f}, conc);
        op.add_box({cx, 1.18f, cz}, {half_w, 0.10f, 0.22f}, warn_y);
        for (float ox = -half_w + 1.2f; ox <= half_w - 1.0f; ox += 2.6f) {
            op.add_box({cx + ox, 1.48f, cz}, {0.12f, 0.24f, 0.12f}, dark);
            op.add_box({cx + ox, 1.72f, cz}, {0.14f, 0.09f, 0.14f}, warn_r);
        }
    } else {
        op.add_box({cx, 0.55f, cz}, {0.38f, 0.55f, half_w}, conc);
        op.add_box({cx, 1.18f, cz}, {0.22f, 0.10f, half_w}, warn_y);
        for (float oz = -half_w + 1.2f; oz <= half_w - 1.0f; oz += 2.6f) {
            op.add_box({cx, 1.48f, cz + oz}, {0.12f, 0.24f, 0.12f}, dark);
            op.add_box({cx, 1.72f, cz + oz}, {0.14f, 0.09f, 0.14f}, warn_r);
        }
    }
}

// =============================================================================
// Architectural Skyscraper & Commercial Podium Builders (Pillar 3)
//   - Every street-facing block has a dedicated Ground-Floor Commercial Podium
//     (y = 0..5.2m) with structural piers, anodized mullions, recessed glass
//     bays & rain canopy; Interior Mapping starts STRICTLY at base_y >= 5.2m!
//   - Multi-tier stepped silhouettes, vertical fins, mechanical-floor louver
//     bands, rooftop parapets, HVAC penthouses & illuminated crowns.
// =============================================================================
struct SkyscraperPalette {
    Vec3 im_facade;
    Vec4 pier_col;
    Vec4 trim_col;
    Vec4 accent_glow;
};

inline constexpr SkyscraperPalette kSkyPalettes[4] = {
    // 0: Cool glass-curtain steel
    {{0.48f, 0.58f, 0.72f}, {0.36f, 0.42f, 0.50f, 1.0f}, {0.20f, 0.24f, 0.30f, 1.0f}, {0.42f, 0.88f, 1.00f, 1.0f}},
    // 1: Warm travertine / limestone
    {{0.78f, 0.73f, 0.65f}, {0.76f, 0.71f, 0.63f, 1.0f}, {0.30f, 0.27f, 0.25f, 1.0f}, {1.00f, 0.86f, 0.52f, 1.0f}},
    // 2: Dark charcoal modern residential
    {{0.30f, 0.34f, 0.42f}, {0.26f, 0.29f, 0.35f, 1.0f}, {0.14f, 0.16f, 0.20f, 1.0f}, {0.96f, 0.52f, 0.78f, 1.0f}},
    // 3: Pale architectural concrete
    {{0.74f, 0.76f, 0.80f}, {0.72f, 0.75f, 0.79f, 1.0f}, {0.28f, 0.31f, 0.36f, 1.0f}, {0.58f, 0.96f, 0.82f, 1.0f}}
};

inline void add_metropolis_skyscraper(
    MeshData& sk, MeshData& pr,
    float cx, float cz, float base_y,
    float wx, float dz, float total_h,
    int pal_idx, float seed_norm,
    bool has_spire = true)
{
    const SkyscraperPalette& pal = kSkyPalettes[pal_idx & 3];
    const float mid_h = total_h * 0.58f;
    const float mech_h = 2.2f;
    const float upper_h = std::fmax(12.0f, total_h - mid_h - mech_h);
    const float uw = wx * 0.74f;
    const float ud = dz * 0.74f;

    // Tier 1: Mid-rise main curtain-wall shaft (strictly above podium slab base_y >= 5.2m!)
    add_interior_mapped_tower(sk, cx, cz, base_y, wx, dz, mid_h, 2.7f, 3.6f, pal.im_facade, seed_norm, false);

    // Architectural Vertical Corner Pilasters & Facade Fins on Tier 1
    const float t1_cy = base_y + 0.5f * mid_h;
    for (float sx : {-1.0f, 1.0f}) {
        for (float sz : {-1.0f, 1.0f}) {
            pr.add_box({cx + sx * (0.5f * wx + 0.16f), t1_cy, cz + sz * (0.5f * dz + 0.16f)},
                       {0.42f, 0.5f * mid_h + 0.15f, 0.42f}, pal.pier_col);
        }
    }
    // Mid-face vertical structural fins
    pr.add_box({cx, t1_cy, cz + 0.5f * dz + 0.12f}, {0.34f, 0.5f * mid_h, 0.22f}, pal.trim_col);
    pr.add_box({cx, t1_cy, cz - 0.5f * dz - 0.12f}, {0.34f, 0.5f * mid_h, 0.22f}, pal.trim_col);
    pr.add_box({cx + 0.5f * wx + 0.12f, t1_cy, cz}, {0.22f, 0.5f * mid_h, 0.34f}, pal.trim_col);
    pr.add_box({cx - 0.5f * wx - 0.12f, t1_cy, cz}, {0.22f, 0.5f * mid_h, 0.34f}, pal.trim_col);

    // Tier 2: Mechanical / Sky-Lobby Recessed Louver Band + Setback Terrace Parapet
    const float y_mech = base_y + mid_h;
    pr.add_box({cx, y_mech + 0.5f * mech_h, cz}, {0.5f * wx - 0.35f, 0.5f * mech_h, 0.5f * dz - 0.35f}, pal.trim_col);
    pr.add_box({cx, y_mech + 0.18f, cz}, {0.5f * wx + 0.38f, 0.22f, 0.5f * dz + 0.38f}, pal.pier_col);
    pr.add_box({cx, y_mech + mech_h - 0.16f, cz}, {0.5f * wx + 0.24f, 0.18f, 0.5f * dz + 0.24f}, pal.pier_col);

    // Tier 3: Stepped-Back Upper Shaft (slightly distinct Interior Mapping seed!)
    const float y_up = y_mech + mech_h;
    const float upper_seed = std::fmod(seed_norm + 0.17f, 0.96f) + 0.02f;
    add_interior_mapped_tower(sk, cx, cz, y_up, uw, ud, upper_h, 2.6f, 3.6f, pal.im_facade, upper_seed, false);

    // Upper corner fins
    const float t3_cy = y_up + 0.5f * upper_h;
    for (float sx : {-1.0f, 1.0f}) {
        for (float sz : {-1.0f, 1.0f}) {
            pr.add_box({cx + sx * (0.5f * uw + 0.12f), t3_cy, cz + sz * (0.5f * ud + 0.12f)},
                       {0.34f, 0.5f * upper_h + 0.25f, 0.34f}, pal.pier_col);
        }
    }

    // Tier 4: Architectural Rooftop Parapet, Illuminated Crown, HVAC Penthouse & Spire
    const float y_top = y_up + upper_h;
    const float par_h = 1.6f;
    pr.add_box({cx, y_top + 0.5f * par_h, cz + 0.5f * ud}, {0.5f * uw + 0.25f, 0.5f * par_h, 0.32f}, pal.pier_col);
    pr.add_box({cx, y_top + 0.5f * par_h, cz - 0.5f * ud}, {0.5f * uw + 0.25f, 0.5f * par_h, 0.32f}, pal.pier_col);
    pr.add_box({cx + 0.5f * uw, y_top + 0.5f * par_h, cz}, {0.32f, 0.5f * par_h, 0.5f * ud + 0.25f}, pal.pier_col);
    pr.add_box({cx - 0.5f * uw, y_top + 0.5f * par_h, cz}, {0.32f, 0.5f * par_h, 0.5f * ud + 0.25f}, pal.pier_col);
    // Glowing architectural crown band
    pr.add_box({cx, y_top + par_h + 0.24f, cz}, {0.5f * uw + 0.32f, 0.22f, 0.5f * ud + 0.32f}, pal.accent_glow);
    // Rooftop HVAC mechanical penthouse
    const float ph_h = std::fmin(5.2f, total_h * 0.06f);
    pr.add_box({cx, y_top + 0.5f * ph_h, cz}, {0.26f * uw, 0.5f * ph_h, 0.26f * ud}, pal.trim_col);
    if (has_spire && total_h >= 70.0f) {
        const float sp_h = (total_h >= 110.0f) ? 16.0f : 9.5f;
        pr.add_tapered_limb({cx - 1.2f, y_top + ph_h, cz}, {cx - 1.2f, y_top + ph_h + sp_h, cz},
                            0.22f, 0.05f, 6, pal.pier_col, true);
        add_sphere(pr, {cx - 1.2f, y_top + ph_h + sp_h + 0.2f, cz}, 0.32f, 6, 4, {1.00f, 0.22f, 0.22f, 1.0f});
        if (total_h >= 100.0f) {
            pr.add_tapered_limb({cx + 1.4f, y_top + ph_h, cz}, {cx + 1.4f, y_top + ph_h + sp_h * 0.72f, cz},
                                0.18f, 0.05f, 6, pal.pier_col, true);
        }
    }
}

// Helper: Street-facing Ground-Floor Commercial Podium Strip (structural piers + recessed glazed bays + canopy)
// Builds a clean solid non-enterable storefront facade strip along X (facing +Z or -Z) or Z (facing +X or -X)
inline void add_podium_facade_x(
    MeshData& pr, MeshData& gl,
    float x0, float x1, float z_face, float depth, bool face_pos_z,
    float h_pod, Vec4 pier_col, Vec4 trim_col, Vec4 backing_warm)
{
    if (x1 - x0 < 0.8f) return;
    const float s = face_pos_z ? 1.0f : -1.0f;
    const float z_mid = z_face - s * (0.5f * depth);
    // Solid structural backing core set 0.45m behind storefront glass
    pr.add_box({0.5f * (x0 + x1), 0.5f * h_pod, z_mid - s * 0.22f},
               {0.5f * (x1 - x0), 0.5f * h_pod, std::fmax(0.25f, 0.5f * depth - 0.22f)}, backing_warm);
    // Base plinth + upper fascia cornice + projecting rain canopy
    pr.add_box({0.5f * (x0 + x1), 0.26f, z_face - s * 0.18f}, {0.5f * (x1 - x0), 0.26f, 0.20f}, pier_col);
    pr.add_box({0.5f * (x0 + x1), h_pod - 0.48f, z_face - s * 0.18f}, {0.5f * (x1 - x0), 0.48f, 0.22f}, pier_col);
    pr.add_box({0.5f * (x0 + x1), h_pod - 0.92f, z_face + s * 0.55f}, {0.5f * (x1 - x0), 0.10f, 0.65f}, trim_col);
    // Anodized window mullions & translucent glazing
    gl.add_box({0.5f * (x0 + x1), 2.30f, z_face - s * 0.10f}, {0.5f * (x1 - x0) - 0.12f, 1.75f, 0.04f},
               {0.46f, 0.68f, 0.84f, 0.34f});
    const int bays = std::max(1, static_cast<int>(std::round((x1 - x0) / 6.0f)));
    for (int i = 0; i <= bays; ++i) {
        const float px = x0 + (x1 - x0) * (static_cast<float>(i) / static_cast<float>(bays));
        pr.add_box({px, 0.5f * h_pod, z_face - s * 0.12f}, {0.28f, 0.5f * h_pod, 0.26f}, pier_col);
    }
}

inline void add_podium_facade_z(
    MeshData& pr, MeshData& gl,
    float z0, float z1, float x_face, float depth, bool face_pos_x,
    float h_pod, Vec4 pier_col, Vec4 trim_col, Vec4 backing_warm)
{
    if (z1 - z0 < 0.8f) return;
    const float s = face_pos_x ? 1.0f : -1.0f;
    const float x_mid = x_face - s * (0.5f * depth);
    pr.add_box({x_mid - s * 0.22f, 0.5f * h_pod, 0.5f * (z0 + z1)},
               {std::fmax(0.25f, 0.5f * depth - 0.22f), 0.5f * h_pod, 0.5f * (z1 - z0)}, backing_warm);
    pr.add_box({x_face - s * 0.18f, 0.26f, 0.5f * (z0 + z1)}, {0.20f, 0.26f, 0.5f * (z1 - z0)}, pier_col);
    pr.add_box({x_face - s * 0.18f, h_pod - 0.48f, 0.5f * (z0 + z1)}, {0.22f, 0.48f, 0.5f * (z1 - z0)}, pier_col);
    pr.add_box({x_face + s * 0.55f, h_pod - 0.92f, 0.5f * (z0 + z1)}, {0.65f, 0.10f, 0.5f * (z1 - z0)}, trim_col);
    gl.add_box({x_face - s * 0.10f, 2.30f, 0.5f * (z0 + z1)}, {0.04f, 1.75f, 0.5f * (z1 - z0) - 0.12f},
               {0.46f, 0.68f, 0.84f, 0.34f});
    const int bays = std::max(1, static_cast<int>(std::round((z1 - z0) / 6.0f)));
    for (int i = 0; i <= bays; ++i) {
        const float pz = z0 + (z1 - z0) * (static_cast<float>(i) / static_cast<float>(bays));
        pr.add_box({x_face - s * 0.12f, 0.5f * h_pod, pz}, {0.26f, 0.5f * h_pod, 0.28f}, pier_col);
    }
}

// =============================================================================
// Generic Walk-In Enterable Shop Architectural Enclosure Builder (Pillar 4)
//   Builds floor, ceiling, glowing ceiling light panels, back/side interior walls,
//   glazed storefront flanking the open doorway portal, fascia canopy & signboard!
// =============================================================================
struct ShopThemeCols {
    Vec4 floor_col;
    Vec4 wall_col;
    Vec4 ceil_col;
    Vec4 light_col;
    Vec4 fascia_col;
    Vec4 accent_col;
    int sign_col;
    int sign_row;
    float door_clear_h{3.0f};
};

inline void build_enterable_shop_enclosure(
    MeshData& rd, MeshData& pr, MeshData& gl, MeshData& sg,
    const urban_layout::UrbanShopSpec& sh,
    const ShopThemeCols& th)
{
    const float cx = 0.5f * (sh.min_x + sh.max_x);
    const float cz = 0.5f * (sh.min_z + sh.max_z);
    const float hx = 0.5f * (sh.max_x - sh.min_x);
    const float hz = 0.5f * (sh.max_z - sh.min_z);
    const float H = sh.ceil_y;
    const Vec4 mullion_c{0.16f, 0.18f, 0.22f, 1.0f};
    const Vec4 shop_glass{0.72f, 0.88f, 0.96f, 0.26f};

    // 1. Interior Floor (y_top = 0.036m cleanly proud of sidewalk/asphalt!) & Ceiling Slab
    rd.add_box({cx, -0.024f, cz}, {hx + 0.05f, 0.060f, hz + 0.05f}, th.floor_col);
    pr.add_box({cx, H + 0.14f, cz}, {hx + 0.18f, 0.14f, hz + 0.18f}, th.ceil_col);
    // Solid upper podium slab cap above shop ceiling up to y = 5.20m
    if (H < 5.15f) {
        pr.add_box({cx, 0.5f * (H + 0.28f + 5.20f), cz},
                   {hx + 0.20f, 0.5f * (5.20f - (H + 0.28f)), hz + 0.20f}, {0.32f, 0.35f, 0.40f, 1.0f});
    }

    // Glowing ceiling light panels inside the shop
    for (int ix = -1; ix <= 1; ix += 2) {
        for (int iz = -1; iz <= 1; iz += 2) {
            pr.add_box({cx + static_cast<float>(ix) * hx * 0.42f, H - 0.04f,
                        cz + static_cast<float>(iz) * hz * 0.42f},
                       {hx * 0.24f, 0.04f, hz * 0.22f}, th.light_col);
        }
    }

    // 2. Three Solid Interior Walls (inset at outer perimeter of shop box)
    const float wt = 0.16f;
    if (sh.open_side != 0u) pr.add_box({sh.max_x + wt, 0.5f * H, cz}, {wt, 0.5f * H, hz + wt}, th.wall_col);
    if (sh.open_side != 1u) pr.add_box({sh.min_x - wt, 0.5f * H, cz}, {wt, 0.5f * H, hz + wt}, th.wall_col);
    if (sh.open_side != 2u) pr.add_box({cx, 0.5f * H, sh.min_z - wt}, {hx + wt, 0.5f * H, wt}, th.wall_col);
    if (sh.open_side != 3u) pr.add_box({cx, 0.5f * H, sh.max_z + wt}, {hx + wt, 0.5f * H, wt}, th.wall_col);

    // 3. Open Street-Facing Glazed Storefront + Wide Walk-In Doorway Portal + Signboard + Bollards
    const float dh = th.door_clear_h;
    if (sh.open_side == 0u || sh.open_side == 1u) {
        const bool pos_x = (sh.open_side == 0u);
        const float xf = pos_x ? sh.max_x : sh.min_x;
        const float s = pos_x ? 1.0f : -1.0f;
        const float p0 = sh.portal_min_z;
        const float p1 = sh.portal_max_z;
        // Left & right glazed bays flanking the open doorway
        auto add_glaze_wing = [&](float z0, float z1) {
            if (z1 - z0 < 0.4f) return;
            const float zm = 0.5f * (z0 + z1);
            const float zh = 0.5f * (z1 - z0);
            pr.add_box({xf, 0.30f, zm}, {0.14f, 0.30f, zh}, th.fascia_col);      // Kickplate
            pr.add_box({xf, 0.5f * (dh + H), zm}, {0.16f, 0.5f * (H - dh), zh}, th.fascia_col); // Header
            gl.add_box({xf, 0.5f * (0.60f + dh), zm}, {0.04f, 0.5f * (dh - 0.60f), zh - 0.08f}, shop_glass);
            pr.add_box({xf, 0.5f * H, z0 + 0.08f}, {0.16f, 0.5f * H, 0.09f}, mullion_c);
            pr.add_box({xf, 0.5f * H, z1 - 0.08f}, {0.16f, 0.5f * H, 0.09f}, mullion_c);
        };
        add_glaze_wing(sh.min_z, p0);
        add_glaze_wing(p1, sh.max_z);
        // Header lintel above open doorway (leaves full 0..dh clear!)
        pr.add_box({xf, 0.5f * (dh + H), 0.5f * (p0 + p1)}, {0.18f, 0.5f * (H - dh), 0.5f * (p1 - p0)}, th.fascia_col);
        // Colored accent trim band + rain canopy overhang
        pr.add_box({xf + s * 0.22f, dh + 0.16f, cz}, {0.24f, 0.18f, hz}, th.accent_col);
        pr.add_box({xf + s * 0.72f, dh + 0.42f, cz}, {0.72f, 0.10f, hz + 0.15f}, mullion_c);
        // Crisp glowing neon storefront signboard!
        add_urban_sign_zy(sg, xf + s * 0.40f, cz - std::fmin(4.4f, hz - 0.6f), cz + std::fmin(4.4f, hz - 0.6f),
                          dh + 0.54f, H + 0.30f, pos_x, th.sign_col, th.sign_row, true);
        // Flanking doorway bollards (keeps car safely outside while player walks in!)
        add_bollard_pair(pr, xf + s * 1.15f, p0 - 0.35f, false);
        add_bollard_pair(pr, xf + s * 1.15f, p1 + 0.35f, false);
    } else {
        const bool pos_z = (sh.open_side == 3u);
        const float zf = pos_z ? sh.max_z : sh.min_z;
        const float s = pos_z ? 1.0f : -1.0f;
        const float p0 = sh.portal_min_x;
        const float p1 = sh.portal_max_x;
        auto add_glaze_wing = [&](float x0, float x1) {
            if (x1 - x0 < 0.4f) return;
            const float xm = 0.5f * (x0 + x1);
            const float xh = 0.5f * (x1 - x0);
            pr.add_box({xm, 0.30f, zf}, {xh, 0.30f, 0.14f}, th.fascia_col);
            pr.add_box({xm, 0.5f * (dh + H), zf}, {xh, 0.5f * (H - dh), 0.16f}, th.fascia_col);
            gl.add_box({xm, 0.5f * (0.60f + dh), zf}, {xh - 0.08f, 0.5f * (dh - 0.60f), 0.04f}, shop_glass);
            pr.add_box({x0 + 0.08f, 0.5f * H, zf}, {0.09f, 0.5f * H, 0.16f}, mullion_c);
            pr.add_box({x1 - 0.08f, 0.5f * H, zf}, {0.09f, 0.5f * H, 0.16f}, mullion_c);
        };
        add_glaze_wing(sh.min_x, p0);
        add_glaze_wing(p1, sh.max_x);
        pr.add_box({0.5f * (p0 + p1), 0.5f * (dh + H), zf}, {0.5f * (p1 - p0), 0.5f * (H - dh), 0.18f}, th.fascia_col);
        pr.add_box({cx, dh + 0.16f, zf + s * 0.22f}, {hx, 0.18f, 0.24f}, th.accent_col);
        pr.add_box({cx, dh + 0.42f, zf + s * 0.72f}, {hx + 0.15f, 0.10f, 0.72f}, mullion_c);
        add_urban_sign_xy(sg, cx - std::fmin(4.4f, hx - 0.6f), cx + std::fmin(4.4f, hx - 0.6f),
                          dh + 0.54f, H + 0.30f, zf + s * 0.40f, !pos_z, th.sign_col, th.sign_row, true);
        add_bollard_pair(pr, p0 - 0.35f, zf + s * 1.15f, false);
        add_bollard_pair(pr, p1 + 0.35f, zf + s * 1.15f, false);
    }
}

} // namespace

// =============================================================================
// 1. Procedural 1024x512 Urban Neon Signage Atlas (16 Normal + 16 Uncanny Tiles!)
// =============================================================================
ProceduralRgbaTexture generate_urban_signage_atlas() {
    ProceduralRgbaTexture tex{};
    tex.width = static_cast<uint32_t>(kSignAtlasW);
    tex.height = static_cast<uint32_t>(kSignAtlasH);
    tex.pixels.assign(static_cast<std::size_t>(kSignAtlasW * kSignAtlasH * 4), 255u);

    // Top half (rows 0..3): 8 Enterable Shop Signs + City Landmarks & Towers
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 0, 0,  16, 44, 46,  34,230,180, 245,255,250, "PARABOLA MART", "24H OPEN");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 1, 0,  58, 16, 18, 255,154, 46, 255,244,210, "NEON NOODLE",   "RAMEN LAB");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 2, 0,  26, 16, 58, 255, 58,188,  64,244,255, "ARCADE 88",     "HIGH SCORE");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 3, 0,  48, 32, 22, 242,196,126, 255,248,236, "DRIP & DRIFT",  "CAFE BAR");

    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 0, 1,  18, 56, 44,  48,238,162, 246,255,250, "RELIEF RX",     "PHARMACY 24H");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 1, 1,  44, 18, 16, 255,204, 34, 255,242,220, "APEX DRIFT",    "TUNER GARAGE");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 2, 1,  42, 18, 54, 255,112,212, 118,242,255, "AKIBA CAPSULE", "FIGURES");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 3, 1,  36, 24, 18, 244,174, 72, 255,240,214, "EXIT 8 BOOKS",  "VINYL ARCHIVE");

    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 0, 2,  14, 72, 48, 248,255,246, 255,255,255, "EXIT 8",        "COASTAL OVERPASS");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 1, 2,  16, 62, 92,  76,220,255, 248,255,255, "WC RESTROOM",   "PIT STOP");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 2, 2,  24, 34, 62, 255,204, 42, 255,250,235, "BUS STOP",      "LINE 08 LOOP");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 3, 2,  24, 26, 38,  88,214,255, 248,250,255, "URBAN LOOP",    "DRIFT ZONE");

    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 0, 3,  68, 22, 26, 255, 76, 86, 255,235,215, "CAUTION",       "DETOUR AHEAD");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 1, 3,  20, 32, 48, 120,218,255, 245,250,255, "PARABOLA CBD",  "TOWER PLAZA");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 2, 3,  28, 30, 44, 255,198, 92, 255,248,232, "SKYLINE CTR",   "METRO MALL");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 3, 3,  22, 28, 42,  94,236,198, 245,255,252, "METROPOLIS",    "DISTRICT 08");

    // Bottom half (rows 4..7): Stage 1+ brief (~0.10s) uncanny alternate text!
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 0, 4,  28, 10, 18, 255, 48, 72, 255,210,220, "04:44 OPEN",    "NEVER CLOSED");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 1, 4,  38, 10, 22, 255, 62, 96, 255,220,235, "EAT MORE",      "STILL HUNGRY?");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 2, 4,  14, 10, 36,  90,248,255, 255, 76,120, "YOUR SCORE+1",  "TRY AGAIN");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 3, 4,  30, 12, 22, 255, 74,108, 255,224,232, "WAKE UP",       "COLD COFFEE");

    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 0, 5,  20, 10, 24, 255, 58, 92, 255,216,226, "NO CURE",       "HOLD IT IN");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 1, 5,  42, 10, 14, 255, 52, 62, 255,224,218, "NO BRAKES",     "KEEP DRIVING");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 2, 5,  26, 10, 38, 255, 64,148, 242,216,255, "WATCHING YOU",  "DOLL EYES");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 3, 5,  32, 10, 20, 255, 62, 82, 255,222,226, "PAGE 444",      "READ AGAIN");

    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 0, 6,  48, 10, 18, 255, 58, 78, 255,230,230, "NO EXIT",       "TURN BACK");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 1, 6,  32, 12, 26, 255, 66, 98, 255,230,238, "DONT LOOK",     "BEHIND YOU");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 2, 6,  24, 12, 34, 255, 76,110, 230,210,255, "LAST BUS",      "04:44 AM");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 3, 6,  22, 10, 32, 210, 82,255, 255,220,245, "SEVEN SINS",    "FIND ALL 7");

    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 0, 7,  46,  8, 14, 255, 40, 60, 255,210,210, "LOOP AGAIN",    "EXIT 8");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 1, 7,  24, 10, 28, 255, 72,118, 240,214,250, "STAY HERE",     "04:44 AM");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 2, 7,  26, 12, 28, 255, 64, 96, 248,218,236, "EMPTY FLOORS",  "NOBODY HOME");
    draw_sign_tile(tex.pixels, kSignAtlasW, kSignAtlasH, 3, 7,  28, 10, 22, 255, 58, 86, 255,220,228, "LOOP 08",       "FOREVER");

    return tex;
}

// =============================================================================
// 2. Expanded 210m x 195m Urban Circuit Metropolis Builder
// =============================================================================
MegaVenueBundle build_urban_circuit_bundle(const ExteriorVenueSpec& /*ev*/, uint64_t seed) {
    MegaVenueBundle bundle{};
    bundle.sky_color = {0.52f, 0.72f, 0.92f};
    bundle.skyline_night_mix = 0.28f;

    MegaChunkData ch_roads{};    ch_roads.pass = MegaChunkPass::OpaqueScene;      ch_roads.glossiness = 0.22f;
    MegaChunkData ch_podiums{};  ch_podiums.pass = MegaChunkPass::OpaqueScene;    ch_podiums.glossiness = 0.28f;
    MegaChunkData ch_shops{};    ch_shops.pass = MegaChunkPass::OpaqueScene;      ch_shops.glossiness = 0.34f;
    MegaChunkData ch_props{};    ch_props.pass = MegaChunkPass::OpaqueScene;      ch_props.glossiness = 0.34f;
    MegaChunkData ch_clues{};    ch_clues.pass = MegaChunkPass::OpaqueScene;      ch_clues.glossiness = 0.42f;
    MegaChunkData ch_glass{};    ch_glass.pass = MegaChunkPass::TranslucentScene; ch_glass.glossiness = 0.55f;
    MegaChunkData ch_signs{};    ch_signs.pass = MegaChunkPass::TexturedSignage;  ch_signs.glossiness = 0.10f;
    MegaChunkData ch_skyline{};  ch_skyline.pass = MegaChunkPass::InteriorMappingSkyline; ch_skyline.glossiness = 0.35f;

    MeshData& rd = ch_roads.mesh;
    MeshData& pd = ch_podiums.mesh;
    MeshData& sh = ch_shops.mesh;
    MeshData& pr = ch_props.mesh;
    MeshData& cl = ch_clues.mesh;
    MeshData& gl = ch_glass.mesh;
    MeshData& sg = ch_signs.mesh;
    MeshData& sk = ch_skyline.mesh;

    Pcg32 rng(seed ^ 0x555242414E434952ULL);

    const Vec4 asphalt_c{0.20f, 0.22f, 0.26f, 1.0f};
    const Vec4 sidewalk_c{0.68f, 0.70f, 0.73f, 1.0f};
    const Vec4 plaza_tile_c{0.61f, 0.63f, 0.67f, 1.0f};
    const Vec4 curb_c{0.78f, 0.80f, 0.82f, 1.0f};
    const Vec4 line_white{0.94f, 0.95f, 0.96f, 1.0f};
    const Vec4 line_yellow{0.98f, 0.80f, 0.18f, 1.0f};
    const Vec4 steel_c{0.34f, 0.38f, 0.45f, 1.0f};
    const Vec4 facade_base{0.78f, 0.80f, 0.84f, 1.0f};
    const Vec4 glass_rail_c{0.56f, 0.82f, 0.96f, 0.38f};

    // -------------------------------------------------------------------------
    // A. Continuous Asphalt Roadbed, Raised Sidewalks, 18m Cross Promenades
    //    (Asphalt top y=0.00, Sidewalks y=0.030, Road markings y=0.014 — ZERO overlap!)
    // -------------------------------------------------------------------------
    rd.add_box({0.0f, -0.18f, 108.0f}, {132.0f, 0.18f, 128.0f}, asphalt_c);

    // Raised Entry Plaza & Outer Sidewalks (y_top = 0.030m)
    rd.add_box({   0.0f, -0.035f,   6.0f}, { 22.0f, 0.065f,  6.0f}, sidewalk_c); // Entry Plaza
    rd.add_box({   0.0f, -0.035f,   9.5f}, {105.0f, 0.065f,  2.5f}, sidewalk_c); // South Outer Sidewalk
    rd.add_box({   0.0f, -0.035f, 188.0f}, {105.0f, 0.065f,  5.0f}, sidewalk_c); // North Outer Promenade
    rd.add_box({-101.0f, -0.035f, 100.0f}, {  3.0f, 0.065f, 93.0f}, sidewalk_c); // West Outer Sidewalk
    rd.add_box({ 101.0f, -0.035f, 100.0f}, {  3.0f, 0.065f, 93.0f}, sidewalk_c); // East Outer Sidewalk

    // Inner Block Perimeter Sidewalks & 18m-Wide Central Cross Promenades
    rd.add_box({  0.0f, -0.035f,  97.5f}, { 9.0f, 0.065f, 69.5f}, plaza_tile_c); // Central N-S Promenade
    rd.add_box({  0.0f, -0.035f,  97.5f}, {82.0f, 0.065f,  9.0f}, plaza_tile_c); // Central E-W Promenade
    rd.add_box({-79.5f, -0.035f,  97.5f}, { 2.5f, 0.065f, 69.5f}, curb_c);       // West Inner Sidewalk
    rd.add_box({ 79.5f, -0.035f,  97.5f}, { 2.5f, 0.065f, 69.5f}, curb_c);       // East Inner Sidewalk
    rd.add_box({  0.0f, -0.035f,  30.5f}, {82.0f, 0.065f,  2.5f}, curb_c);       // South Inner Sidewalk
    rd.add_box({  0.0f, -0.035f, 164.5f}, {82.0f, 0.065f,  2.5f}, curb_c);       // North Inner Sidewalk

    // Central Cross-Plaza Decorative Medallion & Seating Planter Ring at (0, 97.5)
    rd.add_box({0.0f, 0.034f, 97.5f}, {4.8f, 0.008f, 4.8f}, {0.76f, 0.78f, 0.82f, 1.0f});
    rd.add_box({0.0f, 0.042f, 97.5f}, {2.2f, 0.008f, 2.2f}, {0.30f, 0.56f, 0.74f, 1.0f});

    // Restroom Entry Plaza Facade & Glazed Side Return Walls (framing x in [-22, 22], z in [0, 7]!)
    rd.add_box({-11.5f, 2.60f, -0.10f}, {10.5f, 2.60f, 0.16f}, facade_base);
    rd.add_box({ 11.5f, 2.60f, -0.10f}, {10.5f, 2.60f, 0.16f}, facade_base);
    rd.add_box({  0.0f, 3.80f, -0.10f}, { 1.2f, 1.40f, 0.16f}, facade_base);
    rd.add_box({  0.0f, 5.20f,  0.90f}, {22.2f, 0.18f, 1.15f}, steel_c); // Wide canopy overhang
    add_urban_sign_xy(sg, -3.2f,  3.2f, 3.85f, 4.75f, 2.08f, false, 1, 2, true); // "WC RESTROOM"
    add_urban_sign_xy(sg,  7.5f, 16.5f, 3.60f, 4.70f, 0.12f, false, 3, 2, true); // "URBAN LOOP"
    add_urban_sign_xy(sg,-16.5f, -7.5f, 3.60f, 4.70f, 0.12f, false, 3, 3, true); // "METROPOLIS"
    // Side return walls closing off Entry Plaza left/right edges at x = +-22, z in [0, 7]
    add_podium_facade_z(pd, gl, 0.0f, 7.0f, -22.0f, 3.2f, true,  5.2f, kSkyPalettes[3].pier_col, steel_c, {0.46f, 0.50f, 0.56f, 1.0f});
    add_podium_facade_z(pd, gl, 0.0f, 7.0f,  22.0f, 3.2f, false, 5.2f, kSkyPalettes[3].pier_col, steel_c, {0.46f, 0.50f, 0.56f, 1.0f});

    // Double Yellow Centerlines & 4-Lane White Dashes on All 4 Wide Avenues (16m asphalt!)
    for (float rz : {20.0f, 175.0f}) {
        rd.add_box({0.0f, 0.014f, rz - 0.18f}, {80.5f, 0.008f, 0.08f}, line_yellow);
        rd.add_box({0.0f, 0.014f, rz + 0.18f}, {80.5f, 0.008f, 0.08f}, line_yellow);
        for (float lx = -78.0f; lx <= 78.0f; lx += 7.0f) {
            rd.add_box({lx, 0.014f, rz - 3.9f}, {1.8f, 0.008f, 0.08f}, line_white);
            rd.add_box({lx, 0.014f, rz + 3.9f}, {1.8f, 0.008f, 0.08f}, line_white);
        }
    }
    for (float rx : {-90.0f, 90.0f}) {
        rd.add_box({rx - 0.18f, 0.014f, 97.5f}, {0.08f, 0.008f, 68.5f}, line_yellow);
        rd.add_box({rx + 0.18f, 0.014f, 97.5f}, {0.08f, 0.008f, 68.5f}, line_yellow);
        for (float lz = 32.0f; lz <= 163.0f; lz += 7.0f) {
            rd.add_box({rx - 3.9f, 0.014f, lz}, {0.08f, 0.008f, 1.8f}, line_white);
            rd.add_box({rx + 3.9f, 0.014f, lz}, {0.08f, 0.008f, 1.8f}, line_white);
        }
    }

    // Zebra Crosswalks at All 4 Major Intersections & Promenade Crossings
    auto add_crosswalk_x = [&](float cx, float cz) {
        for (int i = -5; i <= 5; ++i) {
            rd.add_box({cx, 0.016f, cz + static_cast<float>(i) * 1.25f}, {1.90f, 0.009f, 0.36f}, line_white);
        }
    };
    auto add_crosswalk_z = [&](float cx, float cz) {
        for (int i = -5; i <= 5; ++i) {
            rd.add_box({cx + static_cast<float>(i) * 1.25f, 0.016f, cz}, {0.36f, 0.009f, 1.90f}, line_white);
        }
    };
    add_crosswalk_x(-80.0f,  20.0f); add_crosswalk_x( 80.0f,  20.0f);
    add_crosswalk_x(-80.0f, 175.0f); add_crosswalk_x( 80.0f, 175.0f);
    add_crosswalk_z(-90.0f,  30.0f); add_crosswalk_z( 90.0f,  30.0f);
    add_crosswalk_z(-90.0f, 165.0f); add_crosswalk_z( 90.0f, 165.0f);
    add_crosswalk_x(  0.0f,  20.0f); add_crosswalk_x(  0.0f, 175.0f);
    add_crosswalk_z(-90.0f,  97.5f); add_crosswalk_z( 90.0f,  97.5f);

    // 4 Yellow/Black Speed Bumps synced 1:1 with urban_layout::kSpeedBumps
    for (const auto& sb : urban_layout::kSpeedBumps) {
        const bool along_z = sb.half_z > sb.half_x;
        const int segs = 12;
        for (int i = 0; i < segs; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(segs);
            const Vec4 col = (i % 2 == 0) ? line_yellow : Vec4{0.14f, 0.15f, 0.18f, 1.0f};
            if (along_z) {
                const float z0 = sb.cz - sb.half_z + 2.0f * sb.half_z * t;
                rd.add_box({sb.cx, 0.055f, z0}, {0.48f, 0.055f, sb.half_z / static_cast<float>(segs)}, col);
            } else {
                const float x0 = sb.cx - sb.half_x + 2.0f * sb.half_x * t;
                rd.add_box({x0, 0.055f, sb.cz}, {sb.half_x / static_cast<float>(segs), 0.055f, 0.48f}, col);
            }
        }
    }

    // -------------------------------------------------------------------------
    // B. South Avenue N-S Pedestrian Skybridge (y=4.80m, Zero Road Pillars!)
    //    & Exit 8 Elevated Coastal Overpass (z in [192, 224], y: 0 -> 5.20m)
    // -------------------------------------------------------------------------
    rd.add_box({0.0f, 4.64f, 20.00f}, {3.25f, 0.16f, 11.20f}, {0.70f, 0.74f, 0.78f, 1.0f});
    // Structural steel piers planted cleanly on sidewalks (z=11.2 & z=28.8 — traffic lanes 100% clear!)
    for (float pz : {11.2f, 28.8f}) {
        rd.add_box({-2.95f, 2.35f, pz}, {0.34f, 2.35f, 0.34f}, steel_c);
        rd.add_box({ 2.95f, 2.35f, pz}, {0.34f, 2.35f, 0.34f}, steel_c);
    }
    // Glass balustrades along West & East edges of the N-S bridge (leaving stair landing openings!)
    add_glass_railing_z(rd, gl, -3.12f, 4.80f, 11.4f, 31.1f, 1.12f, steel_c, glass_rail_c);
    add_glass_railing_z(rd, gl,  3.12f, 4.80f,  8.9f, 28.6f, 1.12f, steel_c, glass_rail_c);
    add_glass_railing_x(rd, gl, -3.1f,  3.1f, 4.80f,  8.92f, 1.12f, steel_c, glass_rail_c);
    add_glass_railing_x(rd, gl, -3.1f,  3.1f, 4.80f, 31.08f, 1.12f, steel_c, glass_rail_c);
    // Walkable Sidewalk-Mounted Stairs synced 1:1 with ExteriorVenueSpec StairRamps
    add_staircase_mesh(rd, StairRamp{-11.5f, -3.2f,  8.80f, 11.40f, 0.0f, 4.80f, false}, 20,
                       {0.66f, 0.69f, 0.74f, 1.0f}, {0.38f, 0.41f, 0.46f, 1.0f}, steel_c, steel_c);
    add_staircase_mesh(rd, StairRamp{  3.2f, 11.5f, 28.60f, 31.20f, 4.80f, 0.0f, false}, 20,
                       {0.66f, 0.69f, 0.74f, 1.0f}, {0.38f, 0.41f, 0.46f, 1.0f}, steel_c, steel_c);
    add_urban_sign_zy(sg, -3.32f, 16.2f, 23.8f, 4.85f, 5.95f, false, 3, 2, true);
    add_urban_sign_zy(sg,  3.32f, 16.2f, 23.8f, 4.85f, 5.95f, true,  3, 2, true);

    // Exit 8 Elevated Overpass Ramp (z in [192.0, 224.0], rising y 0.0 -> 5.20m)
    const int ramp_segs = 18;
    for (int i = 0; i < ramp_segs; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(ramp_segs);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(ramp_segs);
        const float z0 = 192.0f + 32.0f * t0;
        const float z1 = 192.0f + 32.0f * t1;
        const float zm = 0.5f * (z0 + z1);
        const float ym = 0.5f * (t0 + t1) * 5.20f;
        rd.add_box({0.0f, ym - 0.18f, zm}, {8.2f, 0.18f, 0.5f * (z1 - z0) + 0.08f}, asphalt_c);
        rd.add_box({-8.05f, ym + 0.48f, zm}, {0.26f, 0.52f, 0.5f * (z1 - z0) + 0.04f}, curb_c);
        rd.add_box({ 8.05f, ym + 0.48f, zm}, {0.26f, 0.52f, 0.5f * (z1 - z0) + 0.04f}, curb_c);
        if (i % 2 == 0) {
            rd.add_box({0.0f, ym + 0.02f, zm}, {0.11f, 0.01f, 0.65f}, line_yellow);
        }
        if (i == 6 || i == 12 || i == 17) {
            rd.add_box({-6.5f, 0.5f * ym, zm}, {0.55f, 0.5f * ym, 0.55f}, steel_c);
            rd.add_box({ 6.5f, 0.5f * ym, zm}, {0.55f, 0.5f * ym, 0.55f}, steel_c);
        }
    }
    // Monumental Overhead Highway Gantry ("EXIT 8") + Shimmering Mist Veil
    rd.add_box({-8.4f, 5.4f, 203.5f}, {0.42f, 5.4f, 0.42f}, steel_c);
    rd.add_box({ 8.4f, 5.4f, 203.5f}, {0.42f, 5.4f, 0.42f}, steel_c);
    rd.add_box({ 0.0f, 10.4f, 203.5f}, {9.0f, 0.44f, 0.44f}, steel_c);
    add_urban_sign_xy(sg, -5.6f, 5.6f, 8.8f, 11.2f, 203.0f, true, 0, 2, true); // "EXIT 8"
    gl.add_box({0.0f, 5.8f, 208.0f}, {7.8f, 3.2f, 0.50f}, {0.74f, 0.84f, 0.96f, 0.36f});

    // -------------------------------------------------------------------------
    // C. Ground-Floor Commercial Podiums + Multi-Tier Stepped Skyscrapers!
    //    (Zero Interior Mapping below y = 5.2m; all shop facades cleanly carved!)
    // -------------------------------------------------------------------------
    const float kPodH = 5.2f;
    const Vec4 warm_back{0.56f, 0.52f, 0.46f, 1.0f};
    const Vec4 cool_back{0.44f, 0.49f, 0.56f, 1.0f};

    // --- 4 INNER CITY BLOCKS (each 68m x 55.5m podium + Twin Stepped Towers 52-92m!) ---
    // 1) SW Inner Block: x in [-77, -9], z in [33, 88.5] — houses Shop 3 (Drip & Drift Cafe at x=-9, z in [40,52])
    pd.add_box({-49.0f, 0.5f * kPodH, 60.75f}, {28.0f, 0.5f * kPodH, 27.75f}, kSkyPalettes[1].pier_col); // Core behind shop
    pd.add_box({-15.0f, 0.5f * kPodH, 36.50f}, { 6.0f, 0.5f * kPodH,  3.50f}, kSkyPalettes[1].pier_col); // South of cafe
    pd.add_box({-15.0f, 0.5f * kPodH, 70.25f}, { 6.0f, 0.5f * kPodH, 18.25f}, kSkyPalettes[1].pier_col); // North of cafe
    add_podium_facade_x(pd, gl, -77.0f,  -9.0f, 33.0f, 1.2f, false, kPodH, kSkyPalettes[1].pier_col, kSkyPalettes[1].trim_col, warm_back);
    add_podium_facade_x(pd, gl, -77.0f,  -9.0f, 88.5f, 1.2f, true,  kPodH, kSkyPalettes[1].pier_col, kSkyPalettes[1].trim_col, warm_back);
    add_podium_facade_z(pd, gl,  33.0f,  88.5f,-77.0f, 1.2f, false, kPodH, kSkyPalettes[1].pier_col, kSkyPalettes[1].trim_col, warm_back);
    add_podium_facade_z(pd, gl,  33.0f,  40.0f, -9.0f, 1.2f, true,  kPodH, kSkyPalettes[1].pier_col, kSkyPalettes[1].trim_col, warm_back);
    add_podium_facade_z(pd, gl,  52.0f,  88.5f, -9.0f, 1.2f, true,  kPodH, kSkyPalettes[1].pier_col, kSkyPalettes[1].trim_col, warm_back);
    add_metropolis_skyscraper(sk, pd, -56.0f, 60.0f, kPodH, 32.0f, 38.0f, 68.0f, 1, 0.08f, true);
    add_metropolis_skyscraper(sk, pd, -24.0f, 68.0f, kPodH, 24.0f, 28.0f, 54.0f, 3, 0.14f, false);

    // 2) SE Inner Block: x in [9, 77], z in [33, 88.5] — houses Shop 4 (Relief Pharmacy at x=9, z in [40,52])
    pd.add_box({ 49.0f, 0.5f * kPodH, 60.75f}, {28.0f, 0.5f * kPodH, 27.75f}, kSkyPalettes[0].pier_col);
    pd.add_box({ 15.0f, 0.5f * kPodH, 36.50f}, { 6.0f, 0.5f * kPodH,  3.50f}, kSkyPalettes[0].pier_col);
    pd.add_box({ 15.0f, 0.5f * kPodH, 70.25f}, { 6.0f, 0.5f * kPodH, 18.25f}, kSkyPalettes[0].pier_col);
    add_podium_facade_x(pd, gl,   9.0f,  77.0f, 33.0f, 1.2f, false, kPodH, kSkyPalettes[0].pier_col, kSkyPalettes[0].trim_col, cool_back);
    add_podium_facade_x(pd, gl,   9.0f,  77.0f, 88.5f, 1.2f, true,  kPodH, kSkyPalettes[0].pier_col, kSkyPalettes[0].trim_col, cool_back);
    add_podium_facade_z(pd, gl,  33.0f,  88.5f, 77.0f, 1.2f, true,  kPodH, kSkyPalettes[0].pier_col, kSkyPalettes[0].trim_col, cool_back);
    add_podium_facade_z(pd, gl,  33.0f,  40.0f,  9.0f, 1.2f, false, kPodH, kSkyPalettes[0].pier_col, kSkyPalettes[0].trim_col, cool_back);
    add_podium_facade_z(pd, gl,  52.0f,  88.5f,  9.0f, 1.2f, false, kPodH, kSkyPalettes[0].pier_col, kSkyPalettes[0].trim_col, cool_back);
    add_metropolis_skyscraper(sk, pd,  54.0f, 60.0f, kPodH, 34.0f, 36.0f, 84.0f, 0, 0.20f, true);
    add_metropolis_skyscraper(sk, pd,  24.0f, 68.0f, kPodH, 24.0f, 30.0f, 62.0f, 2, 0.25f, false);

    // 3) NW Inner Block: x in [-77, -9], z in [106.5, 162] — houses Shop 6 (Akiba Capsule at x=-9, z in [120,132])
    pd.add_box({-49.0f, 0.5f * kPodH, 134.25f}, {28.0f, 0.5f * kPodH, 27.75f}, kSkyPalettes[2].pier_col);
    pd.add_box({-15.0f, 0.5f * kPodH, 113.25f}, { 6.0f, 0.5f * kPodH,  6.75f}, kSkyPalettes[2].pier_col);
    pd.add_box({-15.0f, 0.5f * kPodH, 147.00f}, { 6.0f, 0.5f * kPodH, 15.00f}, kSkyPalettes[2].pier_col);
    add_podium_facade_x(pd, gl, -77.0f,  -9.0f, 106.5f, 1.2f, false, kPodH, kSkyPalettes[2].pier_col, kSkyPalettes[2].trim_col, cool_back);
    add_podium_facade_x(pd, gl, -77.0f,  -9.0f, 162.0f, 1.2f, true,  kPodH, kSkyPalettes[2].pier_col, kSkyPalettes[2].trim_col, cool_back);
    add_podium_facade_z(pd, gl, 106.5f, 162.0f, -77.0f, 1.2f, false, kPodH, kSkyPalettes[2].pier_col, kSkyPalettes[2].trim_col, cool_back);
    add_podium_facade_z(pd, gl, 106.5f, 120.0f,  -9.0f, 1.2f, true,  kPodH, kSkyPalettes[2].pier_col, kSkyPalettes[2].trim_col, cool_back);
    add_podium_facade_z(pd, gl, 132.0f, 162.0f,  -9.0f, 1.2f, true,  kPodH, kSkyPalettes[2].pier_col, kSkyPalettes[2].trim_col, cool_back);
    add_metropolis_skyscraper(sk, pd, -54.0f, 134.0f, kPodH, 34.0f, 38.0f, 92.0f, 2, 0.31f, true);
    add_metropolis_skyscraper(sk, pd, -24.0f, 145.0f, kPodH, 24.0f, 26.0f, 58.0f, 0, 0.36f, false);

    // 4) NE Inner Block: x in [9, 77], z in [106.5, 162] — houses Shop 5 (Apex Drift Garage at x=77, z in [120,134])
    pd.add_box({ 36.5f, 0.5f * kPodH, 134.25f}, {27.5f, 0.5f * kPodH, 27.75f}, kSkyPalettes[3].pier_col);
    pd.add_box({ 70.5f, 0.5f * kPodH, 113.25f}, { 6.5f, 0.5f * kPodH,  6.75f}, kSkyPalettes[3].pier_col);
    pd.add_box({ 70.5f, 0.5f * kPodH, 148.00f}, { 6.5f, 0.5f * kPodH, 14.00f}, kSkyPalettes[3].pier_col);
    add_podium_facade_x(pd, gl,   9.0f,  77.0f, 106.5f, 1.2f, false, kPodH, kSkyPalettes[3].pier_col, kSkyPalettes[3].trim_col, warm_back);
    add_podium_facade_x(pd, gl,   9.0f,  77.0f, 162.0f, 1.2f, true,  kPodH, kSkyPalettes[3].pier_col, kSkyPalettes[3].trim_col, warm_back);
    add_podium_facade_z(pd, gl, 106.5f, 162.0f,   9.0f, 1.2f, false, kPodH, kSkyPalettes[3].pier_col, kSkyPalettes[3].trim_col, warm_back);
    add_podium_facade_z(pd, gl, 106.5f, 120.0f,  77.0f, 1.2f, true,  kPodH, kSkyPalettes[3].pier_col, kSkyPalettes[3].trim_col, warm_back);
    add_podium_facade_z(pd, gl, 134.0f, 162.0f,  77.0f, 1.2f, true,  kPodH, kSkyPalettes[3].pier_col, kSkyPalettes[3].trim_col, warm_back);
    add_metropolis_skyscraper(sk, pd,  34.0f, 134.0f, kPodH, 36.0f, 38.0f, 88.0f, 3, 0.41f, true);
    add_metropolis_skyscraper(sk, pd,  60.0f, 147.0f, kPodH, 24.0f, 24.0f, 64.0f, 1, 0.46f, false);

    // Rooftop/Podium CBD Branding Signboards on inner blocks
    add_urban_sign_xy(sg, -62.0f, -44.0f, 4.3f, 5.9f, 32.3f, true,  1, 3, true); // "PARABOLA CBD"
    add_urban_sign_xy(sg,  44.0f,  62.0f, 4.3f, 5.9f, 32.3f, true,  2, 3, true); // "SKYLINE CTR"

    // --- CONTINUOUS OUTER PERIMETER PODIUMS & PHYSICAL BOUNDARY BARRIERS ---
    // West Outer Perimeter (x = -104, cleanly split around Shop 0 [46..58] & Shop 1 [114..126]!)
    add_podium_facade_z(pd, gl,   7.0f,  46.0f, -104.0f, 14.0f, true, kPodH, kSkyPalettes[0].pier_col, kSkyPalettes[0].trim_col, cool_back);
    add_podium_facade_z(pd, gl,  58.0f, 114.0f, -104.0f, 14.0f, true, kPodH, kSkyPalettes[1].pier_col, kSkyPalettes[1].trim_col, warm_back);
    add_podium_facade_z(pd, gl, 126.0f, 193.0f, -104.0f, 14.0f, true, kPodH, kSkyPalettes[2].pier_col, kSkyPalettes[2].trim_col, cool_back);

    // East Outer Perimeter (x = +104, cleanly split around Shop 2 [114..128]!)
    add_podium_facade_z(pd, gl,   7.0f, 114.0f,  104.0f, 14.0f, false, kPodH, kSkyPalettes[3].pier_col, kSkyPalettes[3].trim_col, warm_back);
    add_podium_facade_z(pd, gl, 128.0f, 193.0f,  104.0f, 14.0f, false, kPodH, kSkyPalettes[0].pier_col, kSkyPalettes[0].trim_col, cool_back);

    // South Outer Perimeter (z = 7.0 outside Entry Plaza |x| > 22, with recessed dead-end roadwork bays!)
    add_podium_facade_x(pd, gl, -104.0f, -66.0f, 7.0f, 14.0f, true, kPodH, kSkyPalettes[2].pier_col, kSkyPalettes[2].trim_col, cool_back);
    add_podium_facade_x(pd, gl,  -52.0f, -22.0f, 7.0f, 14.0f, true, kPodH, kSkyPalettes[1].pier_col, kSkyPalettes[1].trim_col, warm_back);
    add_podium_facade_x(pd, gl,   22.0f,  52.0f, 7.0f, 14.0f, true, kPodH, kSkyPalettes[0].pier_col, kSkyPalettes[0].trim_col, cool_back);
    add_podium_facade_x(pd, gl,   66.0f, 104.0f, 7.0f, 14.0f, true, kPodH, kSkyPalettes[3].pier_col, kSkyPalettes[3].trim_col, warm_back);
    // Physical concrete Jersey barriers + detour signs blocking the 2 recessed south side-street stubs!
    add_roadwork_barricade(pr, -59.0f, 7.1f, 7.0f, true);
    add_roadwork_barricade(pr,  59.0f, 7.1f, 7.0f, true);
    add_urban_sign_xy(sg, -62.5f, -55.5f, 2.0f, 3.1f, 7.45f, false, 0, 3, true); // "CAUTION DETOUR"
    add_urban_sign_xy(sg,  55.5f,  62.5f, 2.0f, 3.1f, 7.45f, false, 0, 3, true);

    // North Outer Perimeter (z = 193.0, cleanly split around Exit 8 Ramp [-9..9] & Shop 7 [-26..-14]!)
    add_podium_facade_x(pd, gl, -104.0f, -66.0f, 193.0f, 14.0f, false, kPodH, kSkyPalettes[1].pier_col, kSkyPalettes[1].trim_col, warm_back);
    add_podium_facade_x(pd, gl,  -52.0f, -26.0f, 193.0f, 14.0f, false, kPodH, kSkyPalettes[2].pier_col, kSkyPalettes[2].trim_col, cool_back);
    add_podium_facade_x(pd, gl,  -14.0f,  -8.4f, 193.0f, 14.0f, false, kPodH, kSkyPalettes[3].pier_col, kSkyPalettes[3].trim_col, cool_back);
    add_podium_facade_x(pd, gl,    8.4f,  52.0f, 193.0f, 14.0f, false, kPodH, kSkyPalettes[0].pier_col, kSkyPalettes[0].trim_col, cool_back);
    add_podium_facade_x(pd, gl,   66.0f, 104.0f, 193.0f, 14.0f, false, kPodH, kSkyPalettes[1].pier_col, kSkyPalettes[1].trim_col, warm_back);
    // Physical concrete Jersey barriers closing the 2 recessed north side-street dead-ends!
    add_roadwork_barricade(pr, -59.0f, 192.9f, 7.0f, true);
    add_roadwork_barricade(pr,  59.0f, 192.9f, 7.0f, true);
    add_urban_sign_xy(sg, -62.5f, -55.5f, 2.0f, 3.1f, 192.55f, true, 0, 3, true);
    add_urban_sign_xy(sg,  55.5f,  62.5f, 2.0f, 3.1f, 192.55f, true, 0, 3, true);

    // --- 18 TOWERING OUTER SKYLINE LANDMARKS (85m - 145m, base_y = 5.2m!) ---
    struct OuterSkySpec { float cx, cz, wx, dz, h; int pal; float seed; };
    const OuterSkySpec outer_towers[] = {
        // West Skyline Wall
        {-124.0f,  26.0f, 32.0f, 34.0f,  98.0f, 0, 0.50f},
        {-124.0f,  78.0f, 34.0f, 38.0f, 126.0f, 1, 0.54f},
        {-124.0f, 136.0f, 32.0f, 36.0f, 114.0f, 2, 0.58f},
        {-124.0f, 186.0f, 34.0f, 36.0f, 138.0f, 0, 0.62f},
        // East Skyline Wall
        { 124.0f,  26.0f, 32.0f, 34.0f, 108.0f, 3, 0.65f},
        { 124.0f,  78.0f, 34.0f, 38.0f, 142.0f, 0, 0.69f},
        { 124.0f, 136.0f, 32.0f, 36.0f, 118.0f, 1, 0.73f},
        { 124.0f, 186.0f, 34.0f, 36.0f, 132.0f, 2, 0.76f},
        // North Horizon Flanking Exit 8
        { -84.0f, 214.0f, 34.0f, 32.0f, 122.0f, 1, 0.79f},
        { -34.0f, 218.0f, 30.0f, 30.0f, 104.0f, 2, 0.82f},
        {  34.0f, 218.0f, 30.0f, 30.0f, 116.0f, 0, 0.85f},
        {  84.0f, 214.0f, 34.0f, 32.0f, 145.0f, 3, 0.88f},
        // South Skyline Framing Behind Restroom
        { -84.0f, -14.0f, 34.0f, 30.0f,  92.0f, 2, 0.90f},
        { -36.0f, -16.0f, 28.0f, 26.0f,  86.0f, 1, 0.92f},
        {  36.0f, -16.0f, 28.0f, 26.0f,  94.0f, 0, 0.94f},
        {  84.0f, -14.0f, 34.0f, 30.0f, 106.0f, 3, 0.96f},
        // Far Corner Super-Tall Landmark Anchors
        {-158.0f, 112.0f, 38.0f, 40.0f, 144.0f, 0, 0.11f},
        { 158.0f, 112.0f, 38.0f, 40.0f, 140.0f, 2, 0.23f}
    };
    for (const auto& t : outer_towers) {
        add_metropolis_skyscraper(sk, pd, t.cx, t.cz, kPodH, t.wx, t.dz, t.h, t.pal, t.seed, true);
    }

    // -------------------------------------------------------------------------
    // D. 8 Seamlessly Enterable Ground-Floor Shops (Walk-In Interiors + Props!)
    // -------------------------------------------------------------------------
    // Shop 0: PARABOLA MART 24H (West Ave: [-115,-104] x [46,58])
    {
        const auto& s = urban_layout::kUrbanShops[0];
        build_enterable_shop_enclosure(rd, sh, gl, sg, s, {
            {0.92f, 0.94f, 0.95f, 1.0f}, {0.94f, 0.96f, 0.96f, 1.0f}, {0.96f, 0.98f, 0.99f, 1.0f},
            {0.98f, 1.00f, 1.00f, 1.0f}, {0.92f, 0.94f, 0.96f, 1.0f}, {0.14f, 0.78f, 0.56f, 1.0f},
            0, 0, 3.05f
        });
        // Iconic mint-orange double stripe above storefront
        sh.add_box({s.max_x + 0.23f, 2.94f, 52.0f}, {0.22f, 0.12f, 6.0f}, {0.98f, 0.54f, 0.14f, 1.0f});
        // Refrigerated drink wall along back (x in [-114.9, -113.8])
        sh.add_box({-114.35f, 1.12f, 52.0f}, {0.52f, 1.12f, 5.0f}, {0.86f, 0.94f, 0.98f, 1.0f});
        for (int r = 0; r < 4; ++r) {
            const float sy = 0.55f + static_cast<float>(r) * 0.42f;
            sh.add_box({-113.82f, sy, 52.0f}, {0.06f, 0.14f, 4.6f},
                       (r % 2 == 0) ? Vec4{0.24f, 0.84f, 0.98f, 1.0f} : Vec4{0.98f, 0.66f, 0.22f, 1.0f});
        }
        // Two colorful snack aisles
        for (float az : {49.6f, 54.4f}) {
            sh.add_box({-111.6f, 0.82f, az}, {0.75f, 0.82f, 1.38f}, {0.88f, 0.90f, 0.92f, 1.0f});
            sh.add_box({-111.6f, 1.32f, az}, {0.78f, 0.12f, 1.30f}, {0.98f, 0.40f, 0.34f, 1.0f});
            sh.add_box({-111.6f, 0.88f, az}, {0.78f, 0.12f, 1.30f}, {0.98f, 0.82f, 0.24f, 1.0f});
        }
        // Checkout counter & glowing POS register
        sh.add_box({-107.6f, 0.50f, 56.4f}, {0.96f, 0.50f, 1.18f}, {0.84f, 0.88f, 0.90f, 1.0f});
        sh.add_box({-107.6f, 1.02f, 56.4f}, {1.00f, 0.04f, 1.22f}, {0.14f, 0.78f, 0.56f, 1.0f});
        sh.add_box({-107.8f, 1.24f, 57.1f}, {0.26f, 0.20f, 0.22f}, {0.18f, 0.20f, 0.24f, 1.0f});
    }

    // Shop 1: NEON NOODLE LAB (West Ave: [-114,-104] x [114,126])
    {
        const auto& s = urban_layout::kUrbanShops[1];
        build_enterable_shop_enclosure(rd, sh, gl, sg, s, {
            {0.34f, 0.24f, 0.17f, 1.0f}, {0.42f, 0.31f, 0.22f, 1.0f}, {0.24f, 0.17f, 0.13f, 1.0f},
            {1.00f, 0.84f, 0.54f, 1.0f}, {0.30f, 0.19f, 0.14f, 1.0f}, {0.78f, 0.18f, 0.14f, 1.0f},
            1, 0, 2.95f
        });
        // Pass-through noren curtains over open doorway (y=2.35..2.92 — player walks cleanly beneath!)
        for (int i = 0; i < 4; ++i) {
            const float nz = 118.6f + static_cast<float>(i) * 0.92f;
            sh.add_box({s.max_x + 0.08f, 2.64f, nz}, {0.04f, 0.28f, 0.38f}, {0.14f, 0.20f, 0.42f, 1.0f});
        }
        // Glowing red paper lanterns along exterior eaves & interior bar
        for (int i = 0; i < 4; ++i) {
            const float lz = 115.6f + static_cast<float>(i) * 2.9f;
            add_sphere(sh, {s.max_x + 0.70f, 2.72f, lz}, 0.24f, 8, 6, {1.00f, 0.28f, 0.18f, 1.0f});
        }
        // L-shaped timber ramen bar counter, stools & steaming copper broth pots
        sh.add_box({-110.7f, 0.52f, 120.35f}, {0.86f, 0.52f, 3.80f}, {0.58f, 0.38f, 0.22f, 1.0f});
        sh.add_box({-108.3f, 0.52f, 123.50f}, {1.50f, 0.52f, 0.68f}, {0.58f, 0.38f, 0.22f, 1.0f});
        for (int i = 0; i < 4; ++i) {
            const float sz = 117.2f + static_cast<float>(i) * 1.65f;
            sh.add_tapered_limb({-109.1f, 0.04f, sz}, {-109.1f, 0.58f, sz}, 0.18f, 0.18f, 8, {0.36f, 0.22f, 0.14f, 1.0f}, true);
        }
        sh.add_tapered_limb({-112.4f, 0.60f, 119.2f}, {-112.4f, 1.08f, 119.2f}, 0.34f, 0.34f, 10, {0.80f, 0.50f, 0.24f, 1.0f}, true);
        sh.add_tapered_limb({-112.4f, 0.60f, 121.0f}, {-112.4f, 1.08f, 121.0f}, 0.34f, 0.34f, 10, {0.80f, 0.50f, 0.24f, 1.0f}, true);
    }

    // Shop 2: ARCADE 88 (East Blvd: [104,116] x [114,128])
    {
        const auto& s = urban_layout::kUrbanShops[2];
        build_enterable_shop_enclosure(rd, sh, gl, sg, s, {
            {0.12f, 0.11f, 0.22f, 1.0f}, {0.16f, 0.14f, 0.28f, 1.0f}, {0.10f, 0.09f, 0.18f, 1.0f},
            {0.98f, 0.24f, 0.78f, 1.0f}, {0.16f, 0.13f, 0.28f, 1.0f}, {0.18f, 0.92f, 0.98f, 1.0f},
            2, 0, 3.15f
        });
        // North arcade cabinet row + South crane/claw machine row
        for (int i = 0; i < 4; ++i) {
            const float ax = 107.4f + static_cast<float>(i) * 2.0f;
            sh.add_box({ax, 1.00f, 127.1f}, {0.66f, 1.00f, 0.64f}, {0.20f, 0.20f, 0.34f, 1.0f});
            sh.add_box({ax, 1.32f, 126.42f}, {0.52f, 0.36f, 0.04f},
                       (i % 2 == 0) ? Vec4{0.20f, 0.96f, 1.00f, 1.0f} : Vec4{1.00f, 0.34f, 0.82f, 1.0f});
            // Claw machine on South wall
            sh.add_box({ax, 0.45f, 114.9f}, {0.68f, 0.45f, 0.64f}, {0.92f, 0.26f, 0.56f, 1.0f});
            gl.add_box({ax, 1.36f, 114.9f}, {0.64f, 0.46f, 0.60f}, {0.72f, 0.92f, 1.00f, 0.32f});
            add_sphere(sh, {ax, 1.06f, 114.9f}, 0.22f, 7, 5, {1.00f, 0.86f, 0.28f, 1.0f});
        }
        // Center cabinet & token counter island (holds Neon Energy & Retro Soda!)
        sh.add_box({111.0f, 0.50f, 121.0f}, {1.35f, 0.50f, 1.95f}, {0.18f, 0.16f, 0.30f, 1.0f});
        sh.add_box({111.0f, 1.00f, 121.0f}, {1.40f, 0.04f, 2.00f}, {0.20f, 0.94f, 1.00f, 1.0f});
        sh.add_box({111.6f, 1.48f, 121.0f}, {0.52f, 0.48f, 1.45f}, {0.22f, 0.18f, 0.36f, 1.0f});
    }

    // Shop 3: DRIP & DRIFT CAFE (SW Inner Block: [-21,-9] x [40,52])
    {
        const auto& s = urban_layout::kUrbanShops[3];
        build_enterable_shop_enclosure(rd, sh, gl, sg, s, {
            {0.58f, 0.44f, 0.30f, 1.0f}, {0.92f, 0.88f, 0.80f, 1.0f}, {0.42f, 0.30f, 0.20f, 1.0f},
            {1.00f, 0.88f, 0.64f, 1.0f}, {0.30f, 0.22f, 0.16f, 1.0f}, {0.88f, 0.68f, 0.38f, 1.0f},
            3, 0, 3.05f
        });
        // Espresso bar counter + chrome espresso machine + pastry display case
        sh.add_box({-18.4f, 0.52f, 46.0f}, {0.96f, 0.52f, 3.95f}, {0.44f, 0.29f, 0.18f, 1.0f});
        sh.add_box({-18.4f, 1.04f, 46.0f}, {1.02f, 0.04f, 4.02f}, {0.94f, 0.91f, 0.86f, 1.0f});
        sh.add_box({-18.8f, 1.38f, 44.0f}, {0.36f, 0.32f, 0.62f}, {0.82f, 0.85f, 0.88f, 1.0f}); // Espresso machine
        gl.add_box({-18.0f, 1.32f, 48.6f}, {0.44f, 0.26f, 0.90f}, {0.80f, 0.92f, 0.96f, 0.35f}); // Pastry case
        // Two warm cafe window tables + pendant lamps
        for (float tz : {41.9f, 50.1f}) {
            sh.add_tapered_limb({-12.7f, 0.04f, tz}, {-12.7f, 0.78f, tz}, 0.10f, 0.10f, 8, {0.20f, 0.18f, 0.16f, 1.0f}, true);
            sh.add_tapered_limb({-12.7f, 0.76f, tz}, {-12.7f, 0.82f, tz}, 0.62f, 0.62f, 12, {0.66f, 0.48f, 0.30f, 1.0f}, true);
            add_sphere(sh, {-12.7f, 3.20f, tz}, 0.20f, 8, 6, {1.00f, 0.90f, 0.62f, 1.0f});
        }
    }

    // Shop 4: RELIEF PHARMACY (SE Inner Block: [9,21] x [40,52])
    {
        const auto& s = urban_layout::kUrbanShops[4];
        build_enterable_shop_enclosure(rd, sh, gl, sg, s, {
            {0.93f, 0.97f, 0.95f, 1.0f}, {0.95f, 0.98f, 0.97f, 1.0f}, {0.96f, 0.99f, 0.98f, 1.0f},
            {0.92f, 1.00f, 0.96f, 1.0f}, {0.92f, 0.96f, 0.94f, 1.0f}, {0.14f, 0.78f, 0.52f, 1.0f},
            0, 1, 3.05f
        });
        // Glowing emerald pharmacy cross on exterior & behind counter
        const Vec4 rx_green{0.14f, 0.88f, 0.54f, 1.0f};
        sh.add_box({20.85f, 2.45f, 46.0f}, {0.06f, 0.58f, 0.18f}, rx_green);
        sh.add_box({20.85f, 2.45f, 46.0f}, {0.06f, 0.18f, 0.58f}, rx_green);
        // Pharmacy counter & stocked medicine aisles
        sh.add_box({18.4f, 0.50f, 46.0f}, {0.96f, 0.50f, 3.76f}, {0.90f, 0.95f, 0.94f, 1.0f});
        sh.add_box({18.4f, 1.02f, 46.0f}, {1.00f, 0.04f, 3.82f}, rx_green);
        for (float mz : {42.5f, 49.5f}) {
            sh.add_box({13.5f, 0.78f, mz}, {0.96f, 0.78f, 0.66f}, {0.88f, 0.92f, 0.92f, 1.0f});
            sh.add_box({13.5f, 1.26f, mz}, {0.98f, 0.12f, 0.68f}, {0.26f, 0.82f, 0.64f, 1.0f});
            sh.add_box({13.5f, 0.82f, mz}, {0.98f, 0.12f, 0.68f}, {0.36f, 0.74f, 0.98f, 1.0f});
        }
    }

    // Shop 5: APEX DRIFT GARAGE (NE Inner Block: [64,77] x [120,134], wide 5.6m shutter bay!)
    {
        const auto& s = urban_layout::kUrbanShops[5];
        build_enterable_shop_enclosure(rd, sh, gl, sg, s, {
            {0.34f, 0.36f, 0.40f, 1.0f}, {0.42f, 0.44f, 0.48f, 1.0f}, {0.26f, 0.28f, 0.32f, 1.0f},
            {1.00f, 0.96f, 0.82f, 1.0f}, {0.22f, 0.24f, 0.28f, 1.0f}, {0.98f, 0.78f, 0.14f, 1.0f},
            1, 1, 3.45f
        });
        // Yellow-black safety floor stripes & rolled-up corrugated shutter drum overhead
        for (int i = 0; i < 6; ++i) {
            sh.add_box({75.8f, 0.042f, 124.5f + static_cast<float>(i) * 0.95f}, {0.45f, 0.006f, 0.35f},
                       (i % 2 == 0) ? line_yellow : Vec4{0.12f, 0.13f, 0.15f, 1.0f});
        }
        sh.add_box({76.8f, 3.72f, 127.0f}, {0.24f, 0.26f, 2.85f}, {0.58f, 0.61f, 0.66f, 1.0f}); // Rolled shutter box
        // Red tool cabinets & workbench (west wall)
        sh.add_box({65.4f, 0.50f, 126.75f}, {0.96f, 0.50f, 4.70f}, {0.86f, 0.18f, 0.18f, 1.0f});
        sh.add_box({65.4f, 1.02f, 126.75f}, {1.00f, 0.04f, 4.76f}, {0.22f, 0.24f, 0.28f, 1.0f});
        // Stacked black slick racing tires (south & north corners)
        for (float tz : {121.2f, 132.8f}) {
            for (int tx = 0; tx < 3; ++tx) {
                for (int ty = 0; ty < 4; ++ty) {
                    const float rx = 69.2f + static_cast<float>(tx) * 1.15f;
                    const float ry = 0.20f + static_cast<float>(ty) * 0.34f;
                    sh.add_tapered_limb({rx, ry - 0.14f, tz}, {rx, ry + 0.14f, tz}, 0.42f, 0.42f, 12, {0.11f, 0.12f, 0.14f, 1.0f}, true);
                    sh.add_tapered_limb({rx, ry - 0.15f, tz}, {rx, ry + 0.15f, tz}, 0.22f, 0.22f, 10, {0.84f, 0.86f, 0.90f, 1.0f}, true);
                }
            }
        }
    }

    // Shop 6: AKIBA CAPSULE & FIGURES (NW Inner Block: [-21,-9] x [120,132])
    {
        const auto& s = urban_layout::kUrbanShops[6];
        build_enterable_shop_enclosure(rd, sh, gl, sg, s, {
            {0.92f, 0.90f, 0.96f, 1.0f}, {0.95f, 0.92f, 0.98f, 1.0f}, {0.96f, 0.94f, 0.99f, 1.0f},
            {1.00f, 0.96f, 1.00f, 1.0f}, {0.94f, 0.90f, 0.98f, 1.0f}, {1.00f, 0.38f, 0.74f, 1.0f},
            2, 1, 3.05f
        });
        // Row of colorful gachapon capsule machines along North wall
        const Vec4 gacha_cols[4] = {
            {1.00f, 0.38f, 0.68f, 1.0f}, {0.26f, 0.86f, 1.00f, 1.0f},
            {1.00f, 0.82f, 0.24f, 1.0f}, {0.58f, 0.44f, 1.00f, 1.0f}
        };
        for (int i = 0; i < 6; ++i) {
            const float gx = -19.0f + static_cast<float>(i) * 1.38f;
            sh.add_box({gx, 0.56f, 131.2f}, {0.56f, 0.56f, 0.54f}, gacha_cols[i % 4]);
            gl.add_box({gx, 1.44f, 131.2f}, {0.52f, 0.34f, 0.50f}, {0.86f, 0.94f, 1.00f, 0.35f});
            add_sphere(sh, {gx, 1.35f, 131.2f}, 0.24f, 7, 5, gacha_cols[(i + 1) % 4]);
        }
        // Two illuminated glass display pedestals with stylized figurine silhouettes
        for (int pi = 0; pi < 2; ++pi) {
            const float pz = (pi == 0) ? 123.9f : 128.1f;
            sh.add_box({-15.7f, 0.50f, pz}, {0.86f, 0.50f, 0.86f}, {0.94f, 0.95f, 0.98f, 1.0f});
            gl.add_box({-15.7f, 1.40f, pz}, {0.80f, 0.42f, 0.80f}, {0.78f, 0.92f, 1.00f, 0.30f});
            // Stylized anime figurine silhouette on display stand
            sh.add_tapered_limb({-15.7f, 1.02f, pz}, {-15.7f, 1.48f, pz}, 0.14f, 0.08f, 8, gacha_cols[pi * 2], true);
            add_sphere(sh, {-15.7f, 1.58f, pz}, 0.11f, 8, 6, {0.98f, 0.88f, 0.84f, 1.0f});
        }
        // Checkout counter (west-south)
        sh.add_box({-19.6f, 0.50f, 123.1f}, {0.76f, 0.50f, 2.05f}, {0.96f, 0.44f, 0.74f, 1.0f});
        sh.add_box({-19.6f, 1.02f, 123.1f}, {0.80f, 0.04f, 2.10f}, {0.98f, 0.98f, 1.00f, 1.0f});
    }

    // Shop 7: EXIT 8 BOOKS & VINYL (North Ave: [-26,-14] x [193,203])
    {
        const auto& s = urban_layout::kUrbanShops[7];
        build_enterable_shop_enclosure(rd, sh, gl, sg, s, {
            {0.34f, 0.23f, 0.15f, 1.0f}, {0.28f, 0.20f, 0.15f, 1.0f}, {0.22f, 0.16f, 0.12f, 1.0f},
            {1.00f, 0.80f, 0.44f, 1.0f}, {0.26f, 0.18f, 0.13f, 1.0f}, {0.88f, 0.62f, 0.24f, 1.0f},
            3, 1, 3.00f
        });
        // Towering walnut bookshelves along West & East interior walls with colorful spines
        for (float bx : {-24.9f, -15.1f}) {
            sh.add_box({bx, 1.18f, 198.0f}, {0.66f, 1.18f, 3.45f}, {0.30f, 0.19f, 0.12f, 1.0f});
            for (int r = 0; r < 4; ++r) {
                const float by = 0.48f + static_cast<float>(r) * 0.46f;
                const float inward = (bx < -20.0f) ? 0.64f : -0.64f;
                sh.add_box({bx + inward, by, 198.0f}, {0.06f, 0.16f, 3.20f},
                           (r % 2 == 0) ? Vec4{0.78f, 0.28f, 0.24f, 1.0f} : Vec4{0.24f, 0.48f, 0.68f, 1.0f});
            }
        }
        // Vinyl listening counter + amber desk lamps + eerie "04:44" archive wall clock!
        sh.add_box({-20.0f, 0.50f, 201.2f}, {2.55f, 0.50f, 0.76f}, {0.36f, 0.22f, 0.14f, 1.0f});
        sh.add_box({-20.0f, 1.02f, 201.2f}, {2.62f, 0.04f, 0.82f}, {0.84f, 0.68f, 0.44f, 1.0f});
        // Turntable platter & warm amber desk lamp
        sh.add_tapered_limb({-21.6f, 1.05f, 201.2f}, {-21.6f, 1.10f, 201.2f}, 0.26f, 0.26f, 12, {0.10f, 0.10f, 0.12f, 1.0f}, true);
        add_sphere(sh, {-18.2f, 1.48f, 201.2f}, 0.18f, 8, 6, {1.00f, 0.78f, 0.34f, 1.0f});
        // Subtle uncanny archive sign on north back wall (flickers with anomaly!)
        add_urban_sign_xy(sg, -22.2f, -17.8f, 2.15f, 3.05f, 202.75f, true, 0, 2, true);
    }

    // -------------------------------------------------------------------------
    // E. Street Landmarks: Bus Stop Shelter & Corner Pit-Stop Restroom Kiosk
    // -------------------------------------------------------------------------
    // Bus Stop Shelter (East Blvd outer sidewalk, x in [100.8, 103.8], z in [52, 60])
    pr.add_box({102.3f, 2.95f, 56.0f}, {1.40f, 0.10f, 3.90f}, steel_c);
    pr.add_box({103.5f, 1.48f, 52.4f}, {0.10f, 1.48f, 0.10f}, steel_c);
    pr.add_box({103.5f, 1.48f, 59.6f}, {0.10f, 1.48f, 0.10f}, steel_c);
    gl.add_box({103.45f, 1.48f, 56.0f}, {0.04f, 1.36f, 3.52f}, glass_rail_c);
    pr.add_box({102.4f, 0.48f, 56.0f}, {0.38f, 0.08f, 2.60f}, {0.66f, 0.46f, 0.26f, 1.0f});
    add_urban_sign_zy(sg, 100.82f, 53.5f, 58.5f, 3.08f, 3.82f, false, 2, 2, true); // "BUS STOP"

    // Corner Pit-Stop Restroom Kiosk (at urban_layout::kCornerRestroomPos = {44.0, 0, 189.0})
    {
        const Vec3 rp = urban_layout::kCornerRestroomPos;
        pr.add_box({rp.x, 1.65f, rp.z}, {2.15f, 1.65f, 1.95f}, {0.88f, 0.91f, 0.94f, 1.0f});
        pr.add_box({rp.x, 3.35f, rp.z}, {2.35f, 0.16f, 2.15f}, {0.18f, 0.54f, 0.78f, 1.0f});
        pr.add_box({rp.x, 1.18f, rp.z - 1.96f}, {0.64f, 1.18f, 0.06f}, {0.20f, 0.24f, 0.30f, 1.0f});
        pr.add_box({rp.x + 0.38f, 1.18f, rp.z - 2.00f}, {0.16f, 0.06f, 0.06f}, {0.96f, 0.84f, 0.28f, 1.0f});
        add_urban_sign_xy(sg, rp.x - 1.95f, rp.x + 1.95f, 3.45f, 4.25f, rp.z - 2.20f, true, 1, 2, true);
    }

    // -------------------------------------------------------------------------
    // F. Continuous Street Dressing (Streetlamps, Trees, Bollards & Parked Cars)
    // -------------------------------------------------------------------------
    for (float x = -90.0f; x <= 90.0f; x += 22.5f) {
        if (std::fabs(x) > 14.0f) {
            add_streetlamp(pr, x,  11.4f, 0.0f,  1.0f);
            add_streetlamp(pr, x, 183.6f, 0.0f, -1.0f);
        }
        if (std::fabs(x) > 24.0f && std::fabs(x - 44.0f) > 7.0f) {
            add_sidewalk_tree(pr, x + 7.5f, 10.6f, 1.02f + rng.next_range_f(0.0f, 0.16f), rng);
            add_sidewalk_tree(pr, x - 7.5f, 186.0f, 1.02f + rng.next_range_f(0.0f, 0.16f), rng);
        }
    }
    for (float z = 36.0f; z <= 162.0f; z += 22.0f) {
        add_streetlamp(pr, -98.6f, z,  1.0f, 0.0f);
        add_streetlamp(pr,  98.6f, z, -1.0f, 0.0f);
        add_streetlamp(pr, -81.4f, z, -1.0f, 0.0f);
        add_streetlamp(pr,  81.4f, z,  1.0f, 0.0f);
        if (std::fabs(z - 52.0f) > 9.0f && std::fabs(z - 120.0f) > 9.0f) {
            add_sidewalk_tree(pr, -100.8f, z + 8.0f, 1.04f, rng);
        }
        if (std::fabs(z - 56.0f) > 8.0f && std::fabs(z - 121.0f) > 10.0f) {
            add_sidewalk_tree(pr,  100.8f, z + 8.0f, 1.04f, rng);
        }
    }
    // Central Cross-Promenade Lamps & Planter Trees (keeping all shop fronts clear!)
    for (float az : {37.0f, 70.0f, 113.0f, 148.0f}) {
        add_streetlamp(pr, -7.8f, az,  1.0f, 0.0f);
        add_streetlamp(pr,  7.8f, az, -1.0f, 0.0f);
    }
    for (float ax : {-60.0f, -24.0f, 24.0f, 60.0f}) {
        add_sidewalk_tree(pr, ax,  90.2f, 0.94f, rng);
        add_sidewalk_tree(pr, ax, 104.8f, 0.94f, rng);
    }

    // Curbside Bollards & Trash Bins along main avenues
    for (float bx = -84.0f; bx <= 84.0f; bx += 14.0f) {
        if (std::fabs(bx) < 16.0f) continue;
        add_bollard_pair(pr, bx,  11.7f, (static_cast<int>(bx) % 28 == 0));
        add_bollard_pair(pr, bx, 183.3f, (static_cast<int>(bx) % 28 != 0));
    }

    // Parked Static Curbside Cars (matched 1:1 with ExteriorVenueSpec obstacles!)
    const Vec4 car_colors[] = {
        {0.88f, 0.90f, 0.93f, 1.0f}, {0.18f, 0.22f, 0.30f, 1.0f},
        {0.78f, 0.18f, 0.22f, 1.0f}, {0.22f, 0.48f, 0.74f, 1.0f},
        {0.86f, 0.72f, 0.20f, 1.0f}, {0.24f, 0.58f, 0.46f, 1.0f}
    };
    struct ParkedCar { float x, z, yaw; int ci; };
    const ParkedCar parked_cars[] = {
        {-63.8f,  10.65f,  kHalfPi, 0}, { 58.2f,  10.65f,  kHalfPi, 1},
        {-55.8f, 184.45f, -kHalfPi, 2}, { 58.2f, 184.45f, -kHalfPi, 3},
        {-99.35f, 76.20f,  kPi,     4}, { 99.35f, 76.20f,  0.0f,    5}
    };
    for (const auto& pc : parked_cars) {
        add_parked_street_car(pr, gl, pc.x, pc.z, pc.yaw, car_colors[pc.ci]);
    }

    // -------------------------------------------------------------------------
    // G. All 7 Recognizable Physical 3D Seven Deadly Sins Clue Vignettes
    //    (Anchored verbatim to updated kUrbanClues[0..6].local_pos!)
    // -------------------------------------------------------------------------
    // Clue 0 — GLUTTONY
    {
        const Vec3 p = kUrbanClues[0].local_pos;
        cl.add_box({p.x - 0.65f, 1.05f, p.z}, {0.48f, 1.05f, 0.68f}, {0.18f, 0.12f, 0.22f, 1.0f});
        cl.add_box({p.x - 0.15f, 1.26f, p.z}, {0.04f, 0.56f, 0.54f}, {0.98f, 0.54f, 0.16f, 1.0f});
        cl.add_box({p.x - 0.15f, 0.36f, p.z}, {0.08f, 0.22f, 0.48f}, {0.08f, 0.06f, 0.10f, 1.0f});
        const Vec4 can_cols[4] = {
            {0.96f, 0.22f, 0.24f, 1.0f}, {0.20f, 0.88f, 0.96f, 1.0f},
            {0.98f, 0.80f, 0.18f, 1.0f}, {0.32f, 0.92f, 0.42f, 1.0f}
        };
        for (int i = 0; i < 18; ++i) {
            const float ang = static_cast<float>(i) * 1.17f;
            const float rad = 0.24f + static_cast<float>(i % 5) * 0.22f;
            const float cy = (i < 6) ? 0.12f : ((i < 13) ? 0.24f : 0.38f);
            cl.add_tapered_limb({p.x + 0.25f + std::cos(ang) * rad, cy, p.z + std::sin(ang) * rad},
                                {p.x + 0.36f + std::cos(ang) * rad, cy + 0.04f, p.z + std::sin(ang) * rad},
                                0.048f, 0.048f, 6, can_cols[i % 4], true);
        }
    }
    // Clue 1 — GREED
    {
        const Vec3 p = kUrbanClues[1].local_pos;
        const Vec4 gold_a{1.00f, 0.84f, 0.20f, 1.0f};
        const Vec4 gold_b{0.94f, 0.72f, 0.12f, 1.0f};
        const Vec4 iron_c{0.20f, 0.22f, 0.26f, 1.0f};
        for (int i = -2; i <= 2; ++i) {
            const float ox = static_cast<float>(i) * 0.72f;
            cl.add_box({p.x + ox, 0.85f, p.z - 1.25f}, {0.04f, 0.85f, 0.04f}, iron_c);
            cl.add_box({p.x + ox, 0.85f, p.z + 1.25f}, {0.04f, 0.85f, 0.04f}, iron_c);
        }
        cl.add_box({p.x, 1.66f, p.z - 1.25f}, {1.50f, 0.04f, 0.04f}, iron_c);
        cl.add_box({p.x, 1.66f, p.z + 1.25f}, {1.50f, 0.04f, 0.04f}, iron_c);
        add_sphere(cl, {p.x, 0.25f, p.z}, 0.95f, 10, 6, gold_b);
        add_sphere(cl, {p.x + 0.35f, 0.38f, p.z + 0.20f}, 0.56f, 8, 5, gold_a);
        add_sphere(cl, {p.x - 0.38f, 0.32f, p.z - 0.22f}, 0.52f, 8, 5, gold_a);
        for (int b = 0; b < 5; ++b) {
            cl.add_box({p.x - 0.35f + static_cast<float>(b) * 0.18f, 0.95f + static_cast<float>(b % 2) * 0.08f, p.z},
                       {0.14f, 0.06f, 0.26f}, gold_a);
        }
    }
    // Clue 2 — PRIDE
    {
        const Vec3 p = kUrbanClues[2].local_pos;
        const Vec4 gold_frame{0.96f, 0.78f, 0.24f, 1.0f};
        const Vec4 mirror_c{0.82f, 0.90f, 0.98f, 1.0f};
        const Vec4 carpet_c{0.76f, 0.12f, 0.18f, 1.0f};
        cl.add_box({p.x, 0.04f, p.z}, {1.35f, 0.02f, 0.95f}, carpet_c);
        cl.add_box({p.x - 0.52f, 1.30f, p.z}, {0.10f, 1.25f, 0.92f}, gold_frame);
        cl.add_box({p.x - 0.45f, 1.30f, p.z}, {0.04f, 1.08f, 0.74f}, mirror_c);
        cl.add_box({p.x - 0.46f, 2.58f, p.z}, {0.12f, 0.16f, 0.44f}, gold_frame);
        for (int i = -3; i <= 3; ++i) {
            add_sphere(cl, {p.x - 0.42f, 1.30f + static_cast<float>(i) * 0.30f, p.z - 0.42f}, 0.045f, 6, 4, {1.0f, 0.96f, 0.78f, 1.0f});
            add_sphere(cl, {p.x - 0.42f, 1.30f + static_cast<float>(i) * 0.30f, p.z + 0.42f}, 0.045f, 6, 4, {1.0f, 0.96f, 0.78f, 1.0f});
        }
        cl.add_box({p.x + 0.92f, 0.48f, p.z - 0.78f}, {0.05f, 0.48f, 0.05f}, gold_frame);
        cl.add_box({p.x + 0.92f, 0.48f, p.z + 0.78f}, {0.05f, 0.48f, 0.05f}, gold_frame);
        cl.add_tapered_limb({p.x + 0.92f, 0.80f, p.z - 0.78f}, {p.x + 0.92f, 0.72f, p.z + 0.78f}, 0.03f, 0.03f, 6, carpet_c, true);
    }
    // Clue 3 — WRATH
    {
        const Vec3 p = kUrbanClues[3].local_pos;
        const Vec4 red_glow{1.00f, 0.12f, 0.14f, 1.0f};
        cl.add_tapered_limb({p.x, 0.0f, p.z}, {p.x - 0.32f, 2.35f, p.z}, 0.09f, 0.075f, 8, steel_c, true);
        cl.add_tapered_limb({p.x - 0.32f, 2.35f, p.z}, {p.x - 0.12f, 3.85f, p.z}, 0.075f, 0.065f, 8, steel_c, true);
        cl.add_box({p.x - 0.25f, 2.60f, p.z}, {0.28f, 0.56f, 0.28f}, {0.14f, 0.15f, 0.18f, 1.0f});
        add_sphere(cl, {p.x - 0.50f, 2.86f, p.z}, 0.14f, 8, 6, red_glow);
        add_sphere(cl, {p.x - 0.50f, 2.58f, p.z}, 0.11f, 8, 6, {0.24f, 0.12f, 0.12f, 1.0f});
        add_sphere(cl, {p.x - 0.50f, 2.32f, p.z}, 0.11f, 8, 6, {0.12f, 0.18f, 0.14f, 1.0f});
        for (int s = 0; s < 4; ++s) {
            const float sy = 0.85f + static_cast<float>(s) * 0.22f;
            cl.add_tapered_limb({p.x - 0.22f, sy, p.z - 0.22f}, {p.x - 0.38f, sy + 0.18f, p.z + 0.22f}, 0.022f, 0.022f, 5, red_glow, true);
        }
    }
    // Clue 4 — SLOTH
    {
        const Vec3 p = kUrbanClues[4].local_pos;
        const Vec4 brick_c{0.52f, 0.26f, 0.22f, 1.0f};
        cl.add_box({p.x - 0.90f, 1.45f, p.z}, {0.26f, 1.45f, 1.45f}, brick_c);
        for (int i = 0; i < 8; ++i) {
            const float fx = p.x + 1.25f - static_cast<float>(i) * 0.26f;
            const float fy = 0.12f + static_cast<float>(i) * 0.18f;
            cl.add_box({fx, fy, p.z}, {0.14f, 0.07f, 0.62f}, {0.42f, 0.45f, 0.50f, 1.0f});
        }
        cl.add_tapered_limb({p.x + 1.35f, 0.82f, p.z - 0.66f}, {p.x - 0.72f, 2.22f, p.z - 0.66f}, 0.055f, 0.055f, 6, {0.12f, 0.13f, 0.16f, 1.0f}, true);
        cl.add_tapered_limb({p.x + 1.35f, 0.82f, p.z + 0.66f}, {p.x - 0.72f, 2.22f, p.z + 0.66f}, 0.055f, 0.055f, 6, {0.12f, 0.13f, 0.16f, 1.0f}, true);
        cl.add_tapered_limb({p.x + 1.55f, 0.02f, p.z - 0.88f}, {p.x + 1.55f, 0.62f, p.z - 0.88f}, 0.18f, 0.04f, 6, line_yellow, true);
    }
    // Clue 5 — ENVY
    {
        const Vec3 p = kUrbanClues[5].local_pos;
        cl.add_box({p.x + 0.25f, 1.10f, p.z}, {0.52f, 1.10f, 0.66f}, {0.14f, 0.14f, 0.26f, 1.0f});
        cl.add_box({p.x - 0.28f, 1.42f, p.z}, {0.05f, 0.42f, 0.54f}, {0.18f, 0.96f, 1.00f, 1.0f});
        cl.add_box({p.x - 0.31f, 1.42f, p.z}, {0.03f, 0.16f, 0.38f}, {1.00f, 0.86f, 0.18f, 1.0f});
        cl.add_box({p.x + 0.10f, 2.48f, p.z}, {0.12f, 0.14f, 0.46f}, {1.00f, 0.84f, 0.18f, 1.0f});
        add_sphere(cl, {p.x + 0.10f, 2.68f, p.z - 0.16f}, 0.07f, 6, 4, {0.20f, 0.96f, 1.00f, 1.0f});
        add_sphere(cl, {p.x + 0.10f, 2.68f, p.z + 0.16f}, 0.07f, 6, 4, {0.20f, 0.96f, 1.00f, 1.0f});
        add_urban_sign_zy(sg, p.x - 0.32f, p.z - 0.72f, p.z + 0.72f, 2.02f, 2.42f, false, 2, 0, true);
    }
    // Clue 6 — LUST (Mounted on the South Avenue N-S Pedestrian Overpass Deck, y = 4.80m!)
    {
        const Vec3 p = kUrbanClues[6].local_pos;
        const Vec4 rose_c{1.00f, 0.24f, 0.58f, 1.0f};
        const Vec4 gold_c{1.00f, 0.84f, 0.26f, 1.0f};
        cl.add_box({-3.00f, 5.50f, p.z}, {0.06f, 0.56f, 0.42f}, {0.20f, 0.14f, 0.26f, 1.0f});
        cl.add_box({-2.94f, 5.66f, p.z - 0.16f}, {0.02f, 0.18f, 0.14f}, rose_c);
        cl.add_box({-2.93f, 5.58f, p.z + 0.14f}, {0.02f, 0.17f, 0.13f}, {0.98f, 0.94f, 0.96f, 1.0f});
        cl.add_box({-2.93f, 5.30f, p.z - 0.04f}, {0.02f, 0.16f, 0.15f}, gold_c);
        add_sphere(cl, {-2.98f, 6.22f, p.z - 0.08f}, 0.11f, 7, 5, rose_c);
        add_sphere(cl, {-2.98f, 6.22f, p.z + 0.08f}, 0.11f, 7, 5, rose_c);
        cl.add_tapered_limb({-2.98f, 5.96f, p.z}, {-2.98f, 6.22f, p.z}, 0.02f, 0.14f, 6, rose_c, true);
    }

    bundle.chunks.push_back(std::move(ch_roads));
    bundle.chunks.push_back(std::move(ch_podiums));
    bundle.chunks.push_back(std::move(ch_shops));
    bundle.chunks.push_back(std::move(ch_props));
    bundle.chunks.push_back(std::move(ch_clues));
    bundle.chunks.push_back(std::move(ch_glass));
    bundle.chunks.push_back(std::move(ch_signs));
    bundle.chunks.push_back(std::move(ch_skyline));
    bundle.finalize_all();
    return bundle;
}

// =============================================================================
// 3. Sleek Anime Sports Coupe (`build_arcade_race_car_meshes`)
//    Local frame: +Z forward, +Y up, +X left (standard right-handed yaw frame)
// =============================================================================
ArcadeRaceCarMeshes build_arcade_race_car_meshes() {
    ArcadeRaceCarMeshes car{};
    MeshData& b = car.chassis_body;

    const Vec4 body_red{0.92f, 0.18f, 0.24f, 1.0f};
    const Vec4 body_hi{0.98f, 0.30f, 0.32f, 1.0f};
    const Vec4 carbon_c{0.11f, 0.12f, 0.15f, 1.0f};
    const Vec4 stripe_gold{0.98f, 0.82f, 0.26f, 1.0f};
    const Vec4 glass_c{0.16f, 0.26f, 0.38f, 1.0f};
    const Vec4 chrome_c{0.82f, 0.86f, 0.92f, 1.0f};

    auto add_loft = [&](float y0, float w0, float zf0, float zr0,
                        float y1, float w1, float zf1, float zr1, Vec4 col) {
        const Vec3 v[8] = {
            {-w0, y0, zr0}, { w0, y0, zr0}, { w0, y0, zf0}, {-w0, y0, zf0},
            {-w1, y1, zr1}, { w1, y1, zr1}, { w1, y1, zf1}, {-w1, y1, zf1}
        };
        auto quad = [&](int i0, int i1, int i2, int i3) {
            const Vec3& p0 = v[i0]; const Vec3& p1 = v[i1];
            const Vec3& p2 = v[i2]; const Vec3& p3 = v[i3];
            const Vec3 n = normalize_safe(cross(p1 - p0, p2 - p0), {0.0f, 1.0f, 0.0f});
            const uint32_t base = static_cast<uint32_t>(b.vertices.size());
            b.vertices.push_back({p0, n, col, {0.0f, 0.0f}});
            b.vertices.push_back({p1, n, col, {1.0f, 0.0f}});
            b.vertices.push_back({p2, n, col, {1.0f, 1.0f}});
            b.vertices.push_back({p3, n, col, {0.0f, 1.0f}});
            b.indices.push_back(base + 0u); b.indices.push_back(base + 1u); b.indices.push_back(base + 2u);
            b.indices.push_back(base + 0u); b.indices.push_back(base + 2u); b.indices.push_back(base + 3u);
        };
        quad(4, 7, 6, 5);
        quad(0, 1, 2, 3);
        quad(3, 2, 6, 7);
        quad(1, 0, 4, 5);
        quad(2, 1, 5, 6);
        quad(0, 3, 7, 4);
    };

    add_loft(0.18f, 0.96f,  2.26f, -2.18f,  0.28f, 0.94f,  2.22f, -2.14f, carbon_c);
    add_loft(0.28f, 0.95f,  2.18f, -2.12f,  0.64f, 0.98f,  2.06f, -2.06f, body_red);
    add_loft(0.64f, 0.98f,  2.06f, -2.06f,  0.84f, 0.88f,  1.84f, -1.96f, body_hi);
    b.add_box({-0.14f, 0.845f,  1.32f}, {0.06f, 0.015f, 0.56f}, stripe_gold);
    b.add_box({ 0.14f, 0.845f,  1.32f}, {0.06f, 0.015f, 0.56f}, stripe_gold);
    add_loft(0.83f, 0.81f,  0.86f, -1.48f,  1.22f, 0.64f,  0.26f, -0.78f, glass_c);
    add_loft(1.20f, 0.65f,  0.28f, -0.80f,  1.26f, 0.61f,  0.22f, -0.76f, body_red);
    for (float sx : {-0.92f, 0.92f}) {
        for (float wz : {1.34f, -1.32f}) {
            b.add_box({sx * 0.84f, 0.36f, wz}, {0.14f, 0.24f, 0.42f}, carbon_c);
            b.add_box({sx * 1.01f, 0.72f, wz}, {0.06f, 0.07f, 0.44f}, body_hi);
        }
    }
    for (float sx : {-1.0f, 1.0f}) {
        b.add_box({sx * 0.89f, 0.88f, 0.46f}, {0.08f, 0.03f, 0.04f}, carbon_c);
        b.add_box({sx * 0.99f, 0.92f, 0.44f}, {0.09f, 0.06f, 0.08f}, body_red);
    }
    b.add_box({-0.54f, 0.98f, -1.84f}, {0.03f, 0.16f, 0.10f}, carbon_c);
    b.add_box({ 0.54f, 0.98f, -1.84f}, {0.03f, 0.16f, 0.10f}, carbon_c);
    b.add_box({ 0.00f, 1.13f, -1.88f}, {0.92f, 0.03f, 0.18f}, carbon_c);
    b.add_box({-0.93f, 1.13f, -1.88f}, {0.025f, 0.10f, 0.20f}, body_red);
    b.add_box({ 0.93f, 1.13f, -1.88f}, {0.025f, 0.10f, 0.20f}, body_red);
    b.add_box({0.0f, 0.36f,  2.18f}, {0.58f, 0.11f, 0.05f}, carbon_c);
    b.add_box({0.0f, 0.28f, -2.14f}, {0.74f, 0.10f, 0.06f}, carbon_c);
    b.add_tapered_limb({-0.46f, 0.26f, -2.08f}, {-0.46f, 0.26f, -2.24f}, 0.065f, 0.065f, 8, chrome_c, true);
    b.add_tapered_limb({ 0.46f, 0.26f, -2.08f}, { 0.46f, 0.26f, -2.24f}, 0.065f, 0.065f, 8, chrome_c, true);

    const Vec4 led_w{1.00f, 0.98f, 0.88f, 1.0f};
    const Vec4 led_c{0.66f, 0.92f, 1.00f, 1.0f};
    car.headlights.add_box({-0.64f, 0.62f, 2.08f}, {0.24f, 0.065f, 0.06f}, led_w);
    car.headlights.add_box({ 0.64f, 0.62f, 2.08f}, {0.24f, 0.065f, 0.06f}, led_w);
    car.headlights.add_box({-0.64f, 0.68f, 2.06f}, {0.22f, 0.020f, 0.05f}, led_c);
    car.headlights.add_box({ 0.64f, 0.68f, 2.06f}, {0.22f, 0.020f, 0.05f}, led_c);

    const Vec4 tail_r{1.00f, 0.14f, 0.18f, 1.0f};
    car.brake_lights.add_box({ 0.00f, 0.72f, -2.06f}, {0.82f, 0.055f, 0.04f}, tail_r);
    car.brake_lights.add_box({-0.64f, 0.68f, -2.07f}, {0.22f, 0.075f, 0.04f}, tail_r);
    car.brake_lights.add_box({ 0.64f, 0.68f, -2.07f}, {0.22f, 0.075f, 0.04f}, tail_r);

    const Vec4 tire_c{0.10f, 0.11f, 0.13f, 1.0f};
    const Vec4 rim_c{0.84f, 0.87f, 0.92f, 1.0f};
    const Vec4 hub_c{0.92f, 0.20f, 0.22f, 1.0f};
    car.wheel.add_tapered_limb({-0.13f, 0.0f, 0.0f}, {0.13f, 0.0f, 0.0f}, 0.34f, 0.34f, 16, tire_c, true);
    car.wheel.add_tapered_limb({-0.138f, 0.0f, 0.0f}, {0.138f, 0.0f, 0.0f}, 0.22f, 0.22f, 12, rim_c, true);
    car.wheel.add_tapered_limb({-0.145f, 0.0f, 0.0f}, {0.145f, 0.0f, 0.0f}, 0.08f, 0.08f, 8, hub_c, true);
    for (int s = 0; s < 5; ++s) {
        const float a = static_cast<float>(s) * (kTwoPi / 5.0f);
        const Vec3 tip{0.0f, std::cos(a) * 0.21f, std::sin(a) * 0.21f};
        car.wheel.add_tapered_limb({-0.142f, 0.0f, 0.0f}, {-0.142f, tip.y, tip.z}, 0.028f, 0.020f, 5, rim_c, true);
        car.wheel.add_tapered_limb({ 0.142f, 0.0f, 0.0f}, { 0.142f, tip.y, tip.z}, 0.028f, 0.020f, 5, rim_c, true);
    }

    return car;
}

// =============================================================================
// 4. Dawn Exit 8 Coastal Overpass Vista (`build_dawn_overpass_mesh`)
// =============================================================================
MeshData build_dawn_overpass_mesh() {
    MeshData m{};
    const Vec4 deck_c{0.44f, 0.42f, 0.44f, 1.0f};
    const Vec4 curb_c{0.82f, 0.78f, 0.74f, 1.0f};
    const Vec4 rail_c{0.92f, 0.88f, 0.82f, 1.0f};
    const Vec4 gold_line{1.00f, 0.82f, 0.34f, 1.0f};
    const Vec4 ocean_deep{0.18f, 0.34f, 0.56f, 1.0f};
    const Vec4 ocean_warm{0.98f, 0.68f, 0.32f, 1.0f};
    const Vec4 sun_core{1.00f, 0.96f, 0.78f, 1.0f};
    const Vec4 sun_halo{1.00f, 0.74f, 0.38f, 1.0f};

    m.add_box({0.0f, -0.20f, 1.8f}, {42.0f, 0.20f, 4.4f}, deck_c);
    m.add_box({0.0f,  0.03f,-2.35f}, {42.0f, 0.14f, 0.32f}, curb_c);
    m.add_box({0.0f,  0.03f, 5.95f}, {42.0f, 0.14f, 0.32f}, curb_c);
    for (float lx = -36.0f; lx <= 36.0f; lx += 5.5f) {
        m.add_box({lx, 0.015f, 1.8f}, {1.6f, 0.01f, 0.09f}, gold_line);
    }

    m.add_box({0.0f, 0.98f, -2.35f}, {42.0f, 0.045f, 0.06f}, rail_c);
    m.add_box({0.0f, 0.56f, -2.35f}, {42.0f, 0.080f, 0.04f}, rail_c);
    for (float px = -38.0f; px <= 38.0f; px += 3.0f) {
        m.add_box({px, 0.50f, -2.35f}, {0.055f, 0.50f, 0.055f}, {0.72f, 0.68f, 0.66f, 1.0f});
    }
    for (float sx : {-14.0f, -4.5f, 6.5f, 16.0f}) {
        m.add_box({sx, 2.80f, 5.85f}, {0.09f, 2.80f, 0.09f}, rail_c);
        m.add_box({sx, 5.52f, 5.15f}, {0.10f, 0.08f, 0.72f}, rail_c);
        m.add_box({sx, 5.42f, 4.65f}, {0.24f, 0.06f, 0.16f}, sun_core);
    }

    m.add_box({0.0f, -8.8f, -72.0f}, {180.0f, 0.30f, 74.0f}, ocean_deep);
    for (int i = 0; i < 16; ++i) {
        const float t = static_cast<float>(i) / 15.0f;
        const float wz = -8.0f - t * 110.0f;
        const float hw = 2.6f + t * 18.0f;
        const Vec4 sh_c = lerp_col4(ocean_warm, sun_core, t * 0.7f);
        m.add_box({0.0f, -8.46f, wz}, {hw, 0.04f, 2.2f + t * 1.4f}, sh_c);
    }

    {
        const std::size_t sun_v0 = m.vertices.size();
        add_sphere(m, {0.0f, 6.5f, -124.0f}, 11.5f, 16, 12, sun_core);
        add_sphere(m, {0.0f, 6.5f, -136.0f}, 16.5f, 16, 12, sun_halo);
        for (std::size_t vi = sun_v0; vi < m.vertices.size(); ++vi) {
            m.vertices[vi].uv = {-2.0f, -2.0f};
        }
    }

    m.add_box({-44.0f, -7.8f, -54.0f}, {14.0f, 0.85f, 2.4f}, {0.36f, 0.34f, 0.38f, 1.0f});
    m.add_tapered_limb({-34.0f, -7.2f, -54.0f}, {-34.0f, 1.4f, -54.0f}, 1.35f, 0.82f, 10, {0.95f, 0.92f, 0.88f, 1.0f}, true);
    add_sphere(m, {-34.0f, 2.0f, -54.0f}, 0.72f, 8, 6, sun_core);

    const Vec4 cloud_c{1.00f, 0.84f, 0.68f, 1.0f};
    m.add_box({-36.0f, 19.0f, -112.0f}, {18.0f, 1.6f, 2.5f}, cloud_c);
    m.add_box({ 32.0f, 22.0f, -116.0f}, {22.0f, 1.8f, 2.5f}, cloud_c);
    m.add_box({  8.0f, 27.0f, -120.0f}, {14.0f, 1.3f, 2.0f}, {1.00f, 0.90f, 0.78f, 1.0f});

    return m;
}

} // namespace gp::app::urban_circuit
