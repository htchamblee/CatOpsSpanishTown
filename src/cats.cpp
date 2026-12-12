// cats.cpp - neighbourhood cats: wander, loaf, groom, nap, greet, watch, hiss, swat, flee, eat.
#include "cats.h"
#include "npc.h"
#include "people.h"
#include "world.h"

#include <algorithm>
#include <cmath>
#include <queue>

namespace catops {

namespace {
const float PI = 3.14159265f;
const float kSwatDuration = 0.32f;    // same timing as the kitten's swat (Player::kSwatDuration)
const float kStepUp = 0.22f;          // same step height as the kitten
const float kWalk = 0.8f, kTrot = 1.7f, kRun = 3.7f;
const float kSmell = 100.0f;          // how far a hungry cat smells a kibble pile (m)
const float kEatTime = 9.0f;          // seconds for a cat to finish a pile

float frand(uint32_t& s) {            // xorshift32 -> [0, 1)
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return float(s >> 8) / 16777216.0f;
}
float frange(uint32_t& s, float a, float b) { return a + (b - a) * frand(s); }
float approachAngle(float a, float target, float maxStep) {
    float d = std::remainder(target - a, 2.0f * PI);
    if (std::fabs(d) <= maxStep) return target;
    return a + (d > 0 ? maxStep : -maxStep);
}
float expApproach(float v, float target, float rate, float dt) { return v + (target - v) * (1.0f - std::exp(-rate * dt)); }
glm::vec2 rotate2(glm::vec2 v, float a) { return {v.x * std::cos(a) - v.y * std::sin(a), v.x * std::sin(a) + v.y * std::cos(a)}; }

struct CatSpec {
    const char* name;
    CatTemper temper;
    float x, z, roam, scale;
    uint32_t fur, belly, eyes;
};
// Homes around Spanish Town and the Capitol grounds (game metres, +x east, +z south).
const CatSpec kCats[] = {
    {"PRALINE", CatTemper::Friendly, 7.5f, 24.0f, 12.0f, 1.15f, 0xE8D2A6, 0xF6EEDC, 0x5FA8D8},          // cream, N 8th by the spawn
    {"BOUDREAUX", CatTemper::Territorial, -50.0f, 110.0f, 14.0f, 1.38f, 0x7D7F84, 0xC9C6BE, 0xD8B23A},  // grey tabby tom, Bungalow Ln
    {"MARIE LAVEAU", CatTemper::Skittish, -168.0f, 160.0f, 12.0f, 1.2f, 0x1A1A1C, 0x232325, 0xE0C020}, // black, Seventh Street Park
    {"BEIGNET", CatTemper::Friendly, -132.0f, 100.0f, 12.0f, 1.1f, 0xF1EEE8, 0xFBF9F4, 0x6BB0E0},      // white, N 7th
    {"SAZERAC", CatTemper::Skittish, -90.0f, 150.0f, 14.0f, 1.2f, 0x6B4A2E, 0xC7A57E, 0x9CC040},       // brown tabby, Lucilla Ln
    {"CHOUPI", CatTemper::Friendly, -470.0f, -130.0f, 18.0f, 1.15f, 0x4A2F1F, 0xD08A45, 0xE0A030},      // tortie, Capitol garden
    {"HUEY", CatTemper::Territorial, -505.0f, -100.0f, 10.0f, 1.32f, 0x161618, 0xF2F0EA, 0x9CD050},     // tuxedo, by the memorial
    {"GRIS-GRIS", CatTemper::Skittish, -160.0f, -300.0f, 16.0f, 1.25f, 0x8E9198, 0xBFC2C8, 0xE8A020},  // grey, Veterans park
    {"SATSUMA", CatTemper::Friendly, 9.5f, 175.0f, 12.0f, 1.2f, 0xD9772A, 0xF3D6A8, 0xD8C040},         // orange tabby, lower N 8th
    {"THIBODEAUX", CatTemper::Territorial, 69.5f, 60.0f, 14.0f, 1.4f, 0x4B3A2C, 0x8C7560, 0xC8A030},   // big brown tom, N 9th
    {"LAGNIAPPE", CatTemper::Friendly, -300.0f, 95.0f, 14.0f, 1.12f, 0xC0662A, 0xF7F2EA, 0x7CB848},    // calico, University Walk
    {"ZYDECO", CatTemper::Skittish, -247.0f, 45.0f, 14.0f, 1.18f, 0x1C1C1E, 0xF4F2EE, 0xB8D040},       // black-and-white, N 6th
    {"MIRLITON", CatTemper::Skittish, -343.0f, 180.0f, 14.0f, 1.15f, 0xA9ADA6, 0xD6D8D0, 0x8CC8A0},    // pale grey, N 5th
    {"ROUX", CatTemper::Territorial, -90.5f, -60.0f, 12.0f, 1.34f, 0x9A3E1C, 0xD08A5A, 0xE0B030},      // dark ginger tom, Costello Ln
    {"CHICORY", CatTemper::Skittish, 9.5f, -60.0f, 12.0f, 1.16f, 0x3A2A22, 0x5A4636, 0xD8A838},        // chocolate smoke, N 8th above Spanish Town Rd
    {"TASSO", CatTemper::Friendly, -135.0f, 210.0f, 12.0f, 1.2f, 0xD8C8B0, 0xEFE6D6, 0x4A90E0},         // seal-point mix, lower N 7th

    // Colonies: a few strays sharing one patch, each keeping close to its own corner of it.
    // Miss Maye's black cats, round her house at 721 N 8th (front yard, side yard, back yard).
    {"CAFE NOIR", CatTemper::Friendly, -8.6f, 42.0f, 5.0f, 1.18f, 0x141416, 0x1E1E21, 0xE0B828},
    {"MOLASSES", CatTemper::Friendly, -8.4f, 49.6f, 5.0f, 1.1f, 0x18161A, 0x242226, 0xD89830},
    {"BAYOU", CatTemper::Skittish, -18.0f, 38.3f, 6.0f, 1.14f, 0x121214, 0x1C1C1E, 0x9CC848},
    {"CAST IRON", CatTemper::Territorial, -30.0f, 45.0f, 7.0f, 1.36f, 0x101012, 0x1A1A1C, 0xE8C020},
    {"BLACKBERRY", CatTemper::Skittish, -35.0f, 51.0f, 7.0f, 1.06f, 0x16141A, 0x201E24, 0xC87828},
    // The Capitol Grocery's cats: behind the store and under the raised house next door.
    {"PO-BOY", CatTemper::Friendly, -133.0f, -32.6f, 6.0f, 1.22f, 0xC8742E, 0xEBC48C, 0xD8B030},     // ginger
    {"BOUDIN", CatTemper::Territorial, -124.8f, -24.5f, 6.0f, 1.38f, 0x6A5A4C, 0xA89480, 0xD0A030},   // grey-brown tabby tom
    {"CRACKLIN", CatTemper::Skittish, -128.6f, -38.8f, 6.0f, 1.08f, 0x3E2A1E, 0xB07A4A, 0xE0B040},    // tortie
    {"HUSHPUPPY", CatTemper::Friendly, -120.5f, -33.0f, 6.0f, 1.16f, 0xD8B888, 0xF2E6D0, 0x6AA8D8},   // buff
    // The Capitol cats, in the shrubs along its east side and round the back.
    {"KINGFISH", CatTemper::Territorial, -432.0f, -250.0f, 8.0f, 1.4f, 0x8A8C90, 0xD8D8D4, 0xE0B030}, // grey-and-white tom
    {"FILIBUSTER", CatTemper::Friendly, -431.0f, -266.0f, 8.0f, 1.2f, 0xB8692C, 0xF0E0C8, 0xC8B040},  // orange-and-white
    {"QUORUM", CatTemper::Skittish, -470.0f, -287.0f, 8.0f, 1.12f, 0x5C5650, 0x908A82, 0x98C858},     // smoke tabby
    {"VETO", CatTemper::Skittish, -503.0f, -287.0f, 8.0f, 1.15f, 0x1A1A1C, 0xEFEDE8, 0xD8C030},       // tuxedo
};

// Index of the pile within r of p, or -1.
int pileAt(const std::vector<FoodPile>& food, glm::vec2 p, float r) {
    for (size_t i = 0; i < food.size(); ++i)
        if (glm::length(glm::vec2(food[i].pos.x, food[i].pos.z) - p) < r) return int(i);
    return -1;
}

bool freeSpot(const World& w, glm::vec2 p, float r, float y) {
    glm::vec2 q = p;
    w.resolveCircle(q, r, y + kStepUp, y + 0.3f, nullptr);
    return glm::length(q - p) < 1e-3f;
}

// A* over a 0.4 m grid round the trip: the cat steps up at most kStepUp and drops at most
// 1.2 m, and needs room for its body. Returns the corners of the route (empty if none).
std::vector<glm::vec2> planPath(const World& w, glm::vec3 from, glm::vec2 to, float r) {
    const float cell = 0.4f, margin = 14.0f;
    const glm::vec2 lo = glm::min(glm::vec2(from.x, from.z), to) - margin;
    const glm::vec2 hi = glm::max(glm::vec2(from.x, from.z), to) + margin;
    const int W = int((hi.x - lo.x) / cell) + 1, H = int((hi.y - lo.y) / cell) + 1;
    if (W * H > 400 * 400) return {};
    auto centre = [&](int i) { return lo + (glm::vec2(float(i % W), float(i / W)) + 0.5f) * cell; };
    auto index = [&](glm::vec2 p) {
        int x = std::clamp(int((p.x - lo.x) / cell), 0, W - 1), z = std::clamp(int((p.y - lo.y) / cell), 0, H - 1);
        return z * W + x;
    };
    std::vector<float> g(size_t(W * H), 1e30f), y(size_t(W * H), 0.0f);
    std::vector<int> parent(size_t(W * H), -1);
    std::vector<int8_t> state(size_t(W * H), 0);   // 0 unseen, 1 open, 2 closed, -1 blocked
    const int start = index({from.x, from.z}), goal = index(to);
    using QE = std::pair<float, int>;
    std::priority_queue<QE, std::vector<QE>, std::greater<QE>> open;
    auto h = [&](int i) { glm::vec2 d = glm::abs(centre(i) - centre(goal)); return std::max(d.x, d.y) + 0.414f * std::min(d.x, d.y); };
    g[size_t(start)] = 0.0f;
    y[size_t(start)] = from.y;
    open.push({h(start), start});
    // Is a cell walkable from height yFrom? (Cached: a cell is tried once, from whichever side first.)
    auto walkable = [&](int n, float yFrom) {
        if (state[size_t(n)] == -1) return false;
        if (state[size_t(n)] != 0) return true;
        const glm::vec2 c = centre(n);
        const float yn = w.supportHeight(c, 0.1f, yFrom + kStepUp);
        if (yn < yFrom - 1.2f || !freeSpot(w, c, r, yn)) { state[size_t(n)] = -1; return false; }
        return true;
    };
    int expanded = 0;
    while (!open.empty() && expanded < 60000) {
        const int cur = open.top().second;
        open.pop();
        if (state[size_t(cur)] == 2) continue;
        state[size_t(cur)] = 2;
        ++expanded;
        if (cur == goal) break;
        const int cx = cur % W, cz = cur / W;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = cx + dx, nz = cz + dz;
                if ((dx == 0 && dz == 0) || nx < 0 || nz < 0 || nx >= W || nz >= H) continue;
                const int n = nz * W + nx;
                if (state[size_t(n)] == 2 || state[size_t(n)] == -1) continue;
                if (dx != 0 && dz != 0 && (!walkable(cz * W + nx, y[size_t(cur)]) || !walkable(nz * W + cx, y[size_t(cur)]))) continue;   // no corner cutting
                const glm::vec2 c = centre(n);
                const float yc = y[size_t(cur)];
                const float yn = w.supportHeight(c, 0.1f, yc + kStepUp);
                if (yn < yc - 1.2f) continue;                                // too far down
                if (state[size_t(n)] == 0 && !freeSpot(w, c, r, yn)) { state[size_t(n)] = -1; continue; }
                const float ng = g[size_t(cur)] + (dx != 0 && dz != 0 ? 1.414f : 1.0f) * cell;
                if (ng >= g[size_t(n)]) continue;
                {   // and the step itself: thin fences can fall between two clear cell centres.
                    // The first step goes from where the cat really is (its cell's centre may be
                    // over a fence or up against a wall), with a little less clearance.
                    const bool first = cur == start;
                    const glm::vec2 mid = ((first ? glm::vec2(from.x, from.z) : centre(cur)) + c) * 0.5f;
                    if (!freeSpot(w, mid, first ? r * 0.7f : r, w.supportHeight(mid, 0.1f, yc + kStepUp))) continue;
                }
                g[size_t(n)] = ng;
                y[size_t(n)] = yn;
                parent[size_t(n)] = cur;
                state[size_t(n)] = 1;
                open.push({ng + h(n), n});
            }
    }
    if (state[size_t(goal)] != 2) return {};
    std::vector<int> cells;
    for (int i = goal; i != -1; i = parent[size_t(i)]) cells.push_back(i);
    std::reverse(cells.begin(), cells.end());
    std::vector<glm::vec2> out;   // keep only the turns
    for (size_t i = 1; i < cells.size(); ++i) {
        const bool last = i + 1 == cells.size();
        if (last || cells[i + 1] - cells[i] != cells[i] - cells[i - 1]) out.push_back(last ? to : centre(cells[i]));
    }
    return out;
}
} // namespace

// ============================================================================
void CatSystem::spawn(const World& world) {
    cats_.clear();
    uint32_t seed = 0x5EED1899u;
    for (const CatSpec& s : kCats) {
        NpcCat c;
        c.name = s.name;
        c.temper = s.temper;
        c.roam = s.roam;
        c.scale = s.scale;
        c.fur = glm::vec3(hexColor(s.fur));
        c.belly = glm::vec3(hexColor(s.belly));
        c.eyes = glm::vec3(hexColor(s.eyes));
        c.rng = seed = seed * 1664525u + 1013904223u;
        if (c.rng == 0) c.rng = 1;
        // Nudge the home out of walls, fences and cars: spiral outwards until the cat fits.
        glm::vec2 home(s.x, s.z);
        for (int i = 0; i < 200; ++i) {
            float a = float(i) * 2.4f, r = 0.35f * std::sqrt(float(i));
            glm::vec2 p = home + glm::vec2(std::cos(a), std::sin(a)) * r;
            float y = world.supportHeight(p, 0.1f, 0.5f);
            if (freeSpot(world, p, 0.14f * c.scale, y)) { home = p; break; }
        }
        c.home = {home.x, world.supportHeight(home, 0.1f, 0.5f), home.y};
        c.pos = c.home;
        c.target = home;
        c.yaw = frange(c.rng, -PI, PI);
        c.mood = frand(c.rng) < 0.5f ? CatMood::Loaf : CatMood::Nap;
        c.moodTimer = frange(c.rng, 3.0f, 12.0f);
        c.full = frange(c.rng, 0.0f, 120.0f);   // they don't all get hungry at once
        cats_.push_back(c);
    }
}

// ============================================================================
void CatSystem::move(NpcCat& c, glm::vec2 dir, float spd, float dt, const World& world) {
    glm::vec2 p(c.pos.x, c.pos.z), before = p;
    float len = glm::length(dir);
    if (len > 1e-5f && spd > 0.0f) {
        dir /= len;
        p += dir * spd * dt;
        world.resolveCircle(p, 0.12f * c.scale, c.pos.y + kStepUp, c.pos.y + 0.24f * c.scale, nullptr);
        c.yaw = approachAngle(c.yaw, std::atan2(dir.x, dir.y), 7.0f * dt);
    }
    c.pos.x = p.x;
    c.pos.z = p.y;
    float sup = world.supportHeight(p, 0.1f, c.pos.y + kStepUp);
    c.pos.y = sup >= c.pos.y ? sup : std::max(sup, c.pos.y - 5.0f * dt);
    c.speed = glm::length(p - before) / std::max(dt, 1e-4f);
    // Stuck against something: the walk/flee logic picks a new heading.
    c.stuckTimer = (spd > 0.3f && c.speed < spd * 0.25f) ? c.stuckTimer + dt : 0.0f;
}

void CatSystem::think(NpcCat& c, float dt, const glm::vec3& catPos, float catVis, float catNoise, float catSpeed,
                      const std::vector<Dog>& dogs, std::vector<FoodPile>& food, const World& world) {
    c.chatCooldown -= dt;
    c.swatCooldown -= dt;
    c.hitTimer = std::max(0.0f, c.hitTimer - dt);
    c.grudge = std::max(0.0f, c.grudge - dt);
    c.swatTime += dt;
    c.moodTimer -= dt;

    const glm::vec2 me(c.pos.x, c.pos.z), you(catPos.x, catPos.z);
    const glm::vec2 toYou = you - me;
    const float dist = glm::length(toYou);
    const bool level = std::fabs(catPos.y - c.pos.y) < 1.5f;
    auto event = [&](CatEvent::Kind k, glm::vec2 push = glm::vec2(0.0f)) {
        events_.push_back({k, c.name, c.pos, push});
        c.chatCooldown = 20.0f;
    };
    auto flee = [&](glm::vec2 from, float secs) {
        glm::vec2 away = me - from;
        c.fleeDir = glm::length(away) > 1e-3f ? glm::normalize(away) : glm::vec2(std::sin(c.yaw), std::cos(c.yaw));
        if (c.mood != CatMood::Flee) c.fleeDir = rotate2(c.fleeDir, frange(c.rng, -0.5f, 0.5f));
        c.mood = CatMood::Flee;
        c.moodTimer = secs;
        c.pathGoal = glm::vec2(1e9f);   // re-plan from wherever it ends up
    };
    // Head for a point, walking round whatever it bumps into.
    auto steer = [&](glm::vec2 to) -> glm::vec2 {
        if (c.detour > 0.0f) { c.detour -= dt; return c.detourDir; }
        if (c.stuckTimer > 0.4f && glm::length(to) > 1e-3f) {
            c.detourDir = rotate2(glm::normalize(to), frand(c.rng) < 0.5f ? 1.3f : -1.3f);
            c.detour = frange(c.rng, 0.7f, 1.4f);
            c.stuckTimer = 0.0f;
            return c.detourDir;
        }
        return to;
    };
    // Head for a far-off goal along a planned route; false if there's no way there.
    auto route = [&](glm::vec2 goal, glm::vec2& dir) -> bool {
        if (glm::length(goal - c.pathGoal) > 0.3f) {
            c.path = planPath(world, c.pos, goal, 0.12f * c.scale + 0.05f);   // a little clearance
            c.pathIdx = 0;
            c.pathGoal = goal;
            if (c.path.empty()) return false;
        }
        while (c.pathIdx + 1 < c.path.size() && glm::length(c.path[c.pathIdx] - me) < 0.35f) ++c.pathIdx;
        dir = steer((c.pathIdx < c.path.size() ? c.path[c.pathIdx] : goal) - me);
        return true;
    };

    // Dogs: every cat gives them a wide berth.
    for (const Dog& d : dogs) {
        if (d.state == DogState::Routed) continue;
        glm::vec2 dp(d.pos.x, d.pos.z);
        if (glm::length(dp - me) < 3.5f && std::fabs(d.pos.y - c.pos.y) < 1.5f) { flee(dp, 2.5f); break; }
    }

    if (c.mood != CatMood::Flee) {
        const float noticeRange = 1.2f + 5.0f * std::min(catVis, 1.2f) + 7.0f * catNoise;
        const bool notices = level && dist < noticeRange;
        CatTemper temper = c.temper;
        if (temper == CatTemper::Friendly && c.grudge > 0.0f) temper = CatTemper::Skittish;
        const bool eating = c.mood == CatMood::Eat;   // a cat after kibble keeps at it unless the kitten crowds it
        if (notices) {
            switch (temper) {
            case CatTemper::Friendly:
                if (catSpeed > 3.2f && dist < 3.0f) flee(you, 1.5f);   // a sprinting kitten is too much
                else if (!eating) c.mood = CatMood::Greet;
                break;
            case CatTemper::Skittish: {
                float comfort = 2.5f + 4.0f * catNoise + (catSpeed > 2.5f ? 2.5f : 0.0f);
                if (dist < comfort) flee(you, frange(c.rng, 3.0f, 4.5f));
                else if (!eating) c.mood = CatMood::Watch;
                break;
            }
            case CatTemper::Territorial:
                if (dist < 4.5f) c.mood = CatMood::Hiss;   // "my kibble"
                else if (!eating) c.mood = CatMood::Watch;
                break;
            }
        } else if (c.mood == CatMood::Greet || c.mood == CatMood::Watch || c.mood == CatMood::Hiss) {
            c.mood = CatMood::Loaf;
            c.moodTimer = frange(c.rng, 3.0f, 7.0f);
        }
    }

    const float faceYou = std::atan2(toYou.x, toYou.y);
    switch (c.mood) {
    case CatMood::Greet:
        if (dist > 0.65f * c.scale) {
            move_ = {toYou, dist > 3.0f ? kTrot : kWalk};
        } else {
            move_ = {glm::vec2(0.0f), 0.0f};
            c.yaw = approachAngle(c.yaw, faceYou, 5.0f * dt);
            if (c.chatCooldown <= 0.0f) event(CatEvent::Greeted);
        }
        break;
    case CatMood::Watch:
        move_ = {glm::vec2(0.0f), 0.0f};
        c.yaw = approachAngle(c.yaw, faceYou, 4.0f * dt);
        break;
    case CatMood::Hiss:
        move_ = {glm::vec2(0.0f), 0.0f};
        c.yaw = approachAngle(c.yaw, faceYou, 6.0f * dt);
        if (c.chatCooldown <= 0.0f) event(CatEvent::Hissed);
        if (dist < 0.62f * c.scale + 0.25f && c.swatCooldown <= 0.0f && level) {
            c.swatTime = 0.0f;
            c.swatSide = -c.swatSide;
            c.swatCooldown = 1.3f;
            events_.push_back({CatEvent::SwattedYou, c.name, c.pos, dist > 1e-3f ? toYou / dist * 2.6f : glm::vec2(0.0f)});
        }
        break;
    case CatMood::Flee:
        if (c.stuckTimer > 0.25f) { c.fleeDir = rotate2(c.fleeDir, frand(c.rng) < 0.5f ? 1.2f : -1.2f); c.stuckTimer = 0.0f; }
        move_ = {c.fleeDir, kRun};
        if (c.moodTimer <= 0.0f) { c.mood = CatMood::Watch; c.moodTimer = 4.0f; }
        break;
    case CatMood::Wander: {
        glm::vec2 to = c.target - me;
        const bool homing = glm::length(c.target - glm::vec2(c.home.x, c.home.z)) < 0.01f && glm::length(to) > 6.0f;
        glm::vec2 dir = to;
        if (homing && !route(c.target, dir)) dir = to;
        if (glm::length(to) < 0.4f || c.moodTimer <= 0.0f || (!homing && c.stuckTimer > 0.8f)) {
            float r = frand(c.rng);
            c.mood = r < 0.45f ? CatMood::Loaf : (r < 0.75f ? CatMood::Groom : CatMood::Nap);
            c.moodTimer = c.mood == CatMood::Nap ? frange(c.rng, 14.0f, 30.0f) : frange(c.rng, 4.0f, 12.0f);
            move_ = {glm::vec2(0.0f), 0.0f};
        } else {
            move_ = {homing ? dir : steer(to), kWalk};
        }
        break;
    }
    case CatMood::Eat: {
        const int i = pileAt(food, c.foodAt, 0.3f);
        if (i < 0 || c.moodTimer <= 0.0f) {   // somebody beat it to it, or it couldn't get there
            if (i >= 0) { c.full = 60.0f; c.skipAt = c.foodAt; c.skipTimer = 300.0f; }   // try another pile in a bit
            c.eating = false;
            c.mood = CatMood::Loaf;
            c.moodTimer = frange(c.rng, 2.0f, 5.0f);
            move_ = {glm::vec2(0.0f), 0.0f};
            break;
        }
        FoodPile& f = food[size_t(i)];
        const glm::vec2 to = glm::vec2(f.pos.x, f.pos.z) - me;
        const float d = glm::length(to);
        if (!c.eating && d > 0.22f * c.scale) {   // nose over the heap
            glm::vec2 dir = to;
            if (d > 1.0f && !route(c.foodAt, dir)) { c.moodTimer = 0.0f; break; }   // no way there: give up next step
            move_ = {dir, d > 4.0f ? kTrot : kWalk};
        } else {
            if (!c.eating) {
                c.eating = true;
                c.moodTimer = 60.0f;
                if (dist < 25.0f && level && c.chatCooldown <= 0.0f && eatChat_ <= 0.0f) {
                    event(CatEvent::Eating);
                    eatChat_ = 15.0f;
                }
            }
            move_ = {glm::vec2(0.0f), 0.0f};
            c.yaw = approachAngle(c.yaw, std::atan2(to.x, to.y), 5.0f * dt);
            f.left -= dt / kEatTime;
            if (f.left <= 0.0f) {   // licked clean: wash up, then wander home
                food.erase(food.begin() + i);
                c.eating = false;
                c.full = frange(c.rng, 240.0f, 420.0f);
                c.mood = CatMood::Groom;
                c.moodTimer = frange(c.rng, 6.0f, 10.0f);
            }
        }
        break;
    }
    case CatMood::Loaf:
    case CatMood::Groom:
    case CatMood::Nap:
        move_ = {glm::vec2(0.0f), 0.0f};
        if (c.moodTimer <= 0.0f) {
            c.mood = CatMood::Wander;
            glm::vec2 home(c.home.x, c.home.z);
            float a = frange(c.rng, -PI, PI), r = c.roam * std::sqrt(frand(c.rng));
            c.target = home + glm::vec2(std::cos(a), std::sin(a)) * r;
            c.moodTimer = 20.0f;
            if (glm::length(me - home) > c.roam * 1.5f) {   // strayed too far (after kibble, say): head home
                c.target = home;
                c.moodTimer = 120.0f;
            }
        }
        break;
    }
}

void CatSystem::update(float dt, const glm::vec3& catPos, float catVis, float catNoise, float catSpeed,
                       const std::vector<Dog>& dogs, std::vector<FoodPile>& food, const World& world) {
    eatChat_ -= dt;
    for (NpcCat& c : cats_) {
        // Hungry and at a loose end: go for the nearest pile no other cat is already after.
        c.full -= dt;
        c.skipTimer -= dt;
        if (c.mood != CatMood::Eat) c.eating = false;
        // (Food beats saying hello or keeping an eye on the kitten, but not hissing at her.)
        if (c.full <= 0.0f && (c.mood == CatMood::Wander || c.mood == CatMood::Loaf || c.mood == CatMood::Groom ||
                               c.mood == CatMood::Greet || c.mood == CatMood::Watch)) {
            const glm::vec2 me(c.pos.x, c.pos.z);
            float best = kSmell;
            int pick = -1;
            for (size_t i = 0; i < food.size(); ++i) {
                const glm::vec2 fp(food[i].pos.x, food[i].pos.z);
                const float d = glm::length(fp - me);
                if (d >= best || std::fabs(food[i].pos.y - c.pos.y) > 1.5f) continue;
                if (c.skipTimer > 0.0f && glm::length(c.skipAt - fp) < 0.3f) continue;
                bool taken = false;
                for (const NpcCat& o : cats_) taken |= &o != &c && o.mood == CatMood::Eat && glm::length(o.foodAt - fp) < 0.3f;
                if (!taken) { best = d; pick = int(i); }
            }
            if (pick >= 0) {
                c.mood = CatMood::Eat;
                c.foodAt = {food[size_t(pick)].pos.x, food[size_t(pick)].pos.z};
                c.moodTimer = 30.0f + 2.0f * best / kTrot;   // twice the time a straight trot would take
                c.stuckTimer = c.detour = 0.0f;
            } else {
                c.full = 5.0f;   // sniff again in a bit
            }
        }
        move_ = {glm::vec2(0.0f), 0.0f};
        think(c, dt, catPos, catVis, catNoise, catSpeed, dogs, food, world);
        move(c, move_.dir, move_.speed, dt, world);
        // Keep out of the kitten's personal space (she doesn't get pushed).
        glm::vec2 d(c.pos.x - catPos.x, c.pos.z - catPos.z);
        float minD = 0.2f + 0.14f * c.scale, len = glm::length(d);
        if (len < minD && std::fabs(catPos.y - c.pos.y) < 0.5f) {
            glm::vec2 push = len > 1e-4f ? d / len : glm::vec2(1.0f, 0.0f);
            move(c, push, (minD - len) / std::max(dt, 1e-4f), dt, world);
        }
        c.gaitPhase = std::fmod(c.gaitPhase + c.speed * dt / (c.speed > 2.5f ? 0.9f : 0.4f) / c.scale, 1.0f);

        // Smoothed posture
        const bool still = c.speed < 0.1f;
        auto to = [&](float& v, float target) { v = expApproach(v, target, 5.0f, dt); };
        to(c.sit, still && (c.mood == CatMood::Greet || c.mood == CatMood::Watch || c.mood == CatMood::Groom) ? 1.0f : 0.0f);
        to(c.loaf, still && (c.mood == CatMood::Loaf || c.mood == CatMood::Nap) ? 1.0f : 0.0f);
        to(c.nap, still && c.mood == CatMood::Nap ? 1.0f : 0.0f);
        to(c.groom, still && c.mood == CatMood::Groom ? 1.0f : 0.0f);
        to(c.bristle, c.mood == CatMood::Hiss ? 1.0f : 0.0f);
        to(c.chew, c.eating && still ? 1.0f : 0.0f);
    }
}

void CatSystem::callToFood(const glm::vec3& at, float radius) {
    for (NpcCat& c : cats_) {
        if (glm::length(glm::vec2(c.pos.x - at.x, c.pos.z - at.z)) > radius || std::fabs(c.pos.y - at.y) > 2.0f) continue;
        if (c.mood == CatMood::Flee || c.mood == CatMood::Hiss) continue;
        c.full = 0.0f;
        c.skipTimer = 0.0f;
        if (c.mood == CatMood::Nap) { c.mood = CatMood::Loaf; c.moodTimer = 1.0f; }
    }
}

int CatSystem::swattedBy(const glm::vec3& catPos, float catYaw) {
    int hits = 0;
    const glm::vec2 fwd(std::sin(catYaw), std::cos(catYaw)), you(catPos.x, catPos.z);
    for (NpcCat& c : cats_) {
        glm::vec2 d = glm::vec2(c.pos.x, c.pos.z) - you;
        float dist = glm::length(d);
        if (dist > 1.0f + 0.1f * c.scale || dist < 1e-4f || std::fabs(c.pos.y - catPos.y) > 0.6f) continue;
        if (glm::dot(d / dist, fwd) < 0.7071f) continue;   // 90-degree arc, like the dog check
        ++hits;
        c.hitTimer = 0.3f;
        if (c.temper == CatTemper::Territorial) {
            c.mood = CatMood::Hiss;   // the tom swats straight back
            c.swatCooldown = std::min(c.swatCooldown, 0.15f);
            c.chatCooldown = 0.0f;
        } else {
            if (c.temper == CatTemper::Friendly) c.grudge = 30.0f;
            c.mood = CatMood::Flee;
            c.fleeDir = d / dist;
            c.moodTimer = c.temper == CatTemper::Friendly ? 3.0f : 5.0f;
            events_.push_back({CatEvent::Yowled, c.name, c.pos, glm::vec2(0.0f)});
        }
    }
    return hits;
}

// ============================================================================
CatPose CatSystem::pose(const NpcCat& c, float t) const {
    CatPose P;
    P.pos = c.pos;
    P.yaw = c.yaw;
    P.scale = c.scale;
    P.time = t + float(c.rng % 97u);   // desynchronise tails and blinks
    P.fur = glm::mix(c.fur, glm::vec3(1.0f, 0.25f, 0.1f), std::min(1.0f, c.hitTimer / 0.3f) * 0.7f);
    P.belly = c.belly;
    P.eyes = c.eyes;
    P.gaitPhase = c.gaitPhase;
    const float sp = c.speed;
    if (sp > 2.5f) {
        P.gallop = true;
        P.stride = 0.11f;
        P.lift = 0.05f;
        P.stretch = 1.12f;
        P.hipHeight = 0.16f + 0.012f * std::sin(c.gaitPhase * 4.0f * PI);
        P.bodyPitch = std::sin(c.gaitPhase * 2.0f * PI) * 0.08f;
        P.tailUp = 0.3f;
        P.tailSway = 0.1f;
        P.earsBack = 0.6f;
    } else {
        P.stride = 0.07f * std::min(1.0f, sp / kWalk);
        P.lift = 0.035f;
        P.hipHeight = glm::mix(0.17f, 0.075f, c.loaf);
        P.tailUp = glm::mix(0.62f, 0.08f, c.loaf);
        P.tailSway = glm::mix(0.3f, 0.06f, c.loaf);
    }
    P.sit = c.sit;
    if (c.mood == CatMood::Greet) { P.tailUp = 1.0f; P.tailSway = 0.15f; }
    if (c.mood == CatMood::Watch) { P.tailSway = 0.45f; P.earsBack = 0.15f; P.headPitch = 0.05f; }
    // Grooming: lick a paw, wipe the face.
    float lick = std::sin(P.time * 5.5f);
    P.pawRaise = c.groom * (0.75f + 0.25f * lick);
    P.headPitch += c.groom * (-0.25f + 0.12f * lick);
    P.headYaw = c.groom * 0.2f;
    // Napping: eyes shut, head down, curled tail.
    P.headPitch -= c.nap * 0.3f;
    P.blink = std::max(c.nap, std::fmod(P.time, 4.3f) < 0.12f ? 1.0f : 0.0f);
    // Hissing: up on its toes, ears pinned, tail bottle-brushed straight up.
    P.hipHeight = glm::mix(P.hipHeight, 0.195f, c.bristle);
    P.earsBack = glm::mix(P.earsBack, 1.0f, c.bristle);
    P.tailUp = glm::mix(P.tailUp, 1.0f, c.bristle);
    P.tailSway = glm::mix(P.tailSway, 0.04f, c.bristle);
    P.headPitch -= 0.12f * c.bristle;
    // Eating: crouched over the heap, head down, jaw working.
    P.hipHeight = glm::mix(P.hipHeight, 0.14f, c.chew);
    P.bodyPitch -= 0.3f * c.chew;
    P.headPitch -= c.chew * (0.75f + 0.1f * std::sin(P.time * 11.0f));
    P.tailUp = glm::mix(P.tailUp, 0.35f, c.chew);
    P.tailSway = glm::mix(P.tailSway, 0.12f, c.chew);
    if (c.swatTime < kSwatDuration) {
        P.swat = std::max(c.swatTime / kSwatDuration, 1e-3f);
        P.swatSide = c.swatSide;
    }
    return P;
}

void CatSystem::buildOpaque(MeshBuilder& mb, float time, const glm::vec3& camPos) const {
    for (const NpcCat& c : cats_) {
        glm::vec3 d = c.pos - camPos;
        if (glm::dot(d, d) > 90.0f * 90.0f) continue;   // too small to see
        buildCatMesh(mb, pose(c, time));
    }
}

void CatSystem::buildShadows(MeshBuilder& transparent, const glm::vec3& camPos) const {
    for (const NpcCat& c : cats_) {
        glm::vec3 d = c.pos - camPos;
        if (glm::dot(d, d) > 60.0f * 60.0f) continue;
        transparent.billboard({c.pos.x, c.pos.y + 0.012f, c.pos.z}, {1, 0, 0}, {0, 0, 1}, 0.21f * c.scale,
                              {0, 0, 0, 0.45f}, MAT_SHADOW);
    }
}

} // namespace catops
