// west_end.cpp - Spanish Town Rd from N 3rd to N 7th, and the plants and park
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

// ============================================================================
// Spanish Town Rd, N 5th to N 7th (a 22-frame Street View walk, November 2025)
// ============================================================================
// Most lots are ordinary houses with Street View overrides (kWalkOverrides in
// neighborhood.cpp). Three are modelled here: the brick and mansard townhouses at 555,
// the white office raised over its carport west of 526, and the brick-and-siding
// apartments at 615 with their gravel lot.

namespace {
// Sloped mansard skin from yb (footprint edge) up to yt (inset on all four sides).
void mansardQuads(MeshBuilder& m, float x0, float z0, float x1, float z1, float yb, float yt, float in, const glm::vec4& c) {
    const glm::vec3 b00(x0, yb, z0), b10(x1, yb, z0), b11(x1, yb, z1), b01(x0, yb, z1);
    const glm::vec3 t00(x0 + in, yt, z0 + in), t10(x1 - in, yt, z0 + in), t11(x1 - in, yt, z1 - in), t01(x0 + in, yt, z1 - in);
    m.quad(b00, b10, t10, t00, c, MAT_ROOF);
    m.quad(b10, b11, t11, t10, c, MAT_ROOF);
    m.quad(b11, b01, t01, t11, c, MAT_ROOF);
    m.quad(b01, b00, t00, t01, c, MAT_ROOF);
    m.quad(t00, t10, t11, t01, c * glm::vec4(0.85f, 0.85f, 0.85f, 1.0f), MAT_ROOF);
}
}

// 555: two storeys of townhouses, orange-red brick below and a steep dark mansard with
// white dormers above, shutters, a white garage door and red azaleas (#18).
void World::buildMansardApts(const OsmBuilding& b) {
    const glm::vec4 brick = hexColor(0xA0644A), slate = hexColor(0x3B3036), white = hexColor(0xF2F1EC), shutter = hexColor(0x3E5240);
    const float H1 = kCurbTop + 3.2f, H2 = kCurbTop + 6.2f, in = 1.1f, fz = b.z1;   // front faces +z (Spanish Town Rd)
    solid({b.x0, kCurbTop, b.z0}, {b.x1, H1, b.z1}, brick, MAT_BRICK);
    visual({b.x0 - 0.08f, H1 - 0.12f, b.z0 - 0.08f}, {b.x1 + 0.08f, H1, b.z1 + 0.08f}, white, MAT_PAINT);   // cornice
    mansardQuads(mesh_, b.x0, b.z0, b.x1, b.z1, H1, H2, in, slate);
    collider({b.x0 + 0.4f, H1, b.z0 + 0.4f}, {b.x1 - 0.4f, H2 - 0.6f, b.z1 - 0.4f}, glm::vec3(slate), COL_SOLID);
    collider({b.x0 + in, H2 - 0.6f, b.z0 + in}, {b.x1 - in, H2, b.z1 - in}, glm::vec3(slate), COL_SOLID);
    const float span = b.x1 - b.x0;
    const int bays = std::max(3, int(span / 3.1f));
    for (int i = 0; i < bays; ++i) {
        const float x = b.x0 + span * (float(i) + 0.5f) / float(bays);
        if (i == bays / 2) {   // the white garage door
            visual({x - 1.25f, kCurbTop, fz}, {x + 1.25f, kCurbTop + 2.3f, fz + 0.05f}, white, MAT_PAINT);
            for (float y = kCurbTop + 0.55f; y < kCurbTop + 2.25f; y += 0.55f)
                visual({x - 1.2f, y, fz + 0.05f}, {x + 1.2f, y + 0.03f, fz + 0.06f}, hexColor(0xD5D5CF), MAT_PAINT);
        } else if (i % 2 == 1) {   // entry door
            visual({x - 0.55f, kCurbTop, fz}, {x + 0.55f, kCurbTop + 2.3f, fz + 0.04f}, white, MAT_PAINT);
            visual({x - 0.45f, kCurbTop, fz}, {x + 0.45f, kCurbTop + 2.15f, fz + 0.06f}, hexColor(0x2E3A33), MAT_WOOD);
            doors_.push_back({{x, kCurbTop, fz + 0.4f}, "555", false});
        } else {   // shuttered window
            visual({x - 0.55f, kCurbTop + 0.8f, fz}, {x + 0.55f, kCurbTop + 2.5f, fz + 0.04f}, white, MAT_PAINT);
            visual({x - 0.45f, kCurbTop + 0.9f, fz}, {x + 0.45f, kCurbTop + 2.4f, fz + 0.06f}, kGlass, MAT_GLASS);
            for (float sg : {-1.0f, 1.0f})
                visual({x + sg * 0.6f - 0.22f, kCurbTop + 0.85f, fz}, {x + sg * 0.6f + 0.22f, kCurbTop + 2.45f, fz + 0.07f}, shutter, MAT_WOOD);
        }
        // A dormer on the mansard over every bay.
        const float dz0 = fz - in * 0.55f, dz1 = fz - 0.15f, y0 = H1 + 0.9f, y1 = H1 + 2.3f;
        visual({x - 0.7f, y0 - 0.6f, dz0}, {x + 0.7f, y1, dz1}, white, MAT_PAINT);
        visual({x - 0.45f, y0, dz1}, {x + 0.45f, y1 - 0.25f, dz1 + 0.02f}, kGlass, MAT_GLASS);
        mesh_.gableRoof({x - 0.85f, y1, dz0}, {x + 0.85f, y1, dz1 + 0.15f}, 0.5f, true, slate, white, MAT_PAINT);
    }
    // Shrub bed with red azaleas along the front.
    Rng r(4501);
    for (float x = b.x0 + 1.0f; x < b.x1 - 0.5f; x += 2.2f) buildBush({x, kCurbTop, fz + 0.8f}, r.range(0.45f, 0.65f), r.chance(0.5f), r);
}

// The white office west of 526: an upper storey of stucco on columns, a carport under
// the east half, the lobby behind a black lattice screen and an SSG sign on the lawn (#19).
void World::buildCarportOffice(const OsmBuilding& b) {
    const glm::vec4 stucco = hexColor(0xEDEAE2), dark = hexColor(0x26292C), floor = hexColor(0x8E8C86);
    const float y0 = kCurbTop + 2.7f, y1 = kCurbTop + 6.4f, fz = b.z0;   // front faces -z
    const float mid = (b.x0 + b.x1) * 0.5f;
    solid({b.x0, y0, b.z0}, {b.x1, y1, b.z1}, stucco, MAT_CONCRETE);
    visual({b.x0 - 0.1f, y1, b.z0 - 0.1f}, {b.x1 + 0.1f, y1 + 0.3f, b.z1 + 0.1f}, stucco, MAT_CONCRETE);
    for (float x0 : {b.x0 + 0.5f, mid + 0.4f})   // two big dark windows on the front
        visual({x0, y0 + 0.8f, fz - 0.04f}, {x0 + (b.x1 - b.x0) * 0.5f - 0.9f, y1 - 0.6f, fz}, kGlass, MAT_GLASS);
    // Lobby (west half), behind a lattice screen.
    solid({b.x0, kCurbTop, b.z0 + 1.2f}, {mid, y0, b.z1}, stucco, MAT_CONCRETE);
    visual({b.x0 + 0.6f, kCurbTop, b.z0 + 1.15f}, {mid - 1.8f, y0 - 0.2f, b.z0 + 1.2f}, dark, MAT_METAL);
    for (float x = b.x0 + 0.7f; x < mid - 1.8f; x += 0.35f)
        visual({x, kCurbTop, b.z0 + 1.1f}, {x + 0.04f, y0 - 0.2f, b.z0 + 1.15f}, hexColor(0x3A3D40), MAT_METAL);
    visual({mid - 1.5f, kCurbTop, b.z0 + 1.15f}, {mid - 0.5f, kCurbTop + 2.2f, b.z0 + 1.2f}, dark, MAT_GLASS);
    doors_.push_back({{mid - 1.0f, kCurbTop, b.z0 + 0.6f}, "OFFICE", false});
    // Columns and the open carport (east half) with a couple of cars in it.
    for (float x : {b.x0 + 0.25f, mid, b.x1 - 0.25f})
        for (float z : {b.z0 + 0.25f, (b.z0 + b.z1) * 0.5f, b.z1 - 0.25f})
            solid({x - 0.25f, kCurbTop, z - 0.25f}, {x + 0.25f, y0, z + 0.25f}, stucco, MAT_CONCRETE);
    visual({mid, kCurbTop, b.z0}, {b.x1, kCurbTop + 0.012f, b.z1}, floor, MAT_CONCRETE);
    visual({mid, kCurbTop, 6.5f}, {b.x1 - 0.5f, kCurbTop + 0.012f, b.z0}, floor, MAT_CONCRETE);   // drive
    buildCar({mid + (b.x1 - mid) * 0.5f, kCurbTop + 0.012f, b.z0 + 4.0f}, true, hexColor(0xF2F2F0), 0);
    buildCar({mid + (b.x1 - mid) * 0.5f, kCurbTop + 0.012f, b.z0 + 10.5f}, true, hexColor(0x2B2D30), 1);
    // Shrub bed and the sign on the lawn.
    Rng r(4502);
    for (float x = b.x0 + 0.8f; x < mid - 0.5f; x += 1.6f) buildBush({x, kCurbTop, fz - 0.6f}, 0.55f, false, r);
    const glm::vec3 sc(b.x0 + 1.6f, kCurbTop + 0.45f, 8.6f);
    solid(sc - glm::vec3(0.8f, 0.45f, 0.08f), sc + glm::vec3(0.8f, 0.35f, 0.08f), hexColor(0xF4F4F0), MAT_PAINT);
    const float px = 0.06f, tw = textWidth("SSG", px) - px;
    detailText(sc + glm::vec3(tw * 0.5f, 3.5f * px, -0.09f), {-1, 0, 0}, -UP, px, "SSG", hexColor(0x2D5DA8), MAT_UNLIT);   // read from the street
}

// 615: apartments with a brick ground floor, white siding above with red shutters, a
// low gable roof and a gravel lot out front where the lawn would be (#14).
void World::buildShutterApts(const OsmBuilding& b) {
    const glm::vec4 brick = hexColor(0x9A5A48), siding = hexColor(0xEFEDE6), red = hexColor(0x8E2B2B), roof = hexColor(0x4F4A48);
    const float H1 = kCurbTop + 2.9f, H2 = kCurbTop + 5.8f, fz = b.z1;   // front faces +z
    solid({b.x0, kCurbTop, b.z0}, {b.x1, H1, b.z1}, brick, MAT_BRICK);
    solid({b.x0, H1, b.z0}, {b.x1, H2, b.z1}, siding, MAT_SIDING);
    mesh_.gableRoof({b.x0 - 0.3f, H2, b.z0 - 0.3f}, {b.x1 + 0.3f, H2, b.z1 + 0.3f}, 1.6f, false, roof, siding, MAT_SIDING);
    collider({b.x0, H2, b.z0 + 2.0f}, {b.x1, H2 + 1.0f, b.z1 - 2.0f}, glm::vec3(roof), COL_SOLID);
    for (float x = b.x0 + 1.6f; x < b.x1 - 1.0f; x += 3.2f) {
        visual({x - 0.5f, H1 + 0.8f, fz}, {x + 0.5f, H1 + 2.3f, fz + 0.04f}, kGlass, MAT_GLASS);
        for (float sg : {-1.0f, 1.0f})
            visual({x + sg * 0.75f - 0.22f, H1 + 0.75f, fz}, {x + sg * 0.75f + 0.22f, H1 + 2.35f, fz + 0.06f}, red, MAT_WOOD);
        visual({x - 0.5f, kCurbTop + 0.9f, fz}, {x + 0.5f, kCurbTop + 2.2f, fz + 0.04f}, kGlass, MAT_GLASS);
    }
    const float dx = (b.x0 + b.x1) * 0.5f;
    visual({dx - 0.5f, kCurbTop, fz}, {dx + 0.5f, kCurbTop + 2.2f, fz + 0.05f}, hexColor(0x3A2A20), MAT_WOOD);
    doors_.push_back({{dx, kCurbTop, fz + 0.4f}, "615", false});
    // Gravel lot to the sidewalk, a silver SUV nosed in, a sign and the bins.
    visual({b.x0 - 1.5f, kCurbTop, fz}, {b.x1 + 1.0f, kCurbTop + 0.012f, -6.5f}, hexColor(0xA59C8C), MAT_DIRT);
    buildCar({b.x0 + 4.0f, kCurbTop + 0.012f, fz + 4.3f}, false, hexColor(0xA8ACB0), 1);
    solid({b.x0 + 0.3f, kCurbTop, -8.2f}, {b.x0 + 0.38f, kCurbTop + 1.2f, -8.12f}, hexColor(0x6A6A6A), MAT_METAL);
    buildSign({b.x0 + 0.34f, kCurbTop + 1.0f, -8.05f}, {0, 0, 1}, 0.5f, 0.45f, {"PRIVATE", "PARKING"}, hexColor(0xF4F4F0), hexColor(0x8E2B2B));
    for (float x : {b.x0 + 1.0f, b.x0 + 1.8f}) {
        solid({x - 0.33f, kCurbTop, fz + 0.4f}, {x + 0.33f, kCurbTop + 1.0f, fz + 1.05f}, hexColor(0x2A2B2D), MAT_PAINT);
        visual({x - 0.36f, kCurbTop + 1.0f, fz + 0.37f}, {x + 0.36f, kCurbTop + 1.06f, fz + 1.08f}, hexColor(0x1C1D1F), MAT_PAINT);
    }
}

void World::buildSpanishTownRdMid() {
    Rng rng(4503);
    // Utility poles and wires along the north strip, with a speed limit and NO PARKING
    // sign in front of 501 (#2, #4, #21).
    const float northStrip = -kHalf - 0.6f, southStrip = kHalf + 0.6f;
    buildPoleLine(northStrip, {-341.0f, -313.0f, -286.0f, -264.0f, -236.0f, -207.0f, -178.0f, -153.0f},
                  {-313.0f, -264.0f, -207.0f, -153.0f}, true, glm::vec3(0, 0, 1));
    {
        const glm::vec3 base(-328.5f, kCurbTop, northStrip);
        solid(base + glm::vec3(-0.04f, 0, -0.04f), base + glm::vec3(0.04f, 2.6f, 0.04f), hexColor(0x8A8D90), MAT_METAL, COL_SOLID | COL_NO_CAMERA);
        buildSign(base + glm::vec3(0, 2.25f, 0.06f), {0, 0, 1}, 0.45f, 0.58f, {"SPEED", "LIMIT", "25"}, hexColor(0xF4F4F0), hexColor(0x111111));
        buildSign(base + glm::vec3(0, 1.6f, 0.06f), {0, 0, 1}, 0.45f, 0.58f, {"NO", "PARKING", "ANY TIME"}, hexColor(0xF4F4F0), hexColor(0xB3202A));
    }
    // OFFICER ON PATROL in front of 526 (#20).
    {
        const glm::vec3 base(-299.0f, kCurbTop, 8.2f);
        solid(base + glm::vec3(-0.03f, 0, -0.03f), base + glm::vec3(0.03f, 1.6f, 0.03f), hexColor(0x8A8D90), MAT_METAL, COL_SOLID | COL_NO_CAMERA);
        buildSign(base + glm::vec3(0, 1.35f, -0.05f), {0, 0, -1}, 0.4f, 0.5f, {"OFFICER", "ON", "PATROL"}, hexColor(0x2D4FA0), hexColor(0xF4F4F0));
    }
    // 604's roll-off dumpster full of old shingles on the front lawn (#5). Hollow, so
    // the cat can drop in.
    {
        const float x0 = -248.6f, x1 = -242.6f, z0 = 7.4f, z1 = 9.8f, top = kCurbTop + 1.45f, t = 0.08f;
        const glm::vec4 rust = hexColor(0x4A3B30), steel = hexColor(0x2C3236);
        solid({x0, kCurbTop, z0}, {x1, kCurbTop + 0.2f, z1}, steel, MAT_METAL);
        solid({x0, kCurbTop, z0}, {x1, top, z0 + t}, rust, MAT_METAL);
        solid({x0, kCurbTop, z1 - t}, {x1, top, z1}, rust, MAT_METAL);
        solid({x0, kCurbTop, z0}, {x0 + t, top, z1}, steel, MAT_METAL);
        solid({x1 - t, kCurbTop, z0}, {x1, top, z1}, steel, MAT_METAL);
        for (float x = x0 + 0.7f; x < x1; x += 1.1f)   // stiffening ribs
            for (float z : {z0 - 0.06f, z1})
                visual({x, kCurbTop + 0.2f, z}, {x + 0.12f, top, z + 0.06f}, steel, MAT_METAL);
        const glm::vec4 shingle = hexColor(0x6B4A36);
        for (int i = 0; i < 9; ++i) {
            const float x = rng.range(x0 + 0.5f, x1 - 1.4f), z = rng.range(z0 + 0.3f, z1 - 0.9f), y = kCurbTop + 0.25f + rng.range(0.0f, 0.9f);
            visual({x, y, z}, {x + rng.range(0.6f, 1.2f), y + 0.05f, z + rng.range(0.4f, 0.7f)}, jitter(shingle, rng, 0.1f), MAT_WOOD);
        }
        solid({x0 + 0.3f, kCurbTop + 0.2f, z0 + 0.2f}, {x1 - 0.3f, kCurbTop + 0.7f, z1 - 0.2f}, hexColor(0x5B4334), MAT_WOOD);   // the load
    }
    // 612: low wooden fence with square posts, the bins at the walk (#6).
    buildFence({-236.6f, kCurbTop, 7.1f}, {-233.4f, kCurbTop, 7.1f}, 0.75f, FENCE_PICKET, hexColor(0xA9784F));
    buildFence({-231.0f, kCurbTop, 7.1f}, {-227.9f, kCurbTop, 7.1f}, 0.75f, FENCE_PICKET, hexColor(0xA9784F));
    for (float x : {-236.0f, -235.2f}) {
        solid({x - 0.33f, kCurbTop, 7.5f}, {x + 0.33f, kCurbTop + 1.0f, 8.15f}, hexColor(0x3A3C3F), MAT_PAINT);
        visual({x - 0.36f, kCurbTop + 1.0f, 7.47f}, {x + 0.36f, kCurbTop + 1.06f, 8.18f}, hexColor(0x2A2B2D), MAT_PAINT);
    }
    // The lawn between 615 and 657 with its big trees (#13), and the oak in front of 650 (#9).
    buildLiveOak({-196.0f, kCurbTop, -24.0f}, 1.25f, rng);
    buildLiveOak({-186.0f, kCurbTop, -36.0f}, 1.0f, rng);
    buildCrapeMyrtle({-191.0f, kCurbTop, -12.0f}, rng);
    // 657's white stucco planters stepping down to the walk (#12, #13).
    for (int i = 0; i < 2; ++i) {
        const float z = -7.0f - 1.3f * float(i), y = kCurbTop + 0.35f + 0.3f * float(i);
        solid({-180.3f, kCurbTop, z - 0.25f}, {-165.2f, y, z}, hexColor(0xF1ECE0), MAT_CONCRETE);
        visual({-180.2f, y, z - 1.1f}, {-165.3f, y + 0.02f, z - 0.25f}, hexColor(0x4E3A2A), MAT_DIRT);
        for (float x = -179.3f; x < -166.0f; x += 1.5f) buildBush({x, y, z - 0.7f}, 0.4f, i == 1 && x > -175.0f, rng);
    }
    // A yellow pedestrian-crossing sign at N 7th (#10, #11).
    {
        const glm::vec3 base(-151.5f, kCurbTop, southStrip + 0.2f);
        solid(base + glm::vec3(-0.03f, 0, -0.03f), base + glm::vec3(0.03f, 2.4f, 0.03f), hexColor(0x8A8D90), MAT_METAL, COL_SOLID | COL_NO_CAMERA);
        const glm::vec3 c = base + glm::vec3(0.05f, 2.05f, 0);
        mesh_.quad(c + glm::vec3(0.01f, 0.38f, 0), c + glm::vec3(0.01f, 0, 0.38f), c + glm::vec3(0.01f, -0.38f, 0), c + glm::vec3(0.01f, 0, -0.38f), hexColor(0xF2C230), MAT_FLAT);
        visual(c + glm::vec3(0.012f, -0.18f, -0.04f), c + glm::vec3(0.02f, 0.18f, 0.04f), hexColor(0x111111), MAT_FLAT);
    }
}

// ============================================================================
// Spanish Town Rd, N 7th to N 9th (a 29-frame Street View walk, November 2025)
// ============================================================================

// Palm: a trunk (none for a sago) and a crown of stiff fronds as narrow quad strips,
// arching out and down. Tall Washingtonias get a skirt of dead fronds under the crown.
void World::buildPalm(const glm::vec3& base, float trunkH, float frondLen, int fronds, float width) {
    Rng r(posHash(base, 37));
    const glm::vec4 bark = hexColor(0x7A6A55), green = hexColor(0x3F6B32), dry = hexColor(0x8A7350);
    if (trunkH > 1.0f) {
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), base), 0.24f, 0.17f, trunkH, bark, MAT_WOOD, 8);
        collider(base - glm::vec3(0.2f, 0, 0.2f), base + glm::vec3(0.2f, trunkH, 0.2f), glm::vec3(bark), COL_SOLID | COL_CLIMBABLE);
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), base + glm::vec3(0, trunkH - 0.6f, 0)), {0.55f, 0.9f, 0.55f}, dry, MAT_LEAVES, 8, 5);
    } else if (trunkH > 0.0f) {
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), base), 0.22f, 0.2f, trunkH, bark, MAT_WOOD, 8);
    }
    const glm::vec3 top = base + glm::vec3(0, trunkH, 0);
    for (int i = 0; i < fronds; ++i) {
        const float th = 2.0f * PI * float(i) / float(fronds) + r.range(-0.2f, 0.2f);
        const float rise = r.range(0.3f, 1.4f), len = frondLen * r.range(0.8f, 1.1f);
        const glm::vec3 out(std::cos(th), 0.0f, std::sin(th)), side(-std::sin(th), 0.0f, std::cos(th));
        const glm::vec4 col = jitter(green, r, 0.08f);
        glm::vec3 prev = top;
        float prevW = width * 0.3f;
        for (int j = 1; j <= 4; ++j) {
            const float t = float(j) / 4.0f;
            const glm::vec3 p = top + out * (len * t) + UP * (len * (rise * 0.5f * t - 0.6f * t * t));
            const float w = width * (j == 4 ? 0.2f : 1.0f);
            mesh_.quad(prev - side * prevW, p - side * w, p + side * w, prev + side * prevW, col, MAT_LEAVES);
            prev = p;
            prevW = w;
        }
    }
    if (trunkH <= 1.0f)
        zones_.push_back({base - glm::vec3(frondLen * 0.7f, 0, frondLen * 0.7f), base + glm::vec3(frondLen * 0.7f, trunkH + 0.8f, frondLen * 0.7f),
                          ZoneType::Bush, glm::vec3(green)});
}

// Mast-arm traffic signal: the arm reaches north (-z) over the road, the heads face
// west (-x) toward traffic coming east.
void World::buildTrafficSignal(const glm::vec3& base, float armLen) {
    const glm::vec4 steel = hexColor(0x8E9296), yellow = hexColor(0xD9B23A), black = hexColor(0x1C1D1F);
    const float H = 5.9f;
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), base), 0.16f, 0.12f, H + 0.4f, steel, MAT_METAL, 8);
    collider(base - glm::vec3(0.16f, 0, 0.16f), base + glm::vec3(0.16f, H + 0.4f, 0.16f), glm::vec3(steel), COL_SOLID);
    beam(base + glm::vec3(0, H, 0), base + glm::vec3(0, H + 0.15f, -armLen), 0.08f, steel, MAT_METAL);
    for (float t : {0.45f, 0.92f}) {
        const glm::vec3 h = base + glm::vec3(0, H - 0.1f, -armLen * t);
        visual(h + glm::vec3(-0.17f, -1.05f, -0.17f), h + glm::vec3(0.17f, 0.0f, 0.17f), yellow, MAT_PAINT);
        visual(h + glm::vec3(-0.19f, -1.1f, -0.3f), h + glm::vec3(-0.17f, 0.05f, 0.3f), black, MAT_PAINT);   // backplate
        for (int k = 0; k < 3; ++k) {
            const glm::vec3 c = h + glm::vec3(-0.2f, -0.2f - 0.32f * float(k), 0.0f);
            const glm::vec4 lit = k == 0 ? hexColor(0xFF3A2A) : hexColor(0x2A2C2E);
            mesh_.cylinder(frameAlong(c, c - glm::vec3(0.02f, 0, 0), nullptr), 0.11f, 0.11f, 0.02f, lit, k == 0 ? MAT_UNLIT : MAT_PAINT, 10);
        }
    }
    buildSign(base + glm::vec3(-0.12f, H + 0.45f, -armLen * 0.22f), {-1, 0, 0}, 1.1f, 0.26f, {"N 9TH ST"}, hexColor(0x1F4E8C), hexColor(0xF4F4F0));
}

// 740: the slate-blue story-and-a-half with its full-width screened porch (#24, #25).
// The porch sits under the front of the house behind a white kick rail and black
// screens; the screen door's lower panel is torn out, so the cat can slip inside,
// where there are wicker chairs, a fern and a ceiling fan.
void World::buildScreenPorchHouse(const OsmBuilding& b) {
    const glm::vec4 blue = hexColor(0x5B6F8C), skirt = hexColor(0x47566B), white = hexColor(0xF4F3EE), roof = hexColor(0x3E4652),
                    screen = hexColor(0x22262A), floorC = hexColor(0x8A8F92);
    const float cx = (b.x0 + b.x1) * 0.5f, x0 = cx - 4.8f, x1 = cx + 4.8f, zf = b.z0 + 0.4f, zp = zf + 3.0f, zb = std::min(b.z1, zf + 15.0f);
    const float F = kCurbTop + 0.6f, E = F + 3.0f;
    // Body, skirt (the porch floor is its top), roof with the gable to the street.
    solid({x0, kCurbTop, zf}, {x1, F, zb}, skirt, MAT_SIDING);
    solid({x0, F, zp}, {x1, E, zb}, blue, MAT_SIDING);
    mesh_.gableRoof({x0 - 0.35f, E, zf - 0.3f}, {x1 + 0.35f, E, zb + 0.3f}, 4.0f, true, roof, blue, MAT_SIDING);
    collider({x0, E, zf}, {x1, E + 1.3f, zb}, glm::vec3(roof), COL_SOLID);
    collider({x0 + 1.6f, E + 1.3f, zf}, {x1 - 1.6f, E + 2.7f, zb}, glm::vec3(roof), COL_SOLID);
    visual({x0, E - 0.3f, zf}, {x1, E, zp}, white, MAT_PAINT);                    // porch ceiling and frieze
    visual({x0 - 0.02f, E - 0.4f, zf - 0.05f}, {x1 + 0.02f, E, zf + 0.02f}, white, MAT_PAINT);
    collider({x0, E - 0.3f, zf}, {x1, E, zp}, glm::vec3(white), COL_SOLID);
    // Gable window with its little white balcony.
    visual({cx - 0.85f, E + 0.95f, zf - 0.06f}, {cx + 0.85f, E + 2.05f, zf}, white, MAT_PAINT);
    visual({cx - 0.72f, E + 1.05f, zf - 0.08f}, {cx + 0.72f, E + 1.95f, zf - 0.06f}, kGlass, MAT_GLASS);
    visual({cx - 1.0f, E + 0.85f, zf - 0.6f}, {cx + 1.0f, E + 0.93f, zf}, white, MAT_PAINT);
    visual({cx - 1.0f, E + 1.55f, zf - 0.62f}, {cx + 1.0f, E + 1.6f, zf - 0.56f}, white, MAT_PAINT);
    for (float x = cx - 0.95f; x <= cx + 0.96f; x += 0.15f)
        visual({x - 0.02f, E + 0.93f, zf - 0.6f}, {x + 0.02f, E + 1.55f, zf - 0.57f}, white, MAT_PAINT);
    // The front wall behind the porch: door and two windows; side windows down the body.
    visual({cx - 0.6f, F, zp - 0.04f}, {cx + 0.6f, F + 2.3f, zp}, white, MAT_PAINT);
    visual({cx - 0.48f, F, zp - 0.06f}, {cx + 0.48f, F + 2.2f, zp - 0.04f}, hexColor(0x8E2B3A), MAT_WOOD);
    doors_.push_back({{cx, F, zp - 0.5f}, "740", false});
    for (float x : {cx - 2.9f, cx + 2.9f}) {
        visual({x - 0.85f, F + 0.7f, zp - 0.04f}, {x + 0.85f, F + 2.3f, zp}, white, MAT_PAINT);
        visual({x - 0.75f, F + 0.8f, zp - 0.06f}, {x + 0.75f, F + 2.2f, zp - 0.04f}, kGlass, MAT_GLASS);
    }
    for (float z = zp + 2.0f; z < zb - 1.0f; z += 3.0f)
        for (float x : {x0, x1}) {
            const float o = x < cx ? -1.0f : 1.0f;
            visual({x + o * 0.0f - (o < 0 ? 0.04f : 0.0f), F + 0.8f, z - 0.55f}, {x + (o > 0 ? 0.04f : 0.0f), F + 2.2f, z + 0.55f}, kGlass, MAT_GLASS);
        }
    // Porch floor, posts, kick rail, screens. Five bays across the front (the middle one
    // the screen door), two down each side.
    visual({x0 + 0.1f, F, zf + 0.1f}, {x1 - 0.1f, F + 0.012f, zp}, floorC, MAT_WOOD);
    const int bays = 5;
    const float bw = (x1 - x0) / float(bays), kick = F + 0.55f, top = E - 0.4f;
    auto screenPanel = [&](glm::vec3 mn, glm::vec3 mx) {
        visual(mn, mx, screen, MAT_GLASS);
        collider(mn, mx, glm::vec3(screen), COL_SOLID | COL_NO_CAMERA);
    };
    for (int i = 0; i <= bays; ++i) {
        const float x = x0 + bw * float(i);
        solid({x - 0.09f, F, zf - 0.09f}, {x + 0.09f, E - 0.3f, zf + 0.09f}, white, MAT_PAINT);
    }
    for (int i = 0; i < bays; ++i) {
        const float a = x0 + bw * float(i) + 0.09f, c = x0 + bw * float(i + 1) - 0.09f;
        if (i == bays / 2) {   // the screen door, its lower panel torn out
            const float d0 = a + 0.12f, d1 = c - 0.12f;
            for (float x : {a, c - 0.12f}) solid({x, F, zf - 0.04f}, {x + 0.12f, top, zf + 0.04f}, white, MAT_PAINT);   // jambs
            visual({d0, F + 2.1f, zf - 0.03f}, {d1, F + 2.18f, zf + 0.03f}, white, MAT_PAINT);                         // head
            for (float x : {d0, d1 - 0.07f}) visual({x, F, zf - 0.07f}, {x + 0.07f, F + 2.1f, zf - 0.03f}, white, MAT_PAINT);   // stiles
            visual({d0, F + 0.9f, zf - 0.07f}, {d1, F + 0.98f, zf - 0.03f}, white, MAT_PAINT);                         // middle rail
            screenPanel({d0 + 0.07f, F + 0.98f, zf - 0.05f}, {d1 - 0.07f, F + 2.1f, zf - 0.045f});
            screenPanel({a + 0.12f, F + 2.18f, zf - 0.01f}, {c - 0.12f, top, zf});                                     // transom
            mesh_.quad({d0 + 0.1f, F + 0.88f, zf - 0.05f}, {d0 + 0.45f, F + 0.88f, zf - 0.05f}, {d0 + 0.32f, F + 0.4f, zf - 0.22f},
                       {d0 + 0.12f, F + 0.5f, zf - 0.18f}, screen, MAT_GLASS);                                          // the torn flap
            visual({d0, F + 0.02f, zf - 0.07f}, {d1, F + 0.08f, zf - 0.03f}, white, MAT_PAINT);                       // bottom rail (low: hop over)
            continue;
        }
        solid({a, F, zf - 0.03f}, {c, kick, zf + 0.03f}, white, MAT_PAINT);
        screenPanel({a, kick, zf - 0.01f}, {c, top, zf});
        visual({a, kick + (top - kick) * 0.5f, zf - 0.03f}, {c, kick + (top - kick) * 0.5f + 0.05f, zf + 0.01f}, white, MAT_PAINT);
    }
    for (float x : {x0, x1})
        for (int i = 0; i < 2; ++i) {
            const float z0 = zf + 0.09f + 1.45f * float(i), z1 = z0 + 1.36f;
            solid({x - 0.03f, F, z0}, {x + 0.03f, kick, z1}, white, MAT_PAINT);
            screenPanel({x - 0.01f, kick, z0}, {x + 0.01f, top, z1});
            solid({x - 0.09f, F, z1}, {x + 0.09f, E - 0.3f, z1 + 0.09f}, white, MAT_PAINT);
        }
    // Inside: two wicker chairs, a fern on a stand, the ceiling fan.
    const glm::vec4 wicker = hexColor(0xA9875A);
    for (float x : {x0 + 1.4f, x1 - 1.4f}) {
        solid({x - 0.35f, F, zf + 1.1f}, {x + 0.35f, F + 0.45f, zf + 1.8f}, wicker, MAT_WOOD);
        visual({x - 0.35f, F + 0.45f, zf + 1.7f}, {x + 0.35f, F + 1.05f, zf + 1.82f}, wicker, MAT_WOOD);
    }
    mesh_.cylinder(glm::translate(glm::mat4(1.0f), glm::vec3(x0 + 2.6f, F, zp - 0.5f)), 0.2f, 0.2f, 0.7f, wicker, MAT_WOOD, 8);
    mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), glm::vec3(x0 + 2.6f, F + 0.95f, zp - 0.5f)), {0.5f, 0.35f, 0.5f}, hexColor(0x4C7A3A), MAT_LEAVES, 8, 5);
    const glm::vec3 fan(cx, E - 0.5f, zf + 1.5f);
    visual(fan - glm::vec3(0.12f, 0.1f, 0.12f), fan + glm::vec3(0.12f, 0.2f, 0.12f), white, MAT_PAINT);
    for (int k = 0; k < 4; ++k) {
        const float a = float(k) * PI * 0.5f + 0.3f;
        const glm::vec3 d(std::cos(a), 0, std::sin(a));
        beam(fan, fan + d * 0.65f, 0.06f, hexColor(0x6B4E36), MAT_WOOD);
    }
    // Steps, walk, boxwoods, the yucca bed and the wooden fence on the east side.
    for (int i = 0; i < 4; ++i) {
        const float y = kCurbTop + 0.15f * float(i + 1), z0 = zf - 0.3f * float(4 - i);
        solid({cx - 1.1f, kCurbTop, z0}, {cx + 1.1f, y, zf}, skirt, MAT_WOOD);
    }
    visual({cx - 0.75f, kCurbTop, 6.5f}, {cx + 0.75f, kCurbTop + 0.01f, zf - 1.2f}, kConcrete, MAT_CONCRETE);
    Rng r(4601);
    for (float x = x0 + 0.5f; x < x1 - 0.3f; x += 0.95f)
        if (std::fabs(x - cx) > 1.5f) buildBush({x, kCurbTop, zf - 0.45f}, 0.42f, false, r);
    for (const glm::vec2& y : {glm::vec2(x1 + 0.8f, 8.4f), glm::vec2(x1 + 1.9f, 9.6f), glm::vec2(x1 + 0.9f, 11.0f)})
        buildPalm({y.x, kCurbTop, y.y}, 0.3f, 0.75f, 18, 0.06f);
    buildFence({x1 + 0.5f, kCurbTop, zp}, {x1 + 0.5f, kCurbTop, zb}, 1.8f, FENCE_PRIVACY, hexColor(0x7A5A3E));
}

// 749: salmon stucco, two storeys of arched loggias across the front with teal iron
// rails, a flamingo upstairs and a banana at the corner; a gravel lot beside it (#5).
void World::buildLoggiaHouse(const OsmBuilding& b) {
    const glm::vec4 salmon = hexColor(0xE8A98A), teal = hexColor(0x2E8A8A), tile = hexColor(0x3E7FA6), white = hexColor(0xF2EEE6);
    const float zf = b.z1, depth = 2.0f, zl = zf - depth;          // front faces +z
    const float lv[3] = {kCurbTop, kCurbTop + 3.1f, kCurbTop + 6.2f};
    solid({b.x0, kCurbTop, b.z0}, {b.x1, lv[2], zl}, salmon, MAT_CONCRETE);
    solid({b.x0 - 0.05f, lv[2], b.z0 - 0.05f}, {b.x1 + 0.05f, lv[2] + 0.5f, b.z1 + 0.05f}, salmon, MAT_CONCRETE);   // parapet
    visual({b.x0 - 0.12f, lv[2] + 0.5f, b.z0 - 0.12f}, {b.x1 + 0.12f, lv[2] + 0.62f, b.z1 + 0.12f}, tile, MAT_PAINT);
    const float pier = 0.5f, w = (b.x1 - b.x0 - 4.0f * pier) / 3.0f, r = w * 0.5f;
    for (int L = 0; L < 2; ++L) {
        const float y0 = lv[L], y1 = lv[L + 1], spring = y1 - 0.5f;   // spandrel band from 'spring' up
        if (L == 1) solid({b.x0, y0 - 0.25f, zl}, {b.x1, y0, zf}, salmon, MAT_CONCRETE);   // upper loggia floor
        else visual({b.x0, kCurbTop, zl}, {b.x1, kCurbTop + 0.012f, zf}, hexColor(0xC9B39A), MAT_CONCRETE);
        solid({b.x0, spring, zf - 0.35f}, {b.x1, y1 - (L == 1 ? 0.0f : 0.25f), zf}, salmon, MAT_CONCRETE);
        for (int i = 0; i < 4; ++i) {
            const float x = b.x0 + (pier + w) * float(i);
            solid({x, y0, zf - 0.35f}, {x + pier, spring, zf}, salmon, MAT_CONCRETE);
        }
        for (int i = 0; i < 3; ++i) {   // round the tops of the openings
            const float a = b.x0 + pier + (pier + w) * float(i), cxo = a + r, cy = spring - r;
            for (int k = 0; k < 4; ++k) {
                const float yy0 = r * float(k) / 4.0f, yy1 = r * float(k + 1) / 4.0f;
                const float half = std::sqrt(std::max(0.0f, r * r - yy1 * yy1));
                visual({a, cy + yy0, zf - 0.33f}, {cxo - half, cy + yy1, zf}, salmon, MAT_CONCRETE);
                visual({cxo + half, cy + yy0, zf - 0.33f}, {a + w, cy + yy1, zf}, salmon, MAT_CONCRETE);
            }
            if (L == 1) {   // teal railing
                visual({a, y0 + 0.9f, zf - 0.2f}, {a + w, y0 + 0.96f, zf - 0.14f}, teal, MAT_METAL);
                for (float x = a + 0.08f; x < a + w; x += 0.12f) visual({x, y0, zf - 0.19f}, {x + 0.025f, y0 + 0.9f, zf - 0.16f}, teal, MAT_METAL);
                collider({a, y0, zf - 0.2f}, {a + w, y0 + 0.96f, zf - 0.14f}, glm::vec3(teal), COL_SOLID | COL_NO_CAMERA);
            }
        }
        // The back of the loggia: French doors in blue frames.
        for (float x : {b.x0 + pier + r, (b.x0 + b.x1) * 0.5f, b.x1 - pier - r}) {
            visual({x - 0.55f, y0, zl}, {x + 0.55f, y0 + 2.3f, zl + 0.04f}, hexColor(0x3A6E9E), MAT_PAINT);
            visual({x - 0.45f, y0 + 0.1f, zl + 0.04f}, {x + 0.45f, y0 + 2.2f, zl + 0.06f}, kGlass, MAT_GLASS);
        }
    }
    doors_.push_back({{(b.x0 + b.x1) * 0.5f, kCurbTop, zl + 0.6f}, "749", false});
    buildFlamingo({b.x0 + 1.4f, lv[1], zl + 0.9f}, 2.4f, 1.0f);
    solid({b.x1 - 2.4f, kCurbTop, zl + 0.2f}, {b.x1 - 0.9f, kCurbTop + 0.45f, zl + 0.7f}, hexColor(0xE07AA6), MAT_PAINT);   // pink bench
    for (float z = b.z0 + 2.0f; z < zl - 1.0f; z += 3.2f)
        for (int L = 0; L < 2; ++L)
            for (float x : {b.x0 - 0.04f, b.x1}) {
                visual({x, lv[L] + 0.9f, z - 0.5f}, {x + 0.04f, lv[L] + 2.3f, z + 0.5f}, white, MAT_PAINT);
                visual({x - 0.01f, lv[L] + 1.0f, z - 0.4f}, {x + 0.05f, lv[L] + 2.2f, z + 0.4f}, kGlass, MAT_GLASS);
            }
    // Front garden: shrubs and the banana by the drive.
    Rng rr(4602);
    for (float x = b.x0 + 0.5f; x < b.x1 - 1.5f; x += 1.1f) buildBush({x, kCurbTop, zf + 0.8f}, rr.range(0.45f, 0.7f), false, rr);
    buildBanana({b.x1 - 0.5f, kCurbTop, zf + 0.9f}, 1.2f);
    buildBanana({b.x1 + 0.2f, kCurbTop, zf + 2.0f}, 0.85f);
    // The gravel lot to the east: an SUV, the bins and a dumpster at the back.
    const float gx0 = b.x1 + 0.4f, gx1 = -58.6f;
    visual({gx0, kCurbTop, b.z0 + 1.0f}, {gx1, kCurbTop + 0.012f, -6.5f}, hexColor(0xA59C8C), MAT_DIRT);
    buildCar({(gx0 + gx1) * 0.5f, kCurbTop + 0.012f, -15.5f}, false, hexColor(0xB9BDC1), 1);
    solid({gx0 + 0.6f, kCurbTop, b.z0 + 1.2f}, {gx0 + 2.8f, kCurbTop + 1.25f, b.z0 + 3.0f}, hexColor(0x2F6B45), MAT_METAL);
    visual({gx0 + 0.5f, kCurbTop + 1.25f, b.z0 + 1.1f}, {gx0 + 2.9f, kCurbTop + 1.32f, b.z0 + 3.1f}, hexColor(0x26573A), MAT_METAL);
}

// 825: dusty-pink stucco over a double garage with white doors, metal awnings on the
// windows above, a front gable (#12, #13).
void World::buildGarageHouse(const OsmBuilding& b) {
    const glm::vec4 pink = hexColor(0xC48F86), white = hexColor(0xF2F2EE), metal = hexColor(0xB9BEC3), roof = hexColor(0x5C5F63);
    const float zf = b.z1, H1 = kCurbTop + 2.9f, H2 = kCurbTop + 5.7f, cx = (b.x0 + b.x1) * 0.5f;
    solid({b.x0, kCurbTop, b.z0}, {b.x1, H2, b.z1}, pink, MAT_CONCRETE);
    mesh_.gableRoof({b.x0 - 0.3f, H2, b.z0 - 0.3f}, {b.x1 + 0.3f, H2, b.z1 + 0.3f}, 2.0f, true, roof, pink, MAT_CONCRETE);
    collider({b.x0, H2, b.z0}, {b.x1, H2 + 0.8f, b.z1}, glm::vec3(roof), COL_SOLID);
    visual({b.x0 - 0.05f, H1 - 0.1f, zf}, {b.x1 + 0.05f, H1 + 0.05f, zf + 0.06f}, white, MAT_PAINT);   // band
    for (float x : {cx - 1.45f, cx + 1.45f}) {   // garage doors
        visual({x - 1.25f, kCurbTop, zf}, {x + 1.25f, kCurbTop + 2.3f, zf + 0.05f}, white, MAT_PAINT);
        for (float y = kCurbTop + 0.55f; y < kCurbTop + 2.25f; y += 0.55f)
            visual({x - 1.2f, y, zf + 0.05f}, {x + 1.2f, y + 0.03f, zf + 0.06f}, hexColor(0xD8D8D2), MAT_PAINT);
        // window above with its striped metal awning
        visual({x - 0.8f, H1 + 0.6f, zf}, {x + 0.8f, H1 + 1.9f, zf + 0.04f}, white, MAT_PAINT);
        visual({x - 0.7f, H1 + 0.7f, zf + 0.04f}, {x + 0.7f, H1 + 1.8f, zf + 0.06f}, kGlass, MAT_GLASS);
        for (int k = 0; k < 6; ++k) {
            const float xa = x - 0.95f + 0.317f * float(k);
            mesh_.quad({xa, H1 + 2.2f, zf}, {xa + 0.317f, H1 + 2.2f, zf}, {xa + 0.317f, H1 + 1.7f, zf + 0.7f}, {xa, H1 + 1.7f, zf + 0.7f},
                       k % 2 ? metal : white, MAT_METAL);
        }
    }
    visual({cx - 0.5f, H2 + 0.9f, zf + 0.25f}, {cx + 0.5f, H2 + 1.3f, zf + 0.31f}, white, MAT_PAINT);   // gable vent
    visual({b.x0, kCurbTop, zf}, {b.x1, kCurbTop + 0.012f, -6.5f}, kConcrete, MAT_CONCRETE);          // drive
    doors_.push_back({{b.x1 + 0.5f, kCurbTop, (b.z0 + b.z1) * 0.5f}, "825", false});
}

void World::buildSpanishTownRdEast() {
    Rng rng(4603);
    const float northStrip = -kHalf - 0.6f, southStrip = kHalf + 0.6f;
    // Utility poles and wires down the south strip (#2, #6, #8, #12).
    buildPoleLine(southStrip, {-139.0f, -112.0f, -84.0f, -58.0f, -26.0f, 24.0f, 50.0f, 71.0f},
                  {-112.0f, -58.0f, 24.0f, 71.0f}, true, glm::vec3(0, 0, -1));
    buildSign({50.0f, kCurbTop + 2.3f, southStrip - 0.18f}, {0, 0, -1}, 0.4f, 0.5f, {"OFFICER", "ON", "PATROL"}, hexColor(0x2D4FA0), hexColor(0xF4F4F0));
    // Bins out at the curb.
    auto bin = [&](float x, float z, uint32_t c) {
        solid({x - 0.33f, kCurbTop, z - 0.33f}, {x + 0.33f, kCurbTop + 1.0f, z + 0.33f}, hexColor(c), MAT_PAINT);
        visual({x - 0.36f, kCurbTop + 1.0f, z - 0.36f}, {x + 0.36f, kCurbTop + 1.06f, z + 0.36f}, hexColor(c) * glm::vec4(0.8f, 0.8f, 0.8f, 1.0f), MAT_PAINT);
    };
    for (const glm::vec2& p : {glm::vec2(-66.0f, -5.8f), glm::vec2(-56.0f, -5.8f), glm::vec2(-55.2f, -5.8f), glm::vec2(-83.0f, 5.8f), glm::vec2(-109.5f, 5.8f)})
        bin(p.x, p.y, 0x26282B);
    bin(-121.0f, -7.0f, 0x5A5E62);
    // 759's front parking behind an iron fence, a silver pickup in it, the big oak (#6).
    buildFence({-57.4f, kCurbTop, -7.0f}, {-50.0f, kCurbTop, -7.0f}, 1.0f, FENCE_IRON, hexColor(0x1C1C1E));
    visual({-57.2f, kCurbTop, -19.2f}, {-46.6f, kCurbTop + 0.012f, -7.1f}, hexColor(0x6A6B6E), MAT_ASPHALT);
    buildCar({-53.5f, kCurbTop + 0.012f, -13.0f}, false, hexColor(0xB9BDC1), 1);
    buildLiveOak({-47.5f, kCurbTop, -9.5f}, 1.15f, rng);
    // 801 at N 9th: the white pergola on its Spanish Town Rd side, bananas round the
    // corner garden, a tall palm, and the graffitied utility cabinet (#13, #14).
    const glm::vec4 white = hexColor(0xF2F2EE);
    for (float x : {63.0f, 67.0f}) solid({x - 0.09f, kCurbTop, -7.1f}, {x + 0.09f, kCurbTop + 2.6f, -6.92f}, white, MAT_PAINT);
    visual({62.6f, kCurbTop + 2.6f, -7.12f}, {67.4f, kCurbTop + 2.78f, -6.9f}, white, MAT_PAINT);
    for (float x = 62.8f; x < 67.4f; x += 0.45f) visual({x, kCurbTop + 2.78f, -8.5f}, {x + 0.08f, kCurbTop + 2.92f, -6.8f}, white, MAT_PAINT);
    for (const glm::vec3& bn : {glm::vec3(55.3f, 0, -7.4f), glm::vec3(57.0f, 0, -7.7f), glm::vec3(61.5f, 0, -7.5f), glm::vec3(69.0f, 0, -7.6f)})
        buildBanana({bn.x, kCurbTop, bn.z}, 0.9f + 0.1f * std::fmod(bn.x, 3.0f));
    buildPalm({71.2f, kCurbTop, -7.4f}, 11.5f, 2.6f, 14, 0.42f);
    buildFence({53.8f, kCurbTop, -7.2f}, {56.3f, kCurbTop, -7.2f}, 1.1f, FENCE_IRON, hexColor(0x1C1C1E));
    solid({59.0f, kCurbTop, -7.6f}, {60.1f, kCurbTop + 1.35f, -7.0f}, hexColor(0x6E7276), MAT_METAL);
    for (int k = 0; k < 3; ++k)   // tags
        visual({59.1f + 0.3f * float(k), kCurbTop + 0.4f + 0.2f * float(k % 2), -6.99f}, {59.35f + 0.3f * float(k), kCurbTop + 0.75f + 0.2f * float(k % 2), -6.98f},
               hexColor(k == 1 ? 0x2A2A2A : 0xE8E8E8), MAT_FLAT);
    // 825's maroon sedan at the curb, and 815's along the north side (#11-#13).
    buildCarAcross({47.0f, 0.0f, -(kHalf - 1.15f)}, false, hexColor(0x5A1A24), 0);
    buildCarAcross({30.5f, 0.0f, -(kHalf - 1.15f)}, false, hexColor(0x1E2124), 1);
    // ONE WAY on N 8th's north-east corner (N 8th runs north) (#9).
    buildCornerSign({4.9f, kCurbTop, -7.7f}, {-1, 0, 0}, "", "", false, {0, 0, -1});
    // The signal at N 9th, the road climbing away over I-110 (#14, #15).
    buildTrafficSignal({84.0f, kCurbTop, 5.4f}, 9.5f);
    (void)northStrip;
}

} // namespace catops
