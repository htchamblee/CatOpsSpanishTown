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
    visual({kOsmX0, 0.0f, -F}, {F, kCurbTop, kOsmZ0}, kGrass, MAT_GRASS);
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
            // East of N 9th the hand-tuned strip keeps no sidewalk on the cross streets.
            auto side = [&](float px, float pz, bool vert, bool positive) {
                if (px < x0 || px > x1 || pz < z0 || pz > z1) return none;
                const OsmStreet* s = streetAt(px, pz);
                if (!s || s->vertical != vert) return none;   // a street ending here: no sidewalk round its end
                return positive ? Edge{s->strip1, s->walk1} : Edge{s->strip0, s->walk0};
            };
            float ax = xs[size_t(i)], bx = xs[size_t(i + 1)], az = zs[size_t(j)], bz = zs[size_t(j + 1)];
            Edge w = side(ax - 0.1f, cz, true, true), e = side(bx + 0.1f, cz, true, false);
            Edge n = side(cx, az - 0.1f, false, true), s = side(cx, bz + 0.1f, false, false);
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
        if (b.kind == 3 || b.rectCount > 0) buildCivicBlock(b, rng);
        else if (b.kind == 2 || w * d < 28.0f || (b.rear && w * d < 75.0f)) buildOutbuilding(b, rng);
        else buildOsmHouse(b, int(i), rng);
    }
    buildOsmAreas(rng);
    buildOsmStreetDressing(rng);
}

void World::buildOsmHouse(const OsmBuilding& o, int index, Rng& rng) {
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
    lot.label = o.label[0] ? o.label : "ST-" + std::to_string(index);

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

    const float W = h.b1 - h.b0, area = W * depth;
    HouseInfo info;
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
void World::buildCivicBlock(const OsmBuilding& o, Rng& rng) {
    float area = 0.0f;
    std::vector<OsmRect> rects;
    if (o.rectCount > 0)
        for (int i = 0; i < o.rectCount; ++i) rects.push_back(kOsmRects[o.firstRect + i]);
    else
        rects.push_back({o.x0, o.z0, o.x1, o.z1});
    for (const OsmRect& r : rects) area += (r.x1 - r.x0) * (r.z1 - r.z0);
    const int floors = o.levels > 0 ? std::min(o.levels, 12) : (area > 2500.0f ? 4 : area > 900.0f ? 3 : area > 250.0f ? 2 : 1);
    const float FHt = 3.8f, H = float(floors) * FHt + 0.6f;
    const glm::vec4 wall = jitter(pick(rng, kCivicPalette), rng, 0.05f);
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
        if (a.name[0] && a.type == 0 && w > 8.0f && d > 8.0f)   // "SEVENTH STREET PARK"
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
            buildCornerSign(base, {0, 0, 1}, signName(v.name), signName(h.name), false, {0, 0, 0});
        }
    }
}

// ============================================================================
// Boundaries and landmarks
// ============================================================================
void World::buildBoundaries() {
    // Invisible walls at the far sidewalks of N 5th (west), N 9th (east),
    // State Capitol Dr (north) and North St (south).
    // FUTURE(MAP): downtown, the Capitol grounds and the lakes beyond them.
    const OsmStreet* fifth = findStreet("North 5th Street");
    const OsmStreet* capitol = findStreet("State Capitol Drive");
    const float west = (fifth ? farEdge(*fifth, false) : kOsmX0) - 0.3f;
    const float north = (capitol ? farEdge(*capitol, false) : kOsmZ0) - 0.3f;
    const float east = kNinthX + kRoadHalf + kWalkW + 0.3f + 0.2f;
    const float south = L + kNorthStHalf + kCrossStrip + kWalkW + 0.3f;
    const glm::vec3 c(0.5f);
    const uint32_t f = COL_SOLID | COL_NO_CAMERA;
    collider({east, -5.0f, north - 1.0f}, {east + 1.0f, 30.0f, south + 1.0f}, c, f);
    collider({west - 1.0f, -5.0f, north - 1.0f}, {west, 30.0f, south + 1.0f}, c, f);
    collider({west - 1.0f, -5.0f, north - 1.0f}, {east + 1.0f, 30.0f, north}, c, f);
    collider({west - 1.0f, -5.0f, south}, {east + 1.0f, 30.0f, south + 1.0f}, c, f);
}

void World::buildCapitol() {
    // The Louisiana State Capitol (~137 m tower), north-west of Spanish Town at its
    // OpenStreetMap position. Simplified massing: wings, base block, tower, lantern.
    const glm::vec3 c(kCapitolX, 0.0f, kCapitolZ);
    const glm::vec4 stone = hexColor(0xD9D2C0);
    visual(c + glm::vec3(-45, 0, -25), c + glm::vec3(45, 22, 25), stone, MAT_FLAT);
    visual(c + glm::vec3(-16, 0, -16), c + glm::vec3(16, 40, 16), stone, MAT_FLAT);
    visual(c + glm::vec3(-11, 40, -11), c + glm::vec3(11, 105, 11), stone, MAT_FLAT);
    visual(c + glm::vec3(-8, 105, -8), c + glm::vec3(8, 118, 8), stone, MAT_FLAT);
    visual(c + glm::vec3(-5, 118, -5), c + glm::vec3(5, 128, 5), stone, MAT_FLAT);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), c + glm::vec3(0, 128, 0)), 3.5f, 1.5f, 9.0f, stone, MAT_FLAT, 8);
    for (int i = -2; i <= 2; ++i)   // vertical piers on the face toward Spanish Town (south-east)
        for (float sx : {1.0f, -1.0f})
            visual(c + glm::vec3(sx * 11.0f, 45.0f, float(i) * 3.5f - 0.5f), c + glm::vec3(sx * 11.3f, 100.0f, float(i) * 3.5f + 0.5f),
                   hexColor(0x8C8676), MAT_FLAT);
}

} // namespace catops
