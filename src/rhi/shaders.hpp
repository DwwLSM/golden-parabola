#pragma once
// =============================================================================
// src/rhi/shaders.hpp — Shared GLSL 330 Core / 300 ES Toon, Fluid & UI Shaders
// =============================================================================
// 1. State Invariants:
//    - Every shader strictly uses GLSL features valid in BOTH `#version 330 core`
//      (Desktop GL 3.3 / macOS 4.1 Core) and `#version 300 es` (WebGL 2 / GLES 3).
//    - Produces crisp cel-shaded institutional restroom lighting with emergency
//      exit green glow, wet-tile specular glints, and diegetic hover highlight.
// 2. Ownership & Boundaries:
//    - Immutable compile-time string literals consumed exclusively by `rhi_gl.hpp`.
// 3. Concurrency & Performance Contract:
//    - Compiled once at startup; zero runtime string building during frames.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER use layout(binding=...) on uniforms, SSBOs, or Compute Shaders.
//    - ALWAYS declare `precision highp float;` on GLES 3 / WebGL 2 targets.
// =============================================================================

namespace gp::rhi::shaders {

#if defined(__EMSCRIPTEN__) || defined(GP_PLATFORM_WEB)
inline constexpr const char* kGlslHeader = "#version 300 es\nprecision highp float;\n";
#else
inline constexpr const char* kGlslHeader = "#version 330 core\n";
#endif

// -----------------------------------------------------------------------------
// 1. Cel-Shaded Low-Poly Restroom Scene Shader
// -----------------------------------------------------------------------------
inline constexpr const char* kSceneVertBody = R"GLSL(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec2 aUv;

uniform mat4 uViewProj;
uniform mat4 uModel;

out vec3 vWorldPos;
out vec3 vNormal;
out vec4 vColor;
out vec2 vUv;

void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vNormal = normalize(mat3(uModel) * aNormal);
    vColor = aColor;
    vUv = aUv;
    gl_Position = uViewProj * wp;
}
)GLSL";

inline constexpr const char* kSceneFragBody = R"GLSL(
in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vColor;
in vec2 vUv;

uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uAmbientColor;
uniform vec3 uEmergencyGreen;
uniform float uLightLevel;
uniform float uGlossiness;
uniform float uHighlightBoost;

out vec4 FragColor;

void main() {
    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightDir);
    float ndl = max(dot(N, L), 0.0);

    // 3-step Stanley Parable / Toon cel ramp
    float cel = ndl > 0.72 ? 1.0 : (ndl > 0.28 ? 0.68 : 0.36);

    // Subtle tile grout crispness on architectural walls/floor
    float grout = 1.0;
    if (vUv.x > 0.01 || vUv.y > 0.01) {
        vec2 f = fract(vUv);
        float edge = min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y));
        grout = smoothstep(0.015, 0.04, edge) * 0.14 + 0.86;
    }

    // Porcelain & wet-tile glossy reflection kick (heightened on floor when wet)
    float spec = pow(max(dot(N, normalize(L + vec3(0.0, 0.3, 0.9))), 0.0), 22.0) * uGlossiness;
    if (uGlossiness > 0.75 && N.y > 0.85) {
        float shimmer = 0.5 + 0.5 * sin(vWorldPos.x * 7.0 + vWorldPos.z * 5.0);
        spec += 0.24 * shimmer * uGlossiness;
    }

    vec3 lit = vColor.rgb * grout * (uAmbientColor + uLightColor * cel) + vec3(spec);
    vec3 dark_tint = vColor.rgb * (uEmergencyGreen * 0.26 + vec3(0.04, 0.06, 0.05));
    vec3 final_rgb = mix(dark_tint, lit, clamp(uLightLevel, 0.0, 1.0));

    // Diegetic raycast hover warm-gold highlight
    final_rgb += vec3(0.98, 0.84, 0.26) * (uHighlightBoost * 0.28);

    FragColor = vec4(final_rgb, vColor.a);
}
)GLSL";

// -----------------------------------------------------------------------------
// 2. Glassy Stylized Fluid Ribbon Shader (True View-Space Fresnel + Longitudinal Streaks)
// -----------------------------------------------------------------------------
inline constexpr const char* kFluidVertBody = R"GLSL(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec2 aUv;

uniform mat4 uViewProj;
uniform mat4 uModel;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUv;
out vec4 vColor;

void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vNormal = normalize(mat3(uModel) * aNormal);
    vUv = aUv;
    vColor = aColor;
    gl_Position = uViewProj * wp;
}
)GLSL";

inline constexpr const char* kFluidFragBody = R"GLSL(
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUv;
in vec4 vColor;

uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform vec4 uTint;
uniform float uTime;
uniform float uLightLevel;
uniform float uBulletTime;
uniform float uStyleGlow;

out vec4 FragColor;

float hash21(vec2 p) {
    p = fract(p * vec2(127.1, 311.7));
    p += dot(p, p + 34.23);
    return fract(p.x * p.y);
}

// Circumferentially periodic 2D value noise (zero seam across vUv.x = 0..1)
float periodicNoiseX(vec2 p, float px) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float ix0 = mod(i.x, px);
    float ix1 = mod(i.x + 1.0, px);
    float a = hash21(vec2(ix0, i.y));
    float b = hash21(vec2(ix1, i.y));
    float c = hash21(vec2(ix0, i.y + 1.0));
    float d = hash21(vec2(ix1, i.y + 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

void main() {
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCamPos - vWorldPos);
    float ndv = clamp(dot(N, V), 0.0, 1.0);

    // True view-dependent Fresnel: clearer translucent core, bright glossy silhouette edges
    float fresnel = pow(1.0 - ndv, 2.5);
    float rim_sharp = pow(1.0 - ndv, 4.4);

    // Dual overhead fluorescent restroom specular highlights
    vec3 L1 = normalize(uLightDir);
    vec3 H1 = normalize(L1 + V);
    float spec_tight = pow(max(dot(N, H1), 0.0), 64.0);
    float spec_broad = pow(max(dot(N, H1), 0.0), 16.0);
    vec3 L2 = normalize(vec3(-0.32, 0.92, -0.20));
    float spec2 = pow(max(dot(N, normalize(L2 + V)), 0.0), 42.0);

    // Asymmetric elongated longitudinal flow-streak highlights (zero horizontal rings/spirals)
    float s1 = periodicNoiseX(vec2(vUv.x * 5.0, vUv.y * 2.2 - uTime * 7.8), 5.0);
    float s2 = periodicNoiseX(vec2(vUv.x * 8.0 + 1.7, vUv.y * 3.9 - uTime * 11.1), 8.0);
    float streak_mix = s1 * 0.62 + s2 * 0.38;
    float flow_streak = smoothstep(0.55, 0.90, streak_mix);
    float density_var = 0.91 + 0.14 * (s1 - 0.5);

    // Clearer pale-tinted core, richer Beer-Lambert color depth toward grazing silhouette
    vec3 core_tint = mix(uTint.rgb * vec3(1.06, 1.04, 0.95), uTint.rgb * 0.90, fresnel);
    float light_factor = 0.40 + 0.60 * clamp(uLightLevel, 0.18, 1.0);
    vec3 base_lit = core_tint * vColor.rgb * density_var * light_factor;

    // Clean warm-white specular + wet grazing rim
    vec3 spec_col = vec3(1.0, 0.99, 0.94);
    vec3 rim_col = mix(uTint.rgb * 0.42 + vec3(0.58, 0.56, 0.50), spec_col, 0.58);
    vec3 wet_highlights =
        spec_col * (spec_tight * 0.98 + spec_broad * 0.16 + spec2 * 0.30 + flow_streak * (0.20 + 0.34 * fresnel)) +
        rim_col * (rim_sharp * 0.58);

    // Restrained emissive styling: normal liquid reads cleanly glossy; peak Style / Bullet Time add glow
    vec3 emissive_tint = mix(vec3(1.0, 0.92, 0.50), vec3(0.72, 1.0, 0.30), uBulletTime);
    float emissive_amt = max(uBulletTime * 0.45, uStyleGlow * 0.28);
    float dark_legibility = (1.0 - clamp(uLightLevel, 0.0, 1.0)) * 0.20;

    vec3 rgb = base_lit +
               wet_highlights * (0.58 + 0.42 * light_factor) +
               emissive_tint * (emissive_amt * (0.42 + 0.58 * fresnel)) +
               uTint.rgb * dark_legibility;

    // Semi-translucent liquid core letting white porcelain read through + crisp opaque specular rims
    float base_alpha = clamp(uTint.a * vColor.a, 0.0, 1.0);
    float core_alpha = mix(0.40, 0.88, fresnel);
    float highlight_alpha = clamp(spec_tight * 0.48 + flow_streak * 0.18 + rim_sharp * 0.26, 0.0, 0.55);
    float final_alpha = clamp(base_alpha * (core_alpha + highlight_alpha), 0.16, 0.96);

    FragColor = vec4(rgb, final_alpha);
}
)GLSL";

// -----------------------------------------------------------------------------
// 3. Soft Analytic Droplet, Porcelain-Mist & Reward Spark Particle Shader
// -----------------------------------------------------------------------------
inline constexpr const char* kParticleVertBody = R"GLSL(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec2 aUv;

uniform mat4 uViewProj;
uniform mat4 uModel;

out vec4 vColor;
out vec2 vUv;
out float vMode;

void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vColor = aColor;
    vUv = aUv;
    vMode = aNormal.x;
    gl_Position = uViewProj * wp;
}
)GLSL";

inline constexpr const char* kParticleFragBody = R"GLSL(
in vec4 vColor;
in vec2 vUv;
in float vMode;

uniform float uLightLevel;

out vec4 FragColor;

void main() {
    // vUv in [0,1] -> p in [-1,1], where +y aligns with particle travel direction
    vec2 p = vUv * 2.0 - 1.0;
    float r2 = dot(p, p);
    if (r2 > 1.0) discard;
    float r = sqrt(r2);

    float shape_alpha = 0.0;
    vec3 rgb = vColor.rgb;
    float light_mod = 0.48 + 0.52 * clamp(uLightLevel, 0.22, 1.0);

    if (vMode < 0.5) {
        // Mode 0: Soft porcelain-hugging mist / sheen (ultra-smooth radial fade, zero hard edge)
        float soft = 1.0 - smoothstep(0.04, 1.0, r);
        shape_alpha = soft * soft;
        rgb = mix(rgb * light_mod, vec3(0.98, 0.99, 1.0), 0.28 * (1.0 - r));
    } else if (vMode < 1.5) {
        // Mode 1: Crisp glossy water droplet / velocity-oriented teardrop
        float pinch = mix(1.52, 0.92, smoothstep(-1.0, 0.45, p.y));
        vec2 q = vec2(p.x * pinch, p.y);
        float dr = length(q);
        shape_alpha = 1.0 - smoothstep(0.50, 0.96, dr);
        if (shape_alpha < 0.01) discard;
        float glint = 1.0 - smoothstep(0.0, 0.36, length(p - vec2(-0.16, 0.24)));
        float edge = smoothstep(0.32, 0.85, dr);
        rgb = rgb * light_mod + vec3(1.0, 0.99, 0.94) * (glint * 0.58 + edge * 0.22);
    } else {
        // Mode 2: Celebratory golden / chartreuse reward spark (crisp starburst + warm halo)
        float core = 1.0 - smoothstep(0.0, 0.42, r);
        float cross_arm = exp(-abs(p.x) * 7.2) * exp(-abs(p.y) * 2.3) +
                          exp(-abs(p.y) * 7.2) * exp(-abs(p.x) * 2.3);
        float halo = (1.0 - smoothstep(0.14, 1.0, r)) * 0.46;
        shape_alpha = clamp(core + cross_arm * 0.65 + halo, 0.0, 1.0);
        rgb = mix(rgb, vec3(1.0, 0.99, 0.88), clamp(core * 0.72 + cross_arm * 0.32, 0.0, 1.0));
    }

    float out_a = vColor.a * shape_alpha;
    if (out_a < 0.008) discard;
    FragColor = vec4(rgb, out_a);
}
)GLSL";

// -----------------------------------------------------------------------------
// 3. Minimal 2D Solid HUD / Safe-Frame Overlay Shader
// -----------------------------------------------------------------------------
inline constexpr const char* kHudVertBody = R"GLSL(
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aColor;

uniform vec2 uViewport;

out vec4 vColor;

void main() {
    vec2 ndc = (aPos / max(uViewport, vec2(1.0))) * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
    vColor = aColor;
}
)GLSL";

inline constexpr const char* kHudFragBody = R"GLSL(
in vec4 vColor;
out vec4 FragColor;

void main() {
    FragColor = vColor;
}
)GLSL";

// -----------------------------------------------------------------------------
// 4. 2D Textured Overlay Shader (CJK/ASCII TrueType Font Atlas & Exhibition Card)
// -----------------------------------------------------------------------------
inline constexpr const char* kTex2DVertBody = R"GLSL(
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aColor;

uniform vec2 uViewport;

out vec2 vUv;
out vec4 vColor;

void main() {
    vec2 ndc = (aPos / max(uViewport, vec2(1.0))) * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
    vUv = aUv;
    vColor = aColor;
}
)GLSL";

inline constexpr const char* kTex2DFragBody = R"GLSL(
in vec2 vUv;
in vec4 vColor;

uniform sampler2D uTex;

out vec4 FragColor;

void main() {
    vec4 texel = texture(uTex, vUv);
    FragColor = texel * vColor;
}
)GLSL";

} // namespace gp::rhi::shaders
