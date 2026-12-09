#version 450
// CatOps: Spanish Town - fragment shader.
// Instead of PNG textures, surfaces get cheap procedural patterns selected by a
// per-vertex material id (siding boards, brick, asphalt speckle, tabby stripes...).
// ASSUMPTION: this satisfies "simple textured meshes" for the prototype while
// keeping the renderer free of descriptor sets. A real texture path (stb_image +
// combined image sampler) can be added later in renderer.cpp - see TODO there.

layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec4 vColor;
layout(location = 3) in vec2 vUV;
layout(location = 4) flat in int vMat;

layout(push_constant) uniform PC {
    mat4 viewProj;
    vec4 camPos;
    vec4 sunDir;
    vec4 params;
    vec4 sky;
} pc;

layout(location = 0) out vec4 outColor;

// Keep in sync with enum Material in src/mesh.h
const int MAT_FLAT = 0, MAT_GRASS = 1, MAT_ASPHALT = 2, MAT_CONCRETE = 3, MAT_SIDING = 4,
          MAT_WOOD = 5, MAT_BRICK = 6, MAT_FUR = 7, MAT_LEAVES = 8, MAT_UNLIT = 9,
          MAT_GLASS = 10, MAT_PAINT = 11, MAT_SMOKE = 12, MAT_SHADOW = 13, MAT_ROOF = 14,
          MAT_DIRT = 15, MAT_GLOW = 16, MAT_BLADE = 17, MAT_METAL = 18;

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), u.x),
               mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), u.x), u.y);
}
float fbm(vec2 p) { return vnoise(p) * 0.5 + vnoise(p * 2.03) * 0.3 + vnoise(p * 4.07) * 0.2; }

vec3 encodeOut(vec3 c) {
    if (pc.params.w > 0.5) c = pow(max(c, vec3(0.0)), vec3(2.2));
    return c;
}

vec3 applyFog(vec3 c) {
    float d = length(vWorld - pc.camPos.xyz);
    float f = 1.0 - exp(-d * pc.params.y);
    return mix(c, pc.sky.rgb, clamp(f, 0.0, 1.0));
}

void main() {
    vec3 base  = vColor.rgb;
    float alpha = vColor.a;

    // ---- Unlit / special transparent materials ---------------------------
    if (vMat == MAT_UNLIT) {
        vec3 c = base;
        if (pc.params.z < 0.5) c = applyFog(c);
        outColor = vec4(encodeOut(c), alpha);
        return;
    }
    if (vMat == MAT_SHADOW) {
        float d = length(vUV - 0.5) * 2.0;
        outColor = vec4(0.0, 0.0, 0.0, alpha * smoothstep(1.0, 0.25, d));
        return;
    }
    if (vMat == MAT_GLOW) {
        float nightFactor = smoothstep(0.1f, -0.3f, pc.sunDir.y);
        float d = length(vUV - 0.5) * 2.0;
        float a = alpha * smoothstep(1.0, 0.0, d);
        // Debug: always output bright yellow at night to verify shader runs.
        float nightGlow = 0.1f + nightFactor * 8.0f;
        float radialFalloff = 1.0f - smoothstep(0.0f, 0.5f, d);
        outColor = vec4(encodeOut(base * nightGlow * radialFalloff), a);
        return;
    }
    if (vMat == MAT_SMOKE) {
        float d = length(vUV - 0.5) * 2.0;
        float n = vnoise(vUV * 3.0 + vWorld.xy * 2.0 + pc.params.x * 0.3);
        float a = alpha * smoothstep(1.0, 0.1, d) * (0.55 + 0.45 * n);
        vec3 c = base * (0.8 + 0.25 * max(pc.sunDir.y, 0.0));
        outColor = vec4(encodeOut(applyFog(c)), a);
        return;
    }

    vec3 N = normalize(vNormal);
    vec3 V = normalize(pc.camPos.xyz - vWorld);
    if (dot(N, V) < 0.0) N = -N;
    float spec = 0.0, shininess = 24.0;

    // ---- Procedural surface patterns --------------------------------------
    if (vMat == MAT_GRASS) {
        float n = fbm(vWorld.xz * 1.3) * 0.6 + vnoise(vWorld.xz * 11.0) * 0.4;
        base *= 0.78 + 0.42 * n;
    } else if (vMat == MAT_BLADE) {
        base *= 0.65 + 0.45 * vUV.y;
        N = normalize(mix(N, vec3(0, 1, 0), 0.6));
    } else if (vMat == MAT_ASPHALT) {
        float speck = hash12(floor(vWorld.xz * 45.0));
        float blotch = fbm(vWorld.xz * 0.15);
        base *= 0.8 + 0.18 * speck + 0.2 * blotch;
    } else if (vMat == MAT_CONCRETE) {
        vec2 g = abs(fract(vWorld.xz / 1.5 + 0.5) - 0.5);
        float joint = (min(g.x, g.y) < 0.012) ? 0.72 : 1.0;
        base *= joint * (0.9 + 0.12 * vnoise(vWorld.xz * 6.0));
    } else if (vMat == MAT_SIDING) {
        float f = fract(vUV.y / 0.16);
        base *= (f < 0.1 ? 0.72 : 0.96 + 0.06 * f);
        base *= 0.95 + 0.07 * vnoise(vUV * vec2(2.0, 0.3));
    } else if (vMat == MAT_WOOD) {
        float plank = floor(vUV.x / 0.13);
        float f = fract(vUV.x / 0.13);
        base *= (f < 0.07 ? 0.7 : 1.0) * (0.88 + 0.16 * hash12(vec2(plank, 3.0)));
        base *= 0.92 + 0.12 * vnoise(vec2(vUV.x * 20.0, vUV.y * 2.0));
    } else if (vMat == MAT_BRICK) {
        float row = floor(vUV.y / 0.075);
        float x = vUV.x / 0.21 + (mod(row, 2.0) * 0.5);
        float fy = fract(vUV.y / 0.075), fx = fract(x);
        bool mortar = fy < 0.13 || fx < 0.05;
        base = mortar ? vec3(0.78, 0.76, 0.7) : base * (0.82 + 0.3 * hash12(vec2(floor(x), row)));
    } else if (vMat == MAT_FUR) {
        float s = sin(vUV.x * 55.0 + sin(vUV.y * 30.0) * 1.2);
        base *= (s > 0.45 ? 0.72 : 1.0);
        spec = 0.04;
    } else if (vMat == MAT_LEAVES) {
        float n = fbm(vWorld.xz * 2.5 + vWorld.y * 1.7);
        base *= 0.65 + 0.6 * n;
    } else if (vMat == MAT_GLASS) {
        spec = 0.9; shininess = 64.0;
        base *= 0.8 + 0.3 * fract(vWorld.y * 0.7 + vWorld.x * 0.3 + vWorld.z * 0.3);
    } else if (vMat == MAT_PAINT) {
        spec = 0.55; shininess = 48.0;
    } else if (vMat == MAT_METAL) {
        spec = 0.35; shininess = 20.0;
    } else if (vMat == MAT_ROOF) {
        float f = fract(vUV.y / 0.22);
        float tab = hash12(vec2(floor(vUV.x / 0.33 + floor(vUV.y / 0.22) * 0.5), floor(vUV.y / 0.22)));
        base *= (f < 0.12 ? 0.7 : 1.0) * (0.85 + 0.2 * tab);
    } else if (vMat == MAT_DIRT) {
        base *= 0.7 + 0.5 * fbm(vWorld.xz * 4.0 + vWorld.y * 3.0);
    }

    // ---- Lighting: directional sun + hemispheric ambient + Blinn spec ------
    vec3 L = normalize(pc.sunDir.xyz);
    float ndl = max(dot(N, L), 0.0);
    vec3 sunCol = vec3(1.0, 0.95, 0.85);
    vec3 skyAmb = vec3(0.55, 0.65, 0.8);
    vec3 gndAmb = vec3(0.4, 0.37, 0.3);

    // Day/night ambient: sun elevation modulates brightness.
    // dayFactor = 1.0 at noon, 0.0 at midnight, smooth transition.
    // Sharpened transition so dusk is a brief transition, not a second sunset.
    float sunElev = pc.sunDir.y;
    float dayFactor = smoothstep(-0.08f, 0.08f, sunElev);
    vec3 dayAmb = mix(gndAmb, skyAmb, N.y * 0.5 + 0.5);
    // Night ambient: warm lamp-lit streets (not dark).
    vec3 nightAmb = mix(gndAmb * 0.75f, vec3(0.25f, 0.22f, 0.15f), N.y * 0.5 + 0.5);
    vec3 amb = mix(nightAmb, dayAmb, dayFactor);

    vec3 c = base * (amb * 0.62f + sunCol * ndl * 0.78f * dayFactor);
    if (spec > 0.0) {
        vec3 H = normalize(L + V);
        c += sunCol * spec * pow(max(dot(N, H), 0.0), shininess) * ndl * dayFactor;
    }
    outColor = vec4(encodeOut(applyFog(c)), alpha);
}
