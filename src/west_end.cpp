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
    buildPoleLine(northStrip, {-341.0f, -313.0f, -286.0f, -264.0f, -236.0f, -207.0f, -178.0f, -153.0f}, {}, true);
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

} // namespace catops
