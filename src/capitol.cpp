// capitol.cpp - the Capitol grounds north-west of Spanish Town.
//
// The Louisiana State Capitol and the Huey P. Long Garden in front of it, Louisiana
// Veterans Memorial Park with the Old Arsenal Powder Magazine, and Capitol Lake Drive
// along the south shore of Capitol Lake. tools/osm_to_world.py writes the roads,
// footpaths, lake outline, parks, lots, footprints and monuments into
// src/osm_capitol.inc (already in game coordinates); this file builds them. The
// Capitol itself is modelled by hand on its OpenStreetMap footprint.
//
// Map data (c) OpenStreetMap contributors, ODbL 1.0.
#include "world.h"
#include "text.h"
#include "world_common.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace catops {

using namespace mapdim;

namespace {
#include "osm_capitol.inc"

// Surface heights over the lawn (kCurbTop), a few millimetres apart so the cat walks on
// them, not in them. The water is cut away under the causeway over the lake's channel.
constexpr float kParkingY = kCurbTop + 0.006f, kPathY = kCurbTop + 0.009f, kRoadY = kCurbTop + 0.012f,
                kWaterY = kCurbTop + 0.03f, kBankY = kCurbTop + 0.04f;

// Playable extent of the grounds (the walls are in World::buildBoundaries).
constexpr float kWestWall = -612.0f, kNorthWall = -472.0f;

const glm::vec4 kLimestone = hexColor(0xDDD6C4), kLimeTrim = hexColor(0xBDB4A0), kBronze = hexColor(0x4B5A49);

glm::vec2 point(const CapPath& p, int i) {
    const CapPoint& q = kCapPoints[p.first + i];
    return {q.x, q.z};
}

// Model footprint of the Capitol: the OSM outline minus the service drive behind it.
constexpr float kCapX0 = kCapitolX0, kCapX1 = kCapitolX1, kCapZ0 = kCapitolZ0 + 6.0f, kCapZ1 = kCapitolZ1;
constexpr float kCapCX = (kCapX0 + kCapX1) * 0.5f;
constexpr int kStairSteps = 48;                       // the 48 steps, one per state in 1932
constexpr float kRiser = 0.17f, kTread = 0.36f;
constexpr float kTerraceD = 4.0f;                     // landing in front of the doors
constexpr float kStairFootZ = kCapZ1 + kTerraceD + kStairSteps * kTread;

// The building and its staircase (keepClear) or just the building.
bool inCapitol(float x, float z, float margin, bool keepClear = true) {
    return x > kCapX0 - margin && x < kCapX1 + margin && z > kCapZ0 - margin && z < (keepClear ? kStairFootZ : kCapZ1) + margin;
}

bool inWater(float x, float z, float margin) {
    for (const OsmRect& r : kCapWaterRects)
        if (x > r.x0 - margin && x < r.x1 + margin && z > r.z0 - margin && z < r.z1 + margin) return true;
    return false;
}

bool inPlayArea(float x, float z) {
    if (x < kWestWall || z < kNorthWall || x > kNinthX + 5.0f) return false;
    return z < -228.0f || x < -360.0f;
}

// Distance from (x, z) to the nearest road or footpath centreline minus its half width.
float clearance(float x, float z) {
    float best = 1e9f;
    const glm::vec2 q(x, z);
    for (const CapPath& p : kCapPaths) {
        if (p.kind > 1) continue;
        for (int i = 0; i + 1 < p.count; ++i) {
            glm::vec2 a = point(p, i), b = point(p, i + 1), ab = b - a;
            float t = glm::clamp(glm::dot(q - a, ab) / std::max(glm::dot(ab, ab), 1e-6f), 0.0f, 1.0f);
            best = std::min(best, glm::length(q - (a + ab * t)) - p.half);
        }
    }
    return best;
}

bool clearOfGroundsBuildings(float x, float z, float r) {
    for (const CapBuilding& b : kCapBuildings)
        if (x > b.x0 - r && x < b.x1 + r && z > b.z0 - r && z < b.z1 + r) return false;
    return !inCapitol(x, z, r);
}
} // namespace

// ============================================================================
// Flat ribbon along a polyline (roads, footpaths, the lake's bank). Each segment is
// stretched by its half width at both ends so the joints have no gaps.
// ============================================================================
void World::buildRibbon(const CapPath& p, float y, float hw, const glm::vec4& color, int mat) {
    for (int i = 0; i + 1 < p.count; ++i) {
        glm::vec2 a = point(p, i), b = point(p, i + 1);
        glm::vec2 mid = (a + b) * 0.5f;
        if (p.kind <= 1 && inCapitol(mid.x, mid.y, -1.0f, false)) continue;   // the entrance walk under the building
        if (p.kind <= 1 && mid.y > -9.5f && mid.x < -356.0f) continue;      // Spanish Town Rd and its sidewalk are real now (west_end.cpp)
        float len = glm::length(b - a);
        if (len < 0.05f) continue;
        glm::vec2 d = (b - a) / len, n(-d.y, d.x);
        a -= d * hw;
        b += d * hw;
        mesh_.quad({a.x - n.x * hw, y, a.y - n.y * hw}, {b.x - n.x * hw, y, b.y - n.y * hw},
                   {b.x + n.x * hw, y, b.y + n.y * hw}, {a.x + n.x * hw, y, a.y + n.y * hw}, color, mat);
    }
}

// ============================================================================
// The grounds
// ============================================================================
void World::buildCapitolGrounds() {
    Rng rng(1899);   // a stream of its own: nothing here moves Spanish Town's randomness

    // ---- Capitol Lake: rippled surface, riprap bank, and invisible walls over the water.
    const glm::vec4 water = hexColor(0x3D6B74), riprap = hexColor(0x857C6A), stone = hexColor(0x9A9182);
    for (const CapTri& t : kCapWater)
        mesh_.triangle({t.x0, kWaterY, t.z0}, {t.x1, kWaterY, t.z1}, {t.x2, kWaterY, t.z2}, water, MAT_WATER);
    for (const OsmRect& r : kCapWaterRects)
        collider({r.x0, -5.0f, r.z0}, {r.x1, 30.0f, r.z1}, glm::vec3(water), COL_SOLID | COL_NO_CAMERA);
    // The lawn beyond the street grid is one big visual slab (buildGround); give the
    // walkable grounds a floor at lawn height.
    collider({kWestWall - 2.0f, -1.0f, kNorthWall - 2.0f}, {kGridX0, kCurbTop, -11.0f}, glm::vec3(kGrass), COL_SOLID);
    collider({kGridX0, -1.0f, kNorthWall - 2.0f}, {kNinthX + 10.0f, kCurbTop, kGridZ0}, glm::vec3(kGrass), COL_SOLID);
    for (const CapPath& p : kCapPaths) {
        if (p.kind != 3) continue;
        buildRibbon(p, kBankY, 0.7f, riprap, MAT_DIRT);
        for (int i = 0; i + 1 < p.count; ++i) {   // boulders along the bank near the walkable shore
            glm::vec2 a = point(p, i), b = point(p, i + 1);
            if (a.y < -560.0f || a.x < -650.0f) continue;
            float len = glm::length(b - a);
            for (float t = rng.range(0.0f, 3.0f); t < len; t += rng.range(2.5f, 5.0f)) {
                glm::vec2 c = a + (b - a) * (t / len);
                float s = rng.range(0.25f, 0.55f);
                visual({c.x - s, kCurbTop, c.y - s * 0.8f}, {c.x + s, kCurbTop + s * 0.7f, c.y + s * 0.8f},
                       rng.chance(0.5f) ? stone : riprap, MAT_CONCRETE);
            }
        }
    }

    // ---- Roads, footpaths and the rows of oaks from the map.
    const glm::vec4 asphalt = hexColor(0x3E3F42), walk = hexColor(0xC9C4B8);
    for (const CapPath& p : kCapPaths) {
        if (p.kind == 0) buildRibbon(p, kRoadY, p.half, asphalt, MAT_ASPHALT);
        else if (p.kind == 1) buildRibbon(p, kPathY, p.half, walk, MAT_CONCRETE);
        else if (p.kind == 2)
            for (int i = 0; i + 1 < p.count; ++i) {
                glm::vec2 a = point(p, i), b = point(p, i + 1);
                float len = glm::length(b - a);
                for (float t = 0.0f; t < len; t += 11.0f) {
                    glm::vec2 c = a + (b - a) * (t / len);
                    if (clearance(c.x, c.y) > 1.5f && !inWater(c.x, c.y, 2.0f))
                        buildLiveOak({c.x, kCurbTop, c.y}, rng.range(0.85f, 1.05f), rng);
                }
            }
    }

    // ---- Parks, gardens and the Capitol's parking lots.
    std::vector<std::string> signed_;
    for (const OsmArea& a : kCapAreas) {
        const float w = a.x1 - a.x0, d = a.z1 - a.z0;
        if (a.type == 1) {
            visual({a.x0, kCurbTop, a.z0}, {a.x1, kParkingY, a.z1}, hexColor(0x47484B), MAT_ASPHALT);
            if (w < 6.0f || d < 5.4f) continue;
            for (float z : {a.z0 + 2.6f, a.z1 - 2.6f}) {   // nose-in rows along the lot's long side
                if (d < 10.5f && z != a.z0 + 2.6f) continue;
                for (float x = a.x0 + 1.4f; x < a.x1 - 1.3f; x += 2.8f)
                    if (rng.chance(0.45f) && clearOfGroundsBuildings(x, z, 2.8f))   // (some lots run up to the Capitol)
                        buildCar({x, kParkingY, z}, z > (a.z0 + a.z1) * 0.5f, hexColor(kCarPalette[size_t(rng.irange(0, 7))]),
                                 rng.irange(0, 2));
            }
        } else {
            const int n = std::min(5, int(w * d / 420.0f));
            for (int k = 0; k < n; ++k) {
                float x = rng.range(a.x0 + 3.0f, std::max(a.x0 + 3.1f, a.x1 - 3.0f));
                float z = rng.range(a.z0 + 3.0f, std::max(a.z0 + 3.1f, a.z1 - 3.0f));
                bool openLawn = std::strcmp(a.name, "HUEY P LONG GARDEN") == 0 && std::fabs(x - kCapCX) < 45.0f;
                if (!openLawn && clearance(x, z) > 2.5f && clearOfGroundsBuildings(x, z, 3.0f) && !inWater(x, z, 3.0f))
                    buildLiveOak({x, kCurbTop, z}, rng.range(0.85f, 1.15f), rng);
            }
            // One name sign per park, on its biggest piece's south-east corner.
            if (a.name[0] && w > 20.0f && d > 20.0f &&
                std::find(signed_.begin(), signed_.end(), a.name) == signed_.end() && inPlayArea(a.x1 - 3.0f, a.z1 - 1.0f)) {
                signed_.push_back(a.name);
                std::string name = a.name;
                if (name == "LOUISIANA VETERANS MEMORIAL") name = "LOUISIANA VETERANS MEMORIAL PARK";
                buildSign({a.x1 - 4.0f, kCurbTop + 1.0f, a.z1 - 1.0f}, {0, 0, 1}, std::max(2.6f, 0.11f * float(name.size()) + 0.6f), 0.6f,
                          {name}, hexColor(0x1F3B2C), hexColor(0xE8D9A0));
            }
        }
    }

    // ---- Buildings: the Capitol, the Powder Magazine, the Pentagon Barracks and the Annex.
    buildCapitol();
    for (const CapBuilding& b : kCapBuildings) {
        if (std::strstr(b.name, "POWDER MAGAZINE")) buildPowderMagazine(b);
        else buildGroundsBuilding(b);
    }

    // ---- Monuments: Huey P. Long's grave and statue; the veterans' memorials.
    for (const CapMonument& m : kCapMonuments) {
        const glm::vec3 base(m.x, kCurbTop, m.z);
        if (std::strstr(m.name, "HUEY P LONG")) {
            const glm::vec4 granite = hexColor(0x8E8A84);
            solid(base + glm::vec3(-4.6f, 0, -4.6f), base + glm::vec3(4.6f, 0.17f, 4.6f), granite, MAT_CONCRETE);   // two steps up
            solid(base + glm::vec3(-4.0f, 0, -4.0f), base + glm::vec3(4.0f, 0.35f, 4.0f), granite, MAT_CONCRETE);
            solid(base + glm::vec3(-1.3f, 0.35f, -1.3f), base + glm::vec3(1.3f, 3.6f, 1.3f), kLimestone, MAT_CONCRETE);
            solid(base + glm::vec3(-1.5f, 3.6f, -1.5f), base + glm::vec3(1.5f, 3.9f, 1.5f), kLimeTrim, MAT_CONCRETE);
            buildCapitolStatue(base + glm::vec3(0, 3.9f, 0), PI);   // faces north, up the axis to the Capitol
            buildSign(base + glm::vec3(0, 1.9f, -1.33f), {0, 0, -1}, 2.2f, 0.5f, {"HUEY P. LONG", "1893 - 1935"}, kLimestone,
                      hexColor(0x3A3A36));
            for (float s : {-1.0f, 1.0f})   // flower beds either side
                visual(base + glm::vec3(s * 6.5f - 1.5f, 0, -1.0f), base + glm::vec3(s * 6.5f + 1.5f, 0.25f, 1.0f), hexColor(0xB0384A),
                       MAT_LEAVES);
        } else if (m.plaque) {
            solid(base + glm::vec3(-0.06f, 0, -0.06f), base + glm::vec3(0.06f, 0.8f, 0.06f), hexColor(0x2A2A2A), MAT_METAL);
            std::string name = m.name;
            std::vector<std::string> lines;
            while (name.size() > 16) {   // wrap at a space
                size_t cut = name.rfind(' ', 16);
                if (cut == std::string::npos || cut == 0) cut = 16;
                lines.push_back(name.substr(0, cut));
                name = name.substr(cut + (name[cut] == ' ' ? 1 : 0));
            }
            lines.push_back(name);
            buildSign(base + glm::vec3(0, 1.0f, 0), {0, 0, 1}, 0.9f, 0.18f + 0.12f * float(lines.size()), lines, hexColor(0x5A4630),
                      hexColor(0xE8D9A0));
        } else {   // granite stele on a plinth
            const glm::vec4 granite = hexColor(0x55565B);
            solid(base + glm::vec3(-1.0f, 0, -0.6f), base + glm::vec3(1.0f, 0.3f, 0.6f), hexColor(0x8E8A84), MAT_CONCRETE);
            solid(base + glm::vec3(-0.7f, 0.3f, -0.18f), base + glm::vec3(0.7f, 2.2f, 0.18f), granite, MAT_PAINT);
        }
    }

    // ---- Lamp posts: along Capitol Lake Drive on the land side, and along the park walks.
    auto tryLamp = [&](glm::vec2 c, float minGap) {
        if (!inPlayArea(c.x, c.y) || inWater(c.x, c.y, 2.5f) || inCapitol(c.x, c.y, 3.0f) || !clearOfGroundsBuildings(c.x, c.y, 1.5f))
            return;
        for (const glm::vec3& l : lamps_)
            if (glm::length(glm::vec2(l.x, l.z) - c) < minGap) return;
        if (clearance(c.x, c.y) < 0.3f) return;
        buildLampPost({c.x, kCurbTop, c.y});
    };
    for (const CapPath& p : kCapPaths) {
        if (p.kind > 1) continue;
        const bool drive = std::strstr(p.name, "CAPITOL LAKE DRIVE") || std::strstr(p.name, "CAPITOL ACCESS ROAD") ||
                           std::strstr(p.name, "STATE CAPITOL DRIVE");
        if (p.kind == 0 && !drive) continue;
        const float spacing = p.kind == 0 ? 34.0f : 30.0f, off = p.half + (p.kind == 0 ? 1.4f : 0.6f);
        float next = spacing * 0.5f;   // distance along this segment to the next lamp
        for (int i = 0; i + 1 < p.count; ++i) {
            glm::vec2 a = point(p, i), b = point(p, i + 1);
            float len = glm::length(b - a);
            if (len < 0.1f) continue;
            glm::vec2 d = (b - a) / len, n(-d.y, d.x);
            for (; next < len; next += spacing) {
                glm::vec2 c = a + d * next;
                // The land side: whichever side is farther from the lake.
                glm::vec2 s0 = c + n * off, s1 = c - n * off;
                tryLamp(inWater(s0.x, s0.y, 6.0f) ? s1 : s0, p.kind == 0 ? 24.0f : 20.0f);
            }
            next -= len;
        }
    }

    // ---- Signs at the Capitol's front plaza and on the shore.
    buildSign({kCapCX + 22.0f, kCurbTop + 1.1f, kStairFootZ + 6.0f}, {0, 0, 1}, 3.4f, 0.8f, {"LOUISIANA", "STATE CAPITOL"},
              hexColor(0x1F3B2C), hexColor(0xE8D9A0));
    buildSign({-160.0f, kCurbTop + 1.0f, -372.0f}, {0, 0, 1}, 2.2f, 0.55f, {"CAPITOL LAKE"}, hexColor(0x1F3B2C), hexColor(0xE8D9A0));
}

// ============================================================================
// The Louisiana State Capitol (1932): a 34-floor limestone tower, 137 m to the
// tip of its lantern, over a long base with the House and Senate wings. The 48
// steps of the grand staircase rise from the garden to the bronze doors.
// ============================================================================
void World::buildCapitol() {
    const float y0 = kCurbTop, cx = kCapCX, zc = (kCapZ0 + kCapZ1) * 0.5f;
    const glm::vec4 stone = kLimestone, trim = kLimeTrim, glass = hexColor(0x3A4350), dark = hexColor(0x6E6A60);
    auto block = [&](float x0, float x1, float h0, float h1, float z0, float z1) {
        solid({x0, h0, z0}, {x1, h1, z1}, stone, MAT_CONCRETE);
    };
    // Base course, then the wings and the taller central block.
    solid({kCapX0 - 1.0f, y0, kCapZ0 - 1.0f}, {kCapX1 + 1.0f, y0 + 2.5f, kCapZ1 + 1.0f}, trim, MAT_CONCRETE);
    block(kCapX0, cx - 20.0f, y0 + 2.5f, y0 + 21.0f, kCapZ0 + 1.5f, kCapZ1 - 2.0f);
    block(cx + 20.0f, kCapX1, y0 + 2.5f, y0 + 21.0f, kCapZ0 + 1.5f, kCapZ1 - 2.0f);
    block(cx - 20.0f, cx + 20.0f, y0 + 2.5f, y0 + 27.0f, kCapZ0, kCapZ1);
    for (float s : {-1.0f, 1.0f}) {   // cornices and the chamber skylights' parapets
        float xa = s < 0 ? kCapX0 - 0.4f : cx + 20.0f, xb = s < 0 ? cx - 20.0f : kCapX1 + 0.4f;
        visual({xa, y0 + 21.0f, kCapZ0 + 1.1f}, {xb, y0 + 22.2f, kCapZ1 - 1.6f}, trim, MAT_CONCRETE);
    }
    visual({cx - 20.4f, y0 + 27.0f, kCapZ0 - 0.4f}, {cx + 20.4f, y0 + 28.4f, kCapZ1 + 0.4f}, trim, MAT_CONCRETE);

    // Windows: tall bays between pilasters on every face of the wings and the centre.
    auto windowsZ = [&](float x0, float x1, float z, float h0, float h1, float bay) {   // on a face at constant z
        for (float x = x0 + bay * 0.5f; x < x1 - bay * 0.4f; x += bay)
            visual({x - bay * 0.22f, h0, z - 0.08f}, {x + bay * 0.22f, h1, z + 0.08f}, glass, MAT_GLASS);
    };
    auto windowsX = [&](float z0, float z1, float x, float h0, float h1, float bay) {
        for (float z = z0 + bay * 0.5f; z < z1 - bay * 0.4f; z += bay)
            visual({x - 0.08f, h0, z - bay * 0.22f}, {x + 0.08f, h1, z + bay * 0.22f}, glass, MAT_GLASS);
    };
    for (float h : {y0 + 4.0f, y0 + 12.0f}) {
        float h1 = h + 6.5f;
        windowsZ(kCapX0, cx - 20.0f, kCapZ1 - 2.0f, h, h1, 3.6f);
        windowsZ(cx + 20.0f, kCapX1, kCapZ1 - 2.0f, h, h1, 3.6f);
        windowsZ(kCapX0, cx - 20.0f, kCapZ0 + 1.5f, h, h1, 3.6f);
        windowsZ(cx + 20.0f, kCapX1, kCapZ0 + 1.5f, h, h1, 3.6f);
        windowsX(kCapZ0 + 1.5f, kCapZ1 - 2.0f, kCapX0, h, h1, 3.6f);
        windowsX(kCapZ0 + 1.5f, kCapZ1 - 2.0f, kCapX1, h, h1, 3.6f);
        windowsZ(cx - 20.0f, cx - 12.0f, kCapZ1, h, h1, 3.0f);
        windowsZ(cx + 12.0f, cx + 20.0f, kCapZ1, h, h1, 3.0f);
    }

    // Grand staircase: terrace at the doors, 48 steps down to the plaza, cheek walls
    // and the two sculpture groups (The Patriots, The Pioneers) at the foot.
    const float top = y0 + kStairSteps * kRiser;
    solid({cx - 14.0f, y0, kCapZ1}, {cx + 14.0f, top, kCapZ1 + kTerraceD}, stone, MAT_CONCRETE);
    for (int i = 0; i < kStairSteps; ++i) {
        float zf = kStairFootZ - float(i) * kTread;
        solid({cx - 12.0f, y0, zf - kTread}, {cx + 12.0f, y0 + float(i + 1) * kRiser, zf}, stone, MAT_CONCRETE);
    }
    for (float s : {-1.0f, 1.0f}) {
        float xa = cx + s * 12.0f, xb = cx + s * 14.0f;
        for (int k = 0; k < 6; ++k) {   // the cheek wall steps down with the stair in six courses
            float z0 = kCapZ1 + kTerraceD + float(k) * (kStairSteps * kTread / 6.0f), z1 = z0 + kStairSteps * kTread / 6.0f;
            float h = top + 0.9f - float(k) * (kStairSteps * kRiser / 6.0f);
            solid({std::min(xa, xb), y0, z0}, {std::max(xa, xb), h, z1}, trim, MAT_CONCRETE);
        }
        glm::vec3 pb(cx + s * 17.5f, y0, kStairFootZ - 2.5f);   // sculpture group on its plinth
        solid(pb + glm::vec3(-3.0f, 0, -2.5f), pb + glm::vec3(3.0f, 2.2f, 2.5f), trim, MAT_CONCRETE);
        for (int f = -1; f <= 1; ++f) {
            glm::vec3 fb = pb + glm::vec3(float(f) * 1.6f, 2.2f, float(f) * 0.4f);
            solid(fb + glm::vec3(-0.5f, 0, -0.4f), fb + glm::vec3(0.5f, 2.6f + 0.3f * float(f == 0), 0.4f), stone, MAT_CONCRETE);
            mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), fb + glm::vec3(0, 3.0f + 0.3f * float(f == 0), 0)), {0.32f, 0.38f, 0.32f},
                            stone, MAT_CONCRETE, 8, 6);
        }
    }
    // Portico: four piers before the recessed bronze doors, under the name frieze.
    for (int k = 0; k < 4; ++k) {
        float x = cx - 9.0f + float(k) * 6.0f;
        solid({x - 0.9f, top, kCapZ1 + 0.2f}, {x + 0.9f, y0 + 22.0f, kCapZ1 + 1.6f}, stone, MAT_CONCRETE);
    }
    visual({cx - 11.0f, y0 + 22.0f, kCapZ1}, {cx + 11.0f, y0 + 25.5f, kCapZ1 + 1.8f}, trim, MAT_CONCRETE);
    for (int k = 0; k < 3; ++k) {
        float x = cx - 6.0f + float(k) * 6.0f;
        visual({x - 1.4f, top, kCapZ1 - 0.1f}, {x + 1.4f, top + 6.0f, kCapZ1 + 0.1f}, hexColor(0x5A4630), MAT_METAL);
        visual({x - 1.6f, top + 6.6f, kCapZ1 - 0.1f}, {x + 1.6f, y0 + 21.0f, kCapZ1 + 0.1f}, glass, MAT_GLASS);
    }
    {
        const float px = 0.42f;
        const std::string name = "STATE CAPITOL";
        drawText(mesh_, {cx - (textWidth(name, px) - px) * 0.5f, y0 + 24.5f, kCapZ1 + 1.86f}, {1, 0, 0}, -UP, px, name, dark, MAT_UNLIT);
    }

    // The tower: setbacks at 90, 105 and 115 m, an octagonal lantern and the cupola.
    struct Stage { float half, h0, h1; };
    const Stage stages[] = {{13.0f, 27.0f, 90.0f}, {11.0f, 90.0f, 105.0f}, {9.0f, 105.0f, 115.0f}};
    for (const Stage& st : stages) {
        solid({cx - st.half, y0 + st.h0, zc - st.half}, {cx + st.half, y0 + st.h1, zc + st.half}, stone, MAT_CONCRETE);
        visual({cx - st.half - 0.4f, y0 + st.h1 - 1.2f, zc - st.half - 0.4f}, {cx + st.half + 0.4f, y0 + st.h1, zc + st.half + 0.4f}, trim,
               MAT_CONCRETE);
        // Vertical window strips between the piers, on all four faces.
        const int n = int(st.half / 2.6f);
        for (int k = -n; k <= n; ++k) {
            float u = float(k) * (st.half / float(n + 1)) * 1.0f;
            float a = st.h0 + 2.5f, b = st.h1 - 2.5f;
            visual({cx + u - 0.55f, y0 + a, zc + st.half - 0.05f}, {cx + u + 0.55f, y0 + b, zc + st.half + 0.12f}, glass, MAT_GLASS);
            visual({cx + u - 0.55f, y0 + a, zc - st.half - 0.12f}, {cx + u + 0.55f, y0 + b, zc - st.half + 0.05f}, glass, MAT_GLASS);
            visual({cx + st.half - 0.05f, y0 + a, zc + u - 0.55f}, {cx + st.half + 0.12f, y0 + b, zc + u + 0.55f}, glass, MAT_GLASS);
            visual({cx - st.half - 0.12f, y0 + a, zc + u - 0.55f}, {cx - st.half + 0.05f, y0 + b, zc + u + 0.55f}, glass, MAT_GLASS);
        }
    }
    for (float sx : {-1.0f, 1.0f})   // corner buttresses on the main shaft
        for (float sz : {-1.0f, 1.0f})
            solid({cx + sx * 13.0f - 1.4f, y0 + 27.0f, zc + sz * 13.0f - 1.4f}, {cx + sx * 13.0f + 1.4f, y0 + 86.0f, zc + sz * 13.0f + 1.4f},
                  stone, MAT_CONCRETE);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), {cx, y0 + 115.0f, zc}), 7.0f, 6.4f, 10.0f, stone, MAT_CONCRETE, 8);
    for (int k = 0; k < 8; ++k) {   // lantern windows
        float a = float(k) * PI / 4.0f + PI / 8.0f;
        glm::vec3 c(cx + std::cos(a) * 6.75f, y0 + 120.0f, zc + std::sin(a) * 6.75f);
        visual(c - glm::vec3(0.6f, 3.5f, 0.6f), c + glm::vec3(0.6f, 3.5f, 0.6f), glass, MAT_GLASS);
    }
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), {cx, y0 + 125.0f, zc}), 6.4f, 2.2f, 7.0f, trim, MAT_CONCRETE, 8);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), {cx, y0 + 132.0f, zc}), 1.0f, 0.2f, 5.0f, kBronze, MAT_METAL, 6);
    collider({cx - 7.0f, y0 + 115.0f, zc - 7.0f}, {cx + 7.0f, y0 + 132.0f, zc + 7.0f}, glm::vec3(stone), COL_SOLID);
}

// Bronze figure on the Huey P. Long memorial, after Charles Keck's statue: standing,
// coat buttoned, facing the Capitol.
void World::buildCapitolStatue(const glm::vec3& b, float yaw) {
    glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1.0f), b), yaw, UP);
    auto at = [&](glm::vec3 p) { return glm::vec3(m * glm::vec4(p, 1.0f)); };
    for (float s : {-1.0f, 1.0f}) mesh_.limb(at({s * 0.2f, 0.0f, 0}), at({s * 0.18f, 1.2f, 0}), 0.16f, 0.15f, kBronze, MAT_METAL, 6);
    mesh_.limb(at({0, 1.1f, 0}), at({0, 2.3f, 0}), 0.42f, 0.36f, kBronze, MAT_METAL, 8);                        // coat
    for (float s : {-1.0f, 1.0f}) mesh_.limb(at({s * 0.45f, 2.2f, 0}), at({s * 0.55f, 1.35f, 0.1f}), 0.12f, 0.1f, kBronze, MAT_METAL, 6);
    mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), at({0, 2.6f, 0})), {0.2f, 0.25f, 0.21f}, kBronze, MAT_METAL, 8, 6);
    collider(b - glm::vec3(0.5f, 0, 0.5f), b + glm::vec3(0.5f, 2.9f, 0.5f), glm::vec3(kBronze), COL_SOLID);
}

// The Old Arsenal Powder Magazine (1838): a small brick magazine with a gabled roof,
// inside a low brick wall. Today the Old Arsenal Museum.
void World::buildPowderMagazine(const CapBuilding& b) {
    const glm::vec4 roof = hexColor(0x5E5A55), white = hexColor(0xF2F0E8);
    const float cx = (b.x0 + b.x1) * 0.5f, cz = (b.z0 + b.z1) * 0.5f;
    // The OSM outline includes the walled yard; the magazine sits in its middle.
    const float hx = (b.x1 - b.x0) * 0.32f, hz = (b.z1 - b.z0) * 0.3f, H = kCurbTop + 5.0f;
    solid({cx - hx, kCurbTop, cz - hz}, {cx + hx, H, cz + hz}, kBrick, MAT_BRICK);
    visual({cx - hx - 0.2f, H, cz - hz - 0.2f}, {cx + hx + 0.2f, H + 0.3f, cz + hz + 0.2f}, white, MAT_FLAT);
    mesh_.gableRoof({cx - hx - 0.5f, H + 0.3f, cz - hz - 0.5f}, {cx + hx + 0.5f, H + 0.3f, cz + hz + 0.5f}, 2.4f, true, roof, kBrick, MAT_BRICK);
    visual({cx - 0.8f, kCurbTop, cz + hz - 0.05f}, {cx + 0.8f, kCurbTop + 2.6f, cz + hz + 0.1f}, hexColor(0x3B2A1E), MAT_WOOD);
    // The yard wall, open on the south toward the walk.
    const float wx0 = b.x0 + 0.3f, wx1 = b.x1 - 0.3f, wz0 = b.z0 + 0.3f, wz1 = b.z1 - 0.3f, wh = kCurbTop + 1.4f;
    solid({wx0, kCurbTop, wz0}, {wx1, wh, wz0 + 0.4f}, kBrick, MAT_BRICK);
    solid({wx0, kCurbTop, wz0}, {wx0 + 0.4f, wh, wz1}, kBrick, MAT_BRICK);
    solid({wx1 - 0.4f, kCurbTop, wz0}, {wx1, wh, wz1}, kBrick, MAT_BRICK);
    solid({wx0, kCurbTop, wz1 - 0.4f}, {cx - 1.4f, wh, wz1}, kBrick, MAT_BRICK);
    solid({cx + 1.4f, kCurbTop, wz1 - 0.4f}, {wx1, wh, wz1}, kBrick, MAT_BRICK);
    buildSign({cx + 3.0f, kCurbTop + 1.0f, wz1 + 1.2f}, {0, 0, 1}, 2.2f, 0.55f, {"OLD ARSENAL", "MUSEUM"}, hexColor(0x1F3B2C),
              hexColor(0xE8D9A0));
}

// Other buildings on the grounds: the Pentagon Barracks (brick, two storeys of
// white-columned galleries), the Capitol Annex (limestone offices) and small sheds.
void World::buildGroundsBuilding(const CapBuilding& b) {
    const float w = b.x1 - b.x0, d = b.z1 - b.z0;
    const glm::vec4 white = hexColor(0xF2F0E8), roof = hexColor(0x55595F), glass = hexColor(0x3A4350);
    if (std::strstr(b.name, "PENTAGON BARRACKS")) {
        const bool alongX = w > d;
        const float g = 2.2f;   // gallery depth on both long sides
        glm::vec3 mn(b.x0 + (alongX ? 0.0f : g), kCurbTop, b.z0 + (alongX ? g : 0.0f));
        glm::vec3 mx(b.x1 - (alongX ? 0.0f : g), kCurbTop + 8.5f, b.z1 - (alongX ? g : 0.0f));
        solid(mn, mx, kBrick, MAT_BRICK);
        for (float lvl : {kCurbTop + 4.2f, kCurbTop + 8.5f})
            visual({b.x0, lvl - 0.25f, b.z0}, {b.x1, lvl, b.z1}, white, MAT_WOOD);
        const float len = alongX ? w : d;
        for (float t = 0.6f; t < len - 0.4f; t += 3.0f)
            for (int side = 0; side < 2; ++side) {
                float a = alongX ? b.x0 + t : (side ? b.x1 - 0.5f : b.x0 + 0.2f);
                float c = alongX ? (side ? b.z1 - 0.5f : b.z0 + 0.2f) : b.z0 + t;
                solid({a, kCurbTop, c}, {a + 0.3f, kCurbTop + 8.5f, c + 0.3f}, white, MAT_FLAT);
            }
        mesh_.hipRoof({b.x0 - 0.3f, kCurbTop + 8.5f, b.z0 - 0.3f}, {b.x1 + 0.3f, kCurbTop + 8.5f, b.z1 + 0.3f}, 3.2f, roof);
        return;
    }
    const bool annex = std::strstr(b.name, "ANNEX") != nullptr;
    const float H = annex ? kCurbTop + 15.0f : kCurbTop + 3.8f;
    const glm::vec4 wall = annex ? kLimestone : hexColor(0xB8B4AA);
    if (b.rectCount > 0)
        for (int k = 0; k < b.rectCount; ++k) {
            const OsmRect& r = kCapRects[b.firstRect + k];
            solid({r.x0, kCurbTop, r.z0}, {r.x1, H, r.z1}, wall, MAT_CONCRETE);
        }
    else
        solid({b.x0, kCurbTop, b.z0}, {b.x1, H, b.z1}, wall, MAT_CONCRETE);
    if (annex)
        for (float y : {kCurbTop + 2.0f, kCurbTop + 6.0f, kCurbTop + 10.0f})
            for (float z = b.z0 + 2.0f; z < b.z1 - 1.5f; z += 3.2f)
                visual({b.x1 - 0.05f, y, z}, {b.x1 + 0.1f, y + 2.4f, z + 1.6f}, glass, MAT_GLASS);
}

} // namespace catops
