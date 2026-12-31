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
inline constexpr const char* kGlslHeader = "#version 300 es\nprecision highp float;\nprecision highp sampler2D;\n";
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
uniform int uDebugView;
uniform float uAnomalyLevel;
uniform float uNpr2dMix;
uniform float uDawnMix;

out vec4 FragColor;

void main() {
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 L = normalize(uLightDir);
    float ndl = max(dot(N, L), 0.0);

    if (uDebugView == 1) {
        FragColor = vec4(N * 0.5 + 0.5, 1.0);
        return;
    }
    if (uDebugView == 2 || uDebugView == 3) {
        float hemi = 0.24 + 0.56 * (dot(N, L) * 0.5 + 0.5) + 0.16 * max(N.y, 0.0);
        FragColor = vec4(vec3(0.75, 0.77, 0.80) * clamp(hemi, 0.20, 1.02), 1.0);
        return;
    }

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

    // Probabilistic 3D-to-2D Semi-Uncanny Escalation (driven by uNpr2dMix, ZERO effect when < 0.02!)
    if (uNpr2dMix >= 0.02 && uDawnMix < 0.05) {
        float npr_t = clamp(uNpr2dMix, 0.0, 1.0);
        // Flatten into crisp 2-band graphic-novel cel + cool cyan-violet shadows!
        float cel2 = smoothstep(0.32, 0.38, ndl);
        vec3 shadow_col = vColor.rgb * vec3(0.42, 0.54, 0.82) * 0.68;
        vec3 light_col2 = vColor.rgb * (uLightColor * 0.92 + vec3(0.08, 0.12, 0.18));
        vec3 npr_rgb = mix(shadow_col, light_col2, cel2) * grout + vec3(spec * 0.35);
        // Screen-space architectural ink contour via fwidth(N) & depth discontinuity
        float n_edge = length(fwidth(N));
        float p_edge = length(fwidth(vWorldPos));
        float ink = clamp(smoothstep(0.24, 0.62, n_edge) * 0.72 + smoothstep(0.45, 1.25, p_edge) * 0.35, 0.0, 0.82);
        npr_rgb = mix(npr_rgb, vec3(0.08, 0.07, 0.17), ink * npr_t);
        final_rgb = mix(final_rgb, npr_rgb, npr_t * 0.88);
    }

    // Golden-hour Dawn Ascension warm radiance (clean & serene)
    if (uDawnMix > 0.01) {
        if (vUv.x < -1.5) {
            // Radiant unlit emissive sunrise sun disc & warm halo
            FragColor = vec4(vColor.rgb * 1.12, vColor.a);
            return;
        }
        float warm_rim = pow(1.0 - max(dot(N, vec3(0.0, 0.0, 1.0)), 0.0), 2.0);
        final_rgb = mix(final_rgb, final_rgb * vec3(1.12, 0.97, 0.82) + vec3(0.24, 0.14, 0.05) * warm_rim, uDawnMix * 0.55);
    }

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
// 4c. Genshin-Style NPR Anime Bunny Character Shader (GLSL 330 Core / 300 ES Common Subset)
//     - GPU Idle Breathing Micro-Motion (zero CPU rebuild, heels stay planted!)
//     - 2D SDF Face Shadow Map (zero spherical 3D vertex-normal cheek/chin muddiness!)
//     - Warm 2-Tone Cel Ramp preserving exact v0.1.13 radiant porcelain brightness
//     - Glossy Patent-Leather Specular + Fresnel Sheer Black Fishnet Stockings
//     - Tinted Inverted-Hull Cartoon Outline Pass (zero pure black, zero face smudge!)
// -----------------------------------------------------------------------------
inline constexpr const char* kBunnyVertBody = R"GLSL(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec2 aUv;

uniform mat4 uViewProj;
uniform mat4 uModel;
uniform float uTime;

out vec3 vLocalPos;
out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vHeadFwd;
out vec3 vHeadRight;
out vec4 vColor;
out vec2 vUv;

void main() {
    // Keep canonical local coordinates for razor-clean garment & fishnet evaluation
    vLocalPos = aPos;

    // Organic idle breathing micro-motion (~0.35 Hz): heels stay firmly planted on floor,
    // chest/bust gently expands and upper torso/head/tray rise cohesively with zero gaps!
    float br = sin(uTime * 2.2);
    float sway = sin(uTime * 1.05);
    float upper_lift = smoothstep(1.04, 1.38, aPos.y);
    float chest_band = smoothstep(1.02, 1.22, aPos.y) * (1.0 - 0.72 * smoothstep(1.34, 1.48, aPos.y));
    float front_chest = smoothstep(0.00, 0.11, aPos.z);

    vec3 anim_pos = aPos;
    anim_pos.y += 0.0030 * br * upper_lift;
    anim_pos.z += 0.0036 * br * chest_band * front_chest;
    anim_pos.x += 0.0022 * sway * smoothstep(0.42, 1.32, aPos.y);

    vec4 wp = uModel * vec4(anim_pos, 1.0);
    vWorldPos = wp.xyz;
    vNormal = normalize(mat3(uModel) * aNormal);
    vHeadFwd = normalize(mat3(uModel) * vec3(0.0, 0.0, 1.0));
    vHeadRight = normalize(mat3(uModel) * vec3(1.0, 0.0, 0.0));
    vColor = aColor;
    vUv = aUv;
    gl_Position = uViewProj * wp;
}
)GLSL";

inline constexpr const char* kBunnyFragBody = R"GLSL(
in vec3 vLocalPos;
in vec3 vWorldPos;
in vec3 vNormal;
in vec3 vHeadFwd;
in vec3 vHeadRight;
in vec4 vColor;
in vec2 vUv;

uniform sampler2D uFaceTex;
uniform sampler2D uFaceSdfTex;
uniform sampler2D uContactDepthTex;
uniform mat4 uViewProj;
uniform float uHasContactDepth;
uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uAmbientColor;
uniform float uLightLevel;
uniform float uHighlightBoost;
uniform int uDebugView;
uniform float uSkinCelLo;
uniform float uSkinCelHi;
uniform float uSkinCelDark;
uniform float uCleavageYLo0;
uniform float uCleavageYLo1;
uniform float uCleavageYHi0;
uniform float uCleavageYHi1;
uniform float uCleavageXInner;
uniform float uCleavageXOuter;
uniform float uCleavageAoStrength;
uniform float uCleavageLineEnabled;
uniform float uCleavageLineDarkness;
uniform float uCleavageLineOpacity;
uniform float uCleavageLineWidth;
uniform float uCleavageLineFeather;
uniform float uCleavageLineYLo;
uniform float uCleavageLineYHi;
uniform float uArmpitLineEnabled;
uniform float uArmpitLineDarkness;
uniform float uArmpitLineOpacity;
uniform float uArmpitLineWidth;
uniform float uArmpitLineFeather;
uniform vec2 uArmPoseRaise;
uniform float uUpperChestNormalBlend;
uniform float uBodyYScale;
uniform float uSpineSwayX;
uniform float uSpineSwayZ;

out vec4 FragColor;

float safe_smoothstep(float e0, float e1, float x) {
    float hi = max(e1, e0 + 0.0001);
    return smoothstep(e0, hi, x);
}

void main() {
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L1 = normalize(uLightDir);
    // Character-aligned cool-neon back rim (L2) and warm front beauty fill (L3)
    vec3 L2 = normalize(vec3(-L1.x, 0.52, -L1.z));
    vec3 L3 = normalize(vec3(L1.x * 0.55 + vHeadFwd.x * 0.52, 0.36, L1.z * 0.55 + vHeadFwd.z * 0.52));

    // Character Studio Visual Debug Modes (1 = Vertex Normals RGB, 2/3 = Neutral Gray Clay)
    if (uDebugView == 1) {
        FragColor = vec4(N * 0.5 + 0.5, 1.0);
        return;
    }
    if (uDebugView == 2 || uDebugView == 3) {
        float clay_l1 = max(dot(N, L1), 0.0);
        float clay_l2 = max(dot(N, L2), 0.0);
        float clay_l3 = max(dot(N, L3), 0.0);
        float clay_val = 0.22 + 0.62 * clay_l1 + 0.12 * clay_l2 + 0.14 * clay_l3 + 0.06 * max(N.y, 0.0);
        vec3 clay_col = vec3(0.76, 0.77, 0.79) * clamp(clay_val, 0.18, 1.04);
        FragColor = vec4(clay_col, 1.0);
        return;
    }

    float ndl2 = max(dot(N, L2), 0.0);
    float ndl3 = max(dot(N, L3), 0.0);
    float ndv  = clamp(dot(N, V), 0.0, 1.0);
    float fresnel = pow(1.0 - ndv, 2.8);

    vec3 H1 = normalize(L1 + V);
    vec3 H2 = normalize(L2 + V);
    vec3 H3 = normalize(L3 + V);

    // Crisp warm 2-tone cel ramp for general materials & accessories
    float wrap_l = clamp(dot(N, L1) * 0.54 + 0.46, 0.0, 1.0);
    float soft_cel = mix(0.58, 1.00, smoothstep(0.36, 0.52, wrap_l));
    vec3 diffuse_light = uAmbientColor * 0.68 + uLightColor * (soft_cel * 0.56)
                       + vec3(0.15, 0.13, 0.23) * (ndl2 * 0.32)
                       + vec3(0.22, 0.19, 0.18) * (ndl3 * 0.28);

    vec3 final_rgb = vec3(0.0);

    if (vUv.x < -0.5) {
        // =====================================================================
        // CHANNEL A (uv.x < -0.5): GENSHIN-STYLE 2D SDF FACE SHADOW MAP
        //   ZERO spherical 3D vertex-normal shading! Horizontal light angle
        //   against head world forward/right vectors drives clean 2D anime cel!
        // =====================================================================
        vec2 fuv = clamp(vec2(-(vUv.x + 1.0), vUv.y), vec2(0.004), vec2(0.996));
        vec3 face_tex = texture(uFaceTex, fuv).rgb;
        float is_porcelain_anime = smoothstep(0.93, 0.96, vColor.r);

        vec2 head_f = normalize(vec2(vHeadFwd.x, vHeadFwd.z) + vec2(1e-5, 0.0));
        vec2 head_r = normalize(vec2(vHeadRight.x, vHeadRight.z) + vec2(1e-5, 0.0));
        vec2 light_xz = normalize(vec2(L1.x, L1.z) + vec2(1e-5, 0.0));
        float l_dot_f = clamp(dot(head_f, light_xz), -1.0, 1.0);
        float l_dot_r = dot(head_r, light_xz);

        // Flip SDF shadow map U horizontally for left vs. right light incidence
        vec2 sdf_uv = vec2((l_dot_r >= 0.0) ? fuv.x : (1.0 - fuv.x), fuv.y);
        float sdf_thresh = texture(uFaceSdfTex, sdf_uv).r;
        float light_ang = acos(l_dot_f) / 3.14159265;
        float sdf_feather = mix(0.055, 0.026, is_porcelain_anime);
        float fcel = smoothstep(light_ang - sdf_feather, light_ang + sdf_feather, sdf_thresh);

        // Clean 2-tone warm peachy-rose cel ramp + delicate warm coral SSS glow right along SDF terminator!
        float face_sss = exp(-pow((sdf_thresh - light_ang) / 0.052, 2.0)) * is_porcelain_anime;
        vec3 warm_face = mix(face_tex * vec3(0.95, 0.80, 0.78), face_tex, mix(0.24, 1.00, fcel));
        warm_face += vec3(0.98, 0.48, 0.40) * (face_sss * 0.065);

        // Soft scalloped bangs cast shadow across upper forehead so 3D Bezier bangs & 2D face share one world
        float bang_wave = 0.618 + 0.030 * cos((fuv.x - 0.50) * 26.0)
                        + 0.012 * cos((fuv.x - 0.50) * 52.0) - 0.036 * abs(fuv.x - 0.50);
        float bangs_shadow = smoothstep(bang_wave - 0.038, bang_wave + 0.032, fuv.y) * is_porcelain_anime;
        warm_face = mix(warm_face, warm_face * vec3(0.89, 0.82, 0.88), bangs_shadow * 0.52);

        // Exact v0.1.13 luminous porcelain anime face brightness weights (zero darkening!)
        float face_fill = max(dot(normalize(vHeadFwd), L3), 0.0);
        vec3 raw_face_light = uAmbientColor * 0.78
                            + uLightColor * (mix(0.84, 1.00, fcel) * 0.54)
                            + vec3(0.22, 0.20, 0.22) * (face_fill * 0.28);
        float face_luma = dot(raw_face_light, vec3(0.34, 0.44, 0.22));
        vec3 warm_face_light = mix(raw_face_light, vec3(face_luma) * vec3(1.03, 0.99, 0.93), 0.30);
        vec3 face_over = max(warm_face_light - vec3(0.95), vec3(0.0));
        vec3 face_light = clamp(warm_face_light - face_over + face_over / (vec3(1.0) + face_over * 2.0),
                                vec3(0.68), vec3(1.06));
        final_rgb = warm_face * face_light
                  + vec3(0.98, 0.80, 0.88) * (fresnel * 0.045);
    } else if (vUv.x > 6.5) {
        // =====================================================================
        // CHANNEL S (uv.x in (6.5, 7.5]): SHEER NYLON STOCKINGS (FRESNEL SHOW-THROUGH)
        //   Camera-facing surfaces blend smoothly toward warm underlying skin,
        //   while grazing silhouette edges thicken to deep rich opaque nylon!
        // =====================================================================
        float denier = clamp(vUv.y, 0.0, 1.0);
        float wrap_s = clamp(dot(N, L1) * 0.44 + 0.56, 0.0, 1.0);
        float s_cel = safe_smoothstep(uSkinCelLo, uSkinCelHi, wrap_s);
        vec3 skin_under = mix(vec3(0.96, 0.88, 0.87) * vec3(0.94, 0.78, 0.77), vec3(0.96, 0.88, 0.87), mix(0.35, 1.0, s_cel));
        vec3 skin_lit_s = skin_under * clamp(uAmbientColor * 0.74 + uLightColor * (mix(uSkinCelDark, 1.0, s_cel) * 0.56)
                                           + vec3(0.22, 0.19, 0.19) * (ndl3 * 0.24), vec3(0.58), vec3(1.02));

        // View-angle Fresnel opacity: exact baseline at denier=0.68 (0.95 edge / 0.34 center),
        // smoothly scaling down to ultra-sheer near 0.0 and up to opaque tights at 1.0!
        float fresnel_show = pow(ndv, 0.82);
        float edge_op = 0.95 * smoothstep(0.0, 0.68, denier) + 0.04 * smoothstep(0.68, 1.0, denier);
        float center_op = 0.34 * clamp(denier / 0.68, 0.0, 1.0) + 0.64 * smoothstep(0.68, 1.0, denier);
        float nylon_opacity = clamp(mix(edge_op, center_op, fresnel_show), 0.0, 0.99);

        // Subtle anti-aliased micro-knit nylon sheen
        float knit_fade = clamp(1.0 - fwidth(vLocalPos.y) * 120.0, 0.0, 1.0);
        float knit_tex = 0.5 + 0.5 * sin(vLocalPos.y * 520.0) * sin(atan(vLocalPos.x, vLocalPos.z + 1e-5) * 220.0);
        vec3 nylon_col = vColor.rgb * (0.94 + 0.10 * knit_tex * knit_fade);
        vec3 nylon_lit = nylon_col * (uAmbientColor * 0.56 + uLightColor * (mix(0.45, 1.00, s_cel) * 0.62)
                                    + vec3(0.14, 0.12, 0.24) * (ndl2 * 0.28));

        float nylon_spec = pow(max(dot(N, H1), 0.0), 30.0) * 0.24
                         + pow(max(dot(N, H3), 0.0), 20.0) * 0.14;
        vec3 sheer_rgb = mix(skin_lit_s, nylon_lit, nylon_opacity)
                       + mix(vec3(0.88, 0.82, 0.92), vec3(0.98, 0.90, 0.94), fresnel_show) * nylon_spec
                       + vec3(0.46, 0.42, 0.68) * (pow(1.0 - ndv, 3.0) * 0.16);
        final_rgb = sheer_rgb;
    } else if (vUv.x > 5.5) {
        // =====================================================================
        // CHANNEL M (uv.x in (5.5, 6.5]): DEDICATED METAL / GOLD CHANNEL
        //   Crisp 2-band metallic cel contrast, sharp bright specular streaks,
        //   and warm golden Fresnel grazing reflections!
        // =====================================================================
        float polish = clamp(vUv.y, 0.0, 1.0);
        float m_ndl = dot(N, L1) * 0.5 + 0.5;
        float m_mid = smoothstep(0.24, 0.34, m_ndl);
        float m_hi  = smoothstep(0.54, 0.63, m_ndl);

        vec3 dark_bronze = vColor.rgb * vec3(0.38, 0.26, 0.14);
        vec3 mid_metal   = vColor.rgb * vec3(0.84, 0.75, 0.56);
        vec3 lit_metal   = vColor.rgb * vec3(1.16, 1.10, 0.92);
        vec3 metal_band  = mix(mix(dark_bronze, mid_metal, m_mid), lit_metal, m_hi);

        float ndh1 = max(dot(N, H1), 0.0);
        float ndh2 = max(dot(N, H2), 0.0);
        float ndh3 = max(dot(N, H3), 0.0);
        // Crisp anime metallic highlight streak + focused specular sparkle
        float spec_streak = smoothstep(0.84, 0.91, ndh1) * (0.48 + 0.36 * polish);
        float spec_sharp  = pow(ndh1, mix(36.0, 115.0, polish)) * (0.78 + 0.42 * polish);
        float spec_fill   = pow(ndh3, 28.0) * 0.32 + pow(ndh2, 32.0) * 0.28;
        float metal_rim   = pow(1.0 - ndv, 2.3) * (0.34 + 0.18 * polish);

        vec3 metal_env = uAmbientColor * 0.52 + uLightColor * 0.72 + vec3(0.18, 0.15, 0.10);
        vec3 glint_col = mix(vec3(1.00, 0.95, 0.76), vec3(1.00, 0.99, 0.94), polish * 0.55);
        final_rgb = metal_band * metal_env
                  + glint_col * (spec_streak + spec_sharp + spec_fill)
                  + mix(vColor.rgb, vec3(1.00, 0.92, 0.62), 0.65) * metal_rim;
    } else if (vUv.x > 4.5) {
        // =====================================================================
        // CHANNEL F2 (uv.x in (4.5, 5.5]): SHEER TULLE / ORGANZA VEIL & GLOWING HALO VFX
        //   vColor.a = opacity; uv.y in [0,1] = tulle sheen; uv.y > 1.5 = luminous energy halo!
        // =====================================================================
        if (vUv.y > 1.5) {
            float rim_h = pow(1.0 - ndv, 1.8);
            vec3 glow_core = vColor.rgb * (1.28 + 0.46 * pow(ndv, 1.1))
                           + mix(vColor.rgb, vec3(0.96, 0.88, 1.00), 0.62) * (0.28 + 0.44 * rim_h);
            float glow_a = clamp(vColor.a * (0.76 + 0.36 * rim_h), 0.0, 1.0);
            FragColor = vec4(glow_core, glow_a);
            return;
        }
        float sheen = clamp(vUv.y, 0.0, 1.0);
        float rim_t = pow(1.0 - ndv, 2.2);
        vec3 tulle_lit = vColor.rgb * (diffuse_light * 0.94 + vec3(0.04, 0.04, 0.08));
        float soft_spec = pow(max(dot(N, H1), 0.0), 14.0) * 0.12
                        + pow(max(dot(N, H3), 0.0), 10.0) * 0.09;
        vec3 tulle_sheen_col = mix(vColor.rgb * 1.35 + vec3(0.28, 0.24, 0.34), vec3(0.95, 0.94, 1.00), 0.35 + 0.25 * sheen);
        vec3 tulle_rgb = tulle_lit
                       + tulle_sheen_col * (soft_spec * (0.45 + 0.55 * sheen))
                       + tulle_sheen_col * (rim_t * 0.15 * (0.40 + 0.60 * sheen));
        tulle_rgb *= clamp(uLightLevel, 0.25, 1.0);
        tulle_rgb += vec3(0.98, 0.84, 0.26) * (uHighlightBoost * 0.10);
        // Grazing-aware opacity: sheer cloth reads denser toward silhouettes
        float tulle_a = clamp(vColor.a * (0.82 + 0.52 * rim_t + 0.12 * sheen), 0.0, 1.0);
        FragColor = vec4(tulle_rgb, tulle_a);
        return;
    } else if (vUv.x > 3.5) {
        // =====================================================================
        // CHANNEL F1 (uv.x in (3.5, 4.5]): UPGRADED SATIN / BROCADE / LACE CLOTH
        //   Rich hue-shifted cel shadows, albedo-tinted anisotropic fabric sheen,
        //   and distance-anti-aliased procedural micro-weave tactility!
        // =====================================================================
        float sheen = clamp(vUv.y, 0.0, 1.0);
        float wrap_c = clamp(dot(N, L1) * 0.50 + 0.50, 0.0, 1.0);
        float cloth_cel = smoothstep(0.33, 0.51, wrap_c);

        // Hue-shifted rich anime cel shadow color based on fabric albedo (NO flat gray!)
        float c_luma = dot(vColor.rgb, vec3(0.299, 0.587, 0.114));
        float is_warm_red = smoothstep(0.08, 0.28, vColor.r - vColor.b);
        float is_dark_fab = 1.0 - smoothstep(0.14, 0.32, c_luma);
        float is_white_fab = smoothstep(0.68, 0.86, c_luma);
        vec3 sh_tint = vec3(0.56, 0.55, 0.78);                            // Default cobalt-violet shadow
        sh_tint = mix(sh_tint, vec3(0.54, 0.28, 0.44), is_warm_red);      // Reds -> deep rich wine/plum!
        sh_tint = mix(sh_tint, vec3(0.46, 0.42, 0.70), is_dark_fab);      // Dark -> deep indigo-violet!
        sh_tint = mix(sh_tint, vec3(0.74, 0.78, 0.89), is_white_fab);     // White -> crisp cool blue-gray!

        // Subtle distance-anti-aliased procedural micro-weave / brocade variation (zero external textures!)
        float weave_fade = clamp(1.0 - fwidth(vLocalPos.y) * 95.0, 0.0, 1.0);
        float ang_c = atan(vLocalPos.x, vLocalPos.z + 1e-5);
        float twill_a = sin((vLocalPos.y * 280.0 + ang_c * 68.0));
        float twill_b = sin((vLocalPos.y * 280.0 - ang_c * 68.0));
        float brocade = (0.5 + 0.5 * twill_a * twill_b) * weave_fade;
        vec3 woven_albedo = vColor.rgb * (1.0 + (brocade - 0.5) * mix(0.07, 0.12, sheen));

        vec3 cloth_hue_base = mix(woven_albedo * sh_tint, woven_albedo, mix(0.18, 1.00, cloth_cel));
        vec3 cloth_light = uAmbientColor * 0.66 + uLightColor * (mix(0.66, 1.04, cloth_cel) * 0.64)
                         + vec3(0.14, 0.13, 0.24) * (ndl2 * 0.26)
                         + vec3(0.22, 0.19, 0.19) * (ndl3 * 0.24);

        // Albedo-tinted anisotropic-inspired soft fabric sheen (ZERO dusty-blue glare on crimson/gold!)
        vec3 sheen_tint = mix(woven_albedo * 0.68 + vec3(0.28, 0.24, 0.26), vec3(1.00, 0.97, 0.93), 0.30 + 0.28 * sheen) * uLightColor;
        float aniso_band = 0.72 + 0.28 * sin(vLocalPos.y * 190.0 + ndv * 3.14) * weave_fade;
        float sheen_broad = pow(max(dot(N, H1), 0.0), 11.0) * 0.18 * aniso_band;
        float sheen_silk  = pow(max(dot(N, H1), 0.0), 34.0) * (0.12 + 0.08 * brocade);
        float sheen_fill  = pow(max(dot(N, H3), 0.0), 16.0) * 0.09;
        float cloth_rim   = pow(1.0 - ndv, 2.9) * mix(0.07, 0.22, sheen);
        final_rgb = cloth_hue_base * cloth_light
                  + sheen_tint * ((sheen_broad + sheen_silk + sheen_fill) * (0.28 + 0.72 * sheen))
                  + sheen_tint * cloth_rim;
    } else if (vUv.x > 2.5) {
        // =====================================================================
        // CHANNEL B (uv.x in (2.5, 3.5]): PHYSICAL PATENT-LEATHER BODYSUIT SHELL (+3.4 mm)
        // =====================================================================
        float y = vLocalPos.y / max(uBodyYScale, 0.5);
        float dy_hip = (y - 0.85) / 0.14;
        float dy_ch  = (y - 1.24) / 0.12;
        float sx = uSpineSwayX * (-0.022 * exp(-(dy_hip * dy_hip)) + 0.009 * exp(-(dy_ch * dy_ch)));
        float ax = abs(vLocalPos.x - sx);
        float front_w = clamp(vUv.y, 0.0, 1.0);

        // Subtle vertical corset/princess seam contouring
        float seam_d = abs(ax - 0.052) * mix(1.0, 1.8, 1.0 - front_w);
        float seam_groove = 1.0 - smoothstep(0.0020, 0.0052, seam_d);
        float seam_sheen = (1.0 - smoothstep(0.0040, 0.0110, seam_d)) * front_w * smoothstep(0.84, 0.94, y);
        vec3 suit_base = vColor.rgb * (1.0 - 0.22 * seam_groove);

        float spec_tight = pow(max(dot(N, H1), 0.0), 96.0) * 1.18;
        float spec_broad = pow(max(dot(N, H1), 0.0), 18.0) * 0.28;
        float spec_front = pow(max(dot(N, H3), 0.0), 42.0) * 0.44;
        float spec_neon  = pow(max(dot(N, H2), 0.0), 34.0) * 0.40;
        final_rgb = suit_base * (diffuse_light * 0.92 + vec3(0.05, 0.04, 0.08))
                  + vec3(0.96, 0.97, 1.00) * (spec_tight + spec_broad + spec_front * 0.85 + seam_sheen * 0.16)
                  + vec3(0.56, 0.86, 1.00) * spec_neon
                  + vec3(0.76, 0.82, 1.00) * (fresnel * 0.46);
    } else if (vUv.x > 1.5) {
        // =====================================================================
        // CHANNEL C (uv.x in (1.5, 2.5]): SILKY BEZIER HAIR RIBBONS +
        //   GENSHIN-STYLE SEGMENTED "ANGEL RING" HIGHLIGHTS + EYEBROW BANG TRANSLUCENCY!
        // =====================================================================
        float y_canon = vLocalPos.y / max(uBodyYScale, 0.5);
        float strand_t = clamp(vUv.y, 0.0, 1.0);
        float hair_cel = smoothstep(0.35, 0.51, wrap_l);

        // Harmonious cool-lavender / warm-plum shadow tinting
        float h_luma = dot(vColor.rgb, vec3(0.299, 0.587, 0.114));
        vec3 h_sh_tint = mix(vec3(0.68, 0.56, 0.86), vec3(0.83, 0.85, 0.98), smoothstep(0.25, 0.72, h_luma));
        vec3 hair_sh = mix(vColor.rgb * h_sh_tint, vColor.rgb, mix(0.24, 1.00, hair_cel));

        // Graphic Segmented "Angel Ring" Horizontal Cel Hair Highlight wrapping head crown!
        // Soften high-frequency zigzag modulation on rear head hemisphere so back hair reads silky.
        float head_ang = atan(vLocalPos.x, vLocalPos.z + 1e-5);
        float front_crown_w = smoothstep(-0.07, 0.03, vLocalPos.z);
        float ring_wave = (0.0085 * sin(head_ang * 18.0 + strand_t * 3.5)
                        + 0.0045 * cos(head_ang * 36.0 - strand_t * 6.0)) * mix(0.28, 1.0, front_crown_w);
        float view_shift = clamp(V.y, -0.45, 0.45) * 0.032;
        float ring_y1 = (y_canon - 1.588) + view_shift - ring_wave;
        float ring_y2 = (y_canon - 1.540) + view_shift * 0.8 - ring_wave * 0.7;
        float shard_gap = smoothstep(-0.35, 0.20, sin(head_ang * 24.0 + 0.6));
        float crown_mask = smoothstep(1.42, 1.51, y_canon) * (1.0 - smoothstep(1.66, 1.71, y_canon));
        float back_band_atten = mix(0.42, 1.00, front_crown_w);
        float angel_primary = (1.0 - smoothstep(0.007, 0.014, abs(ring_y1))) * (0.45 + 0.55 * shard_gap) * crown_mask * back_band_atten;
        float angel_secondary = (1.0 - smoothstep(0.004, 0.009, abs(ring_y2))) * (0.35 + 0.65 * (1.0 - shard_gap)) * crown_mask * 0.55 * back_band_atten;
        // Also carry a silky cel band along long flowing ponytails/locks (y < 1.45)
        float tail_halo = (1.0 - smoothstep(0.06, 0.13, abs(strand_t - 0.34))) * (1.0 - crown_mask) * 0.42;

        float hair_lit_gate = mix(0.32, 1.00, hair_cel);
        float hair_spec = (angel_primary * 0.62 + angel_secondary * 0.38 + tail_halo * 0.45) * hair_lit_gate
                        + pow(max(dot(N, H1), 0.0), 40.0) * 0.22
                        + pow(max(dot(N, H3), 0.0), 26.0) * 0.12;
        float hair_rim  = pow(max(dot(N, H2), 0.0), 22.0) * 0.26;
        vec3 angel_col = mix(vColor.rgb * 1.45 + vec3(0.32, 0.26, 0.38), vec3(1.00, 0.98, 1.00), 0.62);

        final_rgb = hair_sh * (diffuse_light * 0.98)
                  + angel_col * hair_spec
                  + mix(vColor.rgb + vec3(0.35, 0.35, 0.52), vec3(0.76, 0.86, 1.00), 0.55) * (hair_rim + fresnel * 0.22);

        // Hair-over-Eyebrow Translucency (uv.x > 2.20 on front bangs): softly reveals brow & upper lash behind bangs!
        if (vUv.x > 2.20) {
            float brow_y = smoothstep(1.522, 1.542, y_canon) * (1.0 - smoothstep(1.578, 1.602, y_canon));
            float brow_x = 1.0 - smoothstep(0.058, 0.082, abs(vLocalPos.x));
            float brow_z = smoothstep(0.068, 0.095, vLocalPos.z);
            float brow_trans = brow_y * brow_x * brow_z;
            float hair_alpha = mix(1.0, 0.72, brow_trans);
            final_rgb *= clamp(uLightLevel, 0.25, 1.0);
            final_rgb += vec3(0.98, 0.84, 0.26) * (uHighlightBoost * 0.24);
            FragColor = vec4(final_rgb, hair_alpha);
            return;
        }
    } else if (vUv.x > 0.5) {
        // =====================================================================
        // CHANNEL D (uv.x in (0.5, 1.5]): LIVING PORCELAIN SKIN (2-TONE CEL +
        //   MONOTONIC MICRO-SHADOWS: LAYER 1 BAKED CREASE AO + LAYER 2
        //   SUB-MM SCREEN-SPACE CONTACT SHADOWS) + FISHNETS
        // =====================================================================
        float y = vLocalPos.y / max(uBodyYScale, 0.5);
        float stock_dens = clamp((vUv.x - 0.55) / 0.45, 0.0, 2.0);
        // Unpack Layer 1 CPU baked micro-raymarch crease AO (vColor.a strictly in [0.10, 1.0])
        // Untouched skin vertices carry vColor.a == 1.0 -> baked_ao == 0.0!
        float baked_ao = clamp(1.0 - vColor.a, 0.0, 1.0);
        float dy_hip = (y - 0.85) / 0.14;
        float dy_ch  = (y - 1.24) / 0.12;
        float sx = uSpineSwayX * (-0.022 * exp(-(dy_hip * dy_hip)) + 0.009 * exp(-(dy_ch * dy_ch)));

        float dy_pel = (y - 0.84) / 0.11;
        float dy_wst = (y - 1.04) / 0.10;
        float dy_up  = (y - 1.30) / 0.10;
        float sz = uSpineSwayZ * (-0.014 * exp(-(dy_pel * dy_pel))
                                +  0.012 * exp(-(dy_wst * dy_wst))
                                -  0.010 * exp(-(dy_up * dy_up)));

        float lx = vLocalPos.x - sx;
        float lz = vLocalPos.z - sz;
        float arm_mask = clamp(vUv.y, 0.0, 1.0);
        float arm_excl = smoothstep(0.30, 0.56, arm_mask);

        float u_ang = abs(atan(lx, lz + 1e-6)) / 3.14159265;
        float ft = clamp(u_ang / 0.50, 0.0, 1.0);
        float y_bot_front = 0.744 + 0.210 * pow(ft, 1.32);
        float rt = clamp((1.0 - u_ang - 0.10) / 0.40, 0.0, 1.0);
        float y_bot_back = 0.744 + 0.210 * pow(rt, 0.70);
        float bot_front_w = smoothstep(0.54, 0.46, u_ang);
        float y_bot = mix(y_bot_back, y_bot_front, bot_front_w) + 0.012;

        // Crisp Warm 2-Tone Cel Ramp + Exact v0.1.13 Luminous Porcelain Brightness Baseline!
        vec3 skin_albedo = vColor.rgb;
        vec3 N_skin = N;
        if (uUpperChestNormalBlend > 0.0001) {
            float uc_mask = smoothstep(1.225, 1.270, y)
                          * (1.0 - smoothstep(1.360, 1.400, y))
                          * smoothstep(0.005, 0.035, lz)
                          * (1.0 - arm_excl);
            vec3 N_uc_target = normalize(vHeadFwd + vec3(0.0, 0.25, 0.0));
            N_skin = normalize(mix(N, N_uc_target, clamp(uUpperChestNormalBlend, 0.0, 0.85) * uc_mask));
        }

        // Layer 2: Real-Time 7-Step Sub-Millimeter Screen-Space Micro-Contact Shadow Raymarch
        // Calibrated for 3.4 mm cords & tight garment rims (~1.2 mm..14 mm reach along L1)
        float ss_contact = 0.0;
        float ndl1_gate = smoothstep(0.02, 0.25, dot(N_skin, L1));
        float cam_dist = length(uCamPos - vWorldPos);
        float ss_fade = 1.0 - smoothstep(2.4, 4.5, cam_dist);
        if (uHasContactDepth > 0.5 && ndl1_gate > 0.01 && ss_fade > 0.01) {
            vec4 c0 = uViewProj * vec4(vWorldPos, 1.0);
            vec4 c1 = uViewProj * vec4(vWorldPos + V * 0.010, 1.0);
            float depth_per_cm = abs((c0.z / max(c0.w, 1e-4)) - (c1.z / max(c1.w, 1e-4))) * 0.5;
            if (depth_per_cm > 1e-6) {
                float ig_jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
                vec3 p_start = vWorldPos + N_skin * 0.0006 + L1 * 0.0006;
                float hit_occ = 0.0;
                for (int si = 1; si <= 7; ++si) {
                    float frac = (float(si) - 0.50 + 0.14 * (ig_jitter - 0.5)) / 7.0;
                    float step_m = mix(0.0012, 0.0140, frac * frac);
                    vec4 sc = uViewProj * vec4(p_start + L1 * step_m, 1.0);
                    if (sc.w <= 1e-4) continue;
                    vec3 ndc = sc.xyz / sc.w;
                    vec2 suv = ndc.xy * 0.5 + 0.5;
                    if (suv.x < 0.002 || suv.x > 0.998 || suv.y < 0.002 || suv.y > 0.998) continue;
                    float ray_d = ndc.z * 0.5 + 0.5;
                    float buf_d = texture(uContactDepthTex, suv).r;
                    float dz_cm = (ray_d - buf_d) / depth_per_cm;
                    if (buf_d < 0.9999 && dz_cm > 0.055 && dz_cm < 1.60) {
                        float h_in  = smoothstep(0.055, 0.22, dz_cm);
                        float h_out = 1.0 - smoothstep(0.90, 1.60, dz_cm);
                        float d_att = 1.0 - smoothstep(0.45, 1.00, frac);
                        hit_occ = max(hit_occ, h_in * h_out * d_att);
                    }
                }
                ss_contact = hit_occ * ndl1_gate * ss_fade;
            }
        }

        // Crisp 2-tone cel lighting (exact v0.1.13 baseline on untouched skin)
        float wrap_skin = clamp(dot(N_skin, L1) * 0.42 + 0.58, 0.0, 1.0);
        float skin_cel_step = safe_smoothstep(uSkinCelLo, uSkinCelHi, wrap_skin);
        float skin_cel = mix(uSkinCelDark, 1.00, skin_cel_step);
        float shadow_t = 1.0 - skin_cel_step;
        vec3 skin_tint = mix(skin_albedo, skin_albedo * vec3(0.95, 0.80, 0.78), shadow_t * 0.42);

        // Tasteful subtle anatomical blush accents (collarbone/shoulder warmth, knees & elbows!)
        float blush_collar = exp(-pow((y - 1.335) / 0.036, 2.0)) * smoothstep(0.025, 0.085, abs(lx)) * (1.0 - arm_excl);
        float blush_knee   = exp(-pow((y - 0.468) / 0.042, 2.0)) * smoothstep(0.01, 0.05, lz);
        float blush_elbow  = exp(-pow((y - 1.125) / 0.045, 2.0)) * arm_excl;
        float anat_blush   = clamp(blush_collar * 0.55 + blush_knee * 0.65 + blush_elbow * 0.55, 0.0, 0.75);
        skin_tint = mix(skin_tint, skin_tint * vec3(1.01, 0.88, 0.87), anat_blush * 0.46);

        // Delicate warm peach-rose contact crease AO hugging the smooth cleavage U-groove
        // (monotonically strongest at center x = 0 so the U-groove bottom never reads brighter than its walls)
        float valley_y = safe_smoothstep(uCleavageYLo0, uCleavageYLo1, y)
                       * (1.0 - safe_smoothstep(uCleavageYHi0, uCleavageYHi1, y));
        float valley_x = 1.0 - safe_smoothstep(uCleavageXInner, uCleavageXOuter, abs(lx));
        float valley_z = smoothstep(0.045, 0.095, lz);
        float valley_mask = valley_y * valley_x * valley_z * (1.0 - arm_excl);
        float inward_n = clamp(abs(N.x) * 0.85 + (1.0 - max(dot(N, vHeadFwd), 0.0)) * 0.25, 0.0, 1.0);
        float center_core = 1.0 - smoothstep(0.0, max(uCleavageXOuter * 0.55, 0.004), abs(lx));
        float cleavage_ao = valley_mask * max(center_core, 0.38 + 0.62 * inward_n);
        skin_tint = mix(skin_tint, skin_tint * vec3(0.92, 0.73, 0.70), cleavage_ao * uCleavageAoStrength);

        // Attenuate occluded grazing rim & back-rim light inside the cleavage groove (ZERO white stitched edges!)
        float groove_rim_atten = 1.0 - clamp(valley_mask * 1.15, 0.0, 1.0);

        // Warm peach/coral subsurface-scattering (SSS) terminator glow right along the cel shadow edge!
        float cel_mid = 0.5 * (uSkinCelLo + uSkinCelHi);
        float sss_term = exp(-pow((wrap_skin - cel_mid) / 0.088, 2.0)) * groove_rim_atten;

        // Exact v0.1.13 skin_light weights (unmodified before multiplicative micro-shadow pass)
        float ndl2_s = max(dot(N_skin, L2), 0.0) * mix(0.15, 1.0, groove_rim_atten);
        float ndl3_s = max(dot(N_skin, L3), 0.0);
        vec3 raw_skin_light = uAmbientColor * 0.74
                            + uLightColor * (skin_cel * 0.56)
                            + vec3(0.14, 0.12, 0.18) * (ndl2_s * 0.22)
                            + vec3(0.24, 0.20, 0.19) * (ndl3_s * 0.26);
        float skin_luma = dot(raw_skin_light, vec3(0.34, 0.44, 0.22));
        vec3 warm_skin_light = mix(raw_skin_light, vec3(skin_luma) * vec3(1.03, 0.99, 0.93), 0.30);
        // Single gentle top highlight shoulder (>= 0.95, cap 1.04, floor 0.56)
        vec3 skin_over = max(warm_skin_light - vec3(0.95), vec3(0.0));
        vec3 skin_light = warm_skin_light - skin_over + skin_over / (vec3(1.0) + skin_over * 2.2);
        skin_light = clamp(skin_light, vec3(0.56), vec3(1.04));

        // Combine Layer 1 (baked crease AO) + Layer 2 (screen-space contact shadow) smoothly,
        // applied strictly multiplicatively AFTER skin_light so ALL three RGB channels genuinely
        // darken in grooves/contacts (~20-30% darker at deepest contact) with subtle warm-skin hue shift
        // and ZERO additive glow or glossy plastic highlight patches!
        float ss_eff = ss_contact * mix(0.45, 1.0, skin_cel_step);
        float micro_occ = clamp(max(baked_ao * 0.85, ss_eff * 0.92) + 0.25 * min(baked_ao, ss_eff), 0.0, 1.0);
        vec3 micro_shadow_mul = mix(vec3(1.0), vec3(0.76, 0.65, 0.66), micro_occ);
        float occ_rim_atten = 1.0 - micro_occ * 0.75;

        vec3 skin_rgb = (skin_tint * skin_light
                      + vec3(0.98, 0.44, 0.36) * (sss_term * 0.105 * occ_rim_atten)
                      + vec3(1.00, 0.84, 0.82) * (pow(1.0 - ndv, 3.1) * (0.062 + 0.036 * ndl2_s) * groove_rim_atten * occ_rim_atten))
                      * micro_shadow_mul;

        // Optional extra thin dark anime cleavage crease line (independent Y-range; blended after skin_light so frontal light never washes it out)
        if (uCleavageLineEnabled > 0.5 && uCleavageLineOpacity > 0.0001) {
            float px_w = max(fwidth(lx), 0.00025);
            float cl_lo = uCleavageLineYLo;
            float cl_hi = max(uCleavageLineYHi, cl_lo + 0.010);
            float cl_span = cl_hi - cl_lo;
            float fade_lo = min(0.035, cl_span * 0.35);
            float fade_hi = min(0.040, cl_span * 0.35);
            float line_y = safe_smoothstep(cl_lo, cl_lo + fade_lo, y)
                         * (1.0 - safe_smoothstep(cl_hi - fade_hi, cl_hi, y));
            float line_gate = line_y * valley_z * (1.0 - arm_excl);
            if (line_gate > 0.0001) {
                float line_hw = max(uCleavageLineWidth, 0.0003) * (0.28 + 0.72 * line_y);
                float feather = clamp(uCleavageLineFeather, 0.0, 1.0);
                float dark_t = clamp(uCleavageLineDarkness, 0.0, 1.0);
                float opa_t = clamp(uCleavageLineOpacity, 0.0, 1.0);
                float ax_line = abs(lx);
                float aa = px_w * 0.85;

                // Core crease line: exact sharp fwidth-AA anime line at feather = 0, softening smoothly as feather rises
                float core_in = max(line_hw * (1.0 - 0.85 * feather) - aa * 0.5, 0.0);
                float core_out = line_hw * (1.0 + 1.35 * feather) + aa;
                float core_cov = 1.0 - smoothstep(core_in, core_out, ax_line);

                // Outward soft ink-bleed / feathered falloff around the core crease (zero at feather = 0)
                float bleed_r = max(line_hw * (1.15 + 3.60 * feather), px_w * 1.2);
                float u_bleed = ax_line / bleed_r;
                float bleed_falloff = exp(-u_bleed * u_bleed * 1.15) * (1.0 - smoothstep(1.8, 2.8, u_bleed));
                float bleed_only = (1.0 - core_cov) * bleed_falloff * (feather * 0.58);

                float total_cov = clamp(core_cov + bleed_only, 0.0, 1.0);
                float subpx_atten = clamp((line_hw * (2.0 + 2.7 * feather)) / max(px_w, 1e-5), 0.25, 1.0);
                float line_w = clamp(total_cov * subpx_atten * line_gate * opa_t, 0.0, 1.0);

                // Darkness controls pigment depth (soft warm skin-shadow at 0.0 -> deep warm ink at 1.0);
                // outer feathered ink bleed stays subtly warmer/softer than the core crease
                vec3 light_ink = skin_rgb * vec3(0.80, 0.62, 0.60);
                vec3 deep_ink = min(skin_albedo * vec3(0.24, 0.12, 0.12), skin_rgb * vec3(0.32, 0.18, 0.18));
                vec3 crease_ink = mix(light_ink, deep_ink, dark_t);
                vec3 bleed_ink = mix(light_ink, deep_ink, dark_t * 0.65);
                float core_ratio = core_cov / max(total_cov, 1e-5);
                vec3 line_ink = mix(bleed_ink, crease_ink, core_ratio);

                skin_rgb = mix(skin_rgb, line_ink, line_w);
            }
        }

        // Optional pose-driven anime armpit crease line (default off; anchored along torso-to-arm arm_mask band,
        // dynamically responding per side to uArmPoseRaise.x (left -X) / uArmPoseRaise.y (right +X))
        if (uArmpitLineEnabled > 0.5 && uArmpitLineOpacity > 0.0001) {
            float side_raise = (lx < 0.0) ? uArmPoseRaise.x : uArmPoseRaise.y;
            float r_pos = clamp(side_raise, 0.0, 1.0);
            float r_tuck = clamp(-side_raise, 0.0, 0.25);

            // Anterior axillary fold span: compact & curved when arm rests down, elongates & softens as arm raises
            float ap_y_lo = mix(1.242, 1.262, r_pos);
            float ap_y_hi = mix(1.324, 1.370, r_pos);
            float ap_ty = clamp((y - ap_y_lo) / max(ap_y_hi - ap_y_lo, 0.02), 0.0, 1.0);
            float curve_amp = mix(0.11, 0.02, r_pos) * (1.0 + r_tuck * 0.40);
            float ap_iso = mix(0.32, 0.40, r_pos) + curve_amp * sin(ap_ty * 3.14159265);
            // Map torso-to-arm transition band (~0.015 m across arm_mask 0..1) into physical meters for uniform fwidth AA
            float ap_s_m = (arm_mask - ap_iso) * 0.015;
            float ap_px_w = max(fwidth(ap_s_m), 0.00025);

            float ap_y = safe_smoothstep(ap_y_lo, ap_y_lo + 0.020, y)
                       * (1.0 - safe_smoothstep(ap_y_hi - 0.022, ap_y_hi, y));
            float ap_z = smoothstep(-0.008, 0.020, lz) * (1.0 - smoothstep(0.068, 0.098, lz));
            float ap_x = smoothstep(0.082, 0.112, abs(lx));
            float ap_band = smoothstep(0.02, 0.12, arm_mask) * (1.0 - smoothstep(0.84, 0.96, arm_mask));
            float ap_gate = ap_y * ap_z * ap_x * ap_band;

            if (ap_gate > 0.0001) {
                float pose_depth_mod = (1.0 + r_tuck * 0.55) * (1.0 - smoothstep(0.15, 0.92, r_pos) * 0.72);
                float pose_w_mod = mix(0.95, 1.32, r_pos);
                float ap_hw = max(uArmpitLineWidth, 0.0003) * pose_w_mod * (0.30 + 0.70 * ap_y);
                float ap_fth = clamp(uArmpitLineFeather + 0.22 * r_pos, 0.0, 1.0);
                float ap_dark = clamp(uArmpitLineDarkness, 0.0, 1.0);
                float ap_opa = clamp(uArmpitLineOpacity * pose_depth_mod, 0.0, 1.0);
                float ap_ax = abs(ap_s_m);
                float ap_aa = ap_px_w * 0.85;

                float ap_core_in = max(ap_hw * (1.0 - 0.85 * ap_fth) - ap_aa * 0.5, 0.0);
                float ap_core_out = ap_hw * (1.0 + 1.35 * ap_fth) + ap_aa;
                float ap_core_cov = 1.0 - smoothstep(ap_core_in, ap_core_out, ap_ax);

                float ap_bleed_r = max(ap_hw * (1.15 + 3.60 * ap_fth), ap_px_w * 1.2);
                float ap_ub = ap_ax / ap_bleed_r;
                float ap_bleed_f = exp(-ap_ub * ap_ub * 1.15) * (1.0 - smoothstep(1.8, 2.8, ap_ub));
                float ap_bleed_only = (1.0 - ap_core_cov) * ap_bleed_f * (ap_fth * 0.58);

                float ap_total = clamp(ap_core_cov + ap_bleed_only, 0.0, 1.0);
                float ap_subpx = clamp((ap_hw * (2.0 + 2.7 * ap_fth)) / max(ap_px_w, 1e-5), 0.25, 1.0);
                float ap_w = clamp(ap_total * ap_subpx * ap_gate * ap_opa, 0.0, 1.0);

                vec3 ap_light_ink = skin_rgb * vec3(0.80, 0.62, 0.60);
                vec3 ap_deep_ink = min(skin_albedo * vec3(0.24, 0.12, 0.12), skin_rgb * vec3(0.32, 0.18, 0.18));
                vec3 ap_crease_ink = mix(ap_light_ink, ap_deep_ink, ap_dark);
                vec3 ap_bleed_ink = mix(ap_light_ink, ap_deep_ink, ap_dark * 0.65);
                float ap_core_ratio = ap_core_cov / max(ap_total, 1e-5);
                vec3 ap_ink = mix(ap_bleed_ink, ap_crease_ink, ap_core_ratio);

                skin_rgb = mix(skin_rgb, ap_ink, ap_w);
            }
        }

        // Sheer Black Fishnet Stockings (Fresnel skin translucency + fwidth anti-aliased diamond weave!)
        float t_leg = clamp((y - 0.082) / (0.835 - 0.082), 0.0, 1.0);
        vec2 leg_c_l = mix(vec2(-0.076, -0.014), vec2(-0.090, -0.008), t_leg);
        vec2 leg_c_r = mix(vec2( 0.088,  0.002), vec2( 0.074,  0.004), t_leg);
        vec2 leg_c = (lx < 0.0) ? leg_c_l : leg_c_r;
        float leg_ang = atan(vLocalPos.x - leg_c.x, vLocalPos.z - leg_c.y + 1e-6);
        float u_net = leg_ang * 0.066;
        float v_net = y;
        float freq = 54.0;
        float d1 = abs(fract((u_net + v_net) * freq) - 0.5);
        float d2 = abs(fract((u_net - v_net) * freq) - 0.5);
        float net_d = min(d1, d2);
        float fw = clamp(fwidth(net_d) * 1.25, 0.030, 0.16);
        float net_thread = 1.0 - smoothstep(0.072 - fw, 0.072 + fw, net_d);

        float sheer_opacity = clamp(mix(0.93, 0.44, pow(ndv, 0.82)) * clamp(stock_dens, 0.0, 1.28), 0.0, 0.96);
        vec3 nylon_dark = vec3(0.048, 0.042, 0.064);
        vec3 sheer_base = mix(skin_rgb * 0.96, nylon_dark * (diffuse_light + vec3(0.06)), sheer_opacity);
        vec3 fishnet_rgb = mix(sheer_base, nylon_dark * 0.45, net_thread * clamp(0.58 * stock_dens, 0.0, 0.85));
        float nylon_spec = pow(max(dot(N, H1), 0.0), 32.0) * 0.22 + pow(max(dot(N, H3), 0.0), 24.0) * 0.14;
        fishnet_rgb += vec3(0.84, 0.86, 0.96) * nylon_spec + vec3(0.45, 0.55, 0.78) * (fresnel * 0.14);

        float is_stocking = (1.0 - smoothstep(y_bot - 0.006, y_bot + 0.006, y))
                          * (1.0 - arm_excl)
                          * smoothstep(0.01, 0.08, stock_dens);
        final_rgb = mix(skin_rgb, fishnet_rgb, is_stocking);
    } else {
        // =====================================================================
        // CHANNEL E (uv.x in [-0.5, 0.5]): ACCESSORIES, 3D CRIMSON PIPING,
        // HANDS, SHOES, CHOKER, TAIL, TRAY, 3D LASHES, LEGACY FACE & EARS
        // =====================================================================
        float gloss = clamp(vUv.y, 0.0, 1.0);
        float is_patent = smoothstep(0.75, 0.92, gloss);
        float spec_pow = mix(20.0, 86.0, gloss);
        float spec_str = mix(0.10, 0.95, gloss);

        float spec = pow(max(dot(N, H1), 0.0), spec_pow) * spec_str
                   + pow(max(dot(N, H3), 0.0), spec_pow * 0.5) * (spec_str * 0.36);
        float rim_neon = pow(max(dot(N, H2), 0.0), 28.0) * (0.28 * is_patent);

        vec3 base_lit = vColor.rgb * diffuse_light;
        if (gloss > 0.12 && gloss < 0.22 && vColor.r > 0.90 && vColor.g > 0.80) {
            float wrap_h = clamp(dot(N, L1) * 0.42 + 0.58, 0.0, 1.0);
            float h_step = safe_smoothstep(uSkinCelLo, uSkinCelHi, wrap_h);
            vec3 skin_tint = mix(vColor.rgb, vColor.rgb * vec3(0.95, 0.80, 0.78), (1.0 - h_step) * 0.42);
            vec3 raw_hl = uAmbientColor * 0.74 + uLightColor * (mix(uSkinCelDark, 1.00, h_step) * 0.56)
                        + vec3(0.14, 0.12, 0.18) * (ndl2 * 0.22)
                        + vec3(0.24, 0.20, 0.19) * (ndl3 * 0.26);
            float hl_luma = dot(raw_hl, vec3(0.34, 0.44, 0.22));
            vec3 warm_hl = mix(raw_hl, vec3(hl_luma) * vec3(1.03, 0.99, 0.93), 0.30);
            vec3 hl_over = max(warm_hl - vec3(0.95), vec3(0.0));
            vec3 h_light = clamp(warm_hl - hl_over + hl_over / (vec3(1.0) + hl_over * 2.2),
                                 vec3(0.60), vec3(1.04));
            float h_sss = exp(-pow((wrap_h - 0.5 * (uSkinCelLo + uSkinCelHi)) / 0.09, 2.0));
            // Subtle warm rosy fingertip glow on lower hands
            float tip_blush = smoothstep(0.94, 0.84, vLocalPos.y) * 0.32;
            vec3 hand_tint = mix(skin_tint, skin_tint * vec3(1.02, 0.88, 0.88), tip_blush);
            base_lit = hand_tint * h_light + vec3(0.98, 0.46, 0.38) * (h_sss * 0.085);
            spec *= 0.15;
        }
        final_rgb = base_lit
                  + vec3(0.96, 0.97, 1.00) * spec
                  + vec3(0.62, 0.86, 1.00) * rim_neon
                  + vec3(0.80, 0.85, 1.00) * (fresnel * mix(0.08, 0.40, is_patent));
    }

    final_rgb *= clamp(uLightLevel, 0.25, 1.0);
    final_rgb += vec3(0.98, 0.84, 0.26) * (uHighlightBoost * 0.24);
    float out_alpha = (vUv.x > 0.5 && vUv.x <= 1.5) ? 1.0 : vColor.a;
    FragColor = vec4(final_rgb, out_alpha);
}
)GLSL";

// -----------------------------------------------------------------------------
// 4c-1b. Lightweight Depth-Only Pre-Pass for Real-Time Screen-Space Contact Shadows
//        - Exact same GPU breathing animation as kBunnyVertBody so cords, metal
//          rings, garment rims & flesh bulges match 1:1 to sub-millimeter precision
//        - Discards sheer tulle / glowing halos (uv.x in (4.5, 5.5]) so translucent
//          veils never cast opaque depth shadows onto legs/body beneath them!
// -----------------------------------------------------------------------------
inline constexpr const char* kBunnyDepthVertBody = R"GLSL(
layout(location = 0) in vec3 aPos;
layout(location = 3) in vec2 aUv;

uniform mat4 uViewProj;
uniform mat4 uModel;
uniform float uTime;

out vec2 vUv;

void main() {
    float br = sin(uTime * 2.2);
    float sway = sin(uTime * 1.05);
    float upper_lift = smoothstep(1.04, 1.38, aPos.y);
    float chest_band = smoothstep(1.02, 1.22, aPos.y) * (1.0 - 0.72 * smoothstep(1.34, 1.48, aPos.y));
    float front_chest = smoothstep(0.00, 0.11, aPos.z);

    vec3 anim_pos = aPos;
    anim_pos.y += 0.0030 * br * upper_lift;
    anim_pos.z += 0.0036 * br * chest_band * front_chest;
    anim_pos.x += 0.0022 * sway * smoothstep(0.42, 1.32, aPos.y);

    vUv = aUv;
    gl_Position = uViewProj * (uModel * vec4(anim_pos, 1.0));
}
)GLSL";

inline constexpr const char* kBunnyDepthFragBody = R"GLSL(
in vec2 vUv;

void main() {
    if (vUv.x > 4.5 && vUv.x <= 5.5) discard;
}
)GLSL";

// -----------------------------------------------------------------------------
// 4c-2. Tinted Inverted-Hull Cartoon Outline Pass (AnimeBunnyGirl Only!)
//       - Rendered with GL_CULL_FACE + GL_FRONT so only back-facing hull edges show
//       - Distance-scaled 1.6 mm normal extrusion matching GPU breathing motion 1:1
//       - Zero extrusion across front face UV window, 3D lashes & inner bang tips
//       - Harmoniously surface-tinted (warm brown-rose / slate-violet / deep crimson;
//         NEVER pure #000000 black!)
// -----------------------------------------------------------------------------
inline constexpr const char* kBunnyOutlineVertBody = R"GLSL(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec2 aUv;

uniform mat4 uViewProj;
uniform mat4 uModel;
uniform vec3 uCamPos;
uniform float uTime;
uniform float uOutlineWidthM;
uniform float uOutlineMaskFrontChest;

out vec3 vLocalPos;
out vec4 vColor;
out vec2 vUv;
out float vOutlineW;

void main() {
    vLocalPos = aPos;
    vColor = aColor;
    vUv = aUv;

    // Exact same GPU breathing motion as kBunnyVertBody so outline locks 1:1!
    float br = sin(uTime * 2.2);
    float sway = sin(uTime * 1.05);
    float upper_lift = smoothstep(1.04, 1.38, aPos.y);
    float chest_band = smoothstep(1.02, 1.22, aPos.y) * (1.0 - 0.72 * smoothstep(1.34, 1.48, aPos.y));
    float front_chest = smoothstep(0.00, 0.11, aPos.z);

    vec3 anim_pos = aPos;
    anim_pos.y += 0.0030 * br * upper_lift;
    anim_pos.z += 0.0036 * br * chest_band * front_chest;
    anim_pos.x += 0.0022 * sway * smoothstep(0.42, 1.32, aPos.y);

    // Compute per-feature outline weight (STRICTLY 0.0 on front facial features!)
    float w = 1.0;
    if (aUv.x < -0.5) {
        vec2 fuv = clamp(vec2(-(aUv.x + 1.0), aUv.y), vec2(0.0), vec2(1.0));
        // Zero out extrusion inside the front facial feature window (eyes, brows, nose, mouth)
        float out_x = smoothstep(0.34, 0.43, abs(fuv.x - 0.50));
        float out_y = max(smoothstep(0.16, 0.08, fuv.y), smoothstep(0.74, 0.84, fuv.y));
        w = clamp(max(out_x, out_y), 0.0, 1.0) * 0.82;
    } else if (aUv.x > 6.5) {
        // Sheer nylon thigh-high stockings: sleek continuous leg contour
        w = 0.82;
    } else if (aUv.x > 5.5) {
        // Dedicated Metal / Gold trim, chains & clasps: delicate fine metallic edge
        w = 0.50;
    } else if (aUv.x > 4.5) {
        // Sheer tulle/organza: whisper-thin contour; emissive halo VFX (uv.y > 1.5): zero outline!
        w = (aUv.y > 1.5) ? 0.0 : 0.46;
    } else if (aUv.x > 3.5) {
        // Satin/brocade cloth: fine tailored contour
        w = 0.78;
    } else if (aUv.x > 1.5 && aUv.x <= 2.5) {
        // Silky hair ribbons: crisp outer contour, zero smudging on inner bang tips over eyes/brows!
        float is_inner_bang = smoothstep(0.052, 0.078, aPos.z)
                            * smoothstep(1.47, 1.52, aPos.y)
                            * (1.0 - smoothstep(1.60, 1.65, aPos.y))
                            * (1.0 - smoothstep(0.068, 0.095, abs(aPos.x)));
        float tip_taper = 1.0 - smoothstep(0.45, 0.85, clamp(aUv.y, 0.0, 1.0)) * is_inner_bang;
        w = 0.82 * (1.0 - is_inner_bang * 0.88) * tip_taper;
    } else if (aUv.x > 0.5 && aUv.x <= 1.5) {
        if (uOutlineMaskFrontChest > 0.5) {
            // Zero outline extrusion strictly across front upper-chest & inner cleavage U-groove
            // while keeping all outer torso/bust silhouette outlines crisp!
            float arm_excl = smoothstep(0.30, 0.56, clamp(aUv.y, 0.0, 1.0));
            float fc_y = smoothstep(1.13, 1.17, aPos.y) * (1.0 - smoothstep(1.36, 1.40, aPos.y));
            float fc_z = smoothstep(0.020, 0.045, aPos.z);
            float fc_x = 1.0 - smoothstep(0.115, 0.145, abs(aPos.x));
            float fc_n = smoothstep(0.28, 0.52, aNormal.z);
            float front_chest_interior = fc_y * fc_z * fc_x * fc_n;
            float cleave_interior = smoothstep(1.10, 1.14, aPos.y)
                                  * (1.0 - smoothstep(1.27, 1.31, aPos.y))
                                  * smoothstep(0.040, 0.065, aPos.z)
                                  * (1.0 - smoothstep(0.014, 0.028, abs(aPos.x)));
            w *= (1.0 - max(front_chest_interior, cleave_interior) * (1.0 - arm_excl));
        }
    } else if (aUv.x >= -0.5 && aUv.x <= 0.5) {
        // Zero outline on 3D upper eyelashes (uv.y ~ 0.11) so eyes stay razor-clean!
        if (aUv.y > 0.08 && aUv.y < 0.135 && aPos.y > 1.44 && aPos.z > 0.03) {
            w = 0.0;
        } else if (aUv.y > 0.14 && aUv.y < 0.18 && aPos.y < 1.32) {
            // Slender hands/fingers get slightly finer hairline contour
            w = 0.62;
        } else if (aUv.y > 0.74 && aUv.y < 0.82) {
            // Flat metallic tray rim
            w = 0.55;
        }
    }

    vec4 wp = uModel * vec4(anim_pos, 1.0);
    vec3 wn = normalize(mat3(uModel) * aNormal);

    // Distance-aware tunable base thickness (default 1.6 mm): stays delicate close up, readable at mid-range!
    float dist = length(uCamPos - wp.xyz);
    float dist_scale = clamp(dist / 1.15, 0.65, 1.85);
    float extrude = uOutlineWidthM * dist_scale * w;

    wp.xyz += wn * extrude;
    vOutlineW = w;
    gl_Position = uViewProj * wp;
}
)GLSL";

inline constexpr const char* kBunnyOutlineFragBody = R"GLSL(
in vec3 vLocalPos;
in vec4 vColor;
in vec2 vUv;
in float vOutlineW;

uniform float uLightLevel;
uniform float uHighlightBoost;

out vec4 FragColor;

void main() {
    if (vOutlineW < 0.05) discard;

    vec3 out_col = vec3(0.24, 0.19, 0.28);
    if (vUv.x < -0.5) {
        // Face silhouette: deep warm brown-rose (never harsh black!)
        out_col = vec3(0.42, 0.22, 0.21);
    } else if (vUv.x > 6.5) {
        // Sheer nylon stockings: deep plum-charcoal silhouette line
        out_col = vec3(0.11, 0.08, 0.16);
    } else if (vUv.x > 5.5) {
        // Dedicated Metal / Gold: warm burnished bronze-umber outline (never black!)
        out_col = max(vColor.rgb * vec3(0.42, 0.30, 0.16), vec3(0.16, 0.10, 0.04));
    } else if (vUv.x > 4.5) {
        // Sheer tulle/organza: soft indigo-navy line
        out_col = vec3(0.11, 0.13, 0.36);
    } else if (vUv.x > 3.5) {
        // Satin/brocade cloth: deep navy-indigo line
        out_col = vec3(0.07, 0.08, 0.24);
    } else if (vUv.x > 2.5) {
        // Patent-leather bodysuit: deep cool charcoal-violet
        out_col = vec3(0.09, 0.08, 0.14);
    } else if (vUv.x > 1.5) {
        // Silver-white hair: deep cool slate-violet
        out_col = vec3(0.28, 0.30, 0.44);
    } else if (vUv.x > 0.5) {
        // Body porcelain skin vs sheer fishnet legs
        float y = vLocalPos.y;
        float arm_excl = smoothstep(0.30, 0.56, clamp(vUv.y, 0.0, 1.0));
        float is_stocking = (1.0 - smoothstep(0.78, 0.90, y)) * (1.0 - arm_excl);
        vec3 skin_line = vec3(0.42, 0.22, 0.21);
        vec3 leg_line  = vec3(0.11, 0.09, 0.16);
        out_col = mix(skin_line, leg_line, is_stocking);
    } else {
        // Accessories: crimson trim, white cuffs/tail, dark ears, hands
        if (vColor.r > 0.65 && vColor.g < 0.25 && vColor.b < 0.35) {
            out_col = vec3(0.36, 0.05, 0.09); // Deep crimson-burgundy
        } else if (vUv.y > 0.12 && vUv.y < 0.22 && vColor.r > 0.90 && vColor.g > 0.80) {
            out_col = vec3(0.42, 0.22, 0.21); // Warm brown-rose for hands/ears
        } else if (vColor.r > 0.85 && vColor.g > 0.85 && vColor.b > 0.85) {
            out_col = vec3(0.30, 0.31, 0.42); // Soft cool slate for white cuffs/tail
        } else {
            out_col = max(vColor.rgb * vec3(0.36, 0.34, 0.44), vec3(0.09, 0.08, 0.14));
        }
    }

    out_col *= clamp(uLightLevel, 0.35, 1.0);
    out_col += vec3(0.98, 0.84, 0.26) * (uHighlightBoost * 0.18);
    FragColor = vec4(out_col, 1.0);
}
)GLSL";

// -----------------------------------------------------------------------------
// 4c-3. Character Studio Wireframe Edge Overlay Shader (GL_LINES — WebGL2 & GL 3.3 Safe!)
// -----------------------------------------------------------------------------
inline constexpr const char* kWireframeVertBody = R"GLSL(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec2 aUv;

uniform mat4 uViewProj;
uniform mat4 uModel;
uniform float uTime;
uniform float uAnimateBreathing;

void main() {
    vec3 anim_pos = aPos;
    if (uAnimateBreathing > 0.5) {
        float br = sin(uTime * 2.2);
        float sway = sin(uTime * 1.05);
        float upper_lift = smoothstep(1.04, 1.38, aPos.y);
        float chest_band = smoothstep(1.02, 1.22, aPos.y) * (1.0 - 0.72 * smoothstep(1.34, 1.48, aPos.y));
        float front_chest = smoothstep(0.00, 0.11, aPos.z);
        anim_pos.y += 0.0030 * br * upper_lift;
        anim_pos.z += 0.0036 * br * chest_band * front_chest;
        anim_pos.x += 0.0022 * sway * smoothstep(0.42, 1.32, aPos.y);
    }
    vec4 wp = uModel * vec4(anim_pos + aNormal * 0.00035, 1.0);
    gl_Position = uViewProj * wp;
}
)GLSL";

inline constexpr const char* kWireframeFragBody = R"GLSL(
uniform vec4 uWireColor;
out vec4 FragColor;

void main() {
    FragColor = uWireColor;
}
)GLSL";

// -----------------------------------------------------------------------------
// 4d. Textured 3D Scene Panel Shader (Procedural Retro School Chalkboards,
//     Plaques, Motto Banners & Bulletin Boards — GLSL 330 Core / 300 ES Common Subset)
// -----------------------------------------------------------------------------
inline constexpr const char* kTex3DFragBody = R"GLSL(
in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vColor;
in vec2 vUv;

uniform sampler2D uTex;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uAmbientColor;
uniform float uLightLevel;
uniform float uHighlightBoost;
uniform float uAnomalyLevel;
uniform float uTime;

out vec4 FragColor;

void main() {
    vec2 suv = vUv;
    float out_alpha_mul = vColor.a;
    // Stage 1+ Neon Sign Micro-Flicker: flagged urban signs (alpha ~ 0.96, vUv.y >= 0.5)
    // briefly flash (~0.10s every ~4.6s) to the uncanny bottom half of the signage atlas!
    if (uAnomalyLevel >= 0.22 && vColor.a > 0.92 && vColor.a < 0.985 && suv.y >= 0.5) {
        out_alpha_mul = 1.0;
        float phase = fract(uTime * (0.21 + 0.14 * uAnomalyLevel) + dot(floor(vWorldPos.xz * 0.2), vec2(0.37, 0.71)));
        float burst_win = mix(0.025, 0.085, clamp((uAnomalyLevel - 0.22) / 0.70, 0.0, 1.0));
        if (phase < burst_win) {
            suv.y -= 0.5;
            suv.x = clamp(suv.x + 0.012 * sin(uTime * 110.0 + suv.y * 42.0), 0.002, 0.998);
        }
    }
    vec4 texel = texture(uTex, suv);
    if (texel.a < 0.02) discard;
    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightDir);
    float ndl = max(dot(N, L), 0.0);
    float cel = mix(0.66, 1.00, smoothstep(0.15, 0.70, ndl));
    vec3 rgb = texel.rgb * vColor.rgb * (uAmbientColor * 0.76 + uLightColor * (cel * 0.72));
    rgb *= clamp(uLightLevel, 0.25, 1.0);
    rgb += vec3(0.98, 0.84, 0.26) * (uHighlightBoost * 0.22);
    FragColor = vec4(rgb, texel.a * out_alpha_mul);
}
)GLSL";

// -----------------------------------------------------------------------------
// 4e. Panoramic Skyline Interior Mapping Shader (v0.1.15.1 — Zero-Poly 3D Depth)
//     - GLSL 330 Core / 300 ES Common Subset (WebGL 2 + Desktop OpenGL)
//     - Real-time fragment-shader ray-box parallax inside every skyscraper window
//       using a single procedural 512x512 4-quadrant room atlas + per-window
//       deterministic lighting, Venetian blinds, ceiling strips & Fresnel glass!
// -----------------------------------------------------------------------------
inline constexpr const char* kInteriorMapVertBody = R"GLSL(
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

inline constexpr const char* kInteriorMapFragBody = R"GLSL(
in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vColor;
in vec2 vUv;

uniform sampler2D uAtlasTex;
uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uAmbientColor;
uniform vec3 uSkyColor;
uniform float uNightMix;
uniform float uLightLevel;
uniform float uTime;
uniform float uAnomalyLevel;
uniform float uNpr2dMix;
uniform vec3 uCamFwd;

out vec4 FragColor;

float im_hash(vec2 p) {
    p = fract(p * vec2(127.1, 311.7));
    p += dot(p, p + 34.23);
    return fract(p.x * p.y);
}

// Procedural glowing red "04:44" 7-segment digital clock for Stage 1+ Interior Mapping anomaly windows!
float im_seg_box(vec2 p, vec2 c, vec2 h) {
    vec2 d = abs(p - c) - h;
    return step(max(d.x, d.y), 0.0);
}
float im_digit4(vec2 p) {
    return clamp(
        im_seg_box(p, vec2(-0.32,  0.34), vec2(0.10, 0.36)) +
        im_seg_box(p, vec2( 0.00,  0.00), vec2(0.36, 0.10)) +
        im_seg_box(p, vec2( 0.32,  0.00), vec2(0.10, 0.70)), 0.0, 1.0);
}
float im_digit0(vec2 p) {
    return clamp(
        im_seg_box(p, vec2(-0.32,  0.00), vec2(0.10, 0.70)) +
        im_seg_box(p, vec2( 0.32,  0.00), vec2(0.10, 0.70)) +
        im_seg_box(p, vec2( 0.00,  0.60), vec2(0.36, 0.10)) +
        im_seg_box(p, vec2( 0.00, -0.60), vec2(0.36, 0.10)), 0.0, 1.0);
}
float im_clock_0444(vec2 uv) {
    vec2 q = (uv - vec2(0.5, 0.54)) * vec2(4.2, 5.2);
    float d0 = im_digit0(q - vec2(-1.45, 0.0));
    float d1 = im_digit4(q - vec2(-0.55, 0.0));
    float col = im_seg_box(q, vec2(0.0, 0.22), vec2(0.09, 0.09)) +
                im_seg_box(q, vec2(0.0,-0.22), vec2(0.09, 0.09));
    float d2 = im_digit4(q - vec2( 0.55, 0.0));
    float d3 = im_digit4(q - vec2( 1.45, 0.0));
    return clamp(d0 + d1 + col + d2 + d3, 0.0, 1.0);
}

void main() {
    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightDir);
    vec3 view_vec = vWorldPos - uCamPos;
    float cam_dist = length(view_vec);
    vec3 V = view_vec / max(cam_dist, 1e-4); // Ray FROM camera TO facade pixel

    float ndl = max(dot(N, L), 0.0);
    float cel = mix(0.42, 1.00, smoothstep(0.18, 0.72, ndl));
    float aerial = clamp((cam_dist - 85.0) / 230.0, 0.0, 0.52);

    // Non-window architectural roofs, ledges & solid cores (abs(N.y) > 0.65)
    if (abs(N.y) > 0.65 || vUv.x < -0.5) {
        vec3 base_lit = vColor.rgb * (uAmbientColor * 0.78 + uLightColor * (cel * 0.68));
        base_lit = mix(base_lit, uSkyColor * 0.92, aerial);
        FragColor = vec4(base_lit * clamp(uLightLevel, 0.25, 1.0), 1.0);
        return;
    }

    // Facade local orthonormal basis (T = horizontal along wall, B = vertical up, -N = inward into room)
    vec3 B = vec3(0.0, 1.0, 0.0);
    vec3 T = normalize(cross(B, N));

    vec2 cell_id = floor(vUv);
    vec2 cell_uv = fract(vUv);

    // Sleek curtain-wall mullions & floor spandrel bands
    float fres = pow(1.0 - clamp(dot(N, -V), 0.0, 1.0), 3.0);
    if (cell_uv.x < 0.075 || cell_uv.x > 0.925 || cell_uv.y < 0.145 || cell_uv.y > 0.925) {
        vec3 mullion = vColor.rgb * (uAmbientColor * 0.72 + uLightColor * (cel * 0.62));
        vec3 spandrel = mix(mullion, uSkyColor * 0.85, 0.18 + fres * 0.36);
        vec3 out_m = mix(spandrel, uSkyColor * 0.94, aerial);
        FragColor = vec4(out_m * clamp(uLightLevel, 0.25, 1.0), 1.0);
        return;
    }

    // Quantize interpolated building ID to integer bucket [0..255] so perspective 1/w float jitter NEVER scrambles im_hash!
    float b_id = floor(vColor.a * 255.0 + 0.5);
    vec2 wseed = cell_id + vec2(b_id * 17.0, b_id * 31.0);
    float h1 = im_hash(wseed);
    float h2 = im_hash(wseed + vec2(19.3, 41.9));
    float h3 = im_hash(wseed + vec2(73.1, 11.7));
    float h_anom = im_hash(wseed + vec2(211.7, 97.1));

    // Stage 1+ Subtle Interior Mapping Anomaly Window Selector (~1.5%..3.2% when uAnomalyLevel > 0.20)
    int win_anom = 0;
    if (uAnomalyLevel > 0.20) {
        float prob = mix(0.015, 0.042, clamp((uAnomalyLevel - 0.20) / 0.75, 0.0, 1.0));
        if (h_anom < prob) {
            float sub = fract(h_anom * 97.3);
            if (sub < 0.30)      win_anom = 1; // Upside-down room (ceiling light on floor!)
            else if (sub < 0.60) win_anom = 2; // Frozen glowing crimson "04:44" clock
            else if (sub < 0.85) win_anom = 3; // Motionless tall dark silhouette staring out
            else                 win_anom = 4; // Look-back blackout corridor wave
        }
    }

    vec2 pane_uv = vec2((cell_uv.x - 0.075) / 0.850, (cell_uv.y - 0.145) / 0.780);
    if (win_anom == 1) {
        pane_uv.y = 1.0 - pane_uv.y; // Invert room vertically!
    }

    // Ray-Box Interior Mapping: intersect view ray against unit room box [-1,1] x [-1,1] x [0, depth]
    float depth = mix(0.95, 1.55, h2);
    vec3 rd = vec3(dot(V, T), dot(V, B), max(dot(V, -N), 0.10));
    vec3 p0 = vec3(pane_uv * 2.0 - 1.0, 0.0);

    float s_rx = (rd.x >= 0.0) ? 1.0 : -1.0;
    float s_ry = (rd.y >= 0.0) ? 1.0 : -1.0;
    float tx = (s_rx - p0.x) / (s_rx * max(abs(rd.x), 1e-4));
    float ty = (s_ry - p0.y) / (s_ry * max(abs(rd.y), 1e-4));
    float tz = depth / rd.z;
    float t_hit = min(min(tx, ty), tz);
    vec3 hp = p0 + rd * t_hit;

    // Select 1 of 4 procedural room archetypes from 2x2 atlas quadrant
    float q_idx = floor(h1 * 4.0);
    vec2 q_off = vec2(mod(q_idx, 2.0) * 0.5, floor(q_idx * 0.5) * 0.5);

    vec3 room_rgb = vec3(0.45);
    float depth_ao = mix(1.00, 0.56, clamp(hp.z / depth, 0.0, 1.0));

    if (tz <= tx && tz <= ty) {
        // Back wall: sample rich procedural room atlas (cubicles / conference / executive / cyber)
        vec2 buv = clamp(hp.xy * 0.5 + 0.5, vec2(0.02), vec2(0.98));
        room_rgb = texture(uAtlasTex, q_off + buv * 0.5).rgb * depth_ao;
    } else if (ty <= tx && ty <= tz) {
        if (rd.y > 0.0) {
            // Ceiling plane with glowing recessed LED office light panels!
            float strip = step(abs(hp.x), 0.54) * step(0.28, fract(hp.z * 1.45));
            vec3 ceil_base = vec3(0.76, 0.78, 0.82) * depth_ao;
            room_rgb = mix(ceil_base, vec3(1.18, 1.15, 1.06), strip * 0.88);
        } else {
            // Floor plane with subtle carpet/desk-bay tone
            float desk_grid = 0.86 + 0.14 * step(0.18, fract((hp.x + 1.0) * 1.5)) * step(0.18, fract(hp.z * 1.3));
            room_rgb = vec3(0.36, 0.38, 0.43) * desk_grid * depth_ao;
        }
    } else {
        // Left/Right side walls: warm/cool interior wall + subtle framed wall panel
        vec2 suv = clamp(vec2(hp.z / depth, hp.y * 0.5 + 0.5), vec2(0.02), vec2(0.98));
        vec3 side_tex = texture(uAtlasTex, q_off + vec2(0.08 + suv.x * 0.16, suv.y) * 0.5).rgb;
        room_rgb = side_tex * 0.86 * depth_ao;
    }

    // Per-window illumination: lively mix of bright lit rooms, warm crunch offices & dark unlit rooms!
    float lit_prob = mix(0.74, 0.62, uNightMix);
    float is_lit = step(1.0 - lit_prob, h3);
    // Subtle occasional elevator/monitor pulse on a tiny fraction of rooms
    float pulse = (h3 > 0.96) ? (0.90 + 0.10 * sin(uTime * 3.5 + h1 * 18.0)) : 1.0;

    vec3 light_tint = vec3(0.96, 0.94, 0.88);
    if (h1 < 0.34)      light_tint = vec3(1.00, 0.87, 0.64); // Warm tungsten / late-night overtime
    else if (h1 < 0.68) light_tint = vec3(0.84, 0.94, 1.00); // Crisp cool fluorescent office
    else if (h1 < 0.86) light_tint = vec3(1.00, 0.76, 0.54); // Golden lounge / executive suite
    else                light_tint = mix(vec3(0.82, 0.95, 1.00), vec3(0.46, 0.92, 1.00), uNightMix); // Cyber accent

    float lit_gain = mix(mix(0.42, 0.18, uNightMix), mix(1.06, 1.24, uNightMix), is_lit) * pulse;
    vec3 interior_lit = room_rgb * light_tint * lit_gain;

    // Apply Stage 1+ Interior Mapping Anomaly overlays cleanly inside the glass pane
    if (win_anom == 2) {
        // Darkened room with unmistakable glowing crimson "04:44" clock!
        float clk = im_clock_0444(pane_uv);
        interior_lit = mix(interior_lit * 0.24, vec3(1.18, 0.14, 0.22), clk);
    } else if (win_anom == 3) {
        // Motionless dark humanoid silhouette standing directly behind the lit glass
        float head = 1.0 - smoothstep(0.09, 0.11, length((pane_uv - vec2(0.50, 0.66)) * vec2(1.0, 1.2)));
        float torso = step(abs(pane_uv.x - 0.50), 0.16) * step(pane_uv.y, 0.56) * step(0.04, pane_uv.y);
        float sil = clamp(max(head, torso), 0.0, 1.0);
        interior_lit = mix(max(interior_lit, vec3(0.68, 0.76, 0.88)), vec3(0.04, 0.03, 0.07), sil);
    } else if (win_anom == 4) {
        // Look-back blackout wave: snaps abruptly dark depending on camera viewing azimuth!
        float look_dot = dot(normalize(uCamFwd.xz + vec2(1e-4)), normalize(N.xz + vec2(1e-4)));
        if (look_dot < -0.15) {
            interior_lit *= 0.06;
        }
    }

    // Procedural Venetian blinds pulled down randomly at the top of ~40% of windows (distance-filtered: zero shimmer!)
    float blind_cov = (h2 > 0.58) ? mix(0.14, 0.42, fract(h2 * 7.31)) : 0.0;
    if (pane_uv.y > 1.0 - blind_cov) {
        float slat_fade = 1.0 - smoothstep(18.0, 56.0, cam_dist);
        float slat = 0.88 + 0.12 * slat_fade * sin(pane_uv.y * 84.0);
        vec3 blind_col = vec3(0.74, 0.76, 0.78) * slat * (0.35 + 0.65 * lit_gain * 0.65);
        interior_lit = mix(interior_lit, blind_col, 0.84);
    }

    // Distance/grazing-angle anti-aliasing: smoothly blend tiny distant rooms toward clean warm/cool interior glow
    float grazing = 1.0 - clamp(dot(N, -V), 0.0, 1.0);
    float aa_mix = clamp(smoothstep(48.0, 145.0, cam_dist) * 0.58 + smoothstep(0.62, 0.92, grazing) * 0.52, 0.0, 0.78);
    vec3 avg_room = light_tint * lit_gain * vec3(0.74, 0.76, 0.80);
    interior_lit = mix(interior_lit, avg_room, aa_mix);

    // Crisp outer glass Fresnel reflection of the sky + subtle sun glint
    vec3 H = normalize(L - V);
    float glass_spec = pow(max(dot(N, H), 0.0), 42.0) * 0.38;
    float refl_amt = mix(0.24, 0.14, uNightMix) + fres * mix(0.50, 0.34, uNightMix);
    vec3 glass_rgb = mix(interior_lit, uSkyColor * (0.90 + 0.15 * ndl), clamp(refl_amt, 0.0, 0.76))
                   + uLightColor * glass_spec;

    vec3 final_rgb = mix(glass_rgb, uSkyColor * 0.95, aerial);
    if (uNpr2dMix >= 0.02) {
        // Probabilistic 3D-to-2D cool cyan-violet architectural shift on skyline
        float st = clamp(uNpr2dMix, 0.0, 1.0);
        final_rgb = mix(final_rgb, final_rgb * vec3(0.84, 0.90, 1.14) + vec3(0.02, 0.04, 0.09), st * 0.62);
    }
    FragColor = vec4(final_rgb * clamp(uLightLevel, 0.25, 1.0), 1.0);
}
)GLSL";

// -----------------------------------------------------------------------------
// 4f. Conditional Stage 2+ Uncanny 3D-to-2D Post-Processing Shader
//     - Bypassed completely (fbo = 0, zero GPU cost) when anomaly_level < 0.45!
//     - Fullscreen triangle via gl_VertexID (GLSL 330 Core & 300 ES standard!)
//     - Sobel ink edges + radial RGB chromatic aberration + comic halftone vignette
// -----------------------------------------------------------------------------
inline constexpr const char* kPostVertBody = R"GLSL(
out vec2 vUv;

void main() {
    vec2 pos = vec2(
        (gl_VertexID == 1) ? 3.0 : -1.0,
        (gl_VertexID == 2) ? 3.0 : -1.0
    );
    vUv = pos * 0.5 + 0.5;
    gl_Position = vec4(pos, 0.0, 1.0);
}
)GLSL";

inline constexpr const char* kPostFragBody = R"GLSL(
in vec2 vUv;

uniform sampler2D uSceneTex;
uniform vec2 uTexelSize;
uniform float uAnomalyLevel;
uniform float uZoneProx;
uniform float uTime;
uniform float uDawnMix;

out vec4 FragColor;

float post_luma(vec3 c) {
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main() {
    // uAnomalyLevel receives live probabilistic npr_2d_mix [0..1] (bypassed at FBO level when < 0.02)
    float eff = clamp(uAnomalyLevel + uZoneProx * 0.24 * smoothstep(0.02, 0.25, uAnomalyLevel), 0.0, 1.0) * (1.0 - clamp(uDawnMix, 0.0, 1.0));
    vec2 from_c = vUv - vec2(0.5);
    float rad = length(from_c);

    // 1. Subtle radial RGB chromatic aberration (1.4..3.2 px near screen corners)
    vec2 ca_off = from_c * uTexelSize * (eff * (4.5 + 2.5 * uZoneProx));
    float r_ch = texture(uSceneTex, clamp(vUv + ca_off, vec2(0.001), vec2(0.999))).r;
    float g_ch = texture(uSceneTex, vUv).g;
    float b_ch = texture(uSceneTex, clamp(vUv - ca_off, vec2(0.001), vec2(0.999))).b;
    vec3 col = vec3(r_ch, g_ch, b_ch);

    // 2. Crisp 3x3 Sobel luminance ink edges (2D graphic-novel / uncanny comic linework!)
    vec2 tx = uTexelSize * 1.15;
    float tl = post_luma(texture(uSceneTex, vUv + vec2(-tx.x,  tx.y)).rgb);
    float tc = post_luma(texture(uSceneTex, vUv + vec2( 0.0,   tx.y)).rgb);
    float tr = post_luma(texture(uSceneTex, vUv + vec2( tx.x,  tx.y)).rgb);
    float ml = post_luma(texture(uSceneTex, vUv + vec2(-tx.x,  0.0 )).rgb);
    float mr = post_luma(texture(uSceneTex, vUv + vec2( tx.x,  0.0 )).rgb);
    float bl = post_luma(texture(uSceneTex, vUv + vec2(-tx.x, -tx.y)).rgb);
    float bc = post_luma(texture(uSceneTex, vUv + vec2( 0.0,  -tx.y)).rgb);
    float br = post_luma(texture(uSceneTex, vUv + vec2( tx.x, -tx.y)).rgb);
    float gx = -tl - 2.0 * ml - bl + tr + 2.0 * mr + br;
    float gy = -tl - 2.0 * tc - tr + bl + 2.0 * bc + br;
    float edge = smoothstep(0.28, 0.56, sqrt(gx * gx + gy * gy));
    col = mix(col, vec3(0.09, 0.07, 0.20), edge * eff * 0.46);

    // 3. Comic halftone vignette + subtle dreamlike cyan-violet periphery tint
    vec2 dot_uv = fract(gl_FragCoord.xy * 0.18) - vec2(0.5);
    float dot_mask = 1.0 - smoothstep(0.24, 0.36, length(dot_uv));
    float vig = smoothstep(0.38, 0.84, rad);
    col = mix(col, col * vec3(0.74, 0.78, 0.96) - vec3(0.06, 0.05, 0.10) * dot_mask, vig * eff * 0.48);

    // Subtle heartbeat pulse near peak anomaly
    float pulse = 0.015 * sin(uTime * 3.2) * eff * vig;
    FragColor = vec4(clamp(col + vec3(pulse * 0.4, pulse * 0.5, pulse), 0.0, 1.0), 1.0);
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
