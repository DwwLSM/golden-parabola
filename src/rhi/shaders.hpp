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
// 2. Golden Parabola Fluid Ribbon Shader (Parallel Transport UV shimmer)
// -----------------------------------------------------------------------------
inline constexpr const char* kFluidVertBody = R"GLSL(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec2 aUv;

uniform mat4 uViewProj;
uniform mat4 uModel;

out vec3 vNormal;
out vec2 vUv;
out vec4 vColor;

void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vNormal = normalize(mat3(uModel) * aNormal);
    vUv = aUv;
    vColor = aColor;
    gl_Position = uViewProj * wp;
}
)GLSL";

inline constexpr const char* kFluidFragBody = R"GLSL(
in vec3 vNormal;
in vec2 vUv;
in vec4 vColor;

uniform vec4 uTint;
uniform float uTime;
uniform float uLightLevel;
uniform float uBulletTime;

out vec4 FragColor;

void main() {
    vec3 N = normalize(vNormal);
    float fresnel = pow(1.0 - abs(N.z), 2.2);
    float ripple = 0.88 + 0.12 * sin(vUv.y * 28.0 - uTime * 22.0);
    vec3 base = uTint.rgb * vColor.rgb * ripple;
    vec3 glow = mix(vec3(1.0, 0.96, 0.72), vec3(0.75, 1.0, 0.35), uBulletTime);
    vec3 rgb = base * (0.45 + 0.55 * max(uLightLevel, 0.35)) + glow * (0.28 + fresnel * 0.45);
    FragColor = vec4(rgb, uTint.a * vColor.a);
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
