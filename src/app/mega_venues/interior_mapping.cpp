// =============================================================================
// src/app/mega_venues/interior_mapping.cpp — Procedural 512x512 Room Atlas &
//   360-Degree Urban Skyscraper Skyline Generators (v0.1.15.1)
// =============================================================================

#include "app/mega_venues/interior_mapping.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace gp::app::mega_venues {

namespace {

struct Atlas512 {
    static constexpr int kDim = 512;
    std::vector<uint8_t> rgba;

    Atlas512() : rgba(static_cast<std::size_t>(kDim * kDim * 4), 255u) {}

    void px(int x, int y, uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) noexcept {
        if (x < 0 || x >= kDim || y < 0 || y >= kDim) return;
        const float ca = clamp_val(a, 0.0f, 1.0f);
        const std::size_t idx = (static_cast<std::size_t>(y) * kDim + static_cast<std::size_t>(x)) * 4u;
        rgba[idx + 0u] = static_cast<uint8_t>(rgba[idx + 0u] * (1.0f - ca) + r * ca + 0.5f);
        rgba[idx + 1u] = static_cast<uint8_t>(rgba[idx + 1u] * (1.0f - ca) + g * ca + 0.5f);
        rgba[idx + 2u] = static_cast<uint8_t>(rgba[idx + 2u] * (1.0f - ca) + b * ca + 0.5f);
        rgba[idx + 3u] = 255u;
    }

    void rect(int x0, int y0, int x1, int y1, uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) noexcept {
        const int ax0 = std::max(0, x0), ay0 = std::max(0, y0);
        const int ax1 = std::min(kDim, x1), ay1 = std::min(kDim, y1);
        for (int y = ay0; y < ay1; ++y) {
            for (int x = ax0; x < ax1; ++x) {
                px(x, y, r, g, b, a);
            }
        }
    }

    void grad_v(int x0, int y0, int x1, int y1,
                uint8_t r0, uint8_t g0, uint8_t b0,
                uint8_t r1, uint8_t g1, uint8_t b1) noexcept {
        const int ay0 = std::max(0, y0), ay1 = std::min(kDim, y1);
        const float inv = (ay1 > ay0) ? (1.0f / static_cast<float>(ay1 - ay0)) : 1.0f;
        for (int y = ay0; y < ay1; ++y) {
            const float t = static_cast<float>(y - ay0) * inv;
            const uint8_t r = static_cast<uint8_t>(r0 + (r1 - r0) * t);
            const uint8_t g = static_cast<uint8_t>(g0 + (g1 - g0) * t);
            const uint8_t b = static_cast<uint8_t>(b0 + (b1 - b0) * t);
            for (int x = std::max(0, x0); x < std::min(kDim, x1); ++x) {
                px(x, y, r, g, b, 1.0f);
            }
        }
    }

    void disc(float cx, float cy, float rad, uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) noexcept {
        const int x0 = std::max(0, static_cast<int>(cx - rad - 1.0f));
        const int x1 = std::min(kDim - 1, static_cast<int>(cx + rad + 1.0f));
        const int y0 = std::max(0, static_cast<int>(cy - rad - 1.0f));
        const int y1 = std::min(kDim - 1, static_cast<int>(cy + rad + 1.0f));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
                const float d = std::sqrt(dx * dx + dy * dy);
                if (d < rad) {
                    const float fall = clamp_val(1.0f - (d / rad), 0.0f, 1.0f);
                    px(x, y, r, g, b, a * fall);
                }
            }
        }
    }
};

inline void add_facade_quad(
    MeshData& m, Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3,
    Vec3 n, Vec4 col, float u_cells, float v_cells)
{
    const uint32_t b = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({p0, n, col, {0.0f,    0.0f}});
    m.vertices.push_back({p1, n, col, {u_cells, 0.0f}});
    m.vertices.push_back({p2, n, col, {u_cells, v_cells}});
    m.vertices.push_back({p3, n, col, {0.0f,    v_cells}});
    m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
    m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
}

} // namespace

ProceduralRgbaTexture generate_interior_mapping_atlas() {
    Atlas512 a{};
    // Row 0 in GL is bottom (v=0), so build directly in GL bottom-up pixel coords!
    // Quadrant 0 [x: 0..256, y: 0..256]: Open-Plan Office Cubicles & Glowing Monitors
    a.grad_v(0, 0, 256, 256, 156, 162, 168, 222, 226, 232);
    a.rect(0, 0, 256, 36, 98, 102, 110);                 // Lower baseboard & desk shadow
    a.rect(14, 36, 242, 92, 186, 174, 152);              // Wood/laminate workstation counter
    a.rect(14, 92, 242, 102, 128, 134, 142);             // Cubicle partition top rail
    a.rect(28, 102, 108, 156, 36, 44, 56);               // Left dual-monitor bezel
    a.rect(33, 107, 103, 151, 138, 214, 255);            // Bright glowing code/chart screen!
    a.rect(40, 120, 82, 126, 245, 248, 255);
    a.rect(40, 132, 94, 138, 255, 216, 120);
    a.rect(142, 102, 224, 156, 36, 44, 56);              // Right monitor bezel
    a.rect(147, 107, 219, 151, 232, 244, 255);           // Spreadsheet screen
    a.rect(154, 118, 210, 124, 88, 172, 240);
    a.rect(154, 130, 198, 136, 102, 212, 152);
    a.rect(18, 178, 238, 224, 206, 212, 218);            // Overhead binder shelf
    for (int bx = 24; bx < 230; bx += 18) {
        const uint8_t br = static_cast<uint8_t>(110 + (bx * 37) % 120);
        const uint8_t bg = static_cast<uint8_t>(115 + (bx * 53) % 110);
        const uint8_t bb = static_cast<uint8_t>(135 + (bx * 29) % 100);
        a.rect(bx, 182, bx + 13, 220, br, bg, bb);
    }
    a.rect(0, 236, 256, 256, 244, 246, 250);             // Bright recessed ceiling cove glow

    // Quadrant 1 [x: 256..512, y: 0..256]: Glass Conference Room & Whiteboard Charts
    a.grad_v(256, 0, 512, 256, 176, 182, 188, 236, 238, 242);
    a.rect(256, 0, 512, 68, 124, 96, 74);                // Long oak conference table silhouette
    a.rect(268, 68, 500, 78, 168, 136, 104);             // Table highlight edge
    a.rect(288, 108, 480, 206, 246, 249, 252);           // Giant wall whiteboard!
    a.rect(284, 104, 484, 110, 112, 120, 128);           // Marker tray
    a.rect(304, 122, 344, 184, 62, 168, 236);            // Bar chart blue
    a.rect(352, 122, 386, 162, 244, 138, 62);            // Bar chart amber
    a.rect(394, 122, 428, 194, 58, 198, 126);            // Bar chart green
    a.rect(438, 134, 468, 144, 220, 68, 72);             // KPI red line
    a.rect(438, 152, 464, 160, 88, 96, 110);
    a.disc(336.0f, 236.0f, 26.0f, 255, 248, 214, 0.72f); // Warm pendant ceiling glow
    a.disc(432.0f, 236.0f, 26.0f, 255, 248, 214, 0.72f);

    // Quadrant 2 [x: 0..256, y: 256..512]: Warm Executive Suite / Bookshelves & Floor Lamp
    a.grad_v(0, 256, 256, 512, 164, 134, 104, 224, 202, 174);
    a.rect(0, 256, 256, 310, 116, 80, 56);               // Mahogany credenza
    a.rect(18, 316, 108, 468, 94, 64, 44);               // Tall wooden bookcase
    for (int sy = 326; sy < 460; sy += 34) {
        a.rect(24, sy, 102, sy + 24, 148, 118, 86);
        for (int bx = 26; bx < 98; bx += 11) {
            a.rect(bx, sy + 2, bx + 8, sy + 22,
                   static_cast<uint8_t>(110 + ((bx + sy) * 31) % 130),
                   static_cast<uint8_t>(75 + ((bx * 17) % 120)),
                   static_cast<uint8_t>(65 + ((sy * 23) % 120)));
        }
    }
    // Framed sunset painting + warm glowing lounge floor lamp!
    a.rect(128, 354, 212, 434, 62, 48, 36);
    a.grad_v(134, 360, 206, 428, 236, 112, 68, 252, 214, 120);
    a.rect(224, 310, 232, 426, 72, 64, 58);              // Lamp stem
    a.rect(210, 422, 246, 454, 255, 242, 192);           // Glowing lamp shade
    a.disc(228.0f, 438.0f, 44.0f, 255, 228, 146, 0.55f); // Warm ambient glow halo

    // Quadrant 3 [x: 256..512, y: 256..512]: Cyber Server Racks / Neon Late-Night Convenience Shop
    a.grad_v(256, 256, 512, 512, 44, 52, 74, 88, 98, 128);
    for (int rx = 270; rx < 492; rx += 56) {
        a.rect(rx, 274, rx + 46, 466, 28, 34, 46);       // Dark server rack cabinet
        a.rect(rx + 4, 454, rx + 42, 462, 46, 226, 255); // Top cyan LED strip
        for (int ly = 290; ly < 446; ly += 16) {
            a.rect(rx + 6, ly, rx + 40, ly + 8, 42, 50, 66);
            const bool hot = ((rx + ly) % 3 == 0);
            a.rect(rx + 8, ly + 2, rx + 14, ly + 6, hot ? 255 : 46, hot ? 76 : 244, hot ? 182 : 172);
            a.rect(rx + 18, ly + 2, rx + 24, ly + 6, 62, 216, 255);
        }
    }
    a.rect(256, 480, 512, 512, 108, 226, 255, 0.72f);    // Cool neon ceiling strip

    ProceduralRgbaTexture out{};
    out.width = static_cast<uint32_t>(Atlas512::kDim);
    out.height = static_cast<uint32_t>(Atlas512::kDim);
    out.pixels = std::move(a.rgba);
    return out;
}

void add_interior_mapped_tower(
    MeshData& m,
    float cx, float cz, float y_base,
    float width_x, float depth_z, float height_y,
    float win_w, float floor_h,
    Vec3 facade_rgb, float building_seed,
    bool add_crown)
{
    const float x0 = cx - 0.5f * width_x;
    const float x1 = cx + 0.5f * width_x;
    const float z0 = cz - 0.5f * depth_z;
    const float z1 = cz + 0.5f * depth_z;
    const float y1 = y_base + height_y;
    const float ux = std::fmax(2.0f, std::round(width_x / std::fmax(1.5f, win_w)));
    const float uz = std::fmax(2.0f, std::round(depth_z / std::fmax(1.5f, win_w)));
    const float vy = std::fmax(2.0f, std::round(height_y / std::fmax(2.2f, floor_h)));
    const Vec4 c{facade_rgb.x, facade_rgb.y, facade_rgb.z, clamp_val(building_seed, 0.01f, 0.99f)};

    // 4 vertical Interior-Mapped window facades!
    add_facade_quad(m, {x0, y_base, z1}, {x1, y_base, z1}, {x1, y1, z1}, {x0, y1, z1}, { 0.0f, 0.0f,  1.0f}, c, ux, vy);
    add_facade_quad(m, {x1, y_base, z0}, {x0, y_base, z0}, {x0, y1, z0}, {x1, y1, z0}, { 0.0f, 0.0f, -1.0f}, c, ux, vy);
    add_facade_quad(m, {x1, y_base, z1}, {x1, y_base, z0}, {x1, y1, z0}, {x1, y1, z1}, { 1.0f, 0.0f,  0.0f}, c, uz, vy);
    add_facade_quad(m, {x0, y_base, z0}, {x0, y_base, z1}, {x0, y1, z1}, {x0, y1, z0}, {-1.0f, 0.0f,  0.0f}, c, uz, vy);

    // Roof cap & architectural mechanical crown (N.y = +1 -> solid shaded, no windows!)
    const Vec4 roof_c{facade_rgb.x * 0.72f, facade_rgb.y * 0.75f, facade_rgb.z * 0.80f, 1.0f};
    add_facade_quad(m, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, {0.0f, 1.0f, 0.0f}, roof_c, -1.0f, -1.0f);

    if (add_crown) {
        const float ch = std::fmin(5.5f, height_y * 0.11f);
        const float cw = width_x * 0.52f;
        const float cd = depth_z * 0.52f;
        const std::size_t v0 = m.vertices.size();
        m.add_box({cx, y1 + 0.5f * ch, cz}, {0.5f * cw, 0.5f * ch, 0.5f * cd}, roof_c);
        // Subtle architectural illuminated crown band on tall landmark towers
        if (height_y > 46.0f) {
            const Vec4 crown_glow = (building_seed > 0.5f)
                ? Vec4{0.58f, 0.88f, 1.00f, 1.0f}
                : Vec4{1.00f, 0.86f, 0.56f, 1.0f};
            m.add_box({cx, y1 + ch + 0.28f, cz}, {0.5f * cw + 0.18f, 0.24f, 0.5f * cd + 0.18f}, crown_glow);
        }
        // Set every crown vertex uv.x = -1 so fragment shader shades it as solid architectural parapet!
        for (std::size_t i = v0; i < m.vertices.size(); ++i) {
            m.vertices[i].uv = {-1.0f, -1.0f};
        }
    }
}

void append_office_panoramic_skyline(MeshData& m, uint64_t seed, uint8_t palette_mood) {
    Pcg32 rng(splitmix64(seed ^ 0x547114E0FF1CEULL), 0xC1775471ULL);
    // Center of Mega Office building is roughly (0, 22) with footprint [-26, 26] x [0, 46].
    // Surround with 44 multi-layered skyscrapers in 2 concentric rings (near 44-76m & far 82-158m)!
    const float cx_mid = 0.0f;
    const float cz_mid = 22.0f;

    // Ground city street apron far below so looking down from 11.4m Rooftop shows real city blocks!
    {
        const Vec4 road_c = (palette_mood == 0u)
            ? Vec4{0.10f, 0.12f, 0.16f, 1.0f}
            : ((palette_mood == 1u) ? Vec4{0.22f, 0.20f, 0.22f, 1.0f} : Vec4{0.28f, 0.30f, 0.34f, 1.0f});
        const uint32_t b = static_cast<uint32_t>(m.vertices.size());
        const float y_g = -0.35f;
        m.vertices.push_back({{-210.0f, y_g, -180.0f}, {0.0f, 1.0f, 0.0f}, road_c, {-1.0f, -1.0f}});
        m.vertices.push_back({{ 210.0f, y_g, -180.0f}, {0.0f, 1.0f, 0.0f}, road_c, {-1.0f, -1.0f}});
        m.vertices.push_back({{ 210.0f, y_g,  220.0f}, {0.0f, 1.0f, 0.0f}, road_c, {-1.0f, -1.0f}});
        m.vertices.push_back({{-210.0f, y_g,  220.0f}, {0.0f, 1.0f, 0.0f}, road_c, {-1.0f, -1.0f}});
        m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
        m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
    }

    static constexpr Vec3 kFacadeTints[6] = {
        {0.34f, 0.40f, 0.50f}, // Steel-blue curtain wall
        {0.46f, 0.48f, 0.52f}, // Silver aluminum tower
        {0.38f, 0.36f, 0.34f}, // Warm granite high-rise
        {0.26f, 0.34f, 0.44f}, // Deep glass skyscraper
        {0.50f, 0.46f, 0.42f}, // Limestone corporate HQ
        {0.30f, 0.38f, 0.42f}  // Teal glass financial tower
    };

    // Ring 1 (Inner Boulevard Towers — 20 dramatic neighboring skyscrapers right across the avenue!)
    for (int i = 0; i < 20; ++i) {
        const float ang = (static_cast<float>(i) / 20.0f) * kTwoPi + rng.next_range_f(-0.08f, 0.08f);
        const float rad_x = 54.0f + rng.next_range_f(0.0f, 20.0f);
        const float rad_z = 52.0f + rng.next_range_f(0.0f, 20.0f);
        const float tx = cx_mid + std::cos(ang) * rad_x;
        const float tz = cz_mid + std::sin(ang) * rad_z;
        // Keep a narrow clear corridor right behind the restroom interior (-Z close to origin)
        if (tz < -2.0f && tz > -26.0f && std::fabs(tx) < 22.0f) continue;

        const float w = rng.next_range_f(14.0f, 24.0f);
        const float d = rng.next_range_f(14.0f, 24.0f);
        const float h = rng.next_range_f(28.0f, 76.0f);
        const Vec3 tint = kFacadeTints[rng.next_bounded(6u)];
        add_interior_mapped_tower(m, tx, tz, -0.35f, w, d, h,
                                  rng.next_range_f(2.6f, 3.6f), rng.next_range_f(3.4f, 4.0f),
                                  tint, rng.next_float01(), true);
    }

    // Ring 2 (Outer Iconic Super-Tall Skyline — 26 towering landmark skyscrapers up to 118m!)
    for (int i = 0; i < 26; ++i) {
        const float ang = (static_cast<float>(i) / 26.0f) * kTwoPi + 0.12f + rng.next_range_f(-0.06f, 0.06f);
        const float rad = 98.0f + rng.next_range_f(0.0f, 52.0f);
        const float tx = cx_mid + std::cos(ang) * rad;
        const float tz = cz_mid + std::sin(ang) * rad;
        const float w = rng.next_range_f(18.0f, 32.0f);
        const float d = rng.next_range_f(18.0f, 32.0f);
        const float h = rng.next_range_f(48.0f, 118.0f);
        const Vec3 tint = kFacadeTints[rng.next_bounded(6u)];
        add_interior_mapped_tower(m, tx, tz, -0.35f, w, d, h,
                                  rng.next_range_f(3.0f, 4.2f), rng.next_range_f(3.6f, 4.3f),
                                  tint, rng.next_float01(), true);
    }
}

void append_school_distant_buildings(MeshData& m, uint64_t seed) {
    Pcg32 rng(splitmix64(seed ^ 0x5C4001B1D6001ULL), 0xD0431701ULL);
    // Distant 90s student dormitories, science annex & neighborhood apartments beyond the campus fence!
    static constexpr struct { float x, z, w, d, h; } kCampusBg[10] = {
        {-52.0f, 24.0f, 18.0f, 34.0f, 20.0f},
        { 52.0f, 24.0f, 18.0f, 34.0f, 22.0f},
        {-36.0f, 82.0f, 28.0f, 16.0f, 18.0f},
        {  0.0f, 86.0f, 34.0f, 16.0f, 24.0f},
        { 36.0f, 82.0f, 28.0f, 16.0f, 19.0f},
        {-68.0f, 64.0f, 20.0f, 22.0f, 30.0f},
        { 68.0f, 64.0f, 20.0f, 22.0f, 32.0f},
        {-24.0f, 112.0f, 26.0f, 20.0f, 38.0f},
        { 26.0f, 112.0f, 26.0f, 20.0f, 42.0f},
        {  0.0f, 128.0f, 30.0f, 22.0f, 52.0f}
    };
    const Vec3 dorm_tint{0.76f, 0.72f, 0.64f};
    const Vec3 apt_tint{0.62f, 0.66f, 0.70f};
    for (int i = 0; i < 10; ++i) {
        const auto& b = kCampusBg[i];
        add_interior_mapped_tower(m, b.x, b.z, 0.0f, b.w, b.d, b.h,
                                  3.2f, 3.6f, (i < 5) ? dorm_tint : apt_tint,
                                  rng.next_float01(), i >= 5);
    }
}

void append_nightclub_neon_skyline(MeshData& m, uint64_t seed, ExteriorEdition ed) {
    Pcg32 rng(splitmix64(seed ^ 0xC7BE7547114EULL), 0x4E047000ULL);
    const Vec3 cyber_dk{0.18f, 0.20f, 0.30f};
    const Vec3 cyber_pu{0.24f, 0.18f, 0.34f};

    if (ed == ExteriorEdition::MegaB) {
        // Towering cyberpunk apartment/hotel facades looming directly over the open-sky Neon Back-Alley!
        add_interior_mapped_tower(m, -18.5f, 16.5f, 4.0f, 18.0f, 20.0f, 36.0f, 2.8f, 3.4f, cyber_dk, rng.next_float01(), true);
        add_interior_mapped_tower(m,  18.5f, 16.5f, 4.0f, 18.0f, 20.0f, 40.0f, 2.8f, 3.4f, cyber_pu, rng.next_float01(), true);
        add_interior_mapped_tower(m, -14.0f, 42.0f, 8.8f, 22.0f, 18.0f, 46.0f, 3.0f, 3.6f, cyber_dk, rng.next_float01(), true);
        add_interior_mapped_tower(m,  16.0f, 44.0f, 8.8f, 22.0f, 18.0f, 52.0f, 3.0f, 3.6f, cyber_pu, rng.next_float01(), true);
    }
    // Surrounding cyber-metropolis horizon ring
    for (int i = 0; i < 14; ++i) {
        const float ang = (static_cast<float>(i) / 14.0f) * kTwoPi + 0.15f;
        const float rad = 64.0f + rng.next_range_f(0.0f, 28.0f);
        const float tx = std::cos(ang) * rad;
        const float tz = 24.0f + std::sin(ang) * rad;
        if (tz < -2.0f && tz > -26.0f && std::fabs(tx) < 20.0f) continue;
        add_interior_mapped_tower(m, tx, tz, -0.2f,
                                  rng.next_range_f(14.0f, 22.0f),
                                  rng.next_range_f(14.0f, 22.0f),
                                  rng.next_range_f(32.0f, 78.0f),
                                  2.8f, 3.5f, (i % 2 == 0) ? cyber_dk : cyber_pu,
                                  rng.next_float01(), true);
    }
}

} // namespace gp::app::mega_venues
