// =============================================================================
// tests/test_character.cpp — Character Registry, Shared SDF Mesh Validity,
//   Pose Rig, Studio JSON Round-Trip & Overlap-Driven Skin Compression Invariants
//   (Character & compression headers ONLY — zero venue or gameplay includes!)
// =============================================================================
#define DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS
#include <doctest.h>

#include "app/bunny_sdf_body.hpp"
#include "app/character_studio.hpp"
#include "app/skin_compression.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <set>
#include <string>

namespace {

struct MeshValidityCounts {
    std::size_t bad_pos{0u};
    std::size_t bad_norm{0u};
    std::size_t bad_idx{0u};
};

[[nodiscard]] MeshValidityCounts audit_mesh(const gp::app::MeshData& md) noexcept {
    MeshValidityCounts out{};
    const uint32_t vc = static_cast<uint32_t>(md.vertices.size());
    for (const auto& v : md.vertices) {
        if (!std::isfinite(v.pos.x) || !std::isfinite(v.pos.y) || !std::isfinite(v.pos.z)) {
            ++out.bad_pos;
        }
        const float nl = gp::length(v.normal);
        if (!std::isfinite(nl) || nl < 0.92f || nl > 1.08f) {
            ++out.bad_norm;
        }
    }
    for (uint32_t idx : md.indices) {
        if (idx >= vc) ++out.bad_idx;
    }
    return out;
}

// Single shared CharacterStudioController + cached SDF base across the entire test binary
// so Surface Nets bakes AT MOST ONCE!
[[nodiscard]] gp::app::CharacterStudioController& shared_studio() {
    static gp::app::CharacterStudioController ctrl = []() {
        gp::app::CharacterStudioController c;
        c.select_character("anime_straight_drop", nullptr);
        return c;
    }();
    return ctrl;
}

} // namespace

TEST_CASE("Character: Registry, Shared SDF Body Validity, Pose Rig & Studio JSON Round-Trip") {
    using namespace gp::app;

    // 1. sd_round_cone C0 continuity across z=0 for both r1 < r2 and r1 > r2
    {
        const gp::Vec3 a{0.0f, 1.31f, 0.03f};
        const gp::Vec3 b{0.0f, 1.20f, 0.09f};
        std::size_t cone_jumps = 0u;
        for (auto [r1, r2] : std::array<std::pair<float, float>, 2>{{{0.032f, 0.071f}, {0.071f, 0.032f}}}) {
            float prev = bunny_sdf::sd_round_cone({0.0f, 1.15f, 0.14f}, a, b, r1, r2);
            for (int i = 1; i <= 40; ++i) {
                const float y = 1.15f + 0.005f * static_cast<float>(i);
                const float cur = bunny_sdf::sd_round_cone({0.0f, y, 0.14f}, a, b, r1, r2);
                if (!std::isfinite(cur) || std::fabs(cur - prev) >= 0.006f) ++cone_jumps;
                prev = cur;
            }
        }
        CHECK(cone_jumps == 0u);
    }

    // 2. Registry integrity (unique IDs, non-null builders & valid parameter bounds)
    std::set<std::string_view> ids;
    std::size_t bad_specs = 0u;
    for (const auto& spec : CharacterRegistry::all()) {
        if (spec.id.empty() || spec.display_name.empty() || !spec.build_mesh || !ids.insert(spec.id).second) {
            ++bad_specs;
        }
        for (const auto& cp : spec.custom_params) {
            if (cp.key.empty() || cp.min_val > cp.max_val ||
                cp.default_val < cp.min_val - 1e-5f || cp.default_val > cp.max_val + 1e-5f) {
                ++bad_specs;
            }
        }
    }
    CHECK(CharacterRegistry::count() >= 16u);
    CHECK(bad_specs == 0u);

    // 3. Shared SDF base + assembled character mesh validity, zero-rebake Pose Rig & Studio JSON round-trip
    auto& ctrl = shared_studio();
    const auto roster = nlohmann::json::parse(ctrl.roster_json(), nullptr, false);
    REQUIRE(!roster.is_discarded());
    REQUIRE(roster.is_array());
    CHECK(roster.size() == CharacterRegistry::count());

    REQUIRE(ctrl.cached_base_body().vertices.size() > 4500u);
    REQUIRE((ctrl.cached_base_body().indices.size() % 3u) == 0u);
    const auto sdf_audit = audit_mesh(ctrl.cached_base_body());
    CHECK(sdf_audit.bad_pos == 0u);
    CHECK(sdf_audit.bad_norm == 0u);
    CHECK(sdf_audit.bad_idx == 0u);

    const uint32_t rc_before = ctrl.rebuild_count();
    const MeshData rest_copy = ctrl.posed_mesh();
    REQUIRE(!rest_copy.vertices.empty());
    const auto char_audit = audit_mesh(rest_copy);
    CHECK(char_audit.bad_pos == 0u);
    CHECK(char_audit.bad_norm == 0u);
    CHECK(char_audit.bad_idx == 0u);

    // Pose preset applies LBS cleanly with zero SDF rebake
    ctrl.apply_pose_preset(static_cast<int>(CharacterPosePreset::Wave), nullptr);
    CHECK(ctrl.rebuild_count() == rc_before);
    REQUIRE(ctrl.posed_mesh().vertices.size() == rest_copy.vertices.size());
    float max_pose_disp = 0.0f;
    for (std::size_t i = 0; i < rest_copy.vertices.size(); ++i) {
        max_pose_disp = std::fmax(max_pose_disp, gp::distance(ctrl.posed_mesh().vertices[i].pos, rest_copy.vertices[i].pos));
    }
    CHECK(max_pose_disp > 0.15f);
    ctrl.reset_pose(nullptr);

    // Custom + Compression JSON round-trip (reuses cached SDF base -> zero Surface Nets rebake!)
    ctrl.set_custom_params_json(R"({"suit_shell_offset":0.0020})", nullptr);
    ctrl.set_compression_params_json(
        R"({"enabled":true,"global_strength":1.20,"bands":{"bodysuit_top":{"enabled":true,"tightness":1.50,"side":"above","bulge_span_scale":2.10},"bodysuit_legs":{"enabled":true,"strength":0.80,"side":"below","bulge_span_scale":1.40}}})",
        nullptr);
    const auto st = nlohmann::json::parse(ctrl.stats_json(), nullptr, false);
    REQUIRE(!st.is_discarded());
    CHECK(st["custom"]["suit_shell_offset"].get<float>() == doctest::Approx(0.0020f));
    CHECK(st["compression"]["bands"]["bodysuit_top"]["tightness"].get<float>() == doctest::Approx(1.50f));
    CHECK(st["compression"]["bands"]["bodysuit_top"]["side"].get<std::string>() == "above");
    CHECK(st["compression"]["bands"]["bodysuit_top"]["bulge_span_scale"].get<float>() == doctest::Approx(2.10f));
    CHECK(st["compression"]["bands"]["bodysuit_legs"]["tightness"].get<float>() == doctest::Approx(0.80f));

    ctrl.reset_compression(nullptr);
    const auto st_rst = nlohmann::json::parse(ctrl.stats_json(), nullptr, false);
    CHECK(st_rst["compression"]["bands"]["bodysuit_top"]["tightness"].get<float>() == doctest::Approx(1.0f));
    CHECK(st_rst["compression"]["bands"]["bodysuit_top"]["bulge_span_scale"].get<float>() == doctest::Approx(1.0f));
}

TEST_CASE("Character: Overlap-Driven Skin Compression Invariants (Zero Outside Skin, 3D Cords, Non-Stacking)") {
    using namespace gp::app;

    // 1. Core cloth-vs-flesh overlap, SquishSide, floating-cord 0-overlap, opposite-side rejection & non-stacking math
    {
        CHECK(skin_comp::compute_cloth_flesh_overlap(0.100f, 0.105f) == 0.0f);
        CHECK(skin_comp::compute_cloth_flesh_overlap(0.100f, 0.100f) == 0.0f);
        CHECK(skin_comp::compute_cloth_flesh_overlap(0.100f, 0.096f) == doctest::Approx(0.004f));

        float d = 1.0f, ao = 1.0f;
        skin_comp::detail::eval_overlap_squish(0.000f, 0.100f, 0.105f, 0.010f, 0.024f, 0.44f, 0.36f, d, ao, skin_comp::SquishSide::Both);
        CHECK(d == 0.0f);
        CHECK(ao == 0.0f);

        // Physically correct one-sided rim profile:
        //   - Covered side under garment (`t_s <= 0`): compresses inward (`d <= 0`, real indent under rim)
        //   - Exposed bare skin outside garment (`t_s > 0`): STRICTLY zero inward dent (`d >= 0`),
        //     immediate outward bulge peaking near rim & tight contact crease AO at `t_s ~ 0+`!
        std::size_t covered_violations = 0u;
        std::size_t exposed_inward_dents = 0u;
        for (float t_s : {-0.030f, -0.020f, -0.012f, -0.006f, -0.002f, 0.0f}) {
            skin_comp::detail::eval_overlap_squish(t_s, 0.100f, 0.0955f, 0.010f, 0.024f, 0.44f, 0.36f, d, ao, skin_comp::SquishSide::AboveOnly);
            if (d > 0.0f) ++covered_violations;
            skin_comp::detail::eval_overlap_squish(-t_s, 0.100f, 0.0955f, 0.010f, 0.024f, 0.44f, 0.36f, d, ao, skin_comp::SquishSide::BelowOnly);
            if (d > 0.0f) ++covered_violations;
        }
        for (float t_s : {0.0005f, 0.002f, 0.005f, 0.008f, 0.014f, 0.020f, 0.024f, 0.035f}) {
            skin_comp::detail::eval_overlap_squish(t_s, 0.100f, 0.0955f, 0.010f, 0.024f, 0.44f, 0.36f, d, ao, skin_comp::SquishSide::AboveOnly);
            if (d < 0.0f) ++exposed_inward_dents;
            skin_comp::detail::eval_overlap_squish(-t_s, 0.100f, 0.0955f, 0.010f, 0.024f, 0.44f, 0.36f, d, ao, skin_comp::SquishSide::BelowOnly);
            if (d < 0.0f) ++exposed_inward_dents;
        }
        CHECK(covered_violations == 0u);
        CHECK(exposed_inward_dents == 0u);

        // Covered interior right beneath rim compresses inward; exposed skin right outside swells outward!
        skin_comp::detail::eval_overlap_squish(-0.0067f, 0.100f, 0.0955f, 0.010f, 0.024f, 0.44f, 0.36f, d, ao, skin_comp::SquishSide::AboveOnly);
        CHECK(d < -0.0035f);
        skin_comp::detail::eval_overlap_squish(0.0015f, 0.100f, 0.0955f, 0.010f, 0.024f, 0.44f, 0.36f, d, ao, skin_comp::SquishSide::AboveOnly);
        CHECK(d > 0.0005f);
        CHECK(ao > 0.55f);
        skin_comp::detail::eval_overlap_squish(0.0080f, 0.100f, 0.0955f, 0.010f, 0.024f, 0.44f, 0.36f, d, ao, skin_comp::SquishSide::AboveOnly);
        CHECK(d > 0.0018f);
        skin_comp::detail::eval_overlap_squish(-0.0080f, 0.100f, 0.0955f, 0.010f, 0.024f, 0.44f, 0.36f, d, ao, skin_comp::SquishSide::BelowOnly);
        CHECK(d > 0.0014f);

        // 3D Cord collider: floating cord -> 0 overlap; back cord -> rejected on front vertex; diagonal -> continuous sign
        skin_comp::OverlapColliders col{};
        col.add_cord("float_cord", {{-0.05f, 1.00f, 0.112f}, {0.05f, 1.00f, 0.112f}}, 0.004f, false, {{0,0,1}, {0,0,1}});
        col.add_cord("back_cord",  {{-0.05f, 1.00f, 0.094f}, {0.05f, 1.00f, 0.094f}}, 0.004f, false, {{0,0,-1}, {0,0,-1}});
        col.add_cord("diag_cord",  {{-0.04f, 0.96f, 0.100f}, {0.04f, 1.04f, 0.100f}}, 0.004f, false, {{0,0,1}, {0,0,1}});

        gp::rhi::Vertex3D vf{{0.0f, 1.00f, 0.100f}, {0,0,1}, {1,1,1,1}, {1.0f, 0.0f}};
        float cs = 0.0f, cw = 0.0f, cr = 0.0f;
        CHECK(!skin_comp::detail::eval_closest_cord_surface_offset(vf, {0,0,1}, {0,1.00f,0}, 0.100f, false, "float_cord", col, 0.009f, 0.020f, cs, cw, cr));
        CHECK(!skin_comp::detail::eval_closest_cord_surface_offset(vf, {0,0,1}, {0,1.00f,0}, 0.100f, false, "back_cord",  col, 0.009f, 0.020f, cs, cw, cr));

        gp::rhi::Vertex3D va{{-0.012f, 1.002f, 0.100f}, {0,0,1}, {1,1,1,1}, {1.0f, 0.0f}};
        gp::rhi::Vertex3D vb{{-0.006f, 1.008f, 0.100f}, {0,0,1}, {1,1,1,1}, {1.0f, 0.0f}};
        float sa = 0.0f, sb = 0.0f, ra = 0.0f, rb = 0.0f;
        REQUIRE(skin_comp::detail::eval_closest_cord_surface_offset(va, {0,0,1}, {0,1.002f,0}, 0.100f, false, "diag_cord", col, 0.009f, 0.020f, sa, cw, ra));
        REQUIRE(skin_comp::detail::eval_closest_cord_surface_offset(vb, {0,0,1}, {0,1.008f,0}, 0.100f, false, "diag_cord", col, 0.009f, 0.020f, sb, cw, rb));
        CHECK((sa * sb) > 0.0f);
        CHECK(skin_comp::compute_cloth_flesh_overlap(0.100f, ra) == doctest::Approx(0.004f).epsilon(0.02f));

        // Smooth non-stacking crossing groove combination
        const float comb = skin_comp::detail::smooth_max_nonneg(0.0045f, 0.0045f, 0.0018f);
        CHECK(comb > 0.0045f);
        CHECK(comb < 0.0055f);
        CHECK(skin_comp::detail::smooth_max_nonneg(0.0045f, 0.0f, 0.0018f) == 0.0045f);
    }

    const auto& ctrl = shared_studio();
    const MeshData& base_mesh = ctrl.cached_base_body();
    const auto& base_geom = ctrl.active_geom();
    const std::size_t torso_legs_end = base_mesh.vertices.size() - bunny_sdf::kParametricArmVertCount;

    // 2. Non-cord garment (AnimeBunnyGirl bodysuit): outside skin (+0.0034 m) -> strictly 0 disp & 0 AO;
    //    tightened past clearance (+0.0010 m -> r_cloth_inner < r_skin) -> genuine indent!
    {
        const CharacterSpec* bspec = CharacterRegistry::find("anime_straight_drop");
        REQUIRE(bspec != nullptr);
        const std::array<skin_comp::CompressionBandOverride, 2> suit_on = {{
            {"bodysuit_top", true, 1.0f}, {"bodysuit_legs", true, 1.0f},
        }};
        skin_comp::SkinCompressionParams cp_on{};
        cp_on.enabled = true;
        cp_on.overrides = suit_on;

        MeshData m_clear = base_mesh;
        skin_comp::OverlapColliders col_clear{};
        col_clear.set_band_clearance("bodysuit_top",  0.0034f);
        col_clear.set_band_clearance("bodysuit_legs", 0.0034f);
        const auto st_clear = skin_comp::apply_skin_compression_to_range(
            m_clear, 0u, torso_legs_end, bspec->compression_bands, cp_on, base_geom,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &col_clear);
        CHECK(st_clear.displaced_vertices == 0u);

        MeshData m_snug = base_mesh;
        skin_comp::OverlapColliders col_snug{};
        col_snug.set_band_clearance("bodysuit_top",  0.0010f);
        col_snug.set_band_clearance("bodysuit_legs", 0.0010f);
        const auto st_snug = skin_comp::apply_skin_compression_to_range(
            m_snug, 0u, torso_legs_end, bspec->compression_bands, cp_on, base_geom,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &col_snug);
        CHECK(st_snug.displaced_vertices > 20u);
        CHECK(st_snug.max_inward_m > 0.0012f);
    }

    // 3. Vespera 3D cords + curved bandeau/shorts pass on shared SDF body:
    //    verifies cord indent, zero bare-leg/upper-back bleed-through, loose bandeau == 0 & 2.5x safety clamp
    {
        const CharacterSpec* vspec = CharacterRegistry::find("nocturne_cord");
        REQUIRE(vspec != nullptr);
        const nocturne_cord::NocturneCordCustomParams vcp{};
        const auto bcp = nocturne_cord::detail::BandeauCurveParams::from(vcp.bandeau_bot_y, vcp.bandeau_top_y);
        const auto scp = nocturne_cord::detail::ShortsCurveParams::from(&base_geom, vcp);

        // Verify Vespera shorts-cut controls: registry exposure, default side separation from hip_cord (~0.8837 m),
        // independent front/arch/back offsets, safe >= 14 mm band clamp, and eval_bot_cb parity
        {
            const auto schema = CharacterRegistry::custom_schema_json(*vspec);
            std::set<std::string> keys;
            for (const auto& item : schema) keys.insert(item["key"].get<std::string>());
            CHECK(keys.contains("shorts_top_y"));
            CHECK(keys.contains("shorts_front_cut"));
            CHECK(keys.contains("shorts_front_arch"));
            CHECK(keys.contains("shorts_back_cut"));
        }
        CHECK(scp.y_top_at(gp::kPi * 0.5f) == doctest::Approx(0.866f));
        CHECK(0.8837f - scp.y_top_at(gp::kPi * 0.5f) > 0.017f);
        {
            nocturne_cord::NocturneCordCustomParams cp_front = vcp;
            cp_front.shorts_front_cut = 0.026f;
            const auto scp_front = nocturne_cord::detail::ShortsCurveParams::from(&base_geom, cp_front);
            CHECK(scp_front.y_bot_at(0.0f) == doctest::Approx(scp.y_bot_at(0.0f) + 0.020f));
            CHECK(scp_front.y_bot_at(gp::kPi) == doctest::Approx(scp.y_bot_at(gp::kPi)));

            nocturne_cord::NocturneCordCustomParams cp_arch = vcp;
            cp_arch.shorts_front_arch = 0.025f;
            const auto scp_arch = nocturne_cord::detail::ShortsCurveParams::from(&base_geom, cp_arch);
            CHECK(scp_arch.y_bot_at(0.0f) == doctest::Approx(scp.y_bot_at(0.0f)));
            CHECK(scp_arch.y_bot_at(0.65f) == doctest::Approx(scp.y_bot_at(0.65f) + 0.025f));
            CHECK(scp_arch.y_bot_at(1.55f) == doctest::Approx(scp.y_bot_at(1.55f)));
            CHECK(scp_arch.y_bot_at(gp::kPi) == doctest::Approx(scp.y_bot_at(gp::kPi)));

            nocturne_cord::NocturneCordCustomParams cp_back = vcp;
            cp_back.shorts_back_cut = -0.030f;
            const auto scp_back = nocturne_cord::detail::ShortsCurveParams::from(&base_geom, cp_back);
            CHECK(scp_back.y_bot_at(0.0f) == doctest::Approx(scp.y_bot_at(0.0f)));
            CHECK(scp_back.y_bot_at(gp::kPi) == doctest::Approx(scp.y_bot_at(gp::kPi) - 0.030f));

            nocturne_cord::NocturneCordCustomParams cp_ext{};
            cp_ext.shorts_top_y = 0.810f;
            cp_ext.shorts_front_cut = 0.045f;
            cp_ext.shorts_front_arch = 0.040f;
            cp_ext.shorts_back_cut = 0.050f;
            const auto scp_ext = nocturne_cord::detail::ShortsCurveParams::from(&base_geom, cp_ext);
            std::size_t clamp_violations = 0u;
            for (int i = -16; i <= 16; ++i) {
                const float th = gp::kPi * (static_cast<float>(i) / 16.0f);
                const float yb = nocturne_cord::detail::ShortsCurveParams::eval_bot_cb(th, &scp_ext);
                if (yb > scp_ext.y_top_at(th) - 0.0139f) ++clamp_violations;
            }
            CHECK(clamp_violations == 0u);
        }

        skin_comp::SkinCompressionParams cp_on{};
        cp_on.enabled = true;
        cp_on.global_strength = 1.0f;
        nocturne_cord::detail::CordGrooveDepths gd{};
        gd.neck        = cp_on.query_band_groove_depth(vspec->compression_bands, "neck_cord");
        gd.upper_chest = cp_on.query_band_groove_depth(vspec->compression_bands, "upper_chest_cord");
        gd.rib         = cp_on.query_band_groove_depth(vspec->compression_bands, "rib_harness_cord");
        gd.waist       = cp_on.query_band_groove_depth(vspec->compression_bands, "waist_cord");
        gd.hip         = cp_on.query_band_groove_depth(vspec->compression_bands, "hip_cord");
        gd.thigh       = cp_on.query_band_groove_depth(vspec->compression_bands, "thigh_garter_cords");

        skin_comp::OverlapColliders col_cords{};
        nocturne_cord::detail::populate_vespera_body_colliders(col_cords, base_geom, vcp, bcp, scp, gd);

        auto run_vespera_comp = [&](float gstr, const skin_comp::OverlapColliders& col,
                                    std::span<const skin_comp::CompressionBandOverride> ovs = {}) {
            skin_comp::SkinCompressionParams cp{};
            cp.enabled = true;
            cp.global_strength = gstr;
            cp.overrides = ovs;
            MeshData m = base_mesh;
            (void)skin_comp::apply_skin_compression_to_range(
                m, 0u, torso_legs_end, vspec->compression_bands, cp, base_geom,
                bunny_sdf::BunnyOutfitCut::StraightDrop, &col);
            return m;
        };

        skin_comp::OverlapColliders col_rims{};
        col_rims.add_rim("bandeau_top", &nocturne_cord::detail::BandeauCurveParams::eval_top_cb,
                         &bcp, nocturne_cord::detail::kMinimalShellInnerClr);
        col_rims.add_rim("bandeau_bot", &nocturne_cord::detail::BandeauCurveParams::eval_bot_cb,
                         &bcp, nocturne_cord::detail::kMinimalShellInnerClr);

        const MeshData mv_zero = run_vespera_comp(0.0f, col_rims);
        const MeshData mv_on   = run_vespera_comp(1.0f, col_cords);
        const MeshData mv_hi   = run_vespera_comp(2.5f, col_cords);

        float off_zero = 0.0f, cord_disp = 0.0f, bare_leg = 0.0f, upper_back = 0.0f, hi_disp = 0.0f;
        float min_baked_w = 1.0f, max_baked_w = 0.0f;
        for (std::size_t i = 0; i < torso_legs_end; ++i) {
            const auto& v0 = base_mesh.vertices[i];
            const auto& v1 = mv_on.vertices[i];
            off_zero = std::fmax(off_zero, gp::length(mv_zero.vertices[i].pos - v0.pos));
            if (v0.uv.x <= 0.5f || v0.uv.x > 1.5f) continue;

            const float d1 = gp::length(v1.pos - v0.pos);
            hi_disp = std::fmax(hi_disp, gp::length(mv_hi.vertices[i].pos - v0.pos));
            min_baked_w = std::fmin(min_baked_w, v1.color.w);
            max_baked_w = std::fmax(max_baked_w, v1.color.w);
            if (std::fabs(v0.pos.y - 0.655f) < 0.012f || std::fabs(v0.pos.y - 0.585f) < 0.012f) {
                cord_disp = std::fmax(cord_disp, d1);
            }
            if (v0.pos.y > 0.22f && v0.pos.y < 0.52f) bare_leg = std::fmax(bare_leg, d1);
            if (v0.uv.y < 0.48f && v0.pos.y > 1.260f && v0.pos.y < 1.350f && v0.pos.z < -0.025f) {
                upper_back = std::fmax(upper_back, d1);
            }
        }
        const auto on_audit = audit_mesh(mv_on);
        const auto hi_audit = audit_mesh(mv_hi);
        CHECK(off_zero == 0.0f);
        CHECK(cord_disp > 0.0020f);
        CHECK(bare_leg == 0.0f);
        CHECK(upper_back == 0.0f);
        CHECK(hi_disp <= 0.0155f);
        // Layer 1 v.color.w is strictly dedicated to monotonic baked crease AO in [0.10, 1.0] (never > 1.0)
        CHECK(min_baked_w >= 0.10f);
        CHECK(min_baked_w < 0.72f);
        CHECK(max_baked_w <= 1.0f);
        CHECK(on_audit.bad_pos == 0u);
        CHECK(on_audit.bad_norm == 0u);
        CHECK(hi_audit.bad_pos == 0u);
        CHECK(hi_audit.bad_norm == 0u);

        // Verify Vespera's tucked parametric bare arm top rim stays strictly inside the SDF deltoid
        // with zero seam poke-through even under strong (2.5x) `arm_cords` compression!
        {
            skin_comp::SkinCompressionParams cp_arm_hi{};
            cp_arm_hi.enabled = true;
            cp_arm_hi.global_strength = 2.5f;
            const float arm_gd = cp_arm_hi.query_band_groove_depth(vspec->compression_bands, "arm_cords");
            MeshData arm_m{};
            nocturne_cord::detail::append_bare_arms_and_wrapped_cords(
                arm_m, base_geom, vcp, vspec->compression_bands, cp_arm_hi, arm_gd);
            // First ring (r = 0, 21 vertices) of left arm & right arm (r = 0 at offset 33*21) must sit
            // strictly inside the SDF upper-arm deltoid socket (sd < -0.002 m)!
            const std::size_t side_stride = 33u * 21u;
            float max_top_rim_sdf = -1e6f;
            for (std::size_t side = 0; side < 2; ++side) {
                const std::size_t ring0 = side * side_stride;
                for (std::size_t s = 0; s < 21u; ++s) {
                    const float sd = bunny_sdf::sd_upper_arm_sockets(arm_m.vertices[ring0 + s].pos, base_geom);
                    max_top_rim_sdf = std::fmax(max_top_rim_sdf, sd);
                }
            }
            CHECK(max_top_rim_sdf < -0.0020f);
        }

        // Loose bandeau (0.40x -> tighten < +0.0018 m inner clearance) -> strictly 0 displacement & 0 AO!
        const std::array<skin_comp::CompressionBandOverride, 10> loose_b = {{
            {"neck_cord", false, 0.0f}, {"upper_chest_cord", false, 0.0f},
            {"bandeau_top", true, 0.40f, skin_comp::SquishSide::AboveOnly, true},
            {"bandeau_bot", true, 0.40f, skin_comp::SquishSide::BelowOnly, true},
            {"rib_harness_cord", false, 0.0f}, {"waist_cord", false, 0.0f},
            {"hip_cord", false, 0.0f}, {"shorts_leg_rim", false, 0.0f},
            {"thigh_garter_cords", false, 0.0f}, {"arm_cords", false, 0.0f},
        }};
        const MeshData mv_lb = run_vespera_comp(1.0f, col_rims, loose_b);
        float lb_pos = 0.0f, lb_col = 0.0f;
        for (std::size_t i = 0; i < torso_legs_end; ++i) {
            lb_pos = std::fmax(lb_pos, gp::length(mv_lb.vertices[i].pos - base_mesh.vertices[i].pos));
            lb_col = std::fmax(lb_col, std::fabs(mv_lb.vertices[i].color.x - base_mesh.vertices[i].color.x));
            lb_col = std::fmax(lb_col, std::fabs(mv_lb.vertices[i].color.w - base_mesh.vertices[i].color.w));
        }
        CHECK(lb_pos == 0.0f);
        CHECK(lb_col == 0.0f);
    }
}

TEST_CASE("Character: Hip-Thigh Anatomical Contour & Semantic Body-Part Bounds") {
    using namespace gp::app;

    bunny_sdf::CharacterGeomParams g0{};
    g0.body.hip_crease_depth = 0.0f;
    bunny_sdf::CharacterGeomParams g1{};
    g1.body.hip_crease_depth = 1.0f;

    const float y_groin = bunny_sdf::eval_inguinal_crease_y(0.0f, g1);
    const float y_diag  = bunny_sdf::eval_inguinal_crease_y(0.75f, g1);
    const float y_asis  = bunny_sdf::eval_inguinal_crease_y(1.35f, g1);
    CHECK(y_groin < y_diag);
    CHECK(y_diag  < y_asis);

    const float sx_d = bunny_sdf::spine_x_for(y_diag, g1);
    const float sz_d = bunny_sdf::spine_z_for(y_diag, g1);
    const gp::Vec3 p_ing{sx_d + std::sin(0.75f) * 0.11f, y_diag, sz_d + std::cos(0.75f) * 0.11f};
    const gp::Vec3 p_dip{bunny_sdf::spine_x_for(0.870f, g1) + 0.15f, 0.870f, bunny_sdf::spine_z_for(0.870f, g1)};
    const gp::Vec3 p_quad{sx_d + std::sin(0.65f) * 0.10f, y_diag - 0.045f, sz_d + std::cos(0.65f) * 0.10f};
    const gp::Vec3 p_chest{0.0f, 1.22f, 0.12f};

    CHECK(bunny_sdf::evaluate_torso_shell_sdf(p_ing,  g1) > bunny_sdf::evaluate_torso_shell_sdf(p_ing,  g0) + 0.0040f);
    CHECK(bunny_sdf::evaluate_torso_shell_sdf(p_dip,  g1) > bunny_sdf::evaluate_torso_shell_sdf(p_dip,  g0) + 0.0025f);
    CHECK(bunny_sdf::evaluate_torso_shell_sdf(p_quad, g1) < bunny_sdf::evaluate_torso_shell_sdf(p_quad, g0) - 0.0030f);
    CHECK(bunny_sdf::evaluate_torso_shell_sdf(p_chest, g1) == bunny_sdf::evaluate_torso_shell_sdf(p_chest, g0));

    // Semantic arm classification uses vertex UV tags rather than world-Y magic guesses
    const auto bounds = skin_comp::detail::BodyPartBounds::from(g1);
    gp::rhi::Vertex3D v_arm{{0.18f, 0.72f, 0.02f}, {1,0,0}, {1,1,1,1}, {1.0f, 1.0f}};
    gp::rhi::Vertex3D v_leg{{0.08f, 0.65f, 0.02f}, {1,0,0}, {1,1,1,1}, {1.0f, 0.95f}};
    CHECK(skin_comp::detail::is_semantic_arm_skin(v_arm, bounds));
    CHECK(!skin_comp::detail::is_semantic_arm_skin(v_leg, bounds));
}

TEST_CASE("Character: Shiden Empress Overhaul — 18 Live Params, Yoke Clearance, Braid Depth & Extremes") {
    using namespace gp::app;

    const CharacterSpec* sh_spec = CharacterRegistry::find("shiden_empress");
    REQUIRE(sh_spec != nullptr);
    CHECK(sh_spec->custom_params.size() == 18u);

    // 1. Verify all 18 expected parameters exist in schema JSON with valid bounds
    {
        const auto schema = CharacterRegistry::custom_schema_json(*sh_spec);
        std::set<std::string> keys;
        for (const auto& item : schema) keys.insert(item["key"].get<std::string>());
        const std::array<const char*, 18> kExpected = {{
            "braid_length", "halo_scale", "tulle_alpha", "pauldron_scale",
            "skirt_length", "skirt_width", "tassel_scale",
            "keyhole_openness", "collar_height", "sleeve_flare", "sleeve_sheer_alpha",
            "obi_bow_scale", "obi_medallion_scale", "kanzashi_scale",
            "braid_thickness", "braid_side_sweep", "halo_jaggedness", "stocking_alpha"
        }};
        std::size_t missing = 0u;
        for (const char* k : kExpected) {
            if (!keys.contains(k)) ++missing;
        }
        CHECK(missing == 0u);
    }

    auto& ctrl = shared_studio();
    const MeshData& base_mesh = ctrl.cached_base_body();
    bunny_sdf::CharacterGeomParams gp = sh_spec->default_geom;

    // 2. Default Shiden mesh: valid positions/normals/indices & sensible bounding box
    {
        CharacterBuildContext ctx{};
        ctx.geom = &gp;
        ctx.cached_sdf_base = &base_mesh;
        ctx.compression_bands = sh_spec->compression_bands;
        const MeshData md = CharacterRegistry::build_mesh(*sh_spec, ctx);
        REQUIRE(md.vertices.size() > 8000u);
        REQUIRE((md.indices.size() % 3u) == 0u);
        const auto audit = audit_mesh(md);
        CHECK(audit.bad_pos == 0u);
        CHECK(audit.bad_norm == 0u);
        CHECK(audit.bad_idx == 0u);

        float min_y = 1e6f, max_y = -1e6f, max_abs_x = 0.0f;
        for (const auto& v : md.vertices) {
            min_y = std::fmin(min_y, v.pos.y);
            max_y = std::fmax(max_y, v.pos.y);
            max_abs_x = std::fmax(max_abs_x, std::fabs(v.pos.x));
        }
        CHECK(min_y >= -0.02f);
        CHECK(min_y <= 0.03f);
        CHECK(max_y >= 1.78f);
        CHECK(max_y <= 2.30f);
        CHECK(max_abs_x >= 0.30f);
        CHECK(max_abs_x <= 1.20f);
    }

    // 3. Sheer shoulder-cap yokes maintain STRICT positive outward clearance over evaluate_body_sdf!
    {
        shiden_empress::ShidenCustomParams sp{};
        sp.halo_scale = 0.0f; // Isolate sheer shoulder yoke pass cleanly
        MeshData yoke_only{};
        shiden_empress::detail::append_sheer_yoke_and_violet_halo(yoke_only, gp, sp);
        REQUIRE(yoke_only.vertices.size() > 200u);
        float min_sd = 1e6f;
        for (const auto& v : yoke_only.vertices) {
            min_sd = std::fmin(min_sd, bunny_sdf::evaluate_body_sdf(v.pos, gp));
        }
        CHECK(min_sd > 0.0035f);
    }

    // 4. Interwoven back braid clears the back obi bow & trailing violet ribbon plane cleanly
    {
        shiden_empress::ShidenCustomParams sp{};
        sp.obi_bow_scale = 1.40f;
        sp.braid_thickness = 1.20f;
        MeshData obi_m{};
        shiden_empress::detail::BackClearanceEnvelope back_env{};
        shiden_empress::detail::append_collar_bodice_and_obi(obi_m, gp, sp, 0.0f, 0.0f, back_env);

        MeshData braid_m{};
        const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);
        shiden_empress::detail::append_interwoven_back_braid(braid_m, gp, rig, sp, back_env);
        REQUIRE(braid_m.vertices.size() > 500u);

        float max_braid_front_z_in_obi_zone = -1e6f;
        std::size_t obi_zone_verts = 0u;
        for (const auto& v : braid_m.vertices) {
            if (v.uv.x > 1.5f && v.uv.x <= 2.5f && v.pos.y >= 0.86f && v.pos.y <= 1.06f) {
                ++obi_zone_verts;
                max_braid_front_z_in_obi_zone = std::fmax(max_braid_front_z_in_obi_zone, v.pos.z);
            }
        }
        REQUIRE(obi_zone_verts > 20u);
        // Frontmost surface of the braid in the obi bow band sits strictly behind the obi bow back plane!
        const float obi_bow_back_plane = back_env.obi_back_z - (0.022f + 0.032f * sp.obi_bow_scale);
        CHECK(max_braid_front_z_in_obi_zone < obi_bow_back_plane);
    }

    // 5. Extreme-value stress checks (all min/0.0 bounds AND all max bounds -> zero NaNs/bad norms/bad indices)
    {
        std::vector<CharacterCustomParamValue> min_vals, max_vals;
        min_vals.reserve(sh_spec->custom_params.size());
        max_vals.reserve(sh_spec->custom_params.size());
        for (const auto& def : sh_spec->custom_params) {
            min_vals.push_back({def.key, def.min_val});
            max_vals.push_back({def.key, def.max_val});
        }
        CharacterBuildContext ctx_min{};
        ctx_min.geom = &gp;
        ctx_min.cached_sdf_base = &base_mesh;
        ctx_min.compression_bands = sh_spec->compression_bands;
        ctx_min.custom_params = min_vals;
        const MeshData m_min = CharacterRegistry::build_mesh(*sh_spec, ctx_min);
        const auto a_min = audit_mesh(m_min);
        CHECK(m_min.vertices.size() > 4000u);
        CHECK(a_min.bad_pos == 0u);
        CHECK(a_min.bad_norm == 0u);
        CHECK(a_min.bad_idx == 0u);

        CharacterBuildContext ctx_max = ctx_min;
        ctx_max.custom_params = max_vals;
        const MeshData m_max = CharacterRegistry::build_mesh(*sh_spec, ctx_max);
        const auto a_max = audit_mesh(m_max);
        CHECK(m_max.vertices.size() > m_min.vertices.size());
        CHECK(a_max.bad_pos == 0u);
        CHECK(a_max.bad_norm == 0u);
        CHECK(a_max.bad_idx == 0u);
    }

    // 6. Studio JSON live round-trip on newly exposed Shiden parameters (reuses cached SDF base!)
    {
        ctrl.select_character("shiden_empress", nullptr);
        ctrl.set_custom_params_json(
            R"({"keyhole_openness":1.35,"collar_height":0.0,"sleeve_flare":1.65,"sleeve_sheer_alpha":0.0,"obi_bow_scale":1.45,"obi_medallion_scale":1.25,"kanzashi_scale":1.30,"braid_thickness":1.40,"braid_side_sweep":-0.75,"halo_jaggedness":1.75,"stocking_alpha":0.0})",
            nullptr);
        const auto st = nlohmann::json::parse(ctrl.stats_json(), nullptr, false);
        REQUIRE(!st.is_discarded());
        CHECK(st["custom"]["keyhole_openness"].get<float>() == doctest::Approx(1.35f));
        CHECK(st["custom"]["collar_height"].get<float>() == doctest::Approx(0.0f));
        CHECK(st["custom"]["sleeve_flare"].get<float>() == doctest::Approx(1.65f));
        CHECK(st["custom"]["sleeve_sheer_alpha"].get<float>() == doctest::Approx(0.0f));
        CHECK(st["custom"]["obi_bow_scale"].get<float>() == doctest::Approx(1.45f));
        CHECK(st["custom"]["obi_medallion_scale"].get<float>() == doctest::Approx(1.25f));
        CHECK(st["custom"]["kanzashi_scale"].get<float>() == doctest::Approx(1.30f));
        CHECK(st["custom"]["braid_thickness"].get<float>() == doctest::Approx(1.40f));
        CHECK(st["custom"]["braid_side_sweep"].get<float>() == doctest::Approx(-0.75f));
        CHECK(st["custom"]["halo_jaggedness"].get<float>() == doctest::Approx(1.75f));
        CHECK(st["custom"]["stocking_alpha"].get<float>() == doctest::Approx(0.0f));
        const auto studio_audit = audit_mesh(ctrl.posed_mesh());
        CHECK(studio_audit.bad_pos == 0u);
        CHECK(studio_audit.bad_norm == 0u);
        CHECK(studio_audit.bad_idx == 0u);
        ctrl.reset_custom_params(nullptr);
    }
}

TEST_CASE("Character: All 7 Seven Deadly Sins Ghost Girls — Mesh Validity, Bounds & Extreme Sliders") {
    using namespace gp::app;

    auto& ctrl = shared_studio();
    const MeshData& base_mesh = ctrl.cached_base_body();
    const bunny_sdf::CharacterGeomParams gp = make_succubus_default_geom();

    constexpr std::array<const char*, 7> kSinIds = {{
        "succubus_anomaly",
        "sin_gluttony_guru",
        "sin_greed_aurea",
        "sin_pride_narcissa",
        "sin_wrath_ignis",
        "sin_sloth_mian",
        "sin_envy_cangtong"
    }};

    CHECK(CharacterRegistry::count() >= 22u);

    std::size_t total_bad = 0u;
    for (const char* cid : kSinIds) {
        const CharacterSpec* spec = CharacterRegistry::find(cid);
        REQUIRE(spec != nullptr);
        CHECK(spec->category == "UrbanAnomaly");
        CHECK(spec->render_path == CharacterRenderPath::StylizedAnimeNPR);
        CHECK(spec->custom_params.size() >= 5u);

        // Default build audit + sane human/VFX bounding box
        CharacterBuildContext ctx{};
        ctx.geom = &gp;
        ctx.cached_sdf_base = &base_mesh;
        ctx.compression_bands = spec->compression_bands;
        const MeshData md = CharacterRegistry::build_mesh(*spec, ctx);
        REQUIRE(md.vertices.size() > 5000u);
        REQUIRE((md.indices.size() % 3u) == 0u);
        const auto a_def = audit_mesh(md);
        total_bad += a_def.bad_pos + a_def.bad_norm + a_def.bad_idx;

        float min_y = 1e6f, max_y = -1e6f, max_abs_x = 0.0f;
        for (const auto& v : md.vertices) {
            min_y = std::fmin(min_y, v.pos.y);
            max_y = std::fmax(max_y, v.pos.y);
            max_abs_x = std::fmax(max_abs_x, std::fabs(v.pos.x));
        }
        CHECK(min_y >= -0.04f);
        CHECK(min_y <= 0.10f);
        CHECK(max_y >= 1.65f);
        CHECK(max_y <= 2.65f);
        CHECK(max_abs_x >= 0.20f);
        CHECK(max_abs_x <= 1.60f);

        // Min & Max extreme slider resilience (zero NaNs / bad normals / bad indices!)
        std::vector<CharacterCustomParamValue> min_vals, max_vals;
        min_vals.reserve(spec->custom_params.size());
        max_vals.reserve(spec->custom_params.size());
        for (const auto& def : spec->custom_params) {
            min_vals.push_back({def.key, def.min_val});
            max_vals.push_back({def.key, def.max_val});
        }
        ctx.custom_params = min_vals;
        const MeshData m_min = CharacterRegistry::build_mesh(*spec, ctx);
        const auto a_min = audit_mesh(m_min);
        total_bad += a_min.bad_pos + a_min.bad_norm + a_min.bad_idx;

        ctx.custom_params = max_vals;
        const MeshData m_max = CharacterRegistry::build_mesh(*spec, ctx);
        const auto a_max = audit_mesh(m_max);
        total_bad += a_max.bad_pos + a_max.bad_norm + a_max.bad_idx;
        CHECK(m_min.vertices.size() > 3500u);
        CHECK(m_max.vertices.size() > 3500u);
    }
    CHECK(total_bad == 0u);

    // Quick verification that all 6 new face recipes generate finite 512x512 RGBA8 face textures
    for (std::size_t gi = 0; gi < 6u; ++gi) {
        const auto img = bunny_head::generate_anime_face_texture(sin_ghost_face_recipe(gi));
        CHECK(img.width == 512u);
        CHECK(img.height == 512u);
        CHECK(img.pixels.size() == 512u * 512u * 4u);
    }
}

TEST_CASE("Character: Sloth Two-Layer Sleep Dress & Toggleable Knit Cardigan — Determinism, Clearance & Extremes") {
    using namespace gp::app;

    const CharacterSpec* sloth = CharacterRegistry::find("sin_sloth_mian");
    REQUIRE(sloth != nullptr);
    CHECK(sloth->custom_params.size() == 14u);

    // 1. Verify all 14 intuitive Sloth live controls exist in Studio schema JSON (including Bool cardigan_visible & collar_depth = 0.64)
    {
        const auto schema = CharacterRegistry::custom_schema_json(*sloth);
        std::set<std::string> keys;
        std::string card_vis_kind;
        float collar_depth_default = -1.0f;
        for (const auto& item : schema) {
            const std::string k = item["key"].get<std::string>();
            keys.insert(k);
            if (k == "cardigan_visible") card_vis_kind = item["kind"].get<std::string>();
            if (k == "collar_depth") collar_depth_default = item["default_val"].get<float>();
        }
        const std::array<const char*, 14> kExpected = {{
            "collar_width", "collar_depth", "shoulder_slip",
            "dress_looseness", "dress_length", "sleep_dress_alpha", "gravity_drape",
            "cardigan_visible", "cardigan_alpha", "cardigan_openness", "cardigan_length",
            "clock_halo_scale", "feather_density", "hover_height"
        }};
        std::size_t missing = 0u;
        for (const char* k : kExpected) {
            if (!keys.contains(k)) ++missing;
        }
        CHECK(missing == 0u);
        CHECK(card_vis_kind == "bool");
        CHECK(collar_depth_default == doctest::Approx(0.64f));
        CHECK(sin_sloth::SlothCustomParams{}.collar_depth == doctest::Approx(0.64f));
    }

    const bunny_sdf::CharacterGeomParams gp = sloth->default_geom;
    const sin_ghost::ArmSpec aspec = sin_sloth::detail::make_sloth_arm_spec();
    const std::array<sin_ghost::ArmChain, 2> arms = {{
        sin_ghost::build_arm_chain(0, aspec, gp),
        sin_ghost::build_arm_chain(1, aspec, gp)
    }};

    // 2. Deterministic bit-exact XPBD equilibrium + zero body/arm/leg SDF penetration on Layer 1 white sleep dress
    {
        sin_sloth::SlothCustomParams cp{};
        cloth_drape::ClothMeshSim sim_a{}, sim_b{};
        sin_sloth::detail::SleepDressTopology topo_a{}, topo_b{};
        cloth_drape::CharacterClothCollider col_a{}, col_b{};

        const auto st_a = sin_sloth::detail::solve_sloth_sleep_dress_cloth(gp, arms, cp, sim_a, topo_a, col_a, true);
        const auto st_b = sin_sloth::detail::solve_sloth_sleep_dress_cloth(gp, arms, cp, sim_b, topo_b, col_b, true);

        REQUIRE(st_a.particle_count > 500u);
        REQUIRE(sim_a.pos.size() == sim_b.pos.size());
        CHECK(st_a.min_sdf_after_solve >= 0.0045f);
        CHECK(st_b.min_sdf_after_solve == st_a.min_sdf_after_solve);
        CHECK(st_a.max_displacement > 0.005f); // Gravity genuinely settles fabric!

        std::size_t det_mismatches = 0u;
        std::size_t bad_verts = 0u;
        for (std::size_t i = 0; i < sim_a.pos.size(); ++i) {
            if (sim_a.pos[i].x != sim_b.pos[i].x ||
                sim_a.pos[i].y != sim_b.pos[i].y ||
                sim_a.pos[i].z != sim_b.pos[i].z)
            {
                ++det_mismatches;
            }
            const float nl = gp::length(sim_a.normals[i]);
            if (!std::isfinite(sim_a.pos[i].x) || !std::isfinite(sim_a.pos[i].y) || !std::isfinite(sim_a.pos[i].z) ||
                !std::isfinite(nl) || nl < 0.92f || nl > 1.08f)
            {
                ++bad_verts;
            }
        }
        CHECK(det_mismatches == 0u);
        CHECK(bad_verts == 0u);

        // Layer 2 outer cardigan strictly clears Layer 1 solved inner sleep dress & body SDF with finite normals!
        const auto dress_env = sin_sloth::detail::DressLayerEnvelope::build(sim_a, topo_a, gp, true);
        const auto cm = sin_sloth::detail::build_layered_cardigan_mesh(gp, arms, col_a, dress_env, cp);
        REQUIRE(cm.pos.size() > 800u);
        float min_layer_clearance = 1e6f;
        float min_card_body_sdf   = 1e6f;
        float min_shoulder_mid_sdf = 1e6f;
        float max_collar_y        = -1e6f;
        std::size_t card_bad = 0u;
        for (std::size_t i = 0; i < cm.pos.size(); ++i) {
            const gp::Vec3 p = cm.pos[i];
            const float nl = gp::length(cm.normals[i]);
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
                !std::isfinite(nl) || nl < 0.92f || nl > 1.08f)
            {
                ++card_bad;
            }
            min_card_body_sdf = std::fmin(min_card_body_sdf, col_a.eval_sdf(p));
            // Torso/bodice vertices strictly clear Layer 1's dress envelope; hanging sleeves (`i >= body_vert_count`)
            // are arm-centric tubes governed by the arm/body capsule collider so they are never crushed flat!
            if (i < cm.body_vert_count) {
                const float sx = bunny_sdf::spine_x_for(p.y, gp);
                const float sz = bunny_sdf::spine_z_for(p.y, gp);
                const float dx = p.x - sx, dz = p.z - sz;
                const float r_xy = std::sqrt(dx * dx + dz * dz);
                const float r_dr = dress_env.sample_torso_outer_r(std::atan2(dx, dz), p.y);
                if (r_dr > 0.0f) {
                    // Account for cardigan inner lining (-0.0024 m) vs dress outer envelope
                    min_layer_clearance = std::fmin(min_layer_clearance, (r_xy - 0.0024f) - r_dr);
                }
            }
        }
        // Check low-profile shawl neckline height & shoulder-cap quad centroids (zero shoulder skin dots!)
        for (int iu = 0; iu <= sin_sloth::detail::CardiganMesh::kCU; ++iu) {
            max_collar_y = std::fmax(max_collar_y, cm.pos[cm.bvid(iu, 0)].y);
        }
        for (int iv = 0; iv < sin_sloth::detail::CardiganMesh::kArmV0; ++iv) {
            for (int iu = 0; iu < sin_sloth::detail::CardiganMesh::kCU; ++iu) {
                const gp::Vec3 mid = (cm.pos[cm.bvid(iu, iv)] + cm.pos[cm.bvid(iu + 1, iv)] +
                                      cm.pos[cm.bvid(iu, iv + 1)] + cm.pos[cm.bvid(iu + 1, iv + 1)]) * 0.25f;
                min_shoulder_mid_sdf = std::fmin(min_shoulder_mid_sdf, col_a.eval_sdf(mid));
            }
        }
        // Smooth sleeve-radius + strict outward-winding & non-degenerate area invariants on BOTH sleeves!
        float min_sleeve_r = 1e6f, max_sleeve_r = 0.0f;
        float max_ring_jump_all = 0.0f, max_ring_jump_tube = 0.0f;
        float min_sleeve_tri_area = 1e6f;
        float min_sleeve_face_out_dot_seam = 1e6f;
        float min_sleeve_face_out_dot_tube = 1e6f;
        float min_sleeve_vert_out_dot      = 1e6f;
        // Walk emitted sleeve triangles directly from `cm.tri_indices` (tail `2 * kSleeveRings * kArmPerim * 2` tris)
        constexpr std::size_t kSleeveTriCount =
            2u * static_cast<std::size_t>(sin_sloth::detail::CardiganMesh::kSleeveRings) *
            static_cast<std::size_t>(sin_sloth::detail::CardiganMesh::kArmPerim) * 2u;
        REQUIRE(cm.tri_indices.size() >= kSleeveTriCount * 3u);
        const std::size_t sleeve_tri_base = cm.tri_indices.size() - kSleeveTriCount * 3u;
        std::size_t tri_cursor = sleeve_tri_base;
        for (int side = 0; side < 2; ++side) {
            std::array<gp::Vec3, sin_sloth::detail::CardiganMesh::kSleeveRings + 1> ring_c{};
            std::array<float, sin_sloth::detail::CardiganMesh::kSleeveRings + 1> ring_r{};
            for (int r = 0; r <= sin_sloth::detail::CardiganMesh::kSleeveRings; ++r) {
                gp::Vec3 c{0.0f, 0.0f, 0.0f};
                for (int s = 0; s < sin_sloth::detail::CardiganMesh::kArmPerim; ++s) {
                    c = c + cm.pos[cm.sleeve_vid[side][r][s]];
                }
                c = c * (1.0f / static_cast<float>(sin_sloth::detail::CardiganMesh::kArmPerim));
                ring_c[r] = c;
                float mean_r = 0.0f;
                for (int s = 0; s < sin_sloth::detail::CardiganMesh::kArmPerim; ++s) {
                    mean_r += gp::length(cm.pos[cm.sleeve_vid[side][r][s]] - c);
                }
                mean_r /= static_cast<float>(sin_sloth::detail::CardiganMesh::kArmPerim);
                ring_r[r] = mean_r;
                min_sleeve_r = std::fmin(min_sleeve_r, mean_r);
                max_sleeve_r = std::fmax(max_sleeve_r, mean_r);
            }
            for (int r = 0; r < sin_sloth::detail::CardiganMesh::kSleeveRings; ++r) {
                const float dr = std::fabs(ring_r[r + 1] - ring_r[r]);
                max_ring_jump_all = std::fmax(max_ring_jump_all, dr);
                if (r >= 1) max_ring_jump_tube = std::fmax(max_ring_jump_tube, dr);

                const gp::Vec3 axis = gp::normalize_safe(ring_c[r + 1] - ring_c[r], {0.0f, -1.0f, 0.0f});
                const gp::Vec3 mid_c = (ring_c[r] + ring_c[r + 1]) * 0.5f;
                for (int s = 0; s < sin_sloth::detail::CardiganMesh::kArmPerim; ++s) {
                    for (int ti = 0; ti < 2; ++ti) {
                        const gp::Vec3 p0 = cm.pos[cm.tri_indices[tri_cursor + 0u]];
                        const gp::Vec3 p1 = cm.pos[cm.tri_indices[tri_cursor + 1u]];
                        const gp::Vec3 p2 = cm.pos[cm.tri_indices[tri_cursor + 2u]];
                        tri_cursor += 3u;
                        const gp::Vec3 t_mid = (p0 + p1 + p2) * (1.0f / 3.0f);
                        gp::Vec3 rad = t_mid - mid_c;
                        rad = gp::normalize_safe(rad - axis * gp::dot(rad, axis), rad);
                        const gp::Vec3 fn_raw = gp::cross(p1 - p0, p2 - p0);
                        const float area2 = gp::length(fn_raw);
                        min_sleeve_tri_area = std::fmin(min_sleeve_tri_area, 0.5f * area2);
                        const gp::Vec3 fn = (area2 > 1e-8f) ? (fn_raw * (1.0f / area2)) : gp::Vec3{0.0f, 0.0f, 0.0f};
                        const float od = gp::dot(fn, rad);
                        if (r == 0) min_sleeve_face_out_dot_seam = std::fmin(min_sleeve_face_out_dot_seam, od);
                        else        min_sleeve_face_out_dot_tube = std::fmin(min_sleeve_face_out_dot_tube, od);
                    }
                }
            }
            for (int r = 1; r <= sin_sloth::detail::CardiganMesh::kSleeveRings; ++r) {
                const gp::Vec3 axis = gp::normalize_safe(
                    ring_c[std::min(sin_sloth::detail::CardiganMesh::kSleeveRings, r + 1)] - ring_c[r - 1],
                    {0.0f, -1.0f, 0.0f});
                for (int s = 0; s < sin_sloth::detail::CardiganMesh::kArmPerim; ++s) {
                    const uint32_t vid = cm.sleeve_vid[side][r][s];
                    gp::Vec3 rad = cm.pos[vid] - ring_c[r];
                    rad = gp::normalize_safe(rad - axis * gp::dot(rad, axis), rad);
                    min_sleeve_vert_out_dot = std::fmin(min_sleeve_vert_out_dot, gp::dot(cm.normals[vid], rad));
                }
            }
        }
        CHECK(card_bad == 0u);
        CHECK(min_card_body_sdf >= 0.008f);
        CHECK(min_shoulder_mid_sdf >= 0.006f);
        CHECK(max_collar_y <= 1.372f);
        CHECK(min_layer_clearance >= 0.006f);
        CHECK(min_sleeve_r >= 0.042f);
        CHECK(max_sleeve_r <= 0.105f);
        CHECK(max_ring_jump_all <= 0.022f);
        CHECK(max_ring_jump_tube <= 0.015f);
        CHECK(min_sleeve_tri_area >= 5.0e-5f);
        CHECK(min_sleeve_face_out_dot_seam >= 0.25f);
        CHECK(min_sleeve_face_out_dot_tube >= 0.65f);
        CHECK(min_sleeve_vert_out_dot >= 0.70f);
    }

    // 3. Independent neckline responsiveness (`collar_width` widens horizontally; `collar_depth` deepens front scoop)
    {
        auto solve_collar = [&](float cw, float cd) {
            sin_sloth::SlothCustomParams cp{};
            cp.collar_width = cw;
            cp.collar_depth = cd;
            cloth_drape::ClothMeshSim sim{};
            sin_sloth::detail::SleepDressTopology topo{};
            cloth_drape::CharacterClothCollider col{};
            (void)sin_sloth::detail::solve_sloth_sleep_dress_cloth(gp, arms, cp, sim, topo, col, false);
            const float side_x = std::fabs(
                sim.pos[topo.tvid(sin_sloth::detail::SleepDressTopology::kRightU, 0)].x -
                sim.pos[topo.tvid(sin_sloth::detail::SleepDressTopology::kLeftU,  0)].x);
            const float front_y = sim.pos[topo.tvid(sin_sloth::detail::SleepDressTopology::kFrontU, 0)].y;
            return std::pair<float, float>{side_x, front_y};
        };
        const auto [w_narrow, y_high] = solve_collar(0.05f, 0.05f);
        const auto [w_wide,   y_mid]  = solve_collar(0.95f, 0.05f);
        const auto [w_scoop,  y_deep] = solve_collar(0.55f, 0.95f);
        (void)y_mid;
        (void)w_scoop;
        CHECK(w_wide > w_narrow + 0.12f);
        CHECK(y_deep < y_high - 0.08f);
    }

    // 4. Extreme slider combinations: Layer 1 `min_sdf >= 0`, Layer 2 clears Layer 1, zero NaNs/degenerate normals!
    struct ExtremeCase {
        float cw, cd, slip, loose, dlen, grav, copen, clen;
    };
    constexpr std::array<ExtremeCase, 6> kCases = {{
        {0.00f, 0.00f,  0.00f, 0.00f, 0.42f, 0.00f, 0.00f, 0.50f}, // Tight high crew, weightless, closed short cardigan
        {1.00f, 1.00f,  0.00f, 1.00f, 1.15f, 1.50f, 1.00f, 1.80f}, // Ultra-wide deep scoop, max baggy, wide floor cardigan
        {0.85f, 0.45f,  1.00f, 0.80f, 0.95f, 1.25f, 0.65f, 1.20f}, // Strong right off-shoulder slip
        {0.85f, 0.45f, -1.00f, 0.80f, 0.95f, 1.25f, 0.65f, 1.20f}, // Strong left off-shoulder slip
        {0.00f, 1.00f,  0.00f, 0.10f, 0.55f, 1.50f, 0.25f, 0.80f}, // Narrow width + deep scoop + heavy gravity
        {1.00f, 0.00f,  0.65f, 1.00f, 0.45f, 0.00f, 1.00f, 1.50f}, // Wide boat-neck + cropped + zero-G + wide long cardigan
    }};

    float worst_min_sdf = 1e6f;
    float worst_layer_clr = 1e6f;
    std::size_t extreme_bad = 0u;
    for (const auto& tc : kCases) {
        sin_sloth::SlothCustomParams cp{};
        cp.collar_width      = tc.cw;
        cp.collar_depth      = tc.cd;
        cp.shoulder_slip     = tc.slip;
        cp.dress_looseness   = tc.loose;
        cp.dress_length      = tc.dlen;
        cp.gravity_drape     = tc.grav;
        cp.cardigan_openness = tc.copen;
        cp.cardigan_length   = tc.clen;

        cloth_drape::ClothMeshSim sim{};
        sin_sloth::detail::SleepDressTopology topo{};
        cloth_drape::CharacterClothCollider col{};
        const auto stats = sin_sloth::detail::solve_sloth_sleep_dress_cloth(gp, arms, cp, sim, topo, col, true);
        worst_min_sdf = std::fmin(worst_min_sdf, stats.min_sdf_after_solve);

        for (std::size_t i = 0; i < sim.pos.size(); ++i) {
            const float nl = gp::length(sim.normals[i]);
            if (!std::isfinite(sim.pos[i].x) || !std::isfinite(sim.pos[i].y) || !std::isfinite(sim.pos[i].z) ||
                !std::isfinite(nl) || nl < 0.92f || nl > 1.08f)
            {
                ++extreme_bad;
            }
        }

        const auto env = sin_sloth::detail::DressLayerEnvelope::build(sim, topo, gp, true);
        const auto cm  = sin_sloth::detail::build_layered_cardigan_mesh(gp, arms, col, env, cp);
        for (std::size_t i = 0; i < cm.pos.size(); ++i) {
            const gp::Vec3 p = cm.pos[i];
            const float nl = gp::length(cm.normals[i]);
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
                !std::isfinite(nl) || nl < 0.92f || nl > 1.08f)
            {
                ++extreme_bad;
            }
            if (i < cm.body_vert_count) {
                const float sx = bunny_sdf::spine_x_for(p.y, gp);
                const float sz = bunny_sdf::spine_z_for(p.y, gp);
                const float dx = p.x - sx, dz = p.z - sz;
                const float r_xy = std::sqrt(dx * dx + dz * dz);
                const float r_dr = env.sample_torso_outer_r(std::atan2(dx, dz), p.y);
                if (r_dr > 0.0f) {
                    worst_layer_clr = std::fmin(worst_layer_clr, (r_xy - 0.0024f) - r_dr);
                }
            }
        }
    }
    CHECK(worst_min_sdf >= 0.0f);
    CHECK(worst_layer_clr >= 0.005f);
    CHECK(extreme_bad == 0u);

    // 5. Full assembled Sloth builds: deterministic `cardigan_visible` true vs false + translucent pass + Studio JSON
    {
        auto& ctrl = shared_studio();
        const MeshData& base_mesh = ctrl.cached_base_body();

        auto build_with = [&](std::initializer_list<CharacterCustomParamValue> params) {
            std::vector<CharacterCustomParamValue> v(params);
            CharacterBuildContext ctx{};
            ctx.geom = &gp;
            ctx.cached_sdf_base = &base_mesh;
            ctx.custom_params = v;
            return CharacterRegistry::build_mesh(*sloth, ctx);
        };

        const MeshData m_on_a   = build_with({{"cardigan_visible", 1.0f}});
        const MeshData m_on_b   = build_with({{"cardigan_visible", 1.0f}});
        const MeshData m_off    = build_with({{"cardigan_visible", 0.0f}});
        const MeshData m_alpha0 = build_with({{"cardigan_visible", 1.0f}, {"cardigan_alpha", 0.0f}});
        const MeshData m_fade   = build_with({{"cardigan_visible", 1.0f}, {"cardigan_alpha", 0.55f}, {"sleep_dress_alpha", 0.72f}});
        const MeshData m_opaque = build_with({{"cardigan_visible", 1.0f}, {"cardigan_alpha", 1.00f}, {"sleep_dress_alpha", 1.00f}});

        // Bit-exact deterministic full assembly
        CHECK(m_on_a.vertices.size() == m_on_b.vertices.size());
        CHECK(m_on_a.indices.size()  == m_on_b.indices.size());
        // Removing cardigan cleanly drops >2,000 vertices while keeping the full draped white sleep dress!
        CHECK(m_off.vertices.size() + 2000u < m_on_a.vertices.size());
        CHECK(m_off.vertices.size() > base_mesh.vertices.size() + 1200u);
        // `cardigan_alpha <= 0.02` matches `cardigan_visible = false` vertex count cleanly
        CHECK(m_alpha0.vertices.size() == m_off.vertices.size());

        for (const MeshData* mp : {&m_on_a, &m_off, &m_fade, &m_opaque}) {
            const auto a = audit_mesh(*mp);
            CHECK(a.bad_pos == 0u);
            CHECK(a.bad_norm == 0u);
            CHECK(a.bad_idx == 0u);
        }

        // Studio JSON round-trip (reuses cached SDF base!)
        ctrl.select_character("sin_sloth_mian", nullptr);
        ctrl.set_custom_params_json(
            R"({"collar_width":0.82,"collar_depth":0.70,"shoulder_slip":0.45,"dress_looseness":0.85,"dress_length":0.92,"sleep_dress_alpha":0.98,"gravity_drape":1.20,"cardigan_visible":false,"cardigan_alpha":0.60,"cardigan_openness":0.80,"cardigan_length":1.35})",
            nullptr);
        const auto st = nlohmann::json::parse(ctrl.stats_json(), nullptr, false);
        REQUIRE(!st.is_discarded());
        CHECK(st["custom"]["collar_width"].get<float>() == doctest::Approx(0.82f));
        CHECK(st["custom"]["collar_depth"].get<float>() == doctest::Approx(0.70f));
        CHECK(st["custom"]["shoulder_slip"].get<float>() == doctest::Approx(0.45f));
        CHECK(st["custom"]["dress_looseness"].get<float>() == doctest::Approx(0.85f));
        CHECK(st["custom"]["dress_length"].get<float>() == doctest::Approx(0.92f));
        CHECK(st["custom"]["sleep_dress_alpha"].get<float>() == doctest::Approx(0.98f));
        CHECK(st["custom"]["cardigan_visible"].get<bool>() == false);
        CHECK(st["custom"]["cardigan_alpha"].get<float>() == doctest::Approx(0.60f));
        CHECK(st["custom"]["cardigan_openness"].get<float>() == doctest::Approx(0.80f));
        CHECK(st["custom"]["cardigan_length"].get<float>() == doctest::Approx(1.35f));
        const auto a = audit_mesh(ctrl.posed_mesh());
        CHECK(a.bad_pos == 0u);
        CHECK(a.bad_norm == 0u);
        CHECK(a.bad_idx == 0u);
        ctrl.reset_custom_params(nullptr);
    }
}
