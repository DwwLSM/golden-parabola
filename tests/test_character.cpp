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
