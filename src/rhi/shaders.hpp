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
// 4c. Stylized Anime Bunny Character Shader (GLSL 330 Core / 300 ES Common Subset)
//     - GPU Idle Breathing Micro-Motion (zero CPU rebuild, heels stay planted!)
//     - Pixel-Sharp Twin-Triangle (^ ^) Bodysuit + Deep Open Back + Crimson Trim
//     - Glossy Patent-Leather Specular + Princess Seams
//     - Fresnel Sheer Black Fishnet Stockings with Anti-Aliased Diamond Micro-Weave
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
    vHeadFwd = normalize(mat3(uModel) * vec3(0.0, 0.06, 1.0));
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
in vec4 vColor;
in vec2 vUv;

uniform sampler2D uFaceTex;
uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uAmbientColor;
uniform float uLightLevel;
uniform float uHighlightBoost;

out vec4 FragColor;

void main() {
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L1 = normalize(uLightDir);
    vec3 L2 = normalize(vec3(-0.55, 0.52, -0.65)); // Nightclub cool-neon back/rim fill light
    vec3 L3 = normalize(vec3( 0.48, 0.35,  0.80)); // Soft warm front beauty fill

    float ndl2 = max(dot(N, L2), 0.0);
    float ndl3 = max(dot(N, L3), 0.0);
    float ndv  = clamp(dot(N, V), 0.0, 1.0);
    float fresnel = pow(1.0 - ndv, 2.8);

    vec3 H1 = normalize(L1 + V);
    vec3 H2 = normalize(L2 + V);
    vec3 H3 = normalize(L3 + V);

    // Balanced warm anime beauty lighting (prevents grayish skin patches while keeping crisp sculptural relief!)
    float wrap_l = clamp(dot(N, L1) * 0.54 + 0.46, 0.0, 1.0);
    float soft_cel = mix(0.56, 1.00, smoothstep(0.10, 0.80, wrap_l));
    vec3 diffuse_light = uAmbientColor * 0.68 + uLightColor * (soft_cel * 0.56)
                       + vec3(0.15, 0.13, 0.23) * (ndl2 * 0.32)
                       + vec3(0.22, 0.19, 0.18) * (ndl3 * 0.28);

    vec3 final_rgb = vec3(0.0);

    if (vUv.x < -0.5) {
        // =====================================================================
        // CHANNEL A (uv.x < -0.5): FIGURINE-GRADE 3D ANIME FACE (NORMAL TRANSFER
        //   + CLEAN 2-TONE CEL RAMP + SOFT BANGS FOREHEAD CAST SHADOW!)
        // =====================================================================
        vec2 fuv = clamp(vec2(-(vUv.x + 1.0), vUv.y), vec2(0.004), vec2(0.996));
        vec3 face_tex = texture(uFaceTex, fuv).rgb;
        float is_porcelain_anime = smoothstep(0.93, 0.96, vColor.r);

        // Anime Face Normal Transfer: flatten spherical head normals strongly toward forward face plane
        // so cheeks & chin stay luminous with ZERO muddy 3D ball darkness!
        vec3 Nf = normalize(mix(N, normalize(vHeadFwd), mix(0.48, 0.78, is_porcelain_anime)));
        float fn_l = clamp(dot(Nf, L1) * 0.50 + 0.50, 0.0, 1.0);
        float fcel = smoothstep(0.28, 0.56, fn_l);
        // Subtle warm edge shadow only at grazing temples/jaw
        float side_edge = 1.0 - clamp(dot(N, normalize(vHeadFwd)), 0.0, 1.0);
        float edge_sh = smoothstep(0.32, 0.85, side_edge) * (1.0 - fcel * 0.55);

        vec3 warm_face = mix(face_tex, face_tex * vec3(0.98, 0.84, 0.82), clamp((1.0 - fcel) * 0.22 + edge_sh * 0.16, 0.0, 0.30));

        // Soft scalloped bangs cast shadow across upper forehead so 3D Bezier bangs & 2D face share one lighting world!
        float bang_wave = 0.625 + 0.032 * cos((fuv.x - 0.50) * 26.0) - 0.035 * abs(fuv.x - 0.50);
        float bangs_shadow = smoothstep(bang_wave - 0.042, bang_wave + 0.038, fuv.y) * is_porcelain_anime;
        warm_face = mix(warm_face, warm_face * vec3(0.88, 0.85, 0.91), bangs_shadow * 0.58);

        // Luminous porcelain anime face lighting (restored v0.1.13 brightness + gentle top highlight shoulder only!)
        vec3 raw_face_light = uAmbientColor * 0.78 + uLightColor * (mix(0.84, 1.00, fcel) * 0.54)
                            + vec3(0.22, 0.20, 0.22) * (max(dot(Nf, L3), 0.0) * 0.28);
        float face_luma = dot(raw_face_light, vec3(0.34, 0.44, 0.22));
        vec3 warm_face_light = mix(raw_face_light, vec3(face_luma) * vec3(1.03, 0.99, 0.93), 0.30);
        vec3 face_over = max(warm_face_light - vec3(0.95), vec3(0.0));
        vec3 face_light = clamp(warm_face_light - face_over + face_over / (vec3(1.0) + face_over * 2.0),
                                vec3(0.68), vec3(1.06));
        final_rgb = warm_face * face_light
                  + vec3(0.98, 0.80, 0.88) * (fresnel * 0.045);
    } else if (vUv.x > 2.5) {
        // =====================================================================
        // CHANNEL B (uv.x > 2.5): PHYSICAL PATENT-LEATHER BODYSUIT SHELL (+2.8 mm)
        // =====================================================================
        float y = vLocalPos.y;
        float dy_hip = (y - 0.85) / 0.14;
        float dy_ch  = (y - 1.24) / 0.12;
        float sx = -0.022 * exp(-(dy_hip * dy_hip)) + 0.009 * exp(-(dy_ch * dy_ch));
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
        // CHANNEL C (uv.x in (1.5, 2.5]): SILKY BEZIER HAIR RIBBONS + ANIME HALO
        // =====================================================================
        float strand_t = clamp(vUv.y, 0.0, 1.0);
        float halo_band = exp(-pow((strand_t - 0.30) / 0.16, 2.0)) * 0.55
                        + exp(-pow((strand_t - 0.64) / 0.18, 2.0)) * 0.30;
        float hair_spec = pow(max(dot(N, H1), 0.0), 36.0) * (0.28 + 0.42 * halo_band)
                        + pow(max(dot(N, H3), 0.0), 24.0) * 0.16;
        float hair_rim  = pow(max(dot(N, H2), 0.0), 22.0) * 0.26;
        vec3 hair_sh = mix(vColor.rgb, vColor.rgb * vec3(0.84, 0.86, 0.98), (1.0 - soft_cel) * 0.45);
        final_rgb = hair_sh * (diffuse_light * 0.96)
                  + vec3(0.98, 0.99, 1.00) * hair_spec
                  + vec3(0.72, 0.84, 1.00) * (hair_rim + fresnel * 0.22);
    } else if (vUv.x > 0.5) {
        // =====================================================================
        // CHANNEL D (uv.x in (0.5, 1.5]): SCULPTED PORCELAIN SKIN + SHEER FISHNETS
        // (Physical bodysuit shell sits +2.8 mm OUTSIDE this surface!)
        // =====================================================================
        float y = vLocalPos.y;
        float dy_hip = (y - 0.85) / 0.14;
        float dy_ch  = (y - 1.24) / 0.12;
        float sx = -0.022 * exp(-(dy_hip * dy_hip)) + 0.009 * exp(-(dy_ch * dy_ch));

        float dy_pel = (y - 0.84) / 0.11;
        float dy_wst = (y - 1.04) / 0.10;
        float dy_up  = (y - 1.30) / 0.10;
        float sz = -0.014 * exp(-(dy_pel * dy_pel))
                 +  0.012 * exp(-(dy_wst * dy_wst))
                 -  0.010 * exp(-(dy_up * dy_up));

        float lx = vLocalPos.x - sx;
        float lz = vLocalPos.z - sz;
        float arm_mask = clamp(vUv.y, 0.0, 1.0);
        float arm_excl = smoothstep(0.30, 0.56, arm_mask);

        // Tuck stocking waist line ~10 mm INSIDE the physical bodysuit's high-cut leg arch
        // so legs emerge cleanly in sheer black fishnets from beneath the 3D crimson leg trim!
        float u_ang = abs(atan(lx, lz + 1e-6)) / 3.14159265;
        float ft = clamp(u_ang / 0.50, 0.0, 1.0);
        float y_bot_front = 0.744 + 0.210 * pow(ft, 1.32);
        float rt = clamp((1.0 - u_ang - 0.10) / 0.40, 0.0, 1.0);
        float y_bot_back = 0.744 + 0.210 * pow(rt, 0.70);
        float bot_front_w = smoothstep(0.54, 0.46, u_ang);
        float y_bot = mix(y_bot_back, y_bot_front, bot_front_w) + 0.012;

        // Warm Matte-Velvet Luminous Porcelain Skin (Restored v0.1.13 brightness + single-stage highlight shoulder!)
        vec3 skin_albedo = vColor.rgb;
        float wrap_skin = clamp(dot(N, L1) * 0.42 + 0.58, 0.0, 1.0);
        float skin_cel = mix(0.76, 1.00, smoothstep(0.18, 0.78, wrap_skin));
        float shadow_t = 1.0 - smoothstep(0.14, 0.66, wrap_skin);
        vec3 skin_tint = mix(skin_albedo, skin_albedo * vec3(0.95, 0.83, 0.81), shadow_t * 0.28);

        // Delicate warm peach-rose contact crease AO hugging the close-together central cleavage meeting line
        float valley_y = smoothstep(1.125, 1.160, y) * (1.0 - smoothstep(1.240, 1.280, y));
        float valley_x = 1.0 - smoothstep(0.004, 0.022, abs(lx));
        float valley_z = smoothstep(0.045, 0.095, lz);
        float inward_n = clamp(abs(N.x) * 0.80 + (1.0 - max(N.z, 0.0)) * 0.30, 0.0, 1.0);
        float cleavage_ao = valley_y * valley_x * valley_z * (0.40 + 0.60 * inward_n) * (1.0 - arm_excl);
        skin_tint = mix(skin_tint, skin_tint * vec3(0.92, 0.73, 0.70), cleavage_ao * 0.48);

        vec3 raw_skin_light = uAmbientColor * 0.74 + uLightColor * (skin_cel * 0.56)
                            + vec3(0.14, 0.12, 0.18) * (ndl2 * 0.22)
                            + vec3(0.24, 0.20, 0.19) * (ndl3 * 0.26);
        // Subtle warm chroma balance keeps cool Nightclub light radiant porcelain peach-white without dimming midtones
        float skin_luma = dot(raw_skin_light, vec3(0.34, 0.44, 0.22));
        vec3 warm_skin_light = mix(raw_skin_light, vec3(skin_luma) * vec3(1.03, 0.99, 0.93), 0.30);
        // Single gentle top highlight shoulder (>= 0.95) prevents chalky white blowout while keeping full radiant brightness!
        vec3 skin_over = max(warm_skin_light - vec3(0.95), vec3(0.0));
        vec3 skin_light = warm_skin_light - skin_over + skin_over / (vec3(1.0) + skin_over * 2.2);
        skin_light = clamp(skin_light, vec3(0.60), vec3(1.04));
        vec3 skin_rgb = skin_tint * skin_light
                      + vec3(0.98, 0.78, 0.84) * (fresnel * 0.045);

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

        float sheer_opacity = mix(0.93, 0.44, pow(ndv, 0.82));
        vec3 nylon_dark = vec3(0.048, 0.042, 0.064);
        vec3 sheer_base = mix(skin_rgb * 0.96, nylon_dark * (diffuse_light + vec3(0.06)), sheer_opacity);
        vec3 fishnet_rgb = mix(sheer_base, nylon_dark * 0.45, net_thread * 0.58);
        float nylon_spec = pow(max(dot(N, H1), 0.0), 32.0) * 0.22 + pow(max(dot(N, H3), 0.0), 24.0) * 0.14;
        fishnet_rgb += vec3(0.84, 0.86, 0.96) * nylon_spec + vec3(0.45, 0.55, 0.78) * (fresnel * 0.14);

        float is_stocking = (1.0 - smoothstep(y_bot - 0.006, y_bot + 0.006, y)) * (1.0 - arm_excl);
        final_rgb = mix(skin_rgb, fishnet_rgb, is_stocking);
    } else {
        // =====================================================================
        // CHANNEL E (uv.x in [-0.5, 0.5]): ACCESSORIES, 3D CRIMSON PIPING,
        // HANDS, SHOES, CHOKER, TAIL, TRAY, LEGACY FACE & SMOOTH EARS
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
            float shadow_t = 1.0 - smoothstep(0.08, 0.58, wrap_l);
            vec3 skin_tint = mix(vColor.rgb, vec3(0.94, 0.74, 0.68), shadow_t * 0.30);
            base_lit = skin_tint * diffuse_light;
        }
        final_rgb = base_lit
                  + vec3(0.96, 0.97, 1.00) * spec
                  + vec3(0.62, 0.86, 1.00) * rim_neon
                  + vec3(0.80, 0.85, 1.00) * (fresnel * mix(0.08, 0.40, is_patent));
    }

    final_rgb *= clamp(uLightLevel, 0.25, 1.0);
    final_rgb += vec3(0.98, 0.84, 0.26) * (uHighlightBoost * 0.24);
    FragColor = vec4(final_rgb, vColor.a);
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

out vec4 FragColor;

void main() {
    vec4 texel = texture(uTex, vUv);
    if (texel.a < 0.02) discard;
    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightDir);
    float ndl = max(dot(N, L), 0.0);
    float cel = mix(0.66, 1.00, smoothstep(0.15, 0.70, ndl));
    vec3 rgb = texel.rgb * vColor.rgb * (uAmbientColor * 0.76 + uLightColor * (cel * 0.72));
    rgb *= clamp(uLightLevel, 0.25, 1.0);
    rgb += vec3(0.98, 0.84, 0.26) * (uHighlightBoost * 0.22);
    FragColor = vec4(rgb, texel.a * vColor.a);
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
