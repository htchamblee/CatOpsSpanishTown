// world.cpp - North 8th Street, Spanish Town, from Spanish Town Rd to North St.
//
// The layout is hand-traced from map / satellite / Street View imagery (see the
// note in world.h). Every house is placeholder geometry made of boxes, roofs and
// cylinders; each solid piece also registers an axis-aligned collider so the cat
// can bump into it, stand on it, hide under it, or match its colour for camo.
#include "world.h"
#include "text.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace catops {

using namespace mapdim;

namespace {
const float PI = 3.14159265f;
const glm::vec3 UP(0, 1, 0);
const float L = kBlockLength;

const uint32_t kRoofPalette[] = {0x4A4B50, 0x3D6B55, 0x5A4A42, 0xA3A8AE, 0x55595F};
const uint32_t kShutterPalette[] = {0x2E4A3A, 0x1F2A36, 0x6B2B3A, 0xF3F1E7, 0x3B5C7A};
const uint32_t kCarPalette[] = {0x8FA3A0, 0xC9CDD2, 0x2E2E30, 0xD9D4C7, 0x9E2B25, 0x2F4F7F, 0x6F8F6A, 0x7B8A93};

const glm::vec4 kTrim = hexColor(0xF4F2EA);
const glm::vec4 kGlass = hexColor(0x2B3A4A);
const glm::vec4 kConcrete = hexColor(0xB5B2AA);
const glm::vec4 kAsphalt = hexColor(0x3A3B3E);
const glm::vec4 kGrass = hexColor(0x5E8C3A);
const glm::vec4 kBrick = hexColor(0x9A4A3A);
const glm::vec4 kBark = hexColor(0x4F4034);
const glm::vec4 kFenceWood = hexColor(0x8A6A4A);
const glm::vec4 kPorchWood = hexColor(0x9B8468);
const glm::vec4 kLeaf = hexColor(0x2F5A2A);
const glm::vec4 kMoss = hexColor(0x9AA38A);

template <size_t N>
glm::vec4 pick(Rng& r, const uint32_t (&arr)[N]) { return hexColor(arr[size_t(r.irange(0, int(N) - 1))]); }

glm::vec4 jitter(const glm::vec4& c, Rng& r, float amt) {
    float k = 1.0f + r.range(-amt, amt);
    return glm::vec4(glm::clamp(glm::vec3(c) * k, 0.0f, 1.0f), c.a);
}

// Instanced plants pick their variant and yaw from a hash of where they stand, not
// from the layout stream, so adding or changing prototypes never reshuffles the map.
uint32_t posHash(const glm::vec3& p, uint32_t salt) {
    uint32_t h = salt * 0x9E3779B9u;
    for (float f : {p.x, p.y, p.z}) {
        uint32_t u = uint32_t(int32_t(std::lround(f * 100.0f)));
        h ^= u + 0x7F4A7C15u + (h << 6) + (h >> 2);
        h *= 0x85EBCA6Bu;
        h ^= h >> 13;
    }
    return h;
}
float hash01(uint32_t h) { return float(h >> 8) * (1.0f / 16777216.0f); }

// The layout stream (fences, porch sides, roof colours, which yards get trees...)
// was tuned against Street View while each tree and bush still drew its geometry
// from it. The instanced versions burn exactly the draws the old geometry made so
// every later random choice in the map stays where it was.
void burnOakDraws(Rng& rng) {
    for (int i = 0; i < 5; ++i) {
        for (int k = 0; k < 4 + 4 * 4; ++k) rng.range(0.0f, 1.0f);   // limb shape + moss strands
        if (rng.chance(0.35f)) rng.irange(0, 2);                     // Mardi Gras beads colour
    }
    for (int i = 0; i < 10 * 5; ++i) rng.range(0.0f, 1.0f);         // canopy clumps
}
void burnDraws(Rng& rng, int n) { for (int i = 0; i < n; ++i) rng.range(0.0f, 1.0f); }

bool circleRect(const glm::vec2& c, float r, const glm::vec2& mn, const glm::vec2& mx) {
    glm::vec2 q = glm::clamp(c, mn, mx);
    glm::vec2 d = c - q;
    return glm::dot(d, d) <= r * r;
}

// ============================================================================
// PARCELS, north to south.
//   s0/s1  : extent along the street (z for 8th / 9th / Bungalow Ln, x for cross streets)
//   near   : distance from that street's centreline to the front of the house/porch
//   depth  : footprint depth including the porch
// Footprints are in map metres (scaled by kMapScale at build time). Kinds, colours,
// fences and details come from the Street View walk; each 8th St house was matched to
// its footprint using the camera's GPS position and heading. Labels are street numbers
// where known, otherwise ids (W-xx west of 8th, E-xx east, N9-xx facing 9th, BL-x Bungalow Ln).
// ============================================================================
const Parcel kParcels[] = {
    // ---- West side of N 8th (odd numbers), backing onto Bungalow Ln ----
    {Street::EighthWest, 7.0f, 15.4f, 8.0f, 13.4f, HouseKind::Bungalow, 0xEDE6D3, "W-01", PF_HIP | PF_PIERS},          // cream, raised, at the STR corner
    {Street::EighthWest, 16.6f, 26.4f, 9.8f, 11.4f, HouseKind::TwoStory, 0xAFCBE0, "W-02", PF_HIP},                    // light-blue two-storey with porch
    {Street::EighthWest, 30.8f, 39.0f, 7.6f, 11.0f, HouseKind::Shotgun, 0x8FB98A, "721", PF_IRON},                     // green, iron-railed porch, under the big oak
    {Street::EighthWest, 40.4f, 48.6f, 7.8f, 15.4f, HouseKind::Bungalow, 0xAFCFE3, "W-04", PF_FRONTGABLE},             // small light-blue bungalow
    {Street::EighthWest, 49.4f, 55.4f, 9.8f, 18.0f, HouseKind::Bungalow, 0x6B6250, "W-05", PF_FRONTGABLE},             // dark Craftsman, brick pillars (dog)
    {Street::EighthWest, 56.4f, 63.4f, 8.6f, 18.2f, HouseKind::Bungalow, 0xF2F0E8, "701", 0},                          // white bungalow by the ONE WAY sign
    {Street::EighthWest, 64.0f, 72.6f, 8.0f, 11.8f, HouseKind::TwoStory, 0xA8372E, "W-07", 0},                         // the red two-storey with balconies
    {Street::EighthWest, 74.2f, 80.2f, 8.0f, 17.6f, HouseKind::Bungalow, 0x7E8C7A, "W-08", PF_FRONTGABLE},             // grey-green, red trim, oval gable window (dog)
    {Street::EighthWest, 80.8f, 86.4f, 8.0f, 16.4f, HouseKind::Shotgun, 0xF2D570, "W-09", PF_WOODFENCE},               // yellow, wooden fence
    {Street::EighthWest, 87.0f, 94.2f, 8.0f, 14.0f, HouseKind::Bungalow, 0xDCE9EF, "W-10", PF_HIP | PF_AWNINGS},       // pale blue, white awnings
    {Street::EighthWest, 100.2f, 106.4f, 8.0f, 14.6f, HouseKind::Shotgun, 0xD9D0BC, "W-11", PF_PIERS},                 // beige shotgun
    {Street::EighthWest, 107.0f, 111.8f, 8.6f, 12.4f, HouseKind::Shotgun, 0x8E9499, "W-12", PF_AWNINGS},               // grey, striped awnings
    {Street::EighthWest, 112.6f, 121.0f, 8.0f, 13.8f, HouseKind::TwoStory, 0xE9A9A0, "645", 0},                        // pink two-storey
    {Street::EighthWest, 123.4f, 132.0f, 8.0f, 13.0f, HouseKind::Bungalow, 0xF4F2EA, "633", PF_FRONTGABLE},            // white Craftsman, tapered columns
    {Street::EighthWest, 133.0f, 137.6f, 8.6f, 11.6f, HouseKind::Shotgun, 0xEDE3C8, "W-15", PF_PICKET},                // cream, picket fence
    {Street::EighthWest, 139.0f, 145.6f, 8.0f, 20.0f, HouseKind::Shotgun, 0x9CC3D5, "623", PF_PICKET},                 // light blue, gable vent, picket fence
    {Street::EighthWest, 146.0f, 152.6f, 8.0f, 12.8f, HouseKind::Bungalow, 0x3F5F8F, "621", 0},                        // deep-blue Craftsman, white trim

    // ---- Rear cottages facing Bungalow Ln ----
    {Street::LaneEast, 7.6f, 16.0f, 3.6f, 7.0f, HouseKind::Cottage, 0xD9D2C4, "BL-1", 0},
    {Street::LaneEast, 18.8f, 27.4f, 3.6f, 5.6f, HouseKind::Cottage, 0xF2E3B3, "712A", 0},
    {Street::LaneEast, 64.6f, 74.6f, 4.4f, 10.0f, HouseKind::Cottage, 0xB7C9D6, "BL-3", 0},
    {Street::LaneEast, 88.4f, 97.6f, 4.6f, 7.2f, HouseKind::Cottage, 0xEED6A8, "664", 0},
    {Street::LaneEast, 111.0f, 124.6f, 3.8f, 8.0f, HouseKind::Cottage, 0xC7A7C9, "634", 0},

    // ---- East side of N 8th (even numbers), backing onto the N 9th lots ----
    {Street::EighthEast, 6.8f, 12.6f, 7.6f, 14.0f, HouseKind::Bungalow, 0x4F5B6B, "747", PF_FRONTGABLE | PF_FLAMINGOS},  // grey-blue corner Craftsman + flamingo flock
    {Street::EighthEast, 13.6f, 26.6f, 9.0f, 12.0f, HouseKind::Apartment, 0x9A4A3A, "742", 0},                          // brick apartments, arched entry
    {Street::EighthEast, 33.0f, 38.4f, 9.6f, 17.0f, HouseKind::Bungalow, 0xC9B48A, "720", PF_RAISED | PF_HIP, 0x3E4348},  // raised over a garage
    {Street::EighthEast, 39.0f, 45.6f, 10.4f, 16.0f, HouseKind::Bungalow, 0xB7AE86, "716", PF_SKIRT | PF_DORMER, 0x9A4A32},     // dormered Craftsman, terracotta roof
    {Street::EighthEast, 46.2f, 52.8f, 10.0f, 13.0f, HouseKind::Bungalow, 0xBFE0D2, "E-04", PF_HIP},                    // mint bungalow
    {Street::EighthEast, 53.4f, 60.0f, 12.6f, 8.0f, HouseKind::Bungalow, 0xC6DDE0, "E-05", PF_FRONTGABLE},              // pale green, front gable
    {Street::EighthEast, 63.4f, 73.0f, 12.8f, 16.6f, HouseKind::Apartment, 0x8E5A44, "E-06", 0},                        // second brick apartment block
    {Street::EighthEast, 73.8f, 83.4f, 10.0f, 14.0f, HouseKind::Bungalow, 0x4D5866, "660", PF_FRONTGABLE | PF_MARKER, 0xB8BCC0},  // metal roof, historic marker
    {Street::EighthEast, 85.4f, 95.4f, 10.2f, 15.0f, HouseKind::Bungalow, 0xF4F2EA, "658", 0},                          // white Craftsman
    {Street::EighthEast, 97.4f, 106.4f, 9.8f, 20.0f, HouseKind::Shotgun, 0x7D8FA3, "E-09", 0},                          // blue-grey shotgun
    {Street::EighthEast, 108.6f, 120.0f, 11.6f, 20.0f, HouseKind::Bungalow, 0x7A4A3A, "642", PF_PICKET},                // red-brown Craftsman, chimney
    {Street::EighthEast, 121.0f, 127.8f, 10.5f, 9.0f, HouseKind::Bungalow, 0x8A7F72, "630", PF_PICKET},                 // brown-grey, picket fence
    {Street::EighthEast, 133.0f, 145.0f, 7.0f, 0.0f, HouseKind::Vacant, 0, "624", PF_MALL_SIGN | PF_CHAINLINK},         // vacant lot, FOR SALE

    // ---- West side of N 9th (faces east) ----
    {Street::NinthWest, 24.0f, 31.4f, 7.8f, 13.0f, HouseKind::Shotgun, 0x7F95A8, "N9-1", 0},
    {Street::NinthWest, 33.6f, 41.0f, 7.8f, 10.0f, HouseKind::Bungalow, 0xF2F0E8, "N9-2", 0},
    {Street::NinthWest, 42.6f, 51.4f, 7.6f, 13.0f, HouseKind::Bungalow, 0x8B98AE, "N9-3", PF_HIP},
    {Street::NinthWest, 54.2f, 61.4f, 8.2f, 15.6f, HouseKind::Shotgun, 0xC98A6A, "709", 0},
    {Street::NinthWest, 66.6f, 73.8f, 7.6f, 12.4f, HouseKind::Shotgun, 0x9AD9B4, "677", 0},
    {Street::NinthWest, 75.4f, 83.0f, 7.6f, 15.4f, HouseKind::Bungalow, 0xF6DF77, "N9-6", 0},
    {Street::NinthWest, 87.0f, 94.2f, 7.6f, 14.0f, HouseKind::Shotgun, 0xEDEBE1, "N9-7", 0},
    {Street::NinthWest, 98.6f, 108.4f, 7.6f, 13.0f, HouseKind::Bungalow, 0xEE8CAE, "N9-8", 0},
    {Street::NinthWest, 110.4f, 117.0f, 7.6f, 11.8f, HouseKind::Shotgun, 0x4FADB3, "635", 0},
    {Street::NinthWest, 129.8f, 141.0f, 7.6f, 16.6f, HouseKind::Bungalow, 0xEDEBE1, "N9-10", PF_HIP},
    {Street::NinthWest, 141.6f, 147.6f, 13.0f, 6.0f, HouseKind::Cottage, 0xD9D2C4, "N9-11", 0},

    // ---- South side of Spanish Town Rd (faces north) ----
    {Street::SpanishTownRdSouth, -37.0f, -30.0f, 7.0f, 9.0f, HouseKind::Cottage, 0xE9D7A6, "764", 0},
    {Street::SpanishTownRdSouth, 23.4f, 31.4f, 7.0f, 11.0f, HouseKind::Bungalow, 0x7F95A8, "818", 0},
    {Street::SpanishTownRdSouth, 39.4f, 55.0f, 7.0f, 10.0f, HouseKind::Bungalow, 0x6B7178, "STR-2", PF_HIP},

    // ---- North side of North St (faces south) ----
    {Street::NorthStNorth, -36.2f, -30.8f, 8.0f, 19.0f, HouseKind::Shotgun, 0xF3EFE4, "NS-1", 0},
    {Street::NorthStNorth, -27.6f, -20.6f, 8.0f, 18.6f, HouseKind::Shotgun, 0xE6CFE0, "NS-2", 0},
    {Street::NorthStNorth, -17.2f, -7.4f, 8.0f, 12.0f, HouseKind::TwoStory, 0xEDE6D3, "600", PF_IRON},   // cream two-storey, iron fence (NW corner)
    {Street::NorthStNorth, 7.5f, 15.0f, 8.0f, 19.0f, HouseKind::CornerStore, 0xE9DFC6, "801", 0, 0x5A4A42},  // clapboard on brick, red trim
    {Street::NorthStNorth, 16.4f, 25.0f, 9.0f, 14.0f, HouseKind::Cottage, 0xD9C08A, "STUDIO", PF_STUDIO},
    {Street::NorthStNorth, 28.8f, 34.6f, 9.0f, 19.0f, HouseKind::Shotgun, 0xF4F2EA, "821", 0},
    {Street::NorthStNorth, 38.2f, 48.8f, 11.0f, 12.0f, HouseKind::Bungalow, 0x8B98AE, "831", 0},
};

float propDist(Street s) {
    switch (s) {
    case Street::EighthWest:
    case Street::EighthEast:
    case Street::NinthWest: return kPropLine;
    case Street::LaneEast: return kLaneProp;
    case Street::SpanishTownRdSouth: return kLotsStartZ;
    case Street::NorthStNorth: return L - kLotsEndZ;
    }
    return kPropLine;
}
bool alongZ(Street s) { return s != Street::SpanishTownRdSouth && s != Street::NorthStNorth; }
} // namespace

// ============================================================================
// Helpers
// ============================================================================
void World::collider(const glm::vec3& mn, const glm::vec3& mx, const glm::vec3& color, uint32_t flags) {
    if (buildingProto_) return;
    boxes_.push_back({glm::min(mn, mx), glm::max(mn, mx), color, flags});
}
void World::visual(const glm::vec3& mn, const glm::vec3& mx, const glm::vec4& color, int mat) {
    if (collidersOnly_) return;
    if (buildingProto_ || !instanceable(mat)) { mesh_.aabb(mn, mx, color, mat); return; }
    glm::vec3 lo = glm::min(mn, mx), hi = glm::max(mn, mx), size = glm::max(hi - lo, glm::vec3(1e-4f));
    glm::mat4 m = glm::scale(glm::translate(glm::mat4(1.0f), (lo + hi) * 0.5f), size);
    addInstance(boxProto(mat), m, glm::vec4(glm::vec3(color), 1.0f), std::max({size.x, size.y, size.z}) < 1.2f);
}
void World::solid(const glm::vec3& mn, const glm::vec3& mx, const glm::vec4& color, int mat, uint32_t flags) {
    visual(mn, mx, color, mat);
    collider(mn, mx, glm::vec3(color), flags);
}
void World::lotSolid(const Lot& l, float a0, float a1, float y0, float y1, float b0, float b1, const glm::vec4& c,
                     int mat, uint32_t flags) {
    glm::vec3 mn, mx;
    l.box(a0, a1, y0, y1, b0, b1, mn, mx);
    solid(mn, mx, c, mat, flags);
}
void World::lotVisual(const Lot& l, float a0, float a1, float y0, float y1, float b0, float b1, const glm::vec4& c,
                      int mat) {
    glm::vec3 mn, mx;
    l.box(a0, a1, y0, y1, b0, b1, mn, mx);
    visual(mn, mx, c, mat);
}
void World::lotRoof(const Lot& l, float a0, float a1, float y, float b0, float b1, float ridgeH, bool ridgeAlongA,
                    bool hip, const glm::vec4& roof, const glm::vec4& gable, float colliderH) {
    glm::vec3 mn, mx;
    l.box(a0, a1, y, y, b0, b1, mn, mx);
    if (hip) mesh_.hipRoof(mn, mx, ridgeH, roof);
    else mesh_.gableRoof(mn, mx, ridgeH, ridgeAlongA ? l.aAlongZ() : !l.aAlongZ(), roof, gable, MAT_SIDING);
    if (colliderH > 0.0f) collider(mn, mx + glm::vec3(0, colliderH, 0), glm::vec3(roof), COL_SOLID);
}
void World::slab(float x0, float x1, float z0, float z1, const glm::vec4& c, int mat) {
    if (std::fabs(x1 - x0) < 1e-3f || std::fabs(z1 - z0) < 1e-3f) return;
    solid({std::min(x0, x1), 0.0f, std::min(z0, z1)}, {std::max(x0, x1), kCurbTop, std::max(z0, z1)}, c, mat);
}
void World::zone(const glm::vec3& mn, const glm::vec3& mx, ZoneType t, const glm::vec3& color) {
    if (buildingProto_ || collidersOnly_) return;
    zones_.push_back({glm::min(mn, mx), glm::max(mn, mx), t, color});
}

// Small sign lettering is only drawn near the camera.
void World::detailText(const glm::vec3& origin, const glm::vec3& right, const glm::vec3& down, float px,
                       const std::string& str, const glm::vec4& color, int mat) {
    mesh_.layer = 1;
    drawText(mesh_, origin, right, down, px, str, color, mat);
    mesh_.layer = 0;
}

void World::beam(const glm::vec3& a, const glm::vec3& b, float t, const glm::vec4& color, int mat) {
    if (collidersOnly_) return;
    if (buildingProto_ || !instanceable(mat)) { mesh_.beam(a, b, t, color, mat); return; }
    float len;
    glm::mat4 m = frameAlong(a, b, &len);
    if (len < 1e-5f) return;
    m = glm::scale(glm::translate(m, glm::vec3(0, len * 0.5f, 0)), glm::vec3(t, len, t));
    addInstance(boxProto(mat), m, glm::vec4(glm::vec3(color), 1.0f), std::max(t, len) < 1.2f);
}

// Materials whose procedural pattern comes from world position (or none at all), so a
// stretched unit cube looks identical to a real box.
bool World::instanceable(int mat) {
    switch (mat) {
    case MAT_FLAT: case MAT_GRASS: case MAT_ASPHALT: case MAT_CONCRETE: case MAT_LEAVES:
    case MAT_UNLIT: case MAT_GLASS: case MAT_PAINT: case MAT_DIRT: case MAT_METAL: return true;
    default: return false;
    }
}

int World::boxProto(int mat) {
    if (boxProtos_[mat] < 0)
        boxProtos_[mat] = makeProto([&] { mesh_.box(glm::mat4(1.0f), glm::vec3(0.5f), glm::vec4(1.0f), mat); });
    return boxProtos_[mat];
}

void World::addInstance(int proto, const glm::mat4& model, const glm::vec4& tint, bool detail) {
    if (collidersOnly_) return;
    instances_.push_back({proto, model, tint, detail});
}

int World::makeProto(const std::function<void()>& build) {
    MeshBuilder saved;
    std::swap(saved, mesh_);
    const bool was = buildingProto_;
    buildingProto_ = true;
    build();
    buildingProto_ = was;
    protoMeshes_.push_back(std::move(mesh_));
    mesh_ = std::move(saved);
    return int(protoMeshes_.size()) - 1;
}

void World::collidersOnly(const std::function<void()>& build) {
    MeshBuilder saved;
    std::swap(saved, mesh_);
    collidersOnly_ = true;
    build();
    collidersOnly_ = false;
    mesh_ = std::move(saved);   // anything emitted was scratch
}

// A raised city block between curb lines x0..x1 / z0..z1. Each edge gets an
// optional grass strip (with a concrete curb) and sidewalk; corners are paved.
void World::blockGround(float x0, float x1, float z0, float z1, Edge w, Edge e, Edge n, Edge s) {
    const float W = w.strip + w.walk, E = e.strip + e.walk, N = n.strip + n.walk, S = s.strip + s.walk;
    const float curb = 0.15f;
    slab(x0, x0 + W, z0, z0 + N, kConcrete, MAT_CONCRETE);
    slab(x1 - E, x1, z0, z0 + N, kConcrete, MAT_CONCRETE);
    slab(x0, x0 + W, z1 - S, z1, kConcrete, MAT_CONCRETE);
    slab(x1 - E, x1, z1 - S, z1, kConcrete, MAT_CONCRETE);
    auto edgeX = [&](float outer, float dir, const Edge& ed, float za, float zb) {   // west / east edges
        if (ed.strip > 0.0f) {
            slab(outer, outer + dir * curb, za, zb, kConcrete, MAT_CONCRETE);
            slab(outer + dir * curb, outer + dir * ed.strip, za, zb, kGrass, MAT_GRASS);
        }
        slab(outer + dir * ed.strip, outer + dir * (ed.strip + ed.walk), za, zb, kConcrete, MAT_CONCRETE);
    };
    auto edgeZ = [&](float outer, float dir, const Edge& ed, float xa, float xb) {   // north / south edges
        if (ed.strip > 0.0f) {
            slab(xa, xb, outer, outer + dir * curb, kConcrete, MAT_CONCRETE);
            slab(xa, xb, outer + dir * curb, outer + dir * ed.strip, kGrass, MAT_GRASS);
        }
        slab(xa, xb, outer + dir * ed.strip, outer + dir * (ed.strip + ed.walk), kConcrete, MAT_CONCRETE);
    };
    edgeX(x0, 1.0f, w, z0 + N, z1 - S);
    edgeX(x1, -1.0f, e, z0 + N, z1 - S);
    edgeZ(z0, 1.0f, n, x0 + W, x1 - E);
    edgeZ(z1, -1.0f, s, x0 + W, x1 - E);
    slab(x0 + W, x1 - E, z0 + N, z1 - S, kGrass, MAT_GRASS);
}

// ============================================================================
// Top level
// ============================================================================
void World::build() {
    mesh_.clear();
    boxes_.clear();
    zones_.clear();
    doors_.clear();
    dogs_.clear();
    protoMeshes_.clear();
    instances_.clear();
    std::fill(std::begin(boxProtos_), std::end(boxProtos_), -1);
    oakProtos_.clear();
    crapeProtos_.clear();
    bushProtos_[0].clear();
    bushProtos_[1].clear();
    flamingoProto_ = -1;
    std::fill(std::begin(carProtos_), std::end(carProtos_), -1);
    Rng rng(1805); // fixed seed: props and colour details are identical every run

    buildGround();
    buildParcels(rng);
    buildStreetTrees(rng);
    buildUtilityPoles();
    buildCars(rng);

    // Corner signage as seen in Street View: Spanish Town's red street-name blades,
    // a stop sign for northbound 8th at Spanish Town Rd, ONE WAY signs.
    buildCornerSign({4.6f, kCurbTop, kSTRHalf + 1.6f}, {0, 0, 1}, "N. EIGHTH", "SPANISH TOWN RD", true, {1, 0, 0});
    buildCornerSign({4.6f, kCurbTop, L - kNorthStHalf - 1.6f}, {0, 0, -1}, "N. EIGHTH", "NORTH ST", false, {0, 0, -1});
    buildCornerSign({kNinthX - 4.6f, kCurbTop, kSTRHalf + 1.6f}, {0, 0, 1}, "N. NINTH", "SPANISH TOWN RD", false, {0, 0, 1});
    buildCornerSign({kNinthX - 4.6f, kCurbTop, L - kNorthStHalf - 1.6f}, {0, 0, -1}, "N. NINTH", "NORTH ST", true, {0, 0, 0});
    buildCornerSign({kLaneX + kLaneHalf + 0.6f, kCurbTop, kSTRHalf + 1.6f}, {0, 0, 1}, "BUNGALOW LN", "SPANISH TOWN RD",
                    false, {0, 0, 0});

    buildBackdrop(rng);
    buildInterstate(rng);
    addDogs(rng);
    buildBoundaries();
    buildCapitol();
    finalizeScene();
}

// Build the spatial grids for queries and the GPU scene (chunks, indices, instances).
void World::finalizeScene() {
    buildGrid(boxGrid_, boxes_);
    buildGrid(zoneGrid_, zones_);
    boxStamp_.assign(boxes_.size(), 0);
    zoneStamp_.assign(zones_.size(), 0);
    stamp_ = 0;
    scene_ = buildStaticScene(mesh_, protoMeshes_, instances_, 32.0f);
    mesh_ = MeshBuilder();          // the CPU copy is no longer needed
    protoMeshes_.clear();
    instances_.clear();
}

template <class Item> void World::buildGrid(Grid& g, const std::vector<Item>& items) {
    glm::vec2 lo(1e30f), hi(-1e30f);
    for (const Item& it : items) {
        lo = glm::min(lo, glm::vec2(it.mn.x, it.mn.z));
        hi = glm::max(hi, glm::vec2(it.mx.x, it.mx.z));
    }
    if (items.empty()) { lo = hi = glm::vec2(0.0f); }
    // Huge boxes (ground beyond the map, invisible walls) would make the grid enormous;
    // clamp its extent and let edge cells catch everything outside.
    lo = glm::max(lo, glm::vec2(-300.0f, -300.0f));
    hi = glm::min(hi, glm::vec2(400.0f, kBlockLength + 300.0f));
    g.origin = lo;
    g.nx = std::max(1, int(std::ceil((hi.x - lo.x) / kGridCell)));
    g.nz = std::max(1, int(std::ceil((hi.y - lo.y) / kGridCell)));
    g.cells.assign(size_t(g.nx * g.nz), {});
    for (uint32_t i = 0; i < items.size(); ++i) {
        const Item& it = items[i];
        int x0 = std::clamp(int((it.mn.x - g.origin.x) / kGridCell), 0, g.nx - 1), x1 = std::clamp(int((it.mx.x - g.origin.x) / kGridCell), 0, g.nx - 1);
        int z0 = std::clamp(int((it.mn.z - g.origin.y) / kGridCell), 0, g.nz - 1), z1 = std::clamp(int((it.mx.z - g.origin.y) / kGridCell), 0, g.nz - 1);
        for (int z = z0; z <= z1; ++z)
            for (int x = x0; x <= x1; ++x) g.cells[size_t(z * g.nx + x)].push_back(i);
    }
}

template <class F> void World::forEachIn(const Grid& g, std::vector<uint32_t>& stamps, glm::vec2 mn, glm::vec2 mx, F f) const {
    if (g.cells.empty()) return;
    if (++stamp_ == 0) { std::fill(boxStamp_.begin(), boxStamp_.end(), 0u); std::fill(zoneStamp_.begin(), zoneStamp_.end(), 0u); stamp_ = 1; }
    int x0 = std::clamp(int(std::floor((mn.x - g.origin.x) / kGridCell)), 0, g.nx - 1), x1 = std::clamp(int(std::floor((mx.x - g.origin.x) / kGridCell)), 0, g.nx - 1);
    int z0 = std::clamp(int(std::floor((mn.y - g.origin.y) / kGridCell)), 0, g.nz - 1), z1 = std::clamp(int(std::floor((mx.y - g.origin.y) / kGridCell)), 0, g.nz - 1);
    for (int z = z0; z <= z1; ++z)
        for (int x = x0; x <= x1; ++x)
            for (uint32_t i : g.cells[size_t(z * g.nx + x)]) {
                if (stamps[i] == stamp_) continue;   // already visited via another cell
                stamps[i] = stamp_;
                f(i);
            }
}

// ============================================================================
// Ground: one asphalt plane at y = 0 (all streets), raised blocks on top.
// ============================================================================
void World::buildGround() {
    mesh_.groundRect(-200.0f, -110.0f, 260.0f, L + 110.0f, 0.0f, kAsphalt, MAT_ASPHALT);

    glm::vec4 yellow = hexColor(0xD8B33A), white = hexColor(0xE8E8E2);
    for (float off : {-0.13f, 0.03f}) mesh_.groundRect(-200.0f, L + off, kI110West, L + off + 0.1f, 0.006f, yellow, MAT_FLAT);
    for (float cx : {0.0f, kNinthX})   // crosswalks on 8th and 9th at both ends
        for (float x = -kRoadHalf + 0.5f; x < kRoadHalf - 0.4f; x += 0.8f) {
            mesh_.groundRect(cx + x, kSTRHalf + 0.5f, cx + x + 0.4f, kSTRHalf + 2.3f, 0.006f, white, MAT_FLAT);
            mesh_.groundRect(cx + x, L - kNorthStHalf - 2.3f, cx + x + 0.4f, L - kNorthStHalf - 0.5f, 0.006f, white, MAT_FLAT);
        }

    const Edge side{kStripW, kWalkW}, cross{kCrossStrip, kWalkW}, none{0.0f, 0.0f}, walkOnly{0.2f, kWalkW};
    const float laneW = kLaneX - kLaneHalf, laneE = kLaneX + kLaneHalf;
    // The two playable blocks.
    blockGround(laneE, -kRoadHalf, kSTRHalf, L - kNorthStHalf, none, side, cross, cross);                   // 8th <-> Bungalow Ln
    blockGround(kRoadHalf, kNinthX - kRoadHalf, kSTRHalf, L - kNorthStHalf, side, side, cross, cross);       // 8th <-> 9th
    // West of Bungalow Ln (Lucilla Ln runs west between kLucillaZ0 and kLucillaZ1).
    blockGround(-200.0f, laneW, kSTRHalf, kLucillaZ0, none, none, cross, walkOnly);
    blockGround(-200.0f, laneW, kLucillaZ1, L - kNorthStHalf, none, none, walkOnly, cross);
    // East of 9th: a wooded strip before I-110.
    for (auto zz : {glm::vec2(-110.0f, -kSTRHalf), glm::vec2(kSTRHalf, L - kNorthStHalf), glm::vec2(L + kNorthStHalf, L + 110.0f)})
        blockGround(kNinthX + kRoadHalf, kI110West, zz.x, zz.y, walkOnly, none, none, none);
    // Blocks across the cross streets.
    for (float zs : {-1.0f, 1.0f}) {
        float za = zs < 0 ? -110.0f : L + kNorthStHalf, zb = zs < 0 ? -kSTRHalf : L + 110.0f;
        Edge n = zs < 0 ? none : cross, s = zs < 0 ? cross : none;
        blockGround(-200.0f, -kRoadHalf, za, zb, none, side, n, s);
        blockGround(kRoadHalf, kNinthX - kRoadHalf, za, zb, side, side, n, s);
    }
    // Far side of I-110.
    blockGround(kI110East, 260.0f, -110.0f, L + 110.0f, walkOnly, none, none, none);
}

// ============================================================================
// Parcels
// ============================================================================
World::Lot World::makeLot(const Parcel& p, float lotStart, float lotEnd) const {
    Lot l;
    l.width = lotEnd - lotStart;
    l.label = p.label;
    switch (p.street) {
    case Street::EighthWest:
        l.origin = {-kPropLine, lotStart}; l.aDir = {-1, 0}; l.bDir = {0, 1};
        l.depth = (-kPropLine) - (kLaneX + kLaneHalf);
        break;
    case Street::EighthEast:
        l.origin = {kPropLine, lotStart}; l.aDir = {1, 0}; l.bDir = {0, 1};
        l.depth = kMidBlockX - kPropLine;
        break;
    case Street::NinthWest:
        l.origin = {kNinthX - kPropLine, lotStart}; l.aDir = {-1, 0}; l.bDir = {0, 1};
        l.depth = (kNinthX - kPropLine) - kMidBlockX;
        break;
    case Street::LaneEast:
        l.origin = {kLaneX + kLaneProp, lotStart}; l.aDir = {1, 0}; l.bDir = {0, 1};
        l.depth = 11.0f;
        break;
    case Street::SpanishTownRdSouth:
        l.origin = {lotStart, kLotsStartZ}; l.aDir = {0, 1}; l.bDir = {1, 0};
        l.depth = 14.0f;
        break;
    case Street::NorthStNorth:
        l.origin = {lotStart, kLotsEndZ}; l.aDir = {0, -1}; l.bDir = {1, 0};
        l.depth = 20.0f;
        break;
    }
    return l;
}

void World::buildParcels(Rng& rng) {
    const size_t n = sizeof(kParcels) / sizeof(kParcels[0]);
    for (size_t i = 0; i < n; ++i) {
        // Table footprints are map metres; convert to real metres.
        auto scaled = [](const Parcel& q) {
            Parcel r = q;
            r.s0 *= kMapScale; r.s1 *= kMapScale; r.near *= kMapScale; r.depth *= kMapScale;
            return r;
        };
        const Parcel p = scaled(kParcels[i]);
        // Lot lines halfway to the neighbours on the same street frontage.
        const bool hasPrev = i > 0 && kParcels[i - 1].street == p.street;
        const bool hasNext = i + 1 < n && kParcels[i + 1].street == p.street;
        const Parcel prevP = hasPrev ? scaled(kParcels[i - 1]) : p, nextP = hasNext ? scaled(kParcels[i + 1]) : p;
        const Parcel* prev = hasPrev ? &prevP : nullptr;
        const Parcel* next = hasNext ? &nextP : nullptr;
        float lotStart = prev ? (prev->s1 + p.s0) * 0.5f : p.s0 - 1.5f;
        float lotEnd = next ? (p.s1 + next->s0) * 0.5f : p.s1 + 1.5f;
        if (alongZ(p.street)) {
            lotStart = std::max(lotStart, kLotsStartZ);
            lotEnd = std::min(lotEnd, kLotsEndZ);
        }
        Lot lot = makeLot(p, lotStart, lotEnd);
        HouseSpec h;
        h.b0 = p.s0 - lotStart;
        h.b1 = p.s1 - lotStart;
        h.front = std::max(0.4f, p.near - propDist(p.street));
        h.depth = p.depth;
        h.wall = hexColor(p.wall);
        h.flags = p.flags;
        h.roof = p.roof;

        HouseInfo info;
        switch (p.kind) {
        case HouseKind::Shotgun: info = buildShotgun(lot, h, rng, false); break;
        case HouseKind::Camelback: info = buildShotgun(lot, h, rng, true); break;
        case HouseKind::Bungalow: info = buildBungalow(lot, h, rng); break;
        case HouseKind::TwoStory: info = buildTwoStory(lot, h, rng); break;
        case HouseKind::Apartment: info = buildApartment(lot, h, rng); break;
        case HouseKind::Cottage: info = buildCottage(lot, h, rng); break;
        case HouseKind::CornerStore: info = buildCornerStore(lot, h, rng); break;
        case HouseKind::Vacant: buildVacant(lot, rng); info = {1.0f, 2.0f, lot.width * 0.5f}; break;
        }
        const bool eighth = p.street == Street::EighthWest || p.street == Street::EighthEast;

        // Front fence with a gate at the walk.
        if (p.flags & (PF_PICKET | PF_IRON | PF_WOODFENCE | PF_CHAINLINK)) {
            int style = (p.flags & (PF_PICKET | PF_WOODFENCE)) ? FENCE_PICKET : ((p.flags & PF_CHAINLINK) ? FENCE_CHAIN : FENCE_IRON);
            glm::vec4 col = (p.flags & PF_PICKET) ? kTrim : (p.flags & PF_WOODFENCE) ? hexColor(0xA88A64)
                            : (p.flags & PF_CHAINLINK) ? hexColor(0x9AA0A6) : hexColor(0x1C1C1E);
            float hgt = (p.flags & PF_PICKET) ? 0.9f : (p.flags & PF_CHAINLINK) ? 1.2f : 1.0f;
            float g0 = info.walkB - 0.6f, g1 = info.walkB + 0.6f;
            if (g0 > 0.4f) buildFence(lot.p(0.2f, kCurbTop, 0.2f), lot.p(0.2f, kCurbTop, g0), hgt, style, col);
            if (g1 < lot.width - 0.4f) buildFence(lot.p(0.2f, kCurbTop, g1), lot.p(0.2f, kCurbTop, lot.width - 0.2f), hgt, style, col);
        }
        // Side fence through the back yard (some low enough to hop).
        if ((eighth || p.street == Street::NinthWest) && p.kind != HouseKind::Vacant && rng.chance(0.5f)) {
            float a0 = std::min(info.rearA + 0.8f, lot.depth - 3.0f);
            float a1 = p.street == Street::EighthWest ? std::min(lot.depth - 12.0f, 22.0f) : lot.depth - 0.2f;
            float hgt = rng.chance(0.5f) ? 1.5f : 0.95f;
            if (a1 > a0 + 1.0f)
                buildFence(lot.p(a0, kCurbTop, lot.width - 0.05f), lot.p(a1, kCurbTop, lot.width - 0.05f), hgt,
                           hgt > 1.2f ? FENCE_PRIVACY : FENCE_PICKET, hgt > 1.2f ? jitter(kFenceWood, rng, 0.1f) : kTrim);
        }
        // Mid-block rear fence between the 8th and 9th lots (with the odd gap a cat can use).
        // (Between the Spanish Town Rd and North St corner lots: z ~25..190.)
        if (p.street == Street::EighthEast && lot.origin.y + lot.width > 25.0f && lot.origin.y < 190.0f) {
            float b0 = std::max(0.0f, 25.0f - lot.origin.y), b1 = std::min(lot.width, 190.0f - lot.origin.y);
            bool privacy = rng.chance(0.65f);
            float gap0 = rng.chance(0.35f) ? rng.range(b0 + 0.5f, std::max(b0 + 0.6f, b1 - 1.6f)) : b1;
            glm::vec4 col = privacy ? jitter(kFenceWood, rng, 0.1f) : kTrim;
            buildFence(lot.p(lot.depth - 0.1f, kCurbTop, b0), lot.p(lot.depth - 0.1f, kCurbTop, gap0), privacy ? 1.8f : 0.95f,
                       privacy ? FENCE_PRIVACY : FENCE_PICKET, col);
            if (gap0 + 1.1f < b1)
                buildFence(lot.p(lot.depth - 0.1f, kCurbTop, gap0 + 1.1f), lot.p(lot.depth - 0.1f, kCurbTop, b1),
                           privacy ? 1.8f : 0.95f, privacy ? FENCE_PRIVACY : FENCE_PICKET, col);
        }
        // Overgrown strip along the back of some yards.
        if ((p.street == Street::EighthEast || p.street == Street::NinthWest) && p.kind != HouseKind::Vacant &&
            rng.chance(0.35f)) {
            glm::vec3 a = lot.p(lot.depth - 2.6f, 0, 0.3f), b = lot.p(lot.depth - 0.3f, 0, lot.width - 0.3f);
            buildTallGrass(a.x, a.z, b.x, b.z, kCurbTop, 20.0f, rng);
        }
        // Backyard trees
        if (eighth && p.kind != HouseKind::Vacant && rng.chance(0.3f)) {
            float a = std::min(info.rearA + 4.0f, lot.depth - 3.5f);
            glm::vec3 base = lot.p(a, kCurbTop, lot.width * 0.5f + rng.range(-1.0f, 1.0f));
            if (rng.chance(0.5f)) buildLiveOak(base, rng.range(0.75f, 0.95f), rng);
            else buildCrapeMyrtle(base, rng);
        }
        if (p.flags & PF_OAKS) {   // 624 sits under a pair of big live oaks
            buildLiveOak(lot.p(3.0f, kCurbTop, 2.0f), 1.15f, rng);
            buildLiveOak(lot.p(info.rearA + 3.5f, kCurbTop, lot.width - 2.5f), 1.05f, rng);
            glm::vec3 a = lot.p(info.rearA + 0.5f, 0, 0.3f), b = lot.p(lot.depth - 0.3f, 0, lot.width * 0.6f);
            buildTallGrass(a.x, a.z, b.x, b.z, kCurbTop, 18.0f, rng);
        }
        if (p.flags & PF_FLAMINGOS) {   // 747's front yard: a whole flock (about 15 in Street View)
            const float yard = std::max(1.0f, info.frontA - 0.3f);
            for (int k = 0; k < 15; ++k) {
                float a = 0.5f + rng.range(0.0f, yard - 0.5f);
                float b = rng.range(0.4f, lot.width - 0.4f);
                if (std::fabs(b - info.walkB) < 0.7f) b += b < info.walkB ? -0.8f : 0.8f;   // keep the walk clear
                buildFlamingo(lot.p(a, kCurbTop, b), rng.range(0.0f, 6.28f), rng.range(0.9f, 1.05f));
            }
        }
        if (p.flags & PF_MARKER)   // historic marker by the sidewalk
            buildSign(lot.p(0.7f, kCurbTop + 1.35f, lot.width * 0.3f), lot.towardStreet(), 0.8f, 0.55f,
                      {"HISTORIC", "SPANISH TOWN", "EST. 1805"}, hexColor(0x1F3B2C), hexColor(0xE8D9A0));
        if (p.flags & PF_STUDIO)
            buildSign(lot.p(0.6f, kCurbTop + 0.9f, lot.width * 0.5f), lot.towardStreet(), 1.5f, 0.55f,
                      {"ART STUDIO", "OPEN SATURDAYS"}, hexColor(0x1E2A3A), hexColor(0xF2D27A));
    }

    // Concrete parking lot between 742 and 720 (Street View #23): from the street, through
    // a curb cut, back to a wooden fence, wrapping behind the apartments.
    {
        const float z0 = 26.6f * kMapScale + 0.1f, z1 = 33.0f * kMapScale - 0.15f, back = kMidBlockX - 2.2f;
        visual({kPropLine, kCurbTop, z0}, {back, kCurbTop + 0.015f, z1}, kConcrete, MAT_CONCRETE);
        visual({28.0f, kCurbTop, 24.0f}, {back, kCurbTop + 0.015f, z0}, kConcrete, MAT_CONCRETE);
        visual({kRoadHalf, kCurbTop, z0 + 1.0f}, {kStripOuter, kCurbTop + 0.015f, z1 - 1.0f}, kConcrete, MAT_CONCRETE);   // curb cut
        buildFence({back + 0.1f, kCurbTop, 24.0f}, {back + 0.1f, kCurbTop, z1}, 1.8f, FENCE_PRIVACY, kFenceWood);
        buildCar({17.0f, kCurbTop + 0.015f, (z0 + z1) * 0.5f}, false, hexColor(0xEDEDED), 1);   // the white pickup
        buildCar({31.5f, kCurbTop + 0.015f, 29.5f}, true, hexColor(0x3A3D44), 0);
    }
    visual({kPropLine, kCurbTop, 82.5f}, {15.8f, kCurbTop + 0.015f, 93.5f}, kConcrete, MAT_CONCRETE);   // E-06's front lot
    buildCar({9.5f, kCurbTop + 0.015f, 86.0f}, true, hexColor(0x2E2E30), 0);
    buildCar({13.0f, kCurbTop + 0.015f, 89.5f}, false, hexColor(0x8FA3A0), 2);
}

// ============================================================================
// Shotgun: narrow, deep, front-gabled, raised on piers, full-width front porch.
// Camelback variant adds a second storey over the rear.
// ============================================================================
World::HouseInfo World::buildShotgun(const Lot& lot, const HouseSpec& h, Rng& rng, bool camel) {
    const float PD = 2.0f;
    const float SB = h.front + PD, D = std::max(7.0f, h.depth - PD);
    const float FH = kCurbTop + rng.range(0.5f, 0.62f), WH = 3.4f;
    const float b0 = h.b0, b1 = h.b1, W = b1 - b0, bc = (b0 + b1) * 0.5f;
    glm::vec4 wall = h.wall, roof = pick(rng, kRoofPalette), shutter = pick(rng, kShutterPalette);
    if (h.roof) roof = hexColor(h.roof);

    bool skirt = (h.flags & PF_SKIRT) || (!(h.flags & PF_PIERS) && rng.chance(0.4f));
    if (skirt) {
        bool brick = rng.chance(0.5f);
        lotSolid(lot, SB, SB + D, kCurbTop, FH, b0, b1, brick ? kBrick : hexColor(0xD8D2C4), brick ? MAT_BRICK : MAT_WOOD);
    } else {
        for (int i = 0; i <= 4; ++i) {
            float a = SB + 0.3f + (D - 0.6f) * float(i) / 4.0f;
            for (float b : {b0 + 0.2f, bc, b1 - 0.2f})
                lotSolid(lot, a - 0.15f, a + 0.15f, kCurbTop, FH, b - 0.15f, b + 0.15f, kBrick, MAT_BRICK);
        }
    }
    // FUTURE(INTERIORS): solid shells for now; the adoption escape will need real interiors.
    lotSolid(lot, SB, SB + D, FH, FH + WH, b0, b1, wall, MAT_SIDING);
    float mainEnd = camel ? SB + D * 0.55f : SB + D;
    for (float bb : {b0, b1})
        for (float aa : {SB, SB + D}) lotVisual(lot, aa - 0.07f, aa + 0.07f, FH, FH + WH, bb - 0.07f, bb + 0.07f, kTrim, MAT_FLAT);
    lotRoof(lot, SB - 0.35f, mainEnd + 0.3f, FH + WH, b0 - 0.3f, b1 + 0.3f, std::min(2.4f, W * 0.42f), true,
            (h.flags & PF_HIP) != 0, roof, wall, 1.2f);
    if (camel) {
        float ca = SB + D * 0.55f, top = FH + WH + 2.7f;
        lotSolid(lot, ca, SB + D, FH + WH, top, b0, b1, wall, MAT_SIDING);
        lotVisual(lot, ca - 0.04f, ca, FH + WH + 0.9f, FH + WH + 2.2f, bc - 0.4f, bc + 0.4f, kGlass, MAT_GLASS);
        lotRoof(lot, ca - 0.25f, SB + D + 0.3f, top, b0 - 0.3f, b1 + 0.3f, std::min(1.8f, W * 0.35f), true, false, roof, wall, 1.0f);
    }

    // Front: door to one side, tall shuttered window on the other.
    float db = bc + W * 0.22f, wb = bc - W * 0.22f;
    glm::vec4 doorC = rng.chance(0.5f) ? hexColor(0x5A3A2A) : shutter;
    lotVisual(lot, SB - 0.03f, SB, FH, FH + 2.85f, db - 0.55f, db + 0.55f, kTrim, MAT_FLAT);
    lotVisual(lot, SB - 0.05f, SB, FH, FH + 2.3f, db - 0.45f, db + 0.45f, doorC, MAT_WOOD);
    lotVisual(lot, SB - 0.04f, SB, FH + 2.38f, FH + 2.75f, db - 0.45f, db + 0.45f, kGlass, MAT_GLASS);
    lotVisual(lot, SB - 0.025f, SB, FH + 0.5f, FH + 2.7f, wb - 0.46f, wb + 0.46f, kTrim, MAT_FLAT);
    lotVisual(lot, SB - 0.04f, SB, FH + 0.6f, FH + 2.6f, wb - 0.38f, wb + 0.38f, kGlass, MAT_GLASS);
    if (h.flags & PF_AWNINGS) buildAwnings(lot, SB - 2.0f, FH + 2.55f, b0, b1);   // across the porch front
    if (W > 4.6f) {
        lotVisual(lot, SB - 0.05f, SB, FH + 0.55f, FH + 2.65f, wb - 0.82f, wb - 0.5f, shutter, MAT_WOOD);
        lotVisual(lot, SB - 0.05f, SB, FH + 0.55f, FH + 2.65f, wb + 0.5f, wb + 0.82f, shutter, MAT_WOOD);
    }
    for (float a = SB + 1.6f; a < SB + D - 1.0f; a += 3.3f) {
        lotVisual(lot, a - 0.48f, a + 0.48f, FH + 0.7f, FH + 2.7f, b0 - 0.025f, b0, kTrim, MAT_FLAT);
        lotVisual(lot, a - 0.4f, a + 0.4f, FH + 0.8f, FH + 2.6f, b0 - 0.04f, b0, kGlass, MAT_GLASS);
        lotVisual(lot, a - 0.48f, a + 0.48f, FH + 0.7f, FH + 2.7f, b1, b1 + 0.025f, kTrim, MAT_FLAT);
        lotVisual(lot, a - 0.4f, a + 0.4f, FH + 0.8f, FH + 2.6f, b1, b1 + 0.04f, kGlass, MAT_GLASS);
    }

    // Front porch: raised deck you can stand on AND crawl under (open sides).
    float pa0 = SB - PD;
    lotSolid(lot, pa0, SB, FH - 0.12f, FH, b0 - 0.1f, b1 + 0.1f, kPorchWood, MAT_WOOD);
    for (float pb : {b0 + 0.02f, b1 - 0.02f}) {
        lotSolid(lot, pa0 + 0.02f, pa0 + 0.16f, FH, FH + 2.6f, pb - 0.07f, pb + 0.07f, kTrim, MAT_FLAT);
        lotVisual(lot, pa0 + 0.04f, pa0 + 0.14f, FH + 2.3f, FH + 2.6f, pb - 0.3f, pb + 0.3f, kTrim, MAT_FLAT);
    }
    lotSolid(lot, pa0 - 0.2f, SB, FH + 2.6f, FH + 2.74f, b0 - 0.25f, b1 + 0.25f, roof, MAT_ROOF);
    lotVisual(lot, pa0 - 0.23f, pa0 - 0.17f, FH + 2.5f, FH + 2.76f, b0 - 0.27f, b1 + 0.27f, kTrim, MAT_FLAT);
    buildPorchRailing(lot, pa0 + 0.07f, b0 + 0.1f, db - 0.62f, FH, kTrim);
    buildPorchRailing(lot, pa0 + 0.07f, db + 0.62f, b1 - 0.1f, FH, kTrim);
    buildSteps(lot, pa0, db, FH);
    if (pa0 - 0.9f > 0.05f)
        lotVisual(lot, 0.0f, pa0 - 0.9f, kCurbTop, kCurbTop + 0.015f, db - 0.5f, db + 0.5f, kConcrete, MAT_CONCRETE);
    buildPorchProps(lot, pa0, FH, wb, rng);
    doors_.push_back({lot.p(SB - 0.4f, FH, db), lot.label, false});

    if (b0 > 1.2f) buildBush(lot.p(SB + 0.7f, kCurbTop, b0 - 0.6f), rng.range(0.45f, 0.6f), true, rng);
    if (b1 < lot.width - 1.2f) buildBush(lot.p(SB + 0.7f, kCurbTop, b1 + 0.6f), rng.range(0.45f, 0.6f), rng.chance(0.5f), rng);
    return {pa0 - 0.9f, SB + D, db};
}

// ============================================================================
// Craftsman bungalow: side-gabled (or hipped), brick pedestals + tapered columns.
// ============================================================================
World::HouseInfo World::buildBungalow(const Lot& lot, const HouseSpec& h, Rng& rng) {
    const float PD = 2.4f;
    const float SB = h.front + PD, D = std::max(6.0f, h.depth - PD);
    if (h.flags & PF_RAISED) return buildRaised(lot, h, rng);
    const bool frontGable = (h.flags & PF_FRONTGABLE) != 0;
    const float FH = kCurbTop + 0.6f, WH = 3.0f;
    const float b0 = h.b0, b1 = h.b1, W = b1 - b0, bc = (b0 + b1) * 0.5f;
    glm::vec4 wall = h.wall, roof = pick(rng, kRoofPalette);
    if (h.roof) roof = hexColor(h.roof);

    if ((h.flags & PF_SKIRT) || (!(h.flags & PF_PIERS) && rng.chance(0.55f)))
        lotSolid(lot, SB, SB + D, kCurbTop, FH, b0, b1, kBrick, MAT_BRICK);
    else
        for (int i = 0; i <= 3; ++i) {
            float a = SB + 0.3f + (D - 0.6f) * float(i) / 3.0f;
            for (float b : {b0 + 0.2f, bc - W * 0.25f, bc + W * 0.25f, b1 - 0.2f})
                lotSolid(lot, a - 0.15f, a + 0.15f, kCurbTop, FH, b - 0.15f, b + 0.15f, kBrick, MAT_BRICK);
        }
    lotSolid(lot, SB, SB + D, FH, FH + WH, b0, b1, wall, MAT_SIDING);
    for (float bb : {b0, b1})
        for (float aa : {SB, SB + D}) lotVisual(lot, aa - 0.07f, aa + 0.07f, FH, FH + WH, bb - 0.07f, bb + 0.07f, kTrim, MAT_FLAT);
    bool hip = (h.flags & PF_HIP) != 0;
    float ridge = frontGable ? std::min(2.8f, W * 0.4f) : std::min(2.6f, std::min(W, D) * 0.35f);
    lotRoof(lot, SB - 0.5f, SB + D + 0.5f, FH + WH, b0 - 0.5f, b1 + 0.5f, ridge, frontGable, hip, roof, wall, 1.4f);
    if (frontGable && !hip)   // attic vent in the gable (660's is an oval window)
        lotVisual(lot, SB - 0.56f, SB - 0.5f, FH + WH + ridge * 0.3f, FH + WH + ridge * 0.3f + 0.5f, bc - 0.3f, bc + 0.3f, kTrim, MAT_FLAT);
    if (!frontGable && ((h.flags & PF_DORMER) || (W > 7.5f && rng.chance(0.5f)))) {   // front dormer, as on the Craftsmen in Street View
        float dc = bc + W * 0.15f;
        lotVisual(lot, SB + 0.4f, SB + 2.0f, FH + WH + 0.1f, FH + WH + 1.3f, dc - 0.9f, dc + 0.9f, wall, MAT_SIDING);
        lotVisual(lot, SB + 0.37f, SB + 0.4f, FH + WH + 0.35f, FH + WH + 1.05f, dc - 0.55f, dc + 0.55f, kGlass, MAT_GLASS);
        lotRoof(lot, SB + 0.3f, SB + 2.1f, FH + WH + 1.3f, dc - 1.0f, dc + 1.0f, 0.6f, true, false, roof, wall, 0.0f);
    }
    if (W > 7.0f) lotSolid(lot, SB + D * 0.45f, SB + D * 0.45f + 0.8f, kCurbTop, FH + WH + 3.0f, b1, b1 + 0.6f, kBrick, MAT_BRICK);

    // Porch: full width on narrow houses, otherwise ~60 % on one side.
    bool full = W < 7.5f;
    bool left = rng.chance(0.5f);
    float pb0 = full ? b0 : (left ? b0 : b1 - W * 0.6f), pb1 = full ? b1 : (left ? b0 + W * 0.6f : b1);
    float pa0 = SB - PD, db = (pb0 + pb1) * 0.5f;
    lotSolid(lot, pa0, SB, FH - 0.12f, FH, pb0, pb1, kPorchWood, MAT_WOOD);
    for (float pb : {pb0 + 0.25f, pb1 - 0.25f}) {
        lotSolid(lot, pa0, pa0 + 0.5f, kCurbTop, FH + 0.85f, pb - 0.25f, pb + 0.25f, kBrick, MAT_BRICK);
        glm::vec3 base = lot.p(pa0 + 0.25f, FH + 0.85f, pb);
        mesh_.cylinder(glm::rotate(glm::translate(glm::mat4(1.0f), base), PI * 0.25f, UP), 0.21f, 0.14f, 1.6f, kTrim, MAT_FLAT, 4);
        collider(base - glm::vec3(0.15f, 0.0f, 0.15f), base + glm::vec3(0.15f, 1.6f, 0.15f), glm::vec3(kTrim), COL_SOLID);
    }
    if (db - 0.65f > pb0 + 0.5f) lotSolid(lot, pa0, pa0 + 0.25f, FH, FH + 0.75f, pb0 + 0.5f, db - 0.65f, wall, MAT_SIDING);
    if (pb1 - 0.5f > db + 0.65f) lotSolid(lot, pa0, pa0 + 0.25f, FH, FH + 0.75f, db + 0.65f, pb1 - 0.5f, wall, MAT_SIDING);
    float ry = FH + 2.45f;
    lotVisual(lot, pa0, pa0 + 0.5f, ry - 0.2f, ry, pb0, pb1, kTrim, MAT_FLAT);
    lotRoof(lot, pa0 - 0.3f, SB + 0.3f, ry, pb0 - 0.3f, pb1 + 0.3f, std::min(1.3f, (pb1 - pb0) * 0.3f), true, false, roof, wall, 0.6f);
    buildSteps(lot, pa0, db, FH);
    if (pa0 - 0.9f > 0.05f)
        lotVisual(lot, 0.0f, pa0 - 0.9f, kCurbTop, kCurbTop + 0.015f, db - 0.55f, db + 0.55f, kConcrete, MAT_CONCRETE);

    lotVisual(lot, SB - 0.03f, SB, FH, FH + 2.5f, db - 0.55f, db + 0.55f, kTrim, MAT_FLAT);
    lotVisual(lot, SB - 0.05f, SB, FH, FH + 2.2f, db - 0.45f, db + 0.45f, hexColor(0x6A4A30), MAT_WOOD);
    float wb = db + ((db - b0 > b1 - db) ? -1.2f : 1.2f);
    lotVisual(lot, SB - 0.04f, SB, FH + 0.8f, FH + 2.2f, wb - 0.4f, wb + 0.4f, kGlass, MAT_GLASS);
    float nb = full ? bc : (left ? (pb1 + b1) * 0.5f : (b0 + pb0) * 0.5f);
    if (h.flags & PF_AWNINGS) {
        buildAwnings(lot, SB, FH + 2.45f, wb - 0.6f, wb + 0.6f);
        if (!full) buildAwnings(lot, SB, FH + 2.5f, nb - 1.3f, nb + 1.3f);
    }
    if (!full) {   // ribbon windows on the open side
        lotVisual(lot, SB - 0.025f, SB, FH + 0.7f, FH + 2.3f, nb - 1.2f, nb + 1.2f, kTrim, MAT_FLAT);
        lotVisual(lot, SB - 0.04f, SB, FH + 0.8f, FH + 2.2f, nb - 1.1f, nb + 1.1f, kGlass, MAT_GLASS);
        for (float m : {-0.37f, 0.37f})
            lotVisual(lot, SB - 0.05f, SB, FH + 0.8f, FH + 2.2f, nb + m - 0.03f, nb + m + 0.03f, kTrim, MAT_FLAT);
    }
    for (float a = SB + 1.5f; a < SB + D - 1.0f; a += 3.0f) {
        lotVisual(lot, a - 0.45f, a + 0.45f, FH + 0.8f, FH + 2.2f, b0 - 0.04f, b0, kGlass, MAT_GLASS);
        lotVisual(lot, a - 0.45f, a + 0.45f, FH + 0.8f, FH + 2.2f, b1, b1 + 0.04f, kGlass, MAT_GLASS);
    }
    buildPorchProps(lot, pa0, FH, full ? wb : (left ? pb0 + 0.9f : pb1 - 0.9f), rng);
    doors_.push_back({lot.p(SB - 0.4f, FH, db), lot.label, false});

    if (!full) {
        buildBush(lot.p(SB - 0.7f, kCurbTop, nb - 1.0f), 0.55f, true, rng);
        buildBush(lot.p(SB - 0.7f, kCurbTop, nb + 1.0f), 0.55f, true, rng);
    } else if (b1 < lot.width - 1.2f) {
        buildBush(lot.p(SB + 0.6f, kCurbTop, b1 + 0.6f), 0.5f, true, rng);
    }
    return {pa0 - 0.9f, SB + D, db};
}

// ============================================================================
// Two-storey house with a double gallery (663 is the red one in Street View).
// ============================================================================
World::HouseInfo World::buildTwoStory(const Lot& lot, const HouseSpec& h, Rng& rng) {
    const float PD = 2.2f;
    const float SB = h.front + PD, D = std::max(7.0f, h.depth - PD);
    const float FH = kCurbTop + 0.5f, ST = 3.0f, WH = 2.0f * ST;
    const float b0 = h.b0, b1 = h.b1, W = b1 - b0, bc = (b0 + b1) * 0.5f;
    glm::vec4 wall = h.wall, roof = pick(rng, kRoofPalette);
    if (h.roof) roof = hexColor(h.roof);
    lotSolid(lot, SB, SB + D, kCurbTop, FH, b0, b1, kBrick, MAT_BRICK);
    lotSolid(lot, SB, SB + D, FH, FH + WH, b0, b1, wall, MAT_SIDING);
    lotVisual(lot, SB - 0.02f, SB + D + 0.02f, FH + ST - 0.1f, FH + ST + 0.05f, b0 - 0.02f, b1 + 0.02f, kTrim, MAT_FLAT);
    lotRoof(lot, SB - 0.4f, SB + D + 0.4f, FH + WH, b0 - 0.4f, b1 + 0.4f, std::min(2.4f, W * 0.35f), false,
            (h.flags & PF_HIP) != 0, roof, wall, 1.4f);
    float pa0 = SB - PD, db = bc + W * 0.2f;
    // Lower porch, upper gallery, posts through both levels.
    lotSolid(lot, pa0, SB, FH - 0.12f, FH, b0, b1, kPorchWood, MAT_WOOD);
    lotSolid(lot, pa0, SB, FH + ST - 0.12f, FH + ST, b0, b1, kPorchWood, MAT_WOOD);
    lotSolid(lot, pa0 - 0.15f, SB, FH + WH - 0.1f, FH + WH + 0.05f, b0 - 0.15f, b1 + 0.15f, roof, MAT_ROOF);
    for (float pb = b0 + 0.1f; pb <= b1 - 0.05f; pb += (W - 0.2f) / 3.0f)
        lotSolid(lot, pa0 + 0.03f, pa0 + 0.17f, FH, FH + WH - 0.1f, pb - 0.07f, pb + 0.07f, kTrim, MAT_FLAT);
    buildPorchRailing(lot, pa0 + 0.08f, b0 + 0.1f, db - 0.62f, FH, kTrim);
    buildPorchRailing(lot, pa0 + 0.08f, db + 0.62f, b1 - 0.1f, FH, kTrim);
    buildPorchRailing(lot, pa0 + 0.08f, b0 + 0.1f, b1 - 0.1f, FH + ST, kTrim);
    buildSteps(lot, pa0, db, FH);
    for (int f = 0; f < 2; ++f) {
        float y = FH + float(f) * ST;
        lotVisual(lot, SB - 0.05f, SB, y, y + 2.3f, db - 0.45f, db + 0.45f, hexColor(0x5A3A2A), MAT_WOOD);
        for (float wb : {bc - W * 0.28f, bc - W * 0.05f})
            lotVisual(lot, SB - 0.04f, SB, y + 0.6f, y + 2.4f, wb - 0.4f, wb + 0.4f, kGlass, MAT_GLASS);
        for (float a = SB + 1.5f; a < SB + D - 1.0f; a += 3.0f) {
            lotVisual(lot, a - 0.4f, a + 0.4f, y + 0.8f, y + 2.3f, b0 - 0.04f, b0, kGlass, MAT_GLASS);
            lotVisual(lot, a - 0.4f, a + 0.4f, y + 0.8f, y + 2.3f, b1, b1 + 0.04f, kGlass, MAT_GLASS);
        }
    }
    if (pa0 - 0.9f > 0.05f)
        lotVisual(lot, 0.0f, pa0 - 0.9f, kCurbTop, kCurbTop + 0.015f, db - 0.5f, db + 0.5f, kConcrete, MAT_CONCRETE);
    buildPorchProps(lot, pa0, FH, bc - W * 0.25f, rng);
    doors_.push_back({lot.p(SB - 0.4f, FH, db), lot.label, false});
    return {pa0 - 0.9f, SB + D, db};
}

// ============================================================================
// 742: two-storey brick apartment block (arched windows, little iron balconies,
// wrought-iron entry gate) close to the sidewalk.
// ============================================================================
World::HouseInfo World::buildApartment(const Lot& lot, const HouseSpec& h, Rng& rng) {
    const float SB = h.front, D = h.depth, ST = 3.0f, top = kCurbTop + 2.0f * ST + 0.3f;
    const float b0 = h.b0, b1 = h.b1, bc = (b0 + b1) * 0.5f;
    const glm::vec4 brick = h.wall, cream = hexColor(0xE7E0CF), iron = hexColor(0x1C1C1E);
    lotSolid(lot, SB, SB + D, kCurbTop, top, b0, b1, brick, MAT_BRICK);
    lotVisual(lot, SB - 0.06f, SB + D + 0.06f, top, top + 0.14f, b0 - 0.06f, b1 + 0.06f, cream, MAT_FLAT);
    for (int f = 0; f < 2; ++f) {
        float y = kCurbTop + 0.5f + float(f) * ST;
        for (float b = b0 + 1.3f; b < b1 - 0.8f; b += 2.4f) {
            if (std::fabs(b - bc) < 1.0f) continue;   // entry bay
            lotVisual(lot, SB - 0.03f, SB, y - 0.1f, y + 2.25f, b - 0.55f, b + 0.55f, cream, MAT_FLAT);   // arch surround
            lotVisual(lot, SB - 0.05f, SB, y, y + 1.9f, b - 0.42f, b + 0.42f, kGlass, MAT_GLASS);
            lotVisual(lot, SB - 0.06f, SB, y + 1.9f, y + 2.15f, b - 0.3f, b + 0.3f, kGlass, MAT_GLASS);   // arched top
            if (f == 1) {   // Juliet balcony
                lotVisual(lot, SB - 0.45f, SB, y - 0.12f, y - 0.06f, b - 0.6f, b + 0.6f, iron, MAT_METAL);
                lotVisual(lot, SB - 0.46f, SB - 0.42f, y + 0.6f, y + 0.66f, b - 0.6f, b + 0.6f, iron, MAT_METAL);
                for (float bb = b - 0.55f; bb <= b + 0.56f; bb += 0.11f)
                    lotVisual(lot, SB - 0.45f, SB - 0.43f, y - 0.06f, y + 0.6f, bb - 0.01f, bb + 0.01f, iron, MAT_METAL);
            }
        }
    }
    for (float a = SB + 1.5f; a < SB + D - 1.0f; a += 2.6f)
        for (int f = 0; f < 2; ++f) {
            float y = kCurbTop + 0.6f + float(f) * ST;
            lotVisual(lot, a - 0.4f, a + 0.4f, y, y + 1.6f, b0 - 0.04f, b0, kGlass, MAT_GLASS);
            lotVisual(lot, a - 0.4f, a + 0.4f, y, y + 1.6f, b1, b1 + 0.04f, kGlass, MAT_GLASS);
        }
    // Entry: door + wrought-iron gate in a cream surround
    lotVisual(lot, SB - 0.04f, SB, kCurbTop, kCurbTop + 2.6f, bc - 0.8f, bc + 0.8f, cream, MAT_FLAT);
    lotVisual(lot, SB - 0.06f, SB, kCurbTop, kCurbTop + 2.2f, bc - 0.5f, bc + 0.5f, hexColor(0x3A2A20), MAT_WOOD);
    for (float bb = bc - 0.6f; bb <= bc + 0.61f; bb += 0.1f)
        lotVisual(lot, SB - 0.75f, SB - 0.72f, kCurbTop, kCurbTop + 2.0f, bb - 0.012f, bb + 0.012f, iron, MAT_METAL);
    lotVisual(lot, SB - 0.76f, SB - 0.71f, kCurbTop + 1.95f, kCurbTop + 2.05f, bc - 0.65f, bc + 0.65f, iron, MAT_METAL);
    glm::vec3 mn, mx;
    lot.box(SB - 0.76f, SB - 0.71f, kCurbTop, kCurbTop + 2.05f, bc - 0.65f, bc + 0.65f, mn, mx);
    collider(mn, mx, glm::vec3(iron), COL_SOLID | COL_NO_CAMERA);
    buildBush(lot.p(SB - 0.5f, kCurbTop, b0 + 1.0f), 0.5f, false, rng);
    buildBush(lot.p(SB - 0.5f, kCurbTop, b1 - 1.0f), 0.5f, false, rng);
    doors_.push_back({lot.p(SB - 0.35f, kCurbTop, bc), lot.label, false});
    return {SB - 0.8f, SB + D, bc};
}

// ============================================================================
// Small cottage (Bungalow Ln, guest cottages, set-back houses): front gable, stoop.
// ============================================================================
World::HouseInfo World::buildCottage(const Lot& lot, const HouseSpec& h, Rng& rng) {
    const float SB = h.front + 0.9f, D = std::max(4.0f, h.depth - 0.9f);
    const float FH = kCurbTop + 0.45f, WH = 2.8f;
    const float b0 = h.b0, b1 = h.b1, W = b1 - b0, bc = (b0 + b1) * 0.5f;
    glm::vec4 wall = h.wall, roof = pick(rng, kRoofPalette);
    if (h.roof) roof = hexColor(h.roof);
    for (int i = 0; i <= 2; ++i) {
        float a = SB + 0.3f + (D - 0.6f) * float(i) / 2.0f;
        for (float b : {b0 + 0.2f, b1 - 0.2f})
            lotSolid(lot, a - 0.15f, a + 0.15f, kCurbTop, FH, b - 0.15f, b + 0.15f, kBrick, MAT_BRICK);
    }
    lotSolid(lot, SB, SB + D, FH, FH + WH, b0, b1, wall, MAT_SIDING);
    lotRoof(lot, SB - 0.3f, SB + D + 0.3f, FH + WH, b0 - 0.3f, b1 + 0.3f, std::min(1.8f, W * 0.38f), true, false, roof, wall, 1.0f);
    float db = W > 5.0f ? bc + W * 0.2f : bc;
    lotVisual(lot, SB - 0.05f, SB, FH, FH + 2.1f, db - 0.42f, db + 0.42f, hexColor(0x4A6A5A), MAT_WOOD);
    lotSolid(lot, SB - 0.7f, SB, FH + 2.25f, FH + 2.35f, db - 0.7f, db + 0.7f, roof, MAT_ROOF);   // door hood
    if (W > 5.0f) lotVisual(lot, SB - 0.04f, SB, FH + 0.7f, FH + 2.0f, bc - W * 0.25f - 0.4f, bc - W * 0.25f + 0.4f, kGlass, MAT_GLASS);
    for (float a = SB + 1.2f; a < SB + D - 0.8f; a += 2.6f) {
        lotVisual(lot, a - 0.4f, a + 0.4f, FH + 0.8f, FH + 2.0f, b0 - 0.04f, b0, kGlass, MAT_GLASS);
        lotVisual(lot, a - 0.4f, a + 0.4f, FH + 0.8f, FH + 2.0f, b1, b1 + 0.04f, kGlass, MAT_GLASS);
    }
    buildSteps(lot, SB, db, FH);
    if (rng.chance(0.5f) && b0 > 1.0f) buildBush(lot.p(SB + 0.5f, kCurbTop, b0 - 0.6f), 0.45f, true, rng);
    doors_.push_back({lot.p(SB - 0.35f, FH, db), lot.label, false});
    return {SB - 0.9f, SB + D, db};
}

void World::buildPorchProps(const Lot& lot, float pa0, float FH, float b, Rng& rng) {
    if (rng.chance(0.55f)) {   // Rocking chair: porch culture is mandatory.
        glm::vec4 c = rng.chance(0.5f) ? hexColor(0xF2F0E8) : hexColor(0x2E4A3A);
        float a = pa0 + 0.8f;
        lotSolid(lot, a - 0.25f, a + 0.25f, FH + 0.38f, FH + 0.44f, b - 0.25f, b + 0.25f, c, MAT_WOOD);
        lotVisual(lot, a + 0.2f, a + 0.26f, FH + 0.44f, FH + 1.05f, b - 0.25f, b + 0.25f, c, MAT_WOOD);
        for (float s : {-0.22f, 0.22f}) {
            lotVisual(lot, a - 0.3f, a + 0.3f, FH, FH + 0.05f, b + s - 0.02f, b + s + 0.02f, c, MAT_WOOD);
            lotVisual(lot, a - 0.02f, a + 0.02f, FH + 0.05f, FH + 0.38f, b + s - 0.02f, b + s + 0.02f, c, MAT_WOOD);
        }
    }
    if (rng.chance(0.35f)) {   // Mardi Gras flag (purple / green / gold) hanging at the porch edge
        const uint32_t cols[3] = {0x5B2A86, 0x1E8A3E, 0xE0B02A};
        float y = FH + 2.4f;
        for (int i = 0; i < 3; ++i)
            lotVisual(lot, pa0 + 0.09f, pa0 + 0.11f, y - 0.25f * float(i + 1), y - 0.25f * float(i), b + 0.6f, b + 1.5f,
                      hexColor(cols[i]), MAT_FLAT);
    }
    if (rng.chance(0.4f)) {   // Hanging fern
        glm::vec3 c = lot.p(pa0 + 0.3f, FH + 2.0f, b - 0.8f);
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), c), {0.3f, 0.22f, 0.3f}, hexColor(0x4E8A3A), MAT_LEAVES, 8, 5);
        beam(c + glm::vec3(0, 0.2f, 0), c + glm::vec3(0, 0.55f, 0), 0.01f, hexColor(0x333333), MAT_FLAT);
    }
}

void World::buildPorchRailing(const Lot& lot, float a, float b0, float b1, float FH, const glm::vec4& trim) {
    if (b1 - b0 < 0.2f) return;
    glm::vec3 mn, mx;
    lot.box(a - 0.04f, a + 0.04f, FH, FH + 0.85f, b0, b1, mn, mx);
    collider(mn, mx, glm::vec3(trim), COL_SOLID | COL_NO_CAMERA);
    lotVisual(lot, a - 0.05f, a + 0.05f, FH + 0.78f, FH + 0.85f, b0, b1, trim, MAT_FLAT);
    lotVisual(lot, a - 0.03f, a + 0.03f, FH + 0.06f, FH + 0.12f, b0, b1, trim, MAT_FLAT);
    for (float b = b0 + 0.07f; b < b1; b += 0.14f)
        lotVisual(lot, a - 0.018f, a + 0.018f, FH + 0.12f, FH + 0.78f, b - 0.018f, b + 0.018f, trim, MAT_FLAT);
}

// Front steps: enough ~18 cm risers to reach the porch (3 for a normal porch, a long
// flight for a raised house like 720). Each riser is low enough for the cat to step.
void World::buildSteps(const Lot& lot, float aFront, float b, float FH, float halfWidth) {
    const float rise = FH - kCurbTop, tread = 0.3f;
    const int n = std::max(3, int(std::ceil(rise / 0.18f)) - 1);   // treads below the porch floor
    for (int i = 0; i < n; ++i) {
        float topY = kCurbTop + rise * float(i + 1) / float(n + 1);
        float hw = halfWidth - 0.003f * float(i);
        lotSolid(lot, aFront - tread * float(n - i), aFront, kCurbTop, topY, b - hw, b + hw, kPorchWood, MAT_WOOD);
    }
}

// Striped canvas awnings (brown and white, as in Street View) sloping out from 'a'.
void World::buildAwnings(const Lot& lot, float a, float y, float b0, float b1) {
    const glm::vec4 cols[2] = {hexColor(0xF2EEE6), hexColor(0x8B5A3C)};
    int k = 0;
    for (float b = b0; b < b1 - 0.01f; b += 0.2f, ++k) {
        float be = std::min(b + 0.2f, b1);
        mesh_.quad(lot.p(a, y, b), lot.p(a, y, be), lot.p(a - 0.7f, y - 0.45f, be), lot.p(a - 0.7f, y - 0.45f, b), cols[k & 1], MAT_FLAT);
    }
}

// ============================================================================
// 720 (Street View #22, #23): living floor a full storey up over a stucco garage.
// Straight stairs on the north (left, from the street) side of the porch run out
// toward the sidewalk between stucco cheek walls that step down in three tiers with
// flat caps - a favourite sunbathing ledge for real Spanish Town cats, and solid
// here so ours can hop from tier to tier. Carriage-style garage doors, a brick
// knee wall along the porch, a striped metal awning, hipped roof with a dormer.
// ============================================================================
World::HouseInfo World::buildRaised(const Lot& lot, const HouseSpec& h, Rng& rng) {
    const float PD = 2.4f;
    const float pa0 = h.front, SB = pa0 + PD, D = std::max(6.0f, h.depth - PD);
    const float FH = kCurbTop + 2.1f, WH = 3.0f, TOP = FH + WH;
    const float b0 = h.b0, b1 = h.b1, W = b1 - b0;
    const glm::vec4 wall = h.wall, stucco = hexColor(0xCDBFA3), cap = hexColor(0xE6DCC4), trim = kTrim;
    glm::vec4 roof = h.roof ? hexColor(h.roof) : pick(rng, kRoofPalette);

    // Stair layout across the front (b0 = north side): outer wall | stairs | inner wall | garage.
    const float ow0 = b0 - 0.05f, ow1 = b0 + 0.22f;
    const float st0 = ow1, st1 = ow1 + 1.15f, sb = (st0 + st1) * 0.5f;
    const float iw0 = st1, iw1 = st1 + 0.27f;

    // Ground floor: stucco garage under the house and porch.
    lotSolid(lot, pa0 + 0.35f, SB + D, kCurbTop, FH - 0.12f, b0, b1, stucco, MAT_CONCRETE);
    const float gb = (iw1 + b1) * 0.5f;
    lotVisual(lot, pa0 + 0.3f, pa0 + 0.35f, kCurbTop, kCurbTop + 2.0f, gb - 1.0f, gb + 1.0f, trim, MAT_FLAT);
    lotVisual(lot, pa0 + 0.28f, pa0 + 0.35f, kCurbTop, kCurbTop + 1.92f, gb - 0.92f, gb + 0.92f, hexColor(0xE2DACA), MAT_WOOD);
    lotVisual(lot, pa0 + 0.27f, pa0 + 0.35f, kCurbTop, kCurbTop + 1.92f, gb - 0.02f, gb + 0.02f, trim, MAT_FLAT);   // door split
    for (float sgn : {-1.0f, 1.0f})   // small panes in each carriage door
        lotVisual(lot, pa0 + 0.26f, pa0 + 0.35f, kCurbTop + 1.3f, kCurbTop + 1.75f, gb + sgn * 0.15f - (sgn > 0 ? 0.0f : 0.6f),
                  gb + sgn * 0.15f + (sgn > 0 ? 0.6f : 0.0f), kGlass, MAT_GLASS);
    lotVisual(lot, pa0 + 0.3f, pa0 + 0.35f, FH - 0.32f, FH - 0.2f, gb - 0.25f, gb + 0.25f, trim, MAT_FLAT);   // arched vent

    // Porch: floor, brick knee wall, stucco columns up to the roof.
    lotSolid(lot, pa0, SB, FH - 0.12f, FH, b0, b1, kPorchWood, MAT_WOOD);
    lotSolid(lot, pa0, pa0 + 0.3f, FH, FH + 0.85f, iw1, b1 - 0.45f, kBrick, MAT_BRICK);
    lotSolid(lot, pa0, pa0 + 0.45f, kCurbTop, TOP, b1 - 0.45f, b1, stucco, MAT_CONCRETE);            // south corner column
    lotSolid(lot, pa0, pa0 + 0.4f, FH + 0.75f, TOP, ow0, ow1 + 0.13f, stucco, MAT_CONCRETE);          // north column, on the stair wall
    lotSolid(lot, pa0, pa0 + 0.4f, FH + 0.75f, TOP, iw0, iw1 + 0.1f, stucco, MAT_CONCRETE);           // column at the stair head
    lotVisual(lot, pa0, SB, TOP - 0.25f, TOP, b0 - 0.05f, b1 + 0.05f, trim, MAT_FLAT);                 // porch beam / ceiling
    buildAwnings(lot, pa0 + 0.15f, TOP - 0.3f, iw1 + 0.1f, b1 - 0.45f);

    // Main floor and hipped roof (covering the porch too) with a dormer.
    lotSolid(lot, SB, SB + D, FH, TOP, b0, b1, wall, MAT_SIDING);
    for (float bb : {b0, b1})
        lotVisual(lot, SB + D - 0.07f, SB + D + 0.07f, FH, TOP, bb - 0.07f, bb + 0.07f, trim, MAT_FLAT);
    const float db = st1 + 0.9f, wb = b1 - 1.2f;
    lotVisual(lot, SB - 0.05f, SB, FH, FH + 2.2f, db - 0.45f, db + 0.45f, hexColor(0x5A3A2A), MAT_WOOD);
    lotVisual(lot, SB - 0.04f, SB, FH + 0.8f, FH + 2.2f, wb - 0.45f, wb + 0.45f, kGlass, MAT_GLASS);
    for (float a = SB + 1.5f; a < SB + D - 1.0f; a += 3.0f) {
        lotVisual(lot, a - 0.45f, a + 0.45f, FH + 0.8f, FH + 2.2f, b0 - 0.04f, b0, kGlass, MAT_GLASS);
        lotVisual(lot, a - 0.45f, a + 0.45f, FH + 0.8f, FH + 2.2f, b1, b1 + 0.04f, kGlass, MAT_GLASS);
    }
    const float ridge = std::min(2.4f, W * 0.38f);
    lotRoof(lot, pa0 - 0.45f, SB + D + 0.5f, TOP, b0 - 0.5f, b1 + 0.5f, ridge, false, true, roof, wall, 1.4f);
    {   // hip dormer with louvres and a little window
        const float dc = (b0 + b1) * 0.5f, d0 = pa0 + 0.9f, d1 = pa0 + 2.4f;
        lotVisual(lot, d0, d1, TOP + 0.2f, TOP + 1.05f, dc - 1.1f, dc + 1.1f, wall, MAT_SIDING);
        lotVisual(lot, d0 - 0.03f, d0, TOP + 0.35f, TOP + 0.9f, dc - 0.3f, dc + 0.3f, kGlass, MAT_GLASS);
        for (float sgn : {-1.0f, 1.0f})
            lotVisual(lot, d0 - 0.03f, d0, TOP + 0.35f, TOP + 0.9f, dc + sgn * 0.7f - 0.25f, dc + sgn * 0.7f + 0.25f, trim, MAT_WOOD);
        lotRoof(lot, d0 - 0.25f, d1 + 0.2f, TOP + 1.05f, dc - 1.3f, dc + 1.3f, 0.55f, false, true, roof, wall, 0.0f);
    }

    // Stairs straight out toward the sidewalk, ~17.5 cm risers.
    buildSteps(lot, pa0, sb, FH, (st1 - st0) * 0.5f);
    const int n = std::max(3, int(std::ceil((FH - kCurbTop) / 0.18f)) - 1);
    const float run = 0.3f * float(n), as = pa0 - run;
    // Stepped cheek walls: three tiers per side, each with a slightly wider flat cap.
    struct Tier { float a0, a1, top; };
    const Tier tiers[3] = {{as - 0.12f, as + run * 0.34f, kCurbTop + 0.95f},
                           {as + run * 0.34f, as + run * 0.68f, kCurbTop + 1.7f},
                           {as + run * 0.68f, pa0 + 0.35f, FH + 0.75f}};
    for (const glm::vec2& w : {glm::vec2(ow0, ow1), glm::vec2(iw0, iw1)}) {
        for (const Tier& t : tiers) {
            lotSolid(lot, t.a0, t.a1, kCurbTop, t.top - 0.07f, w.x, w.y, stucco, MAT_CONCRETE);
            lotSolid(lot, t.a0 - 0.04f, t.a1 + 0.04f, t.top - 0.07f, t.top, w.x - 0.04f, w.y + 0.04f, cap, MAT_CONCRETE);
        }
        // Blue flower pots on the top tier, as in the photo.
        glm::vec3 pot = lot.p((tiers[2].a0 + tiers[2].a1) * 0.5f - 0.2f, tiers[2].top, (w.x + w.y) * 0.5f);
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), pot), 0.11f, 0.14f, 0.22f, hexColor(0x2E5C9A), MAT_PAINT, 10);
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), pot + glm::vec3(0, 0.3f, 0)), {0.2f, 0.15f, 0.2f}, hexColor(0x4E7A3A), MAT_LEAVES, 8, 5);
    }

    // Concrete walk to the stairs and the garage apron.
    if (as > 0.05f) lotVisual(lot, 0.0f, as - 0.12f, kCurbTop, kCurbTop + 0.015f, st0, st1, kConcrete, MAT_CONCRETE);
    lotVisual(lot, 0.0f, pa0 + 0.28f, kCurbTop, kCurbTop + 0.015f, iw1 + 0.1f, b1 - 0.1f, kConcrete, MAT_CONCRETE);
    doors_.push_back({lot.p(SB - 0.4f, FH, db), lot.label, false});
    return {as, SB + D, gb};
}

// ============================================================================
// 801 North St: long one-storey building on a tall brick base, cream clapboard,
// red trim, iron-grille doors (Street View #12, #14).
// ============================================================================
World::HouseInfo World::buildCornerStore(const Lot& lot, const HouseSpec& h, Rng& rng) {
    const float SB = h.front + 0.4f, D = std::max(8.0f, h.depth - 0.4f);
    const float BASE = kCurbTop + 1.0f, WH = 3.0f;
    const float b0 = h.b0, b1 = h.b1, bc = (b0 + b1) * 0.5f;
    const glm::vec4 wall = h.wall, red = hexColor(0x8E2A2A), iron = hexColor(0x1C1C1E);
    glm::vec4 roof = h.roof ? hexColor(h.roof) : pick(rng, kRoofPalette);
    lotSolid(lot, SB, SB + D, kCurbTop, BASE, b0, b1, kBrick, MAT_BRICK);
    lotSolid(lot, SB, SB + D, BASE, BASE + WH, b0, b1, wall, MAT_SIDING);
    lotVisual(lot, SB - 0.03f, SB + D + 0.03f, BASE, BASE + 0.08f, b0 - 0.03f, b1 + 0.03f, red, MAT_PAINT);
    for (float bb : {b0, b1})
        for (float aa : {SB, SB + D}) lotVisual(lot, aa - 0.08f, aa + 0.08f, kCurbTop, BASE + WH, bb - 0.08f, bb + 0.08f, red, MAT_PAINT);
    lotRoof(lot, SB - 0.4f, SB + D + 0.4f, BASE + WH, b0 - 0.4f, b1 + 0.4f, 1.6f, true, true, roof, wall, 1.0f);
    // Street door with an iron security grille, and a second one on the side.
    for (float db : {bc - 1.2f, bc + 1.6f}) {
        lotVisual(lot, SB - 0.05f, SB, kCurbTop, kCurbTop + 2.5f, db - 0.6f, db + 0.6f, red, MAT_PAINT);
        lotVisual(lot, SB - 0.07f, SB, kCurbTop, kCurbTop + 2.3f, db - 0.45f, db + 0.45f, hexColor(0x3A2A20), MAT_WOOD);
        for (float bb = db - 0.4f; bb <= db + 0.41f; bb += 0.1f)
            lotVisual(lot, SB - 0.1f, SB - 0.07f, kCurbTop, kCurbTop + 2.3f, bb - 0.012f, bb + 0.012f, iron, MAT_METAL);
    }
    // Red-framed windows down both long sides (the 8th St side is the one you walk past).
    for (float a = SB + 1.8f; a < SB + D - 1.0f; a += 2.8f)
        for (float side : {0.0f, 1.0f}) {
            float bf = side > 0.5f ? b1 : b0, sgn = side > 0.5f ? 1.0f : -1.0f;
            lotVisual(lot, a - 0.55f, a + 0.55f, BASE + 0.4f, BASE + 2.3f, bf, bf + sgn * 0.03f, red, MAT_PAINT);
            lotVisual(lot, a - 0.45f, a + 0.45f, BASE + 0.5f, BASE + 2.2f, bf, bf + sgn * 0.05f, kGlass, MAT_GLASS);
        }
    doors_.push_back({lot.p(SB - 0.4f, kCurbTop, bc - 1.2f), lot.label, false});
    return {SB - 0.6f, SB + D, bc - 1.2f};
}

// ============================================================================
// The overgrown gap on the east side - and the future mall site.
// ============================================================================
void World::buildVacant(const Lot& lot, Rng& rng) {
    // 624 (Street View #15): a mowed lot behind chain-link with a FOR SALE sign, a big
    // bare tree at the front, a small cottage at the back - and an overgrown rear half.
    const float w = lot.width;
    glm::vec3 a = lot.p(lot.depth * 0.45f, 0.0f, 0.3f), b = lot.p(lot.depth - 0.4f, 0.0f, w - 0.3f);
    buildTallGrass(a.x, a.z, b.x, b.z, kCurbTop, 24.0f, rng);
    for (int i = 0; i < 3; ++i)
        buildBush(lot.p(rng.range(lot.depth * 0.5f, lot.depth - 3.0f), kCurbTop, rng.range(1.2f, w - 1.2f)), rng.range(0.5f, 0.85f), false, rng);
    buildLiveOak(lot.p(2.2f, kCurbTop, 1.6f), 1.1f, rng);
    {   // little cottage at the back of the lot
        const float c0 = lot.depth - 9.0f, c1 = lot.depth - 3.0f, cb0 = w * 0.35f, cb1 = w * 0.35f + 5.0f;
        glm::vec4 cw = hexColor(0xE9E2CF);
        lotSolid(lot, c0, c1, kCurbTop, kCurbTop + 3.0f, cb0, cb1, cw, MAT_SIDING);
        lotRoof(lot, c0 - 0.3f, c1 + 0.3f, kCurbTop + 3.0f, cb0 - 0.3f, cb1 + 0.3f, 1.6f, true, false, hexColor(0x5A4A42), cw, 0.8f);
        lotVisual(lot, c0 - 0.05f, c0, kCurbTop, kCurbTop + 2.1f, cb0 + 2.0f, cb0 + 2.9f, hexColor(0x4A6A5A), MAT_WOOD);
    }
    glm::vec3 tire = lot.p(rng.range(lot.depth * 0.5f, lot.depth * 0.6f), kCurbTop, w * 0.2f);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), tire), 0.36f, 0.36f, 0.2f, hexColor(0x1A1A1A), MAT_FLAT, 12);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), tire + glm::vec3(0, 0.005f, 0)), 0.2f, 0.2f, 0.2f, hexColor(0x3B3226), MAT_DIRT, 10);
    collider(tire - glm::vec3(0.36f, 0, 0.36f), tire + glm::vec3(0.36f, 0.2f, 0.36f), glm::vec3(0.1f), COL_SOLID);
    // Abandoned couch out in the long grass (hide under it or sit on it).
    float ca = lot.depth * 0.55f, cb = w * 0.6f;
    glm::vec4 couch = hexColor(0x7A6A3A);
    lotSolid(lot, ca - 0.45f, ca + 0.45f, kCurbTop + 0.25f, kCurbTop + 0.48f, cb - 1.0f, cb + 1.0f, couch, MAT_DIRT);
    lotSolid(lot, ca + 0.25f, ca + 0.45f, kCurbTop + 0.48f, kCurbTop + 0.95f, cb - 1.0f, cb + 1.0f, couch, MAT_DIRT);
    for (float s : {-1.0f, 0.8f})
        lotSolid(lot, ca - 0.45f, ca + 0.45f, kCurbTop + 0.48f, kCurbTop + 0.7f, cb + s, cb + s + 0.2f, couch, MAT_DIRT);
    for (float da : {-0.4f, 0.33f})
        for (float db : {-0.95f, 0.88f})
            lotSolid(lot, ca + da, ca + da + 0.07f, kCurbTop, kCurbTop + 0.25f, cb + db, cb + db + 0.07f, hexColor(0x3A2A1A), MAT_WOOD);
    // The real FOR SALE sign on the fence...
    buildSign(lot.p(0.6f, kCurbTop + 0.9f, w * 0.72f), lot.towardStreet(), 0.9f, 0.6f, {"FOR SALE", "LOT", "CALL NOW"},
              hexColor(0xF2F2F2), hexColor(0xB01E1E));
    // ...and STORY HOOK: the developer's sign. FUTURE(STORY): ground zero for the mall plot.
    buildSign(lot.p(3.0f, kCurbTop + 1.9f, w * 0.5f), lot.towardStreet(), std::min(2.8f, w - 0.6f), 1.6f,
              {"COMING SOON!", "THE SHOPPES AT", "SPANISH TOWN", "LUXURY LIFESTYLE MALL", "PELICAN STATE DEVELOPMENT LLC"},
              hexColor(0xF5F3EA), hexColor(0x8A1E3A));
}

// ============================================================================
// Fences. Picket / iron fences (~0.9-1.0 m) can be hopped with a jump+mantle;
// privacy fences (1.5-1.8 m) cannot.
// ============================================================================
void World::buildFence(glm::vec3 a, glm::vec3 b, float h, int style, const glm::vec4& color) {
    glm::vec3 d = b - a;
    d.y = 0.0f;
    float len = glm::length(d);
    if (len < 0.2f) return;
    glm::vec3 dir = d / len;
    glm::vec3 perp(-dir.z, 0.0f, dir.x);
    glm::vec3 adir = glm::abs(dir), aperp = glm::abs(perp);
    const float th = 0.05f;
    glm::vec3 mn = glm::min(a, b) - aperp * (th * 0.5f), mx = glm::max(a, b) + aperp * (th * 0.5f);
    mn.y = a.y;
    mx.y = a.y + h;
    collider(mn, mx, glm::vec3(color), COL_SOLID | COL_NO_CAMERA);

    auto boxAt = [&](const glm::vec3& c, float alongHalf, float perpHalf, float y0, float y1, const glm::vec4& col, int mat) {
        glm::vec3 hh = adir * alongHalf + aperp * perpHalf;
        visual(glm::vec3(c.x - hh.x, y0, c.z - hh.z), glm::vec3(c.x + hh.x, y1, c.z + hh.z), col, mat);
    };
    int posts = std::max(1, int(len / 2.4f));
    for (int i = 0; i <= posts; ++i) {
        glm::vec3 p = a + dir * (len * float(i) / float(posts));
        boxAt(p, 0.05f, 0.05f, a.y, a.y + h + 0.06f, style == FENCE_IRON ? color : color * 0.92f, style == FENCE_IRON ? MAT_METAL : MAT_WOOD);
    }
    glm::vec3 mid = (a + b) * 0.5f;
    if (style == FENCE_PRIVACY) {
        boxAt(mid, len * 0.5f, 0.02f, a.y, a.y + h, color, MAT_WOOD);
        boxAt(mid, len * 0.5f, 0.035f, a.y + h - 0.06f, a.y + h + 0.01f, color * 0.85f, MAT_WOOD);
    } else if (style == FENCE_PICKET) {
        for (float y : {0.22f, 0.7f}) boxAt(mid + perp * 0.025f, len * 0.5f, 0.012f, a.y + h * y, a.y + h * y + 0.06f, color * 0.95f, MAT_FLAT);
        int i = 0;
        for (float t = 0.07f; t < len; t += 0.14f, ++i)
            boxAt(a + dir * t, 0.04f, 0.011f, a.y + 0.04f, a.y + h - ((i & 1) ? 0.04f : 0.0f), color, MAT_FLAT);
    } else if (style == FENCE_CHAIN) {   // posts, top rail and a wire mesh
        boxAt(mid, len * 0.5f, 0.02f, a.y + h - 0.04f, a.y + h, color, MAT_METAL);
        for (float t = 0.04f; t < len; t += 0.08f) boxAt(a + dir * t, 0.003f, 0.003f, a.y, a.y + h - 0.04f, color * 0.85f, MAT_METAL);
        for (float y = 0.1f; y < h - 0.05f; y += 0.1f) boxAt(mid, len * 0.5f, 0.003f, a.y + y, a.y + y + 0.006f, color * 0.85f, MAT_METAL);
    } else {
        for (float y : {0.1f, 0.9f}) boxAt(mid, len * 0.5f, 0.012f, a.y + h * y, a.y + h * y + 0.025f, color, MAT_METAL);
        for (float t = 0.06f; t < len; t += 0.12f) boxAt(a + dir * t, 0.009f, 0.009f, a.y, a.y + h, color, MAT_METAL);
    }
}

// ============================================================================
// Vegetation
// ============================================================================
// Live oak: colliders and stealth zones are per tree; the geometry is one of four
// shared variants, instanced with a random yaw and a horizontal scale.
void World::buildLiveOak(const glm::vec3& base, float s, Rng& rng) {
    const float H = 2.6f;          // height of the crotch platform the cat can sit in
    const float tr = 0.3f * s;
    collider(base + glm::vec3(-tr, 0.0f, -tr), base + glm::vec3(tr, H - 0.18f, tr), glm::vec3(kBark), COL_SOLID | COL_CLIMBABLE);
    collider(base + glm::vec3(-0.75f, H - 0.18f, -0.75f), base + glm::vec3(0.75f, H, 0.75f), glm::vec3(kBark), COL_SOLID);
    zone(base + glm::vec3(-4.0f * s, 0.0f, -4.0f * s), base + glm::vec3(4.0f * s, H - 0.2f, 4.0f * s), ZoneType::Shade, glm::vec3(kLeaf));
    zone(base + glm::vec3(-1.0f, H - 0.1f, -1.0f), base + glm::vec3(1.0f, H + 1.6f, 1.0f), ZoneType::Bush, glm::vec3(kLeaf));
    if (oakProtos_.empty())
        for (uint32_t v = 0; v < 4; ++v) {
            Rng vr(7000 + v);
            oakProtos_.push_back(makeProto([&] { buildOakGeometry(vr); }));
        }
    burnOakDraws(rng);
    const uint32_t h = posHash(base, 1);
    const size_t v = size_t(h % oakProtos_.size());
    glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1.0f), base), hash01(h) * 2.0f * PI, UP);
    addInstance(oakProtos_[v], glm::scale(m, glm::vec3(s, 1.0f, s)), glm::vec4(0.0f), false);   // crotch stays at H
}

void World::buildOakGeometry(Rng& rng) {
    const glm::vec3 base(0.0f);
    const float H = 2.6f;
    mesh_.cylinder(glm::mat4(1.0f), 0.45f, 0.3f, H, kBark, MAT_DIRT, 8);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), glm::vec3(0, H - 0.2f, 0)), 0.78f, 0.62f, 0.2f, kBark, MAT_DIRT, 8);
    const int limbs = 5;
    for (int i = 0; i < limbs; ++i) {
        float ang = 2.0f * PI * float(i) / float(limbs) + rng.range(-0.3f, 0.3f);
        float reach = rng.range(3.0f, 4.8f);
        glm::vec3 dir(std::cos(ang), 0.0f, std::sin(ang));
        glm::vec3 a0 = base + glm::vec3(0, H - 0.1f, 0);
        glm::vec3 mid = base + dir * (reach * 0.5f) + glm::vec3(0, H + rng.range(0.5f, 1.1f), 0);
        glm::vec3 tip = base + dir * reach + glm::vec3(0, H + rng.range(1.5f, 2.6f), 0);
        mesh_.limb(a0, mid, 0.26f, 0.18f, kBark, MAT_DIRT, 6);
        mesh_.limb(mid, tip, 0.18f, 0.07f, kBark, MAT_DIRT, 6);
        for (int k = 0; k < 4; ++k) {   // Spanish moss
            glm::vec3 p = glm::mix(mid, tip, rng.range(0.0f, 1.0f));
            float l = rng.range(0.5f, 1.3f);
            beam(p, p - glm::vec3(rng.range(-0.1f, 0.1f), l, rng.range(-0.1f, 0.1f)), 0.07f, kMoss, MAT_LEAVES);
        }
        if (rng.chance(0.35f)) {   // Mardi Gras beads caught in the branches
            const uint32_t cols[3] = {0x6A2C9A, 0x1E9A44, 0xE6B422};
            glm::vec3 p0 = glm::mix(mid, tip, 0.2f), p1 = glm::mix(mid, tip, 0.75f);
            glm::vec4 col = hexColor(cols[rng.irange(0, 2)]);
            glm::vec3 prev = p0;
            for (int k = 1; k <= 10; ++k) {
                float t = float(k) / 10.0f;
                glm::vec3 p = glm::mix(p0, p1, t) - glm::vec3(0, 0.7f * 4.0f * t * (1.0f - t), 0);
                beam(prev, p, 0.03f, col, MAT_PAINT);
                prev = p;
            }
        }
    }
    for (int i = 0; i < 10; ++i) {
        glm::vec3 c = base + glm::vec3(rng.range(-3.8f, 3.8f), H + rng.range(1.9f, 3.6f), rng.range(-3.8f, 3.8f));
        float r = rng.range(1.6f, 2.4f);
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), c), {r, r * 0.6f, r}, jitter(kLeaf, rng, 0.15f), MAT_LEAVES, 9, 6);
    }
}

// Crape myrtle: three shape variants; blooms are white in the prototype and tinted per tree.
void World::buildCrapeMyrtle(const glm::vec3& base, Rng& rng) {
    const uint32_t blooms[] = {0xE07AAE, 0xB07AD0, 0xF2EEF0, 0xD9485F};
    glm::vec4 bloom = hexColor(blooms[rng.irange(0, 3)]);
    collider(base + glm::vec3(-0.25f, 0, -0.25f), base + glm::vec3(0.25f, 2.0f, 0.25f), glm::vec3(0.61f, 0.52f, 0.44f), COL_SOLID);
    zone(base + glm::vec3(-1.6f, 0, -1.6f), base + glm::vec3(1.6f, 2.2f, 1.6f), ZoneType::Shade, glm::vec3(bloom));
    if (crapeProtos_.empty())
        for (uint32_t v = 0; v < 3; ++v) {
            Rng vr(7100 + v);
            crapeProtos_.push_back(makeProto([&] { buildCrapeGeometry(vr); }));
        }
    burnDraws(rng, 3 + 5 * 5);   // stems + bloom clumps
    const uint32_t h = posHash(base, 2);
    glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1.0f), base), hash01(h) * 2.0f * PI, UP);
    addInstance(crapeProtos_[h % crapeProtos_.size()], m, glm::vec4(glm::vec3(bloom), 1.0f), false);
}

void World::buildCrapeGeometry(Rng& rng) {
    const glm::vec4 bark = hexColor(0x9C8470), white(1.0f);
    for (int i = 0; i < 3; ++i) {
        float ang = float(i) * 2.1f + rng.range(0.0f, 0.5f);
        glm::vec3 d(std::cos(ang), 0, std::sin(ang));
        mesh_.limb(d * 0.08f, d * 0.6f + glm::vec3(0, 2.3f, 0), 0.06f, 0.035f, bark, MAT_FLAT, 5);
    }
    for (int i = 0; i < 5; ++i) {
        glm::vec3 c(rng.range(-0.8f, 0.8f), rng.range(2.4f, 3.3f), rng.range(-0.8f, 0.8f));
        float r = rng.range(0.8f, 1.1f);
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), c), {r, r * 0.75f, r}, white, MAT_LEAVES, 8, 6);
    }
}

// Bushes: unit-radius variants (azalea flowers white, tinted per bush), scaled to size.
void World::buildBush(const glm::vec3& base, float r, bool azalea, Rng& rng) {
    glm::vec4 green = azalea ? hexColor(0x3F6B35) : hexColor(0x355E2E);
    // Bushes are NOT solid: the cat pushes into them and becomes very hard to see.
    zone(base - glm::vec3(r * 1.05f, 0.0f, r * 1.05f), base + glm::vec3(r * 1.05f, r * 1.45f, r * 1.05f), ZoneType::Bush, glm::vec3(green));
    std::vector<int>& protos = bushProtos_[azalea ? 1 : 0];
    if (protos.empty())
        for (uint32_t v = 0; v < 3; ++v) {
            Rng vr(7200 + v + (azalea ? 10u : 0u));
            protos.push_back(makeProto([&] { buildBushGeometry(azalea, vr); }));
        }
    burnDraws(rng, 4 * 7);   // leaf clumps
    glm::vec4 fc(0.0f);
    if (azalea) {
        const uint32_t cols[] = {0xF06AA8, 0xF7F0F4, 0xD13D8C};
        fc = hexColor(cols[rng.irange(0, 2)]);
        burnDraws(rng, 12 * 2);   // flower positions
    }
    const uint32_t h = posHash(base, 3);
    glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1.0f), base), hash01(h) * 2.0f * PI, UP);
    addInstance(protos[h % protos.size()], glm::scale(m, glm::vec3(r)), azalea ? glm::vec4(glm::vec3(fc), 1.0f) : glm::vec4(0.0f), false);
}

void World::buildBushGeometry(bool azalea, Rng& rng) {
    const glm::vec4 green = azalea ? hexColor(0x3F6B35) : hexColor(0x355E2E);
    for (int i = 0; i < 4; ++i) {
        glm::vec3 c(rng.range(-0.45f, 0.45f), rng.range(0.55f, 0.8f), rng.range(-0.45f, 0.45f));
        glm::vec3 rad(rng.range(0.6f, 0.85f), rng.range(0.5f, 0.7f), rng.range(0.6f, 0.85f));
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), c), rad, jitter(green, rng, 0.12f), MAT_LEAVES, 8, 5);
    }
    if (azalea)
        for (int i = 0; i < 12; ++i) {
            float th = rng.range(0.0f, 2.0f * PI), ph = rng.range(0.2f, 1.3f);
            glm::vec3 d(std::sin(ph) * std::cos(th), std::cos(ph), std::sin(ph) * std::sin(th));
            mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.6f, 0) + d * 0.78f), glm::vec3(0.14f), glm::vec4(1.0f), MAT_FLAT, 5, 3);
        }
}

void World::buildTallGrass(float x0, float z0, float x1, float z1, float baseY, float density, Rng& rng) {
    if (x0 > x1) std::swap(x0, x1);
    if (z0 > z1) std::swap(z0, z1);
    int n = int((x1 - x0) * (z1 - z0) * density);
    glm::vec4 g = hexColor(0x6E8F3A), straw = hexColor(0xB3A35A);
    mesh_.layer = 1;   // blades are only drawn near the camera; the zone still hides the cat at any distance
    for (int i = 0; i < n; ++i) {
        float x = rng.range(x0, x1), z = rng.range(z0, z1);
        float h = rng.range(0.35f, 0.7f), ang = rng.range(0.0f, 2.0f * PI), bw = rng.range(0.025f, 0.05f);
        glm::vec3 lean(rng.range(-0.15f, 0.15f) * h, 0, rng.range(-0.15f, 0.15f) * h);
        glm::vec3 p0(x - std::cos(ang) * bw, baseY, z - std::sin(ang) * bw);
        glm::vec3 p1(x + std::cos(ang) * bw, baseY, z + std::sin(ang) * bw);
        glm::vec3 tip = glm::vec3(x, baseY + h, z) + lean;
        glm::vec4 c = glm::mix(g, straw, rng.range(0.0f, 0.7f));
        glm::vec3 nrm(0, 1, 0);
        mesh_.vertex(p0, nrm, c, {0, 0}, MAT_BLADE);
        mesh_.vertex(p1, nrm, c, {1, 0}, MAT_BLADE);
        mesh_.vertex(tip, nrm, c, {0.5f, 1}, MAT_BLADE);
    }
    mesh_.layer = 0;
    zone({x0, baseY, z0}, {x1, baseY + 0.55f, z1}, ZoneType::TallGrass, glm::vec3(0.55f, 0.6f, 0.3f));
}

// ============================================================================
// Parked cars: the cat must crouch (Ctrl/C) to fit under them (0.22 m clearance).
// ============================================================================
// Cars: one prototype per body type with white paint, tinted per car; colliders per car.
void World::buildCar(const glm::vec3& c, bool facingSouth, const glm::vec4& color, int type) {
    if (carProtos_[type] < 0) carProtos_[type] = makeProto([&] { buildCarGeometry(glm::vec3(0.0f), false, glm::vec4(1.0f), type); });
    collidersOnly([&] { buildCarGeometry(c, facingSouth, color, type); });
    glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1.0f), c), facingSouth ? PI : 0.0f, UP);
    addInstance(carProtos_[type], m, glm::vec4(glm::vec3(color), 1.0f), false);
}

void World::buildCarGeometry(const glm::vec3& c, bool facingSouth, const glm::vec4& color, int type) {
    const float Lc = type == 1 ? 5.0f : (type == 2 ? 4.4f : 4.6f), Wc = 1.8f;
    const float y0 = c.y, bot = y0 + 0.22f, top = y0 + (type == 1 ? 0.95f : 0.85f);
    const float dir = facingSouth ? 1.0f : -1.0f;
    auto Z = [&](float u) { return c.z + dir * u; };   // u = metres toward the front
    auto ubox = [&](float x0, float x1, float ya, float yb, float u0, float u1, const glm::vec4& col, int mat, bool isSolid) {
        glm::vec3 mn(c.x + x0, ya, std::min(Z(u0), Z(u1))), mx(c.x + x1, yb, std::max(Z(u0), Z(u1)));
        if (isSolid) solid(mn, mx, col, mat);
        else visual(mn, mx, col, mat);
    };
    ubox(-Wc / 2, Wc / 2, bot, top, -Lc / 2, Lc / 2, color, MAT_PAINT, true);
    glm::vec4 chrome = hexColor(0xB8BCC0), black = hexColor(0x141414);
    ubox(-Wc / 2 + 0.05f, Wc / 2 - 0.05f, bot - 0.02f, bot + 0.16f, Lc / 2, Lc / 2 + 0.07f, chrome, MAT_METAL, false);
    ubox(-Wc / 2 + 0.05f, Wc / 2 - 0.05f, bot - 0.02f, bot + 0.16f, -Lc / 2 - 0.07f, -Lc / 2, chrome, MAT_METAL, false);
    for (float sx : {-1.0f, 1.0f}) {
        ubox(sx * 0.62f - 0.15f, sx * 0.62f + 0.15f, top - 0.2f, top - 0.08f, Lc / 2, Lc / 2 + 0.01f, hexColor(0xFFF4C8), MAT_UNLIT, false);
        ubox(sx * 0.65f - 0.12f, sx * 0.65f + 0.12f, top - 0.2f, top - 0.08f, -Lc / 2 - 0.01f, -Lc / 2, hexColor(0xC81E1E), MAT_UNLIT, false);
    }
    for (float sx : {-1.0f, 1.0f})
        for (float su : {-1.0f, 1.0f}) {
            float u = su * (Lc / 2 - 0.85f);
            glm::vec3 wc(c.x + sx * (Wc / 2 - 0.11f), y0 + 0.3f, Z(u));
            glm::mat4 m = glm::translate(glm::mat4(1.0f), wc + glm::vec3(sx * 0.12f, 0, 0));
            m = glm::rotate(m, sx * PI * 0.5f, glm::vec3(0, 0, 1));
            mesh_.cylinder(m, 0.3f, 0.3f, 0.24f, black, MAT_FLAT, 12);
            glm::mat4 hub = glm::translate(glm::mat4(1.0f), wc + glm::vec3(sx * 0.125f, 0, 0));
            hub = glm::rotate(hub, -sx * PI * 0.5f, glm::vec3(0, 0, 1));
            mesh_.cylinder(hub, 0.16f, 0.14f, 0.01f, chrome, MAT_METAL, 10);
            collider(wc - glm::vec3(0.12f, 0.3f, 0.3f), wc + glm::vec3(0.12f, 0.3f, 0.3f), glm::vec3(black), COL_SOLID);
        }
    float cu0, cu1;
    if (type == 0) { cu0 = -1.15f; cu1 = 0.8f; }
    else if (type == 2) { cu0 = -Lc / 2 + 0.15f; cu1 = 0.9f; }   // SUV / wagon
    else { cu0 = 0.1f; cu1 = 1.35f; }                           // pickup
    float ch = type == 2 ? 0.6f : 0.5f;
    ubox(-Wc / 2 + 0.12f, Wc / 2 - 0.12f, top, top + ch, cu0, cu1, kGlass, MAT_GLASS, true);
    ubox(-Wc / 2 + 0.1f, Wc / 2 - 0.1f, top + ch, top + ch + 0.06f, cu0 - 0.04f, cu1 + 0.04f, color, MAT_PAINT, false);
    for (float sx : {-1.0f, 1.0f})
        for (float uu : {cu0, cu1})
            ubox(sx * (Wc / 2 - 0.13f) - 0.03f, sx * (Wc / 2 - 0.13f) + 0.03f, top, top + ch, uu - 0.04f, uu + 0.04f, color, MAT_PAINT, false);
    if (type == 1) {   // pickup bed walls - hop in!
        for (float sx : {-1.0f, 1.0f})
            ubox(sx * Wc / 2 - (sx > 0 ? 0.06f : 0.0f), sx * Wc / 2 + (sx < 0 ? 0.06f : 0.0f), top, top + 0.38f, -Lc / 2, 0.05f, color, MAT_PAINT, true);
        ubox(-Wc / 2, Wc / 2, top, top + 0.38f, -Lc / 2, -Lc / 2 + 0.06f, color, MAT_PAINT, true);
    }
}

void World::buildCars(Rng& rng) {
    // N 8th is one-way northbound with parking on the east side only (Street View).
    // Cars and colours as parked in the Street View walk (type 0 sedan, 1 pickup, 2 SUV/wagon).
    const float laneX = kRoadHalf - 1.05f;
    struct P { float z; uint32_t color; int type; };
    const P cars[] = {{20.0f, 0x4A5058, 2}, {26.5f, 0xC9CDD2, 0}, {36.0f, 0xEDEDED, 2}, {92.0f, 0x6B6F74, 0},
                      {98.5f, 0x2E3A30, 2}, {116.0f, 0xB0201E, 2}, {128.0f, 0xC9B48A, 0}, {198.0f, 0x1E1F22, 2}};
    for (const P& c : cars) buildCar({laneX, 0.0f, c.z}, false, hexColor(c.color), c.type);
    // N 9th is one-way southbound; a few cars along its west curb.
    int i = 0;
    for (float z : {49.0f, 122.0f, 180.0f})
        buildCar({kNinthX - laneX, 0.0f, z}, true, hexColor(kCarPalette[size_t(i++) % 8]), rng.irange(0, 2));
}

void World::buildStreetTrees(Rng& rng) {
    // Positions from the Street View walk.
    const float sx = (kRoadHalf + 0.15f + kStripOuter) * 0.5f;   // centre of the grass strip
    // West strip: the big live oaks by Spanish Town Rd and in front of 721, plus crape myrtles.
    // The z = 12 oak is right across from the spawn point (every live oak is climbable).
    for (float z : {12.0f, 40.0f, 62.0f}) buildLiveOak({-sx, kCurbTop, z}, z == 40.0f ? 1.2f : 1.0f, rng);
    for (float z : {95.0f, 150.0f, 195.0f}) buildCrapeMyrtle({-sx, kCurbTop, z}, rng);
    // East strip: crape myrtles flanking the 742 apartments, an oak mid-block.
    for (float z : {21.0f, 31.0f, 100.0f, 165.0f}) buildCrapeMyrtle({sx, kCurbTop, z}, rng);
    buildLiveOak({sx, kCurbTop, 118.0f}, 1.0f, rng);
    // Two tall Italian cypresses beside 630 (Street View #16, #33).
    for (float z : {162.5f, 165.0f}) {
        glm::vec3 b(9.5f, kCurbTop, z);
        mesh_.limb(b, b + glm::vec3(0, 1.0f, 0), 0.12f, 0.1f, kBark, MAT_DIRT, 6);
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), b + glm::vec3(0, 4.2f, 0)), {0.75f, 3.6f, 0.75f}, hexColor(0x2C4A2A), MAT_LEAVES, 8, 8);
        collider(b - glm::vec3(0.3f, 0, 0.3f), b + glm::vec3(0.3f, 2.0f, 0.3f), glm::vec3(kLeaf), COL_SOLID);
    }
    // N 9th.
    for (float z : {59.0f, 134.0f}) buildLiveOak({kNinthX - sx, kCurbTop, z}, rng.range(0.85f, 1.0f), rng);
    for (float z : {99.0f, 175.0f}) buildCrapeMyrtle({kNinthX - sx, kCurbTop, z}, rng);
    // Wooded strip between N 9th and I-110.
    const float beltW = kNinthX + kRoadHalf + kWalkW + 1.5f;
    for (float z = -30.0f; z < L + 30.0f; z += rng.range(8.0f, 12.0f)) {
        if (std::fabs(z) < 7.0f || std::fabs(z - L) < 9.0f) continue;   // keep the cross streets clear
        buildLiveOak({rng.range(beltW, kI110West - 2.0f), kCurbTop, z}, rng.range(0.8f, 1.1f), rng);
    }
}

// Wooden utility poles and overhead lines down the west strip, with cobra-head
// street lights on some poles (as in Street View #29-#35).
void World::buildUtilityPoles() {
    const float x = kPoleX;
    const glm::vec4 wood = hexColor(0x5E5143), wire = hexColor(0x1A1A1A), metal = hexColor(0x8A8D90);
    const float H = 10.0f;
    std::vector<glm::vec3> prevEnds;
    for (float z : kPoleZ) {
        glm::vec3 b(x, kCurbTop, z);
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), b), 0.15f, 0.12f, H, wood, MAT_WOOD, 7);
        collider(b - glm::vec3(0.14f, 0, 0.14f), b + glm::vec3(0.14f, H, 0.14f), glm::vec3(wood), COL_SOLID);
        visual(b + glm::vec3(-1.1f, H - 0.6f, -0.06f), b + glm::vec3(1.1f, H - 0.48f, 0.06f), wood, MAT_WOOD);
        if (z == 107.0f)
            mesh_.cylinder(glm::translate(glm::mat4(1.0f), b + glm::vec3(0.3f, H - 2.2f, 0)), 0.22f, 0.22f, 0.8f,
                           hexColor(0x8C9196), MAT_METAL, 8);   // transformer can
        std::vector<glm::vec3> ends = {b + glm::vec3(-1.0f, H - 0.45f, 0), b + glm::vec3(0.0f, H - 0.45f, 0),
                                       b + glm::vec3(1.0f, H - 0.45f, 0)};
        if (!prevEnds.empty())
            for (size_t k = 0; k < ends.size(); ++k) {
                glm::vec3 prev = prevEnds[k];
                for (int s = 1; s <= 10; ++s) {
                    float t = float(s) / 10.0f;
                    glm::vec3 p = glm::mix(prevEnds[k], ends[k], t) - glm::vec3(0, 0.8f * 4.0f * t * (1.0f - t), 0);
                    beam(prev, p, 0.025f, wire, MAT_FLAT);
                    prev = p;
                }
            }
        prevEnds = ends;
        bool lamp = false;
        for (float lz : kLampZ) lamp |= lz == z;
        if (lamp) {   // cobra-head: a curved arm out over the street and a lamp housing
            glm::vec3 a0 = b + glm::vec3(0.1f, kLampHeight - 0.5f, 0), a1 = b + glm::vec3(0.8f, kLampHeight + 0.15f, 0);
            glm::vec3 head = b + glm::vec3(kLampArm, kLampHeight, 0);
            mesh_.limb(a0, a1, 0.04f, 0.035f, metal, MAT_METAL, 6);
            mesh_.limb(a1, head - glm::vec3(0.25f, -0.05f, 0), 0.035f, 0.03f, metal, MAT_METAL, 6);
            mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), head + glm::vec3(0, 0.06f, 0)), {0.32f, 0.1f, 0.16f}, metal, MAT_METAL, 8, 5);
            mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), head - glm::vec3(0, 0.02f, 0)), {0.24f, 0.05f, 0.12f},
                            hexColor(0xFFF4D0), MAT_GLOW, 8, 4);   // the lens: glows at night
        }
    }
    // Mid-block ONE WAY sign on the west strip (Street View #8): 8th runs north.
    buildCornerSign({-((kRoadHalf + 0.15f + kStripOuter) * 0.5f) + 0.3f, kCurbTop, 80.0f}, {0, 0, 1}, "", "", false, {0, 0, -1});
}

// ============================================================================
// Props
// ============================================================================
void World::buildFlamingo(const glm::vec3& base, float yaw, float s) {
    if (flamingoProto_ < 0) flamingoProto_ = makeProto([&] { buildFlamingoGeometry(); });
    glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1.0f), base), yaw, UP);
    addInstance(flamingoProto_, glm::scale(m, glm::vec3(s)), glm::vec4(0.0f), true);
}

void World::buildFlamingoGeometry() {
    const glm::vec3 base(0.0f);
    const float yaw = 0.0f, s = 1.0f;
    glm::mat4 R = glm::rotate(glm::translate(glm::mat4(1.0f), base), yaw, UP);
    auto P = [&](float x, float y, float z) { return glm::vec3(R * glm::vec4(glm::vec3(x, y, z) * s, 1.0f)); };
    auto M = [&](float x, float y, float z) { return glm::translate(R, glm::vec3(x, y, z) * s); };
    glm::vec4 pink = hexColor(0xFF5FA2), dark = hexColor(0xE0407F), leg = hexColor(0x5A5A5A);
    mesh_.limb(P(-0.03f, 0, 0), P(-0.03f, 0.45f, 0), 0.007f * s, 0.007f * s, leg, MAT_METAL, 4);
    mesh_.limb(P(0.03f, 0, 0.03f), P(0.03f, 0.45f, 0), 0.007f * s, 0.007f * s, leg, MAT_METAL, 4);
    mesh_.ellipsoid(glm::rotate(M(0, 0.53f, 0), 0.25f, glm::vec3(1, 0, 0)), glm::vec3(0.09f, 0.08f, 0.17f) * s, pink, MAT_PAINT, 10, 7);
    for (float sx : {-1.0f, 1.0f})
        mesh_.ellipsoid(M(sx * 0.065f, 0.55f, -0.02f), glm::vec3(0.03f, 0.06f, 0.13f) * s, dark, MAT_PAINT, 8, 5);
    mesh_.ellipsoid(M(0, 0.57f, -0.17f), glm::vec3(0.05f, 0.03f, 0.07f) * s, dark, MAT_PAINT, 6, 4);
    glm::vec3 neck[] = {P(0, 0.57f, 0.13f), P(0, 0.68f, 0.17f), P(0, 0.80f, 0.12f), P(0, 0.90f, 0.08f), P(0, 0.97f, 0.11f)};
    for (int i = 0; i < 4; ++i) mesh_.limb(neck[i], neck[i + 1], 0.024f * s, 0.02f * s, pink, MAT_PAINT, 6);
    mesh_.ellipsoid(M(0, 0.98f, 0.14f), glm::vec3(0.032f, 0.03f, 0.042f) * s, pink, MAT_PAINT, 8, 5);
    mesh_.limb(P(0, 0.975f, 0.17f), P(0, 0.945f, 0.215f), 0.012f * s, 0.006f * s, hexColor(0xF2E4D0), MAT_FLAT, 5);
    mesh_.limb(P(0, 0.945f, 0.215f), P(0, 0.925f, 0.228f), 0.006f * s, 0.002f * s, hexColor(0x111111), MAT_FLAT, 5);
    for (float sx : {-1.0f, 1.0f}) {
        glm::vec3 e = P(sx * 0.028f, 0.99f, 0.15f);
        visual(e - glm::vec3(0.006f), e + glm::vec3(0.006f), hexColor(0x111111), MAT_FLAT);
    }
    // Lawn flamingos are not solid (thin wire legs) - the cat weaves through the flock.
}

void World::buildSign(const glm::vec3& center, const glm::vec3& normal, float w, float h,
                      const std::vector<std::string>& lines, const glm::vec4& board, const glm::vec4& ink) {
    glm::vec3 n = glm::normalize(normal);
    glm::vec3 right = glm::cross(-n, UP);
    glm::vec3 ar = glm::abs(right), an = glm::abs(n);
    glm::vec3 half = ar * (w * 0.5f) + an * 0.03f + UP * (h * 0.5f);
    solid(center - half, center + half, board, MAT_FLAT, COL_SOLID);
    for (float sgn : {-1.0f, 1.0f}) {
        glm::vec3 pc = center + right * (sgn * (w * 0.5f - 0.15f)) - n * 0.06f;
        glm::vec3 ph = ar * 0.05f + an * 0.05f;
        solid(glm::vec3(pc.x - ph.x, kCurbTop, pc.z - ph.z), glm::vec3(pc.x + ph.x, center.y + h * 0.5f, pc.z + ph.z), kFenceWood, MAT_WOOD);
    }
    float lineH = h / float(lines.size());
    for (size_t i = 0; i < lines.size(); ++i) {
        float px = std::min(lineH * 0.8f / 7.0f, w * 0.92f / (6.0f * float(lines[i].size())));
        float tw = textWidth(lines[i], px) - px;
        glm::vec3 origin = center + n * 0.035f - right * (tw * 0.5f) + UP * (h * 0.5f - lineH * float(i) - (lineH - 7.0f * px) * 0.5f);
        detailText( origin, right, -UP, px, lines[i], ink, MAT_FLAT);
    }
}

// Corner pole: Spanish Town's red street-name blades, optional stop sign facing
// 'facing', optional ONE WAY sign whose arrow points along 'oneWay'.
void World::buildCornerSign(const glm::vec3& base, const glm::vec3& facing, const std::string& street1,
                            const std::string& street2, bool stop, const glm::vec3& oneWay) {
    const glm::vec4 metal = hexColor(0x8A8D90), red = hexColor(0xB3202A), white = hexColor(0xF5F5F5), black = hexColor(0x111111);
    solid(base + glm::vec3(-0.03f, 0, -0.03f), base + glm::vec3(0.03f, 3.2f, 0.03f), metal, MAT_METAL, COL_SOLID | COL_NO_CAMERA);
    glm::vec3 f = glm::normalize(facing);
    glm::vec3 right = glm::cross(-f, UP);
    if (stop) {
        glm::vec3 c = base + glm::vec3(0, 2.0f, 0) + f * 0.04f;
        glm::mat4 m = glm::rotate(frameAlong(c - f * 0.02f, c + f * 0.02f, nullptr), PI / 8.0f, UP);
        mesh_.cylinder(m, 0.4f, 0.4f, 0.025f, white, MAT_FLAT, 8);
        m = glm::rotate(frameAlong(c, c + f * 0.03f, nullptr), PI / 8.0f, UP);
        mesh_.cylinder(m, 0.37f, 0.37f, 0.012f, hexColor(0xC0161C), MAT_FLAT, 8);
        float px = 0.022f, tw = textWidth("STOP", px) - px;
        detailText( c + f * 0.045f - right * (tw * 0.5f) + UP * (3.5f * px), right, -UP, px, "STOP", white, MAT_UNLIT);
    }
    if (glm::length(oneWay) > 0.5f) {   // ONE WAY: white panel, black field, white arrow; readable from both sides
        glm::vec3 d = glm::normalize(oneWay);
        glm::vec3 nrm = glm::normalize(glm::cross(d, UP));
        glm::vec3 c = base + glm::vec3(0, 2.55f, 0);
        glm::vec3 hh = glm::abs(d) * 0.45f + glm::abs(nrm) * 0.012f + UP * 0.15f;
        visual(c - hh, c + hh, white, MAT_FLAT);
        for (float sgn : {1.0f, -1.0f}) {
            glm::vec3 n2 = nrm * sgn, r2 = glm::cross(-n2, UP);
            glm::vec3 o = c + n2 * 0.014f;
            glm::vec3 fh = glm::abs(d) * 0.42f + UP * 0.13f + glm::abs(n2) * 0.002f;
            visual(o - fh, o + fh, black, MAT_FLAT);
            glm::vec3 o2 = o + n2 * 0.006f;
            beam(o2 - d * 0.36f - UP * 0.04f, o2 + d * 0.22f - UP * 0.04f, 0.05f, white, MAT_UNLIT);
            mesh_.triangle(o2 + d * 0.36f - UP * 0.04f, o2 + d * 0.2f + UP * 0.05f, o2 + d * 0.2f - UP * 0.13f, white, MAT_UNLIT);
            float px = 0.011f, tw = textWidth("ONE WAY", px) - px;
            detailText( o2 - r2 * (tw * 0.5f) + UP * 0.12f, r2, -UP, px, "ONE WAY", white, MAT_UNLIT);
        }
    }
    auto blade = [&](const glm::vec3& along, float y, const std::string& name, bool sub) {
        glm::vec3 cc = base + glm::vec3(0, y, 0);
        glm::vec3 nrm = glm::normalize(glm::cross(along, UP));
        glm::vec3 hh = glm::abs(along) * 0.6f + glm::abs(nrm) * 0.012f + UP * 0.09f;
        visual(cc - hh, cc + hh, red, MAT_FLAT);
        float p = std::min(0.017f, 1.1f / (6.0f * float(name.size())));
        float w = textWidth(name, p) - p;
        for (float sgn : {1.0f, -1.0f}) {
            glm::vec3 n2 = nrm * sgn, r2 = glm::cross(-n2, UP);
            glm::vec3 o = cc + n2 * 0.014f;
            detailText( o - r2 * (w * 0.5f) + UP * (sub ? 0.075f : 3.5f * p), r2, -UP, p, name, white, MAT_UNLIT);
            if (sub) {   // the little "SPANISH TOWN" under the name, as on the real signs
                float sp = 0.0065f, sw = textWidth("SPANISH TOWN", sp) - sp;
                detailText( o - r2 * (sw * 0.5f) - UP * 0.035f, r2, -UP, sp, "SPANISH TOWN", white, MAT_UNLIT);
            }
        }
    };
    if (!street1.empty()) blade(glm::vec3(0, 0, 1), 2.95f, street1, true);    // N-S street
    if (!street2.empty()) blade(glm::vec3(1, 0, 0), 3.15f, street2, false);   // E-W street
}

// ============================================================================
// Backdrop, interstate, bounds, landmark
// ============================================================================
void World::buildBackdrop(Rng& rng) {
    // Simple houses on the neighbouring blocks (visual only; the boundary keeps the cat out).
    // FUTURE(MAP): these become real neighbouring blocks.
    const uint32_t pastel[] = {0xEE8CAE, 0xA98CD1, 0x9AD9B4, 0xF6DF77, 0x4FADB3, 0xF0826A, 0x8EC1E6, 0xEDEBE1, 0x8B98AE};
    auto house = [&](const Lot& l, float b0, float W, float D) {
        float FH = 0.7f, H = rng.range(3.0f, 3.6f);
        glm::vec4 wall = pick(rng, pastel);
        lotVisual(l, 0.0f, D, kCurbTop, FH, b0, b0 + W, hexColor(0x6A5A4A), MAT_BRICK);
        lotVisual(l, 0.0f, D, FH, FH + H, b0, b0 + W, wall, MAT_SIDING);
        lotRoof(l, -0.3f, D + 0.3f, FH + H, b0 - 0.3f, b0 + W + 0.3f, std::min(2.0f, W * 0.4f), true, rng.chance(0.3f),
                pick(rng, kRoofPalette), wall, 0.0f);
        lotVisual(l, -1.8f, 0.0f, FH - 0.1f, FH, b0, b0 + W, kPorchWood, MAT_WOOD);
        lotVisual(l, -1.7f, -1.6f, FH, FH + 2.5f, b0 + 0.1f, b0 + 0.2f, kTrim, MAT_FLAT);
        lotVisual(l, -1.7f, -1.6f, FH, FH + 2.5f, b0 + W - 0.2f, b0 + W - 0.1f, kTrim, MAT_FLAT);
        lotVisual(l, -0.04f, 0.0f, FH + 0.7f, FH + 2.3f, b0 + W * 0.25f - 0.4f, b0 + W * 0.25f + 0.4f, kGlass, MAT_GLASS);
        lotVisual(l, -0.05f, 0.0f, FH, FH + 2.2f, b0 + W * 0.7f - 0.45f, b0 + W * 0.7f + 0.45f, hexColor(0x5A3A2A), MAT_WOOD);
    };
    auto row = [&](const Lot& l, float s0, float s1) {
        for (float s = s0; s < s1 - 6.0f;) {
            float step = rng.range(9.0f, 13.0f), W = std::min(rng.range(5.0f, 8.5f), step - 2.0f);
            house(l, s + 1.0f, W, rng.range(10.0f, 14.0f));
            s += step;
        }
    };
    Lot l;
    l.width = 1.0f;
    l.depth = 14.0f;
    // North of Spanish Town Rd (facing south) and south of North St (facing north).
    const float nz = -kSTRHalf - kCrossStrip - kWalkW - 3.0f, sz = L + kNorthStHalf + kCrossStrip + kWalkW + 3.0f;
    for (glm::vec2 xr : {glm::vec2(-75.0f, -6.0f), glm::vec2(6.0f, kNinthX - 6.0f)}) {
        l.origin = {0.0f, nz}; l.aDir = {0, -1}; l.bDir = {1, 0}; row(l, xr.x, xr.y);
        l.origin = {0.0f, sz}; l.aDir = {0, 1}; l.bDir = {1, 0}; row(l, xr.x, xr.y);
    }
    // West side of Bungalow Ln (facing the lane).
    l.origin = {kLaneX - kLaneHalf - 2.5f, 0.0f}; l.aDir = {-1, 0}; l.bDir = {0, 1};
    row(l, 8.0f, kLucillaZ0 - 2.0f);
    row(l, kLucillaZ1 + 2.0f, L - 10.0f);
}

void World::buildInterstate(Rng& rng) {
    // I-110 just east of N 9th, with Spanish Town Rd and North St bridging over it.
    const float x0 = kI110West, x1 = kI110East, mid = (kI110West + kI110East) * 0.5f;
    const glm::vec4 white = hexColor(0xE8E8E2), yellow = hexColor(0xD8B33A), conc = hexColor(0xA8A59E);
    mesh_.groundRect(x0 + 1.0f, -110.0f, x0 + 1.15f, L + 110.0f, 0.006f, white, MAT_FLAT);
    mesh_.groundRect(mid - 1.6f, -110.0f, mid - 1.45f, L + 110.0f, 0.006f, yellow, MAT_FLAT);
    mesh_.groundRect(mid + 1.45f, -110.0f, mid + 1.6f, L + 110.0f, 0.006f, yellow, MAT_FLAT);
    mesh_.groundRect(x1 - 1.15f, -110.0f, x1 - 1.0f, L + 110.0f, 0.006f, white, MAT_FLAT);
    for (float x : {x0 + 4.6f, x0 + 8.2f, x0 + 11.8f, x0 + 15.4f, mid + 5.2f, mid + 8.8f, mid + 12.4f, mid + 16.0f})
        for (float z = -100.0f; z < L + 100.0f; z += 12.0f) mesh_.groundRect(x, z, x + 0.15f, z + 3.0f, 0.006f, white, MAT_FLAT);
    visual({mid - 0.3f, 0.0f, -110.0f}, {mid + 0.3f, 0.85f, L + 110.0f}, conc, MAT_CONCRETE);   // median barrier
    for (float x : {x0, x1 - 0.4f}) visual({x, 0.0f, -110.0f}, {x + 0.4f, 0.85f, L + 110.0f}, conc, MAT_CONCRETE);
    for (float zc : {0.0f, L}) {   // overpasses for the cross streets
        float hw = zc == 0.0f ? kSTRHalf + 1.0f : kNorthStHalf + 1.0f;
        visual({x0 - 2.0f, 5.6f, zc - hw}, {x1 + 2.0f, 6.4f, zc + hw}, conc, MAT_CONCRETE);
        for (float s : {-1.0f, 1.0f}) visual({x0 - 2.0f, 6.4f, zc + s * hw - 0.2f}, {x1 + 2.0f, 7.2f, zc + s * hw + 0.2f}, conc, MAT_CONCRETE);
        for (float x : {x0 + 1.0f, mid - 0.8f, x1 - 2.6f}) visual({x, 0.0f, zc - hw + 1.0f}, {x + 1.6f, 5.6f, zc + hw - 1.0f}, conc, MAT_CONCRETE);
    }
    // Overhead sign for the exit seen on the map.
    const float gz = 155.0f;
    const glm::vec4 steel = hexColor(0x8A8D90);
    for (float x : {x0 + 0.6f, mid - 0.2f}) visual({x, 0.0f, gz - 0.2f}, {x + 0.4f, 6.8f, gz + 0.2f}, steel, MAT_METAL);
    visual({x0 + 0.6f, 6.4f, gz - 0.15f}, {mid + 0.2f, 6.8f, gz + 0.15f}, steel, MAT_METAL);
    glm::vec3 sc(x0 + 10.5f, 5.6f, gz - 0.25f);
    visual(sc + glm::vec3(-4.0f, -1.2f, -0.05f), sc + glm::vec3(4.0f, 1.2f, 0.05f), hexColor(0x1E6B3A), MAT_FLAT);
    for (float sgn : {-1.0f, 1.0f}) {
        glm::vec3 n2(0, 0, sgn), r2 = glm::cross(-n2, UP);
        const float px = 0.09f;
        const std::string a = "I-110 NORTH", b = "EXIT 1H";
        drawText(mesh_, sc + n2 * 0.06f - r2 * ((textWidth(a, px) - px) * 0.5f) + UP * 0.9f, r2, -UP, px, a, white, MAT_UNLIT);
        drawText(mesh_, sc + n2 * 0.06f - r2 * ((textWidth(b, px) - px) * 0.5f), r2, -UP, px, b, white, MAT_UNLIT);
    }
    // Traffic (static for now). FUTURE: animated traffic whose noise masks the cat's footsteps.
    for (int i = 0; i < 14; ++i) {
        bool south = i % 2 == 0;
        float lane = south ? x0 + 2.8f + 3.6f * float(rng.irange(0, 3)) : mid + 3.4f + 3.6f * float(rng.irange(0, 3));
        buildCar({lane, 0.0f, rng.range(-60.0f, L + 60.0f)}, south, hexColor(kCarPalette[size_t(i) % 8]), rng.irange(0, 2));
    }
}

void World::buildBoundaries() {
    // Invisible walls around the demo area: Bungalow Ln to N 9th, Spanish Town Rd to North St.
    // FUTURE(MAP): replace with streaming into the rest of Spanish Town.
    const glm::vec3 c(0.5f);
    const uint32_t f = COL_SOLID | COL_NO_CAMERA;
    collider({kEastBound, -5.0f, -40.0f}, {kEastBound + 1.0f, 30.0f, L + 40.0f}, c, f);
    collider({kWestBound - 1.0f, -5.0f, -40.0f}, {kWestBound, 30.0f, L + 40.0f}, c, f);
    collider({-80.0f, -5.0f, kNorthBound - 1.0f}, {80.0f, 30.0f, kNorthBound}, c, f);
    collider({-80.0f, -5.0f, kSouthBound}, {80.0f, 30.0f, kSouthBound + 1.0f}, c, f);
}

void World::buildCapitol() {
    // The Louisiana State Capitol tower (~137 m) on the western skyline, a few
    // blocks west of Spanish Town. ASSUMPTION: bearing/distance approximate.
    const glm::vec3 c(-460.0f, 0.0f, -40.0f);
    const glm::vec4 stone = hexColor(0xD9D2C0);
    visual(c + glm::vec3(-45, 0, -25), c + glm::vec3(45, 22, 25), stone, MAT_FLAT);
    visual(c + glm::vec3(-16, 0, -16), c + glm::vec3(16, 40, 16), stone, MAT_FLAT);
    visual(c + glm::vec3(-11, 40, -11), c + glm::vec3(11, 105, 11), stone, MAT_FLAT);
    visual(c + glm::vec3(-8, 105, -8), c + glm::vec3(8, 118, 8), stone, MAT_FLAT);
    visual(c + glm::vec3(-5, 118, -5), c + glm::vec3(5, 128, 5), stone, MAT_FLAT);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), c + glm::vec3(0, 128, 0)), 3.5f, 1.5f, 9.0f, stone, MAT_FLAT, 8);
    for (int i = -2; i <= 2; ++i)
        visual(c + glm::vec3(11.0f, 45.0f, float(i) * 3.5f - 0.5f), c + glm::vec3(11.3f, 100.0f, float(i) * 3.5f + 0.5f), hexColor(0x8C8676), MAT_FLAT);
}

// ============================================================================
// Queries
// ============================================================================
void World::resolveCircle(glm::vec2& p, float r, float yMin, float yMax, std::vector<Contact>* contacts) const {
    for (int iter = 0; iter < 3; ++iter) {
        bool any = false;
        forEachIn(boxGrid_, boxStamp_, p - glm::vec2(r + 0.05f), p + glm::vec2(r + 0.05f), [&](uint32_t i) {
            const Box& b = boxes_[i];
            if (!(b.flags & COL_SOLID)) return;
            if (b.mx.y <= yMin || b.mn.y >= yMax) return;
            glm::vec2 mn(b.mn.x, b.mn.z), mx(b.mx.x, b.mx.z);
            if (p.x < mn.x - r || p.x > mx.x + r || p.y < mn.y - r || p.y > mx.y + r) return;
            glm::vec2 q = glm::clamp(p, mn, mx);
            glm::vec2 d = p - q;
            float d2 = glm::dot(d, d);
            if (d2 >= r * r) return;
            glm::vec2 n;
            if (d2 > 1e-10f) {
                n = d / std::sqrt(d2);
                p = q + n * r;
            } else {
                float dl = p.x - mn.x, dr = mx.x - p.x, dn = p.y - mn.y, ds = mx.y - p.y;
                float m = std::min({dl, dr, dn, ds});
                if (m == dl) { n = {-1, 0}; p.x = mn.x - r; }
                else if (m == dr) { n = {1, 0}; p.x = mx.x + r; }
                else if (m == dn) { n = {0, -1}; p.y = mn.y - r; }
                else { n = {0, 1}; p.y = mx.y + r; }
                q = glm::clamp(p, mn, mx);
            }
            any = true;
            if (contacts) {
                bool dup = false;
                for (const Contact& c : *contacts) dup |= (c.box == int(i));
                if (!dup) contacts->push_back({n, q, int(i)});
            }
        });
        if (!any) break;
    }
}

float World::supportHeight(const glm::vec2& p, float r, float maxTop, glm::vec3* color) const {
    float best = 0.0f;
    glm::vec3 col = glm::vec3(kAsphalt);
    forEachIn(boxGrid_, boxStamp_, p - glm::vec2(r), p + glm::vec2(r), [&](uint32_t i) {
        const Box& b = boxes_[i];
        if (!(b.flags & COL_SOLID) || b.mx.y > maxTop || b.mx.y <= best) return;
        if (circleRect(p, r, {b.mn.x, b.mn.z}, {b.mx.x, b.mx.z})) { best = b.mx.y; col = b.color; }
    });
    if (color) *color = col;
    return best;
}

float World::ceilingAbove(const glm::vec2& p, float r, float fromY, float toY) const {
    float best = toY;
    forEachIn(boxGrid_, boxStamp_, p - glm::vec2(r), p + glm::vec2(r), [&](uint32_t i) {
        const Box& b = boxes_[i];
        if (!(b.flags & COL_SOLID) || b.mn.y < fromY - 0.001f || b.mn.y >= best) return;
        if (circleRect(p, r, {b.mn.x, b.mn.z}, {b.mx.x, b.mx.z})) best = b.mn.y;
    });
    return best;
}

bool World::pointInSolid(const glm::vec3& p, float r) const {
    bool hit = false;
    forEachIn(boxGrid_, boxStamp_, glm::vec2(p.x, p.z) - glm::vec2(r), glm::vec2(p.x, p.z) + glm::vec2(r), [&](uint32_t i) {
        const Box& b = boxes_[i];
        if (hit || !(b.flags & COL_SOLID)) return;
        if (p.x > b.mn.x - r && p.x < b.mx.x + r && p.y > b.mn.y - r && p.y < b.mx.y + r && p.z > b.mn.z - r && p.z < b.mx.z + r)
            hit = true;
    });
    return hit;
}

bool World::raycast(const glm::vec3& o, const glm::vec3& dir, float maxDist, float& tHit, uint32_t ignore) const {
    float best = maxDist;
    bool hit = false;
    glm::vec3 inv(1.0f / (std::fabs(dir.x) > 1e-8f ? dir.x : 1e-8f), 1.0f / (std::fabs(dir.y) > 1e-8f ? dir.y : 1e-8f),
                  1.0f / (std::fabs(dir.z) > 1e-8f ? dir.z : 1e-8f));
    const glm::vec3 e = o + dir * maxDist;
    forEachIn(boxGrid_, boxStamp_, glm::min(glm::vec2(o.x, o.z), glm::vec2(e.x, e.z)), glm::max(glm::vec2(o.x, o.z), glm::vec2(e.x, e.z)),
              [&](uint32_t i) {
        const Box& b = boxes_[i];
        if (!(b.flags & COL_SOLID) || (b.flags & ignore)) return;
        glm::vec3 t0 = (b.mn - o) * inv, t1 = (b.mx - o) * inv;
        glm::vec3 tmin = glm::min(t0, t1), tmax = glm::max(t0, t1);
        float tn = std::max({tmin.x, tmin.y, tmin.z}), tf = std::min({tmax.x, tmax.y, tmax.z});
        if (tn > tf || tf < 0.0f || tn < 0.0f) return;
        if (tn < best) { best = tn; hit = true; }
    });
    tHit = best;
    return hit;
}

bool World::inZone(const glm::vec3& p, ZoneType t, glm::vec3* color) const {
    bool found = false;
    forEachIn(zoneGrid_, zoneStamp_, glm::vec2(p.x, p.z), glm::vec2(p.x, p.z), [&](uint32_t i) {
        const Zone& z = zones_[i];
        if (found || z.type != t) return;
        if (glm::all(glm::greaterThanEqual(p, z.mn)) && glm::all(glm::lessThanEqual(p, z.mx))) {
            if (color) *color = z.color;
            found = true;
        }
    });
    return found;
}

bool World::overheadCover(const glm::vec2& p, float headY, float maxAbove) const {
    bool found = false;
    forEachIn(boxGrid_, boxStamp_, p, p, [&](uint32_t i) {
        const Box& b = boxes_[i];
        if (found || !(b.flags & COL_SOLID) || (b.flags & COL_NO_CAMERA)) return;
        if (b.mn.y < headY - 0.02f || b.mn.y > headY + maxAbove) return;
        if (p.x >= b.mn.x && p.x <= b.mx.x && p.y >= b.mn.z && p.y <= b.mx.z) found = true;
    });
    return found;
}

bool World::nearestWall(const glm::vec2& p, float yMin, float yMax, float maxDist, glm::vec3* color, glm::vec2* normal) const {
    float best = maxDist;
    bool found = false;
    forEachIn(boxGrid_, boxStamp_, p - glm::vec2(maxDist), p + glm::vec2(maxDist), [&](uint32_t i) {
        const Box& b = boxes_[i];
        if (!(b.flags & COL_SOLID)) return;
        if (b.mx.y < yMin + 0.25f || b.mn.y > yMax) return;
        if (b.mx.y - b.mn.y > 20.0f) return;   // ignore the invisible boundary walls
        glm::vec2 q = glm::clamp(p, glm::vec2(b.mn.x, b.mn.z), glm::vec2(b.mx.x, b.mx.z));
        float d = glm::length(p - q);
        if (d < best && d > 1e-5f) {
            best = d;
            found = true;
            if (color) *color = b.color;
            if (normal) *normal = (p - q) / d;
        }
    });
    return found;
}

Door* World::nearestDoor(const glm::vec3& p, float maxDist) {
    Door* best = nullptr;
    float bd = maxDist;
    for (Door& d : doors_) {
        float dist = glm::length(glm::vec2(p.x - d.pos.x, p.z - d.pos.z));
        if (dist < bd && std::fabs(p.y - d.pos.y) < 0.6f) { bd = dist; best = &d; }
    }
    return best;
}

} // namespace catops
