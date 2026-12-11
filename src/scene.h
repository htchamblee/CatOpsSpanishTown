// scene.h - the static world as the GPU sees it: chunked, indexed and instanced.
//
// The world builder still emits plain triangle soup (MeshBuilder) plus a list
// of instances of shared prototype meshes (trees, bushes, cars, flamingos and
// most boxes). buildStaticScene() then:
//   * splits the world triangles into square chunks (by triangle centroid),
//     each with a bounding box for frustum culling, and a "detail" part that
//     is only drawn near the camera (fence pickets, grass blades, sign text...)
//   * groups instances by chunk, detail level and prototype
//   * de-duplicates vertices into one vertex buffer + one index buffer.
// cullScene() turns that into a per-frame list of draws.
#pragma once

#include "mesh.h"

#include <glm/glm.hpp>
#include <cstdint>
#include <vector>

namespace catops {

// Per-instance vertex data (binding 1). Model matrix by columns; tint.w > 0.5
// recolours the prototype's pure-white vertices with tint.rgb (car paint,
// crape-myrtle blooms, azalea flowers, every instanced box).
struct InstanceData {
    glm::vec4 c0, c1, c2, c3;
    glm::vec4 tint;
};

struct IndexRange { uint32_t first = 0, count = 0; };
struct InstanceGroup { uint32_t proto = 0, first = 0, count = 0; };

struct SceneChunk {
    glm::vec3 mn{1e30f}, mx{-1e30f};
    IndexRange base, detail;                       // world triangles
    std::vector<InstanceGroup> baseInst, detailInst;
    bool empty() const { return mn.x > mx.x; }
};

struct StaticScene {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<InstanceData> instances;           // [0] is the identity instance
    std::vector<IndexRange> protos;                // index range of each prototype mesh
    std::vector<SceneChunk> chunks;
    size_t sourceVertices = 0;                     // vertices before de-duplication / instancing
    size_t sourceInstancedVertices = 0;            // what the instances would have cost as plain geometry
};

// Instance as recorded by the world builder.
struct SceneInstance {
    int proto;
    glm::mat4 model;
    glm::vec4 tint;
    bool detail;
};

struct DrawItem { uint32_t firstIndex, indexCount, firstInstance, instanceCount; };

StaticScene buildStaticScene(const MeshBuilder& world, const std::vector<MeshBuilder>& protos,
                             const std::vector<SceneInstance>& instances, float chunkSize);

struct CullStats {
    int chunksVisible = 0, chunksTotal = 0, draws = 0;
    size_t instances = 0, triangles = 0;
};

// Frustum-cull chunks against viewProj (Vulkan clip space) and emit draws.
// Detail geometry and detail instances are only drawn within detailDist of the camera.
void cullScene(const StaticScene& s, const glm::mat4& viewProj, const glm::vec3& camPos, float detailDist,
               std::vector<DrawItem>& out, CullStats* stats);

} // namespace catops
