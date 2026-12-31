#pragma once
// =============================================================================
// src/app/characters/sin_sloth_mian.hpp — "Mian (Slumber 04:44)" — Sloth
//   Dead-End Escalator Ghost: Barefoot Hovering, CPU XPBD Physics-Draped
//   Slouchy Oversized Elliptical Round-Neck Knit Pullover Sweater-Dress,
//   Optional Pale Lace Slip-Hem Peek, Glowing Crimson `04:44` Digital Clock
//   Halo & Soft Curved Translucent White Pillow Feathers
// =============================================================================

#include "app/characters/sin_ghost_common.hpp"
#include "app/cloth_drape.hpp"

namespace gp::app::sin_sloth {

struct SlothCustomParams {
    // Elliptical round-neck opening & XPBD knit pullover draping controls
    float collar_ellipse_rx{0.120f}; // Horizontal semi-axis of elliptical neckline [0.055 .. 0.195 m]
    float collar_ellipse_ry{0.079f}; // Vertical semi-axis of elliptical neckline   [0.030 .. 0.180 m]
    float collar_asymmetry{0.000f};  // Off-one-shoulder horizontal/tilt shift      [-0.060 .. 0.060 m]
    float slouch_looseness{1.20f};   // Overall bagginess / rest-width multiplier   [0.60 .. 1.80]
    float sweater_length{0.78f};     // Pullover dress drop length from shoulder    [0.42 .. 1.15 m]
    float gravity_drape{1.00f};      // Gravity pull during XPBD equilibrium solve  [0.00 .. 1.50]

    // Preserved Sloth VFX & hover controls
    float clock_halo_scale{1.00f};   // Glowing crimson `04:44` 7-segment clock halo [0.00 .. 2.20]
    float sleep_dress_alpha{0.66f};  // Pale translucent slip-dress lace hem peek    [0.00 .. 1.00]
    float feather_density{1.00f};    // Soft curved floating white pillow feathers   [0.00 .. 2.00]
    float hover_height{0.055f};      // Weightless barefoot hover elevation (m)      [0.00 .. 0.14]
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
// Soft slate-blue / misty-lavender chunky knit palette
inline constexpr Vec4 kKnitBase{0.282f, 0.312f, 0.442f, 1.0f};
inline constexpr Vec4 kKnitRibHi{0.348f, 0.376f, 0.514f, 1.0f};
inline constexpr Vec4 kKnitTrough{0.224f, 0.250f, 0.365f, 1.0f};
inline constexpr Vec4 kKnitTrim{0.236f, 0.262f, 0.384f, 1.0f};
inline constexpr Vec4 kKnitInner{0.162f, 0.184f, 0.278f, 1.0f};
inline constexpr Vec4 kIvoryLace{0.978f, 0.966f, 0.942f, 1.0f};
inline constexpr Vec4 kClockRed{1.000f, 0.100f, 0.180f, 0.95f};
inline constexpr Vec4 kClockHalo{0.960f, 0.140f, 0.260f, 0.68f};
inline constexpr Vec4 kFeatherCore{0.992f, 0.992f, 1.000f, 0.86f};
inline constexpr Vec4 kFeatherEdge{0.890f, 0.920f, 0.985f, 0.24f};
inline constexpr Vec4 kHairRoot{0.165f, 0.205f, 0.295f, 1.0f};
inline constexpr Vec4 kHairTip{0.275f, 0.335f, 0.455f, 1.0f};

// Languid drooping floating arm spec shared between visual builder and cloth collider
[[nodiscard]] inline ArmSpec make_sloth_arm_spec() noexcept {
    ArmSpec aspec{};
    aspec.k_l[3] = {-0.205f, 1.095f, 0.022f};
    aspec.k_l[4] = {-0.195f, 1.005f, 0.054f};
    aspec.k_l[5] = {-0.178f, 0.922f, 0.072f};
    aspec.k_r[3] = { 0.208f, 1.098f, 0.014f};
    aspec.k_r[4] = { 0.202f, 1.008f, 0.044f};
    aspec.k_r[5] = { 0.188f, 0.924f, 0.062f};
    aspec.nail_color = {0.82f, 0.72f, 0.78f, 1.0f};
    return aspec;
}

struct PulloverTopology {
    static constexpr int kU = 32;              // Circumferential columns (8=left, 16=front, 24=right, 0=back)
    static constexpr int kV = 18;              // Vertical rings (0=elliptical collar, kV=bottom hem)
    static constexpr int kLeftU  = kU / 4;     // 8  (-pi/2)
    static constexpr int kFrontU = kU / 2;     // 16 (0)
    static constexpr int kRightU = (3 * kU) / 4; // 24 (+pi/2)
    static constexpr int kArmV0 = 2;           // Armhole top row (dropped shoulder cap)
    static constexpr int kArmV1 = 5;           // Armhole bottom row (oversized underarm)
    static constexpr int kArmLeftU0  = kLeftU - 2;  // [6..10] (4 quads wide, symmetric around 8)
    static constexpr int kArmLeftU1  = kLeftU + 2;
    static constexpr int kArmRightU0 = kRightU - 2; // [22..26] (4 quads wide, symmetric around 24)
    static constexpr int kArmRightU1 = kRightU + 2;
    static constexpr int kArmPerim = 14;       // 2*(4+3) rectangular armhole loop perimeter
    static constexpr int kSleeveRings = 12;    // Ring 0 = shared armhole perimeter, ring kSleeveRings = cuff

    static constexpr uint32_t kInvalid = 0xFFFFFFFFu;

    // Grid particle indices [iv * kU + iu] (kInvalid for omitted interior armhole nodes)
    std::array<uint32_t, static_cast<std::size_t>((kV + 1) * kU)> torso_vid{};
    // Sleeve particle indices [side][ring][s] (ring 0 aliases torso_vid on armhole perimeter!)
    std::array<std::array<std::array<uint32_t, kArmPerim>, kSleeveRings + 1>, 2> sleeve_vid{};
    // Horizontal rib phase per particle for cohesive vertical cable-knit shading
    std::vector<float> rib_phase{};
    // Trim tag per particle: 0 = main knit, 1 = collar/cuff/hem ribbed trim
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
        // Sample 8 tapered capsules along the curved parametric arm (shoulder -> wrist)
        static constexpr int kStep = 3;
        for (int r = 0; r < ArmChain::kRings; r += kStep) {
            const int r2 = std::min(ArmChain::kRings, r + kStep);
            arm_caps.push_back({
                ch.centers[r], ch.centers[r2],
                ch.rads[r] + 0.002f, ch.rads[r2] + 0.002f,
                (r < 12)
            });
        }
        // Soft hand/palm capsule extending from wrist so drooping sleeve rests cleanly over hand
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

// Construct continuous pullover topology (elliptical round-neck torso + grafted dropped-shoulder
// long sleeves) and run deterministic CPU XPBD gravity + SDF collision equilibrium solve.
inline cloth_drape::ClothSolveStats solve_sloth_pullover_cloth(
    const bunny_sdf::CharacterGeomParams& gp,
    const std::array<ArmChain, 2>& arms,
    const SlothCustomParams& cp,
    cloth_drape::ClothMeshSim& sim,
    PulloverTopology& topo,
    cloth_drape::CharacterClothCollider& collider,
    bool compute_exact_min_sdf = false)
{
    const float rx     = clamp_val(cp.collar_ellipse_rx, 0.055f, 0.195f);
    const float ry     = clamp_val(cp.collar_ellipse_ry, 0.030f, 0.180f);
    const float asym   = clamp_val(cp.collar_asymmetry, -0.060f, 0.060f);
    const float loose  = clamp_val(cp.slouch_looseness,  0.60f,  1.80f);
    const float slen   = clamp_val(cp.sweater_length,    0.42f,  1.15f);
    const float gscale = clamp_val(cp.gravity_drape,     0.00f,  1.50f);

    collider = build_sloth_cloth_collider(gp, arms);

    sim = cloth_drape::ClothMeshSim{};
    sim.reserve(1050u, 5500u, 1900u);
    topo.torso_vid.fill(PulloverTopology::kInvalid);
    topo.rib_phase.clear();
    topo.is_trim.clear();
    topo.rib_phase.reserve(1050u);
    topo.is_trim.reserve(1050u);

    const float sx_neck = bunny_sdf::spine_x_for(1.36f, gp);
    const float sw = gp.body.shoulder_width_scale;
    const float y_hem_target = clamp_val(1.345f - slen, 0.115f, 0.960f);
    const float y_armpit_ref = std::fmin(1.148f, lerp_f(1.310f, y_hem_target, 0.44f));

    // Precompute torso bust/hip reference envelope ONCE per column (zero per-row SDF bisections!)
    std::array<float, PulloverTopology::kU> col_theta{};
    std::array<float, PulloverTopology::kU> col_env_r{};
    std::array<Vec3,  PulloverTopology::kU> collar_pts{};

    for (int iu = 0; iu < PulloverTopology::kU; ++iu) {
        const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(PulloverTopology::kU));
        col_theta[iu] = th;
        const float r_bust = sample_torso_r(th, 1.195f, gp);
        const float r_hip  = sample_torso_r(th, 0.855f, gp);
        col_env_r[iu] = std::fmax(r_bust, r_hip);

        // Parametric elliptical round-neck curve in neck/clavicle space:
        //   horizontal semi-axis = collar_ellipse_rx, vertical scoop semi-axis = collar_ellipse_ry,
        //   optional off-one-shoulder horizontal shift = collar_asymmetry.
        const float st = std::sin(th);
        const float ct = std::cos(th);
        const float x_c = clamp_val(sx_neck + rx * st + asym, -0.235f * sw, 0.235f * sw);
        const float ax = std::fabs(x_c - sx_neck);
        const float y_sh = 1.396f
            - 0.34f * std::fmin(ax, 0.175f * sw)
            - 0.62f * std::fmax(0.0f, ax - 0.165f * sw);
        const float scoop = (ct >= 0.0f) ? (ry * ct) : (0.36f * ry * (-ct));
        const float y_c = clamp_val(y_sh - scoop, 1.150f, 1.405f);

        const float z_est = bunny_sdf::spine_z_for(y_c, gp)
            + ct * std::fmax(r_bust * 0.72f + 0.014f, 0.058f)
            - 0.006f * (1.0f - std::fabs(ct));
        Vec3 pc{x_c, y_c, z_est};
        for (int it = 0; it < 4; ++it) {
            Vec3 push{}, nrm{};
            bool upper = false;
            if (!collider.resolve_collision_push(pc, 0.010f, push, nrm, upper)) break;
            pc = pc + push;
        }
        collar_pts[iu] = pc;
    }

    // 1. Create torso + shoulder-yoke particles (omitting armhole interiors)
    const float loose_norm = clamp_val((loose - 0.60f) / 1.20f, 0.0f, 1.0f);
    for (int iv = 0; iv <= PulloverTopology::kV; ++iv) {
        const float v_yoke = clamp_val(static_cast<float>(iv) / static_cast<float>(PulloverTopology::kArmV1), 0.0f, 1.0f);
        const float v_body = (iv <= PulloverTopology::kArmV1)
            ? 0.0f
            : static_cast<float>(iv - PulloverTopology::kArmV1) /
              static_cast<float>(PulloverTopology::kV - PulloverTopology::kArmV1);

        for (int iu = 0; iu < PulloverTopology::kU; ++iu) {
            if (PulloverTopology::is_armhole_interior_vert(iu, iv)) continue;

            const float th = col_theta[iu];
            const float st = std::sin(th);
            const float ct = std::cos(th);
            const Vec3 pc = collar_pts[iu];

            Vec3 p = pc;
            if (iv > 0) {
                const float y_arm_col = std::fmin(y_armpit_ref, pc.y - 0.058f);
                const float y = (iv <= PulloverTopology::kArmV1)
                    ? lerp_f(pc.y, y_arm_col, v_yoke)
                    : lerp_f(y_arm_col, y_hem_target, v_body);

                const float sx = bunny_sdf::spine_x_for(y, gp);
                const float sz = bunny_sdf::spine_z_for(y, gp);

                // Dropped-shoulder oversized circumference: hangs from bust/hip envelope, ZERO waist pinch!
                const float side_w = std::fabs(st);
                const float yoke_ease = bunny_sdf::smoothstep_f(0.0f, 1.0f, v_yoke);
                const float base_r = col_env_r[iu] * lerp_f(0.96f, 1.24f, loose_norm)
                    + (0.016f + 0.022f * loose)
                    + 0.026f * loose * v_body
                    + 0.024f * side_w * (0.65f + 0.35f * loose) * (1.0f - 0.45f * v_body);
                const float fold_seed = (0.0065f * loose) * std::sin(th * 5.0f + 0.45f) * (0.25f + 0.75f * v_body);
                const float r_target = std::fmax(base_r + fold_seed, col_env_r[iu] + 0.012f);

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
            topo.rib_phase.push_back(static_cast<float>(iu) / static_cast<float>(PulloverTopology::kU));
            topo.is_trim.push_back((iv == 0 || iv == PulloverTopology::kV) ? 1u : 0u);
        }
    }

    // 2. Graft continuous dropped-shoulder long sleeves directly onto the 16-vertex armhole perimeters!
    for (int side = 0; side < 2; ++side) {
        const int u0 = (side == 0) ? PulloverTopology::kArmLeftU0  : PulloverTopology::kArmRightU0;
        const int u1 = (side == 0) ? PulloverTopology::kArmLeftU1  : PulloverTopology::kArmRightU1;
        const int v0 = PulloverTopology::kArmV0;
        const int v1 = PulloverTopology::kArmV1;

        // Walk 16-vertex perimeter clockwise from outside -> outward CCW sleeve winding for BOTH sides!
        int idx = 0;
        for (int iu = u0; iu < u1; ++iu) topo.sleeve_vid[side][0][idx++] = topo.tvid(iu, v0); // Top
        for (int iv = v0; iv < v1; ++iv) topo.sleeve_vid[side][0][idx++] = topo.tvid(u1, iv); // Front(L)/Back(R)
        for (int iu = u1; iu > u0; --iu) topo.sleeve_vid[side][0][idx++] = topo.tvid(iu, v1); // Bottom
        for (int iv = v1; iv > v0; --iv) topo.sleeve_vid[side][0][idx++] = topo.tvid(u0, iv); // Back(L)/Front(R)

        // Compute armhole centroid & local angle of each perimeter vertex in arm parallel-transport frame
        const auto& ch = arms[side];
        Vec3 c0{0.0f, 0.0f, 0.0f};
        for (int s = 0; s < PulloverTopology::kArmPerim; ++s) {
            c0 = c0 + sim.pos[topo.sleeve_vid[side][0][s]];
        }
        c0 = c0 * (1.0f / static_cast<float>(PulloverTopology::kArmPerim));

        const Vec3 t0 = normalize_safe(ch.centers[3] - c0, {side == 0 ? -0.45f : 0.45f, -0.89f, 0.0f});
        const Vec3 fu0 = normalize_safe(ch.fu[2] - t0 * dot(ch.fu[2], t0), ch.fu[2]);
        const Vec3 fv0 = normalize_safe(cross(t0, fu0), ch.fv[2]);

        std::array<float, PulloverTopology::kArmPerim> seg_ang{};
        for (int s = 0; s < PulloverTopology::kArmPerim; ++s) {
            Vec3 rel = sim.pos[topo.sleeve_vid[side][0][s]] - c0;
            rel = rel - t0 * dot(rel, t0);
            seg_ang[s] = std::atan2(dot(rel, fv0), dot(rel, fu0));
        }

        const Vec3 end_dir = normalize_safe(
            ch.centers[ArmChain::kRings] - ch.centers[ArmChain::kRings - 3],
            {0.0f, -0.92f, 0.38f});
        // Extra lazy overhang past wrists (~9-11 cm so sleeves swallow hands!)
        const float cuff_overhang = 0.088f + 0.022f * loose_norm;

        for (int r = 1; r <= PulloverTopology::kSleeveRings; ++r) {
            const float rt = static_cast<float>(r) / static_cast<float>(PulloverTopology::kSleeveRings);
            // Smoothly map ring r along ArmChain (u_arm in [0.10 .. 1.0]) + wrist overhang
            const float u_total = lerp_f(0.10f, 1.24f, rt);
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
                const float extra = (u_total - 1.0f) / 0.24f;
                center = ch.centers[ArmChain::kRings] + end_dir * (cuff_overhang * extra);
                arm_r  = ch.rads[ArmChain::kRings] * lerp_f(1.0f, 0.85f, extra);
                fu     = ch.fu[ArmChain::kRings];
                fv     = ch.fv[ArmChain::kRings];
            }

            // Baggy dropped-shoulder sleeve profile: generous throughout forearm, soft slight rib cuff taper
            const float baggy_add = lerp_f(0.036f, 0.048f, std::sin(rt * kPi * 0.85f)) * (0.68f + 0.36f * loose);
            const float cuff_taper = (r >= PulloverTopology::kSleeveRings - 1) ? 0.86f : 1.0f;
            const float sr = std::fmax(arm_r + 0.013f, (arm_r + baggy_add) * cuff_taper);

            for (int s = 0; s < PulloverTopology::kArmPerim; ++s) {
                const float ang = seg_ang[s];
                const Vec3 nrm = normalize_safe(fu * std::cos(ang) + fv * std::sin(ang), fu);
                const Vec3 p = center + nrm * sr;

                const uint32_t vid = sim.add_particle(p, 1.0f, false);
                topo.sleeve_vid[side][r][s] = vid;
                topo.rib_phase.push_back(static_cast<float>(s) / static_cast<float>(PulloverTopology::kArmPerim));
                topo.is_trim.push_back((r >= PulloverTopology::kSleeveRings - 1) ? 1u : 0u);
            }
        }
    }

    // 3. Emit triangles & XPBD stretch / shear / bending constraints on torso grid
    static constexpr float kCompWarp   = 1.2e-5f;
    static constexpr float kCompWeft   = 4.5e-5f;
    static constexpr float kCompCollar = 8.0e-6f;
    static constexpr float kCompHem    = 1.6e-5f;
    static constexpr float kCompShear  = 2.2e-4f;
    static constexpr float kCompBend   = 1.4e-3f;

    for (int iv = 0; iv < PulloverTopology::kV; ++iv) {
        for (int iu = 0; iu < PulloverTopology::kU; ++iu) {
            if (PulloverTopology::is_armhole_quad(iu, iv)) continue;
            const uint32_t a = topo.tvid(iu,     iv);
            const uint32_t b = topo.tvid(iu + 1, iv);
            const uint32_t c = topo.tvid(iu,     iv + 1);
            const uint32_t d = topo.tvid(iu + 1, iv + 1);
            if (a == PulloverTopology::kInvalid || b == PulloverTopology::kInvalid ||
                c == PulloverTopology::kInvalid || d == PulloverTopology::kInvalid) continue;

            // Outward CCW winding verified for theta = -pi + 2pi*(iu/kU)
            sim.add_tri(a, c, d);
            sim.add_tri(a, d, b);

            // Structural warp & shear constraints
            sim.add_constraint(a, c, kCompWarp, 1.0f);
            sim.add_constraint(a, d, kCompShear, 1.0f);
            sim.add_constraint(b, c, kCompShear, 1.0f);
        }
    }
    // Horizontal weft constraints (including elastic rib-knit collar rim & gently cupped bottom hem)
    for (int iv = 0; iv <= PulloverTopology::kV; ++iv) {
        const float comp = (iv == 0) ? kCompCollar : ((iv == PulloverTopology::kV) ? kCompHem : kCompWeft);
        const float rscale = (iv == 0) ? 0.965f : ((iv == PulloverTopology::kV) ? 0.955f : 1.0f);
        for (int iu = 0; iu < PulloverTopology::kU; ++iu) {
            const uint32_t a = topo.tvid(iu,     iv);
            const uint32_t b = topo.tvid(iu + 1, iv);
            if (a == PulloverTopology::kInvalid || b == PulloverTopology::kInvalid) continue;
            // Skip horizontal chord cutting across armhole interior
            if (iv > PulloverTopology::kArmV0 && iv < PulloverTopology::kArmV1) {
                if ((iu >= PulloverTopology::kArmLeftU0 && iu < PulloverTopology::kArmLeftU1) ||
                    (iu >= PulloverTopology::kArmRightU0 && iu < PulloverTopology::kArmRightU1)) continue;
            }
            sim.add_constraint(a, b, comp, rscale);
        }
    }
    // Vertical right-edge closure on armhole boundaries (covered by iu+1, ensure none missed) + 2-hop bending
    for (int iv = 0; iv <= PulloverTopology::kV; ++iv) {
        for (int iu = 0; iu < PulloverTopology::kU; ++iu) {
            const uint32_t v_cur = topo.tvid(iu, iv);
            if (v_cur == PulloverTopology::kInvalid) continue;
            if (iv + 2 <= PulloverTopology::kV) {
                const uint32_t v_mid = topo.tvid(iu, iv + 1);
                const uint32_t v_dn2 = topo.tvid(iu, iv + 2);
                if (v_mid != PulloverTopology::kInvalid && v_dn2 != PulloverTopology::kInvalid) {
                    sim.add_constraint(v_cur, v_dn2, kCompBend, 1.0f);
                }
            }
            const uint32_t v_r1 = topo.tvid(iu + 1, iv);
            const uint32_t v_r2 = topo.tvid(iu + 2, iv);
            if (v_r1 != PulloverTopology::kInvalid && v_r2 != PulloverTopology::kInvalid) {
                sim.add_constraint(v_cur, v_r2, kCompBend, 1.0f);
            }
        }
    }

    // 4. Emit triangles & XPBD stretch / shear / bending constraints on both sleeves
    for (int side = 0; side < 2; ++side) {
        for (int r = 0; r < PulloverTopology::kSleeveRings; ++r) {
            for (int s = 0; s < PulloverTopology::kArmPerim; ++s) {
                const int sn = (s + 1) % PulloverTopology::kArmPerim;
                const uint32_t a = topo.sleeve_vid[side][r][s];
                const uint32_t b = topo.sleeve_vid[side][r][sn];
                const uint32_t c = topo.sleeve_vid[side][r + 1][s];
                const uint32_t d = topo.sleeve_vid[side][r + 1][sn];

                sim.add_tri(a, c, d);
                sim.add_tri(a, d, b);

                sim.add_constraint(a, c, kCompWarp * 1.25f, 1.0f);
                sim.add_constraint(a, d, kCompShear, 1.0f);
                sim.add_constraint(b, c, kCompShear, 1.0f);
            }
        }
        for (int r = 1; r <= PulloverTopology::kSleeveRings; ++r) {
            const bool is_cuff = (r >= PulloverTopology::kSleeveRings - 1);
            const float comp = is_cuff ? kCompHem : kCompWeft;
            const float rscale = is_cuff ? 0.93f : 1.0f;
            for (int s = 0; s < PulloverTopology::kArmPerim; ++s) {
                const int sn = (s + 1) % PulloverTopology::kArmPerim;
                const int s2 = (s + 2) % PulloverTopology::kArmPerim;
                sim.add_constraint(topo.sleeve_vid[side][r][s], topo.sleeve_vid[side][r][sn], comp, rscale);
                sim.add_constraint(topo.sleeve_vid[side][r][s], topo.sleeve_vid[side][r][s2], kCompBend, 1.0f);
                if (r + 2 <= PulloverTopology::kSleeveRings) {
                    sim.add_constraint(topo.sleeve_vid[side][r][s], topo.sleeve_vid[side][r + 2][s], kCompBend, 1.0f);
                }
            }
        }
    }

    // 5. Run deterministic CPU XPBD static gravity equilibrium + SDF collision solve!
    cloth_drape::ClothSolveParams sp{};
    sp.substeps = 52;
    sp.constraint_iters = 2;
    sp.dt = 1.0f / 72.0f;
    sp.gravity_scale = gscale;
    sp.damping = 0.83f;
    sp.cloth_clearance = 0.0062f;
    sp.upper_friction = 0.88f;
    sp.lower_friction = 0.40f;
    sp.collar_max_drop = 0.052f;
    sp.collar_drop_stiff = 0.36f;
    sp.min_floor_y = 0.020f;

    return sim.solve(collider, sp, compute_exact_min_sdf);
}

// 1. Emit Physics-Draped Chunky-Knit Pullover Sweater-Dress + Rolled Rib Trims + Optional Lace Slip Hem Peek
inline void append_physics_draped_pullover_and_slip(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const std::array<ArmChain, 2>& arms, const SlothCustomParams& cp)
{
    cloth_drape::ClothMeshSim sim{};
    PulloverTopology topo{};
    cloth_drape::CharacterClothCollider collider{};
    (void)solve_sloth_pullover_cloth(gp, arms, cp, sim, topo, collider);

    const std::size_t np = sim.pos.size();
    const Vec2 knit_uv{kChSatin, 0.14f}; // Soft matte chunky knit (zero plastic shine!)

    // 1a. Outer Chunky-Knit Surface (subtle vertical cable-knit rib relief + gentle knit color modulation)
    const uint32_t outer_base = static_cast<uint32_t>(m.vertices.size());
    m.vertices.reserve(m.vertices.size() + np * 2u);
    for (std::size_t i = 0; i < np; ++i) {
        const Vec3 n = sim.normals[i];
        const float rp = topo.rib_phase[i];
        const float rib_wave = std::cos(rp * kTwoPi * 16.0f);
        const float rib_relief = (topo.is_trim[i] != 0u) ? (0.0011f * rib_wave) : (0.0016f * rib_wave);
        const Vec3 p_out = sim.pos[i] + n * (0.0022f + rib_relief);
        Vec4 col = (topo.is_trim[i] != 0u)
            ? mix_v4(kKnitTrough, kKnitTrim, 0.5f + 0.5f * rib_wave)
            : ((rib_wave >= 0.0f)
                ? mix_v4(kKnitBase, kKnitRibHi, rib_wave * 0.72f)
                : mix_v4(kKnitBase, kKnitTrough, (-rib_wave) * 0.65f));
        m.vertices.push_back({p_out, n, col, knit_uv});
    }
    m.indices.reserve(m.indices.size() + sim.tri_indices.size() * 2u);
    for (uint32_t idx : sim.tri_indices) {
        m.indices.push_back(outer_base + idx);
    }

    // 1b. Inner Knit Lining Surface (-2.2 mm -> still >= +4.0 mm strictly outside body SDF!)
    const uint32_t inner_base = static_cast<uint32_t>(m.vertices.size());
    for (std::size_t i = 0; i < np; ++i) {
        const Vec3 n = sim.normals[i];
        const Vec3 p_in = sim.pos[i] - n * 0.0022f;
        m.vertices.push_back({p_in, n * -1.0f, kKnitInner, {kChSatin, 0.08f}});
    }
    for (std::size_t k = 0; k + 2u < sim.tri_indices.size(); k += 3u) {
        m.indices.push_back(inner_base + sim.tri_indices[k]);
        m.indices.push_back(inner_base + sim.tri_indices[k + 2u]);
        m.indices.push_back(inner_base + sim.tri_indices[k + 1u]);
    }

    // 1c. Sculpted Rolled-Rib Knit Trims along Elliptical Neckline, Both Cuffs & Bottom Hem!
    auto emit_rib_loop = [&](const std::vector<Vec3>& loop, float rad, Vec4 col) {
        if (loop.size() < 4u) return;
        std::vector<Vec3> closed = loop;
        closed.push_back(loop.front());
        append_tube(m, closed, std::vector<float>(closed.size(), rad), 8, col, col, knit_uv, false, false);
    };

    // Elliptical neckline rolled rib collar
    {
        std::vector<Vec3> collar_loop;
        collar_loop.reserve(PulloverTopology::kU);
        for (int iu = 0; iu < PulloverTopology::kU; ++iu) {
            const uint32_t vid = topo.tvid(iu, 0);
            collar_loop.push_back(sim.pos[vid] + sim.normals[vid] * 0.0012f);
        }
        emit_rib_loop(collar_loop, 0.0072f, kKnitTrim);
    }
    // Bottom sweater hem rolled rib band
    std::vector<Vec3> hem_loop;
    hem_loop.reserve(PulloverTopology::kU);
    for (int iu = 0; iu < PulloverTopology::kU; ++iu) {
        const uint32_t vid = topo.tvid(iu, PulloverTopology::kV);
        hem_loop.push_back(sim.pos[vid]);
    }
    emit_rib_loop(hem_loop, 0.0062f, kKnitTrim);

    // Drooping sleeve cuffs
    for (int side = 0; side < 2; ++side) {
        std::vector<Vec3> cuff_loop;
        cuff_loop.reserve(PulloverTopology::kArmPerim);
        for (int s = 0; s < PulloverTopology::kArmPerim; ++s) {
            cuff_loop.push_back(sim.pos[topo.sleeve_vid[side][PulloverTopology::kSleeveRings][s]]);
        }
        emit_rib_loop(cuff_loop, 0.0066f, kKnitTrim);
    }

    // 1d. Optional Faint Pale Translucent Slip-Dress Lace Hem Peeking Below the Sweater Hem (`sleep_dress_alpha`)!
    const float sda = clamp_val(cp.sleep_dress_alpha, 0.00f, 1.00f);
    if (sda > 0.02f) {
        static constexpr int kU = PulloverTopology::kU;
        static constexpr int kLaceRows = 6;
        const float lace_drop = 0.068f;
        const float tuck_up   = 0.062f;

        std::vector<Vec3> LP(static_cast<std::size_t>((kU + 1) * (kLaceRows + 1)));
        std::vector<Vec3> LN(LP.size());
        auto lat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kU + 1) + static_cast<std::size_t>(iu);
        };

        for (int iu = 0; iu <= kU; ++iu) {
            const int iu_w = iu % kU;
            const uint32_t vid_hem = topo.tvid(iu_w, PulloverTopology::kV);
            const uint32_t vid_up  = topo.tvid(iu_w, PulloverTopology::kV - 2);
            const Vec3 p_hem = sim.pos[vid_hem];
            const Vec3 n_hem = sim.normals[vid_hem];
            const Vec3 p_up  = sim.pos[vid_up];
            const float th = -kPi + kTwoPi * (static_cast<float>(iu_w) / static_cast<float>(kU));
            const float scallop_y = 0.0085f * std::sin(th * 16.0f);
            const float wave_r    = 0.0070f * std::cos(th * 10.0f);

            for (int iv = 0; iv <= kLaceRows; ++iv) {
                const float vt = static_cast<float>(iv) / static_cast<float>(kLaceRows); // 0=tucked inside, 1=lace tip
                const float y_off = lerp_f(tuck_up, -lace_drop + scallop_y, vt);
                const Vec3 base_xz = lerp_v3(p_up, p_hem, clamp_val(vt * 1.45f, 0.0f, 1.0f));
                // Sit gracefully inside the knit hem (-10 mm) and billow slightly outward at scalloped tip
                Vec3 p{
                    base_xz.x + n_hem.x * (-0.011f + 0.013f * vt + wave_r * vt),
                    std::fmax(0.014f, p_hem.y + y_off),
                    base_xz.z + n_hem.z * (-0.011f + 0.013f * vt + wave_r * vt)
                };
                // Keep lace hem cleanly outside legs/body collider
                Vec3 push{}, cn{};
                bool cu = false;
                if (collider.resolve_collision_push(p, 0.0050f, push, cn, cu)) {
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
        for (int iv = 0; iv < kLaceRows; ++iv) {
            const float vt0 = static_cast<float>(iv) / static_cast<float>(kLaceRows);
            const float vt1 = static_cast<float>(iv + 1) / static_cast<float>(kLaceRows);
            const float a0 = clamp_val(sda * lerp_f(0.55f, 0.78f, vt0) * (1.0f - 0.35f * vt0 * vt0), 0.08f, 0.88f);
            const float a1 = clamp_val(sda * lerp_f(0.55f, 0.78f, vt1) * (1.0f - 0.35f * vt1 * vt1), 0.06f, 0.88f);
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
                // Double-sided translucent lace sheet
                const uint32_t b0 = static_cast<uint32_t>(sheer.vertices.size());
                sheer.vertices.push_back({p0, n0, c0, {kChTulle, 0.62f}});
                sheer.vertices.push_back({p1, n1, c0, {kChTulle, 0.62f}});
                sheer.vertices.push_back({p2, n2, c1, {kChTulle, 0.62f}});
                sheer.vertices.push_back({p3, n3, c1, {kChTulle, 0.62f}});
                sheer.indices.push_back(b0 + 0u); sheer.indices.push_back(b0 + 2u); sheer.indices.push_back(b0 + 1u);
                sheer.indices.push_back(b0 + 0u); sheer.indices.push_back(b0 + 3u); sheer.indices.push_back(b0 + 2u);

                const uint32_t b1 = static_cast<uint32_t>(sheer.vertices.size());
                sheer.vertices.push_back({p0, n0 * -1.0f, c0, {kChTulle, 0.62f}});
                sheer.vertices.push_back({p1, n1 * -1.0f, c0, {kChTulle, 0.62f}});
                sheer.vertices.push_back({p2, n2 * -1.0f, c1, {kChTulle, 0.62f}});
                sheer.vertices.push_back({p3, n3 * -1.0f, c1, {kChTulle, 0.62f}});
                sheer.indices.push_back(b1 + 0u); sheer.indices.push_back(b1 + 1u); sheer.indices.push_back(b1 + 2u);
                sheer.indices.push_back(b1 + 0u); sheer.indices.push_back(b1 + 2u); sheer.indices.push_back(b1 + 3u);
            }
        }
    }
}

// Helper: emit crisp 3D 7-segment digital clock digit (`0` or `4`) in `CHANNEL F2`!
inline void append_seven_seg_digit(
    MeshData& sheer, Vec3 origin, float scale, int digit, Vec4 col)
{
    // Segment bits: 0=top, 1=top-left, 2=top-right, 3=mid, 4=bot-left, 5=bot-right, 6=bot
    const uint8_t mask = (digit == 0) ? 0x77u : 0x2Eu; // 0 = 0,1,2,4,5,6; 4 = 1,2,3,5
    const float w = 0.028f * scale;
    const float h = 0.032f * scale;
    const float r = 0.0042f * std::sqrt(scale);
    struct Seg { Vec3 a, b; };
    const Seg segs[7] = {
        {{-w,  h * 2.0f, 0.0f}, { w,  h * 2.0f, 0.0f}}, // 0: top
        {{-w,  h * 2.0f, 0.0f}, {-w,  0.0f,     0.0f}}, // 1: top-left
        {{ w,  h * 2.0f, 0.0f}, { w,  0.0f,     0.0f}}, // 2: top-right
        {{-w,  0.0f,     0.0f}, { w,  0.0f,     0.0f}}, // 3: mid
        {{-w,  0.0f,     0.0f}, {-w, -h * 2.0f, 0.0f}}, // 4: bot-left
        {{ w,  0.0f,     0.0f}, { w, -h * 2.0f, 0.0f}}, // 5: bot-right
        {{-w, -h * 2.0f, 0.0f}, { w, -h * 2.0f, 0.0f}}  // 6: bot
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

    // Base quill stalk protruding gently below the fluffy vane
    const Vec3 stalk_base = center - ua * (full_len * 0.62f) + fa * (curve_amt * 0.35f);
    spine.push_back(stalk_base);
    qrad.push_back(0.0014f);

    std::array<Vec3, kSegs + 1> vane_c{};
    std::array<Vec3, kSegs + 1> vane_l{};
    std::array<Vec3, kSegs + 1> vane_r{};
    std::array<Vec3, kSegs + 1> vane_n{};

    for (int i = 0; i <= kSegs; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSegs); // 0=base, 1=wispy tip
        const float along = lerp_f(-0.46f, 0.54f, t) * full_len;
        const float arch_f = curve_amt * (t * t - 0.32f * t);
        const float sway_r = (0.14f * half_w) * std::sin(t * kPi + seed_phase);
        const Vec3 c = center + ua * along + fa * arch_f + ra * sway_r;
        spine.push_back(c);
        qrad.push_back(lerp_f(0.0012f, 0.00035f, t));

        // Organic tapered plume envelope (rounded fluffy base -> full mid-vane -> soft wispy tip)
        const float env = std::sin(std::pow(t, 0.72f) * kPi);
        // Subtle natural feather-barb notches along left/right edges
        const float notch_l = 1.0f - 0.16f * std::pow(std::fmax(0.0f, std::sin(t * kPi * 3.0f + 0.6f)), 6.0f);
        const float notch_r = 1.0f - 0.16f * std::pow(std::fmax(0.0f, std::sin(t * kPi * 3.0f + 2.1f)), 6.0f);
        const float wl = half_w * env * notch_l;
        const float wr = half_w * env * notch_r;
        // Gentle V-cup dihedral & slight soft droop toward feather edges
        const float cup_f = -0.22f * half_w * env;
        vane_c[i] = c;
        vane_l[i] = c - ra * wl + fa * cup_f - ua * (0.10f * wl);
        vane_r[i] = c + ra * wr + fa * cup_f - ua * (0.10f * wr);
        vane_n[i] = normalize_safe(fa - ua * (2.0f * curve_amt * t / std::fmax(full_len, 0.01f)), fa);
    }

    // Delicate curved central quill (rachis)
    append_tube(sheer, spine, qrad, 5, kFeatherCore, kFeatherEdge, {kChTulle, 0.78f}, true, true);

    // Double-sided soft translucent curved feather vane (core alpha -> airy wispy edge alpha!)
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
    // Tousled long slate-blue rear hair (draped cleanly behind the oversized pullover back)
    for (int sidx = -3; sidx <= 3; ++sidx) {
        const float fx = static_cast<float>(sidx) * 0.034f;
        const float sway = 0.022f * std::sin(static_cast<float>(sidx) * 1.7f);
        const float z_back = -0.115f - 0.016f * std::fabs(static_cast<float>(sidx));
        bunny_head::add_hair_ribbon(m,
            {hx + fx * 0.72f, 1.585f, hz - 0.088f},
            {hx + fx * 1.22f + sway, 1.350f, hz + z_back - 0.068f},
            {hx + fx * 1.44f - sway, 1.020f, hz + z_back - 0.092f},
            {hx + fx * 1.50f + sway, 0.735f + 0.03f * static_cast<float>(std::abs(sidx)), hz + z_back - 0.072f},
            normalize_safe({fx * 1.4f, 0.08f, -1.0f}, {0.0f, 0.0f, -1.0f}),
            0.030f, 0.034f, 0.006f, 0.0080f, 16, kHairRoot, kHairTip);
    }

    // 2b. Glowing Crimson `04:44` 7-Segment Digital Clock Halo (cleanly ABOVE & CLEAR of hair ahoge at all scales!)
    const float chs = clamp_val(cp.clock_halo_scale, 0.0f, 2.20f);
    if (chs > 0.03f) {
        const float outer_r = 0.220f * chs;
        const float inner_r = 0.186f * chs;
        // Center rises linearly with outer_r so lowest ring rim stays >= 1.765 m (strictly clear of 1.716 m ahoge!)
        const Vec3 cc{hx, 1.765f + outer_r + 0.012f, hz - 0.095f - 0.015f * chs};
        const Vec3 halo_ax = normalize_safe({0.0f, 0.14f, 0.99f}, {0.0f, 0.0f, 1.0f});
        const Vec3 u1{1.0f, 0.0f, 0.0f};
        const Vec3 u2 = normalize_safe(cross(halo_ax, u1), {0.0f, 1.0f, 0.0f});

        append_ring(sheer, cc, halo_ax, outer_r, 0.0056f * std::sqrt(chs), 40, 6, kClockHalo, {kChTulle, 0.98f});
        append_ring(sheer, cc, halo_ax, inner_r, 0.0030f * std::sqrt(chs), 36, 5, kClockRed,  {kChTulle, 0.98f});

        // 12 crisp glowing LED clock tick dashes (replaces sharp diamond pips!)
        const float tick_r0 = inner_r + 0.005f * chs;
        const float tick_r1 = outer_r - 0.005f * chs;
        const float tick_rad = 0.0028f * std::sqrt(chs);
        for (int ti = 0; ti < 12; ++ti) {
            const float a = kTwoPi * (static_cast<float>(ti) / 12.0f);
            const Vec3 rad_dir = u1 * std::cos(a) + u2 * std::sin(a);
            append_tube(sheer, {cc + rad_dir * tick_r0, cc + rad_dir * tick_r1}, {tick_rad, tick_rad}, 4,
                        kClockRed, kClockHalo, {kChTulle, 0.98f});
        }

        // Crisp 3D glowing crimson `0 4 : 4 4` digits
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
    cp.collar_ellipse_rx = ctx.custom_param("collar_ellipse_rx", 0.120f);
    cp.collar_ellipse_ry = ctx.custom_param("collar_ellipse_ry", 0.079f);
    cp.collar_asymmetry  = ctx.custom_param("collar_asymmetry",  0.000f);
    cp.slouch_looseness  = ctx.custom_param("slouch_looseness",  1.20f);
    cp.sweater_length    = ctx.custom_param("sweater_length",    0.78f);
    cp.gravity_drape     = ctx.custom_param("gravity_drape",     1.00f);
    cp.clock_halo_scale  = ctx.custom_param("clock_halo_scale",  1.00f);
    cp.sleep_dress_alpha = ctx.custom_param("sleep_dress_alpha", 0.66f);
    cp.feather_density   = ctx.custom_param("feather_density",   1.00f);
    cp.hover_height      = ctx.custom_param("hover_height",      0.055f);

    const MeshData base = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    MeshData m = base;
    (void)prepare_ghost_base_body(m, kSkin, true);

    const ArmSpec aspec = make_sloth_arm_spec();
    const auto arms = append_curved_arms_and_hands(m, gp, kSkin, aspec);

    MeshData sheer{};
    append_physics_draped_pullover_and_slip(m, sheer, gp, arms, cp);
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
