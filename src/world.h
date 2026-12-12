// world.h - the North 8th Street demo block: geometry, collision and stealth queries.
//
// Coordinate system (metres): +x = east, +y = up, +z = south.
// N 8th Street's centreline is x = 0. z = 0 is the centreline of Spanish Town Road
// (north end of the block) and z = kBlockLength is the centreline of North Street
// (south end).
//
// LAYOUT SOURCE: building footprints traced from a Google Maps road map and
// satellite view; house styles, colours, fences and street furniture from a
// 35-frame Street View walk of the block (Feb 2025 imagery). The Street View
// camera GPS positions calibrate the map scale at 0.2574 m per map pixel
// (Google zoom 19 at 30.45 N) and place each house along the street. The slight
// (~2.5 deg) skew of the street grid is straightened. Notable facts reproduced:
//  * Spanish Town Rd -> North St is ~228 m with NO cross street on 8th.
//  * N 8th is one-way northbound, ~7 m curb to curb, parking on the east side.
//  * West lots back onto Bungalow Ln (a narrow lane with its own cottages);
//    east lots back onto lots facing N 9th St; I-110 runs just east of 9th.
//  * Lots are ~30-36 ft wide; house fronts sit ~8-10 m from the centreline.
// Per-parcel data lives in the kParcels table in world.cpp.
// FUTURE(MAP): stream in the rest of Spanish Town (N 5th-N 9th, State Capitol
// Dr-North St) instead of the invisible boundary walls.
#pragma once

#include "mesh.h"
#include "npc.h"
#include "scene.h"

#include <functional>

#include <glm/glm.hpp>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace catops {

namespace mapdim {
// Footprints in the parcel table are in "map metres" (map pixels x 0.2, as first
// traced); kMapScale converts them to real metres using the Street View calibration.
constexpr float kMapScale = 0.2574f / 0.2f;
constexpr float kBlockLength = 228.0f;                    // STR centreline -> North St centreline
constexpr float kCurbTop = 0.12f;                         // sidewalk/yard height above street
constexpr float kRoadHalf = 3.5f;                         // N 8th / N 9th: 7 m curb to curb
constexpr float kStripW = 1.6f;                           // grass strip ("neutral ground")
constexpr float kWalkW = 1.3f;                            // sidewalk
constexpr float kStripOuter = kRoadHalf + kStripW;        // 5.1
constexpr float kPropLine = kStripOuter + kWalkW;         // 6.4: front property line
constexpr float kNinthX = 78.5f;                          // N 9th St centreline
constexpr float kLaneX = -50.2f;                          // Bungalow Ln centreline
constexpr float kLaneHalf = 2.5f;
constexpr float kLaneProp = kLaneHalf + 0.5f;             // lane cottages' property line from lane centre
constexpr float kSTRHalf = 4.0f;                          // Spanish Town Rd (one-way eastbound)
constexpr float kNorthStHalf = 5.0f;                      // North St
constexpr float kCrossStrip = 1.2f;
constexpr float kLotsStartZ = kSTRHalf + kCrossStrip + kWalkW;                 // 6.5
constexpr float kLotsEndZ = kBlockLength - kNorthStHalf - kCrossStrip - kWalkW; // 169.5
constexpr float kMidBlockX = 46.3f;                       // rear line between 8th- and 9th-facing lots
constexpr float kLucillaZ0 = 86.3f, kLucillaZ1 = 91.3f;   // Lucilla Ln, west off Bungalow Ln
constexpr float kI110West = 100.0f, kI110East = 156.0f;   // I-110 edges (x)
// Utility poles down the west grass strip; cobra-head street lights on some of them.
// Lamp heads are collected in World::lamps() and lit by the renderer's lamp buffer.
constexpr float kPoleX = -((kRoadHalf + 0.15f + kStripOuter) * 0.5f) - 0.2f;
constexpr float kPoleZ[] = {12.0f, 45.0f, 77.0f, 107.0f, 137.0f, 177.0f, 212.0f};
constexpr float kLampZ[] = {45.0f, 77.0f, 137.0f, 212.0f};
constexpr float kLampArm = 1.7f, kLampHeight = 7.5f;      // head at (kPoleX + kLampArm, kCurbTop + kLampHeight)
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
    std::string label;     // street number where known (e.g. "721"), else a parcel id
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

// Which street a parcel fronts (decides its local frame).
enum class Street { EighthWest, EighthEast, NinthWest, LaneEast, SpanishTownRdSouth, NorthStNorth };

enum class HouseKind { Shotgun, Camelback, Bungalow, TwoStory, Apartment, Cottage, CornerStore, Vacant };

enum ParcelFlags : uint32_t {
    PF_FLAMINGOS = 1u,     // lawn flamingo flock in the front yard
    PF_PICKET = 2u,        // white picket front fence
    PF_IRON = 4u,          // iron front fence
    PF_OAKS = 8u,          // big live oaks in the yard
    PF_MALL_SIGN = 16u,    // developer's "coming soon" sign (story hook)
    PF_STUDIO = 32u,       // small art-studio sign
    PF_HIP = 64u,          // hipped roof instead of gable
    PF_SKIRT = 128u,       // brick skirt instead of open piers
    PF_PIERS = 256u,       // open piers (crawlable)
    PF_FRONTGABLE = 512u,  // bungalow with its gable facing the street
    PF_DORMER = 1024u,     // bungalow with a front dormer
    PF_AWNINGS = 2048u,    // striped window awnings
    PF_RAISED = 4096u,     // living floor a storey up over a garage, tall front stairs (720)
    PF_MARKER = 8192u,     // historic marker in the front yard
    PF_WOODFENCE = 16384u, // low wooden front fence
    PF_CHAINLINK = 32768u, // chain-link front fence (vacant lot)
};

struct Parcel {
    Street street;
    float s0, s1;          // extent along the street (z for 8th/9th/lane, x for cross streets)
    float near;            // distance from the street centreline to the front-most part (porch)
    float depth;           // footprint depth including porch
    HouseKind kind;
    uint32_t wall;         // wall colour (0xRRGGBB)
    const char* label;     // street number where known, else an id
    uint32_t flags;
    uint32_t roof = 0;     // roof colour (0 = pick from the palette)
};

// Records generated from OpenStreetMap by tools/osm_to_world.py (src/osm_spanishtown.inc):
// every block of Spanish Town outside the hand-tuned N 8th block, in game coordinates.
struct OsmStreet {
    const char* name;
    bool vertical;            // runs north-south (centreline x = c), else east-west (z = c)
    float c, a0, a1;          // centreline and extent along the street
    float half;               // half the curb-to-curb width
    float strip0, walk0;      // grass strip and sidewalk on the west / north side
    float strip1, walk1;      // ... on the east / south side
};
struct OsmBuilding {
    float x0, z0, x1, z1;     // footprint (axis-aligned)
    int facing;               // toward its street: 0 = +x, 1 = -x, 2 = +z, 3 = -z
    int kind;                 // 0 house, 1 apartments, 2 garage/shed, 3 civic block
    int levels;               // 0 = unknown
    float prop;               // front property line (x for facing 0/1, z for 2/3)
    int rear;                 // 1 = outbuilding behind another building on its frontage
    int firstRect, rectCount; // irregular footprints: rectangles in kOsmRects
    const char* label;        // street number and/or name
};
struct OsmRect { float x0, z0, x1, z1; };
// A sidewalk's centreline (pedestrians walk these; see people.cpp).
struct WalkLane { bool vertical; float c, a0, a1; const char* street; };
// Street View details for an OSM footprint (N 7th St so far; see neighborhood.cpp).
// Custom: the footprint is modelled by hand elsewhere (N 5th's Capitol View, the parking deck...).
enum class OsmStyle { Shotgun, Camelback, Bungalow, TwoStory, Apartment, Cottage, Civic, Pavilion, Custom };
enum OsmExtras : uint32_t {
    OX_IVY_WALL = 1u,      // tall masonry wall grown over with ivy along the front, wooden gate
    OX_PILLAR_WALL = 2u,   // low stucco wall with white pillars
    OX_BRICK_WALL = 4u,    // brick knee wall with an open gate
    OX_PAD = 8u,           // concrete parking pad across the front yard
    OX_YARD_TREE = 16u,    // big tree in the front yard
    OX_BRICK_IRON = 32u,   // brick knee wall topped with an iron fence
    OX_BANANA = 64u,       // a clump of banana plants in the front corner of the yard
    OX_BEAD_FENCE = 128u,  // black picket fence hung with Mardi Gras beads
    OX_ARBOR = 256u,       // porch front overgrown with a vine arbour
    OX_SAGO = 512u,        // a sago palm beside the front walk
};
struct OsmOverride {
    float x, z;            // a point inside the OSM footprint it applies to
    OsmStyle style;
    uint32_t wall, roof;   // 0xRRGGBB (roof 0 = palette)
    uint32_t flags;        // ParcelFlags (PF_FRONTGABLE, PF_PICKET, PF_FLAMINGOS...)
    int facing;            // -1 = as mapped, else 0 +x, 1 -x, 2 +z, 3 -z
    int levels;            // civic blocks: storeys (0 = from the footprint)
    const char* label;     // street number / name ("" = keep OSM's)
    uint32_t extras;       // OsmExtras
};
struct OsmArea { float x0, z0, x1, z1; int type; const char* name; };   // type 0 park/grass, 1 parking
struct OsmTree { float x, z; };
// Capitol grounds (capitol.cpp, data in osm_capitol.inc): free-form polylines and footprints.
struct CapPoint { float x, z; };
struct CapPath { int first, count; float half; int kind; const char* name; };   // kind 0 road, 1 footpath, 2 tree row, 3 shoreline
struct CapTri { float x0, z0, x1, z1, x2, z2; };
struct CapBuilding { float x0, z0, x1, z1; int levels, firstRect, rectCount; const char* name; };
struct CapMonument { float x, z; int plaque; const char* name; };

class World {
public:
    void build();

    // GPU-ready static world: chunked, indexed, instanced (built at the end of build()).
    const StaticScene& scene() const { return scene_; }
    const std::vector<Box>& boxes() const { return boxes_; }
    // Every street-lamp head (point lights at night; the renderer picks the nearest few).
    const std::vector<glm::vec3>& lamps() const { return lamps_; }
    const std::vector<Vertex>& glassVerts() const { return glass_.verts; }
    // Sidewalk centrelines of every street that has a sidewalk (people walk these).
    const std::vector<WalkLane>& walkLanes() const { return walkLanes_; }
    std::vector<Door>& doors() { return doors_; }
    const std::vector<Door>& doors() const { return doors_; }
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

    // Spatial grid used by every query above (cells of kGridCell metres).
    static constexpr float kGridCell = 8.0f;


    const std::vector<Dog>& dogs() const { return dogs_; }  // for NpcSystem
private:
    // A lot in its own frame: 'a' = metres from the front property line into the
    // lot (away from the street), 'b' = metres along the street from the lot start.
    struct Lot {
        glm::vec2 origin;      // world xz of (a = 0, b = 0)
        glm::vec2 aDir, bDir;  // axis-aligned unit vectors
        float width;           // along b
        float depth;           // usable depth along a (to the rear line)
        std::string label;
        glm::vec2 w2(float a, float b) const { return origin + aDir * a + bDir * b; }
        glm::vec3 p(float a, float y, float b) const { glm::vec2 q = w2(a, b); return {q.x, y, q.y}; }
        void box(float a0, float a1, float y0, float y1, float b0, float b1, glm::vec3& mn, glm::vec3& mx) const {
            glm::vec2 q0 = w2(a0, b0), q1 = w2(a1, b1);
            mn = {std::min(q0.x, q1.x), y0, std::min(q0.y, q1.y)};
            mx = {std::max(q0.x, q1.x), y1, std::max(q0.y, q1.y)};
        }
        bool aAlongZ() const { return aDir.y > 0.5f || aDir.y < -0.5f; }
        glm::vec3 towardStreet() const { return {-aDir.x, 0.0f, -aDir.y}; }
        glm::vec3 alongB() const { return {bDir.x, 0.0f, bDir.y}; }
    };
    struct HouseSpec {
        float b0, b1;          // house extent along b
        float front;           // 'a' of the porch front
        float depth;           // total depth incl. porch
        glm::vec4 wall;
        uint32_t flags;
        uint32_t roof;         // 0 = palette
    };
    struct HouseInfo {
        float frontA = 2.0f;   // 'a' of the front-most part of the house (steps)
        float rearA = 20.0f;   // 'a' of the back wall
        float walkB = 6.0f;    // 'b' of the front walk / gate
    };
    enum FenceStyle { FENCE_PICKET = 0, FENCE_IRON = 1, FENCE_PRIVACY = 2, FENCE_CHAIN = 3 };
    // A cell edge's street treatment: grass strip and sidewalk widths. 'skip' > 0 when the street's
    // curb lies that far outside the cell, so only the rest of its band falls inside.
    struct Edge { float strip, walk, skip = 0.0f; };

    // Geometry + collider helpers
    void solid(const glm::vec3& mn, const glm::vec3& mx, const glm::vec4& color, int mat, uint32_t flags = COL_SOLID);
    void visual(const glm::vec3& mn, const glm::vec3& mx, const glm::vec4& color, int mat);
    void collider(const glm::vec3& mn, const glm::vec3& mx, const glm::vec3& color, uint32_t flags);
    void lotSolid(const Lot& l, float a0, float a1, float y0, float y1, float b0, float b1, const glm::vec4& c, int mat,
                  uint32_t flags = COL_SOLID);
    void lotVisual(const Lot& l, float a0, float a1, float y0, float y1, float b0, float b1, const glm::vec4& c, int mat);
    void lotRoof(const Lot& l, float a0, float a1, float y, float b0, float b1, float ridgeH, bool ridgeAlongA,
                 bool hip, const glm::vec4& roof, const glm::vec4& gable, float colliderH);
    void slab(float x0, float x1, float z0, float z1, const glm::vec4& c, int mat);
    void blockGround(float x0, float x1, float z0, float z1, Edge w, Edge e, Edge n, Edge s);
    void zone(const glm::vec3& mn, const glm::vec3& mx, ZoneType t, const glm::vec3& color);
    // Square-section beam a->b (instanced when the material allows).
    void beam(const glm::vec3& a, const glm::vec3& b, float thickness, const glm::vec4& color, int mat);
    void detailText(const glm::vec3& origin, const glm::vec3& right, const glm::vec3& down, float px,
                    const std::string& str, const glm::vec4& color, int mat);

    // ---- Instancing --------------------------------------------------------
    // Boxes in materials whose patterns come from world position (not UVs) are drawn
    // as instances of a white unit cube, tinted to their colour.
    static bool instanceable(int mat);
    int boxProto(int mat);
    void addInstance(int proto, const glm::mat4& model, const glm::vec4& tint, bool detail);
    // Build a prototype mesh at the origin (helpers emit plain geometry, no colliders).
    int makeProto(const std::function<void()>& build);
    // Run a builder for its colliders only (geometry is discarded).
    void collidersOnly(const std::function<void()>& build);
    void buildOakGeometry(Rng& rng);
    void buildCrapeGeometry(Rng& rng);
    void buildBushGeometry(bool azalea, Rng& rng);
    void buildFlamingoGeometry();
    void buildCarGeometry(const glm::vec3& center, bool facingSouth, const glm::vec4& color, int type);
    void finalizeScene();

    // ---- Spatial grid ------------------------------------------------------
    struct Grid {
        glm::vec2 origin{0.0f};
        int nx = 0, nz = 0;
        std::vector<std::vector<uint32_t>> cells;
    };
    template <class Item> void buildGrid(Grid& g, const std::vector<Item>& items);
    // Call f(index) once for every item whose cells overlap [mn, mx] (xz).
    template <class F> void forEachIn(const Grid& g, std::vector<uint32_t>& stamps, glm::vec2 mn, glm::vec2 mx, F f) const;

    void buildGround();       // streets, curbs, sidewalks and yards for the whole neighbourhood
    void buildParcels(Rng& rng);
    // The rest of Spanish Town, from OpenStreetMap (neighborhood.cpp).
    void buildNeighborhood();
    void buildOsmHouse(const OsmBuilding& b, int index, Rng& rng, const OsmOverride* ov);
    void buildOutbuilding(const OsmBuilding& b, Rng& rng);
    void buildCivicBlock(const OsmBuilding& b, Rng& rng, const OsmOverride* ov = nullptr);
    void buildPavilion(const OsmBuilding& b);
    void buildFrontExtras(const Lot& lot, const HouseInfo& info, const HouseSpec& h, uint32_t extras, Rng& rng);
    void buildWalkLanes();
    void buildPoleLine(float x, const std::vector<float>& zs, const std::vector<float>& lampZs = {}, bool eastWest = false,
                       glm::vec3 lampDir = glm::vec3(1, 0, 0));
    void buildCobraHead(const glm::vec3& poleBase, glm::vec3 dir = glm::vec3(1, 0, 0));   // street light on a pole, arm toward dir
    void buildStreetLight(const glm::vec3& base, glm::vec3 dir);   // galvanised pole with a cobra head
    void buildStreetLamps();   // street lights down every street that hasn't got its own
    void buildLampPost(const glm::vec3& base);        // ornamental park lamp post
    void buildSeventhStreet();
    void buildFifthStreet();                          // N 5th from Street View (neighborhood.cpp)
    void buildCapitolView();
    void buildParkingDeck(const OsmBuilding& b);
    void buildSpanishTownRdWest();                    // Spanish Town Rd, N 3rd to N 5th (west_end.cpp)
    void buildSpanishTownRdMid();                     // Spanish Town Rd, N 5th to N 7th (west_end.cpp)
    void buildMansardApts(const OsmBuilding& b);
    void buildCarportOffice(const OsmBuilding& b);
    void buildShutterApts(const OsmBuilding& b);
    void buildSpanishTownRdEast();                    // Spanish Town Rd, N 7th to N 9th (west_end.cpp)
    void buildCapitolGrocery(const OsmBuilding& b);   // the corner store at N 7th (grocery.cpp)
    // See-through window glass: drawn each frame in the alpha-blended pass; the collider keeps the cat out.
    void glassPane(const glm::vec3& mn, const glm::vec3& mx, bool collide = true);
    void buildScreenPorchHouse(const OsmBuilding& b); // 740 and its screened porch
    void buildLoggiaHouse(const OsmBuilding& b);      // 749
    void buildGarageHouse(const OsmBuilding& b);      // 825
    void buildPalm(const glm::vec3& base, float trunkH, float frondLen, int fronds, float width);
    void buildTrafficSignal(const glm::vec3& base, float armLen);
    void buildBanana(const glm::vec3& base, float scale);   // banana plant (no collider; the cat hides in it)
    void buildMagnolia(const glm::vec3& base, float scale);  // southern magnolia: dense, dark, glossy
    void buildConifer(const glm::vec3& base, float h);       // little juniper / Christmas-tree shape
    void buildWreathLamp(const glm::vec3& base, const glm::vec3& facing);   // park lamp, holiday wreath and red bow
    void buildBench(const glm::vec3& center, const glm::vec3& facing);
    void buildTrashCan(const glm::vec3& base);
    void buildCarAcross(const glm::vec3& center, bool facingEast, const glm::vec4& color, int type);
    // Run a builder for its random draws only: everything it adds is thrown away.
    void discardBuild(const std::function<void()>& build);
    void buildOsmStreetDressing(Rng& rng);
    void buildOsmAreas(Rng& rng);
    Lot makeLot(const Parcel& p, float lotStart, float lotEnd) const;
    HouseInfo buildShotgun(const Lot& lot, const HouseSpec& h, Rng& rng, bool camelback);
    HouseInfo buildBungalow(const Lot& lot, const HouseSpec& h, Rng& rng);
    HouseInfo buildTwoStory(const Lot& lot, const HouseSpec& h, Rng& rng);
    HouseInfo buildApartment(const Lot& lot, const HouseSpec& h, Rng& rng);
    HouseInfo buildCottage(const Lot& lot, const HouseSpec& h, Rng& rng);
    HouseInfo buildCornerStore(const Lot& lot, const HouseSpec& h, Rng& rng);
    HouseInfo buildRaised(const Lot& lot, const HouseSpec& h, Rng& rng);
    void buildAwnings(const Lot& lot, float a, float y, float b0, float b1);
    void buildVacant(const Lot& lot, Rng& rng);
    void buildPorchProps(const Lot& lot, float porchA0, float floorY, float b, Rng& rng);
    void buildPorchRailing(const Lot& lot, float a, float b0, float b1, float floorY, const glm::vec4& trim);
    void buildSteps(const Lot& lot, float aFront, float b, float floorY, float halfWidth = 0.6f);
    void buildFence(glm::vec3 a, glm::vec3 b, float h, int style, const glm::vec4& color);
    void buildLiveOak(const glm::vec3& base, float scale, Rng& rng);
    void buildCrapeMyrtle(const glm::vec3& base, Rng& rng);
    void buildBush(const glm::vec3& base, float radius, bool azalea, Rng& rng);
    void buildTallGrass(float x0, float z0, float x1, float z1, float baseY, float density, Rng& rng);
    void buildCar(const glm::vec3& center, bool facingSouth, const glm::vec4& color, int type);
    void buildFlamingo(const glm::vec3& base, float yaw, float scale);
    void buildCornerSign(const glm::vec3& base, const glm::vec3& facing, const std::string& street1,
                         const std::string& street2, bool stop, const glm::vec3& oneWay);
    void buildSign(const glm::vec3& center, const glm::vec3& normal, float w, float h,
                   const std::vector<std::string>& lines, const glm::vec4& board, const glm::vec4& ink);
    void buildUtilityPoles();
    void buildStreetTrees(Rng& rng);
    void buildCars(Rng& rng);
    void buildBackdrop(Rng& rng);
    void buildInterstate(Rng& rng);
    void buildBoundaries();
    void addDogs(Rng& rng);  // place dogs on porches
    // The Capitol grounds and the south shore of Capitol Lake (capitol.cpp).
    void buildCapitolGrounds();
    void buildCapitol();
    void buildCapitolStatue(const glm::vec3& base, float yaw);
    void buildPowderMagazine(const CapBuilding& b);
    void buildGroundsBuilding(const CapBuilding& b);
    void buildRibbon(const CapPath& p, float y, float halfWidth, const glm::vec4& color, int mat);

    MeshBuilder mesh_;
    MeshBuilder glass_;   // transparent window panes (see glassPane)
    std::vector<MeshBuilder> protoMeshes_;
    std::vector<SceneInstance> instances_;
    StaticScene scene_;
    bool buildingProto_ = false, collidersOnly_ = false;
    bool colSwap_ = false;      // collider(): mirror x and z about colPivot_ (cars parked across a street)
    glm::vec2 colPivot_{0.0f};
    int boxProtos_[32];
    std::vector<int> oakProtos_, crapeProtos_, bushProtos_[2];
    int flamingoProto_ = -1, carProtos_[3] = {-1, -1, -1};
    Grid boxGrid_, zoneGrid_;
    mutable std::vector<uint32_t> boxStamp_, zoneStamp_;
    mutable uint32_t stamp_ = 0;
    std::vector<Box> boxes_;
    std::vector<glm::vec3> lamps_;
    std::vector<WalkLane> walkLanes_;
    std::vector<Dog> dogs_;  // NPC dogs
    std::vector<Zone> zones_;
    std::vector<Door> doors_;
    glm::vec3 spawn_{5.75f, mapdim::kCurbTop, 7.5f};    // east sidewalk at the flamingo house, by Spanish Town Rd
    float spawnYaw_ = 0.0f;                            // facing south (+z)
};

} // namespace catops
