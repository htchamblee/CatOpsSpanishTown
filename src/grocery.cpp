// grocery.cpp - the Capitol Grocery, on the north-east corner of N 7th and Spanish
// Town Rd.
//
// Matched to the first frame of the Spanish Town Rd walk east of N 7th (November
// 2025): a barn-red two-storey with the shop on the ground floor, a recessed balcony
// up top, a green awning over a run of big windows, and a fenced patio of bistro
// tables between the shop front and the sidewalk. The round sign on the corner isn't
// in the photo; it's the shop's name.
//
// The windows are real glass (glassPane: drawn in the blended pass), so the inside can
// be seen from the street: the deli counter down the right, cafe tables on the left,
// an old upright piano, a few short grocery aisles towards the back and a wall of
// coolers across the back wall. The cat can't get in; the awning and the patio are hers.

#include "world.h"
#include "text.h"
#include "world_common.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace catops {

using namespace mapdim;

void World::glassPane(const glm::vec3& mn, const glm::vec3& mx, bool collide) {
    const glm::vec4 tint(0.72f, 0.82f, 0.86f, 0.2f);
    const glm::vec3 c = (mn + mx) * 0.5f, h = (mx - mn) * 0.5f;
    if (h.x <= h.z) {   // pane in a y-z plane
        glass_.quad({c.x, mn.y, mn.z}, {c.x, mn.y, mx.z}, {c.x, mx.y, mx.z}, {c.x, mx.y, mn.z}, tint, MAT_GLASS);
    } else {            // pane in an x-y plane
        glass_.quad({mn.x, mn.y, c.z}, {mx.x, mn.y, c.z}, {mx.x, mx.y, c.z}, {mn.x, mx.y, c.z}, tint, MAT_GLASS);
    }
    if (collide) collider(mn, mx, glm::vec3(tint), COL_SOLID);
}

void World::buildCapitolGrocery(const OsmBuilding& b) {
    (void)b;
    const glm::vec4 red = hexColor(0x9E3B32), white = hexColor(0xF2F0EA), green = hexColor(0x1F5B3E), cream = hexColor(0xE8DCC4),
                    iron = hexColor(0x1C1C1E), roofC = hexColor(0x5E3A33), wood = hexColor(0x7E2E28);
    // The shop stands back from the corner; the patio fills the rest of the footprint.
    const float X0 = -137.3f, X1 = -127.6f, ZB = -30.3f, ZF = -11.5f, T = 0.2f;
    const float FL = kCurbTop + 0.15f, C = kCurbTop + 3.4f, R = kCurbTop + 6.4f;
    const float balX = -132.2f, balD = 1.9f;   // recessed balcony, upstairs front left
    Rng rng(4701);

    // ---- Shell ----
    solid({X0, kCurbTop, ZB}, {X0 + T, R, ZF}, red, MAT_SIDING);                 // west (N 7th)
    solid({X1 - T, kCurbTop, ZB}, {X1, R, ZF}, red, MAT_SIDING);                 // east
    solid({X0, kCurbTop, ZB}, {X1, R, ZB + T}, red, MAT_SIDING);                 // back
    solid({X0 + T, kCurbTop, ZB + T}, {X1 - T, FL, ZF}, hexColor(0x6B5A4A), MAT_WOOD);   // shop floor
    solid({X0, C - 0.15f, ZB}, {X1, C, ZF}, cream, MAT_PAINT);                    // ceiling / upstairs floor
    solid({X0, C, ZB}, {X1, R, ZF - balD}, red, MAT_SIDING);                      // upstairs
    solid({balX, C, ZF - balD}, {X1, R, ZF}, red, MAT_SIDING);
    for (float x : {X0, X1 - 0.12f})                                              // white corner boards
        visual({x - 0.02f, kCurbTop, ZF - 0.02f}, {x + 0.14f, R, ZF + 0.02f}, white, MAT_PAINT);
    visual({X0 - 0.03f, C - 0.25f, ZF - 0.03f}, {X1 + 0.03f, C, ZF + 0.03f}, red, MAT_SIDING);   // belt under the upstairs
    mesh_.hipRoof({X0 - 0.75f, R, ZB - 0.75f}, {X1 + 0.75f, R, ZF + 0.75f}, 2.2f, roofC);
    mesh_.gableRoof({X0 - 0.2f, R + 0.9f, ZF - 2.0f}, {X0 + 3.2f, R + 0.9f, ZF + 0.6f}, 1.2f, true, roofC, red, MAT_SIDING);   // the little front gable
    collider({X0, R, ZB}, {X1, R + 1.0f, ZF}, glm::vec3(roofC), COL_SOLID);
    collider({X0 + 1.2f, R + 1.0f, ZB + 1.2f}, {X1 - 1.2f, R + 2.0f, ZF - 1.2f}, glm::vec3(roofC), COL_SOLID);
    visual({X0 - 0.75f, R - 0.12f, ZB - 0.75f}, {X1 + 0.75f, R, ZF + 0.75f}, white, MAT_PAINT);   // fascia / soffit

    // Upstairs windows (white, four over four) and the balcony.
    auto upWindow = [&](glm::vec3 c, glm::vec3 n, glm::vec3 along) {   // c on the wall face, n outward
        const glm::vec3 a = along * 0.55f, u(0, 0.85f, 0), o = n * 0.04f;
        visual(glm::min(c - a - u, c + a + u + o), glm::max(c - a - u, c + a + u + o), white, MAT_PAINT);
        const glm::vec3 a2 = along * 0.45f, u2(0, 0.75f, 0), o2 = n * 0.06f;
        visual(glm::min(c - a2 - u2 + o * 0.5f, c + a2 + u2 + o2), glm::max(c - a2 - u2 + o * 0.5f, c + a2 + u2 + o2), kGlass, MAT_GLASS);
        visual(glm::min(c - a2 + o2, c + a2 + o2 * 1.2f + glm::vec3(0, 0.04f, 0)), glm::max(c - a2 + o2, c + a2 + o2 * 1.2f + glm::vec3(0, 0.04f, 0)),
               white, MAT_PAINT);
    };
    const float wy = C + 1.55f;
    upWindow({-130.9f, wy, ZF}, {0, 0, 1}, {1, 0, 0});
    upWindow({-128.9f, wy, ZF}, {0, 0, 1}, {1, 0, 0});
    for (float z : {-14.5f, -19.0f, -23.5f, -28.0f}) {
        upWindow({X0, wy, z}, {-1, 0, 0}, {0, 0, 1});
        upWindow({X1, wy, z}, {1, 0, 0}, {0, 0, 1});
    }
    {   // balcony: door and a window with an AC unit behind, red baluster rail in front
        const float zb = ZF - balD;
        visual({X0 + 1.0f, C, zb}, {X0 + 2.0f, C + 2.2f, zb + 0.05f}, white, MAT_PAINT);
        visual({X0 + 1.1f, C, zb + 0.05f}, {X0 + 1.9f, C + 2.1f, zb + 0.07f}, hexColor(0x5A2420), MAT_WOOD);
        upWindow({X0 + 3.6f, wy, zb}, {0, 0, 1}, {1, 0, 0});
        solid({X0 + 3.2f, C + 0.75f, zb}, {X0 + 4.0f, C + 1.2f, zb + 0.5f}, hexColor(0xE6E6E2), MAT_METAL);   // window AC
        collider({X0, C, ZF - 0.16f}, {balX, C + 0.95f, ZF - 0.04f}, glm::vec3(red), COL_SOLID | COL_NO_CAMERA);
        visual({X0, C + 0.9f, ZF - 0.18f}, {balX, C + 0.98f, ZF - 0.02f}, red, MAT_WOOD);
        visual({X0, C, ZF - 0.18f}, {balX, C + 0.1f, ZF - 0.02f}, red, MAT_WOOD);
        for (float x = X0 + 0.1f; x < balX - 0.05f; x += 0.16f) visual({x, C + 0.1f, ZF - 0.12f}, {x + 0.07f, C + 0.9f, ZF - 0.08f}, red, MAT_WOOD);
        for (float x : {X0 + 0.02f, balX - 0.24f}) solid({x, C, ZF - 0.24f}, {x + 0.22f, R, ZF}, red, MAT_SIDING);   // posts
    }

    // ---- Shop front: kick panels, big display windows, transoms, the door ----
    const float kick = kCurbTop + 0.7f, rail0 = kCurbTop + 2.25f, rail1 = kCurbTop + 2.4f, head = kCurbTop + 3.05f;
    const float doorX0 = -131.6f, doorX1 = -130.2f, zg = ZF - 0.1f;
    std::vector<float> mull = {X0 + T, -135.27f, -133.43f, doorX0, doorX1, -129.0f, X1 - T};
    for (float x : mull) solid({x - 0.06f, kCurbTop, ZF - 0.16f}, {x + 0.06f, C - 0.15f, ZF}, white, MAT_PAINT);
    solid({X0 + T, head, ZF - 0.16f}, {X1 - T, C - 0.15f, ZF}, white, MAT_PAINT);   // header
    for (size_t i = 0; i + 1 < mull.size(); ++i) {
        const float a = mull[i] + 0.06f, c = mull[i + 1] - 0.06f;
        if (mull[i] == doorX0) {   // the door: glass in a green frame, OPEN on the transom
            visual({a, kCurbTop, ZF - 0.14f}, {a + 0.09f, rail0, ZF - 0.02f}, green, MAT_PAINT);
            visual({c - 0.09f, kCurbTop, ZF - 0.14f}, {c, rail0, ZF - 0.02f}, green, MAT_PAINT);
            visual({a, kCurbTop, ZF - 0.14f}, {c, kCurbTop + 0.3f, ZF - 0.02f}, green, MAT_PAINT);
            visual({a + 0.5f, kCurbTop + 1.0f, ZF - 0.03f}, {a + 0.53f, kCurbTop + 1.4f, ZF}, hexColor(0xC9A54A), MAT_METAL);   // handle
            glassPane({a + 0.09f, kCurbTop + 0.3f, zg - 0.01f}, {c - 0.09f, rail0, zg + 0.01f});
            doors_.push_back({{(a + c) * 0.5f, kCurbTop, ZF + 0.6f}, "CAPITOL GROCERY", false});
        } else {
            solid({a, kCurbTop, ZF - 0.14f}, {c, kick, ZF - 0.02f}, red, MAT_SIDING);
            visual({a, kick - 0.06f, ZF - 0.14f}, {c, kick, ZF}, white, MAT_PAINT);
            glassPane({a, kick, zg - 0.01f}, {c, rail0, zg + 0.01f});
        }
        visual({a, rail0, ZF - 0.14f}, {c, rail1, ZF}, white, MAT_PAINT);
        glassPane({a, rail1, zg - 0.01f}, {c, head, zg + 0.01f});
    }
    {   // neon OPEN hanging inside the left window, a menu card taped up by the door
        const float px = 0.035f;
        const glm::vec3 o(-136.6f, kCurbTop + 1.95f, ZF - 0.4f);
        visual(o + glm::vec3(-0.06f, -0.06f - 7.0f * px, -0.02f), o + glm::vec3(textWidth("OPEN", px) + 0.04f, 0.06f, 0.0f), hexColor(0x1A1A1A), MAT_FLAT);
        detailText(o, {1, 0, 0}, -UP, px, "OPEN", hexColor(0xFF4A3A), MAT_UNLIT);
        visual({doorX1 + 0.15f, kCurbTop + 1.2f, ZF - 0.2f}, {doorX1 + 0.45f, kCurbTop + 1.6f, ZF - 0.19f}, white, MAT_FLAT);
    }
    // The green awning, a ledge the cat can nap on.
    {
        const float y0 = kCurbTop + 2.5f, y1 = kCurbTop + 2.05f, out = 1.5f;
        mesh_.quad({X0 - 0.1f, y0, ZF}, {X1 + 0.1f, y0, ZF}, {X1 + 0.1f, y1, ZF + out}, {X0 - 0.1f, y1, ZF + out}, green, MAT_FLAT);
        mesh_.quad({X0 - 0.1f, y1, ZF + out}, {X1 + 0.1f, y1, ZF + out}, {X1 + 0.1f, y1 - 0.28f, ZF + out}, {X0 - 0.1f, y1 - 0.28f, ZF + out}, green, MAT_FLAT);
        for (float x : {X0 - 0.1f, X1 + 0.1f})
            mesh_.quad({x, y0, ZF}, {x, y1, ZF + out}, {x, y1 - 0.28f, ZF + out}, {x, y0 - 0.1f, ZF}, green, MAT_FLAT);
        for (int s = 0; s < 3; ++s) {   // stepped strips that follow the slope
            const float za = ZF + out * s / 3.0f, zc = ZF + out * (s + 1) / 3.0f;
            const float top = y0 + (y1 - y0) * (s + 1) / 3.0f;
            collider({X0, top - 0.25f, za}, {X1, top, zc}, glm::vec3(green), COL_SOLID);
        }
    }

    // ---- Patio: pavers, an iron fence with its gate at the door, bistro sets ----
    const float PZ = -6.95f;
    visual({X0, kCurbTop, ZF}, {X1, kCurbTop + 0.012f, PZ}, hexColor(0xB8B2A6), MAT_CONCRETE);
    for (float x = X0 + 0.6f; x < X1; x += 0.6f) visual({x, kCurbTop + 0.012f, ZF}, {x + 0.02f, kCurbTop + 0.014f, PZ}, hexColor(0x9C978C), MAT_FLAT);
    for (float z = ZF + 0.6f; z < PZ; z += 0.6f) visual({X0, kCurbTop + 0.012f, z}, {X1, kCurbTop + 0.014f, z + 0.02f}, hexColor(0x9C978C), MAT_FLAT);
    buildFence({X0 + 0.05f, kCurbTop, PZ}, {doorX0 - 0.2f, kCurbTop, PZ}, 1.0f, FENCE_IRON, iron);
    buildFence({doorX1 + 0.2f, kCurbTop, PZ}, {X1, kCurbTop, PZ}, 1.0f, FENCE_IRON, iron);
    buildFence({X0 + 0.05f, kCurbTop, PZ}, {X0 + 0.05f, kCurbTop, ZF + 0.3f}, 1.0f, FENCE_IRON, iron);
    for (float x : {doorX0 - 0.2f, doorX1 + 0.2f}) solid({x - 0.06f, kCurbTop, PZ - 0.06f}, {x + 0.06f, kCurbTop + 1.25f, PZ + 0.06f}, iron, MAT_METAL);
    auto chair = [&](glm::vec3 p, glm::vec3 toward, const glm::vec4& col, float seatH) {
        glm::vec3 f = toward - p; f.y = 0.0f; f = glm::normalize(f);
        const glm::vec3 s(-f.z, 0, f.x), y0(0, seatH, 0);
        for (float a : {-1.0f, 1.0f})
            for (float bb : {-1.0f, 1.0f}) beam(p + f * (0.19f * a) + s * (0.19f * bb), p + f * (0.19f * a) + s * (0.19f * bb) + y0, 0.018f, col, MAT_METAL);
        const glm::vec3 c = p + y0;
        mesh_.quad(c - f * 0.21f - s * 0.21f, c - f * 0.21f + s * 0.21f, c + f * 0.21f + s * 0.21f, c + f * 0.21f - s * 0.21f, col, MAT_METAL);
        const glm::vec3 bk = p - f * 0.21f;
        mesh_.quad(bk + y0 - s * 0.21f, bk + y0 + s * 0.21f, bk + y0 + s * 0.2f + glm::vec3(0, 0.45f, 0) - f * 0.05f,
                   bk + y0 - s * 0.2f + glm::vec3(0, 0.45f, 0) - f * 0.05f, col, MAT_METAL);
    };
    auto table = [&](glm::vec3 p, const glm::vec4& top, const glm::vec4& leg, int chairs, float r) {
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), p), 0.04f, 0.04f, 0.72f, leg, MAT_METAL, 6);
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), p), 0.25f, 0.2f, 0.03f, leg, MAT_METAL, 10);
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), p + glm::vec3(0, 0.72f, 0)), r, r, 0.04f, top, MAT_PAINT, 14);
        collider(p - glm::vec3(r * 0.7f, 0, r * 0.7f), p + glm::vec3(r * 0.7f, 0.76f, r * 0.7f), glm::vec3(top), COL_SOLID);
        const float a0 = rng.range(0.0f, 6.28f);
        for (int k = 0; k < chairs; ++k) {
            const float a = a0 + 6.2832f * float(k) / float(chairs);
            chair(p + glm::vec3(std::cos(a), 0, std::sin(a)) * (r + 0.32f), p, leg, 0.46f);
        }
    };
    const float py = kCurbTop + 0.012f;
    table({-135.9f, py, -9.4f}, iron, iron, 3, 0.36f);
    table({-133.7f, py, -8.3f}, iron, iron, 2, 0.36f);
    table({-133.9f, py, -10.4f}, iron, iron, 2, 0.36f);
    table({-128.7f, py, -9.2f}, iron, iron, 3, 0.36f);
    {   // teal umbrella over the right-hand table
        const glm::vec3 p(-128.7f, py, -9.2f);
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), p + glm::vec3(0, 0.76f, 0)), 0.025f, 0.025f, 1.6f, white, MAT_METAL, 6);
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), p + glm::vec3(0, 2.0f, 0)), 1.35f, 0.06f, 0.4f, hexColor(0x2E8A8A), MAT_FLAT, 12);
    }
    for (const glm::vec3& q : {glm::vec3(-128.0f, 0, -11.0f), glm::vec3(-128.5f, 0, -10.8f), glm::vec3(-127.95f, 0, -10.4f)})   // pumpkins by the door
        mesh_.ellipsoid(glm::translate(glm::mat4(1.0f), glm::vec3(q.x, kCurbTop + 0.14f, q.z)), {0.2f, 0.15f, 0.2f}, hexColor(0xE0782A), MAT_PAINT, 8, 5);
    solid({-129.0f, kCurbTop, -11.4f}, {-128.6f + 0.2f, kCurbTop + 0.45f, -10.85f}, hexColor(0xCBB46A), MAT_DIRT);   // hay bale

    // ---- The sign: a big double-sided disc on a post at the patio corner ----
    {
        const float s = 0.70711f;
        const glm::vec3 n(s, 0, s), base(-136.75f, kCurbTop, -7.45f), c = base + glm::vec3(0, 3.95f, 0);
        mesh_.cylinder(glm::translate(glm::mat4(1.0f), base), 0.09f, 0.08f, 2.95f, iron, MAT_METAL, 8);
        collider(base - glm::vec3(0.09f, 0, 0.09f), base + glm::vec3(0.09f, 2.95f, 0.09f), glm::vec3(iron), COL_SOLID);
        mesh_.cylinder(frameAlong(c - n * 0.05f, c + n * 0.05f, nullptr), 1.22f, 1.22f, 0.1f, white, MAT_PAINT, 28);
        mesh_.cylinder(frameAlong(c - n * 0.07f, c + n * 0.07f, nullptr), 1.1f, 1.1f, 0.14f, green, MAT_PAINT, 28);
        for (int side = 0; side < 2; ++side) {
            const glm::vec3 nn = side == 0 ? n : -n, right = side == 0 ? glm::vec3(s, 0, -s) : glm::vec3(-s, 0, s);
            const glm::vec3 face = c + nn * 0.075f;
            const float px1 = 0.034f, w1 = textWidth("CAPITOL", px1) - px1, px2 = 0.034f, w2 = textWidth("GROCERY", px2) - px2;
            detailText(face - right * (w1 * 0.5f) + UP * (0.15f + 7.0f * px1), right, -UP, px1, "CAPITOL", hexColor(0xF4EBD0), MAT_UNLIT);
            detailText(face - right * (w2 * 0.5f) - UP * 0.15f, right, -UP, px2, "GROCERY", hexColor(0xF4EBD0), MAT_UNLIT);
            // a little white Capitol tower between the words
            const glm::vec3 m = face + nn * 0.002f;
            mesh_.quad(m - right * 0.07f - UP * 0.08f, m + right * 0.07f - UP * 0.08f, m + right * 0.07f + UP * 0.1f, m - right * 0.07f + UP * 0.1f, white, MAT_UNLIT);
            mesh_.quad(m - right * 0.2f - UP * 0.13f, m + right * 0.2f - UP * 0.13f, m + right * 0.2f - UP * 0.08f, m - right * 0.2f - UP * 0.08f, white, MAT_UNLIT);
            mesh_.quad(m - right * 0.035f + UP * 0.1f, m + right * 0.035f + UP * 0.1f, m + UP * 0.17f, m + UP * 0.17f, white, MAT_UNLIT);
            // red ring of stars round the rim
            for (int k = 0; k < 16; ++k) {
                const float a = 6.2832f * float(k) / 16.0f;
                const glm::vec3 p = m + (right * std::cos(a) + UP * std::sin(a)) * 0.95f;
                if (std::fabs(std::sin(a)) > 0.62f) continue;   // keep clear of the words
                mesh_.quad(p - right * 0.03f - UP * 0.03f, p + right * 0.03f - UP * 0.03f, p + right * 0.03f + UP * 0.03f, p - right * 0.03f + UP * 0.03f,
                           hexColor(0xD0392B), MAT_UNLIT);
            }
        }
    }

    // ---- Inside ----
    const float x0 = X0 + T, x1 = X1 - T, zb = ZB + T, zf = ZF - 0.16f;
    for (float z = zb; z < zf; z += 0.5f)   // black-and-white floor tiles
        for (float x = x0; x < x1; x += 0.5f) {
            const bool dark = (int(std::floor((x - x0) / 0.5f)) + int(std::floor((z - zb) / 0.5f))) % 2 == 0;
            mesh_.groundRect(x, z, std::min(x + 0.5f, x1), std::min(z + 0.5f, zf), FL + 0.003f, dark ? hexColor(0x2B2B2E) : hexColor(0xE9E6DE), MAT_PAINT);
        }
    visual({x0, FL, zb}, {x0 + 0.02f, C - 0.15f, zf}, cream, MAT_PAINT);   // inside walls
    visual({x1 - 0.02f, FL, zb}, {x1, C - 0.15f, zf}, cream, MAT_PAINT);
    for (float z = zf - 1.5f; z > zb + 1.0f; z -= 3.0f)                      // ceiling lights
        for (float x : {-135.0f, -131.4f})
            visual({x - 0.5f, C - 0.19f, z - 0.25f}, {x + 0.5f, C - 0.15f, z + 0.25f}, hexColor(0xFFF2D0), MAT_GLOW);

    // Deli counter down the right (east) side: a glass case of meats and cheeses facing
    // the room, the back counter with the slicer and coffee, a chalk menu above.
    {
        const float cx0 = -130.0f, cx1 = -129.1f, cz0 = -20.2f, cz1 = -13.4f, top = FL + 0.95f;
        visual({cx0, FL, cz0}, {cx1, top, cz1}, white, MAT_PAINT);
        visual({cx0 - 0.02f, FL, cz0}, {cx0, FL + 0.25f, cz1}, red, MAT_PAINT);   // kick
        visual({cx0 - 0.02f, FL + 0.55f, cz0}, {cx0, FL + 0.6f, cz1}, green, MAT_PAINT);
        const uint32_t food[] = {0xD98C8C, 0xC9575A, 0xEAD27A, 0xF2E2A8, 0x7FAF5A, 0xB5733F, 0xE8A07A};
        for (float z = cz0 + 0.3f; z < cz1 - 0.3f; z += 0.45f)
            visual({cx0 + 0.15f, top, z - 0.18f}, {cx0 + 0.6f, top + 0.08f, z + 0.18f}, hexColor(food[size_t(rng.irange(0, 6))]), MAT_PAINT);
        glassPane({cx0 - 0.01f, top, cz0}, {cx0 + 0.01f, top + 0.42f, cz1}, false);   // case front
        glass_.quad({cx0, top + 0.42f, cz0}, {cx0, top + 0.42f, cz1}, {cx1 - 0.2f, top + 0.42f, cz1}, {cx1 - 0.2f, top + 0.42f, cz0},
                    glm::vec4(0.72f, 0.82f, 0.86f, 0.2f), MAT_GLASS);
        for (float z : {cz0, cz1}) visual({cx0, top, z - 0.03f}, {cx1, top + 0.44f, z + 0.03f}, white, MAT_METAL);
        const float bx0 = x1 - 0.65f;   // back counter
        visual({bx0, FL, cz0 - 1.0f}, {x1, FL + 0.9f, cz1}, hexColor(0x8A6A4A), MAT_WOOD);
        mesh_.cylinder(frameAlong({bx0 + 0.3f, FL + 1.12f, -17.0f}, {bx0 + 0.3f, FL + 1.12f, -16.98f}, nullptr), 0.17f, 0.17f, 0.04f, hexColor(0xC8CCD0), MAT_METAL, 14);
        visual({bx0 + 0.15f, FL + 0.9f, -17.2f}, {bx0 + 0.5f, FL + 1.0f, -16.7f}, hexColor(0xC8CCD0), MAT_METAL);      // slicer
        visual({bx0 + 0.1f, FL + 0.9f, -19.4f}, {bx0 + 0.55f, FL + 1.5f, -18.9f}, hexColor(0x1F1F21), MAT_METAL);      // coffee machine
        visual({cx0 + 0.15f, top, cz1 + 0.05f}, {cx0 + 0.55f, top + 0.3f, cz1 + 0.45f}, hexColor(0x2A2C30), MAT_PAINT);  // register
        visual({cx0, FL, cz1}, {cx1, top, cz1 + 0.6f}, white, MAT_PAINT);
        // menu board
        visual({x1 - 0.03f, FL + 1.65f, -19.6f}, {x1, FL + 2.75f, -14.2f}, hexColor(0x1E2B24), MAT_FLAT);
        const char* lines[] = {"DELI", "PO-BOYS", "MUFFULETTA", "SANDWICHES", "SALADS", "COFFEE"};
        float y = FL + 2.62f;
        for (int i = 0; i < 6; ++i) {
            const float px = i == 0 ? 0.03f : 0.018f;
            detailText({x1 - 0.035f, y, -19.3f}, {0, 0, 1}, -UP, px, lines[i], i == 0 ? hexColor(0xF2C230) : hexColor(0xEFEFEA), MAT_UNLIT);
            y -= 7.0f * px + 0.07f;
        }
    }

    // Cafe tables on the left (west) side, and the old upright piano against the wall.
    const glm::vec4 oak = hexColor(0x9A6E44), dark = hexColor(0x3A2A20);
    for (const glm::vec2& t : {glm::vec2(-136.0f, -13.3f), glm::vec2(-133.9f, -13.5f), glm::vec2(-136.0f, -15.9f), glm::vec2(-133.9f, -16.2f)})
        table({t.x, FL, t.y}, oak, dark, 2, 0.33f);
    {
        const float px0 = x0, px1 = x0 + 0.62f, pz0 = -20.3f, pz1 = -18.75f;
        const glm::vec4 walnut = hexColor(0x3A2418);
        visual({px0, FL, pz0}, {px1, FL + 1.32f, pz1}, walnut, MAT_PAINT);
        visual({px1, FL + 0.66f, pz0 + 0.06f}, {px1 + 0.26f, FL + 0.72f, pz1 - 0.06f}, walnut, MAT_PAINT);    // key bed
        visual({px1, FL + 0.72f, pz0 + 0.1f}, {px1 + 0.22f, FL + 0.75f, pz1 - 0.1f}, hexColor(0xF4F1E6), MAT_PAINT);   // white keys
        for (float z = pz0 + 0.14f; z < pz1 - 0.12f; z += 0.165f)                                              // black keys
            if (int((z - pz0) / 0.165f) % 7 != 2 && int((z - pz0) / 0.165f) % 7 != 6)
                visual({px1, FL + 0.75f, z}, {px1 + 0.13f, FL + 0.78f, z + 0.08f}, hexColor(0x141414), MAT_PAINT);
        visual({px1 - 0.02f, FL + 0.9f, pz0 + 0.1f}, {px1 + 0.02f, FL + 1.25f, pz1 - 0.1f}, hexColor(0x4A2E1E), MAT_PAINT);   // fallboard
        visual({px0, FL + 1.32f, pz0 - 0.02f}, {px1 + 0.04f, FL + 1.36f, pz1 + 0.02f}, walnut, MAT_PAINT);
        visual({px1 + 0.45f, FL + 0.48f, pz0 + 0.35f}, {px1 + 0.8f, FL + 0.52f, pz1 - 0.35f}, walnut, MAT_PAINT);   // bench
        for (float z : {pz0 + 0.38f, pz1 - 0.42f}) visual({px1 + 0.47f, FL, z}, {px1 + 0.52f, FL + 0.48f, z + 0.04f}, walnut, MAT_PAINT);
        visual({px0 + 0.1f, FL + 1.36f, pz0 + 0.3f}, {px0 + 0.3f, FL + 1.6f, pz0 + 0.5f}, hexColor(0x4C7A3A), MAT_LEAVES);   // a plant on top
    }

    // A few short grocery aisles towards the back.
    const uint32_t goods[] = {0xC0392B, 0xE67E22, 0xF1C40F, 0x27AE60, 0x2980B9, 0x8E44AD, 0xECF0F1, 0xD35400, 0x16A085, 0x7F5539};
    for (float ax : {-135.5f, -133.3f, -131.1f}) {
        const float az0 = -27.6f, az1 = -21.6f, hw = 0.35f;
        visual({ax - hw, FL, az0}, {ax + hw, FL + 0.15f, az1}, hexColor(0xD0D2D4), MAT_METAL);
        visual({ax - 0.04f, FL, az0}, {ax + 0.04f, FL + 1.65f, az1}, hexColor(0xD0D2D4), MAT_METAL);
        for (int sh = 0; sh < 4; ++sh) {
            const float y = FL + 0.15f + 0.38f * float(sh);
            visual({ax - hw, y + 0.34f, az0}, {ax + hw, y + 0.37f, az1}, hexColor(0xC4C6C8), MAT_METAL);
            for (float sg : {-1.0f, 1.0f})
                for (float z = az0 + 0.05f; z < az1 - 0.2f;) {
                    const float wz = rng.range(0.18f, 0.42f), hh = rng.range(0.16f, 0.32f);
                    if (rng.chance(0.9f)) {
                        const float xa = ax + sg * 0.06f, xb = ax + sg * (hw - 0.02f);
                        visual({std::min(xa, xb), y, z}, {std::max(xa, xb), y + hh, z + wz - 0.03f}, hexColor(goods[size_t(rng.irange(0, 9))]), MAT_PAINT);
                    }
                    z += wz;
                }
        }
        visual({ax - hw, FL, az1}, {ax + hw, FL + 1.65f, az1 + 0.04f}, red, MAT_PAINT);   // end cap
    }

    // The wall of coolers across the back: lit cases of drinks and milk behind glass doors.
    {
        const float fz0 = zb, fz1 = zb + 0.8f, y0 = FL, y1 = FL + 2.25f;
        visual({x0, y0, fz0}, {x1, y0 + 0.2f, fz1}, hexColor(0x2A2C2F), MAT_METAL);
        visual({x0, y1 - 0.05f, fz0}, {x1, y1 + 0.35f, fz1}, hexColor(0x2A2C2F), MAT_METAL);
        visual({x0, y0, fz0}, {x1, y1, fz0 + 0.04f}, hexColor(0xEAF4FF), MAT_UNLIT);   // lit back
        const uint32_t drinks[] = {0xC0392B, 0x2E86C1, 0xF4F6F7, 0x28B463, 0xF39C12, 0x1B2631, 0xE74C3C, 0xF7DC6F};
        for (int sh = 0; sh < 5; ++sh) {
            const float y = y0 + 0.25f + 0.38f * float(sh);
            visual({x0, y - 0.02f, fz0}, {x1, y, fz1 - 0.1f}, hexColor(0xB8BCC0), MAT_METAL);
            for (float x = x0 + 0.05f; x < x1 - 0.1f; x += 0.11f)
                if (rng.chance(0.85f))
                    visual({x, y, fz0 + 0.15f}, {x + 0.08f, y + (sh == 0 ? 0.26f : 0.22f), fz0 + 0.5f}, hexColor(drinks[size_t(rng.irange(0, 7))]), MAT_PAINT);
        }
        for (float x = x0; x <= x1 + 0.01f; x += (x1 - x0) / 12.0f) {
            visual({x - 0.04f, y0 + 0.2f, fz1 - 0.05f}, {x + 0.04f, y1, fz1}, hexColor(0x3A3D40), MAT_METAL);   // door frames
            visual({x + 0.08f, y0 + 0.9f, fz1}, {x + 0.11f, y0 + 1.6f, fz1 + 0.04f}, hexColor(0xC8CCD0), MAT_METAL);   // handles
        }
        glass_.quad({x0, y0 + 0.2f, fz1 - 0.02f}, {x1, y0 + 0.2f, fz1 - 0.02f}, {x1, y1, fz1 - 0.02f}, {x0, y1, fz1 - 0.02f},
                    glm::vec4(0.8f, 0.9f, 0.95f, 0.18f), MAT_GLASS);
        const float px = 0.03f, tw = textWidth("COLD DRINKS  DAIRY", px) - px;
        detailText({(x0 + x1) * 0.5f - tw * 0.5f, y1 + 0.28f, fz1 + 0.01f}, {1, 0, 0}, -UP, px, "COLD DRINKS  DAIRY", hexColor(0xEFEFEA), MAT_UNLIT);
    }

    // ---- Round the side: stairs up the east wall to the flat upstairs, the bins ----
    {
        const int steps = 18;
        const float sx0 = X1 + 0.05f, sx1 = X1 + 1.05f, zBot = -16.5f, zTop = -22.5f, rise = (C - kCurbTop) / float(steps), run = (zBot - zTop) / float(steps);
        for (int i = 0; i < steps; ++i) {
            const float y = kCurbTop + rise * float(i + 1), z1 = zBot - run * float(i), z0 = z1 - run;
            collider({sx0, kCurbTop, z0}, {sx1, y, z1}, glm::vec3(wood), COL_SOLID);
            visual({sx0, y - 0.05f, z0}, {sx1, y, z1}, wood, MAT_WOOD);
        }
        solid({sx0, C - 0.15f, zTop - 1.6f}, {sx1, C, zTop}, wood, MAT_WOOD);   // landing
        for (float z : {zTop - 1.6f, zTop, zBot}) {
            const float y = z == zBot ? kCurbTop : C;
            beam({sx1, kCurbTop, z}, {sx1, y + 0.95f, z}, 0.05f, wood, MAT_WOOD);
        }
        beam({sx1, kCurbTop + 0.95f, zBot}, {sx1, C + 0.95f, zTop}, 0.04f, wood, MAT_WOOD);
        beam({sx1, C + 0.95f, zTop}, {sx1, C + 0.95f, zTop - 1.6f}, 0.04f, wood, MAT_WOOD);
        visual({X1, C, zTop - 1.4f}, {X1 + 0.05f, C + 2.1f, zTop - 0.4f}, hexColor(0x5A2420), MAT_WOOD);   // upstairs door
        doors_.push_back({{sx0 + 0.5f, C, zTop - 0.8f}, "CAPITOL GROCERY UPSTAIRS", false});
        visual({X1, kCurbTop, -25.6f}, {X1 + 0.05f, kCurbTop + 2.1f, -24.6f}, hexColor(0x5A2420), MAT_WOOD);   // back door
    }
    for (float z : {-27.0f, -27.8f, -28.6f}) {
        solid({X1 + 0.3f, kCurbTop, z - 0.33f}, {X1 + 0.96f, kCurbTop + 1.0f, z + 0.33f}, hexColor(0x26282B), MAT_PAINT);
        visual({X1 + 0.27f, kCurbTop + 1.0f, z - 0.36f}, {X1 + 0.99f, kCurbTop + 1.06f, z + 0.36f}, hexColor(0x1C1D1F), MAT_PAINT);
    }
    visual({X1, kCurbTop, ZB}, {-123.3f, kCurbTop + 0.012f, PZ}, hexColor(0xA59C8C), MAT_DIRT);   // the gravel side drive
}

} // namespace catops
