// =============================================================================
// src/app/urban_circuit/urban_circuit_builder.cpp — 5th Venue "Urban Circuit"
//   Outdoor City, Sleek Anime Sports Coupe, 7 Seven Deadly Sins Clue Vignettes,
//   Neon Signage Atlas & Dawn Coastal Overpass Implementation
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
        case 'K': { static constexpr uint8_t g[7]{0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g[row]; }
        case 'L': { static constexpr uint8_t g[7]{0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g[row]; }
        case 'M': { static constexpr uint8_t g[7]{0x11,0x1B,0x15,0x11,0x11,0x11,0x11}; return g[row]; }
        case 'N': { static constexpr uint8_t g[7]{0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g[row]; }
        case 'O': { static constexpr uint8_t g[7]{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
        case 'P': { static constexpr uint8_t g[7]{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g[row]; }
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
        case '?': { static constexpr uint8_t g[7]{0x0E,0x11,0x01,0x06,0x04,0x00,0x04}; return g[row]; }
        case '!': { static constexpr uint8_t g[7]{0x04,0x04,0x04,0x04,0x04,0x00,0x04}; return g[row]; }
        case '\'': { static constexpr uint8_t g[7]{0x04,0x04,0x08,0x00,0x00,0x00,0x00}; return g[row]; }
        default: return 0u;
    }
}

inline void put_px(std::vector<uint8_t>& buf, int w, int h, int x, int y,
                   uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255u) noexcept {
    if (x < 0 || x >= w || y < 0 || y >= h) return;
    // OpenGL bottom-up row storage so y=0 is top of image matching add_sign_quad_xy!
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

inline void draw_sign_tile(std::vector<uint8_t>& buf, int atlas_dim,
                           int col, int row,
                           uint8_t bg_r, uint8_t bg_g, uint8_t bg_b,
                           uint8_t br_r, uint8_t br_g, uint8_t br_b,
                           uint8_t tx_r, uint8_t tx_g, uint8_t tx_b,
                           const char* line1, const char* line2 = nullptr) noexcept {
    const int tw = atlas_dim / 2;
    const int th = atlas_dim / 8; // 8 rows: 4 normal in top half [0..255], 4 uncanny in bottom half [256..511]
    const int x0 = col * tw;
    const int y0 = row * th;
    const int x1 = x0 + tw;
    const int y1 = y0 + th;
    fill_rect(buf, atlas_dim, atlas_dim, x0, y0, x1, y1, bg_r, bg_g, bg_b);
    // Crisp glowing neon border
    fill_rect(buf, atlas_dim, atlas_dim, x0 + 3, y0 + 3, x1 - 3, y0 + 7, br_r, br_g, br_b);
    fill_rect(buf, atlas_dim, atlas_dim, x0 + 3, y1 - 7, x1 - 3, y1 - 3, br_r, br_g, br_b);
    fill_rect(buf, atlas_dim, atlas_dim, x0 + 3, y0 + 3, x0 + 7, y1 - 3, br_r, br_g, br_b);
    fill_rect(buf, atlas_dim, atlas_dim, x1 - 7, y0 + 3, x1 - 3, y1 - 3, br_r, br_g, br_b);
    if (line2 && line2[0] != '\0') {
        draw_text_centered(buf, atlas_dim, atlas_dim, x0 + 8, y0 + 8, x1 - 8, y0 + th / 2 + 2, line1, 3, tx_r, tx_g, tx_b);
        draw_text_centered(buf, atlas_dim, atlas_dim, x0 + 8, y0 + th / 2, x1 - 8, y1 - 8, line2, 2, br_r, br_g, br_b);
    } else {
        draw_text_centered(buf, atlas_dim, atlas_dim, x0 + 8, y0 + 8, x1 - 8, y1 - 8, line1, 4, tx_r, tx_g, tx_b);
    }
}

// Helper: Parked static curbside car (proper sculpted coupe/sedan silhouette, never a bare box!)
inline void add_parked_street_car(MeshData& op, MeshData& tr, float cx, float cz, float yaw, Vec4 body_col) {
    const float sy = std::sin(yaw);
    const float cy = std::cos(yaw);
    auto xf = [&](Vec3 p) noexcept -> Vec3 {
        return {cx + p.x * cy + p.z * sy, p.y, cz - p.x * sy + p.z * cy};
    };
    auto add_part = [&](MeshData& m, Vec3 c, Vec3 h, Vec4 col) {
        // Transform local box corners via yaw so parked cars align neatly with any curb!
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
        quad(p4, p7, p6, p5); // +Y
        quad(p0, p1, p2, p3); // -Y
        quad(p3, p2, p6, p7); // +Z
        quad(p1, p0, p4, p5); // -Z
        quad(p2, p1, p5, p6); // +X
        quad(p0, p3, p7, p4); // -X
    };
    const Vec4 trim_c{0.14f, 0.15f, 0.19f, 1.0f};
    const Vec4 glass_c{0.16f, 0.24f, 0.34f, 0.78f};
    const Vec4 head_c{1.00f, 0.96f, 0.80f, 1.0f};
    const Vec4 tail_c{0.96f, 0.16f, 0.18f, 1.0f};
    // Lower skirt + main chassis + hood + trunk + cabin roof
    add_part(op, {0.0f, 0.24f, 0.0f},  {0.84f, 0.08f, 1.98f}, trim_c);
    add_part(op, {0.0f, 0.56f, 0.0f},  {0.86f, 0.25f, 1.96f}, body_col);
    add_part(op, {0.0f, 0.98f, -0.14f},{0.72f, 0.21f, 0.92f}, body_col);
    add_part(tr, {0.0f, 0.96f, -0.12f},{0.73f, 0.16f, 0.95f}, glass_c);
    // Headlights & taillights
    add_part(op, {-0.58f, 0.60f, 1.97f}, {0.20f, 0.08f, 0.03f}, head_c);
    add_part(op, { 0.58f, 0.60f, 1.97f}, {0.20f, 0.08f, 0.03f}, head_c);
    add_part(op, { 0.00f, 0.64f,-1.97f}, {0.72f, 0.07f, 0.03f}, tail_c);
    // 4 dark wheels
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
    op.add_box({x, 3.10f, z}, {0.08f, 2.95f, 0.08f}, pole_c);
    const float ax = x + arm_dir_x * 0.78f;
    const float az = z + arm_dir_z * 0.78f;
    op.add_box({x + arm_dir_x * 0.42f, 5.95f, z + arm_dir_z * 0.42f},
               {std::fabs(arm_dir_x) * 0.48f + 0.06f, 0.06f, std::fabs(arm_dir_z) * 0.48f + 0.06f}, pole_c);
    op.add_box({ax, 5.84f, az}, {0.26f, 0.07f, 0.16f}, pole_c);
    op.add_box({ax, 5.76f, az}, {0.22f, 0.04f, 0.13f}, glow_c);
}

inline void add_sidewalk_tree(MeshData& op, float x, float z, float scale, Pcg32& rng) {
    const Vec4 curb_c{0.62f, 0.64f, 0.66f, 1.0f};
    const Vec4 soil_c{0.28f, 0.22f, 0.17f, 1.0f};
    const Vec4 trunk_c{0.34f, 0.24f, 0.18f, 1.0f};
    const float tint = rng.next_range_f(-0.04f, 0.05f);
    const Vec4 leaf_a{clamp_val(0.22f + tint, 0.14f, 0.34f), clamp_val(0.56f + tint, 0.42f, 0.68f), 0.28f, 1.0f};
    const Vec4 leaf_b{clamp_val(0.30f + tint, 0.18f, 0.42f), clamp_val(0.64f + tint, 0.48f, 0.76f), 0.32f, 1.0f};
    op.add_box({x, 0.20f, z}, {0.72f, 0.20f, 0.72f}, curb_c);
    op.add_box({x, 0.41f, z}, {0.58f, 0.03f, 0.58f}, soil_c);
    op.add_tapered_limb({x, 0.38f, z}, {x, 2.35f * scale, z}, 0.16f * scale, 0.10f * scale, 6, trunk_c, true);
    add_sphere(op, {x, 3.05f * scale, z}, 1.05f * scale, 8, 6, leaf_a);
    add_sphere(op, {x + 0.55f * scale, 2.75f * scale, z + 0.35f * scale}, 0.72f * scale, 7, 5, leaf_b);
    add_sphere(op, {x - 0.50f * scale, 2.85f * scale, z - 0.30f * scale}, 0.68f * scale, 7, 5, leaf_b);
}

inline void add_utility_pole(MeshData& op, float x, float z) {
    const Vec4 pole_c{0.34f, 0.36f, 0.40f, 1.0f};
    const Vec4 dark_c{0.18f, 0.20f, 0.24f, 1.0f};
    op.add_box({x, 4.10f, z}, {0.11f, 4.10f, 0.11f}, pole_c);
    op.add_box({x, 7.65f, z}, {0.95f, 0.06f, 0.08f}, dark_c);
    op.add_box({x, 6.95f, z}, {0.72f, 0.06f, 0.08f}, dark_c);
    op.add_box({x + 0.24f, 5.45f, z}, {0.22f, 0.36f, 0.22f}, dark_c); // Transformer drum
}

inline void add_street_vending(MeshData& op, float x, float z, bool face_pos_x, Vec4 body_col) {
    const float s = face_pos_x ? 1.0f : -1.0f;
    op.add_box({x, 1.02f, z}, {0.42f, 1.02f, 0.60f}, body_col);
    op.add_box({x + s * 0.41f, 1.28f, z}, {0.03f, 0.52f, 0.48f}, {0.92f, 0.96f, 1.00f, 1.0f});
    op.add_box({x + s * 0.43f, 1.48f, z}, {0.02f, 0.08f, 0.42f}, {0.98f, 0.36f, 0.28f, 1.0f});
    op.add_box({x + s * 0.43f, 1.26f, z}, {0.02f, 0.08f, 0.42f}, {0.22f, 0.86f, 0.98f, 1.0f});
    op.add_box({x + s * 0.43f, 1.04f, z}, {0.02f, 0.08f, 0.42f}, {0.98f, 0.80f, 0.20f, 1.0f});
    op.add_box({x + s * 0.42f, 0.44f, z}, {0.03f, 0.16f, 0.40f}, {0.12f, 0.14f, 0.18f, 1.0f});
}

inline void add_trash_bin_and_bollard(MeshData& op, float x, float z, bool with_bin) {
    op.add_box({x, 0.42f, z}, {0.07f, 0.42f, 0.07f}, {0.26f, 0.29f, 0.35f, 1.0f});
    op.add_box({x, 0.68f, z}, {0.075f, 0.06f, 0.075f}, {0.98f, 0.78f, 0.16f, 1.0f});
    if (with_bin) {
        op.add_box({x + 0.55f, 0.48f, z}, {0.24f, 0.48f, 0.24f}, {0.28f, 0.44f, 0.56f, 1.0f});
        op.add_box({x + 0.55f, 0.98f, z}, {0.26f, 0.05f, 0.26f}, {0.18f, 0.22f, 0.28f, 1.0f});
    }
}

// Helper for textured sign quad using 512x512 urban neon atlas (rows 0..3 are normal; Shader swaps -0.5 for uncanny!)
inline void add_urban_sign_xy(MeshData& sg, float x0, float x1, float y0, float y1, float z,
                              bool face_neg_z, int tile_col, int tile_row,
                              bool allow_uncanny_flicker = true) {
    const float px0 = static_cast<float>(tile_col * 256);
    const float py0 = static_cast<float>(tile_row * 64);
    const float px1 = px0 + 256.0f;
    const float py1 = py0 + 64.0f;
    // Alpha = 0.96 signals Phase 4 kTex3DFragBody that this quad is flicker-eligible (bottom half alternate!)
    const Vec4 tint{1.0f, 1.0f, 1.0f, allow_uncanny_flicker ? 0.96f : 1.0f};
    add_sign_quad_xy(sg, x0, x1, y0, y1, z, face_neg_z, px0, py0, px1, py1, tint, 512.0f);
}

inline void add_urban_sign_zy(MeshData& sg, float x, float z0, float z1, float y0, float y1,
                              bool face_pos_x, int tile_col, int tile_row,
                              bool allow_uncanny_flicker = true) {
    const float px0 = static_cast<float>(tile_col * 256);
    const float py0 = static_cast<float>(tile_row * 64);
    const float px1 = px0 + 256.0f;
    const float py1 = py0 + 64.0f;
    const Vec4 tint{1.0f, 1.0f, 1.0f, allow_uncanny_flicker ? 0.96f : 1.0f};
    add_sign_quad_zy(sg, x, z0, z1, y0, y1, face_pos_x, px0, py0, px1, py1, tint, 512.0f);
}

} // namespace

// =============================================================================
// 1. Procedural 512x512 Urban Neon Signage Atlas (Top = Normal, Bottom = Uncanny)
// =============================================================================
ProceduralRgbaTexture generate_urban_signage_atlas() {
    constexpr int kDim = 512;
    ProceduralRgbaTexture tex{};
    tex.width = kDim;
    tex.height = kDim;
    tex.pixels.assign(static_cast<std::size_t>(kDim * kDim * 4), 255u);

    // Top half (rows 0..3): Normal vibrant Tokyo/NTE urban storefront & traffic signage
    draw_sign_tile(tex.pixels, kDim, 0, 0,  18, 42, 48,  34,230,180, 245,255,250, "24H MART",   "OPEN ALL NIGHT");
    draw_sign_tile(tex.pixels, kDim, 1, 0,  58, 16, 18, 255,154, 46, 255,244,210, "NEON RAMEN", "HOT BROTH");
    draw_sign_tile(tex.pixels, kDim, 0, 1,  26, 16, 56, 255, 58,188,  64,244,255, "ARCADE 88",  "HIGH SCORE");
    draw_sign_tile(tex.pixels, kDim, 1, 1,  14, 72, 48, 248,255,246, 255,255,255, "EXIT 8",     "COASTAL OVERPASS");
    draw_sign_tile(tex.pixels, kDim, 0, 2,  24, 34, 62, 255,204, 42, 255,250,235, "BUS STOP",   "LINE 08 LOOP");
    draw_sign_tile(tex.pixels, kDim, 1, 2,  16, 62, 92,  76,220,255, 248,255,255, "WC RESTROOM","PIT STOP");
    draw_sign_tile(tex.pixels, kDim, 0, 3,  24, 26, 38,  88,214,255, 248,250,255, "URBAN LOOP", "DRIFT ZONE");
    draw_sign_tile(tex.pixels, kDim, 1, 3,  68, 22, 26, 255, 76, 86, 255,235,215, "CAUTION",    "SPEED BUMP");

    // Bottom half (rows 4..7): Stage 1+ brief (~0.10s) uncanny alternate text!
    draw_sign_tile(tex.pixels, kDim, 0, 4,  28, 10, 18, 255, 48, 72, 255,210,220, "04:44 OPEN", "NEVER CLOSED");
    draw_sign_tile(tex.pixels, kDim, 1, 4,  38, 10, 22, 255, 62, 96, 255,220,235, "EAT MORE",   "STILL HUNGRY?");
    draw_sign_tile(tex.pixels, kDim, 0, 5,  14, 10, 36,  90,248,255, 255, 76,120, "YOUR SCORE+1","TRY AGAIN");
    draw_sign_tile(tex.pixels, kDim, 1, 5,  48, 10, 18, 255, 58, 78, 255,230,230, "NO EXIT",    "TURN BACK");
    draw_sign_tile(tex.pixels, kDim, 0, 6,  24, 12, 34, 255, 76,110, 230,210,255, "LAST BUS",   "04:44 AM");
    draw_sign_tile(tex.pixels, kDim, 1, 6,  32, 12, 26, 255, 66, 98, 255,230,238, "DONT LOOK",  "BEHIND YOU");
    draw_sign_tile(tex.pixels, kDim, 0, 7,  22, 10, 32, 210, 82,255, 255,220,245, "SEVEN SINS", "FIND ALL 7");
    draw_sign_tile(tex.pixels, kDim, 1, 7,  46,  8, 14, 255, 40, 60, 255,210,210, "LOOP AGAIN", "EXIT 8");

    return tex;
}

// =============================================================================
// 2. Full 120m x 116m Urban Circuit Outdoor City Builder
// =============================================================================
MegaVenueBundle build_urban_circuit_bundle(const ExteriorVenueSpec& /*ev*/, uint64_t seed) {
    MegaVenueBundle bundle{};
    bundle.sky_color = {0.52f, 0.72f, 0.92f}; // Crisp sunny/late-afternoon modern city sky at anomaly=0!
    bundle.skyline_night_mix = 0.28f;

    MegaChunkData ch_roads{};    ch_roads.pass = MegaChunkPass::OpaqueScene;      ch_roads.glossiness = 0.22f;
    MegaChunkData ch_props{};    ch_props.pass = MegaChunkPass::OpaqueScene;      ch_props.glossiness = 0.34f;
    MegaChunkData ch_clues{};    ch_clues.pass = MegaChunkPass::OpaqueScene;      ch_clues.glossiness = 0.42f;
    MegaChunkData ch_glass{};    ch_glass.pass = MegaChunkPass::TranslucentScene; ch_glass.glossiness = 0.55f;
    MegaChunkData ch_signs{};    ch_signs.pass = MegaChunkPass::TexturedSignage;  ch_signs.glossiness = 0.10f;
    MegaChunkData ch_skyline{};  ch_skyline.pass = MegaChunkPass::InteriorMappingSkyline; ch_skyline.glossiness = 0.35f;

    MeshData& rd = ch_roads.mesh;
    MeshData& pr = ch_props.mesh;
    MeshData& cl = ch_clues.mesh;
    MeshData& gl = ch_glass.mesh;
    MeshData& sg = ch_signs.mesh;
    MeshData& sk = ch_skyline.mesh;

    Pcg32 rng(seed ^ 0x555242414E434952ULL);

    // Palette
    const Vec4 asphalt_c{0.21f, 0.23f, 0.27f, 1.0f};
    const Vec4 sidewalk_c{0.66f, 0.68f, 0.71f, 1.0f};
    const Vec4 alley_tile_c{0.58f, 0.60f, 0.64f, 1.0f};
    const Vec4 curb_c{0.76f, 0.78f, 0.80f, 1.0f};
    const Vec4 line_white{0.94f, 0.95f, 0.96f, 1.0f};
    const Vec4 line_yellow{0.98f, 0.80f, 0.18f, 1.0f};
    const Vec4 steel_c{0.34f, 0.38f, 0.45f, 1.0f};
    const Vec4 facade_base{0.78f, 0.80f, 0.84f, 1.0f};
    const Vec4 glass_rail_c{0.56f, 0.82f, 0.96f, 0.38f};

    // -------------------------------------------------------------------------
    // A. Base Ground, 4-Avenue Asphalt Circuit, Sidewalks & Pedestrian Alleys
    //    (Zero coplanar overlap: asphalt top at y=0.00, sidewalks at y=0.025!)
    // -------------------------------------------------------------------------
    rd.add_box({0.0f, -0.14f, 52.0f}, {64.0f, 0.14f, 66.0f}, asphalt_c); // Continuous asphalt roadbed
    // Raised entry plaza & sidewalk strips (y_top = 0.025m cleanly proud of asphalt!)
    rd.add_box({  0.0f, -0.04f,  4.8f}, {14.2f, 0.065f,  4.8f}, sidewalk_c); // Restroom Entry Plaza
    rd.add_box({  0.0f, -0.04f,  8.4f}, {51.5f, 0.065f,  1.2f}, sidewalk_c); // South Outer Sidewalk
    rd.add_box({  0.0f, -0.04f, 92.6f}, {51.5f, 0.065f,  1.6f}, sidewalk_c); // North Outer Sidewalk
    rd.add_box({-48.5f, -0.04f, 50.5f}, { 3.0f, 0.065f, 43.5f}, sidewalk_c); // West Outer Sidewalk
    rd.add_box({ 48.5f, -0.04f, 50.5f}, { 3.0f, 0.065f, 43.5f}, sidewalk_c); // East Outer Sidewalk
    // Inner city block perimeter sidewalks + cross pedestrian alleys
    rd.add_box({  0.0f, -0.04f, 50.5f}, { 5.8f, 0.065f, 27.6f}, alley_tile_c); // Central N-S Alley
    rd.add_box({  0.0f, -0.04f, 50.5f}, {31.0f, 0.065f,  5.4f}, alley_tile_c); // Central E-W Alley
    rd.add_box({-18.0f, -0.04f, 23.6f}, {12.4f, 0.065f,  1.1f}, curb_c);
    rd.add_box({ 18.0f, -0.04f, 23.6f}, {12.4f, 0.065f,  1.1f}, curb_c);
    rd.add_box({-18.0f, -0.04f, 77.4f}, {12.4f, 0.065f,  1.1f}, curb_c);
    rd.add_box({ 18.0f, -0.04f, 77.4f}, {12.4f, 0.065f,  1.1f}, curb_c);

    // Restroom exterior facade wall around the player's starting restroom doorway (z = 0)
    rd.add_box({-7.4f, 2.2f, -0.10f}, {6.8f, 2.2f, 0.16f}, facade_base);
    rd.add_box({ 7.4f, 2.2f, -0.10f}, {6.8f, 2.2f, 0.16f}, facade_base);
    rd.add_box({ 0.0f, 3.4f, -0.10f}, {1.0f, 1.0f, 0.16f}, facade_base);
    rd.add_box({ 0.0f, 4.45f, 0.65f}, {14.2f, 0.14f, 0.90f}, steel_c); // Entry canopy overhang
    add_urban_sign_xy(sg, -2.6f, 2.6f, 3.65f, 4.35f, 1.58f, false, 1, 2, true); // "WC RESTROOM"
    add_urban_sign_xy(sg,  5.0f, 10.6f, 3.20f, 4.10f, 0.12f, false, 0, 3, true); // "URBAN LOOP"

    // Double yellow road centerlines & dashed lane lines (y = 0.012m proud of asphalt)
    for (float rz : {15.5f, 85.5f}) {
        rd.add_box({0.0f, 0.012f, rz - 0.16f}, {34.5f, 0.008f, 0.07f}, line_yellow);
        rd.add_box({0.0f, 0.012f, rz + 0.16f}, {34.5f, 0.008f, 0.07f}, line_yellow);
        for (float lx = -32.0f; lx <= 32.0f; lx += 5.0f) {
            rd.add_box({lx, 0.012f, rz - 3.2f}, {1.3f, 0.008f, 0.07f}, line_white);
            rd.add_box({lx, 0.012f, rz + 3.2f}, {1.3f, 0.008f, 0.07f}, line_white);
        }
    }
    for (float rx : {-39.0f, 39.0f}) {
        rd.add_box({rx - 0.16f, 0.012f, 50.5f}, {0.07f, 0.008f, 28.5f}, line_yellow);
        rd.add_box({rx + 0.16f, 0.012f, 50.5f}, {0.07f, 0.008f, 28.5f}, line_yellow);
        for (float lz = 24.0f; lz <= 77.0f; lz += 5.0f) {
            rd.add_box({rx - 3.2f, 0.012f, lz}, {0.07f, 0.008f, 1.3f}, line_white);
            rd.add_box({rx + 3.2f, 0.012f, lz}, {0.07f, 0.008f, 1.3f}, line_white);
        }
    }

    // Zebra Crosswalks at all 4 corner intersections + central alley mouths!
    auto add_crosswalk_x = [&](float cx, float cz) {
        for (int i = -4; i <= 4; ++i) {
            rd.add_box({cx, 0.014f, cz + static_cast<float>(i) * 1.15f}, {1.65f, 0.009f, 0.34f}, line_white);
        }
    };
    auto add_crosswalk_z = [&](float cx, float cz) {
        for (int i = -4; i <= 4; ++i) {
            rd.add_box({cx + static_cast<float>(i) * 1.15f, 0.014f, cz}, {0.34f, 0.009f, 1.65f}, line_white);
        }
    };
    add_crosswalk_x(-31.5f, 15.5f); add_crosswalk_x( 31.5f, 15.5f);
    add_crosswalk_x(-31.5f, 85.5f); add_crosswalk_x( 31.5f, 85.5f);
    add_crosswalk_z(-39.0f, 23.0f); add_crosswalk_z( 39.0f, 23.0f);
    add_crosswalk_z(-39.0f, 78.0f); add_crosswalk_z( 39.0f, 78.0f);
    add_crosswalk_x(  0.0f, 15.5f); add_crosswalk_x(  0.0f, 85.5f);

    // 4 Yellow/Black Speed Bumps matching urban_layout::kSpeedBumps 1:1!
    for (const auto& sb : urban_layout::kSpeedBumps) {
        const bool along_z = sb.half_z > sb.half_x;
        const int segs = 10;
        for (int i = 0; i < segs; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(segs);
            const Vec4 col = (i % 2 == 0) ? line_yellow : Vec4{0.14f, 0.15f, 0.18f, 1.0f};
            if (along_z) {
                const float z0 = sb.cz - sb.half_z + 2.0f * sb.half_z * t;
                rd.add_box({sb.cx, 0.055f, z0}, {0.42f, 0.055f, sb.half_z / static_cast<float>(segs)}, col);
            } else {
                const float x0 = sb.cx - sb.half_x + 2.0f * sb.half_x * t;
                rd.add_box({x0, 0.055f, sb.cz}, {sb.half_x / static_cast<float>(segs), 0.055f, 0.42f}, col);
            }
        }
    }

    // -------------------------------------------------------------------------
    // B. South Avenue Pedestrian Overpass (y = 4.40m) + Twin Stairs + Exit 8 Ramp
    // -------------------------------------------------------------------------
    rd.add_box({0.0f, 4.26f, 15.50f}, {15.6f, 0.14f, 1.85f}, {0.68f, 0.72f, 0.76f, 1.0f});
    // Support steel piers outside traffic lanes
    for (float px : {-15.2f, 15.2f}) {
        rd.add_box({px, 2.15f, 14.0f}, {0.36f, 2.15f, 0.36f}, steel_c);
        rd.add_box({px, 2.15f, 17.0f}, {0.36f, 2.15f, 0.36f}, steel_c);
    }
    add_glass_railing_x(rd, gl, -15.4f, 15.4f, 4.40f, 13.75f, 1.10f, steel_c, glass_rail_c);
    add_glass_railing_x(rd, gl, -15.4f, 15.4f, 4.40f, 17.25f, 1.10f, steel_c, glass_rail_c);
    // West & East walkable overpass stairs synced 1:1 with ExteriorVenueSpec StairRamps
    add_staircase_mesh(rd, StairRamp{-22.2f, -15.2f, 14.1f, 16.9f, 0.0f, 4.40f, false}, 18,
                       {0.64f, 0.67f, 0.72f, 1.0f}, {0.38f, 0.41f, 0.46f, 1.0f}, steel_c, steel_c);
    add_staircase_mesh(rd, StairRamp{ 15.2f,  22.2f, 14.1f, 16.9f, 4.40f, 0.0f, false}, 18,
                       {0.64f, 0.67f, 0.72f, 1.0f}, {0.38f, 0.41f, 0.46f, 1.0f}, steel_c, steel_c);
    add_urban_sign_xy(sg, -4.4f, 4.4f, 4.45f, 5.45f, 13.62f, true, 0, 3, true); // Overpass facing plaza

    // Exit 8 Elevated Overpass Ramp (z in [92.5, 114.0], rising y 0.0 -> 4.20m!)
    const int ramp_segs = 14;
    for (int i = 0; i < ramp_segs; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(ramp_segs);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(ramp_segs);
        const float z0 = 92.5f + 21.5f * t0;
        const float z1 = 92.5f + 21.5f * t1;
        const float zm = 0.5f * (z0 + z1);
        const float ym = 0.5f * (t0 + t1) * 4.20f;
        rd.add_box({0.0f, ym - 0.16f, zm}, {7.6f, 0.16f, 0.5f * (z1 - z0) + 0.06f}, asphalt_c);
        // Side concrete jersey barriers + yellow stripes
        rd.add_box({-7.45f, ym + 0.42f, zm}, {0.22f, 0.45f, 0.5f * (z1 - z0) + 0.04f}, curb_c);
        rd.add_box({ 7.45f, ym + 0.42f, zm}, {0.22f, 0.45f, 0.5f * (z1 - z0) + 0.04f}, curb_c);
        if (i % 2 == 0) {
            rd.add_box({0.0f, ym + 0.02f, zm}, {0.10f, 0.01f, 0.55f}, line_yellow);
        }
    }
    // Monumental Overhead Highway Gantry ("EXIT 8") + Translucent Mist Curtain
    rd.add_box({-7.7f, 4.6f, 100.5f}, {0.35f, 4.6f, 0.35f}, steel_c);
    rd.add_box({ 7.7f, 4.6f, 100.5f}, {0.35f, 4.6f, 0.35f}, steel_c);
    rd.add_box({ 0.0f, 8.8f, 100.5f}, {8.2f, 0.38f, 0.38f}, steel_c);
    add_urban_sign_xy(sg, -4.8f, 4.8f, 7.6f, 9.6f, 100.05f, true, 1, 1, true); // "EXIT 8"
    // Shimmering mist veil across the top of Exit 8 ramp
    gl.add_box({0.0f, 4.8f, 104.2f}, {7.3f, 2.8f, 0.45f}, {0.74f, 0.84f, 0.96f, 0.34f});

    // -------------------------------------------------------------------------
    // C. Interior Mapping Skyscrapers (4 Inner City Blocks + 16 Outer Skyline Towers!)
    // -------------------------------------------------------------------------
    // 4 Iconic Inner Blocks framed by the 4-avenue loop & cross alleys (unique normalized seeds in [0.06..0.94]!)
    add_interior_mapped_tower(sk, -17.8f, 34.8f, 0.0f, 23.2f, 20.0f, 28.0f, 2.6f, 3.4f, {0.66f, 0.72f, 0.80f}, 0.08f, true);
    add_interior_mapped_tower(sk,  17.8f, 34.8f, 0.0f, 23.2f, 20.0f, 34.0f, 2.6f, 3.5f, {0.74f, 0.76f, 0.82f}, 0.14f, true);
    add_interior_mapped_tower(sk, -17.8f, 66.2f, 0.0f, 23.2f, 20.0f, 38.0f, 2.5f, 3.5f, {0.62f, 0.70f, 0.78f}, 0.20f, true);
    add_interior_mapped_tower(sk,  15.2f, 66.2f, 0.0f, 18.0f, 20.0f, 31.0f, 2.6f, 3.4f, {0.78f, 0.74f, 0.72f}, 0.26f, true);

    // 16 Surrounding Outer-Perimeter Skyline Towers (creates a genuine NTE mega-metropolis horizon!)
    struct OuterTower { float cx, cz, wx, dz, h; Vec3 rgb; float s; };
    const OuterTower outer_towers[] = {
        {-65.0f,  16.0f, 20.0f, 22.0f, 44.0f, {0.60f,0.68f,0.78f}, 0.31f},
        {-65.0f,  46.0f, 22.0f, 24.0f, 52.0f, {0.68f,0.72f,0.80f}, 0.35f},
        {-65.0f,  78.0f, 20.0f, 26.0f, 40.0f, {0.64f,0.66f,0.76f}, 0.39f},
        { 65.0f,  16.0f, 20.0f, 22.0f, 48.0f, {0.72f,0.74f,0.80f}, 0.43f},
        { 65.0f,  46.0f, 22.0f, 24.0f, 58.0f, {0.58f,0.66f,0.78f}, 0.47f},
        { 65.0f,  78.0f, 20.0f, 26.0f, 45.0f, {0.74f,0.72f,0.76f}, 0.51f},
        {-38.0f, 108.0f, 24.0f, 20.0f, 54.0f, {0.62f,0.70f,0.82f}, 0.55f},
        {-18.0f, 114.0f, 16.0f, 18.0f, 46.0f, {0.70f,0.74f,0.82f}, 0.59f},
        { 18.0f, 114.0f, 16.0f, 18.0f, 50.0f, {0.66f,0.70f,0.78f}, 0.63f},
        { 38.0f, 108.0f, 24.0f, 20.0f, 62.0f, {0.60f,0.68f,0.80f}, 0.67f},
        {-36.0f, -14.0f, 24.0f, 18.0f, 36.0f, {0.68f,0.72f,0.78f}, 0.71f},
        { 36.0f, -14.0f, 24.0f, 18.0f, 42.0f, {0.64f,0.70f,0.78f}, 0.75f},
        {-78.0f, 104.0f, 24.0f, 24.0f, 68.0f, {0.56f,0.64f,0.76f}, 0.79f},
        { 78.0f, 104.0f, 24.0f, 24.0f, 64.0f, {0.58f,0.66f,0.78f}, 0.83f},
        {-76.0f, -12.0f, 22.0f, 20.0f, 46.0f, {0.62f,0.68f,0.76f}, 0.87f},
        { 76.0f, -12.0f, 22.0f, 20.0f, 48.0f, {0.66f,0.70f,0.78f}, 0.91f}
    };
    for (const auto& t : outer_towers) {
        add_interior_mapped_tower(sk, t.cx, t.cz, 0.0f, t.wx, t.dz, t.h, 2.8f, 3.6f, t.rgb, t.s, true);
    }

    // -------------------------------------------------------------------------
    // D. Street-Level Venues (24H Convenience Store, Ramen Shop, Arcade, Bus Stop, Corner WC!)
    // -------------------------------------------------------------------------
    // 1) 24H Convenience Store (West Promenade, x = -49.1, z in [31.5, 42.5])
    pr.add_box({-49.2f, 2.10f, 37.0f}, {1.6f, 2.10f, 5.4f}, {0.90f, 0.92f, 0.94f, 1.0f});
    pr.add_box({-47.5f, 3.42f, 37.0f}, {0.20f, 0.22f, 5.4f}, {0.14f, 0.76f, 0.56f, 1.0f}); // Iconic stripe 1
    pr.add_box({-47.5f, 3.16f, 37.0f}, {0.20f, 0.14f, 5.4f}, {0.98f, 0.54f, 0.14f, 1.0f}); // Iconic stripe 2
    pr.add_box({-47.5f, 1.45f, 37.0f}, {0.06f, 1.15f, 4.4f}, {0.96f, 0.98f, 1.00f, 1.0f}); // Bright lit interior window
    pr.add_box({-46.8f, 0.48f, 35.6f}, {0.42f, 0.48f, 2.4f}, {0.82f, 0.86f, 0.90f, 1.0f}); // Outdoor pickup counter
    add_urban_sign_zy(sg, -47.24f, 33.4f, 40.6f, 3.65f, 4.45f, true, 0, 0, true); // "24H MART"

    // 2) Late-Night Neon Ramen Shop (West Promenade, x = -49.1, z in [55.0, 65.5])
    pr.add_box({-49.2f, 2.00f, 60.2f}, {1.6f, 2.00f, 5.1f}, {0.28f, 0.19f, 0.14f, 1.0f});
    pr.add_box({-47.3f, 2.85f, 60.2f}, {0.55f, 0.14f, 5.2f}, {0.72f, 0.16f, 0.14f, 1.0f}); // Red awning
    for (int i = 0; i < 4; ++i) {
        const float lz = 56.8f + static_cast<float>(i) * 2.2f;
        add_sphere(pr, {-47.0f, 2.42f, lz}, 0.24f, 8, 6, {0.98f, 0.26f, 0.18f, 1.0f}); // Glowing paper lanterns!
        pr.add_box({-47.4f, 2.10f, lz}, {0.06f, 0.36f, 0.80f}, {0.16f, 0.22f, 0.42f, 1.0f}); // Noren curtain
    }
    pr.add_box({-46.8f, 0.48f, 60.2f}, {0.42f, 0.48f, 2.4f}, {0.56f, 0.38f, 0.22f, 1.0f});
    add_urban_sign_zy(sg, -47.24f, 56.8f, 63.6f, 3.15f, 4.00f, true, 1, 0, true); // "NEON RAMEN"

    // 3) Retro Arcade Storefront (East Blvd, x = 49.1, z in [59.0, 71.5])
    pr.add_box({49.2f, 2.15f, 65.2f}, {1.6f, 2.15f, 6.2f}, {0.18f, 0.16f, 0.28f, 1.0f});
    pr.add_box({47.5f, 3.45f, 65.2f}, {0.22f, 0.22f, 6.2f}, {0.98f, 0.22f, 0.72f, 1.0f});
    for (int i = 0; i < 4; ++i) {
        const float az = 60.5f + static_cast<float>(i) * 1.9f;
        pr.add_box({47.2f, 0.95f, az}, {0.42f, 0.95f, 0.56f}, {0.22f, 0.24f, 0.36f, 1.0f});
        pr.add_box({46.76f, 1.24f, az}, {0.04f, 0.34f, 0.44f},
                   (i % 2 == 0) ? Vec4{0.20f, 0.92f, 0.98f, 1.0f} : Vec4{0.98f, 0.42f, 0.82f, 1.0f});
    }
    add_urban_sign_zy(sg, 47.22f, 61.4f, 69.0f, 3.70f, 4.55f, false, 0, 1, true); // "ARCADE 88"

    // 4) Bus Stop Shelter (East Blvd, x = 49.0, z in [21.0, 27.0])
    pr.add_box({48.4f, 2.85f, 24.0f}, {1.25f, 0.10f, 3.10f}, steel_c);
    pr.add_box({49.4f, 1.45f, 21.2f}, {0.10f, 1.45f, 0.10f}, steel_c);
    pr.add_box({49.4f, 1.45f, 26.8f}, {0.10f, 1.45f, 0.10f}, steel_c);
    gl.add_box({49.35f, 1.45f, 24.0f}, {0.04f, 1.32f, 2.72f}, glass_rail_c);
    pr.add_box({48.4f, 0.48f, 24.0f}, {0.36f, 0.08f, 2.20f}, {0.66f, 0.46f, 0.26f, 1.0f}); // Bench
    pr.add_box({46.6f, 0.48f, 24.0f}, {0.32f, 0.48f, 0.60f}, {0.32f, 0.36f, 0.44f, 1.0f});
    add_urban_sign_zy(sg, 47.10f, 22.0f, 26.0f, 2.98f, 3.62f, false, 0, 2, true); // "BUS STOP"

    // 5) Corner Pit-Stop Restroom Kiosk (at urban_layout::kCornerRestroomPos = {27.6, 0, 73.8})
    {
        const Vec3 rp = urban_layout::kCornerRestroomPos;
        pr.add_box({rp.x, 1.60f, rp.z}, {2.05f, 1.60f, 1.90f}, {0.88f, 0.91f, 0.94f, 1.0f});
        pr.add_box({rp.x, 3.25f, rp.z}, {2.25f, 0.16f, 2.10f}, {0.18f, 0.54f, 0.78f, 1.0f});
        pr.add_box({rp.x + 2.06f, 1.15f, rp.z}, {0.06f, 1.15f, 0.62f}, {0.20f, 0.24f, 0.30f, 1.0f}); // Door
        pr.add_box({rp.x + 2.10f, 1.15f, rp.z + 0.38f}, {0.06f, 0.06f, 0.16f}, {0.96f, 0.84f, 0.28f, 1.0f}); // Handle
        add_urban_sign_zy(sg, rp.x + 2.28f, rp.z - 1.65f, rp.z + 1.65f, 3.32f, 4.05f, true, 1, 2, true); // "WC RESTROOM"
        add_urban_sign_xy(sg, rp.x - 1.75f, rp.x + 1.75f, 3.32f, 4.05f, rp.z + 2.12f, false, 1, 2, true);
    }

    // -------------------------------------------------------------------------
    // E. Continuous Street Density (28 Streetlamps, 16 Utility Poles, 24 Trees,
    //    36 Bollards, 14 Trash Bins, 6 Vending Machines, 14 Parked Static Cars!)
    // -------------------------------------------------------------------------
    // Streetlamps & Sidewalk Trees lining all 4 avenues continuously
    for (float x = -42.0f; x <= 42.0f; x += 12.0f) {
        if (std::fabs(x) > 5.0f) {
            add_streetlamp(pr, x,  8.6f, 0.0f,  1.0f);
            add_streetlamp(pr, x, 92.2f, 0.0f, -1.0f);
        }
        if (std::fabs(x) > 13.0f) {
            add_sidewalk_tree(pr, x + 4.5f, 8.2f, 0.95f + rng.next_range_f(0.0f, 0.18f), rng);
            add_sidewalk_tree(pr, x - 4.5f, 92.8f, 0.95f + rng.next_range_f(0.0f, 0.18f), rng);
        }
    }
    for (float z = 22.0f; z <= 80.0f; z += 14.0f) {
        add_streetlamp(pr, -46.8f, z,  1.0f, 0.0f);
        add_streetlamp(pr,  46.8f, z, -1.0f, 0.0f);
        add_utility_pole(pr, -50.2f, z + 5.0f);
        add_utility_pole(pr,  50.2f, z + 5.0f);
        if (std::fabs(z - 37.0f) > 7.5f && std::fabs(z - 60.0f) > 7.5f) {
            add_sidewalk_tree(pr, -48.6f, z + 6.0f, 1.02f, rng);
        }
        if (std::fabs(z - 24.0f) > 6.5f && std::fabs(z - 65.0f) > 8.5f) {
            add_sidewalk_tree(pr,  48.6f, z + 6.0f, 1.02f, rng);
        }
    }
    // Alley trees & lamps
    for (float az : {30.0f, 41.0f, 60.0f, 71.0f}) {
        add_streetlamp(pr, -4.8f, az, 1.0f, 0.0f);
        add_streetlamp(pr,  4.8f, az,-1.0f, 0.0f);
    }
    for (float ax : {-24.0f, -11.0f, 11.0f, 24.0f}) {
        add_sidewalk_tree(pr, ax, 46.2f, 0.88f, rng);
        add_sidewalk_tree(pr, ax, 54.8f, 0.88f, rng);
    }

    // Continuous Bollards & Trash Bins along curbs & entry plaza
    for (float bx = -44.0f; bx <= 44.0f; bx += 8.0f) {
        if (std::fabs(bx) < 7.0f) continue;
        add_trash_bin_and_bollard(pr, bx,  9.4f, (static_cast<int>(bx) % 16 == 0));
        add_trash_bin_and_bollard(pr, bx, 91.6f, (static_cast<int>(bx) % 16 != 0));
    }
    for (float bz = 26.0f; bz <= 74.0f; bz += 8.0f) {
        add_trash_bin_and_bollard(pr, -46.2f, bz, (static_cast<int>(bz) % 16 == 0));
        add_trash_bin_and_bollard(pr,  46.2f, bz, (static_cast<int>(bz) % 16 != 0));
    }

    // 6 Glowing Street Vending Machines + Entry Plaza Curb Kiosks
    add_street_vending(pr, -11.4f, 4.8f, true,  {0.86f, 0.18f, 0.22f, 1.0f});
    add_street_vending(pr, -11.4f, 6.2f, true,  {0.18f, 0.56f, 0.88f, 1.0f});
    add_street_vending(pr,  11.0f, 4.8f, false, {0.20f, 0.72f, 0.44f, 1.0f});
    add_street_vending(pr, -47.6f, 44.2f, true, {0.94f, 0.64f, 0.16f, 1.0f});
    add_street_vending(pr,  47.6f, 44.2f, false,{0.88f, 0.22f, 0.42f, 1.0f});
    add_street_vending(pr,   5.1f, 34.5f, false,{0.24f, 0.44f, 0.82f, 1.0f});

    // 14 Parked Static Curbside Street Cars (authentic modern city palette!)
    const Vec4 car_colors[] = {
        {0.88f, 0.90f, 0.93f, 1.0f}, {0.18f, 0.22f, 0.30f, 1.0f},
        {0.78f, 0.18f, 0.22f, 1.0f}, {0.22f, 0.48f, 0.74f, 1.0f},
        {0.86f, 0.72f, 0.20f, 1.0f}, {0.42f, 0.46f, 0.52f, 1.0f},
        {0.24f, 0.58f, 0.46f, 1.0f}
    };
    struct ParkedCar { float x, z, yaw; int ci; };
    const ParkedCar parked_cars[] = {
        {-31.8f,  9.1f, kHalfPi, 0}, { 28.2f,  9.1f, kHalfPi, 1},
        {-25.8f, 91.2f,-kHalfPi, 2}, { 24.2f, 91.2f,-kHalfPi, 3},
        {-46.2f, 27.7f, kPi,     4}, { 46.2f, 40.2f, 0.0f,    5},
        {-46.2f, 70.5f, kPi,     6}, { 46.2f, 76.0f, 0.0f,    0},
        {-18.0f, 23.2f,-kHalfPi, 1}, { 18.0f, 23.2f,-kHalfPi, 3},
        {-18.0f, 77.8f, kHalfPi, 5}, { 12.0f, 77.8f, kHalfPi, 2},
        {-30.6f, 36.0f, 0.0f,    4}, { 30.6f, 36.0f, kPi,     6}
    };
    for (const auto& pc : parked_cars) {
        add_parked_street_car(pr, gl, pc.x, pc.z, pc.yaw, car_colors[pc.ci]);
    }

    // -------------------------------------------------------------------------
    // F. All 7 Recognizable Physical 3D Seven Deadly Sins Clue Vignettes!
    //    (Anchored verbatim to kUrbanClues[0..6].local_pos!)
    // -------------------------------------------------------------------------
    // Clue 0 — GLUTTONY: Overflowing dark vending machine & spilled soda can pyramid
    {
        const Vec3 p = kUrbanClues[0].local_pos;
        cl.add_box({p.x - 0.65f, 1.05f, p.z}, {0.48f, 1.05f, 0.68f}, {0.18f, 0.12f, 0.22f, 1.0f});
        cl.add_box({p.x - 0.15f, 1.26f, p.z}, {0.04f, 0.56f, 0.54f}, {0.98f, 0.54f, 0.16f, 1.0f}); // Over-bright amber glow
        cl.add_box({p.x - 0.15f, 0.36f, p.z}, {0.08f, 0.22f, 0.48f}, {0.08f, 0.06f, 0.10f, 1.0f}); // Open dispenser chute
        // Pyramid of 18 spilled colorful soda cans & crushed cups pouring onto the alley tile!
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

    // Clue 1 — GREED: Iron-fenced alleyway enclosure brimming with gleaming golden coin mounds & gold bars
    {
        const Vec3 p = kUrbanClues[1].local_pos;
        const Vec4 gold_a{1.00f, 0.84f, 0.20f, 1.0f};
        const Vec4 gold_b{0.94f, 0.72f, 0.12f, 1.0f};
        const Vec4 iron_c{0.20f, 0.22f, 0.26f, 1.0f};
        // Perimeter iron fence posts & rails around the inaccessible heap
        for (int i = -2; i <= 2; ++i) {
            const float ox = static_cast<float>(i) * 0.72f;
            cl.add_box({p.x + ox, 0.85f, p.z - 1.25f}, {0.04f, 0.85f, 0.04f}, iron_c);
            cl.add_box({p.x + ox, 0.85f, p.z + 1.25f}, {0.04f, 0.85f, 0.04f}, iron_c);
        }
        cl.add_box({p.x, 1.66f, p.z - 1.25f}, {1.50f, 0.04f, 0.04f}, iron_c);
        cl.add_box({p.x, 1.66f, p.z + 1.25f}, {1.50f, 0.04f, 0.04f}, iron_c);
        // Sculpted golden coin mound + stacked bullion bars
        add_sphere(cl, {p.x, 0.25f, p.z}, 0.95f, 10, 6, gold_b);
        add_sphere(cl, {p.x + 0.35f, 0.38f, p.z + 0.20f}, 0.56f, 8, 5, gold_a);
        add_sphere(cl, {p.x - 0.38f, 0.32f, p.z - 0.22f}, 0.52f, 8, 5, gold_a);
        for (int b = 0; b < 5; ++b) {
            cl.add_box({p.x - 0.35f + static_cast<float>(b) * 0.18f, 0.95f + static_cast<float>(b % 2) * 0.08f, p.z},
                       {0.14f, 0.06f, 0.26f}, gold_a);
        }
    }

    // Clue 2 — PRIDE: Ornate gilded vanity mirror stall with red carpet & velvet rope stanchions
    {
        const Vec3 p = kUrbanClues[2].local_pos;
        const Vec4 gold_frame{0.96f, 0.78f, 0.24f, 1.0f};
        const Vec4 mirror_c{0.82f, 0.90f, 0.98f, 1.0f};
        const Vec4 carpet_c{0.76f, 0.12f, 0.18f, 1.0f};
        cl.add_box({p.x, 0.04f, p.z}, {1.35f, 0.02f, 0.95f}, carpet_c);
        cl.add_box({p.x - 0.52f, 1.30f, p.z}, {0.10f, 1.25f, 0.92f}, gold_frame); // Ornate frame backing
        cl.add_box({p.x - 0.45f, 1.30f, p.z}, {0.04f, 1.08f, 0.74f}, mirror_c);   // Reflective mirror pane
        cl.add_box({p.x - 0.46f, 2.58f, p.z}, {0.12f, 0.16f, 0.44f}, gold_frame); // Crown crest
        // Vanity bulbs & velvet rope posts
        for (int i = -3; i <= 3; ++i) {
            add_sphere(cl, {p.x - 0.42f, 1.30f + static_cast<float>(i) * 0.30f, p.z - 0.42f}, 0.045f, 6, 4, {1.0f, 0.96f, 0.78f, 1.0f});
            add_sphere(cl, {p.x - 0.42f, 1.30f + static_cast<float>(i) * 0.30f, p.z + 0.42f}, 0.045f, 6, 4, {1.0f, 0.96f, 0.78f, 1.0f});
        }
        cl.add_box({p.x + 0.92f, 0.48f, p.z - 0.78f}, {0.05f, 0.48f, 0.05f}, gold_frame);
        cl.add_box({p.x + 0.92f, 0.48f, p.z + 0.78f}, {0.05f, 0.48f, 0.05f}, gold_frame);
        cl.add_tapered_limb({p.x + 0.92f, 0.80f, p.z - 0.78f}, {p.x + 0.92f, 0.72f, p.z + 0.78f}, 0.03f, 0.03f, 6, carpet_c, true);
    }

    // Clue 3 — WRATH: Bent steel traffic signal stuck blazing red with scratched anger marks
    {
        const Vec3 p = kUrbanClues[3].local_pos;
        const Vec4 red_glow{1.00f, 0.12f, 0.14f, 1.0f};
        cl.add_tapered_limb({p.x, 0.0f, p.z}, {p.x - 0.32f, 2.35f, p.z}, 0.09f, 0.075f, 8, steel_c, true); // Bent pole!
        cl.add_tapered_limb({p.x - 0.32f, 2.35f, p.z}, {p.x - 0.12f, 3.85f, p.z}, 0.075f, 0.065f, 8, steel_c, true);
        cl.add_box({p.x - 0.25f, 2.60f, p.z}, {0.28f, 0.56f, 0.28f}, {0.14f, 0.15f, 0.18f, 1.0f});
        add_sphere(cl, {p.x - 0.50f, 2.86f, p.z}, 0.14f, 8, 6, red_glow); // Stuck blazing RED!
        add_sphere(cl, {p.x - 0.50f, 2.58f, p.z}, 0.11f, 8, 6, {0.24f, 0.12f, 0.12f, 1.0f});
        add_sphere(cl, {p.x - 0.50f, 2.32f, p.z}, 0.11f, 8, 6, {0.12f, 0.18f, 0.14f, 1.0f});
        // Jagged red anger scratch marks & warning bollards around base
        for (int s = 0; s < 4; ++s) {
            const float sy = 0.85f + static_cast<float>(s) * 0.22f;
            cl.add_tapered_limb({p.x - 0.22f, sy, p.z - 0.22f}, {p.x - 0.38f, sy + 0.18f, p.z + 0.22f}, 0.022f, 0.022f, 5, red_glow, true);
        }
    }

    // Clue 4 — SLOTH: Surreal chrome escalator descending straight into a solid brick dead-end wall
    {
        const Vec3 p = kUrbanClues[4].local_pos;
        const Vec4 brick_c{0.52f, 0.26f, 0.22f, 1.0f};
        cl.add_box({p.x - 0.90f, 1.45f, p.z}, {0.26f, 1.45f, 1.45f}, brick_c); // Solid dead-end brick wall
        for (int i = 0; i < 8; ++i) {
            const float fx = p.x + 1.25f - static_cast<float>(i) * 0.26f;
            const float fy = 0.12f + static_cast<float>(i) * 0.18f;
            cl.add_box({fx, fy, p.z}, {0.14f, 0.07f, 0.62f}, {0.42f, 0.45f, 0.50f, 1.0f}); // Metal escalator steps
        }
        cl.add_tapered_limb({p.x + 1.35f, 0.82f, p.z - 0.66f}, {p.x - 0.72f, 2.22f, p.z - 0.66f}, 0.055f, 0.055f, 6, {0.12f, 0.13f, 0.16f, 1.0f}, true);
        cl.add_tapered_limb({p.x + 1.35f, 0.82f, p.z + 0.66f}, {p.x - 0.72f, 2.22f, p.z + 0.66f}, 0.055f, 0.055f, 6, {0.12f, 0.13f, 0.16f, 1.0f}, true);
        // Yellow caution cone beside it
        cl.add_tapered_limb({p.x + 1.55f, 0.02f, p.z - 0.88f}, {p.x + 1.55f, 0.62f, p.z - 0.88f}, 0.18f, 0.04f, 6, line_yellow, true);
    }

    // Clue 5 — ENVY: Live "+1" Leaderboard Arcade Cabinet with glowing cyan/gold crown hologram
    {
        const Vec3 p = kUrbanClues[5].local_pos;
        cl.add_box({p.x + 0.25f, 1.10f, p.z}, {0.52f, 1.10f, 0.66f}, {0.14f, 0.14f, 0.26f, 1.0f});
        cl.add_box({p.x - 0.28f, 1.42f, p.z}, {0.05f, 0.42f, 0.54f}, {0.18f, 0.96f, 1.00f, 1.0f}); // Glowing leaderboard CRT
        cl.add_box({p.x - 0.31f, 1.42f, p.z}, {0.03f, 0.16f, 0.38f}, {1.00f, 0.86f, 0.18f, 1.0f}); // "+1" highlight bar
        // Floating golden crown emblem above marquee
        cl.add_box({p.x + 0.10f, 2.48f, p.z}, {0.12f, 0.14f, 0.46f}, {1.00f, 0.84f, 0.18f, 1.0f});
        add_sphere(cl, {p.x + 0.10f, 2.68f, p.z - 0.16f}, 0.07f, 6, 4, {0.20f, 0.96f, 1.00f, 1.0f});
        add_sphere(cl, {p.x + 0.10f, 2.68f, p.z + 0.16f}, 0.07f, 6, 4, {0.20f, 0.96f, 1.00f, 1.0f});
        add_urban_sign_zy(sg, p.x - 0.32f, p.z - 0.72f, p.z + 0.72f, 2.02f, 2.42f, false, 0, 1, true);
    }

    // Clue 6 — LUST / VANITY: Overpass guardrail bulletin post with fluttering neon-rose flyers & heart charm
    {
        const Vec3 p = kUrbanClues[6].local_pos; // On South Ave Overpass deck (y = 4.40 + 1.00)!
        const Vec4 rose_c{1.00f, 0.24f, 0.58f, 1.0f};
        const Vec4 gold_c{1.00f, 0.84f, 0.26f, 1.0f};
        cl.add_box({p.x, 5.10f, 13.88f}, {0.42f, 0.56f, 0.06f}, {0.20f, 0.14f, 0.26f, 1.0f});
        // Fluttering angled flyers & glowing rose heart charm
        cl.add_box({p.x - 0.16f, 5.26f, 13.94f}, {0.14f, 0.18f, 0.02f}, rose_c);
        cl.add_box({p.x + 0.14f, 5.18f, 13.95f}, {0.13f, 0.17f, 0.02f}, {0.98f, 0.94f, 0.96f, 1.0f});
        cl.add_box({p.x - 0.04f, 4.90f, 13.95f}, {0.15f, 0.16f, 0.02f}, gold_c);
        add_sphere(cl, {p.x - 0.08f, 5.82f, 13.88f}, 0.11f, 7, 5, rose_c);
        add_sphere(cl, {p.x + 0.08f, 5.82f, 13.88f}, 0.11f, 7, 5, rose_c);
        cl.add_tapered_limb({p.x, 5.56f, 13.88f}, {p.x, 5.82f, 13.88f}, 0.02f, 0.14f, 6, rose_c, true);
    }

    bundle.chunks.push_back(std::move(ch_roads));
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

    // Sleek crimson-pearl & carbon-black anime GT sports coupe palette
    const Vec4 body_red{0.92f, 0.18f, 0.24f, 1.0f};
    const Vec4 body_hi{0.98f, 0.30f, 0.32f, 1.0f};
    const Vec4 carbon_c{0.11f, 0.12f, 0.15f, 1.0f};
    const Vec4 stripe_gold{0.98f, 0.82f, 0.26f, 1.0f};
    const Vec4 glass_c{0.16f, 0.26f, 0.38f, 1.0f};
    const Vec4 chrome_c{0.82f, 0.86f, 0.92f, 1.0f};

    // Helper for sloped sculpted lofted prism (true fastback sports-coupe profile!)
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
        quad(4, 7, 6, 5); // Top
        quad(0, 1, 2, 3); // Bottom
        quad(3, 2, 6, 7); // Front (+Z)
        quad(1, 0, 4, 5); // Rear (-Z)
        quad(2, 1, 5, 6); // +X
        quad(0, 3, 7, 4); // -X
    };

    // 1. Carbon underbody aero splitter & side skirts
    add_loft(0.18f, 0.96f,  2.26f, -2.18f,  0.28f, 0.94f,  2.22f, -2.14f, carbon_c);
    // 2. Sculpted main lower body beltline (tapered aero nose & broad muscular rear fenders!)
    add_loft(0.28f, 0.95f,  2.18f, -2.12f,  0.64f, 0.98f,  2.06f, -2.06f, body_red);
    add_loft(0.64f, 0.98f,  2.06f, -2.06f,  0.84f, 0.88f,  1.84f, -1.96f, body_hi);
    // Racing center gold twin stripes along hood & roof
    b.add_box({-0.14f, 0.845f,  1.32f}, {0.06f, 0.015f, 0.56f}, stripe_gold);
    b.add_box({ 0.14f, 0.845f,  1.32f}, {0.06f, 0.015f, 0.56f}, stripe_gold);
    // 3. Sleek sloped fastback greenhouse / windshield & rear glass!
    add_loft(0.83f, 0.81f,  0.86f, -1.48f,  1.22f, 0.64f,  0.26f, -0.78f, glass_c);
    // Roof cap & crisp A/C pillars
    add_loft(1.20f, 0.65f,  0.28f, -0.80f,  1.26f, 0.61f,  0.22f, -0.76f, body_red);
    // 4. Muscular flared wheel-arch fenders & dark recessed wheel wells
    for (float sx : {-0.92f, 0.92f}) {
        for (float wz : {1.34f, -1.32f}) {
            b.add_box({sx * 0.84f, 0.36f, wz}, {0.14f, 0.24f, 0.42f}, carbon_c); // Wheel well recess
            b.add_box({sx * 1.01f, 0.72f, wz}, {0.06f, 0.07f, 0.44f}, body_hi);  // Fender flare lip
        }
    }
    // 5. Dual aerodynamic side mirrors on stalks
    for (float sx : {-1.0f, 1.0f}) {
        b.add_box({sx * 0.89f, 0.88f, 0.46f}, {0.08f, 0.03f, 0.04f}, carbon_c);
        b.add_box({sx * 0.99f, 0.92f, 0.44f}, {0.09f, 0.06f, 0.08f}, body_red);
    }
    // 6. Raised GT Carbon Rear Wing Spoiler (dual struts + airfoil blade + endplates!)
    b.add_box({-0.54f, 0.98f, -1.84f}, {0.03f, 0.16f, 0.10f}, carbon_c);
    b.add_box({ 0.54f, 0.98f, -1.84f}, {0.03f, 0.16f, 0.10f}, carbon_c);
    b.add_box({ 0.00f, 1.13f, -1.88f}, {0.92f, 0.03f, 0.18f}, carbon_c);
    b.add_box({-0.93f, 1.13f, -1.88f}, {0.025f, 0.10f, 0.20f}, body_red);
    b.add_box({ 0.93f, 1.13f, -1.88f}, {0.025f, 0.10f, 0.20f}, body_red);
    // 7. Front grille intake, rear diffuser & twin chrome exhaust tips
    b.add_box({0.0f, 0.36f,  2.18f}, {0.58f, 0.11f, 0.05f}, carbon_c);
    b.add_box({0.0f, 0.28f, -2.14f}, {0.74f, 0.10f, 0.06f}, carbon_c);
    b.add_tapered_limb({-0.46f, 0.26f, -2.08f}, {-0.46f, 0.26f, -2.24f}, 0.065f, 0.065f, 8, chrome_c, true);
    b.add_tapered_limb({ 0.46f, 0.26f, -2.08f}, { 0.46f, 0.26f, -2.24f}, 0.065f, 0.065f, 8, chrome_c, true);

    // Separate Headlights Mesh (sleek angled anime LED blades!)
    const Vec4 led_w{1.00f, 0.98f, 0.88f, 1.0f};
    const Vec4 led_c{0.66f, 0.92f, 1.00f, 1.0f};
    car.headlights.add_box({-0.64f, 0.62f, 2.08f}, {0.24f, 0.065f, 0.06f}, led_w);
    car.headlights.add_box({ 0.64f, 0.62f, 2.08f}, {0.24f, 0.065f, 0.06f}, led_w);
    car.headlights.add_box({-0.64f, 0.68f, 2.06f}, {0.22f, 0.020f, 0.05f}, led_c);
    car.headlights.add_box({ 0.64f, 0.68f, 2.06f}, {0.22f, 0.020f, 0.05f}, led_c);

    // Separate Taillights Mesh (wide continuous neon-crimson LED bar!)
    const Vec4 tail_r{1.00f, 0.14f, 0.18f, 1.0f};
    car.brake_lights.add_box({ 0.00f, 0.72f, -2.06f}, {0.82f, 0.055f, 0.04f}, tail_r);
    car.brake_lights.add_box({-0.64f, 0.68f, -2.07f}, {0.22f, 0.075f, 0.04f}, tail_r);
    car.brake_lights.add_box({ 0.64f, 0.68f, -2.07f}, {0.22f, 0.075f, 0.04f}, tail_r);

    // Separate 5-Spoke Alloy Wheel Mesh (centered at origin, axle along X, radius = 0.34m!)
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
//    Canonical local frame: player stands near (0, 0, 0) facing -Z toward sunrise ocean!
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

    // Elevated coastal highway overpass deck (runs along X, overlooking open sunrise sea at -Z!)
    m.add_box({0.0f, -0.20f, 1.8f}, {42.0f, 0.20f, 4.4f}, deck_c);
    m.add_box({0.0f,  0.03f,-2.35f}, {42.0f, 0.14f, 0.32f}, curb_c);
    m.add_box({0.0f,  0.03f, 5.95f}, {42.0f, 0.14f, 0.32f}, curb_c);
    for (float lx = -36.0f; lx <= 36.0f; lx += 5.5f) {
        m.add_box({lx, 0.015f, 1.8f}, {1.6f, 0.01f, 0.09f}, gold_line);
    }

    // Coastal Guardrail along the overlook edge (z = -2.35, height 0.98m — perfect height to lean & launch the golden parabola!)
    m.add_box({0.0f, 0.98f, -2.35f}, {42.0f, 0.045f, 0.06f}, rail_c);
    m.add_box({0.0f, 0.56f, -2.35f}, {42.0f, 0.080f, 0.04f}, rail_c);
    for (float px = -38.0f; px <= 38.0f; px += 3.0f) {
        m.add_box({px, 0.50f, -2.35f}, {0.055f, 0.50f, 0.055f}, {0.72f, 0.68f, 0.66f, 1.0f});
    }
    // Warm golden-hour coastal streetlamps
    for (float sx : {-14.0f, -4.5f, 6.5f, 16.0f}) {
        m.add_box({sx, 2.80f, 5.85f}, {0.09f, 2.80f, 0.09f}, rail_c);
        m.add_box({sx, 5.52f, 5.15f}, {0.10f, 0.08f, 0.72f}, rail_c);
        m.add_box({sx, 5.42f, 4.65f}, {0.24f, 0.06f, 0.16f}, sun_core);
    }

    // Endless Shimmering Sunrise Ocean Plane far below the overpass (y = -8.5m!)
    m.add_box({0.0f, -8.8f, -72.0f}, {180.0f, 0.30f, 74.0f}, ocean_deep);
    // Golden sunrise shimmer path cascading across the water toward the player!
    for (int i = 0; i < 16; ++i) {
        const float t = static_cast<float>(i) / 15.0f;
        const float wz = -8.0f - t * 110.0f;
        const float hw = 2.6f + t * 18.0f;
        const Vec4 sh_c = lerp_col4(ocean_warm, sun_core, t * 0.7f);
        m.add_box({0.0f, -8.46f, wz}, {hw, 0.04f, 2.2f + t * 1.4f}, sh_c);
    }

    // Radiant Rising Sun Disc + Concentric Warm Dawn Glow on the Horizon (tagged uv.x = -2.0 for unlit emissive!)
    {
        const std::size_t sun_v0 = m.vertices.size();
        add_sphere(m, {0.0f, 6.5f, -126.0f}, 11.5f, 16, 12, sun_core);
        add_sphere(m, {0.0f, 6.5f, -132.0f}, 17.5f, 16, 12, sun_halo);
        for (std::size_t vi = sun_v0; vi < m.vertices.size(); ++vi) {
            m.vertices[vi].uv = {-2.0f, -2.0f};
        }
    }

    // Distant Coastal Breakwater & Peaceful Lighthouse Silhouette on the left horizon
    m.add_box({-44.0f, -7.8f, -54.0f}, {14.0f, 0.85f, 2.4f}, {0.36f, 0.34f, 0.38f, 1.0f});
    m.add_tapered_limb({-34.0f, -7.2f, -54.0f}, {-34.0f, 1.4f, -54.0f}, 1.35f, 0.82f, 10, {0.95f, 0.92f, 0.88f, 1.0f}, true);
    add_sphere(m, {-34.0f, 2.0f, -54.0f}, 0.72f, 8, 6, sun_core);

    // Distant Soft Horizon Cloud Ribbons bathed in rose-gold light
    const Vec4 cloud_c{1.00f, 0.84f, 0.68f, 1.0f};
    m.add_box({-36.0f, 19.0f, -112.0f}, {18.0f, 1.6f, 2.5f}, cloud_c);
    m.add_box({ 32.0f, 22.0f, -116.0f}, {22.0f, 1.8f, 2.5f}, cloud_c);
    m.add_box({  8.0f, 27.0f, -120.0f}, {14.0f, 1.3f, 2.0f}, {1.00f, 0.90f, 0.78f, 1.0f});

    return m;
}

} // namespace gp::app::urban_circuit
