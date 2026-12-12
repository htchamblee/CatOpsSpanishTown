// west_end.cpp - Spanish Town Rd from N 3rd to N 5th, and the plants and park
// furniture shared with N 5th.
//
// Matched to a 20-frame Street View walk (November 2025 imagery). The north side is
// the foot of the Capitol grounds: magnolias, live oaks, lamp posts dressed with
// holiday wreaths, and the long walk up N 4th's line to the Capitol. The south side
// has a parking lot between N 3rd and N 4th, N 4th heading downtown, and the
// Capitol Park Museum's lawn. Everything west of the OpenStreetMap street grid
// (x < kOsmX0) is laid out here by hand; the grid's own Spanish Town Rd carries on
// east to N 5th and beyond.
#include "world.h"
#include "text.h"
#include "world_common.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace catops {

using namespace mapdim;

namespace {
constexpr float kGridWest = -420.0f;                  // the OSM street grid starts here (kOsmX0)
constexpr float kThirdX = -593.0f, kFourthX = -490.2f; // centrelines (N 4th runs on the Capitol's axis)
constexpr float kHalf = 4.0f;                          // half of curb-to-curb on all three streets
constexpr float kWalk = 2.5f;                          // sidewalk right at the curb (same band as the grid's)
constexpr float kMouthZ = -11.0f;                      // N 3rd's paved mouth north of Spanish Town Rd
constexpr float kPathY = kCurbTop + 0.009f, kLotY = kCurbTop + 0.012f, kPaintY = 0.006f;

const glm::vec4 kGreenMetal = hexColor(0x23302A);
const glm::vec4 kMulch = hexColor(0x5A3A26);
}

// ============================================================================
// Plants
// ============================================================================

// Banana plant: a clump of green pseudostems with big paddle leaves arching out and
// drooping, some of them torn and yellowed. Soft: the cat can hide in it.
void World::buildBanana(const glm::vec3& base, float s) {
    const uint32_t h = posHash(base, 11);
    Rng r(h);
    const glm::vec4 stemCol = hexColor(0x6E7F3C), dead = hexColor(0x8C8240);
    const uint32_t greens[] = {0x5E9A33, 0x6FAA3A, 0x4E8A2C, 0x67A23A};
    zone(base - glm::vec3(0.9f * s, 0.0f, 0.9f * s), base + glm::vec3(0.9f * s, 1.7f * s, 0.9f * s), ZoneType::Bush, glm::vec3(hexColor(0x5E9A33)));
    const int stems = 2 + int(h % 3u);
    for (int k = 0; k < stems; ++k) {
        const glm::vec3 off = k == 0 ? glm::vec3(0.0f) : glm::vec3(r.range(-0.45f, 0.45f) * s, 0.0f, r.range(-0.45f, 0.45f) * s);
        const float H = (k == 0 ? r.range(2.0f, 2.7f) : r.range(1.2f, 2.3f)) * s;
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), base + off), 0.1f * s, 0.07f * s, H, stemCol, MAT_FLAT, 7);
        const glm::vec3 top = base + off + glm::vec3(0.0f, H - 0.1f * s, 0.0f);
        const int leaves = 5 + r.irange(0, 3);
        const float th0 = r.range(0.0f, 2.0f * PI);
        for (int i = 0; i < leaves; ++i) {
            const float th = th0 + 2.0f * PI * float(i) / float(leaves) + r.range(-0.3f, 0.3f);
            const float rise = r.range(0.5f, 1.6f);          // young leaves stand up, old ones flop
            const float len = r.range(1.1f, 1.7f) * s, w = 0.27f * s;
            const glm::vec3 out(std::cos(th), 0.0f, std::sin(th)), side(-std::sin(th), 0.0f, std::cos(th));
            const float roll = r.range(-0.4f, 0.4f);
            const glm::vec3 across = side * std::cos(roll) + UP * std::sin(roll);
            const bool torn = r.chance(0.2f);
            const glm::vec4 col = torn ? dead : jitter(hexColor(greens[r.irange(0, 3)]), r, 0.08f);
            const float ts[] = {0.0f, 0.2f, 0.45f, 0.72f, 1.0f}, ws[] = {0.08f, 0.85f, 1.0f, 0.85f, 0.25f};
            glm::vec3 prev(0.0f);
            float prevW = 0.0f;
            for (int j = 0; j < 5; ++j) {
                const float t = ts[j];
                glm::vec3 p = top + out * (len * t) + UP * (len * (rise * 0.45f * t - 0.55f * t * t));
                float wj = w * ws[j] * (torn && j >= 3 ? 0.5f : 1.0f);
                if (j > 0) mesh_.quad(prev - across * prevW, p - across * wj, p + across * wj, prev + across * prevW, col, MAT_LEAVES);
                prev = p;
                prevW = wj;
            }
        }
    }
}

// Southern magnolia: a dense, dark, glossy crown that comes nearly to the ground.
void World::buildMagnolia(const glm::vec3& base, float s) {
    const uint32_t h = posHash(base, 12);
    Rng r(h);
    const float H = 1.6f * s;
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), base), 0.22f * s, 0.16f * s, H + 1.2f * s, kBark, MAT_WOOD, 8);
    collider(base + glm::vec3(-0.2f * s, 0.0f, -0.2f * s), base + glm::vec3(0.2f * s, H, 0.2f * s), glm::vec3(kBark), COL_SOLID | COL_CLIMBABLE);
    zone(base + glm::vec3(-3.0f * s, 0.0f, -3.0f * s), base + glm::vec3(3.0f * s, H, 3.0f * s), ZoneType::Shade, glm::vec3(kLeaf));
    const uint32_t greens[] = {0x2B4725, 0x31522A, 0x27401F, 0x3A5C2E};
    for (int i = 0; i < 9; ++i) {
        const float t = float(i) / 8.0f;                      // low and wide to high and narrow
        const float y = H + 0.4f * s + t * 5.2f * s;
        const float rad = (2.9f - 1.9f * t) * s * r.range(0.85f, 1.1f);
        const float a = r.range(0.0f, 2.0f * PI), d = (i == 0 ? 0.0f : r.range(0.3f, 0.9f)) * s;
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), base + glm::vec3(std::cos(a) * d, y, std::sin(a) * d)),
                        glm::vec3(rad, rad * 0.7f, rad), jitter(hexColor(greens[r.irange(0, 3)]), r, 0.06f), MAT_LEAVES, 10, 6);
    }
}

// Little juniper / Christmas-tree shape (the young conifers in Capitol Park).
void World::buildConifer(const glm::vec3& base, float h) {
    const glm::vec4 green = hexColor(0x2F5530);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), base), 0.06f, 0.05f, 0.3f, kBark, MAT_WOOD, 5);
    for (int k = 0; k < 3; ++k) {
        const float y0 = 0.2f + float(k) * h * 0.27f, r0 = h * (0.34f - 0.08f * float(k));
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), base + glm::vec3(0.0f, y0, 0.0f)), r0, 0.02f, h * 0.5f,
                       green * glm::vec4(glm::vec3(1.0f + 0.06f * float(k)), 1.0f), MAT_LEAVES, 8);
    }
    zone(base - glm::vec3(h * 0.35f, 0.0f, h * 0.35f), base + glm::vec3(h * 0.35f, h, h * 0.35f), ZoneType::Bush, glm::vec3(green));
}

// ============================================================================
// Park furniture
// ============================================================================

// The Capitol grounds' lamp post with a holiday wreath and a big red bow, the wreath
// hung on the side facing 'facing'.
void World::buildWreathLamp(const glm::vec3& base, const glm::vec3& facing) {
    buildLampPost(base);
    const glm::vec3 n = glm::normalize(facing), right = glm::normalize(glm::cross(n, UP));
    const glm::vec3 c = base + glm::vec3(0.0f, 2.95f, 0.0f) + n * 0.12f;
    const glm::vec4 fir = hexColor(0x2C5A2C), red = hexColor(0xC8202A);
    for (int k = 0; k < 14; ++k) {
        const float a = 2.0f * PI * float(k) / 14.0f;
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), c + (right * std::cos(a) + UP * std::sin(a)) * 0.27f), glm::vec3(0.09f),
                        k % 3 == 0 ? hexColor(0x3A6B34) : fir, MAT_LEAVES, 6, 4);
    }
    const glm::vec3 bow = c + UP * 0.3f + n * 0.05f;
    for (float sg : {-1.0f, 1.0f}) {
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), bow + right * (0.13f * sg)), glm::vec3(0.13f, 0.09f, 0.04f), red, MAT_PAINT, 8, 4);
        beam(bow, bow + right * (0.1f * sg) - UP * 0.38f, 0.04f, red, MAT_PAINT);
    }
    mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), bow), glm::vec3(0.05f), red, MAT_PAINT, 6, 4);
}

// Green slatted park bench; 'facing' is the way a sitter looks.
void World::buildBench(const glm::vec3& c, const glm::vec3& facing) {
    const glm::vec3 f = glm::normalize(facing), along = glm::cross(f, UP);
    const glm::vec4 green = hexColor(0x2F5A3A);
    const glm::vec3 a = glm::abs(along), af = glm::abs(f);
    solid(c - a * 0.8f - af * 0.22f + UP * 0.42f, c + a * 0.8f + af * 0.22f + UP * 0.47f, green, MAT_PAINT);   // seat
    solid(c - a * 0.8f - f * 0.22f - af * 0.03f + UP * 0.47f, c + a * 0.8f - f * 0.22f + af * 0.03f + UP * 0.9f, green, MAT_PAINT);   // back
    for (float sg : {-0.7f, 0.7f}) visual(c + along * sg - af * 0.2f - a * 0.04f, c + along * sg + af * 0.2f + a * 0.04f + UP * 0.42f, kGreenMetal, MAT_METAL);
}

void World::buildTrashCan(const glm::vec3& base) {
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), base), 0.27f, 0.27f, 0.85f, hexColor(0x2B4A35), MAT_METAL, 10);
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), base + glm::vec3(0.0f, 0.85f, 0.0f)), 0.3f, 0.22f, 0.12f, kGreenMetal, MAT_METAL, 10);
    collider(base - glm::vec3(0.26f, 0.0f, 0.26f), base + glm::vec3(0.26f, 0.97f, 0.26f), glm::vec3(0.17f, 0.29f, 0.21f), COL_SOLID);
}

// ============================================================================
// Spanish Town Rd, N 3rd to N 5th
// ============================================================================
void World::buildSpanishTownRdWest() {
    const float F = 900.0f;
    const Edge none{0.0f, 0.0f}, walk{0.0f, kWalk};
    const float t0 = kThirdX - kHalf, t1 = kThirdX + kHalf, f0 = kFourthX - kHalf, f1 = kFourthX + kHalf;

    // ---- Ground: west of the street grid this replaces the plain lawn slab. ----
    blockGround(-F, t0, -F, kMouthZ, none, none, none, none);        // Pentagon Barracks side (beyond the wall)
    blockGround(t0, t1, -F, kMouthZ, none, none, none, none);        // under N 3rd's ribbon road (capitol.cpp)
    blockGround(t1, kGridWest, -F, kMouthZ, none, none, none, none); // the Capitol grounds
    blockGround(-F, t0, kMouthZ, F, none, walk, none, none);         // west of N 3rd
    blockGround(t1, kGridWest, kMouthZ, -kHalf, walk, none, none, walk);   // corner of N 3rd's mouth, north side
    blockGround(t1, f0, kHalf, F, walk, walk, walk, none);           // between N 3rd and N 4th, south side
    blockGround(f1, kGridWest, kHalf, F, walk, none, walk, none);    // N 4th to the grid, south side
    mesh_.groundRect(t0, kMouthZ, t1, F, 0.0f, kAsphalt, MAT_ASPHALT);              // N 3rd
    mesh_.groundRect(t1, -kHalf, kGridWest, kHalf, 0.0f, kAsphalt, MAT_ASPHALT);   // Spanish Town Rd
    mesh_.groundRect(f0, kHalf, f1, F, 0.0f, kAsphalt, MAT_ASPHALT);               // N 4th
    // Centre lines, crosswalks at the corners.
    const glm::vec4 yellow = hexColor(0xD8B33A), white = hexColor(0xE8E8E2);
    mesh_.groundRect(t1 + 1.0f, -0.06f, kGridWest, 0.06f, kPaintY, yellow, MAT_FLAT);
    mesh_.groundRect(kFourthX - 0.06f, kHalf + 1.0f, kFourthX + 0.06f, 60.0f, kPaintY, yellow, MAT_FLAT);
    for (float x = -kHalf + 0.5f; x < kHalf - 0.4f; x += 0.8f) {
        mesh_.groundRect(kFourthX + x, kHalf + 0.5f, kFourthX + x + 0.4f, kHalf + 2.4f, kPaintY, white, MAT_FLAT);   // across N 4th
        mesh_.groundRect(kThirdX + x, kHalf + 0.5f, kThirdX + x + 0.4f, kHalf + 2.4f, kPaintY, white, MAT_FLAT);     // across N 3rd
        mesh_.groundRect(t1 + 0.6f, x, t1 + 2.5f, x + 0.4f, kPaintY, white, MAT_FLAT);                                  // across STR
    }

    // ---- Curb paint: red NO PARKING near the corners, blue for the accessible spaces. ----
    const glm::vec4 red = hexColor(0xB5404A), blue = hexColor(0x3A5FA8);
    auto paint = [&](float xa, float xb, float zCurb, float dir, const glm::vec4& c) {   // dir: +1 = walk is +z of the curb
        visual({xa, 0.0f, zCurb - dir * 0.03f}, {xb, kCurbTop + 0.003f, zCurb + dir * 0.25f}, c, MAT_PAINT);
    };
    for (float zc : {-kHalf, kHalf}) {
        const float dir = zc < 0.0f ? -1.0f : 1.0f;
        paint(t1, t1 + 12.0f, zc, dir, red);
        paint(kGridWest - 6.0f, kGridWest, zc, dir, red);
        if (zc > 0.0f) {
            paint(f0 - 12.0f, f0, zc, dir, red);
            paint(f1, f1 + 12.0f, zc, dir, red);
        } else {
            paint(kFourthX - 9.0f, kFourthX + 9.0f, zc, dir, red);   // the walk to the Capitol
        }
    }
    paint(-540.0f, -534.0f, -kHalf, -1.0f, blue);
    paint(-445.0f, -439.0f, kHalf, 1.0f, blue);

    Rng rng(1777);   // a stream of its own

    // ---- North side: the foot of the Capitol grounds ----
    // Lamps with holiday wreaths a metre behind the sidewalk, facing the street.
    const float lampZ = -kHalf - kWalk - 0.9f;
    for (float x = kThirdX + 14.0f; x < -362.0f; x += 24.0f) {
        if (std::fabs(x - kFourthX) < 8.0f) continue;
        buildWreathLamp({x, kCurbTop, lampZ}, {0, 0, 1});
    }
    // The long walk up N 4th's line to the Huey P. Long memorial and the Capitol, with lamps,
    // benches and bins along it and mulch beds of young yuccas at its foot.
    const float wz0 = -kHalf - kWalk, wz1 = -84.0f;
    visual({kFourthX - 2.5f, kCurbTop, wz1}, {kFourthX + 2.5f, kPathY, wz0}, hexColor(0xC9C4B8), MAT_CONCRETE);
    for (float z = -9.0f; z > wz1 + 4.0f; z -= 19.0f)
        for (float sg : {-1.0f, 1.0f}) buildWreathLamp({kFourthX + sg * 3.3f, kCurbTop, z}, {-sg, 0, 0});
    for (float z : {-22.0f, -50.0f})
        for (float sg : {-1.0f, 1.0f}) {
            buildBench({kFourthX + sg * 3.4f, kCurbTop, z}, {-sg, 0, 0});
            buildTrashCan({kFourthX + sg * 3.4f, kCurbTop, z - 1.4f});
        }
    for (float sg : {-1.0f, 1.0f}) {
        const float xa = kFourthX + sg * 3.2f, xb = kFourthX + sg * 15.0f;
        visual({std::min(xa, xb), kCurbTop, -17.0f}, {std::max(xa, xb), kCurbTop + 0.008f, -8.0f}, kMulch, MAT_DIRT);
        for (float x = std::min(xa, xb) + 1.0f; x < std::max(xa, xb) - 0.5f; x += 1.8f)
            for (float z = -15.8f; z < -8.5f; z += 2.2f) {   // yuccas: tufts of stiff blades
                glm::vec3 b(x + rng.range(-0.3f, 0.3f), kCurbTop, z + rng.range(-0.3f, 0.3f));
                for (int k = 0; k < 7; ++k) {
                    float a = float(k) / 7.0f * 2.0f * PI;
                    beam(b, b + glm::vec3(std::cos(a) * 0.35f, 0.45f, std::sin(a) * 0.35f), 0.035f, hexColor(0x47703A), MAT_LEAVES);
                }
            }
        buildConifer({kFourthX + sg * 7.0f, kCurbTop, -24.0f}, 2.2f);
        buildConifer({kFourthX + sg * 10.5f, kCurbTop, -30.0f}, 1.8f);
    }
    // Magnolias and live oaks on the lawn, shrubs and a few young conifers (#3, #10-#13).
    const glm::vec2 magnolias[] = {{-566.0f, -17.0f}, {-545.0f, -15.0f}, {-525.0f, -24.0f}, {-508.0f, -14.0f}, {-466.0f, -15.0f},
                                   {-450.0f, -26.0f}, {-436.0f, -14.0f}, {-405.0f, -17.0f}, {-372.0f, -15.0f}};
    for (const glm::vec2& m : magnolias) buildMagnolia({m.x, kCurbTop, m.y}, rng.range(0.85f, 1.05f));
    for (const glm::vec2& o : {glm::vec2(-535.0f, -40.0f), glm::vec2(-445.0f, -42.0f), glm::vec2(-420.0f, -30.0f)})
        buildLiveOak({o.x, kCurbTop, o.y}, 1.1f, rng);
    for (const glm::vec2& b : {glm::vec2(-560.0f, -12.0f), glm::vec2(-520.0f, -11.5f), glm::vec2(-458.0f, -11.0f),
                               glm::vec2(-428.0f, -12.0f), glm::vec2(-398.0f, -11.0f), glm::vec2(-364.0f, -11.5f)})
        buildBush({b.x, kCurbTop, b.y}, rng.range(0.7f, 1.0f), false, rng);
    for (const glm::vec2& c : {glm::vec2(-410.0f, -40.0f), glm::vec2(-414.0f, -46.0f), glm::vec2(-404.0f, -47.0f)})
        buildConifer({c.x, kCurbTop, c.y}, rng.range(2.2f, 3.0f));
    // Parking pay stations on the north sidewalk (#5, #17).
    for (float x : {-560.0f, -470.0f, -432.0f}) {
        solid({x - 0.13f, kCurbTop, -kHalf - 0.75f}, {x + 0.13f, kCurbTop + 1.3f, -kHalf - 0.55f}, hexColor(0x18191B), MAT_METAL);
        visual({x - 0.1f, kCurbTop + 0.9f, -kHalf - 0.551f}, {x + 0.1f, kCurbTop + 1.15f, -kHalf - 0.548f}, hexColor(0x3A6FD0), MAT_UNLIT);
    }

    // ---- South side ----
    // Lawn with magnolias along the sidewalk, then the lot between N 3rd and N 4th (#6, #8).
    const float lz0 = 14.0f, lz1 = 42.5f, lx0 = t1 + kWalk + 3.0f, lx1 = f0 - kWalk - 3.0f;
    visual({lx0, kCurbTop, lz0}, {lx1, kLotY, lz1}, hexColor(0x47484B), MAT_ASPHALT);
    const float dx0 = -563.0f, dx1 = -556.0f;   // the drive in, with its barrier arm
    visual({dx0, kCurbTop, kHalf + kWalk}, {dx1, kLotY, lz0}, hexColor(0x47484B), MAT_ASPHALT);
    solid({dx0 + 0.3f, kCurbTop, lz0 - 1.2f}, {dx0 + 0.75f, kCurbTop + 1.0f, lz0 - 0.75f}, hexColor(0xE0B520), MAT_PAINT);
    for (float x = dx0 + 0.9f; x < dx1 - 0.6f; x += 0.6f)
        visual({x, kCurbTop + 0.85f, lz0 - 1.02f}, {x + 0.3f, kCurbTop + 0.93f, lz0 - 0.94f},
               int((x - dx0) / 0.6f) % 2 ? hexColor(0xF2F2EE) : hexColor(0xC8202A), MAT_PAINT);
    for (float x : {-582.0f, -570.0f, -548.0f, -534.0f, -520.0f, -505.0f}) buildMagnolia({x, kCurbTop, 10.2f}, rng.range(0.75f, 0.95f));
    for (float x : {-576.0f, -541.0f, -513.0f}) buildBush({x, kCurbTop, 9.0f}, 0.8f, false, rng);
    const float rows[][2] = {{17.0f, 0.0f}, {21.8f, 1.0f}, {32.6f, 0.0f}, {37.4f, 1.0f}};   // back-to-back rows, aisles between
    for (const auto& row : rows) {
        for (float x = lx0 + 1.5f; x < lx1 - 1.3f; x += 2.7f) {
            mesh_.groundRect(x - 1.35f, row[0] - 2.3f, x - 1.25f, row[0] + 2.3f, kLotY + 0.002f, white, MAT_FLAT);
            if (rng.chance(0.78f))
                buildCar({x, kLotY, row[0]}, row[1] > 0.5f, hexColor(kCarPalette[size_t(rng.irange(0, 7))]), rng.irange(0, 2));
        }
    }
    // The low glass pavilion beyond the lot (#6), and downtown's office towers down N 3rd and N 4th (#4).
    {
        const float x0 = -578.0f, x1 = -540.0f, z0 = 46.0f, z1 = 64.0f, H = kCurbTop + 4.6f;
        solid({x0, kCurbTop, z0}, {x1, kCurbTop + 0.5f, z1}, hexColor(0xBDB8AE), MAT_CONCRETE);
        solid({x0 + 0.2f, kCurbTop + 0.5f, z0 + 0.2f}, {x1 - 0.2f, H - 0.4f, z1 - 0.2f}, kGlass, MAT_GLASS);
        for (float x = x0 + 0.2f; x <= x1 - 0.2f + 0.01f; x += 2.4f)
            visual({x - 0.06f, kCurbTop + 0.5f, z0 + 0.15f}, {x + 0.06f, H - 0.4f, z0 + 0.25f}, hexColor(0x5E6268), MAT_METAL);
        solid({x0 - 1.0f, H - 0.4f, z0 - 1.5f}, {x1 + 1.0f, H, z1 + 1.0f}, hexColor(0xE6E3DC), MAT_CONCRETE);
    }
    {
        OsmOverride grey{0, 0, OsmStyle::Civic, 0xC9C6BE, 0, 0, -1, 11, "", 0}, tan{0, 0, OsmStyle::Civic, 0xB8B0A0, 0, 0, -1, 8, "", 0};
        const OsmBuilding towers[] = {
            {-586.0f, 84.0f, -528.0f, 126.0f, 3, 3, 11, 80.0f, 0, 0, 0, ""},
            {-520.0f, 70.0f, -497.0f, 120.0f, 0, 3, 8, -494.0f, 0, 0, 0, ""},
            {-483.0f, 128.0f, -440.0f, 165.0f, 1, 3, 8, -486.0f, 0, 0, 0, ""},
        };
        Rng trng(1778);
        buildCivicBlock(towers[0], trng, &grey);
        buildCivicBlock(towers[1], trng, &tan);
        buildCivicBlock(towers[2], trng, &grey);
    }
    // N 4th: cars along both curbs (#4).
    for (float z = kHalf + 14.0f; z < 52.0f; z += 6.2f)
        for (float sg : {-1.0f, 1.0f})
            if (rng.chance(0.75f))
                buildCar({kFourthX + sg * (kHalf - 1.15f), 0.0f, z}, sg > 0.0f, hexColor(kCarPalette[size_t(rng.irange(0, 7))]), rng.irange(0, 2));
    // The Capitol Park Museum's lawn: the walk to its glass entrance, a row of crape myrtles,
    // the big live oak by the walk and a mulched mound (#2, #3).
    visual({-446.0f, kCurbTop, kHalf + kWalk}, {-443.5f, kPathY, 55.0f}, hexColor(0xC9C4B8), MAT_CONCRETE);
    for (float x = -480.0f; x < -449.0f; x += 5.5f) buildCrapeMyrtle({x, kCurbTop, 45.0f}, rng);
    for (float x = -437.0f; x < -380.0f; x += 6.0f) buildCrapeMyrtle({x, kCurbTop, 50.0f}, rng);
    buildLiveOak({-452.0f, kCurbTop, 24.0f}, 1.2f, rng);
    mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), glm::vec3(-428.0f, kCurbTop, 16.0f)), {2.2f, 0.18f, 1.4f}, kMulch, MAT_DIRT, 10, 4);
    for (float x = -470.0f; x < -360.0f; x += 30.0f) buildLampPost({x, kCurbTop, kHalf + kWalk + 0.8f});
    // Magnolias on the corner lawn at N 5th, with the utility pole and a big shrub (#1).
    for (const glm::vec2& m : {glm::vec2(-367.0f, 14.0f), glm::vec2(-381.0f, 19.0f), glm::vec2(-372.0f, 31.0f), glm::vec2(-395.0f, 12.0f)})
        buildMagnolia({m.x, kCurbTop, m.y}, rng.range(0.8f, 1.0f));
    buildBush({-362.0f, kCurbTop, 9.5f}, 1.0f, false, rng);

    // ---- Cars along Spanish Town Rd: nose west on the north curb, east on the south ----
    for (float x = t1 + 14.0f; x < -362.0f; x += 6.3f) {
        const bool corner = std::fabs(x - kFourthX) < 14.0f || std::fabs(x - kGridWest) < 8.0f;
        for (float sg : {-1.0f, 1.0f}) {
            const bool keep = rng.chance(0.62f);
            const glm::vec4 col = hexColor(kCarPalette[size_t(rng.irange(0, 7))]);
            const int type = rng.irange(0, 2);
            if (!keep || corner || (sg > 0.0f && x > dx0 - 3.0f && x < dx1 + 3.0f)) continue;
            if (x > -362.0f - 12.0f) continue;   // N 5th's corner
            buildCarAcross({x, 0.0f, sg * (kHalf - 1.15f)}, sg > 0.0f, col, type);
        }
    }

    // ---- Corners: stop signs on N 3rd and N 4th, street blades ----
    buildCornerSign({t1 + 0.8f, kCurbTop, kHalf + 1.4f}, {0, 0, 1}, "N. THIRD", "SPANISH TOWN RD", true, {0, 0, 0});
    buildCornerSign({f1 + 0.8f, kCurbTop, kHalf + 1.4f}, {0, 0, 1}, "N. FOURTH", "SPANISH TOWN RD", true, {0, 0, 0});
}

} // namespace catops
