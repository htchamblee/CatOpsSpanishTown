// mesh.h - vertex format + a tiny CPU-side mesh builder.
//
// All geometry in CatOps is assembled on the CPU from primitives (boxes,
// ellipsoids, cylinders, gable roofs...). The static world is baked once into a
// GPU vertex buffer; dynamic things (the cat, smoke, thrown toys, the debug
// overlay) are rebuilt every frame into a per-frame streaming buffer.
// ASSUMPTION: hard-coded primitives instead of OBJ assets keeps the prototype
// self-contained. FUTURE(ASSETS): add an OBJ loader that emits into MeshBuilder.
#pragma once

#include <glm/glm.hpp>
#include <cstdint>
#include <vector>

namespace catops {

// Material ids are interpreted by shaders/world.frag (procedural "textures").
enum Material : int {
    MAT_FLAT = 0, MAT_GRASS = 1, MAT_ASPHALT = 2, MAT_CONCRETE = 3, MAT_SIDING = 4,
    MAT_WOOD = 5, MAT_BRICK = 6, MAT_FUR = 7, MAT_LEAVES = 8, MAT_UNLIT = 9,
    MAT_GLASS = 10, MAT_PAINT = 11, MAT_SMOKE = 12, MAT_SHADOW = 13, MAT_ROOF = 14,
    MAT_DIRT = 15, MAT_GLOW = 16, MAT_BLADE = 17, MAT_METAL = 18, MAT_EMBER = 19,
    MAT_WATER = 20
};

struct Vertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec4 color;
    glm::vec2 uv;      // usually metres along the surface (for procedural patterns)
    float material;    // Material id (float for simple vertex input)
};

glm::vec4 hexColor(uint32_t rgb, float a = 1.0f);

class MeshBuilder {
public:
    std::vector<Vertex> verts;
    // Level of detail per vertex for the static world: 0 = always drawn, 1 = only near
    // the camera (pickets, grass blades, sign text...). Set 'layer' before emitting.
    std::vector<uint8_t> layers;
    uint8_t layer = 0;

    void clear() { verts.clear(); layers.clear(); }
    size_t size() const { return verts.size(); }

    void vertex(const glm::vec3& p, const glm::vec3& n, const glm::vec4& c, const glm::vec2& uv, int mat);
    void triangle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec4& color, int mat,
                  glm::vec2 uva = {0, 0}, glm::vec2 uvb = {1, 0}, glm::vec2 uvc = {0, 1});
    // Planar quad a-b-c-d; UVs are metres (u along a->b, v along a->d).
    void quad(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d,
              const glm::vec4& color, int mat);
    void quadUV(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d,
                glm::vec2 ua, glm::vec2 ub, glm::vec2 uc, glm::vec2 ud, const glm::vec4& color, int mat);
    // Upward-facing horizontal rectangle.
    void groundRect(float x0, float z0, float x1, float z1, float y, const glm::vec4& color, int mat);
    // Box centred at the origin of 'xf' with the given half extents.
    void box(const glm::mat4& xf, const glm::vec3& half, const glm::vec4& color, int mat);
    void aabb(const glm::vec3& mn, const glm::vec3& mx, const glm::vec4& color, int mat);
    void ellipsoid(const glm::mat4& xf, const glm::vec3& radii, const glm::vec4& color, int mat,
                   int slices = 10, int stacks = 7);
    // Cylinder / cone along local +y from 0..h.
    void cylinder(const glm::mat4& xf, float r0, float r1, float h, const glm::vec4& color, int mat,
                  int segs = 8, bool caps = true);
    // Tapered round limb from a to b (used for legs, tails, branches, flamingo necks).
    void limb(const glm::vec3& a, const glm::vec3& b, float r0, float r1, const glm::vec4& color, int mat,
              int segs = 6);
    // Square-section beam from a to b.
    void beam(const glm::vec3& a, const glm::vec3& b, float thickness, const glm::vec4& color, int mat);
    // Gable roof whose eaves sit on the rectangle mn..mx (mn.y = eave height).
    void gableRoof(const glm::vec3& mn, const glm::vec3& mx, float ridgeH, bool ridgeAlongZ,
                   const glm::vec4& roofColor, const glm::vec4& gableColor, int gableMat);
    // Hipped roof (four slopes) over mn..mx; ridge along the longer horizontal axis.
    void hipRoof(const glm::vec3& mn, const glm::vec3& mx, float ridgeH, const glm::vec4& roofColor);
    // Camera-facing quad (uv 0..1) for particles and glows.
    void billboard(const glm::vec3& c, const glm::vec3& right, const glm::vec3& up, float halfSize,
                   const glm::vec4& color, int mat);
};

// Build a matrix whose local +y axis points from a to b (origin at a). Returns length in *len.
glm::mat4 frameAlong(const glm::vec3& a, const glm::vec3& b, float* len);

} // namespace catops
