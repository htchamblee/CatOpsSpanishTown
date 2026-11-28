// world.h - the North 8th Street demo block: geometry, collision and stealth queries.
//
// Coordinate system (metres): +x = east, +y = up, +z = south.
// N 8th Street's centreline is x = 0. z = 0 is the centreline of Spanish Town Road
// (north end of the block) and z = kBlockLength is the centreline of North Street
// (south end).
//
// ACCURACY NOTE / ASSUMPTIONS (please replace with surveyed data when available):
//  * Spanish Town's historic district is bounded by State Capitol Dr, N 5th St,
//    N 9th St and North St, so N 8th runs through its eastern side. Lot lines,
//    exact block length and per-lot house types were NOT available offline, so:
//  * Block length Spanish Town Rd -> North St is assumed to be ~280 m and is
//    modelled as one continuous block (any mid-block cross street or alley is
//    omitted for now).
//  * Typical Spanish Town lots are narrow (~33-50 ft = 10-15 m frontage) and
//    ~100 ft deep, with small front setbacks; houses are raised on piers.
//  * Road ~9 m curb to curb with parking both sides, ~1.2 m grass strip and
//    ~1.3 m sidewalk on each side.
//  FUTURE(MAP): replace the procedural lot generator with parcel data (EBR GIS /
//  OSM building footprints) and stream in the rest of Spanish Town (N 5th-N 9th,
//  State Capitol Dr-North St) instead of the invisible boundary walls.
#pragma once

#include "mesh.h"

#include <glm/glm.hpp>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace catops {

namespace mapdim {
constexpr float kBlockLength = 280.0f;  // ASSUMPTION, see above
constexpr float kRoadHalf = 4.5f;       // curb line
constexpr float kCurbTop = 0.12f;       // sidewalk/yard height above street
constexpr float kStripOuter = 5.7f;     // grass strip 4.5..5.7
constexpr float kPropLine = 7.0f;       // sidewalk 5.7..7.0, lots start here
constexpr float kLotDepth = 32.0f;      // ~105 ft
constexpr float kSTRHalf = 5.5f;        // Spanish Town Rd half width
constexpr float kNorthStHalf = 7.0f;    // North St half width (wider street)
constexpr float kBoundX = 40.0f;        // playable half-width (just past back fences)
constexpr float kLotsStartZ = kSTRHalf + 2.5f;                    // 8.0
constexpr float kLotsEndZ = kBlockLength - kNorthStHalf - 2.5f;   // 270.5
} // namespace mapdim

enum ColliderFlags : uint32_t {
    COL_SOLID = 1u,       // blocks movement, can be stood on
    COL_CLIMBABLE = 2u,   // tree trunk: Space while pushing into it starts climbing
    COL_NO_CAMERA = 4u,   // camera ignores it (thin fences, invisible walls)
};

struct Box {
    glm::vec3 mn, mx;
    glm::vec3 color;  // used for the camouflage match
    uint32_t flags;
};

enum class ZoneType { TallGrass, Bush, Shade };

struct Zone {
    glm::vec3 mn, mx;
    ZoneType type;
    glm::vec3 color;
};

struct Door {
    glm::vec3 pos;         // point on the porch in front of the door
    std::string label;     // e.g. "E-04" (side + lot index; not a real address)
    bool unlocked = false;
};

struct Contact {
    glm::vec2 normal;   // xz push-out normal (points from box to the circle)
    glm::vec2 point;    // closest point on the box
    int box;
};

struct Rng {
    std::mt19937 g;
    explicit Rng(uint32_t seed) : g(seed) {}
    float range(float a, float b) { return std::uniform_real_distribution<float>(a, b)(g); }
    int irange(int a, int b) { return std::uniform_int_distribution<int>(a, b)(g); }
    bool chance(float p) { return range(0.0f, 1.0f) < p; }
};

class World {
public:
    void build();

    const std::vector<Vertex>& staticVertices() const { return mesh_.verts; }
    const std::vector<Box>& boxes() const { return boxes_; }
    std::vector<Door>& doors() { return doors_; }
    glm::vec3 spawnPoint() const { return spawn_; }
    float spawnYaw() const { return spawnYaw_; }

    // ---- Collision ---------------------------------------------------------
    // Push a circle (xz) out of every solid box overlapping the vertical span [yMin, yMax].
    void resolveCircle(glm::vec2& p, float r, float yMin, float yMax, std::vector<Contact>* contacts) const;
    // Highest solid top (<= maxTop) under a circle; 0 = street level. Optionally returns surface colour.
    float supportHeight(const glm::vec2& p, float r, float maxTop, glm::vec3* color = nullptr) const;
    // Lowest box bottom in (fromY, toY) above the circle, or toY if none.
    float ceilingAbove(const glm::vec2& p, float r, float fromY, float toY) const;
    bool pointInSolid(const glm::vec3& p, float r) const;
    // Ray vs boxes. Boxes with any of 'ignoreFlags' are skipped.
    bool raycast(const glm::vec3& o, const glm::vec3& dir, float maxDist, float& tHit, uint32_t ignoreFlags = 0) const;

    // ---- Stealth queries ---------------------------------------------------
    bool inZone(const glm::vec3& p, ZoneType t, glm::vec3* color = nullptr) const;
    bool overheadCover(const glm::vec2& p, float headY, float maxAbove) const;
    bool nearestWall(const glm::vec2& p, float yMin, float yMax, float maxDist, glm::vec3* color,
                     glm::vec2* normal) const;
    Door* nearestDoor(const glm::vec3& p, float maxDist);

private:
    // A lot on one side of the street. 'a' = metres from the property line into
    // the lot (away from the street), 'b' = metres along the street from z0.
    struct Lot {
        int side;      // +1 east side, -1 west side
        float z0, z1;
        int index;
        float width() const { return z1 - z0; }
        float x(float a) const { return float(side) * (mapdim::kPropLine + a); }
        glm::vec3 p(float a, float y, float b) const { return {x(a), y, z0 + b}; }
        void box(float a0, float a1, float y0, float y1, float b0, float b1, glm::vec3& mn, glm::vec3& mx) const {
            float xa = x(a0), xb = x(a1);
            mn = {std::min(xa, xb), y0, z0 + std::min(b0, b1)};
            mx = {std::max(xa, xb), y1, z0 + std::max(b0, b1)};
        }
    };
    enum class LotKind { Shotgun, Camelback, Bungalow, Vacant };
    struct HouseInfo {
        float frontA = 2.0f;   // 'a' of the front-most part of the house (steps)
        float rearA = 20.0f;   // 'a' of the back wall
        float walkB = 6.0f;    // 'b' of the front walk / gate
    };
    enum FenceStyle { FENCE_PICKET = 0, FENCE_IRON = 1, FENCE_PRIVACY = 2 };

    // Geometry + collider helpers
    void solid(const glm::vec3& mn, const glm::vec3& mx, const glm::vec4& color, int mat, uint32_t flags = COL_SOLID);
    void visual(const glm::vec3& mn, const glm::vec3& mx, const glm::vec4& color, int mat);
    void collider(const glm::vec3& mn, const glm::vec3& mx, const glm::vec3& color, uint32_t flags);
    void lotSolid(const Lot& l, float a0, float a1, float y0, float y1, float b0, float b1, const glm::vec4& c, int mat,
                  uint32_t flags = COL_SOLID);
    void lotVisual(const Lot& l, float a0, float a1, float y0, float y1, float b0, float b1, const glm::vec4& c, int mat);
    void slab(float x0, float x1, float z0, float z1, const glm::vec4& c, int mat);
    void zone(const glm::vec3& mn, const glm::vec3& mx, ZoneType t, const glm::vec3& color);

    void buildGround();
    void buildBlockSide(int side, Rng& rng);
    void buildLot(const Lot& lot, LotKind kind, Rng& rng);
    HouseInfo buildShotgun(const Lot& lot, Rng& rng, bool camelback);
    HouseInfo buildBungalow(const Lot& lot, Rng& rng);
    void buildPorchProps(const Lot& lot, float porchA0, float floorY, float b, Rng& rng, const glm::vec4& postTrim);
    void buildVacant(const Lot& lot, Rng& rng);
    void buildPorchRailing(const Lot& lot, float a, float b0, float b1, float floorY, const glm::vec4& trim);
    void buildSteps(const Lot& lot, float aFront, float b, float floorY);
    void buildFence(glm::vec3 a, glm::vec3 b, float h, int style, const glm::vec4& color);
    void buildLiveOak(const glm::vec3& base, float scale, Rng& rng);
    void buildCrapeMyrtle(const glm::vec3& base, Rng& rng);
    void buildBush(const glm::vec3& base, float radius, bool azalea, Rng& rng);
    void buildTallGrass(float x0, float z0, float x1, float z1, float baseY, float density, Rng& rng);
    void buildCar(const glm::vec3& center, bool facingSouth, const glm::vec4& color, int type);
    void buildFlamingo(const glm::vec3& base, float yaw, float scale);
    void buildStopSign(const glm::vec3& base, const glm::vec3& facing, const std::string& street1,
                       const std::string& street2);
    void buildSign(const glm::vec3& center, const glm::vec3& normal, float w, float h,
                   const std::vector<std::string>& lines, const glm::vec4& board, const glm::vec4& ink);
    void buildCars(Rng& rng);
    void buildStreetTrees(Rng& rng);
    void buildBackdrop(Rng& rng);
    void buildBoundaries();
    void buildCapitol();

    MeshBuilder mesh_;
    std::vector<Box> boxes_;
    std::vector<Zone> zones_;
    std::vector<Door> doors_;
    glm::vec3 spawn_{6.3f, mapdim::kCurbTop, 16.0f};
    float spawnYaw_ = 0.0f; // facing south (+z)
};

} // namespace catops
