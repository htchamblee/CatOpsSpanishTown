// neighborhood.cpp - the rest of Spanish Town, built from OpenStreetMap data.
//
// tools/osm_to_world.py turns an OSM extract into src/osm_spanishtown.inc: straightened
// street centrelines, building footprints, parks and parking lots, all in game
// coordinates. This file turns those records into the same kind of geometry as the
// hand-tuned N 8th block (world.cpp), which it leaves alone: houses go through the same
// builders (shotgun, bungalow, two-storey...), with style, colour and trim picked from a
// random stream of its own so the hand-tuned block's randomness never changes.
//
// Map data (c) OpenStreetMap contributors, ODbL 1.0.
#include "world.h"
#include "text.h"
#include "world_common.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <string>

namespace catops {

using namespace mapdim;

namespace {
#include "osm_spanishtown.inc"

template <class T, size_t N> constexpr size_t countOf(const T (&)[N]) { return N; }

const uint32_t kHousePalette[] = {0xEE8CAE, 0xA98CD1, 0x9AD9B4, 0xF6DF77, 0x4FADB3, 0xF0826A, 0x8EC1E6, 0xEDEBE1,
                                  0x8B98AE, 0xF4F2EA, 0xEDE6D3, 0xC6DDE0, 0xB7AE86, 0x7F95A8, 0xE9A9A0, 0xBFE0D2};
const uint32_t kCivicPalette[] = {0x9A4A3A, 0xE6DCC3, 0xB8B4AA, 0xD9D2C0, 0x8E5A44};

// ----------------------------------------------------------------------------
// N 7th St from a 26-frame Street View walk (November 2025 imagery), Spanish Town Rd
// to North St plus the two corners north of Spanish Town Rd. Each entry pins a point
// inside an OSM footprint; frames were placed on the map from their GPS positions.
// ----------------------------------------------------------------------------
const OsmOverride kStreetView[] = {
    // ---- West side of N 7th, north to south ----
    {-162.0f, 24.0f, OsmStyle::TwoStory, 0x8D9DB0, 0x55595F, PF_HIP, 0, 0, "658", OX_IVY_WALL},              // grey-blue, upper gallery, behind an ivy-covered wall (#11)
    {-161.0f, 66.0f, OsmStyle::Civic, 0xF1EFEA, 0, 0, 0, 3, "703 LEGISCON  707 POLICE JURY", 0},             // white stucco offices, arched entries (#9, #10)
    {-170.0f, 116.0f, OsmStyle::Bungalow, 0xEDE3C8, 0, PF_PICKET | PF_FLAMINGOS, 0, 0, "673", OX_YARD_TREE}, // flamingos behind a white picket fence (#7)
    {-168.0f, 131.0f, OsmStyle::Bungalow, 0x9AAABB, 0, PF_FRONTGABLE, 0, 0, "661", OX_YARD_TREE},            // blue-grey, red door, big bald cypress (#6)
    {-170.0f, 143.0f, OsmStyle::Bungalow, 0xDCDEDD, 0x55595F, PF_HIP | PF_AWNINGS, 0, 0, "655", OX_BRICK_WALL}, // yellow doors and shutters, brick knee wall (#5)
    {-172.0f, 160.0f, OsmStyle::Pavilion, 0, 0x5A4A42, 0, 0, 0, "SEVENTH STREET PARK", 0},                    // park shelter (#4)
    {-180.0f, 200.0f, OsmStyle::Civic, 0xE3E5E4, 0, 0, 0, 12, "CATHOLIC PRESBYTERIAN APTS", 0},              // the tower at North St (#1-#3)
    // ---- East side of N 7th, north to south ----
    {-126.0f, 20.0f, OsmStyle::Bungalow, 0x2E56A6, 0x4A4B50, PF_WOODFENCE, 1, 0, "", 0},                   // royal-blue corner cottage (#14, #15)
    {-126.0f, 39.0f, OsmStyle::TwoStory, 0xD9805F, 0x5A4A42, PF_FLAMINGOS | PF_WOODFENCE, 1, 0, "724", 0},  // coral, two galleries, flamingos (#15)
    {-126.0f, 52.0f, OsmStyle::Bungalow, 0xE2D6B5, 0x4A4B50, PF_HIP | PF_DORMER | PF_IRON, 1, 0, "716", 0}, // cream, steep hip and dormer (#16)
    {-128.0f, 70.0f, OsmStyle::Bungalow, 0x7F8B76, 0x4A4B50, PF_FRONTGABLE | PF_IRON, 1, 0, "704", OX_YARD_TREE},  // Craftsman, tapered piers, pines (#16, #17)
    {-129.0f, 95.0f, OsmStyle::Bungalow, 0xC9CDD0, 0x55595F, PF_FRONTGABLE, 1, 0, "", 0},                   // light grey, flag on the porch (#18)
    {-129.0f, 105.0f, OsmStyle::Bungalow, 0xA9B79A, 0x4A4B50, PF_FRONTGABLE, 1, 0, "", 0},                  // sage green (#18)
    {-128.0f, 115.0f, OsmStyle::Shotgun, 0x9DA894, 0x55595F, 0, 1, 0, "", 0},                                // grey-green (#19)
    {-129.0f, 125.0f, OsmStyle::Bungalow, 0xF2F0E8, 0x55595F, PF_FRONTGABLE, 1, 0, "666", 0},               // white (#19, #20)
    {-125.0f, 135.0f, OsmStyle::Cottage, 0x9A4A3A, 0x4A4B50, PF_HIP, 1, 0, "658", OX_PAD},                  // red brick, pink door and shutters (#20)
    {-126.0f, 145.0f, OsmStyle::Cottage, 0x3A4656, 0x4A4B50, PF_HIP, 1, 0, "656", OX_PAD},                  // slate-navy cottage, pink door (#21)
    {-126.0f, 168.0f, OsmStyle::TwoStory, 0xF2F2EE, 0x3A3A3E, 0, 1, 0, "", 0},                              // white Victorian, black trim (#21, #22)
    {-127.0f, 206.0f, OsmStyle::Bungalow, 0x5F6B78, 0x4A4B50, PF_FRONTGABLE, 1, 0, "701", OX_PILLAR_WALL},  // slate Craftsman, white sun porch (#23, #24)
    // ---- North of Spanish Town Rd ----
    {-132.0f, -18.0f, OsmStyle::TwoStory, 0x9E3B32, 0x3A3A3E, PF_AWNINGS, 1, 0, "", 0},                    // barn-red bar with green awnings, NE corner (#13)
    {-158.0f, -26.0f, OsmStyle::Bungalow, 0xE8C95A, 0x4A4B50, PF_FRONTGABLE | PF_DORMER | PF_PICKET | PF_MARKER, 2, 0, "659", 0},  // yellow Craftsman, NW corner (#13)
};

const OsmOverride* findOverride(const OsmBuilding& b) {
    for (const OsmOverride& o : kStreetView)
        if (o.x > b.x0 && o.x < b.x1 && o.z > b.z0 && o.z < b.z1) return &o;
    return nullptr;
}

// Front property line for a footprint facing the given way: the far edge of the
// sidewalk of the nearest street on that side.
float propLineFor(const OsmBuilding& b, int facing) {
    const float cx = (b.x0 + b.x1) * 0.5f, cz = (b.z0 + b.z1) * 0.5f;
    float best = 1e9f, prop = facing == 0 ? b.x1 + 3.0f : facing == 1 ? b.x0 - 3.0f : facing == 2 ? b.z1 + 3.0f : b.z0 - 3.0f;
    for (const OsmStreet& s : kOsmStreets) {
        if (s.vertical != (facing < 2)) continue;
        const float along = s.vertical ? cz : cx, here = s.vertical ? cx : cz;
        if (along < s.a0 - 5.0f || along > s.a1 + 5.0f) continue;
        const bool ahead = (facing == 0 || facing == 2) ? s.c > here : s.c < here;
        if (!ahead || std::fabs(s.c - here) >= best) continue;
        best = std::fabs(s.c - here);
        prop = (facing == 0 || facing == 2) ? s.c - s.half - s.strip0 - s.walk0 : s.c + s.half + s.strip1 + s.walk1;
    }
    return prop;
}

// The hand-tuned block (world.cpp's parcel table): Bungalow Ln to I-110, Spanish Town Rd
// to North St. Street dressing generated here stays out of it.
bool inHandBlock(float x, float z) {
    return x > kLaneX - kLaneHalf - 0.5f && x < kI110West && z > 0.0f && z < kBlockLength;
}

const OsmStreet* findStreet(const char* name) {
    for (const OsmStreet& s : kOsmStreets)
        if (std::strcmp(s.name, name) == 0) return &s;
    return nullptr;
}

// Sidewalk-side extent of a street: centreline +- (half + strip + walk).
float farEdge(const OsmStreet& s, bool positiveSide) {
    return positiveSide ? s.c + s.half + s.strip1 + s.walk1 : s.c - s.half - s.strip0 - s.walk0;
}

// Street-name blade text as on the real signs: "N. FIFTH", "LAKELAND DR"...
std::string signName(const std::string& n) {
    static const char* ord[][2] = {{"3rd", "THIRD"}, {"4th", "FOURTH"}, {"5th", "FIFTH"}, {"6th", "SIXTH"}, {"7th", "SEVENTH"},
                                   {"8th", "EIGHTH"}, {"9th", "NINTH"}, {"10th", "TENTH"}};
    if (n.rfind("North ", 0) == 0)
        for (auto& o : ord)
            if (n.find(o[0]) == 6) return std::string("N. ") + o[1];
    std::string out;
    for (char c : n) out += char(std::toupper(static_cast<unsigned char>(c)));
    static const char* abbr[][2] = {{" STREET", " ST"}, {" ROAD", " RD"}, {" LANE", " LN"}, {" DRIVE", " DR"},
                                    {" AVENUE", " AVE"}, {" BOULEVARD", " BLVD"}};
    for (auto& a : abbr) {
        size_t p = out.find(a[0]);
        if (p != std::string::npos && p + std::strlen(a[0]) == out.size()) out = out.substr(0, p) + a[1];
    }
    return out;
}

// Is a circle of radius r at (x, z) clear of every OSM footprint?
bool clearOfBuildings(float x, float z, float r) {
    for (const OsmBuilding& b : kOsmBuildings)
        if (x > b.x0 - r && x < b.x1 + r && z > b.z0 - r && z < b.z1 + r) return false;
    return true;
}

bool onRoad(float x, float z) {
    for (const OsmStreet& s : kOsmStreets) {
        float u = s.vertical ? x : z, v = s.vertical ? z : x;
        if (std::fabs(u - s.c) < s.half && v >= s.a0 - 1e-3f && v <= s.a1 + 1e-3f) return true;
    }
    return false;
}

// Within 'd' of a crossing street's corridor (keep trees and cars clear of corners).
bool nearCrossing(const OsmStreet& s, float along, float d) {
    for (const OsmStreet& o : kOsmStreets) {
        if (o.vertical == s.vertical) continue;
        if (s.c < o.a0 - 8.0f || s.c > o.a1 + 8.0f) continue;
        if (std::fabs(along - o.c) < o.half + std::max(o.strip0 + o.walk0, o.strip1 + o.walk1) + d) return true;
    }
    return false;
}
} // namespace

// ============================================================================
// Ground for the whole neighbourhood.
//
// Asphalt at y = 0 everywhere, then raised blocks. The map is cut into cells at
// every street edge and end; each cell that isn't road becomes a block piece, and
// each side that borders a road gets that street's curb, grass strip and sidewalk.
// The hand-tuned N 8th block's streets are in the same list with the same widths,
// so its curbs and sidewalks come out as they always have.
// ============================================================================
void World::buildGround() {
    mesh_.groundRect(kOsmX0, kOsmZ0, 260.0f, kOsmZ1, 0.0f, kAsphalt, MAT_ASPHALT);
    // Beyond the mapped region: lawns and parkland to the horizon (Capitol grounds to the north-west).
    const float F = 900.0f;
    visual({-F, 0.0f, -F}, {kOsmX0, kCurbTop, F}, kGrass, MAT_GRASS);
    visual({kOsmX0, 0.0f, -F}, {kI110West, kCurbTop, kOsmZ0}, kGrass, MAT_GRASS);   // I-110's corridor stays open
    visual({kI110East, 0.0f, -F}, {F, kCurbTop, kOsmZ0}, kGrass, MAT_GRASS);
    visual({kI110West, 0.0f, -F}, {kI110East, kCurbTop, -560.0f}, kGrass, MAT_GRASS);
    visual({kOsmX0, 0.0f, kOsmZ1}, {F, kCurbTop, F}, kGrass, MAT_GRASS);
    visual({260.0f, 0.0f, kOsmZ0}, {F, kCurbTop, kOsmZ1}, kGrass, MAT_GRASS);

    glm::vec4 yellow = hexColor(0xD8B33A), white = hexColor(0xE8E8E2);
    for (float off : {-0.13f, 0.03f}) mesh_.groundRect(kOsmX0, L + off, kI110West, L + off + 0.1f, 0.006f, yellow, MAT_FLAT);
    for (float cx : {0.0f, kNinthX})   // crosswalks on 8th and 9th at both ends of the block
        for (float x = -kRoadHalf + 0.5f; x < kRoadHalf - 0.4f; x += 0.8f) {
            mesh_.groundRect(cx + x, kSTRHalf + 0.5f, cx + x + 0.4f, kSTRHalf + 2.3f, 0.006f, white, MAT_FLAT);
            mesh_.groundRect(cx + x, L - kNorthStHalf - 2.3f, cx + x + 0.4f, L - kNorthStHalf - 0.5f, 0.006f, white, MAT_FLAT);
        }

    // Cell boundaries.
    std::vector<float> xs{kOsmX0, kI110West}, zs{kOsmZ0, kOsmZ1};
    for (const OsmStreet& s : kOsmStreets) {
        std::vector<float>& across = s.vertical ? xs : zs;
        std::vector<float>& along = s.vertical ? zs : xs;
        across.push_back(s.c - s.half);
        across.push_back(s.c + s.half);
        along.push_back(s.a0);
        along.push_back(s.a1);
    }
    for (auto* v : {&xs, &zs}) {
        std::sort(v->begin(), v->end());
        v->erase(std::unique(v->begin(), v->end(), [](float a, float b) { return std::fabs(a - b) < 0.05f; }), v->end());
    }
    const float x0 = kOsmX0, x1 = kI110West, z0 = kOsmZ0, z1 = kOsmZ1;
    xs.erase(std::remove_if(xs.begin(), xs.end(), [&](float x) { return x < x0 || x > x1; }), xs.end());
    zs.erase(std::remove_if(zs.begin(), zs.end(), [&](float z) { return z < z0 || z > z1; }), zs.end());

    // Which street (if any) covers a point.
    auto streetAt = [&](float x, float z) -> const OsmStreet* {
        for (const OsmStreet& s : kOsmStreets) {
            float u = s.vertical ? x : z, v = s.vertical ? z : x;
            if (std::fabs(u - s.c) < s.half && v > s.a0 && v < s.a1) return &s;
        }
        return nullptr;
    };
    const Edge none{0.0f, 0.0f};
    const int nx = int(xs.size()) - 1, nz = int(zs.size()) - 1;
    for (int j = 0; j < nz; ++j)
        for (int i = 0; i < nx; ++i) {
            float cx = (xs[size_t(i)] + xs[size_t(i + 1)]) * 0.5f, cz = (zs[size_t(j)] + zs[size_t(j + 1)]) * 0.5f;
            if (streetAt(cx, cz)) continue;
            // The street treatment for one side of the cell: 'bnd' is that edge, 'out' -1 or +1 toward
            // the street, 'along' the cell centre along the edge.
            auto side = [&](float bnd, float along, bool vert, float out) -> Edge {
                const float px = vert ? bnd + out * 0.1f : along, pz = vert ? along : bnd + out * 0.1f;
                if (px < x0 || px > x1 || pz < z0 || pz > z1) return none;
                const bool positive = out < 0.0f;   // the cell is on the street's +x / +z side
                if (const OsmStreet* s = streetAt(px, pz)) {
                    if (s->vertical != vert) return none;   // a street ending here: no sidewalk round its end
                    return positive ? Edge{s->strip1, s->walk1} : Edge{s->strip0, s->walk0};
                }
                // No road right here, but another street's end can split the map inside a street's
                // curb / grass / sidewalk band (N 9th's end runs through Lakeland's north sidewalk):
                // this cell gets the rest of that band.
                for (const OsmStreet& s : kOsmStreets) {
                    if (s.vertical != vert || along <= s.a0 || along >= s.a1) continue;
                    const float curbLine = positive ? s.c + s.half : s.c - s.half;
                    const float t = positive ? bnd - curbLine : curbLine - bnd;
                    const float band = positive ? s.strip1 + s.walk1 : s.strip0 + s.walk0;
                    if (t > 0.01f && t < band - 0.01f)
                        return positive ? Edge{s.strip1, s.walk1, t} : Edge{s.strip0, s.walk0, t};
                }
                return none;
            };
            float ax = xs[size_t(i)], bx = xs[size_t(i + 1)], az = zs[size_t(j)], bz = zs[size_t(j + 1)];
            Edge w = side(ax, cz, true, -1.0f), e = side(bx, cz, true, 1.0f);
            Edge n = side(az, cx, false, -1.0f), s = side(bz, cx, false, 1.0f);
            // East of N 9th the hand-tuned strip keeps no sidewalk on the cross streets.
            if (cx > kNinthX && cx < kI110West && cz > 0.0f && cz < L) n = s = none;
            blockGround(ax, bx, az, bz, w, e, n, s);
        }
    // Far side of I-110.
    const Edge walkOnly{0.2f, kWalkW};
    blockGround(kI110East, 260.0f, kOsmZ0, kOsmZ1, walkOnly, none, none, none);
}

// ============================================================================
// Buildings
// ============================================================================
void World::buildNeighborhood() {
    Rng rng(1891);   // fixed seed, independent of world.cpp's stream
    for (size_t i = 0; i < countOf(kOsmBuildings); ++i) {
        const OsmBuilding& b = kOsmBuildings[i];
        const float w = b.x1 - b.x0, d = b.z1 - b.z0;
        const OsmOverride* ov = findOverride(b);
        if (ov && ov->style == OsmStyle::Pavilion) buildPavilion(b);
        else if (ov && ov->style == OsmStyle::Civic) buildCivicBlock(b, rng, ov);
        else if (ov) buildOsmHouse(b, int(i), rng, ov);
        else if (b.kind == 3 || b.rectCount > 0) buildCivicBlock(b, rng);
        else if (b.kind == 2 || w * d < 28.0f || (b.rear && w * d < 75.0f)) buildOutbuilding(b, rng);
        else buildOsmHouse(b, int(i), rng, nullptr);
    }
    buildOsmAreas(rng);
    buildSeventhStreet();
    buildOsmStreetDressing(rng);
}

void World::buildOsmHouse(const OsmBuilding& mapped, int index, Rng& rng, const OsmOverride* ov) {
    OsmBuilding o = mapped;
    if (ov && ov->facing >= 0 && ov->facing != o.facing) {   // Street View shows it facing another street
        o.facing = ov->facing;
        o.prop = propLineFor(o, o.facing);
    }
    // Lot frame: 'a' from the property line away from the street, 'b' along it.
    const bool alongX = o.facing >= 2;                       // street runs east-west
    const float m = 1.5f;                                    // side yard margin inside the lot
    Lot lot;
    float front, depth, along0, along1;
    switch (o.facing) {
    case 0: lot.aDir = {-1, 0}; front = o.prop - o.x1; break;
    case 1: lot.aDir = {1, 0}; front = o.x0 - o.prop; break;
    case 2: lot.aDir = {0, -1}; front = o.prop - o.z1; break;
    default: lot.aDir = {0, 1}; front = o.z0 - o.prop; break;
    }
    depth = alongX ? o.z1 - o.z0 : o.x1 - o.x0;
    along0 = alongX ? o.x0 : o.z0;
    along1 = alongX ? o.x1 : o.z1;
    lot.bDir = alongX ? glm::vec2(1, 0) : glm::vec2(0, 1);
    lot.origin = alongX ? glm::vec2(along0 - m, o.prop) : glm::vec2(o.prop, along0 - m);
    lot.width = along1 - along0 + 2.0f * m;
    lot.depth = std::max(front, 0.4f) + depth + 5.0f;
    lot.label = ov && ov->label[0] ? ov->label : o.label[0] ? o.label : "ST-" + std::to_string(index);

    HouseSpec h;
    h.b0 = m;
    h.b1 = m + (along1 - along0);
    h.front = std::max(0.4f, front);
    h.depth = depth;
    h.wall = pick(rng, kHousePalette);
    h.roof = 0;
    h.flags = 0;
    if (rng.chance(0.3f)) h.flags |= PF_HIP;
    if (rng.chance(0.35f)) h.flags |= PF_FRONTGABLE;
    if (rng.chance(0.3f)) h.flags |= rng.chance(0.5f) ? PF_SKIRT : PF_PIERS;
    if (rng.chance(0.06f)) h.flags |= PF_AWNINGS;
    if (rng.chance(0.08f)) h.flags |= PF_DORMER;
    if (ov) {
        h.wall = hexColor(ov->wall);
        h.roof = ov->roof;
        h.flags = ov->flags;
    }

    const float W = h.b1 - h.b0, area = W * depth;
    HouseInfo info;
    if (ov) {
        switch (ov->style) {
        case OsmStyle::Shotgun: info = buildShotgun(lot, h, rng, false); break;
        case OsmStyle::Camelback: info = buildShotgun(lot, h, rng, true); break;
        case OsmStyle::TwoStory: info = buildTwoStory(lot, h, rng); break;
        case OsmStyle::Apartment: info = buildApartment(lot, h, rng); break;
        case OsmStyle::Cottage: info = buildCottage(lot, h, rng); break;
        default: info = buildBungalow(lot, h, rng); break;
        }
        buildFrontExtras(lot, info, h, ov->extras, rng);
        return;
    }
    if (o.rear) info = buildCottage(lot, h, rng);
    else if (o.kind == 1) info = buildApartment(lot, h, rng);
    else if (o.levels >= 2) info = W < 6.0f ? buildShotgun(lot, h, rng, true) : buildTwoStory(lot, h, rng);
    else if (W <= 6.8f && depth >= 1.5f * W) info = buildShotgun(lot, h, rng, rng.chance(0.15f));
    else if (area > 240.0f) info = rng.chance(0.6f) ? buildTwoStory(lot, h, rng) : buildBungalow(lot, h, rng);
    else if (area < 60.0f) info = buildCottage(lot, h, rng);
    else if (W >= 8.0f || rng.chance(0.6f)) info = buildBungalow(lot, h, rng);
    else info = buildShotgun(lot, h, rng, false);

    if (o.rear) return;
    // Front fence for some houses (not when the house sits right on the property line).
    if (h.front > 2.0f && rng.chance(0.22f)) {
        int style = rng.chance(0.55f) ? FENCE_PICKET : FENCE_IRON;
        glm::vec4 col = style == FENCE_PICKET ? kTrim : hexColor(0x1C1C1E);
        float g0 = info.walkB - 0.6f, g1 = info.walkB + 0.6f, hgt = style == FENCE_PICKET ? 0.9f : 1.0f;
        if (g0 > 0.4f) buildFence(lot.p(0.2f, kCurbTop, 0.2f), lot.p(0.2f, kCurbTop, g0), hgt, style, col);
        if (g1 < lot.width - 0.4f) buildFence(lot.p(0.2f, kCurbTop, g1), lot.p(0.2f, kCurbTop, lot.width - 0.2f), hgt, style, col);
    }
    // Backyard tree.
    if (rng.chance(0.3f)) {
        glm::vec3 base = lot.p(info.rearA + 4.0f, kCurbTop, lot.width * 0.5f + rng.range(-1.0f, 1.0f));
        if (clearOfBuildings(base.x, base.z, 1.0f) && !onRoad(base.x, base.z)) {
            if (rng.chance(0.5f)) buildLiveOak(base, rng.range(0.7f, 0.95f), rng);
            else buildCrapeMyrtle(base, rng);
        }
    }
}

// Garages, sheds and rear outbuildings: a plain box with a low gable and a door.
void World::buildOutbuilding(const OsmBuilding& o, Rng& rng) {
    const glm::vec4 wall = rng.chance(0.4f) ? pick(rng, kHousePalette) : jitter(hexColor(0xD9D2C4), rng, 0.08f);
    const glm::vec4 roof = pick(rng, kRoofPalette);
    const float H = rng.range(2.4f, 3.0f);
    const glm::vec3 mn(o.x0, kCurbTop, o.z0), mx(o.x1, kCurbTop + H, o.z1);
    solid(mn, mx, wall, MAT_SIDING);
    const bool ridgeAlongZ = (o.z1 - o.z0) > (o.x1 - o.x0);
    mesh_.gableRoof(glm::vec3(o.x0 - 0.2f, mx.y, o.z0 - 0.2f), glm::vec3(o.x1 + 0.2f, mx.y, o.z1 + 0.2f),
                    std::min(1.2f, std::min(o.x1 - o.x0, o.z1 - o.z0) * 0.3f), ridgeAlongZ, roof, wall, MAT_SIDING);
    collider({o.x0, mx.y, o.z0}, {o.x1, mx.y + 0.5f, o.z1}, glm::vec3(roof), COL_SOLID);
    // Door on the side facing its street.
    const glm::vec4 door = hexColor(0x5A4A3A);
    float cx = (o.x0 + o.x1) * 0.5f, cz = (o.z0 + o.z1) * 0.5f;
    switch (o.facing) {
    case 0: visual({o.x1, kCurbTop, cz - 0.45f}, {o.x1 + 0.05f, kCurbTop + 2.0f, cz + 0.45f}, door, MAT_WOOD); break;
    case 1: visual({o.x0 - 0.05f, kCurbTop, cz - 0.45f}, {o.x0, kCurbTop + 2.0f, cz + 0.45f}, door, MAT_WOOD); break;
    case 2: visual({cx - 0.45f, kCurbTop, o.z1}, {cx + 0.45f, kCurbTop + 2.0f, o.z1 + 0.05f}, door, MAT_WOOD); break;
    default: visual({cx - 0.45f, kCurbTop, o.z0 - 0.05f}, {cx + 0.45f, kCurbTop + 2.0f, o.z0}, door, MAT_WOOD); break;
    }
}

// Offices, the museum, garages and big apartment blocks: flat-roofed boxes (one per
// footprint rectangle) with rows of windows and a parapet.
void World::buildCivicBlock(const OsmBuilding& mapped, Rng& rng, const OsmOverride* ov) {
    OsmBuilding o = mapped;
    if (ov) {
        if (ov->facing >= 0) o.facing = ov->facing;
        if (ov->levels > 0) o.levels = ov->levels;
        if (ov->label[0]) o.label = ov->label;
    }
    float area = 0.0f;
    std::vector<OsmRect> rects;
    if (o.rectCount > 0)
        for (int i = 0; i < o.rectCount; ++i) rects.push_back(kOsmRects[o.firstRect + i]);
    else
        rects.push_back({o.x0, o.z0, o.x1, o.z1});
    for (const OsmRect& r : rects) area += (r.x1 - r.x0) * (r.z1 - r.z0);
    const int floors = o.levels > 0 ? std::min(o.levels, 12) : (area > 2500.0f ? 4 : area > 900.0f ? 3 : area > 250.0f ? 2 : 1);
    const float FHt = 3.8f, H = float(floors) * FHt + 0.6f;
    const glm::vec4 wall = ov && ov->wall ? hexColor(ov->wall) : jitter(pick(rng, kCivicPalette), rng, 0.05f);
    const bool brick = wall.r > wall.b * 1.4f;
    const glm::vec4 cap = jitter(hexColor(0xCFC9BC), rng, 0.05f);
    for (const OsmRect& r : rects) {
        const glm::vec3 mn(r.x0, kCurbTop, r.z0), mx(r.x1, kCurbTop + H, r.z1);
        solid(mn, mx, wall, brick ? MAT_BRICK : MAT_CONCRETE);
        // Parapet cap.
        visual({r.x0 - 0.1f, mx.y, r.z0 - 0.1f}, {r.x1 + 0.1f, mx.y + 0.25f, r.z1 + 0.1f}, cap, MAT_CONCRETE);
        // Windows: one band per floor on every outside face.
        auto face = [&](bool alongXFace, float fixed, float a0, float a1, float out) {
            if (a1 - a0 < 2.5f) return;
            int n = std::max(1, int((a1 - a0 - 1.0f) / 3.2f));
            float step = (a1 - a0) / float(n);
            for (int f = 0; f < floors; ++f) {
                float y0 = kCurbTop + float(f) * FHt + 1.0f, y1 = y0 + 1.9f;
                for (int k = 0; k < n; ++k) {
                    float c = a0 + step * (float(k) + 0.5f);
                    // Skip windows that would sit inside another rectangle of the same building.
                    glm::vec2 probe = alongXFace ? glm::vec2(c, fixed + out * 0.5f) : glm::vec2(fixed + out * 0.5f, c);
                    bool inner = false;
                    for (const OsmRect& q : rects)
                        if (&q != &r && probe.x > q.x0 && probe.x < q.x1 && probe.y > q.z0 && probe.y < q.z1) inner = true;
                    if (inner) continue;
                    glm::vec3 a = alongXFace ? glm::vec3(c - 0.7f, y0, fixed) : glm::vec3(fixed, y0, c - 0.7f);
                    glm::vec3 b = alongXFace ? glm::vec3(c + 0.7f, y1, fixed + out * 0.05f) : glm::vec3(fixed + out * 0.05f, y1, c + 0.7f);
                    visual(a, b, kGlass, MAT_GLASS);
                }
            }
        };
        face(true, r.z0, r.x0, r.x1, -1.0f);
        face(true, r.z1, r.x0, r.x1, 1.0f);
        face(false, r.x0, r.z0, r.z1, -1.0f);
        face(false, r.x1, r.z0, r.z1, 1.0f);
    }
    // Name plaque on the street front of named buildings ("CAPITOL PARK MUSEUM").
    std::string label = o.label;
    size_t sp = label.find(' ');
    if (sp != std::string::npos && std::isdigit(static_cast<unsigned char>(label[0]))) label = label.substr(sp + 1);
    if (label.size() > 3) {
        const OsmRect& r = rects[0];
        float cx = (r.x0 + r.x1) * 0.5f, cz = (r.z0 + r.z1) * 0.5f;
        glm::vec3 n, c;
        switch (o.facing) {
        case 0: n = {1, 0, 0}; c = {o.x1 + 0.08f, kCurbTop + 3.2f, cz}; break;
        case 1: n = {-1, 0, 0}; c = {o.x0 - 0.08f, kCurbTop + 3.2f, cz}; break;
        case 2: n = {0, 0, 1}; c = {cx, kCurbTop + 3.2f, o.z1 + 0.08f}; break;
        default: n = {0, 0, -1}; c = {cx, kCurbTop + 3.2f, o.z0 - 0.08f}; break;
        }
        float w = std::min(9.0f, 0.12f * 6.0f * float(label.size()) * 0.6f + 0.6f);
        buildSign(c, n, w, 0.6f, {label}, hexColor(0x1F2A36), hexColor(0xE8D9A0));
    }
}

// ============================================================================
// Street View details: fences, walls, flamingos, pads and markers in front yards.
// ============================================================================
void World::buildFrontExtras(const Lot& lot, const HouseInfo& info, const HouseSpec& h, uint32_t extras, Rng& rng) {
    const float g0 = info.walkB - 0.6f, g1 = info.walkB + 0.6f, W = lot.width;
    auto alongFront = [&](float a, auto&& segment) {   // two runs either side of the front walk
        if (g0 > 0.4f) segment(a, 0.2f, g0);
        if (g1 < W - 0.4f) segment(a, g1, W - 0.2f);
    };
    if (h.flags & (PF_PICKET | PF_IRON | PF_WOODFENCE)) {
        const int style = (h.flags & PF_IRON) ? FENCE_IRON : FENCE_PICKET;
        const glm::vec4 col = (h.flags & PF_PICKET) ? kTrim : (h.flags & PF_WOODFENCE) ? hexColor(0x6B5038) : hexColor(0x1C1C1E);
        const float hgt = (h.flags & PF_IRON) ? 1.1f : 0.95f;
        alongFront(0.25f, [&](float a, float b0, float b1) { buildFence(lot.p(a, kCurbTop, b0), lot.p(a, kCurbTop, b1), hgt, style, col); });
    }
    if (extras & OX_IVY_WALL) {   // ~2.2 m masonry wall, overgrown; a wooden gate fills the walk
        const glm::vec4 ivy = hexColor(0x3E5B2E), dark = hexColor(0x34492A);
        alongFront(0.35f, [&](float a, float b0, float b1) {
            lotSolid(lot, a - 0.18f, a + 0.18f, kCurbTop, kCurbTop + 2.2f, b0, b1, ivy, MAT_LEAVES);
            for (float b = b0 + 1.0f; b < b1 - 0.5f; b += rng.range(1.2f, 2.4f))   // clumps spilling over the top
                lotVisual(lot, a - 0.3f, a + 0.3f, kCurbTop + 1.9f, kCurbTop + 2.45f, b - 0.5f, b + 0.5f, dark, MAT_LEAVES);
        });
        lotSolid(lot, 0.3f, 0.4f, kCurbTop, kCurbTop + 2.0f, g0, g1, hexColor(0x5C6B5E), MAT_WOOD);
    }
    if (extras & OX_PILLAR_WALL) {   // grey stucco wall, white pillars (701)
        const glm::vec4 grey = hexColor(0x6F757C), white = hexColor(0xF2F2EE);
        alongFront(0.3f, [&](float a, float b0, float b1) {
            lotSolid(lot, a - 0.12f, a + 0.12f, kCurbTop, kCurbTop + 1.25f, b0, b1, grey, MAT_CONCRETE);
            for (float b = b0; b <= b1 + 0.01f; b += std::max(1.5f, (b1 - b0) / std::max(1.0f, std::round((b1 - b0) / 2.6f))))
                lotSolid(lot, a - 0.22f, a + 0.22f, kCurbTop, kCurbTop + 1.45f, b - 0.22f, b + 0.22f, white, MAT_CONCRETE);
        });
    }
    if (extras & OX_BRICK_WALL) {   // brick knee wall with posts at the open gate (655)
        alongFront(0.3f, [&](float a, float b0, float b1) {
            lotSolid(lot, a - 0.15f, a + 0.15f, kCurbTop, kCurbTop + 0.9f, b0, b1, kBrick, MAT_BRICK);
            lotVisual(lot, a - 0.18f, a + 0.18f, kCurbTop + 0.9f, kCurbTop + 0.96f, b0, b1, hexColor(0xB9AFA0), MAT_CONCRETE);
        });
        for (float b : {g0, g1}) lotSolid(lot, 0.1f, 0.5f, kCurbTop, kCurbTop + 1.2f, b - 0.2f, b + 0.2f, kBrick, MAT_BRICK);
    }
    if (extras & OX_PAD)   // concrete pad across the front yard (the cars park on it)
        lotVisual(lot, 0.0f, std::max(0.5f, info.frontA - 0.1f), kCurbTop, kCurbTop + 0.014f, h.b0, h.b1, kConcrete, MAT_CONCRETE);
    if ((extras & OX_YARD_TREE) && info.frontA > 3.0f)
        buildLiveOak(lot.p(info.frontA * 0.5f, kCurbTop, h.b1 - 1.0f), 0.85f, rng);
    if (h.flags & PF_FLAMINGOS) {   // a smaller flock than 747's
        const float yard = std::max(1.0f, info.frontA - 0.3f);
        for (int k = 0; k < 7; ++k) {
            float a = 0.6f + rng.range(0.0f, std::max(0.1f, yard - 0.6f));
            float b = rng.range(0.4f, W - 0.4f);
            if (std::fabs(b - info.walkB) < 0.7f) b += b < info.walkB ? -0.8f : 0.8f;
            buildFlamingo(lot.p(a, kCurbTop, b), rng.range(0.0f, 6.28f), rng.range(0.9f, 1.05f));
        }
    }
    if (h.flags & PF_MARKER)
        buildSign(lot.p(0.7f, kCurbTop + 1.35f, W * 0.15f), lot.towardStreet(), 0.8f, 0.55f, {"HISTORIC", "SPANISH TOWN", "EST. 1805"},
                  hexColor(0x1F3B2C), hexColor(0xE8D9A0));
}

// Open park shelter: four posts and a hipped roof you can climb onto.
void World::buildPavilion(const OsmBuilding& b) {
    const glm::vec4 post = hexColor(0xF2F0E8), roof = hexColor(0x5A4A42);
    const float H = kCurbTop + 2.7f;
    for (float x : {b.x0 + 0.2f, b.x1 - 0.2f})
        for (float z : {b.z0 + 0.2f, b.z1 - 0.2f}) solid({x - 0.12f, kCurbTop, z - 0.12f}, {x + 0.12f, H, z + 0.12f}, post, MAT_FLAT);
    solid({b.x0 - 0.3f, H, b.z0 - 0.3f}, {b.x1 + 0.3f, H + 0.15f, b.z1 + 0.3f}, hexColor(0x8A7A66), MAT_WOOD);
    mesh_.hipRoof({b.x0 - 0.3f, H + 0.15f, b.z0 - 0.3f}, {b.x1 + 0.3f, H + 0.15f, b.z1 + 0.3f}, 1.3f, roof);
    visual({b.x0 + 0.4f, kCurbTop, b.z0 + 0.4f}, {b.x1 - 0.4f, kCurbTop + 0.05f, b.z1 - 0.4f}, kConcrete, MAT_CONCRETE);
    for (float z : {b.z0 + 2.2f, b.z1 - 2.2f}) {   // picnic tables
        float cx = (b.x0 + b.x1) * 0.5f;
        solid({cx - 0.9f, kCurbTop + 0.7f, z - 0.4f}, {cx + 0.9f, kCurbTop + 0.76f, z + 0.4f}, kPorchWood, MAT_WOOD);
        for (float dz : {-0.75f, 0.75f}) solid({cx - 0.9f, kCurbTop + 0.4f, z + dz - 0.13f}, {cx + 0.9f, kCurbTop + 0.45f, z + dz + 0.13f}, kPorchWood, MAT_WOOD);
    }
}

// Wooden utility poles with three sagging wires, like 8th's, and cobra-head lights on
// the poles listed in lampZs.
void World::buildPoleLine(float x, const std::vector<float>& zs, const std::vector<float>& lampZs) {
    const glm::vec4 wood = hexColor(0x5E5143), wire = hexColor(0x1A1A1A);
    const float H = 10.0f;
    std::vector<glm::vec3> prevEnds;
    for (float z : zs) {
        glm::vec3 b(x, kCurbTop, z);
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), b), 0.15f, 0.12f, H, wood, MAT_WOOD, 7);
        collider(b - glm::vec3(0.14f, 0, 0.14f), b + glm::vec3(0.14f, H, 0.14f), glm::vec3(wood), COL_SOLID);
        visual(b + glm::vec3(-1.1f, H - 0.6f, -0.06f), b + glm::vec3(1.1f, H - 0.48f, 0.06f), wood, MAT_WOOD);
        std::vector<glm::vec3> ends = {b + glm::vec3(-1.0f, H - 0.45f, 0), b + glm::vec3(0.0f, H - 0.45f, 0), b + glm::vec3(1.0f, H - 0.45f, 0)};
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
        if (std::find(lampZs.begin(), lampZs.end(), z) != lampZs.end()) buildCobraHead(b);
    }
}

// Ornamental lamp post (Capitol grounds): dark green post, lantern head.
void World::buildLampPost(const glm::vec3& base) {
    const glm::vec4 green = hexColor(0x23302A);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), base), 0.16f, 0.16f, 0.5f, green, MAT_METAL, 8);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), base + glm::vec3(0, 0.5f, 0)), 0.07f, 0.05f, 3.4f, green, MAT_METAL, 6);
    collider(base - glm::vec3(0.12f, 0, 0.12f), base + glm::vec3(0.12f, 4.0f, 0.12f), glm::vec3(green), COL_SOLID);
    const glm::vec3 head = base + glm::vec3(0, 4.15f, 0);
    mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), head), {0.22f, 0.3f, 0.22f}, hexColor(0xFFF4D0), MAT_GLOW, 8, 5);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), head + glm::vec3(0, 0.22f, 0)), 0.26f, 0.04f, 0.25f, green, MAT_METAL, 8);
    lamps_.push_back(head);
}

// N 7th's street-level details from the Street View walk.
void World::buildSeventhStreet() {
    const OsmStreet* s = findStreet("North 7th Street");
    if (!s) return;
    const float westStrip = s->c - s->half - s->strip0 * 0.5f, eastStrip = s->c + s->half + s->strip1 * 0.5f;
    const float westProp = farEdge(*s, false), eastProp = farEdge(*s, true);
    // Poles and wires down the west strip (#7, #8, #12), cobra-head lights on every other pole.
    buildPoleLine(westStrip, {10.0f, 43.0f, 76.0f, 109.0f, 142.0f, 175.0f, 208.0f}, {10.0f, 76.0f, 142.0f, 208.0f});
    // Seventh Street Park's frontage: iron fence between brick pillars, open gate, crape myrtles (#4).
    for (const OsmArea& a : kOsmAreas) {
        if (std::strcmp(a.name, "SEVENTH STREET PARK") != 0) continue;
        const float x = westProp - 0.3f, gz0 = (a.z0 + a.z1) * 0.5f - 0.9f, gz1 = gz0 + 1.8f;
        const glm::vec4 iron = hexColor(0x1C1C1E), hedge = hexColor(0x2F5128);
        buildFence({x, kCurbTop, a.z0 + 0.4f}, {x, kCurbTop, gz0}, 1.2f, FENCE_IRON, iron);
        buildFence({x, kCurbTop, gz1}, {x, kCurbTop, a.z1 - 0.4f}, 1.2f, FENCE_IRON, iron);
        for (float z : {a.z0 + 0.4f, gz0, gz1, a.z1 - 0.4f})
            solid({x - 0.3f, kCurbTop, z - 0.3f}, {x + 0.3f, kCurbTop + 1.5f, z + 0.3f}, kBrick, MAT_BRICK);
        for (glm::vec2 hz : {glm::vec2(a.z0 + 0.8f, gz0 - 0.4f), glm::vec2(gz1 + 0.4f, a.z1 - 0.8f)})   // ivy hedge behind the fence
            solid({x - 1.2f, kCurbTop, hz.x}, {x - 0.5f, kCurbTop + 1.0f, hz.y}, hedge, MAT_LEAVES);
        Rng prng(77);
        for (float z : {a.z0 + 3.0f, gz1 + 2.5f, a.z1 - 2.5f}) buildCrapeMyrtle({x - 2.4f, kCurbTop, z}, prng);
        buildSign({x - 0.2f, kCurbTop + 1.25f, gz0 - 0.9f}, {1, 0, 0}, 1.1f, 0.5f, {"SEVENTH ST", "PARK"}, hexColor(0x1F3B2C), hexColor(0xE8D9A0));
    }
    // The tower's red sign on the corner lawn at North St (#1).
    buildSign({westProp - 2.5f, kCurbTop + 1.2f, L - kNorthStHalf - kCrossStrip - kWalkW - 3.0f}, {1, 0, 0}, 1.4f, 1.0f,
              {"CATHOLIC", "PRESBYTERIAN", "APARTMENTS"}, hexColor(0x8E2A2A), hexColor(0xF2E6D8));
    // East-side parking lot between the white Victorian and 701, with its ONE WAY sign (#23).
    const float pz0 = 176.0f, pz1 = 195.0f;
    visual({eastProp, kCurbTop, pz0}, {eastProp + 21.0f, kCurbTop + 0.014f, pz1}, hexColor(0xA9A69E), MAT_CONCRETE);
    visual({s->c + s->half, kCurbTop, pz0 + 1.5f}, {eastProp, kCurbTop + 0.014f, pz1 - 1.5f}, hexColor(0xA9A69E), MAT_CONCRETE);
    buildCar({eastProp + 6.0f, kCurbTop + 0.014f, 181.0f}, false, hexColor(0xE9E9E9), 1);
    buildCar({eastProp + 9.5f, kCurbTop + 0.014f, 183.5f}, true, hexColor(0x1F2124), 0);
    buildCornerSign({eastStrip, kCurbTop, pz0 + 0.8f}, {-1, 0, 0}, "", "", false, {0, 0, -1});
    // The historic marker on the north-west corner of 7th and Spanish Town Rd (#13).
    buildSign({westStrip - 1.5f, kCurbTop + 1.35f, -kSTRHalf - kCrossStrip - kWalkW - 1.2f}, {0, 0, 1}, 0.8f, 0.55f,
              {"HISTORIC", "SPANISH TOWN", "EST. 1805"}, hexColor(0x1F3B2C), hexColor(0xE8D9A0));
}

// ============================================================================
// Parks and parking lots
// ============================================================================
void World::buildOsmAreas(Rng& rng) {
    for (const OsmArea& a : kOsmAreas) {
        const float w = a.x1 - a.x0, d = a.z1 - a.z0;
        if (a.type == 1) {   // surface parking: asphalt pad on the block with a few cars
            visual({a.x0, kCurbTop, a.z0}, {a.x1, kCurbTop + 0.012f, a.z1}, hexColor(0x47484B), MAT_ASPHALT);
            const bool rowsAlongZ = d > w;
            const float len = rowsAlongZ ? d : w;
            const int n = std::min(6, int(len / 3.0f));
            for (int k = 0; k < n; ++k) {
                if (!rng.chance(0.45f)) continue;
                float t = (float(k) + 0.5f) / float(n);
                glm::vec3 c = rowsAlongZ ? glm::vec3(a.x0 + 2.6f, kCurbTop + 0.012f, a.z0 + t * d)
                                         : glm::vec3(a.x0 + t * w, kCurbTop + 0.012f, a.z0 + 2.6f);
                // Cars are modelled nose north/south; park them across east-west rows only.
                if (!rowsAlongZ || w < 5.5f || !clearOfBuildings(c.x, c.z, 2.6f)) continue;
                buildCar(c, rng.chance(0.5f), hexColor(kCarPalette[size_t(rng.irange(0, 7))]), rng.irange(0, 2));
            }
        } else {             // parks and lawns: live oaks with room under them
            const int n = std::min(6, int(w * d / 350.0f));
            for (int k = 0; k < n; ++k) {
                glm::vec3 base(rng.range(a.x0 + 3.0f, std::max(a.x0 + 3.1f, a.x1 - 3.0f)), kCurbTop,
                               rng.range(a.z0 + 3.0f, std::max(a.z0 + 3.1f, a.z1 - 3.0f)));
                if (clearOfBuildings(base.x, base.z, 2.0f) && !onRoad(base.x, base.z) && !inHandBlock(base.x, base.z))
                    buildLiveOak(base, rng.range(0.8f, 1.1f), rng);
            }
        }
        if (a.name[0] && a.type == 0 && w > 8.0f && d > 8.0f && std::strcmp(a.name, "SEVENTH STREET PARK") != 0)
            buildSign({a.x0 + 2.5f, kCurbTop + 1.0f, a.z0 + 0.8f}, {0, 0, -1}, 2.6f, 0.6f, {a.name}, hexColor(0x1F3B2C),
                      hexColor(0xE8D9A0));
    }
}

// ============================================================================
// Street trees, parked cars and corner signs along the generated streets.
// ============================================================================
void World::buildOsmStreetDressing(Rng& rng) {
    for (const OsmStreet& s : kOsmStreets) {
        auto at = [&](float across, float along) {
            return s.vertical ? glm::vec3(across, kCurbTop, along) : glm::vec3(along, kCurbTop, across);
        };
        // Live oaks in the grass strips (Spanish Town's streets are lined with them).
        for (int sideIdx = 0; sideIdx < 2; ++sideIdx) {
            const bool pos = sideIdx == 1;
            const float strip = pos ? s.strip1 : s.strip0;
            if (strip < 1.0f) continue;
            if (!pos && std::strcmp(s.name, "North 7th Street") == 0) continue;   // poles on 7th's west strip
            const float across = pos ? s.c + s.half + strip * 0.55f : s.c - s.half - strip * 0.55f;
            for (float t = s.a0 + rng.range(6.0f, 16.0f); t < s.a1 - 6.0f; t += rng.range(16.0f, 30.0f)) {
                glm::vec3 p = at(across, t);
                if (inHandBlock(p.x, p.z) || nearCrossing(s, t, 6.0f) || !rng.chance(0.55f)) continue;
                if (!clearOfBuildings(p.x, p.z, 3.0f)) continue;
                if (rng.chance(0.8f)) buildLiveOak(p, rng.range(0.65f, 0.9f), rng);
                else buildCrapeMyrtle(p, rng);
            }
        }
        // Parked cars along the curb of north-south streets (the car model faces north or south).
        if (s.vertical && s.half >= 3.5f) {
            const float across = s.c + s.half - 1.15f;
            for (float t = s.a0 + 8.0f; t < s.a1 - 8.0f; t += rng.range(6.5f, 13.0f)) {
                glm::vec3 p(across, 0.0f, t);
                if (inHandBlock(p.x, p.z) || nearCrossing(s, t, 4.0f) || !rng.chance(0.4f)) continue;
                if (std::strcmp(s.name, "North 7th Street") == 0 && t > 174.0f && t < 197.0f) continue;   // lot entrance
                buildCar(p, rng.chance(0.5f), hexColor(kCarPalette[size_t(rng.irange(0, 7))]), rng.irange(0, 2));
            }
        }
    }
    // Spanish Town's red street-name blades at each crossing (south-east corner).
    for (const OsmStreet& v : kOsmStreets) {
        if (!v.vertical) continue;
        for (const OsmStreet& h : kOsmStreets) {
            if (h.vertical || h.c < v.a0 - 1.0f || h.c > v.a1 + 1.0f || v.c < h.a0 - 1.0f || v.c > h.a1 + 1.0f) continue;
            glm::vec3 base(v.c + v.half + std::max(1.1f, v.strip1 * 0.7f), kCurbTop, h.c + h.half + std::max(1.6f, h.strip1 + 0.4f));
            if (inHandBlock(base.x, base.z) || !clearOfBuildings(base.x, base.z, 0.4f) || onRoad(base.x, base.z)) continue;
            const bool oneWayNorth = std::strcmp(v.name, "North 7th Street") == 0;   // 7th runs north, like 8th
            buildCornerSign(base, {0, 0, 1}, signName(v.name), signName(h.name), false, oneWayNorth ? glm::vec3(0, 0, -1) : glm::vec3(0.0f));
        }
    }
}

// ============================================================================
// Boundaries and landmarks
// ============================================================================
void World::buildBoundaries() {
    // Invisible walls. South: North St's far sidewalk. East: N 9th's far sidewalk, north
    // to the lake. West: N 5th's far sidewalk as far north as Spanish Town Rd; from there
    // the Capitol's garden and grounds are open west to N 3rd St. North: beyond the
    // south shore of Capitol Lake (the water itself stops the cat; see capitol.cpp).
    // FUTURE(MAP): downtown south of the Capitol, and the lake's north shore.
    const OsmStreet* fifth = findStreet("North 5th Street");
    const OsmStreet* str = findStreet("Spanish Town Road");
    const float west = (fifth ? farEdge(*fifth, false) : kOsmX0) - 0.3f;
    const float strNorth = (str ? farEdge(*str, false) : -6.5f) - 0.3f;
    const float farWest = -612.0f, north = -472.0f;
    const float east = kNinthX + kRoadHalf + kWalkW + 0.3f + 0.2f;
    const float south = L + kNorthStHalf + kCrossStrip + kWalkW + 0.3f;
    const glm::vec3 c(0.5f);
    const uint32_t f = COL_SOLID | COL_NO_CAMERA;
    collider({east, -5.0f, north - 1.0f}, {east + 1.0f, 30.0f, south + 1.0f}, c, f);
    collider({west - 1.0f, -5.0f, strNorth}, {west, 30.0f, south + 1.0f}, c, f);
    collider({farWest - 1.0f, -5.0f, strNorth}, {west, 30.0f, strNorth + 1.0f}, c, f);
    collider({farWest - 1.0f, -5.0f, north - 1.0f}, {farWest, 30.0f, strNorth + 1.0f}, c, f);
    collider({farWest - 1.0f, -5.0f, north - 1.0f}, {east + 1.0f, 30.0f, north}, c, f);
    collider({farWest - 1.0f, -5.0f, south}, {east + 1.0f, 30.0f, south + 1.0f}, c, f);
}

} // namespace catops
