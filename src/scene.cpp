// scene.cpp - chunking, vertex de-duplication and frustum culling.
#include "scene.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace catops {

namespace {
// Vertices are plain floats with no padding (52 bytes), so byte equality is vertex equality.
static_assert(sizeof(Vertex) == 13 * sizeof(float), "Vertex must be tightly packed for de-duplication");

struct VertexKey {
    const Vertex* v;
    bool operator==(const VertexKey& o) const { return std::memcmp(v, o.v, sizeof(Vertex)) == 0; }
};
struct VertexHash {
    size_t operator()(const VertexKey& k) const {
        const unsigned char* p = reinterpret_cast<const unsigned char*>(k.v);
        uint64_t h = 1469598103934665603ull;
        for (size_t i = 0; i < sizeof(Vertex); ++i) { h ^= p[i]; h *= 1099511628211ull; }
        return size_t(h);
    }
};

class Deduper {
public:
    explicit Deduper(StaticScene& s) : s_(s) { map_.reserve(1 << 20); }
    uint32_t add(const Vertex& v) {
        // Keys point into the destination vector, so reserve up front (see buildStaticScene).
        s_.vertices.push_back(v);
        VertexKey k{&s_.vertices.back()};
        auto it = map_.find(k);
        if (it != map_.end()) { s_.vertices.pop_back(); return it->second; }
        uint32_t idx = uint32_t(s_.vertices.size() - 1);
        map_.emplace(k, idx);
        return idx;
    }
private:
    StaticScene& s_;
    std::unordered_map<VertexKey, uint32_t, VertexHash> map_;
};

void grow(glm::vec3& mn, glm::vec3& mx, const glm::vec3& p) { mn = glm::min(mn, p); mx = glm::max(mx, p); }

InstanceData pack(const glm::mat4& m, const glm::vec4& tint) { return {m[0], m[1], m[2], m[3], tint}; }
} // namespace

StaticScene buildStaticScene(const MeshBuilder& world, const std::vector<MeshBuilder>& protos,
                             const std::vector<SceneInstance>& instances, float chunkSize) {
    StaticScene s;
    s.sourceVertices = world.verts.size();

    // Prototype bounds (local space).
    std::vector<glm::vec3> pmn(protos.size(), glm::vec3(1e30f)), pmx(protos.size(), glm::vec3(-1e30f));
    for (size_t i = 0; i < protos.size(); ++i)
        for (const Vertex& v : protos[i].verts) grow(pmn[i], pmx[i], v.pos);

    // Instance world bounds.
    struct Placed { glm::vec3 mn, mx, c; };
    std::vector<Placed> placed(instances.size());
    for (size_t i = 0; i < instances.size(); ++i) {
        const SceneInstance& in = instances[i];
        Placed p{glm::vec3(1e30f), glm::vec3(-1e30f), glm::vec3(0.0f)};
        for (int k = 0; k < 8; ++k) {
            glm::vec3 corner((k & 1) ? pmx[in.proto].x : pmn[in.proto].x, (k & 2) ? pmx[in.proto].y : pmn[in.proto].y,
                             (k & 4) ? pmx[in.proto].z : pmn[in.proto].z);
            grow(p.mn, p.mx, glm::vec3(in.model * glm::vec4(corner, 1.0f)));
        }
        p.c = (p.mn + p.mx) * 0.5f;
        placed[i] = p;
        s.sourceInstancedVertices += protos[in.proto].verts.size();
    }

    // Chunk grid over everything's centre points.
    const size_t triCount = world.verts.size() / 3;
    glm::vec2 lo(1e30f), hi(-1e30f);
    auto centroid = [&](size_t t) { return (world.verts[3 * t].pos + world.verts[3 * t + 1].pos + world.verts[3 * t + 2].pos) / 3.0f; };
    for (size_t t = 0; t < triCount; ++t) { glm::vec3 c = centroid(t); lo = glm::min(lo, glm::vec2(c.x, c.z)); hi = glm::max(hi, glm::vec2(c.x, c.z)); }
    for (const Placed& p : placed) { lo = glm::min(lo, glm::vec2(p.c.x, p.c.z)); hi = glm::max(hi, glm::vec2(p.c.x, p.c.z)); }
    const int nx = std::max(1, int(std::ceil((hi.x - lo.x) / chunkSize)) + 1);
    const int nz = std::max(1, int(std::ceil((hi.y - lo.y) / chunkSize)) + 1);
    auto chunkOf = [&](const glm::vec3& c) {
        int ix = std::clamp(int((c.x - lo.x) / chunkSize), 0, nx - 1), iz = std::clamp(int((c.z - lo.y) / chunkSize), 0, nz - 1);
        return iz * nx + ix;
    };
    s.chunks.resize(size_t(nx * nz));

    // Bucket world triangles: per chunk, per layer (0 base, 1 detail).
    std::vector<std::vector<uint32_t>> buckets(size_t(nx * nz) * 2);
    for (size_t t = 0; t < triCount; ++t) {
        int layer = world.layers.size() > 3 * t ? std::min<int>(world.layers[3 * t], 1) : 0;
        buckets[size_t(chunkOf(centroid(t))) * 2 + size_t(layer)].push_back(uint32_t(t));
    }

    // Emit de-duplicated, indexed geometry: chunks first, then prototypes.
    size_t protoVerts = 0;
    for (const MeshBuilder& p : protos) protoVerts += p.verts.size();
    s.vertices.reserve(world.verts.size() + protoVerts + 1);   // Deduper keys point into this storage: never reallocate
    Deduper dd(s);
    for (size_t c = 0; c < s.chunks.size(); ++c) {
        SceneChunk& ch = s.chunks[c];
        for (int layer = 0; layer < 2; ++layer) {
            IndexRange& r = layer == 0 ? ch.base : ch.detail;
            r.first = uint32_t(s.indices.size());
            for (uint32_t t : buckets[c * 2 + size_t(layer)])
                for (int k = 0; k < 3; ++k) {
                    const Vertex& v = world.verts[3 * t + size_t(k)];
                    s.indices.push_back(dd.add(v));
                    grow(ch.mn, ch.mx, v.pos);
                }
            r.count = uint32_t(s.indices.size()) - r.first;
        }
    }
    for (const MeshBuilder& p : protos) {
        IndexRange r;
        r.first = uint32_t(s.indices.size());
        for (const Vertex& v : p.verts) s.indices.push_back(dd.add(v));
        r.count = uint32_t(s.indices.size()) - r.first;
        s.protos.push_back(r);
    }

    // Instances sorted by (chunk, detail, prototype) so each group is contiguous.
    std::vector<uint32_t> order(instances.size());
    std::vector<int> chunkOfInst(instances.size());
    for (size_t i = 0; i < instances.size(); ++i) { order[i] = uint32_t(i); chunkOfInst[i] = chunkOf(placed[i].c); }
    std::stable_sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) {
        if (chunkOfInst[a] != chunkOfInst[b]) return chunkOfInst[a] < chunkOfInst[b];
        if (instances[a].detail != instances[b].detail) return !instances[a].detail;
        return instances[a].proto < instances[b].proto;
    });
    s.instances.reserve(instances.size() + 1);
    s.instances.push_back(pack(glm::mat4(1.0f), glm::vec4(0.0f)));   // identity, used by plain draws
    for (size_t k = 0; k < order.size(); ++k) {
        const uint32_t i = order[k];
        const SceneInstance& in = instances[i];
        SceneChunk& ch = s.chunks[size_t(chunkOfInst[i])];
        grow(ch.mn, ch.mx, placed[i].mn);
        grow(ch.mn, ch.mx, placed[i].mx);
        std::vector<InstanceGroup>& groups = in.detail ? ch.detailInst : ch.baseInst;
        const uint32_t idx = uint32_t(s.instances.size());
        if (groups.empty() || groups.back().proto != uint32_t(in.proto)) groups.push_back({uint32_t(in.proto), idx, 0});
        groups.back().count++;
        s.instances.push_back(pack(in.model, in.tint));
    }
    return s;
}

void cullScene(const StaticScene& s, const glm::mat4& vp, const glm::vec3& camPos, float detailDist,
               std::vector<DrawItem>& out, CullStats* stats) {
    // Planes from the view-projection matrix (Vulkan depth 0..1): a*x + b*y + c*z + d >= 0 inside.
    auto row = [&](int r) { return glm::vec4(vp[0][r], vp[1][r], vp[2][r], vp[3][r]); };
    const glm::vec4 planes[6] = {row(3) + row(0), row(3) - row(0), row(3) + row(1), row(3) - row(1), row(2), row(3) - row(2)};
    out.clear();
    CullStats st;
    for (const SceneChunk& ch : s.chunks) {
        if (ch.empty()) continue;
        ++st.chunksTotal;
        bool inside = true;
        for (const glm::vec4& p : planes) {
            glm::vec3 pos(p.x >= 0 ? ch.mx.x : ch.mn.x, p.y >= 0 ? ch.mx.y : ch.mn.y, p.z >= 0 ? ch.mx.z : ch.mn.z);
            if (p.x * pos.x + p.y * pos.y + p.z * pos.z + p.w < 0.0f) { inside = false; break; }
        }
        if (!inside) continue;
        ++st.chunksVisible;
        const float dist = glm::length(glm::max(glm::vec3(0.0f), glm::max(ch.mn - camPos, camPos - ch.mx)));
        const bool near = dist < detailDist;
        auto plain = [&](const IndexRange& r) {
            if (!r.count) return;
            out.push_back({r.first, r.count, 0, 1});
            st.triangles += r.count / 3;
        };
        auto groups = [&](const std::vector<InstanceGroup>& gs) {
            for (const InstanceGroup& g : gs) {
                const IndexRange& r = s.protos[g.proto];
                out.push_back({r.first, r.count, g.first, g.count});
                st.instances += g.count;
                st.triangles += size_t(r.count / 3) * g.count;
            }
        };
        plain(ch.base);
        groups(ch.baseInst);
        if (near) { plain(ch.detail); groups(ch.detailInst); }
    }
    st.draws = int(out.size());
    if (stats) *stats = st;
}

} // namespace catops
