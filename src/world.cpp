// world.cpp - procedural-but-deterministic build of N 8th Street, Spanish Town.
//
// Everything here is placeholder geometry made of boxes, ellipsoids and
// cylinders. Each solid piece also registers an axis-aligned collider so the cat
// can bump into it, stand on it, hide under it, or match its colour for camo.
#include "world.h"
#include "text.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace catops {

using namespace mapdim;

namespace {
const float PI = 3.14159265f;
const glm::vec3 UP(0, 1, 0);

// Spanish Town is famously colourful: pastel shotguns, flamingo pink everywhere.
const uint32_t kHousePalette[] = {0xEE8CAE, 0xA98CD1, 0x9AD9B4, 0xF6DF77, 0x4FADB3, 0xF0826A,
                                  0x8EC1E6, 0xB5D65A, 0xEDEBE1, 0x8B98AE, 0x9B5DA8, 0xF2A04E};
const uint32_t kRoofPalette[] = {0x4A4B50, 0x3D6B55, 0x7A3E32, 0xA3A8AE, 0x5A4A42};
const uint32_t kShutterPalette[] = {0x2E4A3A, 0x1F2A36, 0x6B2B3A, 0xF3F1E7, 0x3B5C7A};
const uint32_t kCarPalette[] = {0x9E2B25, 0x2F4F7F, 0xD9D4C7, 0x2E2E30, 0x6F8F6A, 0xC9A227, 0x7B8A93};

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

bool circleRect(const glm::vec2& c, float r, const glm::vec2& mn, const glm::vec2& mx) {
    glm::vec2 q = glm::clamp(c, mn, mx);
    glm::vec2 d = c - q;
    return glm::dot(d, d) <= r * r;
}
} // namespace

// ============================================================================
// Helpers
// ============================================================================
void World::collider(const glm::vec3& mn, const glm::vec3& mx, const glm::vec3& color, uint32_t flags) {
    boxes_.push_back({glm::min(mn, mx), glm::max(mn, mx), color, flags});
}
void World::visual(const glm::vec3& mn, const glm::vec3& mx, const glm::vec4& color, int mat) {
    mesh_.aabb(mn, mx, color, mat);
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
void World::slab(float x0, float x1, float z0, float z1, const glm::vec4& c, int mat) {
    solid({std::min(x0, x1), 0.0f, std::min(z0, z1)}, {std::max(x0, x1), kCurbTop, std::max(z0, z1)}, c, mat);
}
void World::zone(const glm::vec3& mn, const glm::vec3& mx, ZoneType t, const glm::vec3& color) {
    zones_.push_back({glm::min(mn, mx), glm::max(mn, mx), t, color});
}

// ============================================================================
// Top level
// ============================================================================
void World::build() {
    mesh_.clear();
    boxes_.clear();
    zones_.clear();
    doors_.clear();
    Rng rng(1805); // fixed seed: the block looks the same every run (1805 ~ Spanish Town's founding era)

    buildGround();
    buildBlockSide(+1, rng);
    buildBlockSide(-1, rng);
    buildStreetTrees(rng);
    buildCars(rng);

    // Stop signs where N 8th meets the cross streets.
    buildStopSign({5.2f, kCurbTop, kSTRHalf + 2.0f}, {0, 0, 1}, "SPANISH TOWN RD", "N 8TH ST");
    buildStopSign({-5.2f, kCurbTop, kBlockLength - kNorthStHalf - 2.0f}, {0, 0, -1}, "NORTH ST", "N 8TH ST");

    buildBackdrop(rng);
    buildBoundaries();
    buildCapitol();
}

// ============================================================================
// Ground: one big asphalt plane at y = 0 plus raised (curb-height) slabs for
// sidewalks, grass strips and yards. Physics treats y = 0 as the street.
// ============================================================================
void World::buildGround() {
    const float L = kBlockLength;
    mesh_.groundRect(-90.0f, -70.0f, 90.0f, L + 70.0f, 0.0f, kAsphalt, MAT_ASPHALT);

    // Road markings
    glm::vec4 yellow = hexColor(0xD8B33A), white = hexColor(0xE8E8E2);
    for (float off : {-0.13f, 0.03f}) {
        mesh_.groundRect(-90.0f, L + off, 90.0f, L + off + 0.1f, 0.006f, yellow, MAT_FLAT);   // North St double yellow
    }
    for (float x = -88.0f; x < 88.0f; x += 6.0f)
        mesh_.groundRect(x, -0.05f, x + 3.0f, 0.05f, 0.006f, yellow, MAT_FLAT);              // Spanish Town Rd dashes
    for (float x = -4.1f; x < 4.2f; x += 0.9f) {                                               // crosswalks on 8th
        mesh_.groundRect(x, kSTRHalf + 0.3f, x + 0.45f, kSTRHalf + 2.2f, 0.006f, white, MAT_FLAT);
        mesh_.groundRect(x, L - kNorthStHalf - 2.2f, x + 0.45f, L - kNorthStHalf - 0.3f, 0.006f, white, MAT_FLAT);
    }

    for (int s : {+1, -1}) {
        auto X = [s](float a) { return float(s) * a; };
        const float curb = 0.15f;
        // Corner at Spanish Town Rd
        slab(X(kRoadHalf), X(kPropLine), kSTRHalf, kLotsStartZ, kConcrete, MAT_CONCRETE);
        slab(X(kPropLine), X(45.0f), kSTRHalf, kSTRHalf + curb, kConcrete, MAT_CONCRETE);
        slab(X(kPropLine), X(45.0f), kSTRHalf + curb, kSTRHalf + 1.2f, kGrass, MAT_GRASS);
        slab(X(kPropLine), X(45.0f), kSTRHalf + 1.2f, kLotsStartZ, kConcrete, MAT_CONCRETE);
        // Along N 8th: curb, grass strip, sidewalk
        slab(X(kRoadHalf), X(kRoadHalf + curb), kLotsStartZ, kLotsEndZ, kConcrete, MAT_CONCRETE);
        slab(X(kRoadHalf + curb), X(kStripOuter), kLotsStartZ, kLotsEndZ, kGrass, MAT_GRASS);
        slab(X(kStripOuter), X(kPropLine), kLotsStartZ, kLotsEndZ, kConcrete, MAT_CONCRETE);
        // Corner at North St
        slab(X(kRoadHalf), X(kPropLine), kLotsEndZ, L - kNorthStHalf, kConcrete, MAT_CONCRETE);
        slab(X(kPropLine), X(45.0f), kLotsEndZ, kLotsEndZ + 1.3f, kConcrete, MAT_CONCRETE);
        slab(X(kPropLine), X(45.0f), kLotsEndZ + 1.3f, L - kNorthStHalf - curb, kGrass, MAT_GRASS);
        slab(X(kPropLine), X(45.0f), L - kNorthStHalf - curb, L - kNorthStHalf, kConcrete, MAT_CONCRETE);
        // Far sides of the cross streets (backdrop blocks)
        slab(X(kRoadHalf), X(90.0f), -kSTRHalf - 2.5f, -kSTRHalf, kConcrete, MAT_CONCRETE);
        slab(X(kRoadHalf), X(90.0f), -70.0f, -kSTRHalf - 2.5f, kGrass, MAT_GRASS);
        slab(X(kRoadHalf), X(90.0f), L + kNorthStHalf, L + kNorthStHalf + 2.5f, kConcrete, MAT_CONCRETE);
        slab(X(kRoadHalf), X(90.0f), L + kNorthStHalf + 2.5f, L + 70.0f, kGrass, MAT_GRASS);
    }
}

// ============================================================================
// One side of the block: a run of narrow lots from Spanish Town Rd to North St.
// ============================================================================
void World::buildBlockSide(int side, Rng& rng) {
    float z = kLotsStartZ;
    int idx = 0;
    while (z < kLotsEndZ - 0.5f) {
        float w = rng.range(10.5f, 15.0f);
        if (kLotsEndZ - (z + w) < 9.0f) w = kLotsEndZ - z;  // last lot absorbs the remainder
        Lot lot{side, z, z + w, idx};

        LotKind kind;
        if (side > 0 && idx == 0) kind = LotKind::Bungalow;                         // flamingo yard by the spawn
        else if ((side < 0 && idx == 3) || (side > 0 && idx == 10)) kind = LotKind::Vacant; // overgrown lots
        else {
            float r = rng.range(0.0f, 1.0f);
            kind = r < 0.48f ? LotKind::Shotgun : (r < 0.66f ? LotKind::Camelback : LotKind::Bungalow);
        }

        lotSolid(lot, 0.0f, 38.0f, 0.0f, kCurbTop, 0.0f, w, jitter(kGrass, rng, 0.08f), MAT_GRASS);
        buildLot(lot, kind, rng);
        z += w;
        ++idx;
    }
}

void World::buildLot(const Lot& lot, LotKind kind, Rng& rng) {
    const float w = lot.width();
    HouseInfo info;
    switch (kind) {
    case LotKind::Shotgun: info = buildShotgun(lot, rng, false); break;
    case LotKind::Camelback: info = buildShotgun(lot, rng, true); break;
    case LotKind::Bungalow: info = buildBungalow(lot, rng); break;
    case LotKind::Vacant: buildVacant(lot, rng); info = {1.0f, 2.0f, w * 0.5f}; break;
    }

    // Back fence: tall privacy fence (also the playable boundary - too tall to climb).
    buildFence(lot.p(kLotDepth - 0.1f, kCurbTop, 0.0f), lot.p(kLotDepth - 0.1f, kCurbTop, w), 1.8f, FENCE_PRIVACY,
               jitter(kFenceWood, rng, 0.1f));
    // Side fence along the rear yard shared with the next lot.
    if (rng.chance(0.6f) && kind != LotKind::Vacant) {
        float a0 = std::min(info.rearA + 1.0f, kLotDepth - 3.0f);
        float h = rng.chance(0.5f) ? 1.5f : 0.95f;   // some low enough to hop
        buildFence(lot.p(a0, kCurbTop, w - 0.05f), lot.p(kLotDepth - 0.15f, kCurbTop, w - 0.05f), h,
                   h > 1.2f ? FENCE_PRIVACY : FENCE_PICKET, h > 1.2f ? jitter(kFenceWood, rng, 0.1f) : kTrim);
    }
    // Front fence with a gate gap at the walk.
    if (kind != LotKind::Vacant && rng.chance(0.45f)) {
        int style = rng.chance(0.6f) ? FENCE_PICKET : FENCE_IRON;
        glm::vec4 col = style == FENCE_PICKET ? kTrim : hexColor(0x1C1C1E);
        float h = style == FENCE_PICKET ? 0.9f : 1.0f;
        float g0 = info.walkB - 0.6f, g1 = info.walkB + 0.6f;
        if (g0 > 0.4f) buildFence(lot.p(0.2f, kCurbTop, 0.3f), lot.p(0.2f, kCurbTop, g0), h, style, col);
        if (g1 < w - 0.4f) buildFence(lot.p(0.2f, kCurbTop, g1), lot.p(0.2f, kCurbTop, w - 0.3f), h, style, col);
    }
    // Overgrown strip along the back fence.
    if (kind != LotKind::Vacant && rng.chance(0.35f)) {
        glm::vec3 a = lot.p(kLotDepth - 2.6f, 0, 0.3f), b = lot.p(kLotDepth - 0.3f, 0, w - 0.3f);
        buildTallGrass(a.x, a.z, b.x, b.z, kCurbTop, 20.0f, rng);
    }
    // Backyard tree.
    if (kind != LotKind::Vacant && rng.chance(0.4f)) {
        glm::vec3 base = lot.p(std::min(info.rearA + 4.0f, kLotDepth - 4.0f), kCurbTop, rng.range(2.5f, w - 2.5f));
        if (rng.chance(0.5f)) buildLiveOak(base, rng.range(0.8f, 1.05f), rng);
        else buildCrapeMyrtle(base, rng);
    }
    // Pink flamingos. Lot E-00 always has a flock (next to the spawn point).
    if (lot.side > 0 && lot.index == 0) {
        buildFlamingo(lot.p(1.2f, kCurbTop, 2.0f), 0.4f, 1.0f);
        buildFlamingo(lot.p(2.0f, kCurbTop, 3.2f), -1.2f, 1.05f);
        buildFlamingo(lot.p(1.0f, kCurbTop, 4.4f), 2.6f, 0.95f);
    } else if (kind != LotKind::Vacant && rng.chance(0.18f)) {
        buildFlamingo(lot.p(1.0f, kCurbTop, rng.range(1.0f, 3.0f)), rng.range(0.0f, 6.28f), 1.0f);
    }
}

// ============================================================================
// Shotgun house: narrow (~15 ft), deep, front-gabled, raised on piers, full-width
// front porch. "Camelback" variant adds a second storey over the rear.
// ============================================================================
World::HouseInfo World::buildShotgun(const Lot& lot, Rng& rng, bool camel) {
    const float w = lot.width();
    float W = rng.range(4.4f, 5.2f), D = rng.range(13.0f, 17.0f), SB = rng.range(3.4f, 4.6f);
    float FH = kCurbTop + rng.range(0.5f, 0.62f), WH = 3.4f, PD = 2.0f;
    float bc = w * 0.5f + rng.range(-1.0f, 1.0f);
    float b0 = bc - W * 0.5f, b1 = bc + W * 0.5f;
    glm::vec4 wall = pick(rng, kHousePalette), roof = pick(rng, kRoofPalette), shutter = pick(rng, kShutterPalette);

    // Foundation: brick/lattice skirt, or open piers the cat can crawl between.
    if (rng.chance(0.45f)) {
        bool brick = rng.chance(0.5f);
        lotSolid(lot, SB, SB + D, kCurbTop, FH, b0, b1, brick ? kBrick : hexColor(0xD8D2C4),
                 brick ? MAT_BRICK : MAT_WOOD);
    } else {
        for (int i = 0; i <= 4; ++i) {
            float a = SB + 0.3f + (D - 0.6f) * float(i) / 4.0f;
            for (float b : {b0 + 0.2f, bc, b1 - 0.2f})
                lotSolid(lot, a - 0.15f, a + 0.15f, kCurbTop, FH, b - 0.15f, b + 0.15f, kBrick, MAT_BRICK);
        }
    }
    // FUTURE(INTERIORS): houses are solid shells for now; the adoption escape minigame will
    // need a real interior for the "well-meaning neighbour" houses.
    lotSolid(lot, SB, SB + D, FH, FH + WH, b0, b1, wall, MAT_SIDING);
    float mainEnd = camel ? SB + D * 0.55f : SB + D;
    for (float bb : {b0, b1})
        for (float aa : {SB, SB + D}) lotVisual(lot, aa - 0.07f, aa + 0.07f, FH, FH + WH, bb - 0.07f, bb + 0.07f, kTrim, MAT_FLAT);

    glm::vec3 mn, mx;
    lot.box(SB - 0.35f, mainEnd + 0.3f, FH + WH, FH + WH, b0 - 0.3f, b1 + 0.3f, mn, mx);
    mesh_.gableRoof(mn, mx, 2.0f, false, roof, wall, MAT_SIDING);
    collider(mn, mx + glm::vec3(0, 1.2f, 0), glm::vec3(roof), COL_SOLID);

    if (camel) {
        float ca = SB + D * 0.55f, top = FH + WH + 2.7f;
        lotSolid(lot, ca, SB + D, FH + WH, top, b0, b1, wall, MAT_SIDING);
        lotVisual(lot, ca - 0.04f, ca, FH + WH + 0.9f, FH + WH + 2.2f, bc - 0.4f, bc + 0.4f, kGlass, MAT_GLASS);
        lot.box(ca - 0.25f, SB + D + 0.3f, top, top, b0 - 0.3f, b1 + 0.3f, mn, mx);
        mesh_.gableRoof(mn, mx, 1.6f, false, roof, wall, MAT_SIDING);
        collider(mn, mx + glm::vec3(0, 1.0f, 0), glm::vec3(roof), COL_SOLID);
    }

    // Front facade: door to one side, tall window with shutters on the other.
    float db = bc + W * 0.22f, wb = bc - W * 0.22f;
    glm::vec4 doorC = rng.chance(0.5f) ? hexColor(0x5A3A2A) : shutter;
    lotVisual(lot, SB - 0.03f, SB, FH, FH + 2.85f, db - 0.55f, db + 0.55f, kTrim, MAT_FLAT);
    lotVisual(lot, SB - 0.05f, SB, FH, FH + 2.3f, db - 0.45f, db + 0.45f, doorC, MAT_WOOD);
    lotVisual(lot, SB - 0.04f, SB, FH + 2.38f, FH + 2.75f, db - 0.45f, db + 0.45f, kGlass, MAT_GLASS);
    lotVisual(lot, SB - 0.025f, SB, FH + 0.5f, FH + 2.7f, wb - 0.46f, wb + 0.46f, kTrim, MAT_FLAT);
    lotVisual(lot, SB - 0.04f, SB, FH + 0.6f, FH + 2.6f, wb - 0.38f, wb + 0.38f, kGlass, MAT_GLASS);
    lotVisual(lot, SB - 0.05f, SB, FH + 0.55f, FH + 2.65f, wb - 0.82f, wb - 0.5f, shutter, MAT_WOOD);
    lotVisual(lot, SB - 0.05f, SB, FH + 0.55f, FH + 2.65f, wb + 0.5f, wb + 0.82f, shutter, MAT_WOOD);
    // Side windows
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
    lotVisual(lot, 0.0f, pa0 - 0.9f, kCurbTop, kCurbTop + 0.015f, db - 0.5f, db + 0.5f, kConcrete, MAT_CONCRETE);
    buildPorchProps(lot, pa0, FH, wb, rng, kTrim);

    char label[16];
    std::snprintf(label, sizeof label, "%c-%02d", lot.side > 0 ? 'E' : 'W', lot.index);
    doors_.push_back({lot.p(SB - 0.4f, FH, db), label, false});

    // Azaleas hugging the front corners.
    if (b0 > 1.2f) buildBush(lot.p(SB + 0.7f, kCurbTop, b0 - 0.6f), rng.range(0.45f, 0.65f), true, rng);
    if (b1 < w - 1.2f) buildBush(lot.p(SB + 0.7f, kCurbTop, b1 + 0.6f), rng.range(0.45f, 0.65f), rng.chance(0.5f), rng);
    if (pa0 > 2.0f) buildBush(lot.p(pa0 - 0.55f, kCurbTop, (b0 + db - 0.62f) * 0.5f), 0.45f, false, rng);

    return {pa0 - 0.9f, SB + D, db};
}

// ============================================================================
// Craftsman bungalow: wider, side-gabled, brick pedestals + tapered columns.
// ============================================================================
World::HouseInfo World::buildBungalow(const Lot& lot, Rng& rng) {
    const float w = lot.width();
    float W = std::min(rng.range(8.0f, 10.0f), w - 1.8f), D = rng.range(10.0f, 13.0f), SB = rng.range(4.5f, 6.0f);
    float FH = kCurbTop + 0.55f, WH = 3.0f, PD = 2.4f;
    float bc = w * 0.5f + rng.range(-0.4f, 0.4f);
    float b0 = bc - W * 0.5f, b1 = bc + W * 0.5f;
    glm::vec4 wall = pick(rng, kHousePalette), roof = pick(rng, kRoofPalette), shutter = pick(rng, kShutterPalette);

    if (rng.chance(0.6f)) lotSolid(lot, SB, SB + D, kCurbTop, FH, b0, b1, kBrick, MAT_BRICK);
    else
        for (int i = 0; i <= 3; ++i) {
            float a = SB + 0.3f + (D - 0.6f) * float(i) / 3.0f;
            for (float b : {b0 + 0.2f, bc - W * 0.25f, bc + W * 0.25f, b1 - 0.2f})
                lotSolid(lot, a - 0.15f, a + 0.15f, kCurbTop, FH, b - 0.15f, b + 0.15f, kBrick, MAT_BRICK);
        }
    lotSolid(lot, SB, SB + D, FH, FH + WH, b0, b1, wall, MAT_SIDING);
    for (float bb : {b0, b1})
        for (float aa : {SB, SB + D}) lotVisual(lot, aa - 0.07f, aa + 0.07f, FH, FH + WH, bb - 0.07f, bb + 0.07f, kTrim, MAT_FLAT);

    glm::vec3 mn, mx;
    lot.box(SB - 0.5f, SB + D + 0.5f, FH + WH, FH + WH, b0 - 0.5f, b1 + 0.5f, mn, mx);
    mesh_.gableRoof(mn, mx, 2.4f, true, roof, wall, MAT_SIDING);   // ridge parallel to the street
    collider(mn, mx + glm::vec3(0, 1.4f, 0), glm::vec3(roof), COL_SOLID);
    // Chimney
    lotSolid(lot, SB + D * 0.45f, SB + D * 0.45f + 0.8f, kCurbTop, FH + WH + 3.0f, b1, b1 + 0.6f, kBrick, MAT_BRICK);

    // Partial-width porch on one side.
    bool left = rng.chance(0.5f);
    float pb0 = left ? b0 : b1 - W * 0.6f, pb1 = left ? b0 + W * 0.6f : b1;
    float pa0 = SB - PD, db = (pb0 + pb1) * 0.5f;
    lotSolid(lot, pa0, SB, FH - 0.12f, FH, pb0, pb1, kPorchWood, MAT_WOOD);
    for (float pb : {pb0 + 0.25f, pb1 - 0.25f}) {
        lotSolid(lot, pa0, pa0 + 0.5f, kCurbTop, FH + 0.85f, pb - 0.25f, pb + 0.25f, kBrick, MAT_BRICK);
        glm::vec3 base = lot.p(pa0 + 0.25f, FH + 0.85f, pb);
        mesh_.cylinder(glm::rotate(glm::translate(glm::mat4(1.0f), base), PI * 0.25f, UP), 0.21f, 0.14f, 1.6f, kTrim,
                       MAT_FLAT, 4);
        collider(base - glm::vec3(0.15f, 0.0f, 0.15f), base + glm::vec3(0.15f, 1.6f, 0.15f), glm::vec3(kTrim), COL_SOLID);
    }
    lotSolid(lot, pa0, pa0 + 0.25f, FH, FH + 0.75f, pb0 + 0.5f, db - 0.65f, wall, MAT_SIDING);
    lotSolid(lot, pa0, pa0 + 0.25f, FH, FH + 0.75f, db + 0.65f, pb1 - 0.5f, wall, MAT_SIDING);
    float ry = FH + 2.45f;
    lotVisual(lot, pa0, pa0 + 0.5f, ry - 0.2f, ry, pb0, pb1, kTrim, MAT_FLAT);
    lot.box(pa0 - 0.3f, SB + 0.3f, ry, ry, pb0 - 0.3f, pb1 + 0.3f, mn, mx);
    mesh_.gableRoof(mn, mx, 1.3f, false, roof, wall, MAT_SIDING);   // front gable over the porch
    collider(mn, mx + glm::vec3(0, 0.6f, 0), glm::vec3(roof), COL_SOLID);
    buildSteps(lot, pa0, db, FH);
    lotVisual(lot, 0.0f, pa0 - 0.9f, kCurbTop, kCurbTop + 0.015f, db - 0.55f, db + 0.55f, kConcrete, MAT_CONCRETE);

    // Door + windows
    glm::vec4 doorC = hexColor(0x6A4A30);
    lotVisual(lot, SB - 0.03f, SB, FH, FH + 2.5f, db - 0.55f, db + 0.55f, kTrim, MAT_FLAT);
    lotVisual(lot, SB - 0.05f, SB, FH, FH + 2.2f, db - 0.45f, db + 0.45f, doorC, MAT_WOOD);
    float wb = db + (left ? 1.2f : -1.2f);
    lotVisual(lot, SB - 0.04f, SB, FH + 0.8f, FH + 2.2f, wb - 0.4f, wb + 0.4f, kGlass, MAT_GLASS);
    float nb = left ? (pb1 + b1) * 0.5f : (b0 + pb0) * 0.5f;   // ribbon windows on the open side
    lotVisual(lot, SB - 0.025f, SB, FH + 0.7f, FH + 2.3f, nb - 1.2f, nb + 1.2f, kTrim, MAT_FLAT);
    lotVisual(lot, SB - 0.04f, SB, FH + 0.8f, FH + 2.2f, nb - 1.1f, nb + 1.1f, kGlass, MAT_GLASS);
    for (float m : {-0.37f, 0.37f}) lotVisual(lot, SB - 0.05f, SB, FH + 0.8f, FH + 2.2f, nb + m - 0.03f, nb + m + 0.03f, kTrim, MAT_FLAT);
    for (float a = SB + 1.5f; a < SB + D - 1.0f; a += 3.0f) {
        lotVisual(lot, a - 0.45f, a + 0.45f, FH + 0.8f, FH + 2.2f, b0 - 0.04f, b0, kGlass, MAT_GLASS);
        lotVisual(lot, a - 0.45f, a + 0.45f, FH + 0.8f, FH + 2.2f, b1, b1 + 0.04f, kGlass, MAT_GLASS);
    }
    buildPorchProps(lot, pa0, FH, left ? pb0 + 0.9f : pb1 - 0.9f, rng, kTrim);

    char label[16];
    std::snprintf(label, sizeof label, "%c-%02d", lot.side > 0 ? 'E' : 'W', lot.index);
    doors_.push_back({lot.p(SB - 0.4f, FH, db), label, false});

    buildBush(lot.p(SB - 0.7f, kCurbTop, nb - 1.0f), 0.55f, true, rng);
    buildBush(lot.p(SB - 0.7f, kCurbTop, nb + 1.0f), 0.55f, true, rng);
    (void)shutter;
    return {pa0 - 0.9f, SB + D, db};
}

void World::buildPorchProps(const Lot& lot, float pa0, float FH, float b, Rng& rng, const glm::vec4& trim) {
    (void)trim;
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
    if (rng.chance(0.35f)) {   // Mardi Gras flag (purple / green / gold) hanging at the porch edge.
        glm::vec3 top = lot.p(pa0 + 0.1f, FH + 2.4f, b);
        glm::vec3 along = glm::vec3(0, 0, 1);
        const uint32_t cols[3] = {0x5B2A86, 0x1E8A3E, 0xE0B02A};
        for (int i = 0; i < 3; ++i) {
            glm::vec3 mn = top + glm::vec3(-0.01f, -0.25f * float(i + 1), 0.0f);
            glm::vec3 mx = top + glm::vec3(0.01f, -0.25f * float(i), 0.0f) + along * 0.9f;
            visual(mn, mx, hexColor(cols[i]), MAT_FLAT);
        }
    }
    if (rng.chance(0.4f)) {   // Hanging fern
        glm::vec3 c = lot.p(pa0 + 0.3f, FH + 2.0f, b + 0.8f);
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), c), {0.3f, 0.22f, 0.3f}, hexColor(0x4E8A3A), MAT_LEAVES, 8, 5);
        mesh_.beam(c + glm::vec3(0, 0.2f, 0), c + glm::vec3(0, 0.55f, 0), 0.01f, hexColor(0x333333), MAT_FLAT);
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

void World::buildSteps(const Lot& lot, float aFront, float b, float FH) {
    for (int i = 0; i < 3; ++i) {
        float top = kCurbTop + (FH - kCurbTop) * float(i + 1) / 4.0f;
        float hw = 0.6f - 0.005f * float(i);
        lotSolid(lot, aFront - 0.9f + 0.3f * float(i), aFront, kCurbTop, top, b - hw, b + hw, kPorchWood, MAT_WOOD);
    }
}

// ============================================================================
// Vacant, overgrown lot - prime stray-cat real estate, and the future mall site.
// ============================================================================
void World::buildVacant(const Lot& lot, Rng& rng) {
    const float w = lot.width();
    glm::vec3 a = lot.p(1.6f, 0.0f, 0.4f), b = lot.p(kLotDepth - 0.4f, 0.0f, w - 0.4f);
    buildTallGrass(a.x, a.z, b.x, b.z, kCurbTop, 24.0f, rng);
    for (int i = 0; i < 3; ++i)
        buildBush(lot.p(rng.range(6.0f, 26.0f), kCurbTop, rng.range(1.5f, w - 1.5f)), rng.range(0.5f, 0.9f), false, rng);

    // Old tire
    glm::vec3 tire = lot.p(rng.range(5.0f, 12.0f), kCurbTop, rng.range(2.0f, w - 2.0f));
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), tire), 0.36f, 0.36f, 0.2f, hexColor(0x1A1A1A), MAT_FLAT, 12);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), tire + glm::vec3(0, 0.005f, 0)), 0.2f, 0.2f, 0.2f, hexColor(0x3B3226), MAT_DIRT, 10);
    collider(tire - glm::vec3(0.36f, 0, 0.36f), tire + glm::vec3(0.36f, 0.2f, 0.36f), glm::vec3(0.1f), COL_SOLID);

    // Abandoned porch couch (you can hide under the gap or sit on it).
    glm::vec3 c = lot.p(rng.range(14.0f, 20.0f), kCurbTop, w * 0.5f);
    glm::vec4 couch = hexColor(0x7A6A3A);
    float sx = 0.45f, sz = 1.0f;
    solid(c + glm::vec3(-sx, 0.25f, -sz), c + glm::vec3(sx, 0.48f, sz), couch, MAT_DIRT);
    solid(c + glm::vec3(sx - 0.2f, 0.48f, -sz), c + glm::vec3(sx, 0.95f, sz), couch, MAT_DIRT);
    for (float zz : {-sz, sz - 0.2f}) solid(c + glm::vec3(-sx, 0.48f, zz), c + glm::vec3(sx, 0.7f, zz + 0.2f), couch, MAT_DIRT);
    for (float xx : {-sx + 0.05f, sx - 0.12f})
        for (float zz : {-sz + 0.05f, sz - 0.12f}) solid(c + glm::vec3(xx, 0.0f, zz), c + glm::vec3(xx + 0.07f, 0.25f, zz + 0.07f), hexColor(0x3A2A1A), MAT_WOOD);

    // STORY HOOK: the developer's sign. FUTURE(STORY): this lot is ground zero for the mall plot.
    glm::vec3 n(float(-lot.side), 0, 0);   // faces the street
    if (lot.side < 0) {
        buildSign(lot.p(1.0f, kCurbTop + 1.9f, w * 0.5f), n, 2.8f, 1.6f,
                  {"COMING SOON!", "THE SHOPPES AT", "SPANISH TOWN", "LUXURY LIFESTYLE MALL", "PELICAN STATE DEVELOPMENT LLC"},
                  hexColor(0xF5F3EA), hexColor(0x8A1E3A));
    } else {
        buildSign(lot.p(1.0f, kCurbTop + 1.2f, w * 0.5f), n, 1.4f, 0.8f, {"NO DUMPING", "BY ORDER OF", "EBR PARISH"},
                  hexColor(0xF2F2F2), hexColor(0xB01E1E));
    }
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
    float th = style == FENCE_PRIVACY ? 0.05f : 0.05f;

    glm::vec3 mn = glm::min(a, b) - aperp * (th * 0.5f), mx = glm::max(a, b) + aperp * (th * 0.5f);
    mn.y = a.y;
    mx.y = a.y + h;
    collider(mn, mx, glm::vec3(color), COL_SOLID | COL_NO_CAMERA);

    auto boxAt = [&](const glm::vec3& c, float alongHalf, float perpHalf, float y0, float y1, const glm::vec4& col, int mat) {
        glm::vec3 hh = adir * alongHalf + aperp * perpHalf;
        visual(glm::vec3(c.x - hh.x, y0, c.z - hh.z), glm::vec3(c.x + hh.x, y1, c.z + hh.z), col, mat);
    };
    // posts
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
    } else { // iron
        for (float y : {0.1f, 0.9f}) boxAt(mid, len * 0.5f, 0.012f, a.y + h * y, a.y + h * y + 0.025f, color, MAT_METAL);
        for (float t = 0.06f; t < len; t += 0.12f) boxAt(a + dir * t, 0.009f, 0.009f, a.y, a.y + h, color, MAT_METAL);
    }
}

// ============================================================================
// Vegetation
// ============================================================================
void World::buildLiveOak(const glm::vec3& base, float s, Rng& rng) {
    const float H = 2.6f;          // height of the crotch platform the cat can sit in
    const float tr = 0.3f * s;
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), base), 0.45f * s, tr, H, kBark, MAT_DIRT, 8);
    // Climbable trunk collider (Space while pushing into it) ...
    collider(base + glm::vec3(-tr, 0.0f, -tr), base + glm::vec3(tr, H - 0.18f, tr), glm::vec3(kBark),
             COL_SOLID | COL_CLIMBABLE);
    // ... topped by the crotch where the big limbs split: a walkable platform.
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), base + glm::vec3(0, H - 0.2f, 0)), 0.78f, 0.62f, 0.2f, kBark, MAT_DIRT, 8);
    collider(base + glm::vec3(-0.75f, H - 0.18f, -0.75f), base + glm::vec3(0.75f, H, 0.75f), glm::vec3(kBark), COL_SOLID);

    const int limbs = 5;
    for (int i = 0; i < limbs; ++i) {
        float ang = 2.0f * PI * float(i) / float(limbs) + rng.range(-0.3f, 0.3f);
        float reach = rng.range(3.0f, 4.8f) * s;
        glm::vec3 dir(std::cos(ang), 0.0f, std::sin(ang));
        glm::vec3 a0 = base + glm::vec3(0, H - 0.1f, 0);
        glm::vec3 mid = base + dir * (reach * 0.5f) + glm::vec3(0, H + rng.range(0.5f, 1.1f), 0);
        glm::vec3 tip = base + dir * reach + glm::vec3(0, H + rng.range(1.5f, 2.6f), 0);
        mesh_.limb(a0, mid, 0.26f * s, 0.18f * s, kBark, MAT_DIRT, 6);
        mesh_.limb(mid, tip, 0.18f * s, 0.07f * s, kBark, MAT_DIRT, 6);
        // Spanish moss
        for (int k = 0; k < 4; ++k) {
            glm::vec3 p = glm::mix(mid, tip, rng.range(0.0f, 1.0f));
            float l = rng.range(0.5f, 1.3f);
            mesh_.beam(p, p - glm::vec3(rng.range(-0.1f, 0.1f), l, rng.range(-0.1f, 0.1f)), 0.07f, kMoss, MAT_LEAVES);
        }
        // Mardi Gras beads caught in the branches (Spanish Town parade tradition).
        if (rng.chance(0.35f)) {
            const uint32_t cols[3] = {0x6A2C9A, 0x1E9A44, 0xE6B422};
            glm::vec3 p0 = glm::mix(mid, tip, 0.2f), p1 = glm::mix(mid, tip, 0.75f);
            glm::vec4 col = hexColor(cols[rng.irange(0, 2)]);
            glm::vec3 prev = p0;
            for (int k = 1; k <= 10; ++k) {
                float t = float(k) / 10.0f;
                glm::vec3 p = glm::mix(p0, p1, t) - glm::vec3(0, 0.7f * 4.0f * t * (1.0f - t), 0);
                mesh_.beam(prev, p, 0.03f, col, MAT_PAINT);
                prev = p;
            }
        }
    }
    for (int i = 0; i < 10; ++i) {
        glm::vec3 c = base + glm::vec3(rng.range(-3.8f, 3.8f) * s, H + rng.range(1.9f, 3.6f) * s, rng.range(-3.8f, 3.8f) * s);
        float r = rng.range(1.6f, 2.4f) * s;
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), c), {r, r * 0.6f, r}, jitter(kLeaf, rng, 0.15f), MAT_LEAVES, 9, 6);
    }
    zone(base + glm::vec3(-4.0f * s, 0.0f, -4.0f * s), base + glm::vec3(4.0f * s, H - 0.2f, 4.0f * s), ZoneType::Shade, glm::vec3(kLeaf));
    zone(base + glm::vec3(-1.0f, H - 0.1f, -1.0f), base + glm::vec3(1.0f, H + 1.6f, 1.0f), ZoneType::Bush, glm::vec3(kLeaf));
}

void World::buildCrapeMyrtle(const glm::vec3& base, Rng& rng) {
    const uint32_t blooms[] = {0xE07AAE, 0xB07AD0, 0xF2EEF0, 0xD9485F};
    glm::vec4 bloom = hexColor(blooms[rng.irange(0, 3)]);
    glm::vec4 bark = hexColor(0x9C8470);
    for (int i = 0; i < 3; ++i) {
        float ang = float(i) * 2.1f + rng.range(0.0f, 0.5f);
        glm::vec3 d(std::cos(ang), 0, std::sin(ang));
        mesh_.limb(base + d * 0.08f, base + d * 0.6f + glm::vec3(0, 2.3f, 0), 0.06f, 0.035f, bark, MAT_FLAT, 5);
    }
    for (int i = 0; i < 5; ++i) {
        glm::vec3 c = base + glm::vec3(rng.range(-0.8f, 0.8f), rng.range(2.4f, 3.3f), rng.range(-0.8f, 0.8f));
        float r = rng.range(0.8f, 1.1f);
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), c), {r, r * 0.75f, r}, jitter(bloom, rng, 0.1f), MAT_LEAVES, 8, 6);
    }
    collider(base + glm::vec3(-0.25f, 0, -0.25f), base + glm::vec3(0.25f, 2.0f, 0.25f), glm::vec3(bark), COL_SOLID);
    zone(base + glm::vec3(-1.6f, 0, -1.6f), base + glm::vec3(1.6f, 2.2f, 1.6f), ZoneType::Shade, glm::vec3(bloom));
}

void World::buildBush(const glm::vec3& base, float r, bool azalea, Rng& rng) {
    glm::vec4 green = azalea ? hexColor(0x3F6B35) : hexColor(0x355E2E);
    for (int i = 0; i < 4; ++i) {
        glm::vec3 c = base + glm::vec3(rng.range(-0.45f, 0.45f) * r, r * rng.range(0.55f, 0.8f), rng.range(-0.45f, 0.45f) * r);
        glm::vec3 rad(r * rng.range(0.6f, 0.85f), r * rng.range(0.5f, 0.7f), r * rng.range(0.6f, 0.85f));
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), c), rad, jitter(green, rng, 0.12f), MAT_LEAVES, 8, 5);
    }
    if (azalea) {
        const uint32_t cols[] = {0xF06AA8, 0xF7F0F4, 0xD13D8C};
        glm::vec4 fc = hexColor(cols[rng.irange(0, 2)]);
        for (int i = 0; i < 12; ++i) {
            float th = rng.range(0.0f, 2.0f * PI), ph = rng.range(0.2f, 1.3f);
            glm::vec3 d(std::sin(ph) * std::cos(th), std::cos(ph), std::sin(ph) * std::sin(th));
            glm::vec3 c = base + glm::vec3(0, r * 0.6f, 0) + d * (r * 0.78f);
            mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), c), glm::vec3(0.08f), fc, MAT_FLAT, 5, 3);
        }
    }
    // Bushes are NOT solid: the cat pushes into them and becomes very hard to see.
    zone(base - glm::vec3(r * 1.05f, 0.0f, r * 1.05f), base + glm::vec3(r * 1.05f, r * 1.45f, r * 1.05f), ZoneType::Bush,
         glm::vec3(green));
}

void World::buildTallGrass(float x0, float z0, float x1, float z1, float baseY, float density, Rng& rng) {
    if (x0 > x1) std::swap(x0, x1);
    if (z0 > z1) std::swap(z0, z1);
    int n = int((x1 - x0) * (z1 - z0) * density);
    glm::vec4 g = hexColor(0x6E8F3A), straw = hexColor(0xB3A35A);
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
    zone({x0, baseY, z0}, {x1, baseY + 0.55f, z1}, ZoneType::TallGrass, glm::vec3(0.55f, 0.6f, 0.3f));
}

// ============================================================================
// Parked cars: the cat must crouch (Ctrl/C) to fit under them (0.22 m clearance).
// ============================================================================
void World::buildCar(const glm::vec3& c, bool facingSouth, const glm::vec4& color, int type) {
    const float L = type == 1 ? 5.0f : (type == 2 ? 4.3f : 4.6f), W = 1.8f;
    const float bot = 0.22f, top = type == 1 ? 0.95f : 0.85f;
    const float dir = facingSouth ? 1.0f : -1.0f;
    auto Z = [&](float u) { return c.z + dir * u; };   // u = metres toward the front
    auto ubox = [&](float x0, float x1, float y0, float y1, float u0, float u1, const glm::vec4& col, int mat, bool isSolid) {
        glm::vec3 mn(c.x + x0, y0, std::min(Z(u0), Z(u1))), mx(c.x + x1, y1, std::max(Z(u0), Z(u1)));
        if (isSolid) solid(mn, mx, col, mat);
        else visual(mn, mx, col, mat);
    };
    ubox(-W / 2, W / 2, bot, top, -L / 2, L / 2, color, MAT_PAINT, true);
    glm::vec4 chrome = hexColor(0xB8BCC0), black = hexColor(0x141414);
    ubox(-W / 2 + 0.05f, W / 2 - 0.05f, bot - 0.02f, bot + 0.16f, L / 2, L / 2 + 0.07f, chrome, MAT_METAL, false);
    ubox(-W / 2 + 0.05f, W / 2 - 0.05f, bot - 0.02f, bot + 0.16f, -L / 2 - 0.07f, -L / 2, chrome, MAT_METAL, false);
    for (float sx : {-1.0f, 1.0f}) {
        ubox(sx * 0.62f - 0.15f, sx * 0.62f + 0.15f, top - 0.2f, top - 0.08f, L / 2, L / 2 + 0.01f, hexColor(0xFFF4C8), MAT_UNLIT, false);
        ubox(sx * 0.65f - 0.12f, sx * 0.65f + 0.12f, top - 0.2f, top - 0.08f, -L / 2 - 0.01f, -L / 2, hexColor(0xC81E1E), MAT_UNLIT, false);
    }
    // Wheels (solid - the cat squeezes between them).
    for (float sx : {-1.0f, 1.0f})
        for (float su : {-1.0f, 1.0f}) {
            float u = su * (L / 2 - 0.85f);
            glm::vec3 wc(c.x + sx * (W / 2 - 0.11f), 0.3f, Z(u));
            glm::mat4 m = glm::translate(glm::mat4(1.0f), wc + glm::vec3(sx * 0.12f, 0, 0));
            m = glm::rotate(m, sx * PI * 0.5f, glm::vec3(0, 0, 1));
            mesh_.cylinder(m, 0.3f, 0.3f, 0.24f, black, MAT_FLAT, 12);
            glm::mat4 hub = glm::translate(glm::mat4(1.0f), wc + glm::vec3(sx * 0.125f, 0, 0));
            hub = glm::rotate(hub, -sx * PI * 0.5f, glm::vec3(0, 0, 1));
            mesh_.cylinder(hub, 0.16f, 0.14f, 0.01f, chrome, MAT_METAL, 10);
            collider(wc - glm::vec3(0.12f, 0.3f, 0.3f), wc + glm::vec3(0.12f, 0.3f, 0.3f), glm::vec3(black), COL_SOLID);
        }
    // Cabin
    float cu0, cu1;
    if (type == 0) { cu0 = -1.15f; cu1 = 0.8f; }
    else if (type == 2) { cu0 = -L / 2 + 0.15f; cu1 = 0.9f; }
    else { cu0 = 0.1f; cu1 = 1.35f; }
    float ch = 0.5f;
    ubox(-W / 2 + 0.12f, W / 2 - 0.12f, top, top + ch, cu0, cu1, kGlass, MAT_GLASS, true);
    ubox(-W / 2 + 0.1f, W / 2 - 0.1f, top + ch, top + ch + 0.06f, cu0 - 0.04f, cu1 + 0.04f, color, MAT_PAINT, false);
    for (float sx : {-1.0f, 1.0f})
        for (float uu : {cu0, cu1})
            ubox(sx * (W / 2 - 0.13f) - 0.03f, sx * (W / 2 - 0.13f) + 0.03f, top, top + ch, uu - 0.04f, uu + 0.04f, color, MAT_PAINT, false);
    if (type == 1) {   // pickup bed walls - hop in!
        for (float sx : {-1.0f, 1.0f})
            ubox(sx * W / 2 - (sx > 0 ? 0.06f : 0.0f), sx * W / 2 + (sx < 0 ? 0.06f : 0.0f), top, top + 0.38f, -L / 2, 0.05f, color, MAT_PAINT, true);
        ubox(-W / 2, W / 2, top, top + 0.38f, -L / 2, -L / 2 + 0.06f, color, MAT_PAINT, true);
    }
}

void World::buildCars(Rng& rng) {
    (void)rng;
    struct P { float x, z; int type; };
    // East-side cars face north (northbound lane), west-side face south.
    const P spots[] = {{3.35f, 25.0f, 0}, {3.35f, 63.0f, 1}, {-3.35f, 42.0f, 2}, {-3.35f, 98.0f, 0},
                       {3.35f, 131.0f, 0}, {-3.35f, 176.0f, 1}, {3.35f, 214.0f, 2}, {-3.35f, 249.0f, 0}};
    int i = 0;
    for (const P& p : spots) {
        buildCar({p.x, 0.0f, p.z}, p.x < 0.0f, hexColor(kCarPalette[size_t(i) % 7]), p.type);
        ++i;
    }
}

void World::buildStreetTrees(Rng& rng) {
    const float stripX = (kRoadHalf + 0.15f + kStripOuter) * 0.5f;
    // A guaranteed climbable live oak right next to the spawn point.
    buildLiveOak({stripX, kCurbTop, 21.0f}, 1.0f, rng);
    for (int s : {+1, -1}) {
        float z = s > 0 ? 21.0f + rng.range(24.0f, 32.0f) : 14.0f;
        while (z < kLotsEndZ - 5.0f) {
            glm::vec3 base(float(s) * stripX, kCurbTop, z);
            if (rng.chance(0.55f)) buildLiveOak(base, rng.range(0.85f, 1.1f), rng);
            else buildCrapeMyrtle(base, rng);
            z += rng.range(22.0f, 34.0f);
        }
    }
}

// ============================================================================
// Props
// ============================================================================
void World::buildFlamingo(const glm::vec3& base, float yaw, float s) {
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
    // Lawn flamingos are not solid (thin wire legs) - the cat weaves right through the flock.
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
        solid(glm::vec3(pc.x - ph.x, kCurbTop, pc.z - ph.z), glm::vec3(pc.x + ph.x, center.y + h * 0.5f, pc.z + ph.z),
              kFenceWood, MAT_WOOD);
    }
    float lineH = h / float(lines.size());
    for (size_t i = 0; i < lines.size(); ++i) {
        float px = std::min(lineH * 0.8f / 7.0f, w * 0.92f / (6.0f * float(lines[i].size())));
        float tw = textWidth(lines[i], px) - px;
        glm::vec3 origin = center + n * 0.035f - right * (tw * 0.5f) +
                           UP * (h * 0.5f - lineH * float(i) - (lineH - 7.0f * px) * 0.5f);
        drawText(mesh_, origin, right, -UP, px, lines[i], ink, MAT_FLAT);
    }
}

void World::buildStopSign(const glm::vec3& base, const glm::vec3& facing, const std::string& street1,
                          const std::string& street2) {
    glm::vec4 metal = hexColor(0x8A8D90), red = hexColor(0xC0161C), green = hexColor(0x1E6B3A), white = hexColor(0xF5F5F5);
    solid(base + glm::vec3(-0.03f, 0, -0.03f), base + glm::vec3(0.03f, 3.0f, 0.03f), metal, MAT_METAL, COL_SOLID | COL_NO_CAMERA);
    glm::vec3 f = glm::normalize(facing);
    glm::vec3 right = glm::cross(-f, UP);
    glm::vec3 c = base + glm::vec3(0, 2.15f, 0) + f * 0.04f;
    glm::mat4 m = glm::rotate(frameAlong(c - f * 0.02f, c + f * 0.02f, nullptr), PI / 8.0f, UP);
    mesh_.cylinder(m, 0.4f, 0.4f, 0.025f, white, MAT_FLAT, 8);
    m = glm::rotate(frameAlong(c, c + f * 0.03f, nullptr), PI / 8.0f, UP);
    mesh_.cylinder(m, 0.37f, 0.37f, 0.012f, red, MAT_FLAT, 8);
    float px = 0.022f;
    float tw = textWidth("STOP", px) - px;
    drawText(mesh_, c + f * 0.045f - right * (tw * 0.5f) + UP * (3.5f * px), right, -UP, px, "STOP", white, MAT_UNLIT);

    // Street-name blades: street1 runs along 'right', street2 along 'facing'.
    auto blade = [&](const glm::vec3& along, const glm::vec3& nrm, float y, const std::string& name) {
        glm::vec3 cc = base + glm::vec3(0, y, 0);
        glm::vec3 hh = glm::abs(along) * 0.6f + glm::abs(nrm) * 0.012f + UP * 0.08f;
        visual(cc - hh, cc + hh, green, MAT_FLAT);
        float p = std::min(0.016f, 1.1f / (6.0f * float(name.size())));
        float w = textWidth(name, p) - p;
        for (float sgn : {1.0f, -1.0f}) {
            glm::vec3 n2 = nrm * sgn;
            glm::vec3 r2 = glm::cross(-n2, UP);
            drawText(mesh_, cc + n2 * 0.014f - r2 * (w * 0.5f) + UP * (3.5f * p), r2, -UP, p, name, white, MAT_UNLIT);
        }
    };
    blade(right, f, 2.75f, street1);
    blade(f, right, 2.93f, street2);
}

// ============================================================================
// Backdrop, bounds, landmark
// ============================================================================
void World::buildBackdrop(Rng& rng) {
    // Houses across the cross streets. Visual only: the boundary keeps the cat out.
    // FUTURE(MAP): these become real neighbouring blocks.
    const float L = kBlockLength;
    for (int s : {-1, 1}) {
        for (int row = 0; row < 2; ++row) {
            float x = 7.0f;
            while (x < 80.0f) {
                float step = rng.range(9.0f, 14.0f);
                float W = std::min(rng.range(5.0f, 8.0f), step - 2.0f), D = rng.range(10.0f, 14.0f);
                float H = rng.range(3.0f, 4.0f), FH = 0.7f;
                bool commercial = row == 1 && rng.chance(0.35f);
                if (commercial) H = rng.range(6.0f, 9.0f);
                float cx = float(s) * (x + W * 0.5f);
                float zf = row == 0 ? -kSTRHalf - 2.5f - rng.range(3.0f, 5.0f) : L + kNorthStHalf + 2.5f + rng.range(3.0f, 6.0f);
                float zb = row == 0 ? zf - D : zf + D;
                glm::vec4 wall = commercial ? kBrick : pick(rng, kHousePalette);
                glm::vec3 mn(cx - W * 0.5f, commercial ? 0.0f : FH, std::min(zf, zb)), mx(cx + W * 0.5f, FH + H, std::max(zf, zb));
                visual(mn, mx, wall, commercial ? MAT_BRICK : MAT_SIDING);
                if (!commercial) {
                    visual({mn.x, kCurbTop, mn.z}, {mx.x, FH, mx.z}, hexColor(0x6A5A4A), MAT_BRICK);
                    mesh_.gableRoof(mn - glm::vec3(0.3f, 0, 0.3f) + glm::vec3(0, H, 0), glm::vec3(mx.x + 0.3f, FH + H, mx.z + 0.3f),
                                    1.8f, true, pick(rng, kRoofPalette), wall, MAT_SIDING);
                }
                float facez = row == 0 ? zf : zf;
                float dz = row == 0 ? 0.04f : -0.04f;
                for (float wx : {-W * 0.25f, W * 0.25f})
                    visual({cx + wx - 0.4f, FH + 0.7f, std::min(facez, facez + dz)}, {cx + wx + 0.4f, FH + 2.3f, std::max(facez, facez + dz)},
                           kGlass, MAT_GLASS);
                x += step;
            }
        }
    }
}

void World::buildBoundaries() {
    // Invisible walls around the demo block.
    // FUTURE(MAP): replace with streaming into the rest of Spanish Town.
    const float L = kBlockLength;
    glm::vec3 c(0.5f);
    collider({kBoundX, -5.0f, -40.0f}, {kBoundX + 1.0f, 30.0f, L + 40.0f}, c, COL_SOLID | COL_NO_CAMERA);
    collider({-kBoundX - 1.0f, -5.0f, -40.0f}, {-kBoundX, 30.0f, L + 40.0f}, c, COL_SOLID | COL_NO_CAMERA);
    collider({-60.0f, -5.0f, -kSTRHalf - 2.0f}, {60.0f, 30.0f, -kSTRHalf - 1.0f}, c, COL_SOLID | COL_NO_CAMERA);
    collider({-60.0f, -5.0f, L + kNorthStHalf + 1.0f}, {60.0f, 30.0f, L + kNorthStHalf + 2.0f}, c, COL_SOLID | COL_NO_CAMERA);
}

void World::buildCapitol() {
    // The Louisiana State Capitol tower (~137 m) as a hazy silhouette on the
    // western skyline. ASSUMPTION: bearing and distance (~0.6 km west) are approximate.
    glm::vec3 c(-620.0f, 0.0f, 60.0f);
    glm::vec4 stone = hexColor(0xD9D2C0);
    visual(c + glm::vec3(-45, 0, -25), c + glm::vec3(45, 22, 25), stone, MAT_FLAT);
    visual(c + glm::vec3(-16, 0, -16), c + glm::vec3(16, 40, 16), stone, MAT_FLAT);
    visual(c + glm::vec3(-11, 40, -11), c + glm::vec3(11, 105, 11), stone, MAT_FLAT);
    visual(c + glm::vec3(-8, 105, -8), c + glm::vec3(8, 118, 8), stone, MAT_FLAT);
    visual(c + glm::vec3(-5, 118, -5), c + glm::vec3(5, 128, 5), stone, MAT_FLAT);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), c + glm::vec3(0, 128, 0)), 3.5f, 1.5f, 9.0f, stone, MAT_FLAT, 8);
    for (int i = -2; i <= 2; ++i)
        visual(c + glm::vec3(11.0f, 45.0f, float(i) * 3.5f - 0.5f), c + glm::vec3(11.3f, 100.0f, float(i) * 3.5f + 0.5f),
               hexColor(0x8C8676), MAT_FLAT);
}

// ============================================================================
// Queries
// ============================================================================
void World::resolveCircle(glm::vec2& p, float r, float yMin, float yMax, std::vector<Contact>* contacts) const {
    for (int iter = 0; iter < 3; ++iter) {
        bool any = false;
        for (int i = 0; i < int(boxes_.size()); ++i) {
            const Box& b = boxes_[size_t(i)];
            if (!(b.flags & COL_SOLID)) continue;
            if (b.mx.y <= yMin || b.mn.y >= yMax) continue;
            glm::vec2 mn(b.mn.x, b.mn.z), mx(b.mx.x, b.mx.z);
            if (p.x < mn.x - r || p.x > mx.x + r || p.y < mn.y - r || p.y > mx.y + r) continue;
            glm::vec2 q = glm::clamp(p, mn, mx);
            glm::vec2 d = p - q;
            float d2 = glm::dot(d, d);
            if (d2 >= r * r) continue;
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
                for (const Contact& c : *contacts) dup |= (c.box == i);
                if (!dup) contacts->push_back({n, q, i});
            }
        }
        if (!any) break;
    }
}

float World::supportHeight(const glm::vec2& p, float r, float maxTop, glm::vec3* color) const {
    float best = 0.0f;
    glm::vec3 col = glm::vec3(kAsphalt);
    for (const Box& b : boxes_) {
        if (!(b.flags & COL_SOLID) || b.mx.y > maxTop || b.mx.y <= best) continue;
        if (circleRect(p, r, {b.mn.x, b.mn.z}, {b.mx.x, b.mx.z})) { best = b.mx.y; col = b.color; }
    }
    if (color) *color = col;
    return best;
}

float World::ceilingAbove(const glm::vec2& p, float r, float fromY, float toY) const {
    float best = toY;
    for (const Box& b : boxes_) {
        if (!(b.flags & COL_SOLID) || b.mn.y < fromY - 0.001f || b.mn.y >= best) continue;
        if (circleRect(p, r, {b.mn.x, b.mn.z}, {b.mx.x, b.mx.z})) best = b.mn.y;
    }
    return best;
}

bool World::pointInSolid(const glm::vec3& p, float r) const {
    for (const Box& b : boxes_) {
        if (!(b.flags & COL_SOLID)) continue;
        if (p.x > b.mn.x - r && p.x < b.mx.x + r && p.y > b.mn.y - r && p.y < b.mx.y + r && p.z > b.mn.z - r && p.z < b.mx.z + r)
            return true;
    }
    return false;
}

bool World::raycast(const glm::vec3& o, const glm::vec3& dir, float maxDist, float& tHit, uint32_t ignore) const {
    float best = maxDist;
    bool hit = false;
    glm::vec3 inv(1.0f / (std::fabs(dir.x) > 1e-8f ? dir.x : 1e-8f), 1.0f / (std::fabs(dir.y) > 1e-8f ? dir.y : 1e-8f),
                  1.0f / (std::fabs(dir.z) > 1e-8f ? dir.z : 1e-8f));
    for (const Box& b : boxes_) {
        if (!(b.flags & COL_SOLID) || (b.flags & ignore)) continue;
        glm::vec3 t0 = (b.mn - o) * inv, t1 = (b.mx - o) * inv;
        glm::vec3 tmin = glm::min(t0, t1), tmax = glm::max(t0, t1);
        float tn = std::max({tmin.x, tmin.y, tmin.z}), tf = std::min({tmax.x, tmax.y, tmax.z});
        if (tn > tf || tf < 0.0f || tn < 0.0f) continue;   // miss, behind, or origin inside
        if (tn < best) { best = tn; hit = true; }
    }
    tHit = best;
    return hit;
}

bool World::inZone(const glm::vec3& p, ZoneType t, glm::vec3* color) const {
    for (const Zone& z : zones_) {
        if (z.type != t) continue;
        if (glm::all(glm::greaterThanEqual(p, z.mn)) && glm::all(glm::lessThanEqual(p, z.mx))) {
            if (color) *color = z.color;
            return true;
        }
    }
    return false;
}

bool World::overheadCover(const glm::vec2& p, float headY, float maxAbove) const {
    for (const Box& b : boxes_) {
        if (!(b.flags & COL_SOLID) || (b.flags & COL_NO_CAMERA)) continue;
        if (b.mn.y < headY - 0.02f || b.mn.y > headY + maxAbove) continue;
        if (p.x >= b.mn.x && p.x <= b.mx.x && p.y >= b.mn.z && p.y <= b.mx.z) return true;
    }
    return false;
}

bool World::nearestWall(const glm::vec2& p, float yMin, float yMax, float maxDist, glm::vec3* color,
                        glm::vec2* normal) const {
    float best = maxDist;
    bool found = false;
    for (const Box& b : boxes_) {
        if (!(b.flags & COL_SOLID)) continue;
        if (b.mx.y < yMin + 0.25f || b.mn.y > yMax) continue;   // must be at least a little taller than the step
        if (b.mx.y - b.mn.y > 20.0f) continue;                  // ignore the invisible boundary walls
        glm::vec2 q = glm::clamp(p, glm::vec2(b.mn.x, b.mn.z), glm::vec2(b.mx.x, b.mx.z));
        float d = glm::length(p - q);
        if (d < best && d > 1e-5f) {
            best = d;
            found = true;
            if (color) *color = b.color;
            if (normal) *normal = (p - q) / d;
        }
    }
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
