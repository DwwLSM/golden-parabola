#pragma once
// =============================================================================
// src/rhi/rhi_gl.hpp — OpenGL 3.3 / 4.1 Core & WebGL 2 RHI Implementation
// =============================================================================
// 1. State Invariants:
//    - Loads ONLY the minimal ~30 OpenGL 3.3 Core / ES 3.0 entry points needed
//      via SDL_GL_GetProcAddress (Desktop) or native <GLES3/gl3.h> (Emscripten)
//      and <OpenGL/gl3.h> (macOS) — zero heavy GLAD generator bloat.
//    - Shader compilation & link errors are returned as human-readable Result
//      diagnostics naming the failing shader stage and GL info log.
// 2. Ownership & Boundaries:
//    - Exclusively owns all GL VAO/VBO/EBO/Texture/Program object IDs; releases
//      all resources deterministically on shutdown().
// 3. Concurrency & Performance Contract:
//    - Main render thread only; dynamic fluid/HUD/font uploads use
//      glBufferSubData on pre-allocated VBOs (zero per-frame heap/GPU alloc).
// 4. Anti-Patterns / Do-Not List:
//    - NEVER leak raw GL types or headers into `src/core/`.
//    - NEVER ignore shader compilation errors silently.
// =============================================================================

#include "rhi.hpp"
#include "shaders.hpp"

#include <SDL3/SDL.h>

#if defined(__EMSCRIPTEN__) || defined(GP_PLATFORM_WEB)
#include <GLES3/gl3.h>
#define GP_GL_NATIVE_PROCS 1
#elif defined(__APPLE__)
#include <OpenGL/gl3.h>
#define GP_GL_NATIVE_PROCS 1
#else
#include <SDL3/SDL_opengl.h>
#define GP_GL_NATIVE_PROCS 0
#endif

#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

namespace gp::rhi {

namespace gl_loader {

#if !GP_GL_NATIVE_PROCS
struct Procs {
    PFNGLCREATESHADERPROC CreateShader{nullptr};
    PFNGLSHADERSOURCEPROC ShaderSource{nullptr};
    PFNGLCOMPILESHADERPROC CompileShader{nullptr};
    PFNGLGETSHADERIVPROC GetShaderiv{nullptr};
    PFNGLGETSHADERINFOLOGPROC GetShaderInfoLog{nullptr};
    PFNGLDELETESHADERPROC DeleteShader{nullptr};
    PFNGLCREATEPROGRAMPROC CreateProgram{nullptr};
    PFNGLATTACHSHADERPROC AttachShader{nullptr};
    PFNGLLINKPROGRAMPROC LinkProgram{nullptr};
    PFNGLGETPROGRAMIVPROC GetProgramiv{nullptr};
    PFNGLGETPROGRAMINFOLOGPROC GetProgramInfoLog{nullptr};
    PFNGLDELETEPROGRAMPROC DeleteProgram{nullptr};
    PFNGLUSEPROGRAMPROC UseProgram{nullptr};
    PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation{nullptr};
    PFNGLUNIFORM1IPROC Uniform1i{nullptr};
    PFNGLUNIFORM1FPROC Uniform1f{nullptr};
    PFNGLUNIFORM2FPROC Uniform2f{nullptr};
    PFNGLUNIFORM3FPROC Uniform3f{nullptr};
    PFNGLUNIFORM4FPROC Uniform4f{nullptr};
    PFNGLUNIFORMMATRIX4FVPROC UniformMatrix4fv{nullptr};
    PFNGLACTIVETEXTUREPROC ActiveTexture{nullptr};
    PFNGLGENVERTEXARRAYSPROC GenVertexArrays{nullptr};
    PFNGLBINDVERTEXARRAYPROC BindVertexArray{nullptr};
    PFNGLDELETEVERTEXARRAYSPROC DeleteVertexArrays{nullptr};
    PFNGLGENBUFFERSPROC GenBuffers{nullptr};
    PFNGLBINDBUFFERPROC BindBuffer{nullptr};
    PFNGLBUFFERDATAPROC BufferData{nullptr};
    PFNGLBUFFERSUBDATAPROC BufferSubData{nullptr};
    PFNGLDELETEBUFFERSPROC DeleteBuffers{nullptr};
    PFNGLENABLEVERTEXATTRIBARRAYPROC EnableVertexAttribArray{nullptr};
    PFNGLVERTEXATTRIBPOINTERPROC VertexAttribPointer{nullptr};
    PFNGLGENFRAMEBUFFERSPROC GenFramebuffers{nullptr};
    PFNGLBINDFRAMEBUFFERPROC BindFramebuffer{nullptr};
    PFNGLFRAMEBUFFERTEXTURE2DPROC FramebufferTexture2D{nullptr};
    PFNGLGENRENDERBUFFERSPROC GenRenderbuffers{nullptr};
    PFNGLBINDRENDERBUFFERPROC BindRenderbuffer{nullptr};
    PFNGLRENDERBUFFERSTORAGEPROC RenderbufferStorage{nullptr};
    PFNGLFRAMEBUFFERRENDERBUFFERPROC FramebufferRenderbuffer{nullptr};
    PFNGLCHECKFRAMEBUFFERSTATUSPROC CheckFramebufferStatus{nullptr};
    PFNGLDELETEFRAMEBUFFERSPROC DeleteFramebuffers{nullptr};
    PFNGLDELETERENDERBUFFERSPROC DeleteRenderbuffers{nullptr};
    PFNGLDRAWBUFFERSPROC DrawBuffers{nullptr};

    template <typename Fn>
    static bool load_one(Fn& dst, const char* name) noexcept {
        dst = reinterpret_cast<Fn>(SDL_GL_GetProcAddress(name));
        return dst != nullptr;
    }

    [[nodiscard]] Result<void> load_all() {
        bool ok = true;
        ok &= load_one(CreateShader, "glCreateShader");
        ok &= load_one(ShaderSource, "glShaderSource");
        ok &= load_one(CompileShader, "glCompileShader");
        ok &= load_one(GetShaderiv, "glGetShaderiv");
        ok &= load_one(GetShaderInfoLog, "glGetShaderInfoLog");
        ok &= load_one(DeleteShader, "glDeleteShader");
        ok &= load_one(CreateProgram, "glCreateProgram");
        ok &= load_one(AttachShader, "glAttachShader");
        ok &= load_one(LinkProgram, "glLinkProgram");
        ok &= load_one(GetProgramiv, "glGetProgramiv");
        ok &= load_one(GetProgramInfoLog, "glGetProgramInfoLog");
        ok &= load_one(DeleteProgram, "glDeleteProgram");
        ok &= load_one(UseProgram, "glUseProgram");
        ok &= load_one(GetUniformLocation, "glGetUniformLocation");
        ok &= load_one(Uniform1i, "glUniform1i");
        ok &= load_one(Uniform1f, "glUniform1f");
        ok &= load_one(Uniform2f, "glUniform2f");
        ok &= load_one(Uniform3f, "glUniform3f");
        ok &= load_one(Uniform4f, "glUniform4f");
        ok &= load_one(UniformMatrix4fv, "glUniformMatrix4fv");
        ok &= load_one(ActiveTexture, "glActiveTexture");
        ok &= load_one(GenVertexArrays, "glGenVertexArrays");
        ok &= load_one(BindVertexArray, "glBindVertexArray");
        ok &= load_one(DeleteVertexArrays, "glDeleteVertexArrays");
        ok &= load_one(GenBuffers, "glGenBuffers");
        ok &= load_one(BindBuffer, "glBindBuffer");
        ok &= load_one(BufferData, "glBufferData");
        ok &= load_one(BufferSubData, "glBufferSubData");
        ok &= load_one(DeleteBuffers, "glDeleteBuffers");
        ok &= load_one(EnableVertexAttribArray, "glEnableVertexAttribArray");
        ok &= load_one(VertexAttribPointer, "glVertexAttribPointer");
        // Optional core GL 3.3 FBO procs for conditional Stage 2+ post-processing (graceful fallback if null)
        (void)load_one(GenFramebuffers, "glGenFramebuffers");
        (void)load_one(BindFramebuffer, "glBindFramebuffer");
        (void)load_one(FramebufferTexture2D, "glFramebufferTexture2D");
        (void)load_one(GenRenderbuffers, "glGenRenderbuffers");
        (void)load_one(BindRenderbuffer, "glBindRenderbuffer");
        (void)load_one(RenderbufferStorage, "glRenderbufferStorage");
        (void)load_one(FramebufferRenderbuffer, "glFramebufferRenderbuffer");
        (void)load_one(CheckFramebufferStatus, "glCheckFramebufferStatus");
        (void)load_one(DeleteFramebuffers, "glDeleteFramebuffers");
        (void)load_one(DeleteRenderbuffers, "glDeleteRenderbuffers");
        (void)load_one(DrawBuffers, "glDrawBuffers");
        if (!ok) {
            return Result<void>::err("Failed to resolve required OpenGL 3.3 Core entry points via SDL_GL_GetProcAddress");
        }
        return Result<void>::ok();
    }
};
#endif

} // namespace gl_loader

class GlRenderBackend final : public IRenderBackend {
public:
    ~GlRenderBackend() override { shutdown(); }

    [[nodiscard]] Result<void> init() override {
#if !GP_GL_NATIVE_PROCS
        auto loaded = fn_.load_all();
        if (!loaded) return loaded;
#endif
        auto p1 = build_program("SceneToon", shaders::kSceneVertBody, shaders::kSceneFragBody);
        if (!p1) return Result<void>::err(p1.error());
        prog_scene_ = p1.value();

        auto p2 = build_program("FluidRibbon", shaders::kFluidVertBody, shaders::kFluidFragBody);
        if (!p2) return Result<void>::err(p2.error());
        prog_fluid_ = p2.value();

        auto p3 = build_program("Hud2D", shaders::kHudVertBody, shaders::kHudFragBody);
        if (!p3) return Result<void>::err(p3.error());
        prog_hud_ = p3.value();

        auto p4 = build_program("Tex2D", shaders::kTex2DVertBody, shaders::kTex2DFragBody);
        if (!p4) return Result<void>::err(p4.error());
        prog_tex2d_ = p4.value();

        auto p5 = build_program("FluidParticle", shaders::kParticleVertBody, shaders::kParticleFragBody);
        if (!p5) return Result<void>::err(p5.error());
        prog_particle_ = p5.value();

        auto p6 = build_program("WetSplat", shaders::kSplatVertBody, shaders::kSplatFragBody);
        if (!p6) return Result<void>::err(p6.error());
        prog_splat_ = p6.value();

        auto p7 = build_program("WetTissue", shaders::kSplatVertBody, shaders::kWetTissueFragBody);
        if (!p7) return Result<void>::err(p7.error());
        prog_wet_tissue_ = p7.value();

        auto p8 = build_program("BunnyCharacter", shaders::kBunnyVertBody, shaders::kBunnyFragBody);
        if (!p8) return Result<void>::err(p8.error());
        prog_bunny_ = p8.value();

        auto p8d = build_program("BunnyDepth", shaders::kBunnyDepthVertBody, shaders::kBunnyDepthFragBody);
        if (!p8d) return Result<void>::err(p8d.error());
        prog_bunny_depth_ = p8d.value();

        auto p8b = build_program("BunnyOutline", shaders::kBunnyOutlineVertBody, shaders::kBunnyOutlineFragBody);
        if (!p8b) return Result<void>::err(p8b.error());
        prog_bunny_outline_ = p8b.value();

        auto p8w = build_program("Wireframe", shaders::kWireframeVertBody, shaders::kWireframeFragBody);
        if (!p8w) return Result<void>::err(p8w.error());
        prog_wireframe_ = p8w.value();

        auto p9 = build_program("TexturedScene3D", shaders::kSceneVertBody, shaders::kTex3DFragBody);
        if (!p9) return Result<void>::err(p9.error());
        prog_tex3d_ = p9.value();

        auto p10 = build_program("InteriorMap", shaders::kInteriorMapVertBody, shaders::kInteriorMapFragBody);
        if (!p10) return Result<void>::err(p10.error());
        prog_interior_map_ = p10.value();

        auto p11 = build_program("PostUncanny", shaders::kPostVertBody, shaders::kPostFragBody);
        if (!p11) return Result<void>::err(p11.error());
        prog_post_ = p11.value();

        u_scene_vp_ = get_loc(prog_scene_, "uViewProj");
        u_scene_model_ = get_loc(prog_scene_, "uModel");
        u_scene_ldir_ = get_loc(prog_scene_, "uLightDir");
        u_scene_lcol_ = get_loc(prog_scene_, "uLightColor");
        u_scene_amb_ = get_loc(prog_scene_, "uAmbientColor");
        u_scene_emg_ = get_loc(prog_scene_, "uEmergencyGreen");
        u_scene_llvl_ = get_loc(prog_scene_, "uLightLevel");
        u_scene_gloss_ = get_loc(prog_scene_, "uGlossiness");
        u_scene_hl_ = get_loc(prog_scene_, "uHighlightBoost");
        u_scene_dbg_ = get_loc(prog_scene_, "uDebugView");
        u_scene_anom_ = get_loc(prog_scene_, "uAnomalyLevel");
        u_scene_npr2d_ = get_loc(prog_scene_, "uNpr2dMix");
        u_scene_dawn_ = get_loc(prog_scene_, "uDawnMix");

        u_fluid_vp_ = get_loc(prog_fluid_, "uViewProj");
        u_fluid_model_ = get_loc(prog_fluid_, "uModel");
        u_fluid_cam_ = get_loc(prog_fluid_, "uCamPos");
        u_fluid_ldir_ = get_loc(prog_fluid_, "uLightDir");
        u_fluid_tint_ = get_loc(prog_fluid_, "uTint");
        u_fluid_time_ = get_loc(prog_fluid_, "uTime");
        u_fluid_llvl_ = get_loc(prog_fluid_, "uLightLevel");
        u_fluid_bt_ = get_loc(prog_fluid_, "uBulletTime");
        u_fluid_style_ = get_loc(prog_fluid_, "uStyleGlow");

        u_part_vp_ = get_loc(prog_particle_, "uViewProj");
        u_part_model_ = get_loc(prog_particle_, "uModel");
        u_part_llvl_ = get_loc(prog_particle_, "uLightLevel");

        u_splat_vp_ = get_loc(prog_splat_, "uViewProj");
        u_splat_model_ = get_loc(prog_splat_, "uModel");
        u_splat_cam_ = get_loc(prog_splat_, "uCamPos");
        u_splat_ldir_ = get_loc(prog_splat_, "uLightDir");
        u_splat_llvl_ = get_loc(prog_splat_, "uLightLevel");

        u_wtis_vp_ = get_loc(prog_wet_tissue_, "uViewProj");
        u_wtis_model_ = get_loc(prog_wet_tissue_, "uModel");
        u_wtis_cam_ = get_loc(prog_wet_tissue_, "uCamPos");
        u_wtis_ldir_ = get_loc(prog_wet_tissue_, "uLightDir");
        u_wtis_llvl_ = get_loc(prog_wet_tissue_, "uLightLevel");

        u_bunny_vp_ = get_loc(prog_bunny_, "uViewProj");
        u_bunny_model_ = get_loc(prog_bunny_, "uModel");
        u_bunny_time_ = get_loc(prog_bunny_, "uTime");
        u_bunny_cam_ = get_loc(prog_bunny_, "uCamPos");
        u_bunny_ldir_ = get_loc(prog_bunny_, "uLightDir");
        u_bunny_lcol_ = get_loc(prog_bunny_, "uLightColor");
        u_bunny_amb_ = get_loc(prog_bunny_, "uAmbientColor");
        u_bunny_llvl_ = get_loc(prog_bunny_, "uLightLevel");
        u_bunny_hl_ = get_loc(prog_bunny_, "uHighlightBoost");
        u_bunny_face_tex_ = get_loc(prog_bunny_, "uFaceTex");
        u_bunny_face_sdf_tex_ = get_loc(prog_bunny_, "uFaceSdfTex");
        u_bunny_cdepth_tex_ = get_loc(prog_bunny_, "uContactDepthTex");
        u_bunny_has_cdepth_ = get_loc(prog_bunny_, "uHasContactDepth");
        u_bunny_dbg_ = get_loc(prog_bunny_, "uDebugView");
        u_bunny_cel_lo_ = get_loc(prog_bunny_, "uSkinCelLo");
        u_bunny_cel_hi_ = get_loc(prog_bunny_, "uSkinCelHi");
        u_bunny_cel_dark_ = get_loc(prog_bunny_, "uSkinCelDark");
        u_bunny_cl_ylo0_ = get_loc(prog_bunny_, "uCleavageYLo0");
        u_bunny_cl_ylo1_ = get_loc(prog_bunny_, "uCleavageYLo1");
        u_bunny_cl_yhi0_ = get_loc(prog_bunny_, "uCleavageYHi0");
        u_bunny_cl_yhi1_ = get_loc(prog_bunny_, "uCleavageYHi1");
        u_bunny_cl_xin_ = get_loc(prog_bunny_, "uCleavageXInner");
        u_bunny_cl_xout_ = get_loc(prog_bunny_, "uCleavageXOuter");
        u_bunny_cl_ao_ = get_loc(prog_bunny_, "uCleavageAoStrength");
        u_bunny_cl_line_en_ = get_loc(prog_bunny_, "uCleavageLineEnabled");
        u_bunny_cl_line_dark_ = get_loc(prog_bunny_, "uCleavageLineDarkness");
        u_bunny_cl_line_opa_ = get_loc(prog_bunny_, "uCleavageLineOpacity");
        u_bunny_cl_line_w_ = get_loc(prog_bunny_, "uCleavageLineWidth");
        u_bunny_cl_line_fth_ = get_loc(prog_bunny_, "uCleavageLineFeather");
        u_bunny_cl_line_ylo_ = get_loc(prog_bunny_, "uCleavageLineYLo");
        u_bunny_cl_line_yhi_ = get_loc(prog_bunny_, "uCleavageLineYHi");
        u_bunny_ap_line_en_ = get_loc(prog_bunny_, "uArmpitLineEnabled");
        u_bunny_ap_line_dark_ = get_loc(prog_bunny_, "uArmpitLineDarkness");
        u_bunny_ap_line_opa_ = get_loc(prog_bunny_, "uArmpitLineOpacity");
        u_bunny_ap_line_w_ = get_loc(prog_bunny_, "uArmpitLineWidth");
        u_bunny_ap_line_fth_ = get_loc(prog_bunny_, "uArmpitLineFeather");
        u_bunny_arm_raise_ = get_loc(prog_bunny_, "uArmPoseRaise");
        u_bunny_uc_nblend_ = get_loc(prog_bunny_, "uUpperChestNormalBlend");
        u_bunny_body_yscale_ = get_loc(prog_bunny_, "uBodyYScale");
        u_bunny_spine_sway_x_ = get_loc(prog_bunny_, "uSpineSwayX");
        u_bunny_spine_sway_z_ = get_loc(prog_bunny_, "uSpineSwayZ");

        u_bdep_vp_ = get_loc(prog_bunny_depth_, "uViewProj");
        u_bdep_model_ = get_loc(prog_bunny_depth_, "uModel");
        u_bdep_time_ = get_loc(prog_bunny_depth_, "uTime");

        u_bout_vp_ = get_loc(prog_bunny_outline_, "uViewProj");
        u_bout_model_ = get_loc(prog_bunny_outline_, "uModel");
        u_bout_cam_ = get_loc(prog_bunny_outline_, "uCamPos");
        u_bout_time_ = get_loc(prog_bunny_outline_, "uTime");
        u_bout_llvl_ = get_loc(prog_bunny_outline_, "uLightLevel");
        u_bout_hl_ = get_loc(prog_bunny_outline_, "uHighlightBoost");
        u_bout_width_ = get_loc(prog_bunny_outline_, "uOutlineWidthM");
        u_bout_mask_fc_ = get_loc(prog_bunny_outline_, "uOutlineMaskFrontChest");

        u_wire_vp_ = get_loc(prog_wireframe_, "uViewProj");
        u_wire_model_ = get_loc(prog_wireframe_, "uModel");
        u_wire_time_ = get_loc(prog_wireframe_, "uTime");
        u_wire_anim_ = get_loc(prog_wireframe_, "uAnimateBreathing");
        u_wire_col_ = get_loc(prog_wireframe_, "uWireColor");

        u_tex3d_vp_ = get_loc(prog_tex3d_, "uViewProj");
        u_tex3d_model_ = get_loc(prog_tex3d_, "uModel");
        u_tex3d_ldir_ = get_loc(prog_tex3d_, "uLightDir");
        u_tex3d_lcol_ = get_loc(prog_tex3d_, "uLightColor");
        u_tex3d_amb_ = get_loc(prog_tex3d_, "uAmbientColor");
        u_tex3d_llvl_ = get_loc(prog_tex3d_, "uLightLevel");
        u_tex3d_hl_ = get_loc(prog_tex3d_, "uHighlightBoost");
        u_tex3d_tex_ = get_loc(prog_tex3d_, "uTex");
        u_tex3d_anom_ = get_loc(prog_tex3d_, "uAnomalyLevel");
        u_tex3d_time_ = get_loc(prog_tex3d_, "uTime");

        u_im_vp_ = get_loc(prog_interior_map_, "uViewProj");
        u_im_model_ = get_loc(prog_interior_map_, "uModel");
        u_im_cam_ = get_loc(prog_interior_map_, "uCamPos");
        u_im_ldir_ = get_loc(prog_interior_map_, "uLightDir");
        u_im_lcol_ = get_loc(prog_interior_map_, "uLightColor");
        u_im_amb_ = get_loc(prog_interior_map_, "uAmbientColor");
        u_im_sky_ = get_loc(prog_interior_map_, "uSkyColor");
        u_im_night_ = get_loc(prog_interior_map_, "uNightMix");
        u_im_llvl_ = get_loc(prog_interior_map_, "uLightLevel");
        u_im_time_ = get_loc(prog_interior_map_, "uTime");
        u_im_atlas_ = get_loc(prog_interior_map_, "uAtlasTex");
        u_im_anom_ = get_loc(prog_interior_map_, "uAnomalyLevel");
        u_im_npr2d_ = get_loc(prog_interior_map_, "uNpr2dMix");
        u_im_cam_fwd_ = get_loc(prog_interior_map_, "uCamFwd");

        u_post_tex_ = get_loc(prog_post_, "uSceneTex");
        u_post_texel_ = get_loc(prog_post_, "uTexelSize");
        u_post_anom_ = get_loc(prog_post_, "uAnomalyLevel");
        u_post_prox_ = get_loc(prog_post_, "uZoneProx");
        u_post_time_ = get_loc(prog_post_, "uTime");
        u_post_dawn_ = get_loc(prog_post_, "uDawnMix");

        gl_gen_vaos(1, &post_vao_);

        u_hud_vp_ = get_loc(prog_hud_, "uViewport");
        u_tex2d_vp_ = get_loc(prog_tex2d_, "uViewport");
        u_tex2d_tex_ = get_loc(prog_tex2d_, "uTex");

        // Pre-allocate dynamic 2D solid HUD VAO/VBO
        gl_gen_vaos(1, &hud_vao_);
        gl_gen_bufs(1, &hud_vbo_);
        gl_bind_vao(hud_vao_);
        gl_bind_buf(GL_ARRAY_BUFFER, hud_vbo_);
        gl_buf_data(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(kMaxHudVerts * sizeof(Vertex2D)), nullptr, GL_DYNAMIC_DRAW);
        gl_enable_attr(0);
        gl_attr_ptr(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2D), reinterpret_cast<const void*>(offsetof(Vertex2D, pos)));
        gl_enable_attr(1);
        gl_attr_ptr(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex2D), reinterpret_cast<const void*>(offsetof(Vertex2D, color)));

        // Pre-allocate dynamic 2D textured quad VAO/VBO (Font Atlas + Exhibition Art Card)
        gl_gen_vaos(1, &tex2d_vao_);
        gl_gen_bufs(1, &tex2d_vbo_);
        gl_bind_vao(tex2d_vao_);
        gl_bind_buf(GL_ARRAY_BUFFER, tex2d_vbo_);
        gl_buf_data(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(kMaxTexVerts * sizeof(Vertex2DTex)), nullptr, GL_DYNAMIC_DRAW);
        gl_enable_attr(0);
        gl_attr_ptr(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2DTex), reinterpret_cast<const void*>(offsetof(Vertex2DTex, pos)));
        gl_enable_attr(1);
        gl_attr_ptr(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2DTex), reinterpret_cast<const void*>(offsetof(Vertex2DTex, uv)));
        gl_enable_attr(2);
        gl_attr_ptr(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex2DTex), reinterpret_cast<const void*>(offsetof(Vertex2DTex, color)));
        gl_bind_vao(0);

        initialized_ = true;
        return Result<void>::ok();
    }

    void shutdown() noexcept override {
        if (!initialized_) return;
        for (auto& m : meshes_) {
            if (m.vao) gl_del_vaos(1, &m.vao);
            if (m.vbo) gl_del_bufs(1, &m.vbo);
            if (m.ebo) gl_del_bufs(1, &m.ebo);
        }
        meshes_.clear();
        for (auto& t : textures_) {
            if (t.gl_id) glDeleteTextures(1, &t.gl_id);
        }
        textures_.clear();
        if (hud_vao_) { gl_del_vaos(1, &hud_vao_); hud_vao_ = 0; }
        if (hud_vbo_) { gl_del_bufs(1, &hud_vbo_); hud_vbo_ = 0; }
        if (tex2d_vao_) { gl_del_vaos(1, &tex2d_vao_); tex2d_vao_ = 0; }
        if (tex2d_vbo_) { gl_del_bufs(1, &tex2d_vbo_); tex2d_vbo_ = 0; }
        if (post_vao_) { gl_del_vaos(1, &post_vao_); post_vao_ = 0; }
        destroy_post_fbo();
        destroy_contact_depth_fbo();
        if (prog_scene_) { gl_del_prog(prog_scene_); prog_scene_ = 0; }
        if (prog_fluid_) { gl_del_prog(prog_fluid_); prog_fluid_ = 0; }
        if (prog_particle_) { gl_del_prog(prog_particle_); prog_particle_ = 0; }
        if (prog_splat_) { gl_del_prog(prog_splat_); prog_splat_ = 0; }
        if (prog_wet_tissue_) { gl_del_prog(prog_wet_tissue_); prog_wet_tissue_ = 0; }
        if (prog_bunny_) { gl_del_prog(prog_bunny_); prog_bunny_ = 0; }
        if (prog_bunny_depth_) { gl_del_prog(prog_bunny_depth_); prog_bunny_depth_ = 0; }
        if (prog_bunny_outline_) { gl_del_prog(prog_bunny_outline_); prog_bunny_outline_ = 0; }
        if (prog_wireframe_) { gl_del_prog(prog_wireframe_); prog_wireframe_ = 0; }
        if (prog_tex3d_) { gl_del_prog(prog_tex3d_); prog_tex3d_ = 0; }
        if (prog_interior_map_) { gl_del_prog(prog_interior_map_); prog_interior_map_ = 0; }
        if (prog_post_) { gl_del_prog(prog_post_); prog_post_ = 0; }
        if (prog_hud_) { gl_del_prog(prog_hud_); prog_hud_ = 0; }
        if (prog_tex2d_) { gl_del_prog(prog_tex2d_); prog_tex2d_ = 0; }
        initialized_ = false;
    }

    void begin_frame(int viewport_w, int viewport_h, Vec4 clear_color) noexcept override {
        const int vw = viewport_w > 0 ? viewport_w : 1;
        const int vh = viewport_h > 0 ? viewport_h : 1;
        cur_vp_w_ = vw;
        cur_vp_h_ = vh;
        post_fbo_active_ = false;
        if (has_fbo_support()) gl_bind_fbo(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, vw, vh);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glDisable(GL_CULL_FACE);
        glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    bool begin_scene_post_target(int viewport_w, int viewport_h, Vec4 clear_color) noexcept override {
        const int vw = viewport_w > 0 ? viewport_w : 1;
        const int vh = viewport_h > 0 ? viewport_h : 1;
        cur_vp_w_ = vw;
        cur_vp_h_ = vh;
        if (!has_fbo_support() || !prog_post_ || !ensure_post_fbo(vw, vh)) {
            begin_frame(vw, vh, clear_color);
            return false;
        }
        gl_bind_fbo(GL_FRAMEBUFFER, post_fbo_);
        post_fbo_active_ = true;
        glViewport(0, 0, vw, vh);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glDisable(GL_CULL_FACE);
        glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        return true;
    }

    void present_scene_post_pass(
        int viewport_w, int viewport_h,
        float anomaly_level, float zone_prox, float time_sec, float dawn_mix) noexcept override
    {
        if (!post_fbo_active_) return;
        const int vw = viewport_w > 0 ? viewport_w : 1;
        const int vh = viewport_h > 0 ? viewport_h : 1;
        // STRICT INVARIANT: Always restore default framebuffer 0 + exact viewport BEFORE 2D HUD!
        gl_bind_fbo(GL_FRAMEBUFFER, 0);
        post_fbo_active_ = false;
        glViewport(0, 0, vw, vh);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);

        gl_use_prog(prog_post_);
        gl_active_tex(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, post_color_tex_);
        gl_uni_1i(u_post_tex_, 0);
        gl_uni_2f(u_post_texel_, 1.0f / static_cast<float>(vw), 1.0f / static_cast<float>(vh));
        gl_uni_1f(u_post_anom_, anomaly_level);
        gl_uni_1f(u_post_prox_, zone_prox);
        gl_uni_1f(u_post_time_, time_sec);
        gl_uni_1f(u_post_dawn_, dawn_mix);

        gl_bind_vao(post_vao_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        gl_bind_vao(0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glEnable(GL_DEPTH_TEST);
    }

    void end_frame() noexcept override {
        gl_bind_vao(0);
        gl_use_prog(0);
    }

    [[nodiscard]] MeshHandle create_static_mesh(
        std::span<const Vertex3D> vertices, std::span<const uint32_t> indices) override
    {
        GpuMesh gm{};
        gm.index_count = static_cast<GLsizei>(indices.size());
        gm.max_vertices = vertices.size();
        gm.max_indices = indices.size();
        setup_mesh_buffers(gm, vertices.data(), vertices.size(), indices.data(), indices.size(), GL_STATIC_DRAW);
        meshes_.push_back(gm);
        return MeshHandle{static_cast<uint32_t>(meshes_.size())};
    }

    void replace_static_mesh(
        MeshHandle handle, std::span<const Vertex3D> vertices, std::span<const uint32_t> indices) noexcept override
    {
        if (!handle.valid() || handle.id > meshes_.size()) return;
        auto& gm = meshes_[handle.id - 1u];
        gm.index_count = static_cast<GLsizei>(indices.size());
        gm.max_vertices = vertices.size();
        gm.max_indices = indices.size();
        gl_bind_vao(gm.vao);
        gl_bind_buf(GL_ARRAY_BUFFER, gm.vbo);
        gl_buf_data(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex3D)), vertices.data(), GL_STATIC_DRAW);
        gl_bind_buf(GL_ELEMENT_ARRAY_BUFFER, gm.ebo);
        gl_buf_data(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size() * sizeof(uint32_t)), indices.data(), GL_STATIC_DRAW);
        gl_bind_vao(0);
    }

    [[nodiscard]] MeshHandle create_dynamic_mesh(std::size_t max_vertices, std::size_t max_indices) override {
        GpuMesh gm{};
        gm.index_count = 0;
        gm.max_vertices = max_vertices;
        gm.max_indices = max_indices;
        setup_mesh_buffers(gm, nullptr, max_vertices, nullptr, max_indices, GL_DYNAMIC_DRAW);
        meshes_.push_back(gm);
        return MeshHandle{static_cast<uint32_t>(meshes_.size())};
    }

    void update_dynamic_mesh(
        MeshHandle handle, std::span<const Vertex3D> vertices, std::span<const uint32_t> indices) noexcept override
    {
        if (!handle.valid() || handle.id > meshes_.size()) return;
        auto& gm = meshes_[handle.id - 1u];
        const std::size_t vc = vertices.size() < gm.max_vertices ? vertices.size() : gm.max_vertices;
        const std::size_t ic = indices.size() < gm.max_indices ? indices.size() : gm.max_indices;
        gm.index_count = static_cast<GLsizei>(ic);
        if (vc == 0u || ic == 0u) return;

        // Bind gm.vao (never leave another mesh's VAO bound when touching GL_ELEMENT_ARRAY_BUFFER!)
        gl_bind_vao(gm.vao);
        gl_bind_buf(GL_ARRAY_BUFFER, gm.vbo);
        gl_buf_sub(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(vc * sizeof(Vertex3D)), vertices.data());
        gl_bind_buf(GL_ELEMENT_ARRAY_BUFFER, gm.ebo);
        gl_buf_sub(GL_ELEMENT_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(ic * sizeof(uint32_t)), indices.data());
        gl_bind_vao(0);
    }

    [[nodiscard]] TextureHandle create_texture_rgba8(
        uint32_t width, uint32_t height, const uint8_t* pixels, bool linear_filter = true) override
    {
        GpuTexture gt{};
        gt.width = width;
        gt.height = height;
        glGenTextures(1, &gt.gl_id);
        glBindTexture(GL_TEXTURE_2D, gt.gl_id);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        const GLint flt = linear_filter ? GL_LINEAR : GL_NEAREST;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, flt);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, flt);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8,
                     static_cast<GLsizei>(width), static_cast<GLsizei>(height),
                     0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glBindTexture(GL_TEXTURE_2D, 0);
        textures_.push_back(gt);
        return TextureHandle{static_cast<uint32_t>(textures_.size())};
    }

    void update_texture_rgba8(
        TextureHandle handle, uint32_t width, uint32_t height, const uint8_t* pixels) noexcept override
    {
        if (!handle.valid() || handle.id > textures_.size() || !pixels) return;
        auto& gt = textures_[handle.id - 1u];
        glBindTexture(GL_TEXTURE_2D, gt.gl_id);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        if (gt.width == width && gt.height == height) {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
                            static_cast<GLsizei>(width), static_cast<GLsizei>(height),
                            GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        } else {
            gt.width = width;
            gt.height = height;
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8,
                         static_cast<GLsizei>(width), static_cast<GLsizei>(height),
                         0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        }
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    void draw_scene_mesh(MeshHandle handle, const SceneUniforms& u, bool transparent = false) noexcept override {
        if (!handle.valid() || handle.id > meshes_.size()) return;
        const auto& gm = meshes_[handle.id - 1u];
        if (gm.index_count <= 0) return;

        if (transparent) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
        } else {
            glDisable(GL_BLEND);
            glDepthMask(GL_TRUE);
        }

        gl_use_prog(prog_scene_);
        gl_uni_mat4(u_scene_vp_, u.view_proj.m);
        gl_uni_mat4(u_scene_model_, u.model.m);
        gl_uni_3f(u_scene_ldir_, u.light_dir.x, u.light_dir.y, u.light_dir.z);
        gl_uni_3f(u_scene_lcol_, u.light_color.x, u.light_color.y, u.light_color.z);
        gl_uni_3f(u_scene_amb_, u.ambient_color.x, u.ambient_color.y, u.ambient_color.z);
        gl_uni_3f(u_scene_emg_, u.emergency_green.x, u.emergency_green.y, u.emergency_green.z);
        gl_uni_1f(u_scene_llvl_, u.light_level);
        gl_uni_1f(u_scene_gloss_, u.glossiness);
        gl_uni_1f(u_scene_hl_, u.highlight_boost);
        gl_uni_1i(u_scene_dbg_, u.debug_view);
        gl_uni_1f(u_scene_anom_, u.anomaly_level);
        gl_uni_1f(u_scene_npr2d_, u.npr_2d_mix);
        gl_uni_1f(u_scene_dawn_, u.dawn_mix);

        if (u.debug_view == 3) {
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(1.0f, 1.0f);
        }
        gl_bind_vao(gm.vao);
        glDrawElements(GL_TRIANGLES, gm.index_count, GL_UNSIGNED_INT, nullptr);
        gl_bind_vao(0);
        if (u.debug_view == 3) {
            glDisable(GL_POLYGON_OFFSET_FILL);
        }

        if (transparent) {
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
    }

    void draw_fluid_mesh(
        MeshHandle handle, const SceneUniforms& u, Vec4 tint, bool bullet_time, float style_glow = 0.0f) noexcept override
    {
        if (!handle.valid() || handle.id > meshes_.size()) return;
        const auto& gm = meshes_[handle.id - 1u];
        if (gm.index_count <= 0) return;

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        // Cull back faces of closed outward-CCW fluid tube for crisp single-layer translucency
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);

        gl_use_prog(prog_fluid_);
        gl_uni_mat4(u_fluid_vp_, u.view_proj.m);
        gl_uni_mat4(u_fluid_model_, u.model.m);
        gl_uni_3f(u_fluid_cam_, u.cam_pos.x, u.cam_pos.y, u.cam_pos.z);
        gl_uni_3f(u_fluid_ldir_, u.light_dir.x, u.light_dir.y, u.light_dir.z);
        gl_uni_4f(u_fluid_tint_, tint.x, tint.y, tint.z, tint.w);
        gl_uni_1f(u_fluid_time_, u.time_sec);
        gl_uni_1f(u_fluid_llvl_, u.light_level);
        gl_uni_1f(u_fluid_bt_, bullet_time ? 1.0f : 0.0f);
        gl_uni_1f(u_fluid_style_, style_glow);

        gl_bind_vao(gm.vao);
        glDrawElements(GL_TRIANGLES, gm.index_count, GL_UNSIGNED_INT, nullptr);
        gl_bind_vao(0);

        glDisable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    void draw_particle_mesh(MeshHandle handle, const SceneUniforms& u) noexcept override {
        if (!handle.valid() || handle.id > meshes_.size()) return;
        const auto& gm = meshes_[handle.id - 1u];
        if (gm.index_count <= 0) return;

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);

        gl_use_prog(prog_particle_);
        gl_uni_mat4(u_part_vp_, u.view_proj.m);
        gl_uni_mat4(u_part_model_, u.model.m);
        gl_uni_1f(u_part_llvl_, u.light_level);

        gl_bind_vao(gm.vao);
        glDrawElements(GL_TRIANGLES, gm.index_count, GL_UNSIGNED_INT, nullptr);
        gl_bind_vao(0);

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    void draw_splat_mesh(MeshHandle handle, const SceneUniforms& u) noexcept override {
        if (!handle.valid() || handle.id > meshes_.size()) return;
        const auto& gm = meshes_[handle.id - 1u];
        if (gm.index_count <= 0) return;

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);

        gl_use_prog(prog_splat_);
        gl_uni_mat4(u_splat_vp_, u.view_proj.m);
        gl_uni_mat4(u_splat_model_, u.model.m);
        gl_uni_3f(u_splat_cam_, u.cam_pos.x, u.cam_pos.y, u.cam_pos.z);
        gl_uni_3f(u_splat_ldir_, u.light_dir.x, u.light_dir.y, u.light_dir.z);
        gl_uni_1f(u_splat_llvl_, u.light_level);

        gl_bind_vao(gm.vao);
        glDrawElements(GL_TRIANGLES, gm.index_count, GL_UNSIGNED_INT, nullptr);
        gl_bind_vao(0);

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    void draw_wet_tissue_mesh(MeshHandle handle, const SceneUniforms& u) noexcept override {
        if (!handle.valid() || handle.id > meshes_.size()) return;
        const auto& gm = meshes_[handle.id - 1u];
        if (gm.index_count <= 0) return;

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);

        gl_use_prog(prog_wet_tissue_);
        gl_uni_mat4(u_wtis_vp_, u.view_proj.m);
        gl_uni_mat4(u_wtis_model_, u.model.m);
        gl_uni_3f(u_wtis_cam_, u.cam_pos.x, u.cam_pos.y, u.cam_pos.z);
        gl_uni_3f(u_wtis_ldir_, u.light_dir.x, u.light_dir.y, u.light_dir.z);
        gl_uni_1f(u_wtis_llvl_, u.light_level);

        gl_bind_vao(gm.vao);
        glDrawElements(GL_TRIANGLES, gm.index_count, GL_UNSIGNED_INT, nullptr);
        gl_bind_vao(0);

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    void draw_bunny_mesh(
        MeshHandle handle, TextureHandle face_tex, TextureHandle face_sdf_tex,
        const SceneUniforms& u, bool draw_outline = true) noexcept override
    {
        if (!handle.valid() || handle.id > meshes_.size()) return;
        const auto& gm = meshes_[handle.id - 1u];
        if (gm.index_count <= 0) return;

        // Layer 2 Depth Pre-Pass: render opaque character depth into dedicated readable GL_DEPTH_COMPONENT24
        // texture (zero feedback loop; WebGL2 + Desktop GL 3.3/4.1 Core safe; graceful fallback if unavailable)
        bool has_contact_depth = false;
        if (u.debug_view == 0 && prog_bunny_depth_ && has_contact_depth_support() &&
            cur_vp_w_ > 0 && cur_vp_h_ > 0 && ensure_contact_depth_fbo(cur_vp_w_, cur_vp_h_))
        {
            gl_bind_fbo(GL_FRAMEBUFFER, cs_depth_fbo_);
            glViewport(0, 0, cs_w_, cs_h_);
            glDisable(GL_BLEND);
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glDepthFunc(GL_LESS);
            glDisable(GL_CULL_FACE);
            glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            glClear(GL_DEPTH_BUFFER_BIT);

            gl_use_prog(prog_bunny_depth_);
            gl_uni_mat4(u_bdep_vp_, u.view_proj.m);
            gl_uni_mat4(u_bdep_model_, u.model.m);
            gl_uni_1f(u_bdep_time_, u.time_sec);
            gl_bind_vao(gm.vao);
            glDrawElements(GL_TRIANGLES, gm.index_count, GL_UNSIGNED_INT, nullptr);
            gl_bind_vao(0);

            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            gl_bind_fbo(GL_FRAMEBUFFER, post_fbo_active_ ? post_fbo_ : 0u);
            glViewport(0, 0, cur_vp_w_, cur_vp_h_);
            has_contact_depth = true;
        }

        // Blending enabled for CHANNEL F2 sheer tulle (every other channel emits alpha = 1.0)
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_TRUE);
        glDisable(GL_CULL_FACE);

        gl_use_prog(prog_bunny_);
        gl_uni_mat4(u_bunny_vp_, u.view_proj.m);
        gl_uni_mat4(u_bunny_model_, u.model.m);
        gl_uni_1f(u_bunny_time_, u.time_sec);
        gl_uni_3f(u_bunny_cam_, u.cam_pos.x, u.cam_pos.y, u.cam_pos.z);
        gl_uni_3f(u_bunny_ldir_, u.light_dir.x, u.light_dir.y, u.light_dir.z);
        gl_uni_3f(u_bunny_lcol_, u.light_color.x, u.light_color.y, u.light_color.z);
        gl_uni_3f(u_bunny_amb_, u.ambient_color.x, u.ambient_color.y, u.ambient_color.z);
        gl_uni_1f(u_bunny_llvl_, u.light_level);
        gl_uni_1f(u_bunny_hl_, u.highlight_boost);
        gl_uni_1i(u_bunny_dbg_, u.debug_view);
        gl_uni_1f(u_bunny_cel_lo_, u.char_shader.skin_cel_lo);
        gl_uni_1f(u_bunny_cel_hi_, u.char_shader.skin_cel_hi);
        gl_uni_1f(u_bunny_cel_dark_, u.char_shader.skin_cel_dark);
        gl_uni_1f(u_bunny_cl_ylo0_, u.char_shader.cleavage_y_lo0);
        gl_uni_1f(u_bunny_cl_ylo1_, u.char_shader.cleavage_y_lo1);
        gl_uni_1f(u_bunny_cl_yhi0_, u.char_shader.cleavage_y_hi0);
        gl_uni_1f(u_bunny_cl_yhi1_, u.char_shader.cleavage_y_hi1);
        gl_uni_1f(u_bunny_cl_xin_, u.char_shader.cleavage_x_inner);
        gl_uni_1f(u_bunny_cl_xout_, u.char_shader.cleavage_x_outer);
        gl_uni_1f(u_bunny_cl_ao_, u.char_shader.cleavage_ao_strength);
        gl_uni_1f(u_bunny_cl_line_en_, u.char_shader.cleavage_line_enabled ? 1.0f : 0.0f);
        gl_uni_1f(u_bunny_cl_line_dark_, u.char_shader.cleavage_line_darkness);
        gl_uni_1f(u_bunny_cl_line_opa_, u.char_shader.cleavage_line_opacity);
        gl_uni_1f(u_bunny_cl_line_w_, u.char_shader.cleavage_line_width);
        gl_uni_1f(u_bunny_cl_line_fth_, u.char_shader.cleavage_line_feather);
        gl_uni_1f(u_bunny_cl_line_ylo_, u.char_shader.cleavage_line_y_lo);
        gl_uni_1f(u_bunny_cl_line_yhi_, u.char_shader.cleavage_line_y_hi);
        gl_uni_1f(u_bunny_ap_line_en_, u.char_shader.armpit_line_enabled ? 1.0f : 0.0f);
        gl_uni_1f(u_bunny_ap_line_dark_, u.char_shader.armpit_line_darkness);
        gl_uni_1f(u_bunny_ap_line_opa_, u.char_shader.armpit_line_opacity);
        gl_uni_1f(u_bunny_ap_line_w_, u.char_shader.armpit_line_width);
        gl_uni_1f(u_bunny_ap_line_fth_, u.char_shader.armpit_line_feather);
        gl_uni_2f(u_bunny_arm_raise_, u.arm_pose_raise.x, u.arm_pose_raise.y);
        gl_uni_1f(u_bunny_uc_nblend_, u.char_shader.upper_chest_normal_blend);
        gl_uni_1f(u_bunny_body_yscale_, u.body_y_scale);
        gl_uni_1f(u_bunny_spine_sway_x_, u.spine_sway_x);
        gl_uni_1f(u_bunny_spine_sway_z_, u.spine_sway_z);

        if (face_tex.valid() && face_tex.id <= textures_.size()) {
            gl_active_tex(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, textures_[face_tex.id - 1u].gl_id);
            gl_uni_1i(u_bunny_face_tex_, 0);
        }
        if (face_sdf_tex.valid() && face_sdf_tex.id <= textures_.size()) {
            gl_active_tex(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, textures_[face_sdf_tex.id - 1u].gl_id);
            gl_uni_1i(u_bunny_face_sdf_tex_, 1);
        }
        if (has_contact_depth) {
            gl_active_tex(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, cs_depth_tex_);
            gl_uni_1i(u_bunny_cdepth_tex_, 2);
            gl_uni_1f(u_bunny_has_cdepth_, 1.0f);
        } else {
            gl_uni_1i(u_bunny_cdepth_tex_, 0);
            gl_uni_1f(u_bunny_has_cdepth_, 0.0f);
        }

        if (u.debug_view == 3) {
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(1.0f, 1.0f);
        }
        gl_bind_vao(gm.vao);
        glDrawElements(GL_TRIANGLES, gm.index_count, GL_UNSIGNED_INT, nullptr);
        if (u.debug_view == 3) {
            glDisable(GL_POLYGON_OFFSET_FILL);
        }

        // Pass 2: Lightweight Tinted Inverted-Hull Cartoon Outline (GL_FRONT culled, Final NPR only!)
        if (draw_outline && u.debug_view == 0 && u.char_shader.outline_width_mm > 0.001f && prog_bunny_outline_) {
            glDisable(GL_BLEND);
            glEnable(GL_CULL_FACE);
            glCullFace(GL_FRONT);
            glDepthFunc(GL_LEQUAL);
            gl_use_prog(prog_bunny_outline_);
            gl_uni_mat4(u_bout_vp_, u.view_proj.m);
            gl_uni_mat4(u_bout_model_, u.model.m);
            gl_uni_3f(u_bout_cam_, u.cam_pos.x, u.cam_pos.y, u.cam_pos.z);
            gl_uni_1f(u_bout_time_, u.time_sec);
            gl_uni_1f(u_bout_llvl_, u.light_level);
            gl_uni_1f(u_bout_hl_, u.highlight_boost);
            gl_uni_1f(u_bout_width_, u.char_shader.outline_width_mm * 0.001f);
            gl_uni_1f(u_bout_mask_fc_, u.char_shader.outline_mask_front_chest ? 1.0f : 0.0f);
            glDrawElements(GL_TRIANGLES, gm.index_count, GL_UNSIGNED_INT, nullptr);
            glDepthFunc(GL_LESS);
            glCullFace(GL_BACK);
            glDisable(GL_CULL_FACE);
        }

        gl_bind_vao(0);
        glDisable(GL_BLEND);
        if (has_contact_depth) {
            gl_active_tex(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        if (face_sdf_tex.valid() && face_sdf_tex.id <= textures_.size()) {
            gl_active_tex(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        if (face_tex.valid() && face_tex.id <= textures_.size()) {
            gl_active_tex(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }

    void draw_wireframe_lines(
        MeshHandle handle, const SceneUniforms& u, Vec4 line_color, bool animate_breathing = false) noexcept override
    {
        if (!handle.valid() || handle.id > meshes_.size() || !prog_wireframe_) return;
        const auto& gm = meshes_[handle.id - 1u];
        if (gm.index_count <= 0) return;

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDepthFunc(GL_LEQUAL);

        gl_use_prog(prog_wireframe_);
        gl_uni_mat4(u_wire_vp_, u.view_proj.m);
        gl_uni_mat4(u_wire_model_, u.model.m);
        gl_uni_1f(u_wire_time_, u.time_sec);
        gl_uni_1f(u_wire_anim_, animate_breathing ? 1.0f : 0.0f);
        gl_uni_4f(u_wire_col_, line_color.x, line_color.y, line_color.z, line_color.w);

        gl_bind_vao(gm.vao);
        glDrawElements(GL_LINES, gm.index_count, GL_UNSIGNED_INT, nullptr);
        gl_bind_vao(0);

        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    void draw_textured_3d_mesh(MeshHandle handle, TextureHandle tex, const SceneUniforms& u, bool transparent = false) noexcept override {
        if (!handle.valid() || handle.id > meshes_.size()) return;
        const auto& gm = meshes_[handle.id - 1u];
        if (gm.index_count <= 0) return;

        if (transparent) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
        } else {
            glDisable(GL_BLEND);
            glDepthMask(GL_TRUE);
        }
        glDisable(GL_CULL_FACE);

        gl_use_prog(prog_tex3d_);
        gl_uni_mat4(u_tex3d_vp_, u.view_proj.m);
        gl_uni_mat4(u_tex3d_model_, u.model.m);
        gl_uni_3f(u_tex3d_ldir_, u.light_dir.x, u.light_dir.y, u.light_dir.z);
        gl_uni_3f(u_tex3d_lcol_, u.light_color.x, u.light_color.y, u.light_color.z);
        gl_uni_3f(u_tex3d_amb_, u.ambient_color.x, u.ambient_color.y, u.ambient_color.z);
        gl_uni_1f(u_tex3d_llvl_, u.light_level);
        gl_uni_1f(u_tex3d_hl_, u.highlight_boost);
        gl_uni_1f(u_tex3d_anom_, u.anomaly_level);
        gl_uni_1f(u_tex3d_time_, u.time_sec);

        if (tex.valid() && tex.id <= textures_.size()) {
            gl_active_tex(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, textures_[tex.id - 1u].gl_id);
            gl_uni_1i(u_tex3d_tex_, 0);
        }

        gl_bind_vao(gm.vao);
        glDrawElements(GL_TRIANGLES, gm.index_count, GL_UNSIGNED_INT, nullptr);
        gl_bind_vao(0);
        if (tex.valid() && tex.id <= textures_.size()) {
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        if (transparent) {
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
    }

    void draw_interior_mapping_mesh(
        MeshHandle handle, TextureHandle atlas_tex, const SceneUniforms& u,
        Vec3 sky_color, float night_mix) noexcept override
    {
        if (!handle.valid() || handle.id > meshes_.size() || !prog_interior_map_) return;
        const auto& gm = meshes_[handle.id - 1u];
        if (gm.index_count <= 0) return;

        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glDisable(GL_CULL_FACE);

        gl_use_prog(prog_interior_map_);
        gl_uni_mat4(u_im_vp_, u.view_proj.m);
        gl_uni_mat4(u_im_model_, u.model.m);
        gl_uni_3f(u_im_cam_, u.cam_pos.x, u.cam_pos.y, u.cam_pos.z);
        gl_uni_3f(u_im_ldir_, u.light_dir.x, u.light_dir.y, u.light_dir.z);
        gl_uni_3f(u_im_lcol_, u.light_color.x, u.light_color.y, u.light_color.z);
        gl_uni_3f(u_im_amb_, u.ambient_color.x, u.ambient_color.y, u.ambient_color.z);
        gl_uni_3f(u_im_sky_, sky_color.x, sky_color.y, sky_color.z);
        gl_uni_1f(u_im_night_, night_mix);
        gl_uni_1f(u_im_llvl_, u.light_level);
        gl_uni_1f(u_im_time_, u.time_sec);
        gl_uni_1f(u_im_anom_, u.anomaly_level);
        gl_uni_1f(u_im_npr2d_, u.npr_2d_mix);
        gl_uni_3f(u_im_cam_fwd_, u.cam_fwd.x, u.cam_fwd.y, u.cam_fwd.z);

        if (atlas_tex.valid() && atlas_tex.id <= textures_.size()) {
            gl_active_tex(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, textures_[atlas_tex.id - 1u].gl_id);
            gl_uni_1i(u_im_atlas_, 0);
        }

        gl_bind_vao(gm.vao);
        glDrawElements(GL_TRIANGLES, gm.index_count, GL_UNSIGNED_INT, nullptr);
        gl_bind_vao(0);

        if (atlas_tex.valid() && atlas_tex.id <= textures_.size()) {
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }

    void draw_hud_triangles(std::span<const Vertex2D> vertices, int viewport_w, int viewport_h) noexcept override {
        if (vertices.empty()) return;
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        gl_use_prog(prog_hud_);
        gl_uni_2f(u_hud_vp_, static_cast<float>(viewport_w), static_cast<float>(viewport_h));
        gl_bind_vao(hud_vao_);
        gl_bind_buf(GL_ARRAY_BUFFER, hud_vbo_);

        std::size_t offset = 0;
        while (offset < vertices.size()) {
            const std::size_t chunk = (vertices.size() - offset) < kMaxHudVerts ? (vertices.size() - offset) : kMaxHudVerts;
            gl_buf_sub(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(chunk * sizeof(Vertex2D)), vertices.data() + offset);
            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(chunk));
            offset += chunk;
        }

        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

    void draw_textured_triangles(
        TextureHandle texture, std::span<const Vertex2DTex> vertices, int viewport_w, int viewport_h) noexcept override
    {
        if (vertices.empty() || !texture.valid() || texture.id > textures_.size()) return;
        const GLuint gl_tex = textures_[texture.id - 1u].gl_id;

        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        gl_use_prog(prog_tex2d_);
        gl_uni_2f(u_tex2d_vp_, static_cast<float>(viewport_w), static_cast<float>(viewport_h));
        gl_active_tex(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gl_tex);
        gl_uni_1i(u_tex2d_tex_, 0);

        gl_bind_vao(tex2d_vao_);
        gl_bind_buf(GL_ARRAY_BUFFER, tex2d_vbo_);

        std::size_t offset = 0;
        while (offset < vertices.size()) {
            const std::size_t chunk = (vertices.size() - offset) < kMaxTexVerts ? (vertices.size() - offset) : kMaxTexVerts;
            gl_buf_sub(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(chunk * sizeof(Vertex2DTex)), vertices.data() + offset);
            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(chunk));
            offset += chunk;
        }

        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

private:
    static constexpr std::size_t kMaxHudVerts = 8192;
    static constexpr std::size_t kMaxTexVerts = 12288;

    struct GpuMesh {
        GLuint vao{0};
        GLuint vbo{0};
        GLuint ebo{0};
        GLsizei index_count{0};
        std::size_t max_vertices{0};
        std::size_t max_indices{0};
    };

    struct GpuTexture {
        GLuint gl_id{0};
        uint32_t width{0};
        uint32_t height{0};
    };

    void setup_mesh_buffers(
        GpuMesh& gm, const Vertex3D* verts, std::size_t vcount,
        const uint32_t* inds, std::size_t icount, GLenum usage) noexcept
    {
        gl_gen_vaos(1, &gm.vao);
        gl_gen_bufs(1, &gm.vbo);
        gl_gen_bufs(1, &gm.ebo);

        gl_bind_vao(gm.vao);
        gl_bind_buf(GL_ARRAY_BUFFER, gm.vbo);
        gl_buf_data(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vcount * sizeof(Vertex3D)), verts, usage);

        gl_bind_buf(GL_ELEMENT_ARRAY_BUFFER, gm.ebo);
        gl_buf_data(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(icount * sizeof(uint32_t)), inds, usage);

        gl_enable_attr(0);
        gl_attr_ptr(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex3D), reinterpret_cast<const void*>(offsetof(Vertex3D, pos)));
        gl_enable_attr(1);
        gl_attr_ptr(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex3D), reinterpret_cast<const void*>(offsetof(Vertex3D, normal)));
        gl_enable_attr(2);
        gl_attr_ptr(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex3D), reinterpret_cast<const void*>(offsetof(Vertex3D, color)));
        gl_enable_attr(3);
        gl_attr_ptr(3, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex3D), reinterpret_cast<const void*>(offsetof(Vertex3D, uv)));
        gl_bind_vao(0);
    }

    [[nodiscard]] Result<GLuint> compile_shader(GLenum type, const char* label, const char* body) {
        const GLuint sh = gl_create_shader(type);
        const char* sources[2] = {shaders::kGlslHeader, body};
        gl_shader_src(sh, 2, sources, nullptr);
        gl_compile_shader(sh);
        GLint status = 0;
        gl_get_shaderiv(sh, GL_COMPILE_STATUS, &status);
        if (!status) {
            char log[1024]{};
            gl_get_shader_log(sh, sizeof(log), nullptr, log);
            gl_del_shader(sh);
            return Result<GLuint>::err(std::string("Shader compile error [") + label + "]: " + log);
        }
        return Result<GLuint>::ok(sh);
    }

    [[nodiscard]] Result<GLuint> build_program(const char* name, const char* vs_body, const char* fs_body) {
        auto vs = compile_shader(GL_VERTEX_SHADER, (std::string(name) + ":VS").c_str(), vs_body);
        if (!vs) return Result<GLuint>::err(vs.error());
        auto fs = compile_shader(GL_FRAGMENT_SHADER, (std::string(name) + ":FS").c_str(), fs_body);
        if (!fs) {
            gl_del_shader(vs.value());
            return Result<GLuint>::err(fs.error());
        }
        const GLuint prog = gl_create_prog();
        gl_attach_shader(prog, vs.value());
        gl_attach_shader(prog, fs.value());
        gl_link_prog(prog);
        gl_del_shader(vs.value());
        gl_del_shader(fs.value());

        GLint linked = 0;
        gl_get_progiv(prog, GL_LINK_STATUS, &linked);
        if (!linked) {
            char log[1024]{};
            gl_get_prog_log(prog, sizeof(log), nullptr, log);
            gl_del_prog(prog);
            return Result<GLuint>::err(std::string("Program link error [") + name + "]: " + log);
        }
        return Result<GLuint>::ok(prog);
    }

#if GP_GL_NATIVE_PROCS
    GLuint gl_create_shader(GLenum t) noexcept { return glCreateShader(t); }
    void gl_shader_src(GLuint s, GLsizei c, const char* const* src, const GLint* l) noexcept { glShaderSource(s, c, src, l); }
    void gl_compile_shader(GLuint s) noexcept { glCompileShader(s); }
    void gl_get_shaderiv(GLuint s, GLenum p, GLint* v) noexcept { glGetShaderiv(s, p, v); }
    void gl_get_shader_log(GLuint s, GLsizei m, GLsizei* l, char* b) noexcept { glGetShaderInfoLog(s, m, l, b); }
    void gl_del_shader(GLuint s) noexcept { glDeleteShader(s); }
    GLuint gl_create_prog() noexcept { return glCreateProgram(); }
    void gl_attach_shader(GLuint p, GLuint s) noexcept { glAttachShader(p, s); }
    void gl_link_prog(GLuint p) noexcept { glLinkProgram(p); }
    void gl_get_progiv(GLuint p, GLenum pn, GLint* v) noexcept { glGetProgramiv(p, pn, v); }
    void gl_get_prog_log(GLuint p, GLsizei m, GLsizei* l, char* b) noexcept { glGetProgramInfoLog(p, m, l, b); }
    void gl_del_prog(GLuint p) noexcept { glDeleteProgram(p); }
    void gl_use_prog(GLuint p) noexcept { glUseProgram(p); }
    GLint get_loc(GLuint p, const char* n) noexcept { return glGetUniformLocation(p, n); }
    void gl_uni_1i(GLint l, GLint a) noexcept { glUniform1i(l, a); }
    void gl_uni_1f(GLint l, float a) noexcept { glUniform1f(l, a); }
    void gl_uni_2f(GLint l, float a, float b) noexcept { glUniform2f(l, a, b); }
    void gl_uni_3f(GLint l, float a, float b, float c) noexcept { glUniform3f(l, a, b, c); }
    void gl_uni_4f(GLint l, float a, float b, float c, float d) noexcept { glUniform4f(l, a, b, c, d); }
    void gl_uni_mat4(GLint l, const float* m) noexcept { glUniformMatrix4fv(l, 1, GL_FALSE, m); }
    void gl_active_tex(GLenum t) noexcept { glActiveTexture(t); }
    void gl_gen_vaos(GLsizei n, GLuint* a) noexcept { glGenVertexArrays(n, a); }
    void gl_bind_vao(GLuint a) noexcept { glBindVertexArray(a); }
    void gl_del_vaos(GLsizei n, const GLuint* a) noexcept { glDeleteVertexArrays(n, a); }
    void gl_gen_bufs(GLsizei n, GLuint* b) noexcept { glGenBuffers(n, b); }
    void gl_bind_buf(GLenum t, GLuint b) noexcept { glBindBuffer(t, b); }
    void gl_buf_data(GLenum t, GLsizeiptr s, const void* d, GLenum u) noexcept { glBufferData(t, s, d, u); }
    void gl_buf_sub(GLenum t, GLintptr o, GLsizeiptr s, const void* d) noexcept { glBufferSubData(t, o, s, d); }
    void gl_del_bufs(GLsizei n, const GLuint* b) noexcept { glDeleteBuffers(n, b); }
    void gl_enable_attr(GLuint i) noexcept { glEnableVertexAttribArray(i); }
    void gl_attr_ptr(GLuint i, GLint s, GLenum t, GLboolean n, GLsizei st, const void* p) noexcept { glVertexAttribPointer(i, s, t, n, st, p); }
    bool has_fbo_support() const noexcept { return true; }
    void gl_gen_fbos(GLsizei n, GLuint* f) noexcept { glGenFramebuffers(n, f); }
    void gl_bind_fbo(GLenum t, GLuint f) noexcept { glBindFramebuffer(t, f); }
    void gl_fbo_tex2d(GLenum t, GLenum a, GLenum tt, GLuint tex, GLint l) noexcept { glFramebufferTexture2D(t, a, tt, tex, l); }
    void gl_gen_rbos(GLsizei n, GLuint* r) noexcept { glGenRenderbuffers(n, r); }
    void gl_bind_rbo(GLenum t, GLuint r) noexcept { glBindRenderbuffer(t, r); }
    void gl_rbo_storage(GLenum t, GLenum fmt, GLsizei w, GLsizei h) noexcept { glRenderbufferStorage(t, fmt, w, h); }
    void gl_fbo_rbo(GLenum t, GLenum a, GLenum rt, GLuint r) noexcept { glFramebufferRenderbuffer(t, a, rt, r); }
    GLenum gl_check_fbo(GLenum t) noexcept { return glCheckFramebufferStatus(t); }
    void gl_del_fbos(GLsizei n, const GLuint* f) noexcept { glDeleteFramebuffers(n, f); }
    void gl_del_rbos(GLsizei n, const GLuint* r) noexcept { glDeleteRenderbuffers(n, r); }
    bool has_contact_depth_support() const noexcept { return true; }
    void gl_draw_buffers(GLsizei n, const GLenum* bufs) noexcept { glDrawBuffers(n, bufs); }
#else
    gl_loader::Procs fn_{};
    GLuint gl_create_shader(GLenum t) noexcept { return fn_.CreateShader(t); }
    void gl_shader_src(GLuint s, GLsizei c, const char* const* src, const GLint* l) noexcept { fn_.ShaderSource(s, c, src, l); }
    void gl_compile_shader(GLuint s) noexcept { fn_.CompileShader(s); }
    void gl_get_shaderiv(GLuint s, GLenum p, GLint* v) noexcept { fn_.GetShaderiv(s, p, v); }
    void gl_get_shader_log(GLuint s, GLsizei m, GLsizei* l, char* b) noexcept { fn_.GetShaderInfoLog(s, m, l, b); }
    void gl_del_shader(GLuint s) noexcept { fn_.DeleteShader(s); }
    GLuint gl_create_prog() noexcept { return fn_.CreateProgram(); }
    void gl_attach_shader(GLuint p, GLuint s) noexcept { fn_.AttachShader(p, s); }
    void gl_link_prog(GLuint p) noexcept { fn_.LinkProgram(p); }
    void gl_get_progiv(GLuint p, GLenum pn, GLint* v) noexcept { fn_.GetProgramiv(p, pn, v); }
    void gl_get_prog_log(GLuint p, GLsizei m, GLsizei* l, char* b) noexcept { fn_.GetProgramInfoLog(p, m, l, b); }
    void gl_del_prog(GLuint p) noexcept { fn_.DeleteProgram(p); }
    void gl_use_prog(GLuint p) noexcept { fn_.UseProgram(p); }
    GLint get_loc(GLuint p, const char* n) noexcept { return fn_.GetUniformLocation(p, n); }
    void gl_uni_1i(GLint l, GLint a) noexcept { fn_.Uniform1i(l, a); }
    void gl_uni_1f(GLint l, float a) noexcept { fn_.Uniform1f(l, a); }
    void gl_uni_2f(GLint l, float a, float b) noexcept { fn_.Uniform2f(l, a, b); }
    void gl_uni_3f(GLint l, float a, float b, float c) noexcept { fn_.Uniform3f(l, a, b, c); }
    void gl_uni_4f(GLint l, float a, float b, float c, float d) noexcept { fn_.Uniform4f(l, a, b, c, d); }
    void gl_uni_mat4(GLint l, const float* m) noexcept { fn_.UniformMatrix4fv(l, 1, GL_FALSE, m); }
    void gl_active_tex(GLenum t) noexcept { fn_.ActiveTexture(t); }
    void gl_gen_vaos(GLsizei n, GLuint* a) noexcept { fn_.GenVertexArrays(n, a); }
    void gl_bind_vao(GLuint a) noexcept { fn_.BindVertexArray(a); }
    void gl_del_vaos(GLsizei n, const GLuint* a) noexcept { fn_.DeleteVertexArrays(n, a); }
    void gl_gen_bufs(GLsizei n, GLuint* b) noexcept { fn_.GenBuffers(n, b); }
    void gl_bind_buf(GLenum t, GLuint b) noexcept { fn_.BindBuffer(t, b); }
    void gl_buf_data(GLenum t, GLsizeiptr s, const void* d, GLenum u) noexcept { fn_.BufferData(t, s, d, u); }
    void gl_buf_sub(GLenum t, GLintptr o, GLsizeiptr s, const void* d) noexcept { fn_.BufferSubData(t, o, s, d); }
    void gl_del_bufs(GLsizei n, const GLuint* b) noexcept { fn_.DeleteBuffers(n, b); }
    void gl_enable_attr(GLuint i) noexcept { fn_.EnableVertexAttribArray(i); }
    void gl_attr_ptr(GLuint i, GLint s, GLenum t, GLboolean n, GLsizei st, const void* p) noexcept { fn_.VertexAttribPointer(i, s, t, n, st, p); }
    bool has_fbo_support() const noexcept {
        return fn_.GenFramebuffers && fn_.BindFramebuffer && fn_.FramebufferTexture2D &&
               fn_.GenRenderbuffers && fn_.BindRenderbuffer && fn_.RenderbufferStorage &&
               fn_.FramebufferRenderbuffer && fn_.CheckFramebufferStatus &&
               fn_.DeleteFramebuffers && fn_.DeleteRenderbuffers;
    }
    void gl_gen_fbos(GLsizei n, GLuint* f) noexcept { fn_.GenFramebuffers(n, f); }
    void gl_bind_fbo(GLenum t, GLuint f) noexcept { fn_.BindFramebuffer(t, f); }
    void gl_fbo_tex2d(GLenum t, GLenum a, GLenum tt, GLuint tex, GLint l) noexcept { fn_.FramebufferTexture2D(t, a, tt, tex, l); }
    void gl_gen_rbos(GLsizei n, GLuint* r) noexcept { fn_.GenRenderbuffers(n, r); }
    void gl_bind_rbo(GLenum t, GLuint r) noexcept { fn_.BindRenderbuffer(t, r); }
    void gl_rbo_storage(GLenum t, GLenum fmt, GLsizei w, GLsizei h) noexcept { fn_.RenderbufferStorage(t, fmt, w, h); }
    void gl_fbo_rbo(GLenum t, GLenum a, GLenum rt, GLuint r) noexcept { fn_.FramebufferRenderbuffer(t, a, rt, r); }
    GLenum gl_check_fbo(GLenum t) noexcept { return fn_.CheckFramebufferStatus(t); }
    void gl_del_fbos(GLsizei n, const GLuint* f) noexcept { fn_.DeleteFramebuffers(n, f); }
    void gl_del_rbos(GLsizei n, const GLuint* r) noexcept { fn_.DeleteRenderbuffers(n, r); }
    bool has_contact_depth_support() const noexcept { return has_fbo_support() && fn_.DrawBuffers != nullptr; }
    void gl_draw_buffers(GLsizei n, const GLenum* bufs) noexcept { fn_.DrawBuffers(n, bufs); }
#endif

    void destroy_contact_depth_fbo() noexcept {
        if (cs_depth_fbo_ && has_fbo_support()) { gl_del_fbos(1, &cs_depth_fbo_); cs_depth_fbo_ = 0; }
        if (cs_depth_tex_) { glDeleteTextures(1, &cs_depth_tex_); cs_depth_tex_ = 0; }
        cs_w_ = 0;
        cs_h_ = 0;
    }

    bool ensure_contact_depth_fbo(int vp_w, int vp_h) noexcept {
        if (!has_contact_depth_support() || vp_w <= 0 || vp_h <= 0) return false;
        int w = vp_w;
        int h = vp_h;
        if (w > 1920 || h > 1920) {
            const float sc = 1920.0f / static_cast<float>(w > h ? w : h);
            w = static_cast<int>(static_cast<float>(w) * sc);
            h = static_cast<int>(static_cast<float>(h) * sc);
            if (w < 1) w = 1;
            if (h < 1) h = 1;
        }
        if (cs_depth_fbo_ && cs_w_ == w && cs_h_ == h) return true;
        destroy_contact_depth_fbo();

        gl_gen_fbos(1, &cs_depth_fbo_);
        gl_bind_fbo(GL_FRAMEBUFFER, cs_depth_fbo_);

        glGenTextures(1, &cs_depth_tex_);
        glBindTexture(GL_TEXTURE_2D, cs_depth_tex_);
        // GL_NEAREST is REQUIRED for non-shadow sampler2D depth textures in WebGL 2 / ES 3.0!
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0,
                     GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
        gl_fbo_tex2d(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, cs_depth_tex_, 0);
        glBindTexture(GL_TEXTURE_2D, 0);

        const GLenum none_buf = GL_NONE;
        gl_draw_buffers(1, &none_buf);
        glReadBuffer(GL_NONE);

        const GLenum status = gl_check_fbo(GL_FRAMEBUFFER);
        gl_bind_fbo(GL_FRAMEBUFFER, post_fbo_active_ ? post_fbo_ : 0u);
        if (status != GL_FRAMEBUFFER_COMPLETE) {
            destroy_contact_depth_fbo();
            return false;
        }
        cs_w_ = w;
        cs_h_ = h;
        return true;
    }

    void destroy_post_fbo() noexcept {
        if (post_fbo_ && has_fbo_support()) { gl_del_fbos(1, &post_fbo_); post_fbo_ = 0; }
        if (post_depth_rbo_ && has_fbo_support()) { gl_del_rbos(1, &post_depth_rbo_); post_depth_rbo_ = 0; }
        if (post_color_tex_) { glDeleteTextures(1, &post_color_tex_); post_color_tex_ = 0; }
        post_w_ = 0;
        post_h_ = 0;
        post_fbo_active_ = false;
    }

    bool ensure_post_fbo(int w, int h) noexcept {
        if (!has_fbo_support() || w <= 0 || h <= 0) return false;
        if (post_fbo_ && post_w_ == w && post_h_ == h) return true;
        destroy_post_fbo();
        gl_gen_fbos(1, &post_fbo_);
        gl_bind_fbo(GL_FRAMEBUFFER, post_fbo_);

        glGenTextures(1, &post_color_tex_);
        glBindTexture(GL_TEXTURE_2D, post_color_tex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        gl_fbo_tex2d(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, post_color_tex_, 0);
        glBindTexture(GL_TEXTURE_2D, 0);

        gl_gen_rbos(1, &post_depth_rbo_);
        gl_bind_rbo(GL_RENDERBUFFER, post_depth_rbo_);
        gl_rbo_storage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
        gl_fbo_rbo(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, post_depth_rbo_);
        gl_bind_rbo(GL_RENDERBUFFER, 0);

        const GLenum status = gl_check_fbo(GL_FRAMEBUFFER);
        gl_bind_fbo(GL_FRAMEBUFFER, 0);
        if (status != GL_FRAMEBUFFER_COMPLETE) {
            destroy_post_fbo();
            return false;
        }
        post_w_ = w;
        post_h_ = h;
        return true;
    }

    bool initialized_{false};
    GLuint prog_scene_{0};
    GLuint prog_fluid_{0};
    GLuint prog_particle_{0};
    GLuint prog_splat_{0};
    GLuint prog_wet_tissue_{0};
    GLuint prog_bunny_{0};
    GLuint prog_bunny_depth_{0};
    GLuint prog_bunny_outline_{0};
    GLuint prog_wireframe_{0};
    GLuint prog_tex3d_{0};
    GLuint prog_interior_map_{0};
    GLuint prog_post_{0};
    GLuint prog_hud_{0};
    GLuint prog_tex2d_{0};
    GLuint hud_vao_{0}, hud_vbo_{0};
    GLuint tex2d_vao_{0}, tex2d_vbo_{0};
    GLuint post_vao_{0};
    GLuint post_fbo_{0};
    GLuint post_color_tex_{0};
    GLuint post_depth_rbo_{0};
    int post_w_{0};
    int post_h_{0};
    bool post_fbo_active_{false};
    GLuint cs_depth_fbo_{0};
    GLuint cs_depth_tex_{0};
    int cs_w_{0};
    int cs_h_{0};
    int cur_vp_w_{0};
    int cur_vp_h_{0};

    GLint u_scene_vp_{-1}, u_scene_model_{-1}, u_scene_ldir_{-1}, u_scene_lcol_{-1};
    GLint u_scene_amb_{-1}, u_scene_emg_{-1}, u_scene_llvl_{-1}, u_scene_gloss_{-1}, u_scene_hl_{-1}, u_scene_dbg_{-1};
    GLint u_scene_anom_{-1}, u_scene_npr2d_{-1}, u_scene_dawn_{-1};
    GLint u_fluid_vp_{-1}, u_fluid_model_{-1}, u_fluid_cam_{-1}, u_fluid_ldir_{-1};
    GLint u_fluid_tint_{-1}, u_fluid_time_{-1}, u_fluid_llvl_{-1}, u_fluid_bt_{-1}, u_fluid_style_{-1};
    GLint u_part_vp_{-1}, u_part_model_{-1}, u_part_llvl_{-1};
    GLint u_splat_vp_{-1}, u_splat_model_{-1}, u_splat_cam_{-1}, u_splat_ldir_{-1}, u_splat_llvl_{-1};
    GLint u_wtis_vp_{-1}, u_wtis_model_{-1}, u_wtis_cam_{-1}, u_wtis_ldir_{-1}, u_wtis_llvl_{-1};
    GLint u_bunny_vp_{-1}, u_bunny_model_{-1}, u_bunny_time_{-1}, u_bunny_cam_{-1};
    GLint u_bunny_ldir_{-1}, u_bunny_lcol_{-1}, u_bunny_amb_{-1}, u_bunny_llvl_{-1}, u_bunny_hl_{-1};
    GLint u_bunny_face_tex_{-1}, u_bunny_face_sdf_tex_{-1}, u_bunny_cdepth_tex_{-1}, u_bunny_has_cdepth_{-1}, u_bunny_dbg_{-1};
    GLint u_bunny_cel_lo_{-1}, u_bunny_cel_hi_{-1}, u_bunny_cel_dark_{-1};
    GLint u_bunny_cl_ylo0_{-1}, u_bunny_cl_ylo1_{-1}, u_bunny_cl_yhi0_{-1}, u_bunny_cl_yhi1_{-1};
    GLint u_bunny_cl_xin_{-1}, u_bunny_cl_xout_{-1}, u_bunny_cl_ao_{-1};
    GLint u_bunny_cl_line_en_{-1}, u_bunny_cl_line_dark_{-1}, u_bunny_cl_line_opa_{-1};
    GLint u_bunny_cl_line_w_{-1}, u_bunny_cl_line_fth_{-1};
    GLint u_bunny_cl_line_ylo_{-1}, u_bunny_cl_line_yhi_{-1};
    GLint u_bunny_ap_line_en_{-1}, u_bunny_ap_line_dark_{-1}, u_bunny_ap_line_opa_{-1};
    GLint u_bunny_ap_line_w_{-1}, u_bunny_ap_line_fth_{-1}, u_bunny_arm_raise_{-1};
    GLint u_bunny_uc_nblend_{-1}, u_bunny_body_yscale_{-1};
    GLint u_bunny_spine_sway_x_{-1}, u_bunny_spine_sway_z_{-1};
    GLint u_bdep_vp_{-1}, u_bdep_model_{-1}, u_bdep_time_{-1};
    GLint u_bout_vp_{-1}, u_bout_model_{-1}, u_bout_cam_{-1}, u_bout_time_{-1}, u_bout_llvl_{-1}, u_bout_hl_{-1};
    GLint u_bout_width_{-1}, u_bout_mask_fc_{-1};
    GLint u_wire_vp_{-1}, u_wire_model_{-1}, u_wire_time_{-1}, u_wire_anim_{-1}, u_wire_col_{-1};
    GLint u_tex3d_vp_{-1}, u_tex3d_model_{-1}, u_tex3d_ldir_{-1}, u_tex3d_lcol_{-1}, u_tex3d_amb_{-1}, u_tex3d_llvl_{-1}, u_tex3d_hl_{-1}, u_tex3d_tex_{-1}, u_tex3d_anom_{-1}, u_tex3d_time_{-1};
    GLint u_im_vp_{-1}, u_im_model_{-1}, u_im_cam_{-1}, u_im_ldir_{-1}, u_im_lcol_{-1}, u_im_amb_{-1}, u_im_sky_{-1}, u_im_night_{-1}, u_im_llvl_{-1}, u_im_time_{-1}, u_im_atlas_{-1}, u_im_anom_{-1}, u_im_npr2d_{-1}, u_im_cam_fwd_{-1};
    GLint u_post_tex_{-1}, u_post_texel_{-1}, u_post_anom_{-1}, u_post_prox_{-1}, u_post_time_{-1}, u_post_dawn_{-1};
    GLint u_hud_vp_{-1}, u_tex2d_vp_{-1}, u_tex2d_tex_{-1};

    std::vector<GpuMesh> meshes_;
    std::vector<GpuTexture> textures_;
};

} // namespace gp::rhi
