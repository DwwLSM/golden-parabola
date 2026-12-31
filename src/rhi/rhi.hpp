#pragma once
// =============================================================================
// src/rhi/rhi.hpp — Ultra-Thin Cross-Platform Rendering Hardware Interface
// =============================================================================
// 1. State Invariants:
//    - All shaders strictly reside in the common subset of OpenGL 3.3/4.1 Core,
//      WebGL 2, and GLES 3.0 (NO Compute Shaders, NO SSBO, NO Geometry Shaders).
//    - Every MeshHandle / TextureHandle is valid only between create() and
//      shutdown(); handle ID 0 represents an empty/invalid resource.
// 2. Ownership & Boundaries:
//    - Clean backend abstraction isolating GL/WebGL2 specifics from gameplay and
//      scene rendering, leaving a clean replacement seam for future Metal/Vulkan.
// 3. Concurrency & Performance Contract:
//    - Single-threaded render submission on the main graphics thread.
//    - Dynamic stream/HUD/text vertex uploads reuse pre-allocated GPU buffers
//      with zero per-frame heap allocation.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER call raw `gl*` functions outside `src/rhi/rhi_gl.hpp`.
//    - NEVER use `glReadPixels` or GPU FBO readbacks for exhibition art cards
//      (cards are rendered 100% on CPU in `src/core/exhibition_card.hpp`).
// =============================================================================

#include "core/compat.hpp"
#include "core/math.hpp"

#include <cstdint>
#include <span>

namespace gp::rhi {

struct Vertex3D {
    Vec3 pos{};
    Vec3 normal{0.0f, 1.0f, 0.0f};
    Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    Vec2 uv{};
};

struct Vertex2D {
    Vec2 pos{};
    Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
};

struct Vertex2DTex {
    Vec2 pos{};
    Vec2 uv{};
    Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
};

struct MeshHandle {
    uint32_t id{0};
    [[nodiscard]] constexpr bool valid() const noexcept { return id != 0u; }
};

struct TextureHandle {
    uint32_t id{0};
    [[nodiscard]] constexpr bool valid() const noexcept { return id != 0u; }
};

// Runtime-tunable NPR Character Shader & Outline Params (v0.1.14.4 Tuned Baseline)
struct CharacterShaderParams {
    float skin_cel_lo{0.38f};
    float skin_cel_hi{0.56f};
    float skin_cel_dark{0.76f};
    float cleavage_y_lo0{1.120f};
    float cleavage_y_lo1{1.155f};
    float cleavage_y_hi0{1.258f};
    float cleavage_y_hi1{1.298f};
    float cleavage_x_inner{0.0030f};
    float cleavage_x_outer{0.015f};
    float cleavage_ao_strength{0.42f};
    bool cleavage_line_enabled{true};
    float cleavage_line_darkness{0.94f};
    float cleavage_line_opacity{0.34f};
    float cleavage_line_width{0.0012f};
    float cleavage_line_feather{0.69f};
    float cleavage_line_y_lo{1.120f};
    float cleavage_line_y_hi{1.298f};
    bool armpit_line_enabled{false};
    float armpit_line_darkness{0.75f};
    float armpit_line_opacity{0.35f};
    float armpit_line_width{0.0014f};
    float armpit_line_feather{0.55f};
    float upper_chest_normal_blend{0.00f};
    float outline_width_mm{1.6f};
    bool outline_mask_front_chest{true};
};

struct SceneUniforms {
    Mat4 view_proj{};
    Mat4 model{};
    Vec3 cam_pos{0.0f, 1.56f, 0.24f};
    Vec3 light_dir{0.35f, 0.85f, 0.40f};
    Vec3 light_color{0.93f, 0.97f, 1.0f};
    Vec3 ambient_color{0.26f, 0.30f, 0.28f};
    Vec3 emergency_green{0.12f, 0.92f, 0.36f};
    float light_level{1.0f};
    float glossiness{0.2f};
    float time_sec{0.0f};
    float highlight_boost{0.0f}; // Subtle diegetic hover highlight [0..1]
    int debug_view{0};           // 0=Final NPR/Toon, 1=Normals RGB, 2=Neutral Clay, 3=Wireframe Overlay
    float body_y_scale{1.0f};    // Canonical-to-rigged vertical height scale for NPR shader masks (1.0 at baseline)
    float spine_sway_x{1.0f};    // Lateral contrapposto spine sway multiplier (1.0 = classic, 0.0 = straight)
    float spine_sway_z{1.0f};    // Sagittal S-curve spine sway multiplier (1.0 = classic, 0.0 = straight)
    Vec2 arm_pose_raise{0.0f, 0.0f}; // Left/right upper-arm abduction/raise metric [-0.25..1.0] for pose-driven armpit crease
    float anomaly_level{0.0f};   // Progressive Urban Circuit anomaly escalation [0.0..1.0] (exact 0.0 on fresh start)
    float npr_2d_mix{0.0f};      // Probabilistic live 2D comic/uncanny blend [0.0..1.0] (decoupled from anomaly_level)
    float anomaly_zone_prox{0.0f}; // Proximity to hidden Seven Deadly Sins clue site / Exit 8 mist [0..1]
    float dawn_mix{0.0f};        // Golden sunrise blend during Dawn Ascension finale [0..1]
    Vec3 cam_fwd{0.0f, 0.0f, -1.0f}; // Camera world forward vector for look-back window blackout anomaly
    CharacterShaderParams char_shader{};
};

class IRenderBackend {
public:
    virtual ~IRenderBackend() = default;

    [[nodiscard]] virtual Result<void> init() = 0;
    virtual void shutdown() noexcept = 0;

    virtual void begin_frame(int viewport_w, int viewport_h, Vec4 clear_color) noexcept = 0;
    virtual void end_frame() noexcept = 0;

    // Conditional Offscreen FBO Post-Processing (strictly bypassed when anomaly_level < 0.45!)
    virtual bool begin_scene_post_target(int viewport_w, int viewport_h, Vec4 clear_color) noexcept {
        begin_frame(viewport_w, viewport_h, clear_color);
        return false;
    }
    virtual void present_scene_post_pass(
        int /*viewport_w*/, int /*viewport_h*/,
        float /*anomaly_level*/, float /*zone_prox*/, float /*time_sec*/, float /*dawn_mix*/) noexcept {}

    [[nodiscard]] virtual MeshHandle create_static_mesh(
        std::span<const Vertex3D> vertices, std::span<const uint32_t> indices) = 0;
    virtual void replace_static_mesh(
        MeshHandle handle, std::span<const Vertex3D> vertices, std::span<const uint32_t> indices) noexcept = 0;

    [[nodiscard]] virtual MeshHandle create_dynamic_mesh(std::size_t max_vertices, std::size_t max_indices) = 0;
    virtual void update_dynamic_mesh(
        MeshHandle handle, std::span<const Vertex3D> vertices, std::span<const uint32_t> indices) noexcept = 0;

    [[nodiscard]] virtual TextureHandle create_texture_rgba8(
        uint32_t width, uint32_t height, const uint8_t* pixels, bool linear_filter = true) = 0;
    virtual void update_texture_rgba8(
        TextureHandle handle, uint32_t width, uint32_t height, const uint8_t* pixels) noexcept = 0;

    virtual void draw_scene_mesh(MeshHandle handle, const SceneUniforms& u, bool transparent = false) noexcept = 0;
    virtual void draw_fluid_mesh(
        MeshHandle handle, const SceneUniforms& u, Vec4 tint, bool bullet_time, float style_glow = 0.0f) noexcept = 0;
    virtual void draw_particle_mesh(MeshHandle handle, const SceneUniforms& u) noexcept = 0;
    virtual void draw_splat_mesh(MeshHandle handle, const SceneUniforms& u) noexcept = 0;
    virtual void draw_wet_tissue_mesh(MeshHandle handle, const SceneUniforms& u) noexcept = 0;
    virtual void draw_bunny_mesh(
        MeshHandle handle, TextureHandle face_tex, TextureHandle face_sdf_tex,
        const SceneUniforms& u, bool draw_outline = true) noexcept = 0;
    virtual void draw_wireframe_lines(
        MeshHandle handle, const SceneUniforms& u, Vec4 line_color, bool animate_breathing = false) noexcept = 0;
    virtual void draw_textured_3d_mesh(MeshHandle handle, TextureHandle tex, const SceneUniforms& u, bool transparent = false) noexcept = 0;
    virtual void draw_interior_mapping_mesh(
        MeshHandle handle, TextureHandle atlas_tex, const SceneUniforms& u,
        Vec3 sky_color, float night_mix) noexcept = 0;

    // 2D HUD / Safe-Frame & Textured Overlay (Font Atlas / Exhibition Art Card) passes
    virtual void draw_hud_triangles(std::span<const Vertex2D> vertices, int viewport_w, int viewport_h) noexcept = 0;
    virtual void draw_textured_triangles(
        TextureHandle texture, std::span<const Vertex2DTex> vertices, int viewport_w, int viewport_h) noexcept = 0;
};

static_assert(sizeof(Vertex3D) == 48, "Vertex3D must remain tightly packed");
static_assert(sizeof(Vertex2D) == 24, "Vertex2D must remain tightly packed");
static_assert(sizeof(Vertex2DTex) == 32, "Vertex2DTex must remain tightly packed");

} // namespace gp::rhi
