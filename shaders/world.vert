#version 450
// CatOps: Spanish Town - shared vertex shader for world, effects and UI passes.
// Every vertex is already in world space (static world is baked; dynamic meshes
// are transformed on the CPU each frame), so only a view-projection is needed.

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inColor;
layout(location = 3) in vec2 inUV;
layout(location = 4) in float inMat;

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
    vec3 p = inPos;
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
    vNormal = inNormal;
    vColor  = inColor;
    vUV     = inUV;
    vMat    = mat;
    gl_Position = pc.viewProj * vec4(p, 1.0);
}
