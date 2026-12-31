#pragma once
// =============================================================================
// src/app/characters/sin_sloth_mian.hpp — "Mian (Slumber 04:44)" — Sloth
//   Dead-End Escalator Ghost: Barefoot Hovering, Two-Layer Outfit:
//     Layer 1: CPU XPBD Physics-Draped Slouchy White Round-Neck Sleep Dress
//              w/ Delicate Scalloped Lace Hem & Intuitive Neckline/Fit Sliders
//     Layer 2: Original-Style Toggleable Oversized Slate-Blue Chunky Knit
//              Open-Front Cardigan w/ Closed Dropped Shoulders, Drooping
//              Sleeves, Placket Buttons & Trailing Hem (Zero Inter-Cloth Clip)
//   Plus Glowing Crimson `04:44` Digital Clock Halo & Soft Curved Feathers
// =============================================================================

#include "app/characters/sin_ghost_common.hpp"
#include "app/cloth_drape.hpp"

namespace gp::app::sin_sloth {

struct SlothCustomParams {
    // Layer 1 — Inner Slouchy White Round-Neck Sleep Dress (`cloth_drape.hpp`)
    float collar_width{0.55f};      // Narrow crew -> wide slouchy/off-shoulder round neck [0.00 .. 1.00]
    float collar_depth{0.45f};      // High round neckline -> deep relaxed low scoop       [0.00 .. 1.00]
    float shoulder_slip{0.00f};     // Lazy off-one-shoulder tilt (left or right)          [-1.00 .. 1.00]
    float dress_looseness{0.60f};   // Soft relaxed hang -> ultra-baggy loungewear         [0.00 .. 1.00]
    float dress_length{0.78f};      // Sleep dress drop length from shoulder (m)           [0.42 .. 1.15]
    float sleep_dress_alpha{0.86f}; // Opaque soft white (>=0.98) -> airy translucent      [0.00 .. 1.00]
    float gravity_drape{1.00f};     // Gravity pull during XPBD equilibrium settle         [0.00 .. 1.50]

    // Layer 2 — Separate Original-Style Oversized Slate-Blue Open Cardigan
    bool  cardigan_visible{true};   // One-click toggle to remove/wear outer cardigan
    float cardigan_alpha{1.00f};    // Live opacity (>=0.98 opaque, <0.98 CHANNEL F2)      [0.00 .. 1.00]
    float cardigan_openness{0.55f}; // Front panel parting width revealing sleep dress     [0.00 .. 1.00]
    float cardigan_length{1.00f};   // Cardigan drop & trailing floor-drifting hem scale   [0.50 .. 1.80]

    // Preserved Sloth VFX & hover controls
    float clock_halo_scale{1.00f};  // Glowing crimson `04:44` 7-segment clock halo        [0.00 .. 2.20]
    float feather_density{1.00f};   // Soft curved floating white pillow feathers          [0.00 .. 2.00]
    float hover_height{0.055f};     // Weightless barefoot hover elevation (m)             [0.00 .. 0.14]
};

[[nodiscard]] inline bunny_head::BunnyHeadRecipe face_recipe(
    bunny_head::AnimeFaceVariant variant = bunny_head::AnimeFaceVariant::NextGenAnime) noexcept
{
    bunny_head::BunnyHeadRecipe r{};
    r.face_style = BunnyFaceStyle::ProceduralAnime;
    r.face_variant = variant;
    r.drowsy_half_lids = true;
    r.skin_color  = {0.955f, 0.928f, 0.956f, 1.0f}; // Pale sleepy moonlit porcelain
    r.hair_root   = {0.165f, 0.205f, 0.295f, 1.0f}; // Messy dark slate-blue
    r.hair_tip    = {0.265f, 0.320f, 0.435f, 1.0f};
    r.iris_top    = {0.260f, 0.330f, 0.440f};       // Drowsy slate grey-blue
    r.iris_mid    = {0.520f, 0.630f, 0.760f};
    r.iris_glow   = {0.820f, 0.890f, 0.960f};
    r.brow_color  = {0.240f, 0.280f, 0.380f};
    r.blush_color = {0.840f, 0.560f, 0.660f};
    r.lip_color   = {0.680f, 0.340f, 0.420f};
    return r;
}

namespace detail {

using namespace sin_ghost;

inline constexpr Vec4 kSkin{0.955f, 0.928f, 0.956f, 1.0f};

// Layer 1: Soft moonlit ivory-white slouchy cotton sleep dress palette
inline constexpr Vec4 kDressWhite{0.978f, 0.970f, 0.956f, 1.0f};
inline constexpr Vec4 kDressFold{0.916f, 0.912f, 0.938f, 1.0f};
inline constexpr Vec4 kDressTrim{0.992f, 0.986f, 0.974f, 1.0f};
inline constexpr Vec4 kDressInner{0.870f, 0.868f, 0.902f, 1.0f};
inline constexpr Vec4 kIvoryLace{0.994f, 0.988f, 0.976f, 1.0f};

// Layer 2: Original-style oversized slate-blue chunky cable-knit cardigan palette
inline constexpr Vec4 kCardiganBase{0.215f, 0.264f, 0.368f, 1.0f};
inline constexpr Vec4 kCardiganRibHi{0.285f, 0.342f, 0.462f, 1.0f};
inline constexpr Vec4 kCardiganTrough{0.158f, 0.198f, 0.288f, 1.0f};
inline constexpr Vec4 kCardiganPlacket{0.142f, 0.178f, 0.262f, 1.0f};
inline constexpr Vec4 kCardiganInner{0.118f, 0.148f, 0.222f, 1.0f};
inline constexpr Vec4 kButtonDark{0.082f, 0.088f, 0.118f, 1.0f};

// Preserved Sloth VFX & hair palette
inline constexpr Vec4 kClockRed{1.000f, 0.100f, 0.180f, 0.95f};
inline constexpr Vec4 kClockHalo{0.960f, 0.140f, 0.260f, 0.68f};
inline constexpr Vec4 kFeatherCore{0.992f, 0.992f, 1.000f, 0.86f};
inline constexpr Vec4 kFeatherEdge{0.890f, 0.920f, 0.985f, 0.24f};
inline constexpr Vec4 kHairRoot{0.165f, 0.205f, 0.295f, 1.0f};
inline constexpr Vec4 kHairTip{0.275f, 0.335f, 0.455f, 1.0f};

// Languid drooping floating arm spec shared between visual builder and cloth collider
// Slightly relaxed outward hover drift (~10 deg) gives clean silhouette space for both
// the baggy inner white sleep dress AND the chunky drooping outer cardigan sleeves!
[[nodiscard]] inline ArmSpec make_sloth_arm_spec() noexcept {
    ArmSpec aspec{};
    aspec.k_l[3] = {-0.242f, 1.102f, 0.020f};
    aspec.k_l[4] = {-0.252f, 1.012f, 0.048f};
    aspec.k_l[5] = {-0.246f, 0.926f, 0.068f};
    aspec.k_r[3] = { 0.245f, 1.104f, 0.014f};
    aspec.k_r[4] = { 0.255f, 1.014f, 0.042f};
    aspec.k_r[5] = { 0.250f, 0.928f, 0.060f};
    aspec.nail_color = {0.82f, 0.72f, 0.78f, 1.0f};
    return aspec;
}

// =============================================================================
// Layer 1 Topology: Slouchy White Round-Neck Sleep Dress (XPBD Gravity Draped)
//   Continuous torso + relaxed short dropped-shoulder cap sleeves so the dress
//   reads as cozy solo sleepwear when the cardigan is off, and tucks cleanly
//   inside the cardigan's oversized sleeves when the cardigan is on!
// =============================================================================
struct SleepDressTopology {
    static constexpr int kU = 32;              // Circumferential columns (8=left, 16=front, 24=right, 0=back)
    static constexpr int kV = 18;              // Vertical rings (0=elliptical round-neck, kV=bottom hem)
    static constexpr int kLeftU  = kU / 4;     // 8  (-pi/2)
    static constexpr int kFrontU = kU / 2;     // 16 (0)
    static constexpr int kRightU = (3 * kU) / 4; // 24 (+pi/2)
    static constexpr int kArmV0 = 2;           // Armhole top row (dropped shoulder)
    static constexpr int kArmV1 = 5;           // Armhole bottom row (relaxed underarm)
    static constexpr int kArmLeftU0  = kLeftU - 2;  // [6..10]
    static constexpr int kArmLeftU1  = kLeftU + 2;
    static constexpr int kArmRightU0 = kRightU - 2; // [22..26]
    static constexpr int kArmRightU1 = kRightU + 2;
    static constexpr int kArmPerim = 14;       // 2*(4+3) rectangular armhole loop perimeter
    static constexpr int kSleeveRings = 5;     // Relaxed short sleep-dress sleeves ending above elbow

    static constexpr uint32_t kInvalid = 0xFFFFFFFFu;

    std::array<uint32_t, static_cast<std::size_t>((kV + 1) * kU)> torso_vid{};
    std::array<std::array<std::array<uint32_t, kArmPerim>, kSleeveRings + 1>, 2> sleeve_vid{};
    std::vector<float> fold_phase{};
    std::vector<uint8_t> is_trim{};

    [[nodiscard]] static constexpr bool is_armhole_interior_vert(int iu, int iv) noexcept {
        const bool in_v = (iv > kArmV0 && iv < kArmV1);
        const bool in_l = (iu > kArmLeftU0  && iu < kArmLeftU1);
        const bool in_r = (iu > kArmRightU0 && iu < kArmRightU1);
        return in_v && (in_l || in_r);
    }

    [[nodiscard]] static constexpr bool is_armhole_quad(int iu, int iv) noexcept {
        const bool in_v = (iv >= kArmV0 && iv < kArmV1);
        const bool in_l = (iu >= kArmLeftU0  && iu < kArmLeftU1);
        const bool in_r = (iu >= kArmRightU0 && iu < kArmRightU1);
        return in_v && (in_l || in_r);
    }

    [[nodiscard]] uint32_t& tvid(int iu, int iv) noexcept {
        const int u_wrap = ((iu % kU) + kU) % kU;
        return torso_vid[static_cast<std::size_t>(iv * kU + u_wrap)];
    }

    [[nodiscard]] uint32_t tvid(int iu, int iv) const noexcept {
        const int u_wrap = ((iu % kU) + kU) % kU;
        return torso_vid[static_cast<std::size_t>(iv * kU + u_wrap)];
    }
};

// Build combined body + neck + arm/hand + leg SDF collider for Sloth cloth equilibrium
[[nodiscard]] inline cloth_drape::CharacterClothCollider build_sloth_cloth_collider(
    const bunny_sdf::CharacterGeomParams& gp,
    const std::array<ArmChain, 2>& arms)
{
    std::vector<cloth_drape::CapsuleCollider> arm_caps;
    arm_caps.reserve(22u);
    for (int side = 0; side < 2; ++side) {
        const auto& ch = arms[side];
        static constexpr int kStep = 3;
        for (int r = 0; r < ArmChain::kRings; r += kStep) {
            const int r2 = std::min(ArmChain::kRings, r + kStep);
            arm_caps.push_back({
                ch.centers[r], ch.centers[r2],
                ch.rads[r] + 0.002f, ch.rads[r2] + 0.002f,
                (r < 12)
            });
        }
        const Vec3 wrist = ch.centers[ArmChain::kRings];
        const Vec3 h_dir = normalize_safe(
            ch.centers[ArmChain::kRings] - ch.centers[ArmChain::kRings - 2],
            {0.0f, -0.85f, 0.52f});
        const float hs = gp.body.hand_scale;
        arm_caps.push_back({
            wrist,
            wrist + h_dir * (0.068f * hs),
            0.021f * hs,
            0.017f * hs,
            false
        });
    }
    return cloth_drape::CharacterClothCollider::build(gp, arm_caps);
}

// Construct continuous slouchy white sleep dress topology & run deterministic CPU XPBD equilibrium solve.
inline cloth_drape::ClothSolveStats solve_sloth_sleep_dress_cloth(
    const bunny_sdf::CharacterGeomParams& gp,
    const std::array<ArmChain, 2>& arms,
    const SlothCustomParams& cp,
    cloth_drape::ClothMeshSim& sim,
    SleepDressTopology& topo,
    cloth_drape::CharacterClothCollider& collider,
    bool compute_exact_min_sdf = false)
{
    // Map intuitive artist 0..1 sliders to clean physical elliptical neckline & cloth geometry
    const float cw     = clamp_val(cp.collar_width,    0.00f, 1.00f);
    const float cd     = clamp_val(cp.collar_depth,    0.00f, 1.00f);
    const float slip   = clamp_val(cp.shoulder_slip,  -1.00f, 1.00f);
    const float dloose = clamp_val(cp.dress_looseness, 0.00f, 1.00f);
    const float dlen   = clamp_val(cp.dress_length,    0.42f, 1.15f);
    const float gscale = clamp_val(cp.gravity_drape,   0.00f, 1.50f);

    const float rx    = lerp_f(0.062f, 0.190f, cw);
    const float ry    = lerp_f(0.032f, 0.168f, cd);
    const float asym  = slip * 0.056f;
    const float loose = lerp_f(0.66f, 1.72f, dloose);

    collider = build_sloth_cloth_collider(gp, arms);

    sim = cloth_drape::ClothMeshSim{};
    sim.reserve(850u, 4400u, 1500u);
    topo.torso_vid.fill(SleepDressTopology::kInvalid);
    topo.fold_phase.clear();
    topo.is_trim.clear();
    topo.fold_phase.reserve(850u);
    topo.is_trim.reserve(850u);

    const float sx_neck = bunny_sdf::spine_x_for(1.36f, gp);
    const float sw = gp.body.shoulder_width_scale;
    const float y_hem_target = clamp_val(1.345f - dlen, 0.120f, 0.960f);
    const float y_armpit_ref = std::fmin(1.152f, lerp_f(1.310f, y_hem_target, 0.44f));

    // Precompute bust/hip envelope ONCE per column so cloth hangs freely (ZERO waist vacuum-sucking!)
    std::array<float, SleepDressTopology::kU> col_theta{};
    std::array<float, SleepDressTopology::kU> col_env_r{};
    std::array<Vec3,  SleepDressTopology::kU> collar_pts{};

    for (int iu = 0; iu < SleepDressTopology::kU; ++iu) {
        const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(SleepDressTopology::kU));
        col_theta[iu] = th;
        const float r_bust = sample_torso_r(th, 1.195f, gp);
        const float r_hip  = sample_torso_r(th, 0.855f, gp);
        col_env_r[iu] = std::fmax(r_bust, r_hip);

        // Smooth elliptical round-neck opening with lazy off-one-shoulder tilt
        const float st = std::sin(th);
        const float ct = std::cos(th);
        const float x_c = clamp_val(sx_neck + rx * st + asym, -0.232f * sw, 0.232f * sw);
        const float ax = std::fabs(x_c - sx_neck);
        const float y_sh = 1.394f
            - 0.34f * std::fmin(ax, 0.175f * sw)
            - 0.62f * std::fmax(0.0f, ax - 0.165f * sw);
        const float slip_drop = std::fmax(0.0f, slip * st) * 0.024f;
        const float scoop = (ct >= 0.0f) ? (ry * ct) : (0.34f * ry * (-ct));
        const float y_c = clamp_val(y_sh - scoop - slip_drop, 1.148f, 1.402f);

        const float z_est = bunny_sdf::spine_z_for(y_c, gp)
            + ct * std::fmax(r_bust * 0.72f + 0.012f, 0.056f)
            - 0.006f * (1.0f - std::fabs(ct));
        Vec3 pc{x_c, y_c, z_est};
        for (int it = 0; it < 4; ++it) {
            Vec3 push{}, nrm{};
            bool upper = false;
            if (!collider.resolve_collision_push(pc, 0.0085f, push, nrm, upper)) break;
            pc = pc + push;
        }
        collar_pts[iu] = pc;
    }

    // 1. Create torso + relaxed shoulder-yoke sleep dress particles
    for (int iv = 0; iv <= SleepDressTopology::kV; ++iv) {
        const float v_yoke = clamp_val(static_cast<float>(iv) / static_cast<float>(SleepDressTopology::kArmV1), 0.0f, 1.0f);
        const float v_body = (iv <= SleepDressTopology::kArmV1)
            ? 0.0f
            : static_cast<float>(iv - SleepDressTopology::kArmV1) /
              static_cast<float>(SleepDressTopology::kV - SleepDressTopology::kArmV1);

        for (int iu = 0; iu < SleepDressTopology::kU; ++iu) {
            if (SleepDressTopology::is_armhole_interior_vert(iu, iv)) continue;

            const float th = col_theta[iu];
            const float st = std::sin(th);
            const float ct = std::cos(th);
            const Vec3 pc = collar_pts[iu];

            Vec3 p = pc;
            if (iv > 0) {
                const float y_arm_col = std::fmin(y_armpit_ref, pc.y - 0.056f);
                const float y = (iv <= SleepDressTopology::kArmV1)
                    ? lerp_f(pc.y, y_arm_col, v_yoke)
                    : lerp_f(y_arm_col, y_hem_target, v_body);

                const float sx = bunny_sdf::spine_x_for(y, gp);
                const float sz = bunny_sdf::spine_z_for(y, gp);

                // Relaxed A-line sleepwear hang: drapes straight down from bust/hip envelope with soft pleats.
                // Keep side width in the arm-hanging corridor (`y in [0.82, 1.15]`) comfortably inside the
                // hanging forearms so the dress never wraps around the outside of the arms!
                const float side_w = std::fabs(st);
                const float yoke_ease = bunny_sdf::smoothstep_f(0.0f, 1.0f, v_yoke);
                const float arm_corridor = bunny_sdf::smoothstep_f(0.76f, 0.88f, y)
                    * (1.0f - bunny_sdf::smoothstep_f(1.12f, 1.24f, y))
                    * side_w * side_w;
                const float flare_scale = lerp_f(1.0f, 0.42f, arm_corridor);
                const float base_r = col_env_r[iu] * lerp_f(0.96f, 1.14f, dloose * (1.0f - 0.55f * arm_corridor))
                    + (0.010f + 0.015f * loose * flare_scale)
                    + (0.020f + 0.028f * loose * flare_scale) * std::pow(v_body, 1.10f)
                    + 0.014f * side_w * (0.60f + 0.30f * loose) * (1.0f - 0.55f * v_body) * (1.0f - 0.65f * arm_corridor);
                const float fold_seed = (0.0062f * loose * flare_scale) * std::sin(th * 6.0f + 0.35f) * (0.20f + 0.80f * v_body);
                float r_target = std::fmax(base_r + fold_seed, col_env_r[iu] + 0.009f);
                if (arm_corridor > 0.15f) {
                    const float max_corridor_r = lerp_f(r_target, 0.184f * sw, arm_corridor);
                    r_target = std::fmax(col_env_r[iu] + 0.009f, std::fmin(r_target, max_corridor_r));
                }

                const Vec3 p_tube{sx + st * r_target, y, sz + ct * r_target};
                const float blend_r = bunny_sdf::smoothstep_f(0.0f, 0.85f, yoke_ease);
                p = {
                    lerp_f(pc.x, p_tube.x, blend_r),
                    y,
                    lerp_f(pc.z, p_tube.z, blend_r)
                };
            }

            const bool is_collar_v = (iv == 0);
            const uint32_t vid = sim.add_particle(p, 1.0f, is_collar_v);
            topo.tvid(iu, iv) = vid;
            topo.fold_phase.push_back(static_cast<float>(iu) / static_cast<float>(SleepDressTopology::kU));
            topo.is_trim.push_back((iv == 0 || iv == SleepDressTopology::kV) ? 1u : 0u);
        }
    }

    // 2. Graft soft short dropped-shoulder cap sleeves (tuck cleanly inside outer cardigan sleeves!)
    for (int side = 0; side < 2; ++side) {
        const int u0 = (side == 0) ? SleepDressTopology::kArmLeftU0  : SleepDressTopology::kArmRightU0;
        const int u1 = (side == 0) ? SleepDressTopology::kArmLeftU1  : SleepDressTopology::kArmRightU1;
        const int v0 = SleepDressTopology::kArmV0;
        const int v1 = SleepDressTopology::kArmV1;

        int idx = 0;
        for (int iu = u0; iu < u1; ++iu) topo.sleeve_vid[side][0][idx++] = topo.tvid(iu, v0);
        for (int iv = v0; iv < v1; ++iv) topo.sleeve_vid[side][0][idx++] = topo.tvid(u1, iv);
        for (int iu = u1; iu > u0; --iu) topo.sleeve_vid[side][0][idx++] = topo.tvid(iu, v1);
        for (int iv = v1; iv > v0; --iv) topo.sleeve_vid[side][0][idx++] = topo.tvid(u0, iv);

        const auto& ch = arms[side];
        Vec3 c0{0.0f, 0.0f, 0.0f};
        for (int s = 0; s < SleepDressTopology::kArmPerim; ++s) {
            c0 = c0 + sim.pos[topo.sleeve_vid[side][0][s]];
        }
        c0 = c0 * (1.0f / static_cast<float>(SleepDressTopology::kArmPerim));

        const Vec3 t0 = normalize_safe(ch.centers[3] - c0, {side == 0 ? -0.45f : 0.45f, -0.89f, 0.0f});
        const Vec3 fu0 = normalize_safe(ch.fu[2] - t0 * dot(ch.fu[2], t0), ch.fu[2]);
        const Vec3 fv0 = normalize_safe(cross(t0, fu0), ch.fv[2]);

        std::array<float, SleepDressTopology::kArmPerim> seg_ang{};
        for (int s = 0; s < SleepDressTopology::kArmPerim; ++s) {
            Vec3 rel = sim.pos[topo.sleeve_vid[side][0][s]] - c0;
            rel = rel - t0 * dot(rel, t0);
            seg_ang[s] = std::atan2(dot(rel, fv0), dot(rel, fu0));
        }

        for (int r = 1; r <= SleepDressTopology::kSleeveRings; ++r) {
            const float rt = static_cast<float>(r) / static_cast<float>(SleepDressTopology::kSleeveRings);
            // Short relaxed sleepwear sleeve reaching upper-mid arm (~13 cm down from shoulder)
            const float u_arm = lerp_f(0.11f, 0.40f, rt);
            const float rf = u_arm * static_cast<float>(ArmChain::kRings);
            const int r_lo = std::min(ArmChain::kRings - 1, static_cast<int>(std::floor(rf)));
            const float frac = rf - static_cast<float>(r_lo);
            const Vec3 center = lerp_v3(ch.centers[r_lo], ch.centers[r_lo + 1], frac);
            const float arm_r = lerp_f(ch.rads[r_lo], ch.rads[r_lo + 1], frac);
            const Vec3 fu     = normalize_safe(lerp_v3(ch.fu[r_lo], ch.fu[r_lo + 1], frac), ch.fu[r_lo]);
            const Vec3 fv     = normalize_safe(lerp_v3(ch.fv[r_lo], ch.fv[r_lo + 1], frac), ch.fv[r_lo]);

            // Soft relaxed short sleeve: airy enough to drape nicely solo, compact enough for cardigan sleeves!
            const float sr = arm_r + lerp_f(0.015f, 0.022f, rt) * (0.76f + 0.30f * dloose);

            for (int s = 0; s < SleepDressTopology::kArmPerim; ++s) {
                const float ang = seg_ang[s];
                const Vec3 nrm = normalize_safe(fu * std::cos(ang) + fv * std::sin(ang), fu);
                const Vec3 p = center + nrm * sr;

                const uint32_t vid = sim.add_particle(p, 1.0f, false);
                topo.sleeve_vid[side][r][s] = vid;
                topo.fold_phase.push_back(static_cast<float>(s) / static_cast<float>(SleepDressTopology::kArmPerim));
                topo.is_trim.push_back((r == SleepDressTopology::kSleeveRings) ? 1u : 0u);
            }
        }
    }

    // 3. Emit triangles & XPBD stretch / shear / soft cotton bending constraints
    static constexpr float kCompWarp   = 1.4e-5f;
    static constexpr float kCompWeft   = 5.5e-5f;
    static constexpr float kCompCollar = 9.0e-6f;
    static constexpr float kCompHem    = 2.6e-5f;
    static constexpr float kCompShear  = 2.6e-4f;
    static constexpr float kCompBend   = 2.0e-3f; // Softer lightweight cotton drape than heavy knit!

    for (int iv = 0; iv < SleepDressTopology::kV; ++iv) {
        for (int iu = 0; iu < SleepDressTopology::kU; ++iu) {
            if (SleepDressTopology::is_armhole_quad(iu, iv)) continue;
            const uint32_t a = topo.tvid(iu,     iv);
            const uint32_t b = topo.tvid(iu + 1, iv);
            const uint32_t c = topo.tvid(iu,     iv + 1);
            const uint32_t d = topo.tvid(iu + 1, iv + 1);
            if (a == SleepDressTopology::kInvalid || b == SleepDressTopology::kInvalid ||
                c == SleepDressTopology::kInvalid || d == SleepDressTopology::kInvalid) continue;

            sim.add_tri(a, c, d);
            sim.add_tri(a, d, b);

            sim.add_constraint(a, c, kCompWarp, 1.0f);
            sim.add_constraint(a, d, kCompShear, 1.0f);
            sim.add_constraint(b, c, kCompShear, 1.0f);
        }
    }
    for (int iv = 0; iv <= SleepDressTopology::kV; ++iv) {
        const float comp = (iv == 0) ? kCompCollar : ((iv == SleepDressTopology::kV) ? kCompHem : kCompWeft);
        const float rscale = (iv == 0) ? 0.968f : 1.0f;
        for (int iu = 0; iu < SleepDressTopology::kU; ++iu) {
            const uint32_t a = topo.tvid(iu,     iv);
            const uint32_t b = topo.tvid(iu + 1, iv);
            if (a == SleepDressTopology::kInvalid || b == SleepDressTopology::kInvalid) continue;
            if (iv > SleepDressTopology::kArmV0 && iv < SleepDressTopology::kArmV1) {
                if ((iu >= SleepDressTopology::kArmLeftU0 && iu < SleepDressTopology::kArmLeftU1) ||
                    (iu >= SleepDressTopology::kArmRightU0 && iu < SleepDressTopology::kArmRightU1)) continue;
            }
            sim.add_constraint(a, b, comp, rscale);
        }
    }
    for (int iv = 0; iv <= SleepDressTopology::kV; ++iv) {
        for (int iu = 0; iu < SleepDressTopology::kU; ++iu) {
            const uint32_t v_cur = topo.tvid(iu, iv);
            if (v_cur == SleepDressTopology::kInvalid) continue;
            if (iv + 2 <= SleepDressTopology::kV) {
                const uint32_t v_mid = topo.tvid(iu, iv + 1);
                const uint32_t v_dn2 = topo.tvid(iu, iv + 2);
                if (v_mid != SleepDressTopology::kInvalid && v_dn2 != SleepDressTopology::kInvalid) {
                    sim.add_constraint(v_cur, v_dn2, kCompBend, 1.0f);
                }
            }
            const uint32_t v_r1 = topo.tvid(iu + 1, iv);
            const uint32_t v_r2 = topo.tvid(iu + 2, iv);
            if (v_r1 != SleepDressTopology::kInvalid && v_r2 != SleepDressTopology::kInvalid) {
                sim.add_constraint(v_cur, v_r2, kCompBend, 1.0f);
            }
        }
    }
    for (int side = 0; side < 2; ++side) {
        for (int r = 0; r < SleepDressTopology::kSleeveRings; ++r) {
            for (int s = 0; s < SleepDressTopology::kArmPerim; ++s) {
                const int sn = (s + 1) % SleepDressTopology::kArmPerim;
                const uint32_t a = topo.sleeve_vid[side][r][s];
                const uint32_t b = topo.sleeve_vid[side][r][sn];
                const uint32_t c = topo.sleeve_vid[side][r + 1][s];
                const uint32_t d = topo.sleeve_vid[side][r + 1][sn];

                sim.add_tri(a, c, d);
                sim.add_tri(a, d, b);

                sim.add_constraint(a, c, kCompWarp * 1.2f, 1.0f);
                sim.add_constraint(a, d, kCompShear, 1.0f);
                sim.add_constraint(b, c, kCompShear, 1.0f);
            }
        }
        for (int r = 1; r <= SleepDressTopology::kSleeveRings; ++r) {
            const float comp = (r == SleepDressTopology::kSleeveRings) ? kCompHem : kCompWeft;
            for (int s = 0; s < SleepDressTopology::kArmPerim; ++s) {
                const int sn = (s + 1) % SleepDressTopology::kArmPerim;
                const int s2 = (s + 2) % SleepDressTopology::kArmPerim;
                sim.add_constraint(topo.sleeve_vid[side][r][s], topo.sleeve_vid[side][r][sn], comp, 1.0f);
                sim.add_constraint(topo.sleeve_vid[side][r][s], topo.sleeve_vid[side][r][s2], kCompBend, 1.0f);
                if (r + 2 <= SleepDressTopology::kSleeveRings) {
                    sim.add_constraint(topo.sleeve_vid[side][r][s], topo.sleeve_vid[side][r + 2][s], kCompBend, 1.0f);
                }
            }
        }
    }

    cloth_drape::ClothSolveParams sp{};
    sp.substeps = 52;
    sp.constraint_iters = 2;
    sp.dt = 1.0f / 72.0f;
    sp.gravity_scale = gscale;
    sp.damping = 0.83f;
    sp.cloth_clearance = 0.0056f; // Keeps inner dress wall (-1.4 mm) >= +4.2 mm outside body SDF!
    sp.upper_friction = 0.88f;
    sp.lower_friction = 0.36f;
    sp.collar_max_drop = 0.050f;
    sp.collar_drop_stiff = 0.36f;
    sp.min_floor_y = 0.025f;

    return sim.solve(collider, sp, compute_exact_min_sdf);
}

// =============================================================================
// Solved Inner-Dress Spatial Envelope (Guarantees Zero Inter-Cloth Clipping!)
//   Captures the exact solved outer surface of Layer 1 (torso + collar + short
//   sleeves) so Layer 2 (outer cardigan) wraps cleanly outside it across ALL
//   slider combinations!
// =============================================================================
struct DressLayerEnvelope {
    static constexpr int kY = 32;
    static constexpr int kA = 36;
    static constexpr int kArmBins = 16;
    static constexpr float kYMin = 0.08f;
    static constexpr float kYMax = 1.44f;

    std::array<float, kY * kA> torso_r{};
    std::array<std::array<float, kArmBins>, 2> arm_r{};
    float min_dress_y{1.44f};
    float max_dress_y{0.08f};
    bool has_dress{false};

    [[nodiscard]] static int wrap_a(int ia) noexcept {
        return ((ia % kA) + kA) % kA;
    }

    [[nodiscard]] static float norm_theta(float th) noexcept {
        float t = std::fmod(th, kTwoPi);
        if (t < 0.0f) t += kTwoPi;
        return t;
    }

    [[nodiscard]] static DressLayerEnvelope build(
        const cloth_drape::ClothMeshSim& sim,
        const SleepDressTopology& topo,
        const bunny_sdf::CharacterGeomParams& gp,
        const std::array<ArmChain, 2>& arms,
        bool dress_visible)
    {
        DressLayerEnvelope env{};
        env.torso_r.fill(0.0f);
        for (int s = 0; s < 2; ++s) env.arm_r[s].fill(0.0f);
        env.has_dress = dress_visible;
        if (!dress_visible) return env;

        auto splat_torso = [&](Vec3 p, float extra_pad) {
            const float sx = bunny_sdf::spine_x_for(p.y, gp);
            const float sz = bunny_sdf::spine_z_for(p.y, gp);
            const float dx = p.x - sx;
            const float dz = p.z - sz;
            const float r = std::sqrt(dx * dx + dz * dz) + extra_pad;
            const float th = norm_theta(std::atan2(dx, dz));
            const float fy = clamp_val((p.y - kYMin) / (kYMax - kYMin), 0.0f, 0.9999f) * static_cast<float>(kY - 1);
            const float fa = (th / kTwoPi) * static_cast<float>(kA);
            const int iy0 = static_cast<int>(std::floor(fy));
            const int ia0 = static_cast<int>(std::floor(fa));

            env.min_dress_y = std::fmin(env.min_dress_y, p.y);
            env.max_dress_y = std::fmax(env.max_dress_y, p.y);

            // Conservative 3x3 neighborhood splat so curved dress folds between grid samples never poke through!
            for (int dy = -1; dy <= 1; ++dy) {
                const int iy = clamp_val(iy0 + dy, 0, kY - 1);
                for (int da = -1; da <= 1; ++da) {
                    const int ia = wrap_a(ia0 + da);
                    float& cell = env.torso_r[static_cast<std::size_t>(iy * kA + ia)];
                    if (r > cell) cell = r;
                }
            }
        };

        // 1. Splat all solved torso + collar particles (+outer thickness & rolled collar trim pad)
        for (int iv = 0; iv <= SleepDressTopology::kV; ++iv) {
            const float pad = (iv == 0) ? 0.0052f : 0.0028f;
            for (int iu = 0; iu < SleepDressTopology::kU; ++iu) {
                const uint32_t vid = topo.tvid(iu, iv);
                if (vid == SleepDressTopology::kInvalid) continue;
                splat_torso(sim.pos[vid], pad);
                // Also splat midpoints along vertical & horizontal edges for watertight coverage
                if (iv < SleepDressTopology::kV) {
                    const uint32_t vdn = topo.tvid(iu, iv + 1);
                    if (vdn != SleepDressTopology::kInvalid) {
                        splat_torso(lerp_v3(sim.pos[vid], sim.pos[vdn], 0.5f), pad);
                    }
                }
                const uint32_t vrt = topo.tvid(iu + 1, iv);
                if (vrt != SleepDressTopology::kInvalid &&
                    !(iv > SleepDressTopology::kArmV0 && iv < SleepDressTopology::kArmV1 &&
                      ((iu >= SleepDressTopology::kArmLeftU0 && iu < SleepDressTopology::kArmLeftU1) ||
                       (iu >= SleepDressTopology::kArmRightU0 && iu < SleepDressTopology::kArmRightU1))))
                {
                    splat_torso(lerp_v3(sim.pos[vid], sim.pos[vrt], 0.5f), pad);
                }
            }
        }

        // 2. Capture exact radial extent of Layer 1's short sleeves along each arm chain
        for (int side = 0; side < 2; ++side) {
            const auto& ch = arms[side];
            for (int r = 0; r <= SleepDressTopology::kSleeveRings; ++r) {
                const float u_arm = lerp_f(0.06f, 0.42f, static_cast<float>(r) / static_cast<float>(SleepDressTopology::kSleeveRings));
                const float rf = u_arm * static_cast<float>(ArmChain::kRings);
                const int r_lo = std::min(ArmChain::kRings - 1, static_cast<int>(std::floor(rf)));
                const Vec3 ac = lerp_v3(ch.centers[r_lo], ch.centers[r_lo + 1], rf - static_cast<float>(r_lo));
                float max_sr = 0.0f;
                for (int s = 0; s < SleepDressTopology::kArmPerim; ++s) {
                    const Vec3 p = sim.pos[topo.sleeve_vid[side][r][s]];
                    max_sr = std::fmax(max_sr, length(p - ac) + 0.0035f);
                }
                const int bin = clamp_val(static_cast<int>(std::floor(u_arm * static_cast<float>(kArmBins))), 0, kArmBins - 1);
                for (int db = -1; db <= 1; ++db) {
                    const int b = clamp_val(bin + db, 0, kArmBins - 1);
                    env.arm_r[side][b] = std::fmax(env.arm_r[side][b], max_sr);
                }
            }
        }
        return env;
    }

    // Smooth conservative outer radius of the solved white sleep dress at `(th, y)`
    [[nodiscard]] float sample_torso_outer_r(float th, float y) const noexcept {
        if (!has_dress || y < min_dress_y - 0.045f || y > max_dress_y + 0.035f) return 0.0f;
        const float fy = clamp_val((y - kYMin) / (kYMax - kYMin), 0.0f, 0.9999f) * static_cast<float>(kY - 1);
        const float fa = (norm_theta(th) / kTwoPi) * static_cast<float>(kA);
        const int iy0 = clamp_val(static_cast<int>(std::floor(fy)), 0, kY - 1);
        const int iy1 = std::min(kY - 1, iy0 + 1);
        const int ia0 = wrap_a(static_cast<int>(std::floor(fa)));
        const int ia1 = wrap_a(ia0 + 1);
        const float ty = fy - static_cast<float>(iy0);
        const float ta = fa - std::floor(fa);

        const float r00 = torso_r[static_cast<std::size_t>(iy0 * kA + ia0)];
        const float r10 = torso_r[static_cast<std::size_t>(iy0 * kA + ia1)];
        const float r01 = torso_r[static_cast<std::size_t>(iy1 * kA + ia0)];
        const float r11 = torso_r[static_cast<std::size_t>(iy1 * kA + ia1)];
        const float r_bilin = lerp_f(lerp_f(r00, r10, ta), lerp_f(r01, r11, ta), ty);
        const float r_max   = std::fmax(std::fmax(r00, r10), std::fmax(r01, r11));
        // Blend strongly toward local max so cardigan clears peaks smoothly with zero sharp facets
        return lerp_f(r_bilin, r_max, 0.65f);
    }

    [[nodiscard]] float sample_arm_outer_r(int side, float u_arm) const noexcept {
        if (!has_dress || u_arm > 0.50f) return 0.0f;
        const int bin = clamp_val(static_cast<int>(std::floor(clamp_val(u_arm, 0.0f, 0.999f) * static_cast<float>(kArmBins))), 0, kArmBins - 1);
        return arm_r[side][bin];
    }
};

// =============================================================================
// Layer 1 Emitter: Slouchy White Round-Neck Sleep Dress + Scalloped Lace Hem
//   - `sleep_dress_alpha >= 0.98`: opaque pass (`m`, CHANNEL F1 soft cotton)
//   - `0.02 < sleep_dress_alpha < 0.98`: translucent pass (`sheer`, CHANNEL F2),
//     emitted strictly BEFORE any translucent outer cardigan!
// =============================================================================
inline void emit_physics_draped_sleep_dress(
    MeshData& m, MeshData& sheer,
    const cloth_drape::ClothMeshSim& sim,
    const SleepDressTopology& topo,
    const cloth_drape::CharacterClothCollider& collider,
    const SlothCustomParams& cp)
{
    const float sda = clamp_val(cp.sleep_dress_alpha, 0.00f, 1.00f);
    if (sda <= 0.02f) return;

    const bool is_opaque = (sda >= 0.98f);
    MeshData& dst = is_opaque ? m : sheer;
    const float out_a = is_opaque ? 1.0f : sda;
    const Vec2 cloth_uv = is_opaque ? Vec2{kChSatin, 0.30f} : Vec2{kChTulle, 0.36f};
    const Vec2 inner_uv = is_opaque ? Vec2{kChSatin, 0.14f} : Vec2{kChTulle, 0.22f};
    const std::size_t np = sim.pos.size();

    // Emit INNER surface BEFORE outer surface so translucent painter's order renders cleanly!
    {
        const uint32_t inner_base = static_cast<uint32_t>(dst.vertices.size());
        dst.vertices.reserve(dst.vertices.size() + np * 2u);
        const Vec4 inner_col{kDressInner.x, kDressInner.y, kDressInner.z, is_opaque ? 1.0f : (out_a * 0.72f)};
        for (std::size_t i = 0; i < np; ++i) {
            const Vec3 n = sim.normals[i];
            const Vec3 p_in = sim.pos[i] - n * 0.0014f;
            dst.vertices.push_back({p_in, n * -1.0f, inner_col, inner_uv});
        }
        dst.indices.reserve(dst.indices.size() + sim.tri_indices.size() * 2u);
        for (std::size_t k = 0; k + 2u < sim.tri_indices.size(); k += 3u) {
            dst.indices.push_back(inner_base + sim.tri_indices[k]);
            dst.indices.push_back(inner_base + sim.tri_indices[k + 2u]);
            dst.indices.push_back(inner_base + sim.tri_indices[k + 1u]);
        }
    }

    // Outer soft white cotton sleep dress surface (gentle vertical pleat shading, zero chunky ribs)
    {
        const uint32_t outer_base = static_cast<uint32_t>(dst.vertices.size());
        for (std::size_t i = 0; i < np; ++i) {
            const Vec3 n = sim.normals[i];
            const float fp = topo.fold_phase[i];
            const float soft_fold = 0.5f + 0.5f * std::sin(fp * kTwoPi * 7.0f);
            const Vec3 p_out = sim.pos[i] + n * 0.0014f;
            Vec4 col = (topo.is_trim[i] != 0u)
                ? kDressTrim
                : mix_v4(kDressFold, kDressWhite, 0.35f + 0.65f * soft_fold);
            col.w = out_a;
            dst.vertices.push_back({p_out, n, col, cloth_uv});
        }
        for (uint32_t idx : sim.tri_indices) {
            dst.indices.push_back(outer_base + idx);
        }
    }

    // Slender rolled cotton neckline & short-sleeve bindings
    auto emit_binding_loop = [&](const std::vector<Vec3>& loop, float rad) {
        if (loop.size() < 4u) return;
        std::vector<Vec3> closed = loop;
        closed.push_back(loop.front());
        const Vec4 tc{kDressTrim.x, kDressTrim.y, kDressTrim.z, out_a};
        append_tube(dst, closed, std::vector<float>(closed.size(), rad), 7, tc, tc, cloth_uv, false, false);
    };
    {
        std::vector<Vec3> collar_loop;
        collar_loop.reserve(SleepDressTopology::kU);
        for (int iu = 0; iu < SleepDressTopology::kU; ++iu) {
            const uint32_t vid = topo.tvid(iu, 0);
            collar_loop.push_back(sim.pos[vid] + sim.normals[vid] * 0.0008f);
        }
        emit_binding_loop(collar_loop, 0.0038f);
    }
    for (int side = 0; side < 2; ++side) {
        std::vector<Vec3> cuff_loop;
        cuff_loop.reserve(SleepDressTopology::kArmPerim);
        for (int s = 0; s < SleepDressTopology::kArmPerim; ++s) {
            cuff_loop.push_back(sim.pos[topo.sleeve_vid[side][SleepDressTopology::kSleeveRings][s]]);
        }
        emit_binding_loop(cuff_loop, 0.0032f);
    }

    // Delicate scalloped white lace bottom hem attached smoothly along solved dress bottom ring!
    {
        static constexpr int kU = SleepDressTopology::kU;
        static constexpr int kLaceRows = 4;
        const float lace_drop = 0.048f;

        std::vector<Vec3> LP(static_cast<std::size_t>((kU + 1) * (kLaceRows + 1)));
        std::vector<Vec3> LN(LP.size());
        auto lat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kU + 1) + static_cast<std::size_t>(iu);
        };

        for (int iu = 0; iu <= kU; ++iu) {
            const int iu_w = iu % kU;
            const uint32_t vid_hem = topo.tvid(iu_w, SleepDressTopology::kV);
            const Vec3 p_hem = sim.pos[vid_hem];
            const Vec3 n_hem = sim.normals[vid_hem];
            const float th = -kPi + kTwoPi * (static_cast<float>(iu_w) / static_cast<float>(kU));
            const float scallop_y = 0.0072f * std::sin(th * 16.0f);
            const float wave_r    = 0.0045f * std::cos(th * 10.0f);

            for (int iv = 0; iv <= kLaceRows; ++iv) {
                const float vt = static_cast<float>(iv) / static_cast<float>(kLaceRows);
                const float y_off = lerp_f(0.004f, -lace_drop + scallop_y, vt);
                Vec3 p{
                    p_hem.x + n_hem.x * (0.0014f + (0.0040f + wave_r) * vt),
                    std::fmax(0.016f, p_hem.y + y_off),
                    p_hem.z + n_hem.z * (0.0014f + (0.0040f + wave_r) * vt)
                };
                Vec3 push{}, cn{};
                bool cu = false;
                if (collider.resolve_collision_push(p, 0.0052f, push, cn, cu)) {
                    p = p + push;
                }
                LP[lat(iu, iv)] = p;
            }
        }
        for (int iv = 0; iv <= kLaceRows; ++iv) {
            for (int iu = 0; iu <= kU; ++iu) {
                const int ium = (iu + kU - 1) % kU, iup = (iu + 1) % kU;
                const int ivm = std::max(0, iv - 1), ivp = std::min(kLaceRows, iv + 1);
                const Vec3 du = normalize_safe(LP[lat(iup, iv)] - LP[lat(ium, iv)], {1.0f, 0.0f, 0.0f});
                const Vec3 dv = normalize_safe(LP[lat(iu, ivm)] - LP[lat(iu, ivp)], {0.0f, 1.0f, 0.0f});
                LN[lat(iu, iv)] = normalize_safe(cross(du, dv), {0.0f, 0.0f, 1.0f});
            }
        }
        // Lace fringe always reads delicate; opaque when dress >= 0.98, airy sheer when < 0.98
        MeshData& lace_dst = is_opaque ? m : sheer;
        const Vec2 lace_uv = is_opaque ? Vec2{kChSatin, 0.45f} : Vec2{kChTulle, 0.56f};
        for (int iv = 0; iv < kLaceRows; ++iv) {
            const float vt0 = static_cast<float>(iv) / static_cast<float>(kLaceRows);
            const float vt1 = static_cast<float>(iv + 1) / static_cast<float>(kLaceRows);
            const float a0 = is_opaque ? 1.0f : clamp_val(out_a * lerp_f(0.92f, 0.62f, vt0), 0.06f, 0.95f);
            const float a1 = is_opaque ? 1.0f : clamp_val(out_a * lerp_f(0.92f, 0.62f, vt1), 0.05f, 0.95f);
            const Vec4 c0{kIvoryLace.x, kIvoryLace.y, kIvoryLace.z, a0};
            const Vec4 c1{kIvoryLace.x, kIvoryLace.y, kIvoryLace.z, a1};
            for (int iu = 0; iu < kU; ++iu) {
                const Vec3 p0 = LP[lat(iu,     iv)];
                const Vec3 p1 = LP[lat(iu + 1, iv)];
                const Vec3 p2 = LP[lat(iu + 1, iv + 1)];
                const Vec3 p3 = LP[lat(iu,     iv + 1)];
                const Vec3 n0 = LN[lat(iu,     iv)];
                const Vec3 n1 = LN[lat(iu + 1, iv)];
                const Vec3 n2 = LN[lat(iu + 1, iv + 1)];
                const Vec3 n3 = LN[lat(iu,     iv + 1)];

                // Inner face first, outer face second
                const uint32_t b1 = static_cast<uint32_t>(lace_dst.vertices.size());
                lace_dst.vertices.push_back({p0, n0 * -1.0f, c0, lace_uv});
                lace_dst.vertices.push_back({p1, n1 * -1.0f, c0, lace_uv});
                lace_dst.vertices.push_back({p2, n2 * -1.0f, c1, lace_uv});
                lace_dst.vertices.push_back({p3, n3 * -1.0f, c1, lace_uv});
                lace_dst.indices.push_back(b1 + 0u); lace_dst.indices.push_back(b1 + 1u); lace_dst.indices.push_back(b1 + 2u);
                lace_dst.indices.push_back(b1 + 0u); lace_dst.indices.push_back(b1 + 2u); lace_dst.indices.push_back(b1 + 3u);

                const uint32_t b0 = static_cast<uint32_t>(lace_dst.vertices.size());
                lace_dst.vertices.push_back({p0, n0, c0, lace_uv});
                lace_dst.vertices.push_back({p1, n1, c0, lace_uv});
                lace_dst.vertices.push_back({p2, n2, c1, lace_uv});
                lace_dst.vertices.push_back({p3, n3, c1, lace_uv});
                lace_dst.indices.push_back(b0 + 0u); lace_dst.indices.push_back(b0 + 2u); lace_dst.indices.push_back(b0 + 1u);
                lace_dst.indices.push_back(b0 + 0u); lace_dst.indices.push_back(b0 + 3u); lace_dst.indices.push_back(b0 + 2u);
            }
        }
    }
}

// =============================================================================
// Layer 2: Original-Style Oversized Slate-Blue Chunky Knit Open-Front Cardigan
//   Manifold open-front topology (7+4+14+4+7 = 36 columns):
//     - Closed continuous dropped shoulders & shawl collar (ZERO shoulder holes!)
//     - Fixed-anchor armholes grafted seamlessly to oversized drooping sleeves
//       extending past the wrists
//     - Open front panels controlled by `cardigan_openness`
//     - Floor-drifting trailing back hem controlled by `cardigan_length`
//     - Strictly clears Layer 1's solved white sleep dress (`DressLayerEnvelope`)
//       AND body/arm/leg SDF collider with zero inter-cloth clipping!
// =============================================================================
struct CardiganMesh {
    static constexpr int kCU = 36;        // Columns: 0=right placket .. 9=R-arm .. 18=back .. 27=L-arm .. 36=left placket
    static constexpr int kCV = 20;        // Vertical rows: 0=closed shawl collar/shoulder .. kCV=trailing hem
    static constexpr int kArmV0 = 2;      // Dropped shoulder armhole top
    static constexpr int kArmV1 = 5;      // Oversized armhole bottom
    static constexpr int kRightArmU0 = 7; // [7..11] centered on +pi/2 (right arm)
    static constexpr int kRightArmU1 = 11;
    static constexpr int kLeftArmU0  = 25;// [25..29] centered on 3*pi/2 (left arm)
    static constexpr int kLeftArmU1  = 29;
    static constexpr int kArmPerim   = 14;// 2*(4+3) perimeter matching torso armhole
    static constexpr int kSleeveRings = 12;

    static constexpr uint32_t kInvalid = 0xFFFFFFFFu;

    std::vector<Vec3> pos{};
    std::vector<Vec3> normals{};
    std::vector<uint32_t> tri_indices{};
    std::vector<float> rib_u{};
    std::vector<uint8_t> tag{}; // 0=body knit, 1=placket/collar/hem/cuff dark rib trim

    std::array<uint32_t, static_cast<std::size_t>((kCV + 1) * (kCU + 1))> body_vid{};
    std::array<std::array<std::array<uint32_t, kArmPerim>, kSleeveRings + 1>, 2> sleeve_vid{};

    [[nodiscard]] static constexpr bool is_armhole_interior_vert(int iu, int iv) noexcept {
        const bool in_v = (iv > kArmV0 && iv < kArmV1);
        const bool in_r = (iu > kRightArmU0 && iu < kRightArmU1);
        const bool in_l = (iu > kLeftArmU0  && iu < kLeftArmU1);
        return in_v && (in_r || in_l);
    }

    [[nodiscard]] static constexpr bool is_armhole_quad(int iu, int iv) noexcept {
        const bool in_v = (iv >= kArmV0 && iv < kArmV1);
        const bool in_r = (iu >= kRightArmU0 && iu < kRightArmU1);
        const bool in_l = (iu >= kLeftArmU0  && iu < kLeftArmU1);
        return in_v && (in_r || in_l);
    }

    [[nodiscard]] uint32_t& bvid(int iu, int iv) noexcept {
        return body_vid[static_cast<std::size_t>(iv * (kCU + 1) + iu)];
    }

    [[nodiscard]] uint32_t bvid(int iu, int iv) const noexcept {
        return body_vid[static_cast<std::size_t>(iv * (kCU + 1) + iu)];
    }

    uint32_t add_vert(Vec3 p, float rib, uint8_t t) {
        const uint32_t id = static_cast<uint32_t>(pos.size());
        pos.push_back(p);
        normals.push_back({0.0f, 0.0f, 1.0f});
        rib_u.push_back(rib);
        tag.push_back(t);
        return id;
    }

    void add_tri(uint32_t a, uint32_t b, uint32_t c) {
        tri_indices.push_back(a);
        tri_indices.push_back(b);
        tri_indices.push_back(c);
    }

    void recompute_smooth_normals() noexcept {
        const std::size_t n = pos.size();
        normals.assign(n, Vec3{0.0f, 0.0f, 0.0f});
        for (std::size_t k = 0; k + 2u < tri_indices.size(); k += 3u) {
            const uint32_t ia = tri_indices[k];
            const uint32_t ib = tri_indices[k + 1u];
            const uint32_t ic = tri_indices[k + 2u];
            if (ia >= n || ib >= n || ic >= n) continue;
            const Vec3 fn = cross(pos[ib] - pos[ia], pos[ic] - pos[ia]);
            normals[ia] = normals[ia] + fn;
            normals[ib] = normals[ib] + fn;
            normals[ic] = normals[ic] + fn;
        }
        for (std::size_t i = 0; i < n; ++i) {
            normals[i] = normalize_safe(normals[i], {0.0f, 0.0f, 1.0f});
        }
    }
};

// Build Layer 2 outer oversized slate-blue cardigan cleanly layered outside Layer 1's solved white sleep dress!
[[nodiscard]] inline CardiganMesh build_layered_cardigan_mesh(
    const bunny_sdf::CharacterGeomParams& gp,
    const std::array<ArmChain, 2>& arms,
    const cloth_drape::CharacterClothCollider& collider,
    const DressLayerEnvelope& dress_env,
    const SlothCustomParams& cp)
{
    CardiganMesh cm{};
    cm.pos.reserve(1150u);
    cm.normals.reserve(1150u);
    cm.tri_indices.reserve(6000u);
    cm.rib_u.reserve(1150u);
    cm.tag.reserve(1150u);
    cm.body_vid.fill(CardiganMesh::kInvalid);

    const float open = clamp_val(cp.cardigan_openness, 0.00f, 1.00f);
    const float cl   = clamp_val(cp.cardigan_length,   0.50f, 1.80f);
    const float sw   = gp.body.shoulder_width_scale;

    const float front_open_top = lerp_f(0.18f, 0.68f, open);
    const float front_open_bot = lerp_f(0.24f, 1.06f, open);
    const float front_drop = clamp_val(0.86f * cl, 0.36f, 1.24f);
    const float back_drop  = clamp_val(1.24f * cl, 0.56f, 1.32f);

    // Fixed angular boundaries anchoring armholes squarely over right (+pi/2) & left (3*pi/2) arms!
    static constexpr float kThR0 = kPi * 0.5f - 0.38f;
    static constexpr float kThR1 = kPi * 0.5f + 0.38f;
    static constexpr float kThL0 = kPi * 1.5f - 0.38f;
    static constexpr float kThL1 = kPi * 1.5f + 0.38f;

    auto eval_col_theta = [&](int iu, float vd) noexcept -> float {
        const float fo = lerp_f(front_open_top, front_open_bot, std::pow(vd, 0.85f));
        // Below the armhole, let the shoulder-seam anchor drift gently if front opens very wide
        const float below_arm = bunny_sdf::smoothstep_f(0.22f, 0.50f, vd);
        const float th_r0 = std::fmax(kThR0, fo + 0.16f * below_arm);
        const float th_l1 = std::fmin(kThL1, kTwoPi - fo - 0.16f * below_arm);

        if (iu <= CardiganMesh::kRightArmU0) {
            const float t = static_cast<float>(iu) / static_cast<float>(CardiganMesh::kRightArmU0);
            return lerp_f(fo, th_r0, t);
        }
        if (iu <= CardiganMesh::kRightArmU1) {
            const float t = static_cast<float>(iu - CardiganMesh::kRightArmU0) /
                            static_cast<float>(CardiganMesh::kRightArmU1 - CardiganMesh::kRightArmU0);
            return lerp_f(th_r0, kThR1, t);
        }
        if (iu <= CardiganMesh::kLeftArmU0) {
            const float t = static_cast<float>(iu - CardiganMesh::kRightArmU1) /
                            static_cast<float>(CardiganMesh::kLeftArmU0 - CardiganMesh::kRightArmU1);
            return lerp_f(kThR1, kThL0, t);
        }
        if (iu <= CardiganMesh::kLeftArmU1) {
            const float t = static_cast<float>(iu - CardiganMesh::kLeftArmU0) /
                            static_cast<float>(CardiganMesh::kLeftArmU1 - CardiganMesh::kLeftArmU0);
            return lerp_f(kThL0, th_l1, t);
        }
        const float t = static_cast<float>(iu - CardiganMesh::kLeftArmU1) /
                        static_cast<float>(CardiganMesh::kCU - CardiganMesh::kLeftArmU1);
        return lerp_f(th_l1, kTwoPi - fo, t);
    };

    // Precompute torso bust/hip reference per column for oversized coat silhouette
    static constexpr float kInterLayerGap = 0.0115f; // >= 11.5 mm crisp clearance outside solved inner white dress!
    const float sx_neck = bunny_sdf::spine_x_for(1.36f, gp);

    // 1. Build closed-shoulder open-front cardigan torso particles
    for (int iv = 0; iv <= CardiganMesh::kCV; ++iv) {
        const float vd = static_cast<float>(iv) / static_cast<float>(CardiganMesh::kCV);
        const float v_yoke = clamp_val(static_cast<float>(iv) / static_cast<float>(CardiganMesh::kArmV1), 0.0f, 1.0f);
        const float v_body = (iv <= CardiganMesh::kArmV1)
            ? 0.0f
            : static_cast<float>(iv - CardiganMesh::kArmV1) /
              static_cast<float>(CardiganMesh::kCV - CardiganMesh::kArmV1);

        for (int iu = 0; iu <= CardiganMesh::kCU; ++iu) {
            if (CardiganMesh::is_armhole_interior_vert(iu, iv)) continue;

            const float th = eval_col_theta(iu, vd);
            const float st = std::sin(th);
            const float ct = std::cos(th);
            const float back_w = 0.5f * (1.0f - ct); // 0=front, 1=back
            const float side_w = std::fabs(st);

            // Top closed shawl-collar / shoulder curve (ZERO shoulder-strap holes!):
            // Hugs high at back neck (~1.384 m), drapes smoothly over collarbones & trapezius (~1.356 m),
            // and opens naturally down the chest plackets!
            const float y_collar = lerp_f(1.348f, 1.384f, back_w) - 0.022f * side_w * (1.0f - 0.35f * back_w);
            const float y_arm_bot = 1.132f;
            const float drop = lerp_f(front_drop, back_drop, back_w);
            const float y_hem = std::fmax(0.018f, 1.345f - drop);

            const float y = (iv <= CardiganMesh::kArmV1)
                ? lerp_f(y_collar, y_arm_bot, v_yoke)
                : lerp_f(y_arm_bot, y_hem, v_body);

            const float sx = bunny_sdf::spine_x_for(y, gp);
            const float sz = bunny_sdf::spine_z_for(y, gp);

            // Generous oversized chunky knit silhouette + trailing floor-drifting back sweep
            const float r_bust = sample_torso_r(th, 1.195f, gp);
            const float r_hip  = sample_torso_r(th, 0.855f, gp);
            const float r_cur  = sample_torso_r(th, y, gp);
            const float r_env  = std::fmax(r_bust, r_hip);

            // Smooth shawl-collar neck radius at iv == 0 blending rapidly into oversized shoulder/torso drape
            const float r_collar_base = std::fmax(
                sample_torso_r(th, y_collar, gp) + 0.016f,
                lerp_f(0.088f, 0.148f * sw, side_w));
            const float oversize = 0.036f
                + 0.092f * std::pow(v_body, 1.18f) * (0.72f + 0.48f * back_w)
                + 0.028f * side_w * (1.0f - 0.35f * v_body);
            const float r_drape = std::fmax(r_env + oversize, r_cur + 0.030f);

            const float yoke_ease = bunny_sdf::smoothstep_f(0.0f, 1.0f, v_yoke);
            float r = lerp_f(r_collar_base, r_drape, yoke_ease);

            // Subtle organic heavy-knit hem wave
            r += 0.0065f * std::sin(th * 5.0f + 0.8f) * v_body;

            // STRICT Layer 1 clearance: stay cleanly outside solved white sleep dress everywhere!
            const float r_dress = dress_env.sample_torso_outer_r(th, y);
            if (r_dress > 0.0f) {
                r = std::fmax(r, r_dress + kInterLayerGap);
            }

            // Extra trailing back sweep for the iconic floor-drifting Sloth coat hem
            const float trail_z = -0.155f * cl * v_body * v_body * back_w;
            Vec3 p{
                (iv == 0 ? sx_neck : sx) + st * r,
                y,
                sz + ct * r + trail_z
            };

            // Final alternating clearance pass: strictly outside BOTH Layer 1 sleep dress AND body collider!
            for (int it = 0; it < 3; ++it) {
                const float sx_p = bunny_sdf::spine_x_for(p.y, gp);
                const float sz_p = bunny_sdf::spine_z_for(p.y, gp);
                const float dx_p = p.x - sx_p;
                const float dz_p = p.z - sz_p;
                const float r_xy = std::sqrt(dx_p * dx_p + dz_p * dz_p);
                if (r_xy > 1e-4f) {
                    const float r_dr = dress_env.sample_torso_outer_r(std::atan2(dx_p, dz_p), p.y);
                    if (r_dr > 0.0f && r_xy < r_dr + kInterLayerGap) {
                        const float push_r = (r_dr + kInterLayerGap) - r_xy;
                        p.x += (dx_p / r_xy) * push_r;
                        p.z += (dz_p / r_xy) * push_r;
                    }
                }
                Vec3 push{}, cn{};
                bool cu = false;
                if (collider.resolve_collision_push(p, 0.0125f, push, cn, cu)) {
                    p = p + push;
                }
            }

            const bool is_trim = (iu <= 1 || iu >= CardiganMesh::kCU - 1 || iv == 0 || iv == CardiganMesh::kCV);
            const float rib = static_cast<float>(iu) / static_cast<float>(CardiganMesh::kCU);
            cm.bvid(iu, iv) = cm.add_vert(p, rib, is_trim ? 1u : 0u);
        }
    }

    // 2. Graft seamless continuous oversized drooping knit sleeves onto BOTH fixed armholes!
    //    side 0 = Left arm (`kLeftArmU0..U1`, `arms[0]`), side 1 = Right arm (`kRightArmU0..U1`, `arms[1]`)
    for (int side = 0; side < 2; ++side) {
        const int u0 = (side == 0) ? CardiganMesh::kLeftArmU0  : CardiganMesh::kRightArmU0;
        const int u1 = (side == 0) ? CardiganMesh::kLeftArmU1  : CardiganMesh::kRightArmU1;
        const int v0 = CardiganMesh::kArmV0;
        const int v1 = CardiganMesh::kArmV1;

        int idx = 0;
        for (int iu = u0; iu < u1; ++iu) cm.sleeve_vid[side][0][idx++] = cm.bvid(iu, v0);
        for (int iv = v0; iv < v1; ++iv) cm.sleeve_vid[side][0][idx++] = cm.bvid(u1, iv);
        for (int iu = u1; iu > u0; --iu) cm.sleeve_vid[side][0][idx++] = cm.bvid(iu, v1);
        for (int iv = v1; iv > v0; --iv) cm.sleeve_vid[side][0][idx++] = cm.bvid(u0, iv);

        const auto& ch = arms[side];
        Vec3 c0{0.0f, 0.0f, 0.0f};
        for (int s = 0; s < CardiganMesh::kArmPerim; ++s) {
            c0 = c0 + cm.pos[cm.sleeve_vid[side][0][s]];
        }
        c0 = c0 * (1.0f / static_cast<float>(CardiganMesh::kArmPerim));

        const Vec3 t0 = normalize_safe(ch.centers[3] - c0, {side == 0 ? -0.45f : 0.45f, -0.89f, 0.0f});
        const Vec3 fu0 = normalize_safe(ch.fu[2] - t0 * dot(ch.fu[2], t0), ch.fu[2]);
        const Vec3 fv0 = normalize_safe(cross(t0, fu0), ch.fv[2]);

        std::array<float, CardiganMesh::kArmPerim> seg_ang{};
        for (int s = 0; s < CardiganMesh::kArmPerim; ++s) {
            Vec3 rel = cm.pos[cm.sleeve_vid[side][0][s]] - c0;
            rel = rel - t0 * dot(rel, t0);
            seg_ang[s] = std::atan2(dot(rel, fv0), dot(rel, fu0));
        }

        const Vec3 end_dir = normalize_safe(
            ch.centers[ArmChain::kRings] - ch.centers[ArmChain::kRings - 3],
            {0.0f, -0.92f, 0.38f});
        const float cuff_overhang = 0.095f; // Iconic extra-long drooping cuffs swallowing past wrists!

        for (int r = 1; r <= CardiganMesh::kSleeveRings; ++r) {
            const float rt = static_cast<float>(r) / static_cast<float>(CardiganMesh::kSleeveRings);
            const float u_total = lerp_f(0.11f, 1.25f, rt);
            Vec3 center{};
            Vec3 fu{}, fv{};
            float arm_r = 0.020f;
            if (u_total <= 1.0f) {
                const float rf = u_total * static_cast<float>(ArmChain::kRings);
                const int r_lo = std::min(ArmChain::kRings - 1, static_cast<int>(std::floor(rf)));
                const float frac = rf - static_cast<float>(r_lo);
                center = lerp_v3(ch.centers[r_lo], ch.centers[r_lo + 1], frac);
                arm_r  = lerp_f(ch.rads[r_lo], ch.rads[r_lo + 1], frac);
                fu     = normalize_safe(lerp_v3(ch.fu[r_lo], ch.fu[r_lo + 1], frac), ch.fu[r_lo]);
                fv     = normalize_safe(lerp_v3(ch.fv[r_lo], ch.fv[r_lo + 1], frac), ch.fv[r_lo]);
            } else {
                const float extra = (u_total - 1.0f) / 0.25f;
                center = ch.centers[ArmChain::kRings] + end_dir * (cuff_overhang * extra);
                arm_r  = ch.rads[ArmChain::kRings] * lerp_f(1.0f, 0.86f, extra);
                fu     = ch.fu[ArmChain::kRings];
                fv     = ch.fv[ArmChain::kRings];
            }

            // Generous chunky drooping sleeve profile; strictly clears Layer 1's short sleeves!
            const float baggy_add = lerp_f(0.042f, 0.056f, std::sin(rt * kPi * 0.82f));
            const float cuff_taper = (r >= CardiganMesh::kSleeveRings - 1) ? 0.90f : 1.0f;
            float sr = (arm_r + baggy_add) * cuff_taper;
            const float dress_arm_r = dress_env.sample_arm_outer_r(side, u_total);
            if (dress_arm_r > 0.0f) {
                sr = std::fmax(sr, dress_arm_r + kInterLayerGap);
            }
            sr = std::fmax(sr, arm_r + 0.022f);

            // Slight natural gravity sag on underside of drooping forearm sleeve
            const Vec3 sag{0.0f, -0.008f * std::sin(rt * kPi), 0.0f};

            for (int s = 0; s < CardiganMesh::kArmPerim; ++s) {
                const float ang = seg_ang[s];
                const Vec3 nrm = normalize_safe(fu * std::cos(ang) + fv * std::sin(ang), fu);
                Vec3 p = center + sag + nrm * sr;

                // Ensure ALL sleeve rings (including drooping cuffs!) stay strictly clear of BOTH dress & body!
                for (int it = 0; it < 3; ++it) {
                    const float sx_s = bunny_sdf::spine_x_for(p.y, gp);
                    const float sz_s = bunny_sdf::spine_z_for(p.y, gp);
                    const float dx_s = p.x - sx_s;
                    const float dz_s = p.z - sz_s;
                    const float r_xy = std::sqrt(dx_s * dx_s + dz_s * dz_s);
                    if (r_xy > 1e-4f) {
                        const float th_s = std::atan2(dx_s, dz_s);
                        const float r_dr = dress_env.sample_torso_outer_r(th_s, p.y);
                        if (r_dr > 0.0f && r_xy < r_dr + kInterLayerGap) {
                            const float push_r = (r_dr + kInterLayerGap) - r_xy;
                            p.x += (dx_s / r_xy) * push_r;
                            p.z += (dz_s / r_xy) * push_r;
                        }
                    }
                    Vec3 push{}, cn{};
                    bool cu = false;
                    if (collider.resolve_collision_push(p, 0.0115f, push, cn, cu)) {
                        p = p + push;
                    }
                }

                const bool is_cuff = (r >= CardiganMesh::kSleeveRings - 1);
                const float rib = static_cast<float>(s) / static_cast<float>(CardiganMesh::kArmPerim);
                cm.sleeve_vid[side][r][s] = cm.add_vert(p, rib, is_cuff ? 1u : 0u);
            }
        }
    }

    // 3. Emit outward CCW triangles for cardigan torso & both continuous sleeves
    for (int iv = 0; iv < CardiganMesh::kCV; ++iv) {
        for (int iu = 0; iu < CardiganMesh::kCU; ++iu) {
            if (CardiganMesh::is_armhole_quad(iu, iv)) continue;
            const uint32_t a = cm.bvid(iu,     iv);
            const uint32_t b = cm.bvid(iu + 1, iv);
            const uint32_t c = cm.bvid(iu,     iv + 1);
            const uint32_t d = cm.bvid(iu + 1, iv + 1);
            if (a == CardiganMesh::kInvalid || b == CardiganMesh::kInvalid ||
                c == CardiganMesh::kInvalid || d == CardiganMesh::kInvalid) continue;
            cm.add_tri(a, c, d);
            cm.add_tri(a, d, b);
        }
    }
    for (int side = 0; side < 2; ++side) {
        for (int r = 0; r < CardiganMesh::kSleeveRings; ++r) {
            for (int s = 0; s < CardiganMesh::kArmPerim; ++s) {
                const int sn = (s + 1) % CardiganMesh::kArmPerim;
                const uint32_t a = cm.sleeve_vid[side][r][s];
                const uint32_t b = cm.sleeve_vid[side][r][sn];
                const uint32_t c = cm.sleeve_vid[side][r + 1][s];
                const uint32_t d = cm.sleeve_vid[side][r + 1][sn];
                cm.add_tri(a, c, d);
                cm.add_tri(a, d, b);
            }
        }
    }

    // 4. Gentle 2-pass shoulder/armhole fairing + final strict inter-layer clearance enforcement
    {
        const std::size_t n = cm.pos.size();
        std::vector<Vec3> acc(n);
        std::vector<uint32_t> cnt(n);
        for (int pass = 0; pass < 2; ++pass) {
            acc.assign(n, Vec3{0.0f, 0.0f, 0.0f});
            cnt.assign(n, 0u);
            for (std::size_t k = 0; k + 2u < cm.tri_indices.size(); k += 3u) {
                const uint32_t ia = cm.tri_indices[k];
                const uint32_t ib = cm.tri_indices[k + 1u];
                const uint32_t ic = cm.tri_indices[k + 2u];
                acc[ia] = acc[ia] + cm.pos[ib] + cm.pos[ic]; cnt[ia] += 2u;
                acc[ib] = acc[ib] + cm.pos[ia] + cm.pos[ic]; cnt[ib] += 2u;
                acc[ic] = acc[ic] + cm.pos[ia] + cm.pos[ib]; cnt[ic] += 2u;
            }
            for (std::size_t i = 0; i < n; ++i) {
                if (cnt[i] == 0u || cm.tag[i] != 0u) continue; // Keep crisp collar/placket/hem/cuff borders!
                const Vec3 avg = acc[i] * (1.0f / static_cast<float>(cnt[i]));
                Vec3 p = lerp_v3(cm.pos[i], avg, 0.24f);
                // Re-enforce strict clearance outside Layer 1 sleep dress AND body collider!
                for (int it = 0; it < 2; ++it) {
                    const float sx = bunny_sdf::spine_x_for(p.y, gp);
                    const float sz = bunny_sdf::spine_z_for(p.y, gp);
                    const float dx = p.x - sx, dz = p.z - sz;
                    const float r_xy = std::sqrt(dx * dx + dz * dz);
                    if (r_xy > 1e-4f) {
                        const float th = std::atan2(dx, dz);
                        const float r_dr = dress_env.sample_torso_outer_r(th, p.y);
                        if (r_dr > 0.0f && r_xy < r_dr + kInterLayerGap) {
                            const float push_r = (r_dr + kInterLayerGap) - r_xy;
                            p.x += (dx / r_xy) * push_r;
                            p.z += (dz / r_xy) * push_r;
                        }
                    }
                    Vec3 push{}, cn{};
                    bool cu = false;
                    if (collider.resolve_collision_push(p, 0.0115f, push, cn, cu)) {
                        p = p + push;
                    }
                }
                cm.pos[i] = p;
            }
        }
    }

    cm.recompute_smooth_normals();
    return cm;
}

// Emit Layer 2 outer oversized slate-blue chunky knit cardigan + rolled trims + dark placket buttons!
//   - When `!cardigan_visible || cardigan_alpha <= 0.02`: emits strictly ZERO geometry.
//   - When `cardigan_alpha >= 0.98`: opaque pass (`m`, CHANNEL F1 matte chunky knit).
//   - When `0.02 < cardigan_alpha < 0.98`: translucent pass (`sheer`, CHANNEL F2),
//     emitted strictly AFTER Layer 1's translucent white sleep dress!
inline void emit_layered_outer_cardigan(
    MeshData& m, MeshData& sheer,
    const CardiganMesh& cm,
    const SlothCustomParams& cp)
{
    const float ca = clamp_val(cp.cardigan_alpha, 0.00f, 1.00f);
    if (!cp.cardigan_visible || ca <= 0.02f) return;

    const bool is_opaque = (ca >= 0.98f);
    MeshData& dst = is_opaque ? m : sheer;
    const float out_a = is_opaque ? 1.0f : ca;
    const Vec2 knit_uv  = is_opaque ? Vec2{kChSatin, 0.16f} : Vec2{kChTulle, 0.20f};
    const Vec2 inner_uv = is_opaque ? Vec2{kChSatin, 0.08f} : Vec2{kChTulle, 0.12f};
    const std::size_t np = cm.pos.size();

    // 1. Inner dark knit lining FIRST (-2.4 mm -> still >= +7.5 mm outside inner white dress!)
    {
        const uint32_t inner_base = static_cast<uint32_t>(dst.vertices.size());
        dst.vertices.reserve(dst.vertices.size() + np * 2u);
        const Vec4 inner_col{kCardiganInner.x, kCardiganInner.y, kCardiganInner.z, is_opaque ? 1.0f : (out_a * 0.78f)};
        for (std::size_t i = 0; i < np; ++i) {
            const Vec3 n = cm.normals[i];
            const Vec3 p_in = cm.pos[i] - n * 0.0024f;
            dst.vertices.push_back({p_in, n * -1.0f, inner_col, inner_uv});
        }
        dst.indices.reserve(dst.indices.size() + cm.tri_indices.size() * 2u);
        for (std::size_t k = 0; k + 2u < cm.tri_indices.size(); k += 3u) {
            dst.indices.push_back(inner_base + cm.tri_indices[k]);
            dst.indices.push_back(inner_base + cm.tri_indices[k + 2u]);
            dst.indices.push_back(inner_base + cm.tri_indices[k + 1u]);
        }
    }

    // 2. Outer chunky cable-knit surface (+2.6 mm + bold vertical cable-knit rib relief!)
    {
        const uint32_t outer_base = static_cast<uint32_t>(dst.vertices.size());
        for (std::size_t i = 0; i < np; ++i) {
            const Vec3 n = cm.normals[i];
            const float rib_wave = std::cos(cm.rib_u[i] * kTwoPi * 16.0f);
            const float rib_relief = (cm.tag[i] != 0u) ? (0.0012f * rib_wave) : (0.0022f * rib_wave);
            const Vec3 p_out = cm.pos[i] + n * (0.0026f + rib_relief);
            Vec4 col = (cm.tag[i] != 0u)
                ? mix_v4(kCardiganPlacket, kCardiganTrough, 0.45f + 0.45f * rib_wave)
                : ((rib_wave >= 0.0f)
                    ? mix_v4(kCardiganBase, kCardiganRibHi, rib_wave * 0.80f)
                    : mix_v4(kCardiganBase, kCardiganTrough, (-rib_wave) * 0.72f));
            col.w = out_a;
            dst.vertices.push_back({p_out, n, col, knit_uv});
        }
        for (uint32_t idx : cm.tri_indices) {
            dst.indices.push_back(outer_base + idx);
        }
    }

    // 3. Sculpted Chunky Rolled-Rib Trims along Front Plackets, Shawl Collar, Trailing Hem & Drooping Cuffs!
    const Vec4 trim_col{kCardiganPlacket.x, kCardiganPlacket.y, kCardiganPlacket.z, out_a};
    auto emit_open_rib = [&](const std::vector<Vec3>& pts, float rad) {
        if (pts.size() < 3u) return;
        append_tube(dst, pts, std::vector<float>(pts.size(), rad), 8, trim_col, trim_col, knit_uv, true, true);
    };
    auto emit_closed_rib = [&](const std::vector<Vec3>& loop, float rad) {
        if (loop.size() < 4u) return;
        std::vector<Vec3> closed = loop;
        closed.push_back(loop.front());
        append_tube(dst, closed, std::vector<float>(closed.size(), rad), 8, trim_col, trim_col, knit_uv, false, false);
    };

    // Continuous U-shaped rolled shawl-collar & front placket border:
    //   Right hem -> up right front placket -> around back neck collar -> down left front placket -> Left hem!
    {
        std::vector<Vec3> border;
        border.reserve(static_cast<std::size_t>(CardiganMesh::kCV * 2 + CardiganMesh::kCU + 3));
        for (int iv = CardiganMesh::kCV; iv >= 1; --iv) {
            const uint32_t vid = cm.bvid(0, iv);
            border.push_back(cm.pos[vid] + cm.normals[vid] * 0.0014f);
        }
        for (int iu = 0; iu <= CardiganMesh::kCU; ++iu) {
            const uint32_t vid = cm.bvid(iu, 0);
            border.push_back(cm.pos[vid] + cm.normals[vid] * 0.0018f);
        }
        for (int iv = 1; iv <= CardiganMesh::kCV; ++iv) {
            const uint32_t vid = cm.bvid(CardiganMesh::kCU, iv);
            border.push_back(cm.pos[vid] + cm.normals[vid] * 0.0014f);
        }
        emit_open_rib(border, 0.0080f);
    }
    // Bottom trailing hem rib band
    {
        std::vector<Vec3> hem;
        hem.reserve(static_cast<std::size_t>(CardiganMesh::kCU + 1));
        for (int iu = 0; iu <= CardiganMesh::kCU; ++iu) {
            hem.push_back(cm.pos[cm.bvid(iu, CardiganMesh::kCV)]);
        }
        emit_open_rib(hem, 0.0068f);
    }
    // Both drooping sleeve cuffs
    for (int side = 0; side < 2; ++side) {
        std::vector<Vec3> cuff;
        cuff.reserve(CardiganMesh::kArmPerim);
        for (int s = 0; s < CardiganMesh::kArmPerim; ++s) {
            cuff.push_back(cm.pos[cm.sleeve_vid[side][CardiganMesh::kSleeveRings][s]]);
        }
        emit_closed_rib(cuff, 0.0072f);
    }

    // 4. Large Dark Cozy Cardigan Buttons along Right Front Placket (oriented along exact placket normal!)
    {
        const std::size_t sb0 = dst.vertices.size();
        const Vec4 bcol{kButtonDark.x, kButtonDark.y, kButtonDark.z, out_a};
        for (int bi = 0; bi < 4; ++bi) {
            const int iv = 4 + bi * 3;
            if (iv >= CardiganMesh::kCV) break;
            const uint32_t vid = cm.bvid(1, iv);
            if (vid == CardiganMesh::kInvalid) continue;
            const Vec3 bn = cm.normals[vid];
            const Vec3 bp = cm.pos[vid] + bn * 0.0082f;
            dst.add_ellipsoid(bp, {0.0135f, 0.0135f, 0.0065f}, 5, 8, bcol);
        }
        if (is_opaque) {
            bunny_sdf::tag_accessory_range(dst, sb0, 0.42f);
        } else {
            for (std::size_t i = sb0; i < dst.vertices.size(); ++i) {
                dst.vertices[i].uv = {kChTulle, 0.30f};
            }
        }
    }
}

// Helper: emit crisp 3D 7-segment digital clock digit (`0` or `4`) in `CHANNEL F2`!
inline void append_seven_seg_digit(
    MeshData& sheer, Vec3 origin, float scale, int digit, Vec4 col)
{
    const uint8_t mask = (digit == 0) ? 0x77u : 0x2Eu; // 0 = 0,1,2,4,5,6; 4 = 1,2,3,5
    const float w = 0.028f * scale;
    const float h = 0.032f * scale;
    const float r = 0.0042f * std::sqrt(scale);
    struct Seg { Vec3 a, b; };
    const Seg segs[7] = {
        {{-w,  h * 2.0f, 0.0f}, { w,  h * 2.0f, 0.0f}},
        {{-w,  h * 2.0f, 0.0f}, {-w,  0.0f,     0.0f}},
        {{ w,  h * 2.0f, 0.0f}, { w,  0.0f,     0.0f}},
        {{-w,  0.0f,     0.0f}, { w,  0.0f,     0.0f}},
        {{-w,  0.0f,     0.0f}, {-w, -h * 2.0f, 0.0f}},
        {{ w,  0.0f,     0.0f}, { w, -h * 2.0f, 0.0f}},
        {{-w, -h * 2.0f, 0.0f}, { w, -h * 2.0f, 0.0f}}
    };
    for (int s = 0; s < 7; ++s) {
        if ((mask & (1u << s)) == 0u) continue;
        append_tube(sheer, {origin + segs[s].a, origin + segs[s].b}, {r, r}, 5, col, col, {kChTulle, 0.98f});
    }
}

// Helper: emit a soft, gently curved translucent feather plume (curved stem + feathery tapered vane!)
inline void append_soft_feather_plume(
    MeshData& sheer, Vec3 center, Vec3 up_axis, Vec3 right_axis,
    float full_len, float half_w, float curve_amt, float seed_phase)
{
    const Vec3 ua = normalize_safe(up_axis, {0.0f, 1.0f, 0.0f});
    const Vec3 ra = normalize_safe(right_axis - ua * dot(right_axis, ua), {1.0f, 0.0f, 0.0f});
    const Vec3 fa = normalize_safe(cross(ra, ua), {0.0f, 0.0f, 1.0f});

    static constexpr int kSegs = 8;
    std::vector<Vec3> spine;
    std::vector<float> qrad;
    spine.reserve(kSegs + 2);
    qrad.reserve(kSegs + 2);

    const Vec3 stalk_base = center - ua * (full_len * 0.62f) + fa * (curve_amt * 0.35f);
    spine.push_back(stalk_base);
    qrad.push_back(0.0014f);

    std::array<Vec3, kSegs + 1> vane_c{};
    std::array<Vec3, kSegs + 1> vane_l{};
    std::array<Vec3, kSegs + 1> vane_r{};
    std::array<Vec3, kSegs + 1> vane_n{};

    for (int i = 0; i <= kSegs; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSegs);
        const float along = lerp_f(-0.46f, 0.54f, t) * full_len;
        const float arch_f = curve_amt * (t * t - 0.32f * t);
        const float sway_r = (0.14f * half_w) * std::sin(t * kPi + seed_phase);
        const Vec3 c = center + ua * along + fa * arch_f + ra * sway_r;
        spine.push_back(c);
        qrad.push_back(lerp_f(0.0012f, 0.00035f, t));

        const float env = std::sin(std::pow(t, 0.72f) * kPi);
        const float notch_l = 1.0f - 0.16f * std::pow(std::fmax(0.0f, std::sin(t * kPi * 3.0f + 0.6f)), 6.0f);
        const float notch_r = 1.0f - 0.16f * std::pow(std::fmax(0.0f, std::sin(t * kPi * 3.0f + 2.1f)), 6.0f);
        const float wl = half_w * env * notch_l;
        const float wr = half_w * env * notch_r;
        const float cup_f = -0.22f * half_w * env;
        vane_c[i] = c;
        vane_l[i] = c - ra * wl + fa * cup_f - ua * (0.10f * wl);
        vane_r[i] = c + ra * wr + fa * cup_f - ua * (0.10f * wr);
        vane_n[i] = normalize_safe(fa - ua * (2.0f * curve_amt * t / std::fmax(full_len, 0.01f)), fa);
    }

    append_tube(sheer, spine, qrad, 5, kFeatherCore, kFeatherEdge, {kChTulle, 0.78f}, true, true);

    const Vec2 uv{kChTulle, 0.66f};
    auto emit_strip = [&](const std::array<Vec3, kSegs + 1>& outer_side, bool flip_side) {
        for (int i = 0; i < kSegs; ++i) {
            const float t0 = static_cast<float>(i) / static_cast<float>(kSegs);
            const float t1 = static_cast<float>(i + 1) / static_cast<float>(kSegs);
            const Vec4 cc0{kFeatherCore.x, kFeatherCore.y, kFeatherCore.z, kFeatherCore.w * lerp_f(0.95f, 0.55f, t0)};
            const Vec4 cc1{kFeatherCore.x, kFeatherCore.y, kFeatherCore.z, kFeatherCore.w * lerp_f(0.95f, 0.55f, t1)};
            const Vec4 ce0{kFeatherEdge.x, kFeatherEdge.y, kFeatherEdge.z, kFeatherEdge.w * lerp_f(1.00f, 0.45f, t0)};
            const Vec4 ce1{kFeatherEdge.x, kFeatherEdge.y, kFeatherEdge.z, kFeatherEdge.w * lerp_f(1.00f, 0.45f, t1)};

            const Vec3 p0 = vane_c[i],     p1 = outer_side[i];
            const Vec3 p2 = outer_side[i + 1], p3 = vane_c[i + 1];
            const Vec3 n0 = vane_n[i], n1 = vane_n[i + 1];

            for (int face = 0; face < 2; ++face) {
                const float ns = (face == 0) ? 1.0f : -1.0f;
                const uint32_t b = static_cast<uint32_t>(sheer.vertices.size());
                sheer.vertices.push_back({p0, n0 * ns, cc0, uv});
                sheer.vertices.push_back({p1, n0 * ns, ce0, uv});
                sheer.vertices.push_back({p2, n1 * ns, ce1, uv});
                sheer.vertices.push_back({p3, n1 * ns, cc1, uv});
                const bool rev = ((face == 1) != flip_side);
                if (!rev) {
                    sheer.indices.push_back(b + 0u); sheer.indices.push_back(b + 1u); sheer.indices.push_back(b + 2u);
                    sheer.indices.push_back(b + 0u); sheer.indices.push_back(b + 2u); sheer.indices.push_back(b + 3u);
                } else {
                    sheer.indices.push_back(b + 0u); sheer.indices.push_back(b + 2u); sheer.indices.push_back(b + 1u);
                    sheer.indices.push_back(b + 0u); sheer.indices.push_back(b + 3u); sheer.indices.push_back(b + 2u);
                }
            }
        }
    };
    emit_strip(vane_l, true);
    emit_strip(vane_r, false);
}

// 2. Head + Tousled Slate-Blue Hair Obscuring One Eye + Clean `04:44` Clock Halo + Soft Curved Feathers!
inline void append_head_hair_clock_and_feathers(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const SlothCustomParams& cp, bunny_head::AnimeFaceVariant fv)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    bunny_head::append_sculpted_anime_head(m, head_c, face_recipe(fv));
    append_hair_crown_dome(m, head_c, kHairRoot, kHairTip, 0.114f, 0.114f, 0.118f);

    // Messy tousled dark slate-blue bangs (extra-long asymmetric veil partially obscuring right eye!)
    struct Bang { Vec3 p0, p1, p2, p3; float wr, wm, wt, th; };
    const Bang bangs[10] = {
        {{-0.014f, 1.662f, 0.036f}, {-0.032f, 1.640f, 0.100f}, {-0.044f, 1.576f, 0.116f}, {-0.046f, 1.498f, 0.110f}, 0.022f, 0.020f, 0.0028f, 0.0056f},
        {{-0.042f, 1.658f, 0.030f}, {-0.062f, 1.630f, 0.094f}, {-0.068f, 1.564f, 0.110f}, {-0.056f, 1.488f, 0.105f}, 0.022f, 0.020f, 0.0028f, 0.0056f},
        {{ 0.008f, 1.662f, 0.036f}, { 0.014f, 1.644f, 0.098f}, { 0.008f, 1.590f, 0.116f}, {-0.006f, 1.540f, 0.112f}, 0.016f, 0.014f, 0.0020f, 0.0048f},
        {{ 0.034f, 1.656f, 0.030f}, { 0.052f, 1.634f, 0.090f}, { 0.056f, 1.584f, 0.108f}, { 0.046f, 1.536f, 0.104f}, 0.018f, 0.016f, 0.0022f, 0.0052f},
        {{-0.072f, 1.640f, 0.018f}, {-0.098f, 1.592f, 0.068f}, {-0.104f, 1.495f, 0.084f}, {-0.092f, 1.370f, 0.078f}, 0.024f, 0.022f, 0.0032f, 0.0060f},
        {{ 0.072f, 1.640f, 0.018f}, { 0.098f, 1.592f, 0.068f}, { 0.104f, 1.495f, 0.084f}, { 0.092f, 1.370f, 0.078f}, 0.024f, 0.022f, 0.0032f, 0.0060f},
        {{-0.088f, 1.615f, 0.002f}, {-0.122f, 1.500f, 0.045f}, {-0.118f, 1.310f, 0.058f}, {-0.104f, 1.135f, 0.052f}, 0.024f, 0.022f, 0.0032f, 0.0062f},
        {{ 0.088f, 1.615f, 0.002f}, { 0.122f, 1.500f, 0.045f}, { 0.118f, 1.310f, 0.058f}, { 0.104f, 1.135f, 0.052f}, 0.024f, 0.022f, 0.0032f, 0.0062f},
        // Bedhead wispy ahoge loops on crown (peak y <= 1.716 m)
        {{ 0.004f, 1.668f, 0.010f}, { 0.032f, 1.716f, -0.004f}, { 0.068f, 1.704f, -0.022f}, { 0.086f, 1.668f, -0.032f}, 0.010f, 0.008f, 0.0014f, 0.0038f},
        {{-0.012f, 1.666f, 0.005f}, {-0.040f, 1.708f, -0.010f}, {-0.074f, 1.692f, -0.026f}, {-0.088f, 1.660f, -0.036f}, 0.009f, 0.007f, 0.0012f, 0.0036f}
    };
    for (const auto& b : bangs) {
        const Vec3 out_h = normalize_safe({b.p2.x * 1.4f, 0.25f, 1.0f}, {0.0f, 0.0f, 1.0f});
        const bool bt = (fv == bunny_head::AnimeFaceVariant::NextGenAnime) && (std::fabs(b.p2.x) < 0.085f);
        bunny_head::add_hair_ribbon(m,
            {hx + b.p0.x, b.p0.y, hz + b.p0.z}, {hx + b.p1.x, b.p1.y, hz + b.p1.z},
            {hx + b.p2.x, b.p2.y, hz + b.p2.z}, {hx + b.p3.x, b.p3.y, hz + b.p3.z},
            out_h, b.wr, b.wm, b.wt, b.th, 10, kHairRoot, kHairTip, bt);
    }
    // Tousled long slate-blue rear hair (draped cleanly behind both dress & oversized cardigan back!)
    const float card_back_pad = (cp.cardigan_visible && cp.cardigan_alpha > 0.02f) ? -0.032f : 0.0f;
    for (int sidx = -3; sidx <= 3; ++sidx) {
        const float fx = static_cast<float>(sidx) * 0.034f;
        const float sway = 0.022f * std::sin(static_cast<float>(sidx) * 1.7f);
        const float z_back = -0.118f - 0.016f * std::fabs(static_cast<float>(sidx)) + card_back_pad;
        bunny_head::add_hair_ribbon(m,
            {hx + fx * 0.72f, 1.585f, hz - 0.088f},
            {hx + fx * 1.22f + sway, 1.350f, hz + z_back - 0.070f},
            {hx + fx * 1.44f - sway, 1.020f, hz + z_back - 0.098f},
            {hx + fx * 1.50f + sway, 0.735f + 0.03f * static_cast<float>(std::abs(sidx)), hz + z_back - 0.082f},
            normalize_safe({fx * 1.4f, 0.08f, -1.0f}, {0.0f, 0.0f, -1.0f}),
            0.030f, 0.034f, 0.006f, 0.0080f, 16, kHairRoot, kHairTip);
    }

    // 2b. Glowing Crimson `04:44` 7-Segment Digital Clock Halo (strictly ABOVE hair ahoge at all scales!)
    const float chs = clamp_val(cp.clock_halo_scale, 0.0f, 2.20f);
    if (chs > 0.03f) {
        const float outer_r = 0.220f * chs;
        const float inner_r = 0.186f * chs;
        const Vec3 cc{hx, 1.765f + outer_r + 0.012f, hz - 0.095f - 0.015f * chs};
        const Vec3 halo_ax = normalize_safe({0.0f, 0.14f, 0.99f}, {0.0f, 0.0f, 1.0f});
        const Vec3 u1{1.0f, 0.0f, 0.0f};
        const Vec3 u2 = normalize_safe(cross(halo_ax, u1), {0.0f, 1.0f, 0.0f});

        append_ring(sheer, cc, halo_ax, outer_r, 0.0056f * std::sqrt(chs), 40, 6, kClockHalo, {kChTulle, 0.98f});
        append_ring(sheer, cc, halo_ax, inner_r, 0.0030f * std::sqrt(chs), 36, 5, kClockRed,  {kChTulle, 0.98f});

        const float tick_r0 = inner_r + 0.005f * chs;
        const float tick_r1 = outer_r - 0.005f * chs;
        const float tick_rad = 0.0028f * std::sqrt(chs);
        for (int ti = 0; ti < 12; ++ti) {
            const float a = kTwoPi * (static_cast<float>(ti) / 12.0f);
            const Vec3 rad_dir = u1 * std::cos(a) + u2 * std::sin(a);
            append_tube(sheer, {cc + rad_dir * tick_r0, cc + rad_dir * tick_r1}, {tick_rad, tick_rad}, 4,
                        kClockRed, kClockHalo, {kChTulle, 0.98f});
        }

        const float dx = 0.074f * chs;
        const float ds = chs * 0.84f;
        append_seven_seg_digit(sheer, cc + Vec3{-dx * 1.62f, 0.0f, 0.014f}, ds, 0, kClockRed);
        append_seven_seg_digit(sheer, cc + Vec3{-dx * 0.62f, 0.0f, 0.014f}, ds, 4, kClockRed);
        const std::size_t scol = sheer.vertices.size();
        const float cr = 0.0078f * std::sqrt(chs);
        sheer.add_ellipsoid(cc + Vec3{0.0f,  0.022f * chs, 0.014f}, {cr, cr, cr}, 4, 6, kClockRed);
        sheer.add_ellipsoid(cc + Vec3{0.0f, -0.022f * chs, 0.014f}, {cr, cr, cr}, 4, 6, kClockRed);
        for (std::size_t i = scol; i < sheer.vertices.size(); ++i) sheer.vertices[i].uv = {kChTulle, 0.98f};
        append_seven_seg_digit(sheer, cc + Vec3{ dx * 0.62f, 0.0f, 0.014f}, ds, 4, kClockRed);
        append_seven_seg_digit(sheer, cc + Vec3{ dx * 1.62f, 0.0f, 0.014f}, ds, 4, kClockRed);
    }

    // 2c. Soft, Gently Curved Translucent White Pillow Feathers (`feather_density`)!
    const float fd = clamp_val(cp.feather_density, 0.0f, 2.00f);
    const int n_feathers = static_cast<int>(std::lround(11.0f * fd));
    for (int fi = 0; fi < n_feathers; ++fi) {
        const float u = static_cast<float>(fi) / static_cast<float>(std::max(1, n_feathers));
        const float a = u * kTwoPi * 2.35f + 0.45f;
        const float r = 0.34f + 0.16f * std::fmod(static_cast<float>(fi) * 0.41f, 1.0f);
        const float y = 0.22f + 1.32f * u;
        const Vec3 fc{std::sin(a) * r, y, std::cos(a) * r};
        const Vec3 ua = normalize_safe({std::cos(a) * 0.58f, 0.78f, std::sin(a) * 0.46f}, {0.0f, 1.0f, 0.0f});
        const Vec3 ra = normalize_safe({std::sin(a), -0.22f, -std::cos(a)}, {1.0f, 0.0f, 0.0f});
        const float flen = 0.082f + 0.028f * static_cast<float>(fi % 3);
        const float fwid = flen * 0.22f;
        const float fcurve = flen * (0.16f + 0.06f * static_cast<float>((fi + 1) % 3));
        append_soft_feather_plume(sheer, fc, ua, ra, flen, fwid, fcurve, static_cast<float>(fi) * 1.15f);
    }
}

} // namespace detail

[[nodiscard]] inline MeshData build_sin_sloth_mian(const CharacterBuildContext& ctx) {
    using namespace detail;
    bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    if (!ctx.geom) {
        gp.body.spine_sway_x = 0.0f;
        gp.body.spine_sway_z = 0.0f;
    }
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    SlothCustomParams cp{};
    cp.collar_width      = ctx.custom_param("collar_width",      0.55f);
    cp.collar_depth      = ctx.custom_param("collar_depth",      0.45f);
    cp.shoulder_slip     = ctx.custom_param("shoulder_slip",     0.00f);
    cp.dress_looseness   = ctx.custom_param("dress_looseness",   0.60f);
    cp.dress_length      = ctx.custom_param("dress_length",      0.78f);
    cp.sleep_dress_alpha = ctx.custom_param("sleep_dress_alpha", 0.86f);
    cp.gravity_drape     = ctx.custom_param("gravity_drape",     1.00f);

    cp.cardigan_visible  = ctx.custom_bool ("cardigan_visible",  true);
    cp.cardigan_alpha    = ctx.custom_param("cardigan_alpha",    1.00f);
    cp.cardigan_openness = ctx.custom_param("cardigan_openness", 0.55f);
    cp.cardigan_length   = ctx.custom_param("cardigan_length",   1.00f);

    cp.clock_halo_scale  = ctx.custom_param("clock_halo_scale",  1.00f);
    cp.feather_density   = ctx.custom_param("feather_density",   1.00f);
    cp.hover_height      = ctx.custom_param("hover_height",      0.055f);

    const MeshData base = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    MeshData m = base;
    (void)prepare_ghost_base_body(m, kSkin, true);

    const ArmSpec aspec = make_sloth_arm_spec();
    const auto arms = append_curved_arms_and_hands(m, gp, kSkin, aspec);

    // Solve Layer 1 (White Round-Neck Sleep Dress via CPU XPBD gravity + SDF solver)
    cloth_drape::ClothMeshSim dress_sim{};
    SleepDressTopology dress_topo{};
    cloth_drape::CharacterClothCollider collider{};
    const bool dress_visible = (cp.sleep_dress_alpha > 0.02f);
    if (dress_visible) {
        (void)solve_sloth_sleep_dress_cloth(gp, arms, cp, dress_sim, dress_topo, collider, false);
    } else {
        collider = build_sloth_cloth_collider(gp, arms);
    }

    // Build exact outer radial envelope of Layer 1 so Layer 2 clears it with zero inter-cloth clipping!
    const DressLayerEnvelope dress_env =
        DressLayerEnvelope::build(dress_sim, dress_topo, gp, arms, dress_visible);

    MeshData sheer{};

    // STRICT Draw Order:
    //   1. Layer 1 (Inner White Sleep Dress) -> opaque `m` (>=0.98) OR translucent `sheer` (<0.98) FIRST
    if (dress_visible) {
        emit_physics_draped_sleep_dress(m, sheer, dress_sim, dress_topo, collider, cp);
    }

    //   2. Layer 2 (Outer Slate-Blue Knit Cardigan) -> opaque `m` (>=0.98) OR translucent `sheer` (<0.98) SECOND
    if (cp.cardigan_visible && cp.cardigan_alpha > 0.02f) {
        const CardiganMesh cm = build_layered_cardigan_mesh(gp, arms, collider, dress_env, cp);
        emit_layered_outer_cardigan(m, sheer, cm, cp);
    }

    append_bare_hover_feet(m, gp, kSkin, {0.84f, 0.76f, 0.82f, 1.0f});

    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
        bunny_sdf::apply_vertical_rig_to_range(sheer, 0u, sheer.vertices.size(), rig);
    }

    const std::size_t head_start = m.vertices.size();
    const std::size_t sheer_head_start = sheer.vertices.size();
    const bunny_head::AnimeFaceVariant fv = (ctx.face_variant_override == 0)
        ? bunny_head::AnimeFaceVariant::ClassicAnime
        : bunny_head::AnimeFaceVariant::NextGenAnime;
    append_head_hair_clock_and_feathers(m, sheer, gp, cp, fv);
    if (!gp.body.is_default()) {
        const Vec3 hc{bunny_sdf::spine_x_for(1.44f, gp), 1.545f, bunny_sdf::spine_z_for(1.44f, gp) + 0.008f};
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), hc, rig);
        bunny_sdf::apply_head_rig_to_range(sheer, sheer_head_start, sheer.vertices.size(), hc, rig);
    }

    // Weightless languid barefoot hover + soft slate-crimson midnight mist pool!
    const float hover_h = clamp_val(cp.hover_height, 0.0f, 0.14f);
    if (hover_h > 0.004f) {
        apply_hover_lift(m, hover_h);
        apply_hover_lift(sheer, hover_h);
        append_hover_mist_pool(
            sheer, hover_h,
            {0.58f, 0.68f, 0.88f, 0.50f},
            {0.82f, 0.22f, 0.34f, 0.38f}, 1.12f);
    }

    append_mesh_last(m, sheer);
    if (!gp.body.is_default()) bunny_sdf::apply_height_scale(m, gp.body.height_scale);
    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace gp::app::sin_sloth
