#version 450
// CatOps: Spanish Town - shared vertex shader for world, effects and UI passes.
// Static-world prototypes (trees, cars, flamingos, boxes...) are instanced: each
// instance supplies a model matrix and a tint. Plain geometry (chunked world
// triangles, the cat, particles, UI) is already in world space and is drawn with
// instance 0, the identity.

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inColor;
layout(location = 3) in vec2 inUV;
layout(location = 4) in float inMat;
layout(location = 5) in vec4 iModel0;   // per-instance model matrix, by columns
layout(location = 6) in vec4 iModel1;
layout(location = 7) in vec4 iModel2;
layout(location = 8) in vec4 iModel3;
layout(location = 9) in vec4 iTint;     // w > 0.5: recolour pure-white vertices with rgb

layout(push_constant) uniform PC {
    mat4 viewProj;
    vec4 camPos;   // xyz = camera position
    vec4 sunDir;   // xyz = unit vector pointing TOWARD the sun
    vec4 params;   // x = time (s), y = fog density, z = 1 for UI pass, w = 1 if we must sRGB-decode
    vec4 sky;      // rgb = sky / fog colour
} pc;

layout(location = 0) out vec3 vWorld;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec4 vColor;
layout(location = 3) out vec2 vUV;
layout(location = 4) flat out int vMat;

const int MAT_BLADE = 17;

void main() {
    mat4 model = mat4(iModel0, iModel1, iModel2, iModel3);
    vec3 p = (model * vec4(inPos, 1.0)).xyz;
    // Prototype scales are axis-aligned or uniform, so mat3(model) keeps normal directions.
    vec3 n = mat3(model) * inNormal;
    vec4 col = inColor;
    if (iTint.w > 0.5 && all(greaterThanEqual(inColor.rgb, vec3(0.999)))) col.rgb = iTint.rgb;
    int mat = int(inMat + 0.5);
    if (mat == MAT_BLADE) {
        // Tall-grass sway: uv.y is 0 at the root and 1 at the tip.
        float t = pc.params.x;
        float sway = sin(t * 1.7 + p.x * 0.9 + p.z * 0.6) * 0.06
                   + sin(t * 3.1 + p.z * 2.3 + p.x) * 0.02;
        float k = inUV.y * inUV.y;
        p.x += sway * k;
        p.z += sway * 0.6 * k;
    }
    vWorld  = p;
    vNormal = n;
    vColor  = col;
    vUV     = inUV;
    vMat    = mat;
    gl_Position = pc.viewProj * vec4(p, 1.0);
}
