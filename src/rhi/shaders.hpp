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
    float spec = pow(max(dot(N, normalize(L + vec3(0.0, 0.3, 0.9))), 0.0), 26.0) * (uGlossiness * 0.55);
    if (uGlossiness > 0.75 && N.y > 0.85) {
        float shimmer = 0.5 + 0.5 * sin(vWorldPos.x * 7.0 + vWorldPos.z * 5.0);
        spec += 0.22 * shimmer * uGlossiness;
    }

    // Balanced cel-shaded energy so bright porcelain keeps subtle 3D concavity rather than clipping flat white
    vec3 lit = vColor.rgb * grout * (uAmbientColor * 0.84 + uLightColor * (cel * 0.78)) + vec3(spec);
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

    // True view-dependent Fresnel: clearer translucent liquid core framed by glossy optical silhouette edges
    float fresnel = pow(1.0 - ndv, 2.2);
    float rim_edge = pow(1.0 - ndv, 3.8);
    float inner_band = smoothstep(0.18, 0.62, 1.0 - ndv) * (1.0 - smoothstep(0.70, 0.96, 1.0 - ndv));

    // Surgical overhead fluorescent specular glints (high exponent avoids washing liquid out to white)
    vec3 L1 = normalize(uLightDir);
    vec3 H1 = normalize(L1 + V);
    float spec_tight = pow(max(dot(N, H1), 0.0), 88.0);
    vec3 L2 = normalize(vec3(-0.34, 0.92, -0.18));
    float spec2 = pow(max(dot(N, normalize(L2 + V)), 0.0), 56.0);

    // Asymmetric elongated longitudinal flow-streak highlights (zero horizontal rings or spiral stripes)
    float s1 = periodicNoiseX(vec2(vUv.x * 5.0, vUv.y * 2.1 - uTime * 7.8), 5.0);
    float s2 = periodicNoiseX(vec2(vUv.x * 8.0 + 1.7, vUv.y * 3.8 - uTime * 11.2), 8.0);
    float streak_mix = s1 * 0.62 + s2 * 0.38;
    float flow_streak = smoothstep(0.60, 0.92, streak_mix);
    float density_var = 0.92 + 0.14 * (s1 - 0.5);

    // True Beer-Lambert spectral absorption (T^2 along thicker grazing optical path):
    // Deepens amber gold into warm honey AND keeps clear tap water / rainbow hues crystal-pure!
    vec3 core_col = mix(uTint.rgb, vec3(1.0), 0.08);
    vec3 edge_depth_col = mix(uTint.rgb * 0.84, uTint.rgb * uTint.rgb, 0.78);
    vec3 body_col = mix(core_col, edge_depth_col, inner_band * 0.85 + fresnel * 0.48);
    float light_factor = 0.48 + 0.52 * clamp(uLightLevel, 0.22, 1.0);
    vec3 base_lit = body_col * vColor.rgb * density_var * light_factor;

    // Crisp wet specular glints & slim Fresnel rim highlight (never washes core out to flat white)
    vec3 spec_col = vec3(1.0, 0.99, 0.92);
    vec3 wet_highlights = spec_col * (
        spec_tight * 0.88 +
        spec2 * 0.32 +
        flow_streak * (0.18 + 0.36 * fresnel) +
        rim_edge * 0.42
    );

    // Restrained emissive styling: clean glossy liquid normally; elevated glow only for Bullet Time / peak Style
    vec3 emissive_tint = mix(vec3(1.0, 0.86, 0.24), vec3(0.72, 1.0, 0.28), uBulletTime);
    float emissive_amt = max(uBulletTime * 0.48, uStyleGlow * 0.30);
    float dark_legibility = (1.0 - clamp(uLightLevel, 0.0, 1.0)) * 0.24;

    vec3 rgb = base_lit +
               wet_highlights * (0.55 + 0.45 * light_factor) +
               emissive_tint * (emissive_amt * (0.35 + 0.65 * fresnel)) +
               uTint.rgb * dark_legibility;

    // Semi-translucent liquid core letting cool porcelain read subtly through + crisp high-contrast glossy rim
    float base_alpha = clamp(uTint.a * vColor.a, 0.0, 1.0);
    float core_alpha = mix(0.56, 0.94, fresnel);
    float highlight_alpha = clamp(spec_tight * 0.38 + flow_streak * 0.16 + rim_edge * 0.24, 0.0, 0.42);
    float final_alpha = clamp(base_alpha * (core_alpha + highlight_alpha), 0.24, 0.97);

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
        // Mode 1: Crisp glossy water droplet / velocity-oriented teardrop with rich contrast on porcelain
        float pinch = mix(1.52, 0.92, smoothstep(-1.0, 0.45, p.y));
        vec2 q = vec2(p.x * pinch, p.y);
        float dr = length(q);
        shape_alpha = 1.0 - smoothstep(0.52, 0.96, dr);
        if (shape_alpha < 0.01) discard;
        float glint = 1.0 - smoothstep(0.0, 0.32, length(p - vec2(-0.16, 0.26)));
        float edge_depth = smoothstep(0.42, 0.88, dr);
        vec3 body = mix(rgb * light_mod, rgb * vec3(0.76, 0.66, 0.42) * light_mod, edge_depth * 0.65);
        rgb = body + vec3(1.0, 0.99, 0.94) * (glint * 0.55);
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
// 4. Glossy Cartoon Wet Splat Decal Shader (Analytic Organic Puddle, Zero Textures)
// -----------------------------------------------------------------------------
inline constexpr const char* kSplatVertBody = R"GLSL(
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

inline constexpr const char* kSplatFragBody = R"GLSL(
in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vColor;
in vec2 vUv;

uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform float uLightLevel;

out vec4 FragColor;

void main() {
    vec2 p = vUv * 2.0 - 1.0;
    float r = length(p);
    if (r > 1.0) discard;

    // Safe atan avoiding (0, 0) undefined behavior on strict WebGL 2 drivers
    float ang = atan(p.y, p.x + 1e-6);

    // Multi-lobe organic puddle silhouette + 2 comic splash satellite droplets
    float lobe = 0.70
        + 0.13 * sin(ang * 3.0 + 0.5)
        + 0.09 * cos(ang * 5.0 - 1.1)
        + 0.05 * sin(ang * 7.0 + 2.2);
    float main_mask = 1.0 - smoothstep(lobe - 0.11, lobe, r);

    float sat1 = 1.0 - smoothstep(0.07, 0.13, length(p - vec2(0.76, 0.34)));
    float sat2 = 1.0 - smoothstep(0.05, 0.10, length(p - vec2(-0.68, -0.44)));
    float mask = clamp(max(main_mask, max(sat1, sat2)), 0.0, 1.0);
    if (mask < 0.02) discard;

    // Glossy wet surface shading: Fresnel + overhead light reflection + meniscus highlight crescent
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(uLightDir);
    vec3 H = normalize(L + V);
    float ndv = clamp(dot(N, V), 0.0, 1.0);
    float fresnel = pow(1.0 - ndv, 2.2);
    float spec = pow(max(dot(N, H), 0.0), 48.0);

    float rim_band = smoothstep(lobe - 0.22, lobe - 0.03, r) * main_mask;
    float crescent = smoothstep(0.20, 0.88, dot(normalize(p + vec2(1e-4)), normalize(vec2(-0.55, 0.75)))) * rim_band;

    float light_mod = 0.45 + 0.55 * clamp(uLightLevel, 0.22, 1.0);
    vec3 body_col = vColor.rgb * vec3(0.92, 0.84, 0.52) * light_mod;
    vec3 edge_col = vColor.rgb * vec3(0.74, 0.58, 0.24) * light_mod;
    vec3 rgb = mix(body_col, edge_col, rim_band * 0.55)
             + vec3(1.0, 0.99, 0.92) * (spec * 0.65 + crescent * 0.55 + fresnel * 0.24) * light_mod;

    float alpha = clamp(vColor.a * mask * (0.72 + 0.24 * rim_band + 0.18 * fresnel), 0.0, 0.94);
    FragColor = vec4(rgb, alpha);
}
)GLSL";

// -----------------------------------------------------------------------------
// 4b. Clinging Soggy Wet-Tissue Decal Shader (Damp Translucent Edges + Wet Sheen)
// -----------------------------------------------------------------------------
inline constexpr const char* kWetTissueFragBody = R"GLSL(
in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vColor;
in vec2 vUv;

uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform float uLightLevel;

out vec4 FragColor;

void main() {
    vec2 p = vUv * 2.0 - 1.0;
    // Slight soggy gravity droop along -p.y + gentle organic crumpled wet paper border
    vec2 q = p;
    q.x *= mix(1.06, 0.88, smoothstep(-1.0, 1.0, p.y));
    float edge_warp = 0.06 * sin(p.x * 7.5 + 0.6) * cos(p.y * 6.5 - 0.4)
                    + 0.04 * sin((p.x + p.y) * 9.0);
    float box_d = max(abs(q.x), abs(q.y)) + edge_warp;
    if (box_d > 0.96) discard;

    // Soft clinging wet border + subtle damp moisture ring bleeding just beyond the fibers
    float paper_mask = 1.0 - smoothstep(0.76, 0.90, box_d);
    float damp_halo  = (1.0 - smoothstep(0.84, 0.96, box_d)) * (1.0 - paper_mask);
    float mask = clamp(paper_mask + damp_halo * 0.62, 0.0, 1.0);
    if (mask < 0.02) discard;

    // Clinging fiber creases + glossy wet specular sheen
    float crease = 0.5 + 0.5 * sin(p.x * 11.0 + sin(p.y * 5.0) * 1.6) * cos(p.y * 9.0 - 0.8);
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(uLightDir);
    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), 38.0);
    float fresnel = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 2.4);

    float light_mod = 0.44 + 0.56 * clamp(uLightLevel, 0.22, 1.0);
    // Noticeably darker translucent damp gray-white vs bright dry white paper!
    vec3 core_col = vec3(0.76, 0.80, 0.79) * (0.90 + 0.14 * crease) * light_mod;
    vec3 damp_col = vec3(0.42, 0.50, 0.48) * light_mod;
    vec3 rgb = mix(damp_col, core_col, paper_mask)
             + vec3(0.95, 0.99, 1.0) * (spec * 0.52 + fresnel * 0.26) * light_mod;

    float alpha = clamp(mix(0.46, 0.80, paper_mask) * mask * vColor.a, 0.0, 0.86);
    FragColor = vec4(rgb, alpha);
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
