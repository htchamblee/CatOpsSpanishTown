// people.cpp - daytime pedestrians on Spanish Town's sidewalks (see people.h).
#include "people.h"
#include "world.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <iterator>

namespace catops {

namespace {
const float PI = 3.14159265f;
const int kMaxPeople = 22;         // out at once around the kitten at midday
const float kSeeRange = 8.0f;      // how far a passer-by can spot the kitten (m)

float frand(uint32_t& s) {            // xorshift32 -> [0, 1)
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return float(s >> 8) * (1.0f / 16777216.0f);
}
float frange(uint32_t& s, float a, float b) { return a + (b - a) * frand(s); }
int irand(uint32_t& s, int n) { return std::min(n - 1, int(frand(s) * float(n))); }
float approachAngle(float a, float target, float maxStep) {
    float d = std::remainder(target - a, 2.0f * PI);
    return a + std::clamp(d, -maxStep, maxStep);
}
float expApproach(float v, float target, float rate, float dt) { return v + (target - v) * (1.0f - std::exp(-rate * dt)); }
glm::vec3 rgb(uint32_t c) { return glm::vec3(hexColor(c)); }

// Right-hand side of a walker heading along 'dir' (yaw 0 = +z, so facing +z the right is -x).
glm::vec2 rightOf(glm::vec2 dir) { return {-dir.y, dir.x}; }

// Is the straight walk from a to b clear? A post or two on the line is fine (people
// step round them); a fence, wall, car or building across it is not.
bool edgeClear(const World& w, glm::vec2 a, glm::vec2 b) {
    const float len = glm::length(b - a);
    const int n = std::max(1, int(len / 0.75f));
    int run = 0;
    for (int i = 0; i <= n; ++i) {
        glm::vec2 p = glm::mix(a, b, float(i) / float(n));
        float y = w.supportHeight(p, 0.1f, 0.5f);
        if (y > 0.4f) return false;
        glm::vec2 q = p;
        w.resolveCircle(q, 0.2f, y + 0.3f, y + 1.7f, nullptr);
        if (glm::length(q - p) > 1e-3f) {
            if (++run > 2) return false;
        } else {
            run = 0;
        }
    }
    return true;
}

struct Swatch { uint32_t c; const char* name; };
const uint32_t kSkin[] = {0xF1C9A5, 0xE8B894, 0xD9A477, 0xC68863, 0xA86B48, 0x8D5A3B, 0x6B4229, 0x4E3020};
const uint32_t kHair[] = {0x1B1410, 0x1B1410, 0x2E1E14, 0x4A2F1C, 0x6A4424, 0xA8743F, 0xD8B878, 0x8E8C88, 0xDCD8D0, 0x7A2E1E};
const Swatch kShirts[] = {{0x4B2A7A, "purple"}, {0xF2B632, "gold"}, {0xB83A33, "red"}, {0x2E8A8A, "teal"}, {0xEDEBE6, "white"},
                          {0x223355, "navy"}, {0x3F7A3A, "green"}, {0xE58FA8, "pink"}, {0x1E1E20, "black"}, {0x8C8E92, "grey"},
                          {0xF0D050, "yellow"}, {0x6FA8D8, "light blue"}, {0xD9772E, "orange"}, {0x7A4A2E, "brown"}};
const uint32_t kPants[] = {0x34496A, 0x34496A, 0x2A3A58, 0xB8A47A, 0x202022, 0x6A6A6E, 0x5A6B3A, 0x8A3030};
const uint32_t kShorts[] = {0x7A6A4A, 0x34496A, 0x1E1E20, 0xB8A47A, 0x5E7FA6, 0x3F6B4A};
const uint32_t kShoes[] = {0xF2F2F0, 0xF2F2F0, 0x1A1A1A, 0x5A3A22, 0x8A8A8A, 0xC0392B};
const uint32_t kHats[] = {0x4B2A7A, 0xF2B632, 0x1E1E20, 0xB83A33, 0x223355, 0xEDEBE6, 0x3F7A3A};
} // namespace

// ============================================================================
// The sidewalk graph: a node wherever two sidewalk lines cross (the corners, and the
// far side of every crosswalk), plus the ends of dead-end walks.
void PeopleSystem::init(const World& w) {
    nodes_.clear();
    people_.clear();
    started_ = false;
    const std::vector<WalkLane>& lanes = w.walkLanes();
    const float E = 7.5f;   // a walk line reaches this far past its street's end (across a T)
    std::vector<std::vector<std::pair<float, int>>> onLane(lanes.size());
    auto addNode = [&](glm::vec2 p) {
        for (size_t i = 0; i < nodes_.size(); ++i)
            if (glm::length(nodes_[i].p - p) < 0.6f) return int(i);
        nodes_.push_back({p, {}});
        return int(nodes_.size() - 1);
    };
    for (size_t i = 0; i < lanes.size(); ++i) {
        if (!lanes[i].vertical) continue;
        for (size_t j = 0; j < lanes.size(); ++j) {
            if (lanes[j].vertical) continue;
            const WalkLane &v = lanes[i], &h = lanes[j];
            const float x = v.c, z = h.c;
            const bool inV = z >= v.a0 - 0.01f && z <= v.a1 + 0.01f, inH = x >= h.a0 - 0.01f && x <= h.a1 + 0.01f;
            const bool extV = z >= v.a0 - E && z <= v.a1 + E, extH = x >= h.a0 - E && x <= h.a1 + E;
            if (!extV || !extH || !(inV || inH)) continue;   // the outside of an L-bend has no sidewalk
            const int n = addNode({x, z});
            onLane[i].push_back({z, n});
            onLane[j].push_back({x, n});
        }
    }
    for (size_t i = 0; i < lanes.size(); ++i) {
        const WalkLane& l = lanes[i];
        auto at = [&](float a) { return l.vertical ? glm::vec2(l.c, a) : glm::vec2(a, l.c); };
        auto& list = onLane[i];
        std::sort(list.begin(), list.end());
        if (list.empty() || list.front().first > l.a0 + 9.0f) list.insert(list.begin(), {l.a0, addNode(at(l.a0))});
        if (list.back().first < l.a1 - 9.0f) list.push_back({l.a1, addNode(at(l.a1))});
        for (size_t k = 0; k + 1 < list.size(); ++k) {
            const int a = list[k].second, b = list[k + 1].second;
            if (a == b || !edgeClear(w, nodes_[a].p, nodes_[b].p)) continue;
            if (std::find(nodes_[a].nbr.begin(), nodes_[a].nbr.end(), b) != nodes_[a].nbr.end()) continue;
            nodes_[a].nbr.push_back(b);
            nodes_[b].nbr.push_back(a);
        }
    }

    // Miss Maye's round from 721 N 8th (the one on N 8th; Lucilla Ln has a 721 too).
    route_.clear();
    food_.clear();
    feederOut_ = false;
    const Door* home = nullptr;
    for (const Door& d : w.doors())
        if (d.label == "721" && std::fabs(d.pos.x) < 30.0f) home = &d;
    float west = -5.75f, east = 5.75f, strWalk = 5.85f, northWalk = 221.15f;   // sidewalk lines
    for (const WalkLane& l : lanes) {
        if (l.vertical && std::strcmp(l.street, "North 8th Street") == 0) (l.c < 0.0f ? west : east) = l.c;
        if (!l.vertical && std::strcmp(l.street, "Spanish Town Road") == 0 && l.c > 0.0f) strWalk = l.c;
        if (!l.vertical && std::strcmp(l.street, "North Street") == 0 && l.c < 228.0f) northWalk = l.c;
    }
    if (home) {
        const glm::vec2 door(home->pos.x, home->pos.z);
        doorY_ = home->pos.y;
        route_.push_back({door, false});
        route_.push_back({{door.x + 3.0f, door.y}, false, true});   // down the steps: kibble for her own cats
        route_.push_back({{west, door.y}, false});      // out the gate to the sidewalk
        route_.push_back({{west, strWalk}, false});     // up to the corner
        route_.push_back({{east, strWalk}, false});     // across at the crosswalk
        for (float z = strWalk + 10.0f; z < northWalk - 4.0f; z += 20.0f) route_.push_back({{east, z}, true});
        route_.push_back({{east, northWalk}, false});   // across at North St
        route_.push_back({{west, northWalk}, false});
        route_.push_back({{west, door.y}, false});      // home up the west side
        route_.push_back({door, false});
    }
    Person& f = feeder_;
    f = Person();
    f.desc = "Miss Maye";
    f.kind = PersonKind::Walker;
    f.walkSpeed = 1.1f;
    f.height = 1.63f;
    f.build = 1.12f;
    f.skin = rgb(0x7A4E33);
    f.hair = rgb(0xD6D2CA);
    f.hairStyle = HairStyle::Bun;
    f.hatStyle = HatStyle::SunHat;
    f.hat = rgb(0x8E6BB0);
    f.shirt = rgb(0xB9A2D2);   // lavender cardigan
    f.longSleeves = true;
    f.skirt = true;
    f.pants = rgb(0x3E4E7A);
    f.shoes = rgb(0xF2F2F0);
    f.tote = true;             // the kibble
}

// ============================================================================
void PeopleSystem::dress(Person& p) {
    uint32_t& r = p.rng;
    const float k = frand(r);
    p.kind = k < 0.15f ? PersonKind::Jogger : k < 0.35f ? PersonKind::Phone : PersonKind::Walker;
    const bool jog = p.kind == PersonKind::Jogger;
    p.walkSpeed = jog ? frange(r, 2.6f, 3.2f) : p.kind == PersonKind::Phone ? frange(r, 0.9f, 1.15f) : frange(r, 1.15f, 1.5f);
    p.catLover = frand(r) < (jog ? 0.1f : 0.4f);
    p.keepRight = frange(r, 0.22f, 0.38f);
    p.pauseIn = frange(r, 8.0f, 40.0f);
    p.height = frange(r, 1.55f, 1.92f);
    p.build = frange(r, 0.86f, 1.22f);
    p.skin = rgb(kSkin[irand(r, int(std::size(kSkin)))]);
    p.hair = rgb(kHair[irand(r, int(std::size(kHair)))]);
    const Swatch& sh = kShirts[irand(r, int(std::size(kShirts)))];
    p.shirt = rgb(sh.c);
    p.shoes = rgb(kShoes[irand(r, int(std::size(kShoes)))]);
    p.hat = rgb(kHats[irand(r, int(std::size(kHats)))]);
    const float h = frand(r);
    p.hairStyle = h < 0.32f ? HairStyle::Short : h < 0.55f ? HairStyle::Long : h < 0.68f ? HairStyle::Bun
                : h < 0.84f ? HairStyle::Afro : HairStyle::Bald;
    const float hat = frand(r);
    p.hatStyle = hat < (jog ? 0.4f : 0.2f) ? HatStyle::Cap : hat < (jog ? 0.4f : 0.3f) ? HatStyle::SunHat : HatStyle::None;
    p.shorts = jog || frand(r) < 0.3f;
    p.skirt = !p.shorts && frand(r) < 0.2f;
    p.pants = rgb(p.shorts ? kShorts[irand(r, int(std::size(kShorts)))] : kPants[irand(r, int(std::size(kPants)))]);
    p.longSleeves = !jog && frand(r) < 0.25f;
    p.sunglasses = frand(r) < 0.25f;
    p.tote = !jog && frand(r) < 0.2f;
    p.desc = jog ? std::string("a jogger in ") + sh.name
                 : std::string(std::strchr("aeiou", sh.name[0]) ? "someone in an " : "someone in a ") + sh.name +
                       (p.longSleeves ? " shirt" : " T-shirt");
}

void PeopleSystem::spawn(const glm::vec3& camPos, const glm::vec3& camForward, bool anywhere) {
    const glm::vec2 cam(camPos.x, camPos.z);
    glm::vec2 fwd(camForward.x, camForward.z);
    fwd = glm::length(fwd) > 1e-4f ? glm::normalize(fwd) : glm::vec2(0.0f, 1.0f);
    std::vector<int> near;
    for (size_t i = 0; i < nodes_.size(); ++i)
        if (!nodes_[i].nbr.empty() && glm::length(nodes_[i].p - cam) < 180.0f) near.push_back(int(i));
    if (near.empty()) return;
    for (int tries = 0; tries < 60; ++tries) {
        const int n = near[irand(rng_, int(near.size()))];
        const int m = nodes_[n].nbr[irand(rng_, int(nodes_[n].nbr.size()))];
        const glm::vec2 p = glm::mix(nodes_[n].p, nodes_[m].p, frand(rng_));
        const glm::vec2 d = p - cam;
        const float dist = glm::length(d);
        if (anywhere) {
            if (dist < 8.0f || dist > 80.0f) continue;
        } else {   // only where the camera can't see it pop in: far off, or behind
            if (dist < 30.0f || dist > 90.0f) continue;
            if (dist < 65.0f && glm::dot(d / dist, fwd) > -0.1f) continue;
        }
        Person q;
        q.rng = rng_ * 2654435761u + 0x9E3779B9u;
        if (q.rng == 0) q.rng = 1;
        frand(rng_);
        dress(q);
        q.from = n;
        q.to = m;
        const glm::vec2 dir = glm::normalize(nodes_[m].p - nodes_[n].p);
        const glm::vec2 at = p + rightOf(dir) * q.keepRight;
        q.pos = {at.x, mapdim::kCurbTop, at.y};
        q.yaw = std::atan2(dir.x, dir.y);
        q.phase = frand(q.rng);
        people_.push_back(q);
        return;
    }
}

// ============================================================================
int PeopleSystem::nextNode(Person& p) {
    const Node& n = nodes_[p.to];
    const glm::vec2 in = glm::normalize(n.p - nodes_[p.from].p);
    float total = 0.0f;
    float w[16];
    const size_t cnt = std::min<size_t>(n.nbr.size(), 16);
    for (size_t i = 0; i < cnt; ++i) {
        w[i] = 0.0f;
        if (n.nbr[i] == p.from) continue;
        const glm::vec2 d = glm::normalize(nodes_[n.nbr[i]].p - n.p);
        w[i] = glm::dot(d, in) > 0.7f ? 2.5f : 1.0f;   // mostly straight on
        total += w[i];
    }
    if (total <= 0.0f) return p.from;   // dead end: turn round
    float pick = frand(p.rng) * total;
    for (size_t i = 0; i < cnt; ++i) {
        pick -= w[i];
        if (w[i] > 0.0f && pick <= 0.0f) return n.nbr[i];
    }
    return p.from;
}

void PeopleSystem::say(PersonEvent::Kind k, const Person& p, glm::vec2 push) {
    const bool always = k == PersonEvent::Scooped || k == PersonEvent::Swatted;
    if (!always && chatCooldown_ > 0.0f) return;
    chatCooldown_ = 6.0f;
    events_.push_back({k, p.desc, push});
}

void PeopleSystem::move(Person& p, glm::vec2 dir, float spd, float dt, const World& world) {
    glm::vec2 q(p.pos.x, p.pos.z);
    const glm::vec2 before = q;
    const float len = glm::length(dir);
    if (len > 1e-4f && spd > 0.0f) {
        q += dir / len * spd * dt;
        world.resolveCircle(q, 0.22f, p.pos.y + 0.35f, p.pos.y + 1.7f, nullptr);
    }
    p.pos.x = q.x;
    p.pos.z = q.y;
    const float sup = world.supportHeight(q, 0.1f, p.pos.y + 0.35f);
    p.pos.y = sup >= p.pos.y ? sup : std::max(sup, p.pos.y - 4.0f * dt);
    p.speed = glm::length(q - before) / std::max(dt, 1e-4f);
    p.stuck = (spd > 0.3f && p.speed < spd * 0.3f) ? p.stuck + dt : 0.0f;
}

void PeopleSystem::step(Person& p, float dt, const glm::vec3& catPos, float catVis, float catSpeed, const World& world) {
    p.cooldown -= dt;
    p.timer -= dt;
    const glm::vec2 me(p.pos.x, p.pos.z), toCat = glm::vec2(catPos.x, catPos.z) - me;
    const float catD = glm::length(toCat), dy = catPos.y - p.pos.y;
    const glm::vec2 catDir = catD > 1e-4f ? toCat / catD : glm::vec2(0.0f, 1.0f);
    const glm::vec2 fwd(std::sin(p.yaw), std::cos(p.yaw));
    const bool calm = p.state == PersonState::Walk || p.state == PersonState::Pause || p.state == PersonState::Notice;

    // The kitten (or her dirt bike) shoots past close by.
    if (calm && catSpeed > 3.5f && catD < 1.6f && std::fabs(dy) < 1.0f) {
        p.state = PersonState::Startled;
        p.timer = 0.6f;
        say(PersonEvent::Startled, p);
    }

    // Spotting her: the closer, the more in plain view and the more in front, the likelier.
    auto lookForCat = [&]() {
        if (p.cooldown > 0.0f || catD > kSeeRange || std::fabs(dy) > 2.5f) return;
        const float front = glm::dot(fwd, catDir) > 0.3f ? 1.0f : 0.3f;
        const float chance = catVis * (1.0f - catD / kSeeRange) * front * 1.2f * (p.kind == PersonKind::Phone ? 0.4f : 1.0f);
        if (frand(p.rng) >= chance * dt) return;
        p.cooldown = frange(p.rng, 20.0f, 40.0f);
        if (p.catLover && p.kind != PersonKind::Jogger && std::fabs(dy) < 0.8f) {
            p.state = PersonState::Coax;
            p.timer = 10.0f;
            say(PersonEvent::Coaxing, p);
        } else {
            p.state = PersonState::Notice;
            p.timer = frange(p.rng, 1.2f, 2.5f);
        }
    };

    glm::vec2 moveDir(0.0f);
    float spd = 0.0f;
    bool faceCat = false;
    switch (p.state) {
    case PersonState::Walk:
    case PersonState::Hurry: {
        glm::vec2 a = nodes_[p.from].p, b = nodes_[p.to].p;
        float L = glm::length(b - a);
        glm::vec2 dir = L > 1e-4f ? (b - a) / L : fwd;
        float t = glm::dot(me - a, dir);
        if (t > L - 0.5f) {   // at the corner: straight on, round it or back
            const int n = nextNode(p);
            p.from = p.to;
            p.to = n;
            a = nodes_[p.from].p;
            b = nodes_[p.to].p;
            L = glm::length(b - a);
            dir = L > 1e-4f ? (b - a) / L : fwd;
            t = glm::dot(me - a, dir);
        }
        const glm::vec2 aim = a + dir * std::clamp(t + 2.0f, 0.0f, L) + rightOf(dir) * p.keepRight;
        moveDir = glm::normalize(aim - me);
        spd = p.state == PersonState::Hurry ? std::max(p.walkSpeed, 2.0f) : p.walkSpeed;
        if (p.state == PersonState::Hurry && p.timer <= 0.0f) p.state = PersonState::Walk;
        // Don't tread on the kitten.
        if (catD < 0.9f && std::fabs(dy) < 0.6f && glm::dot(toCat, moveDir) > 0.0f) {
            glm::vec2 side = rightOf(moveDir);
            if (glm::dot(side, toCat) > 0.0f) side = -side;
            moveDir = glm::normalize(moveDir + side * 1.3f);
        }
        // Step round other people.
        for (const Person& o : people_) {
            if (&o == &p) continue;
            const glm::vec2 d = me - glm::vec2(o.pos.x, o.pos.z);
            const float dd = glm::length(d);
            if (dd < 1.0f && dd > 1e-4f) moveDir += d / dd * (1.0f - dd) * 0.8f;
        }
        if (p.state == PersonState::Walk) {
            p.pauseIn -= dt;
            if (p.pauseIn <= 0.0f && p.kind != PersonKind::Jogger) {
                p.state = PersonState::Pause;
                p.timer = p.kind == PersonKind::Phone ? frange(p.rng, 4.0f, 10.0f) : frange(p.rng, 2.5f, 7.0f);
                p.pauseIn = frange(p.rng, 15.0f, 45.0f);
            }
            lookForCat();
        }
        break;
    }
    case PersonState::Pause:
        if (p.timer <= 0.0f) p.state = PersonState::Walk;
        lookForCat();
        break;
    case PersonState::Notice:
        if (p.timer <= 0.0f) p.state = PersonState::Walk;
        break;
    case PersonState::Coax:
        faceCat = true;
        if (catD < 1.05f && std::fabs(dy) < 0.6f) {
            p.state = PersonState::Reach;
            p.timer = 0.9f;
        } else if (catD > 10.0f || p.timer <= 0.0f) {
            p.state = PersonState::Walk;
            p.cooldown = 45.0f;
        }
        break;
    case PersonState::Reach:
        faceCat = true;
        if (p.timer <= 0.0f) {
            if (catD < 1.15f && std::fabs(dy) < 0.6f) {
                say(PersonEvent::Scooped, p, catDir * 3.5f);
                p.state = PersonState::Walk;
                p.cooldown = 90.0f;
            } else {
                p.state = PersonState::Coax;
                p.timer = 5.0f;
            }
        }
        break;
    case PersonState::Startled:
        moveDir = -catDir;
        spd = 2.2f;
        if (p.timer <= 0.0f) {
            p.state = PersonState::Hurry;
            p.timer = 3.0f;
        }
        break;
    }

    move(p, moveDir, spd, dt, world);
    if (p.stuck > 0.8f && p.stuck - dt <= 0.8f) p.keepRight = -p.keepRight;   // try the other side
    if (p.stuck > 2.5f) {                                                      // then turn back
        std::swap(p.from, p.to);
        p.keepRight = std::fabs(p.keepRight);
        p.stuck = 0.0f;
    }

    // Body and head.
    if (faceCat && catD > 0.05f) p.yaw = approachAngle(p.yaw, std::atan2(catDir.x, catDir.y), 4.0f * dt);
    else if (p.state == PersonState::Startled) {
    } else if (spd > 0.05f && glm::length(moveDir) > 1e-4f) p.yaw = approachAngle(p.yaw, std::atan2(moveDir.x, moveDir.y), 6.0f * dt);
    const bool watching = p.state == PersonState::Notice || p.state == PersonState::Coax || p.state == PersonState::Reach ||
                          p.state == PersonState::Startled;
    float wantYaw = 0.0f, wantPitch = p.kind == PersonKind::Phone && calm ? 0.5f : 0.05f;
    if (watching && catD > 0.05f) {
        wantYaw = std::clamp(std::remainder(std::atan2(catDir.x, catDir.y) - p.yaw, 2.0f * PI), -1.2f, 1.2f);
        const float eye = p.pos.y + p.height * 0.93f * (1.0f - 0.4f * p.crouch);
        wantPitch = std::clamp(std::atan2(eye - catPos.y, catD), -0.4f, 0.8f);
    } else if (p.state == PersonState::Pause && p.kind != PersonKind::Phone) {
        wantYaw = 0.6f * std::sin(p.timer * 0.9f);   // looking about
    }
    p.headYaw = expApproach(p.headYaw, wantYaw, 6.0f, dt);
    p.headPitch = expApproach(p.headPitch, wantPitch, 5.0f, dt);
    const bool low = p.state == PersonState::Coax || p.state == PersonState::Reach;
    p.crouch = expApproach(p.crouch, low ? 1.0f : 0.0f, 4.0f, dt);
    p.reach = expApproach(p.reach, p.state == PersonState::Reach ? 1.0f : 0.0f, 5.0f, dt);
    p.lookAt = catPos;
    const float D = (p.kind == PersonKind::Jogger && p.speed > 1.8f ? 2.3f : 1.45f) * p.height / 1.75f;
    p.phase = std::fmod(p.phase + p.speed * dt / D, 1.0f);
}

// ============================================================================
void PeopleSystem::update(float dt, float daylight, float dayTime, const glm::vec3& catPos, float catVis, float catSpeed,
                          const glm::vec3& camPos, const glm::vec3& camForward, const World& world) {
    stepFeeder(dt, dayTime, catPos, catVis, world);
    for (size_t i = food_.size(); i-- > 0;) {   // the kitten eats any pile she stands on
        const glm::vec2 d(food_[i].pos.x - catPos.x, food_[i].pos.z - catPos.z);
        if (glm::dot(d, d) < 0.35f * 0.35f && std::fabs(catPos.y - food_[i].pos.y) < 0.35f && catSpeed < 4.0f) {
            events_.push_back({PersonEvent::Ate, "", glm::vec2(0.0f), food_[i].left});
            food_.erase(food_.begin() + long(i));
        }
    }
    if (nodes_.empty()) return;
    chatCooldown_ -= dt;
    const size_t target = size_t(std::lround(float(kMaxPeople) * std::clamp(daylight, 0.0f, 1.0f)));
    if (!started_) {   // the first frame: people are already out and about, in view or not
        started_ = true;
        for (size_t tries = 0; people_.size() < target && tries < 4 * target; ++tries) spawn(camPos, camForward, true);
    }
    spawnTimer_ -= dt;
    if (people_.size() < target && spawnTimer_ <= 0.0f) {
        spawn(camPos, camForward, false);
        spawnTimer_ = 0.4f;
    }
    // People who wander far off, or (at dusk) any who are out of sight, go home.
    despawnTimer_ -= dt;
    glm::vec2 fwd(camForward.x, camForward.z);
    fwd = glm::length(fwd) > 1e-4f ? glm::normalize(fwd) : glm::vec2(0.0f, 1.0f);
    for (size_t i = people_.size(); i-- > 0;) {
        const Person& p = people_[i];
        const glm::vec2 d(p.pos.x - camPos.x, p.pos.z - camPos.z);
        const float dist = glm::length(d);
        const bool unseen = dist > 65.0f || (dist > 12.0f && glm::dot(d / std::max(dist, 1e-4f), fwd) < -0.2f) ||
                            (daylight < 0.05f && dist > 35.0f);   // after dark nobody can tell
        const bool busy = p.state == PersonState::Coax || p.state == PersonState::Reach;
        if (dist > 120.0f) {
            people_.erase(people_.begin() + long(i));
        } else if (people_.size() > target && unseen && !busy && despawnTimer_ <= 0.0f) {
            people_.erase(people_.begin() + long(i));
            despawnTimer_ = 0.5f;
        }
    }
    for (Person& p : people_) step(p, dt, catPos, catVis, catSpeed, world);
}

int PeopleSystem::swattedBy(const glm::vec3& catPos, float catYaw) {
    int hits = 0;
    const glm::vec2 fwd(std::sin(catYaw), std::cos(catYaw)), you(catPos.x, catPos.z);
    for (Person& p : people_) {
        const glm::vec2 d = glm::vec2(p.pos.x, p.pos.z) - you;
        const float dist = glm::length(d);
        if (dist > 1.1f || dist < 1e-4f || catPos.y < p.pos.y - 0.3f || catPos.y > p.pos.y + 1.0f) continue;
        if (glm::dot(d / dist, fwd) < 0.7071f) continue;
        ++hits;
        say(PersonEvent::Swatted, p);
        p.catLover = false;
        p.cooldown = 120.0f;
        p.state = PersonState::Hurry;
        p.timer = 5.0f;
        // Off the way they came if they were heading for her.
        const glm::vec2 dir = nodes_[p.to].p - nodes_[p.from].p;
        if (glm::dot(dir, -d) > 0.0f) std::swap(p.from, p.to);
    }
    if (feederOut_ && feeder_.cooldown <= 0.0f) {
        const glm::vec2 d = glm::vec2(feeder_.pos.x, feeder_.pos.z) - you;
        const float dist = glm::length(d);
        if (dist < 1.1f && dist > 1e-4f && glm::dot(d / dist, fwd) >= 0.7071f && catPos.y > feeder_.pos.y - 0.3f &&
            catPos.y < feeder_.pos.y + 1.0f) {
            ++hits;
            feeder_.cooldown = 10.0f;
            events_.push_back({PersonEvent::FeederSwatted, feeder_.desc, glm::vec2(0.0f)});
        }
    }
    return hits;
}

// ============================================================================
// Miss Maye: out at 0.31 each morning (once a day), round the block, back indoors.
void PeopleSystem::stepFeeder(float dt, float dayTime, const glm::vec3& catPos, float catVis, const World& world) {
    if (route_.size() < 2) return;
    if (lastDayTime_ >= 0.0f && dayTime < lastDayTime_ - 0.5f) ++day_;   // past midnight
    lastDayTime_ = dayTime;
    Person& f = feeder_;
    if (!feederOut_) {
        if (lastRoundDay_ == day_ || dayTime < 0.31f || dayTime > 0.45f) return;
        feederOut_ = true;
        feederGreeted_ = false;
        feederPorch_ = false;
        lastRoundDay_ = day_;
        feederWp_ = 1;
        feederDrop_ = 0.0f;
        f.pos = {route_[0].p.x, doorY_, route_[0].p.y};
        const glm::vec2 d = route_[1].p - route_[0].p;
        f.yaw = std::atan2(d.x, d.y);
        f.crouch = f.reach = 0.0f;
        f.timer = f.cooldown = 0.0f;
        f.stuck = 0.0f;
        if (glm::length(glm::vec2(catPos.x - f.pos.x, catPos.z - f.pos.z)) < 60.0f)
            events_.push_back({PersonEvent::FeederOut, f.desc, glm::vec2(0.0f)});
        return;
    }
    f.timer -= dt;
    f.cooldown -= dt;
    const glm::vec2 me(f.pos.x, f.pos.z), toCat = glm::vec2(catPos.x, catPos.z) - me;
    const float catD = glm::length(toCat), dy = catPos.y - f.pos.y;
    const glm::vec2 catDir = catD > 1e-4f ? toCat / catD : glm::vec2(0.0f, 1.0f);
    const glm::vec2 fwd(std::sin(f.yaw), std::cos(f.yaw));

    // She's always looking out for cats: a kitten in plain view nearby gets a hello.
    if (!feederGreeted_ && catD < 5.0f && std::fabs(dy) < 1.5f && catVis > 0.25f) {
        feederGreeted_ = true;
        f.timer = 2.5f;   // stops to say it
        events_.push_back({PersonEvent::FeederHello, f.desc, glm::vec2(0.0f)});
    }

    glm::vec2 moveDir(0.0f);
    float spd = 0.0f;
    if (feederDrop_ > 0.0f) {   // bending down with a scoop of kibble
        const float before = feederDrop_;
        feederDrop_ -= dt;
        if (before > 0.9f && feederDrop_ <= 0.9f) {
            if (feederPorch_) {   // a handful either side of the front walk, one for each of her cats
                const glm::vec2 spots[] = {{0.5f, -1.3f}, {-0.5f, -1.9f}, {0.5f, -2.6f}, {0.5f, 1.4f}, {-0.5f, 2.0f}};
                for (const glm::vec2& s : spots) {
                    const glm::vec2 at = me + s;
                    bool there = false;
                    for (const FoodPile& fp : food_) there |= glm::length(glm::vec2(fp.pos.x, fp.pos.z) - at) < 0.5f;
                    const float y = world.supportHeight(at, 0.1f, f.pos.y + 0.3f);
                    if (!there) food_.push_back({{at.x, y + 0.002f, at.y}, uint32_t(at.y * 977.0f + at.x * 131.0f) | 1u});
                }
            } else {
                const glm::vec2 at = me + fwd * 0.4f + glm::vec2(0.3f, 0.0f);   // toward the yards, off the walking line
                food_.push_back({{at.x, f.pos.y + 0.002f, at.y}, uint32_t(at.y * 977.0f) | 1u});
            }
        }
    } else if (f.timer <= 0.0f) {
        const Waypoint& w = route_[feederWp_];
        const glm::vec2 d = w.p - me;
        const float L = glm::length(d);
        if (L < 0.3f) {
            if (w.porch) {   // shake the bag: every cat in earshot comes running
                feederDrop_ = 1.8f;
                feederPorch_ = true;
                PersonEvent e{PersonEvent::FeederPorch, f.desc, glm::vec2(0.0f)};
                e.at = f.pos;
                e.heard = glm::length(glm::vec2(catPos.x - f.pos.x, catPos.z - f.pos.z)) < 40.0f;
                events_.push_back(e);
            }
            if (w.drop) {
                feederPorch_ = false;
                bool already = false;   // yesterday's pile still uneaten
                for (const FoodPile& fp : food_) already |= glm::length(glm::vec2(fp.pos.x, fp.pos.z) - w.p) < 4.0f;
                if (!already) feederDrop_ = 1.8f;
            }
            if (++feederWp_ >= route_.size()) {   // home: in she goes
                feederOut_ = false;
                return;
            }
        } else {
            // Follow the line from the last waypoint, so she comes back onto it after stepping round things.
            const glm::vec2 a = route_[feederWp_ - 1].p, ab = w.p - a;
            const float len = glm::length(ab);
            glm::vec2 aim = w.p;
            if (len > 1.0f) {
                const glm::vec2 u = ab / len;
                aim = a + u * std::min(len, glm::dot(me - a, u) + 1.5f);
            }
            moveDir = glm::length(aim - me) > 1e-3f ? glm::normalize(aim - me) : d / L;
            spd = f.walkSpeed;
            if (f.stuck > 0.4f) {   // a post or sign in the way: sidestep right, then left
                const glm::vec2 side = rightOf(moveDir) * (f.stuck < 2.0f ? 1.0f : -1.0f);
                moveDir = glm::normalize(moveDir * 0.4f + side);
            }
            if (catD < 0.9f && std::fabs(dy) < 0.6f && glm::dot(toCat, moveDir) > 0.0f) {   // mind the kitten
                glm::vec2 side = rightOf(moveDir);
                if (glm::dot(side, toCat) > 0.0f) side = -side;
                moveDir = glm::normalize(moveDir + side * 1.3f);
            }
        }
    }
    const float stuckBefore = f.stuck;
    move(f, moveDir, spd, dt, world);
    if (spd > 0.0f && stuckBefore > 0.4f && f.stuck <= 0.0f) f.stuck = std::max(0.0f, stuckBefore - dt);   // still stepping round it
    if (f.stuck > 3.5f) {   // wedged for good: hop a metre on toward the next waypoint
        const glm::vec2 w = route_[feederWp_].p, here(f.pos.x, f.pos.z);
        const glm::vec2 step = glm::length(w - here) > 1.0f ? glm::normalize(w - here) : w - here;
        f.pos.x += step.x;
        f.pos.z += step.y;
        f.stuck = 0.0f;
    }

    if (spd > 0.05f) f.yaw = approachAngle(f.yaw, std::atan2(moveDir.x, moveDir.y), 6.0f * dt);
    else if (f.timer > 0.0f && catD > 0.05f) f.yaw = approachAngle(f.yaw, std::atan2(catDir.x, catDir.y), 3.0f * dt);
    float wantYaw = 0.0f, wantPitch = feederDrop_ > 0.0f ? 0.6f : 0.05f;
    if (catD < 6.0f && catD > 0.05f && feederDrop_ <= 0.0f) {
        wantYaw = std::clamp(std::remainder(std::atan2(catDir.x, catDir.y) - f.yaw, 2.0f * PI), -1.2f, 1.2f);
        wantPitch = std::clamp(std::atan2(f.pos.y + f.height * 0.93f - catPos.y, catD), -0.4f, 0.8f);
    }
    f.headYaw = expApproach(f.headYaw, wantYaw, 5.0f, dt);
    f.headPitch = expApproach(f.headPitch, wantPitch, 5.0f, dt);
    f.crouch = expApproach(f.crouch, feederDrop_ > 0.0f ? 1.0f : 0.0f, 4.0f, dt);
    f.lookAt = catPos;
    f.phase = std::fmod(f.phase + f.speed * dt / (1.45f * f.height / 1.75f), 1.0f);
}

// ============================================================================
// The body: low-poly, about the scale of the houses. Legs are two-bone IK chains whose
// feet follow the gait (or plant for a crouch); arms swing opposite the legs.
void PeopleSystem::buildPerson(MeshBuilder& mb, const Person& p) const {
    const float s = p.height / 1.75f, w = p.build;
    const glm::mat4 root = glm::rotate(glm::translate(glm::mat4(1.0f), p.pos), p.yaw, glm::vec3(0, 1, 0));
    auto L = [&](const glm::vec3& v) { return glm::vec3(root * glm::vec4(v, 1.0f)); };
    const glm::vec4 skin(p.skin, 1.0f), shirt(p.shirt, 1.0f), pants(p.pants, 1.0f), shoes(p.shoes, 1.0f), hair(p.hair, 1.0f),
        hat(p.hat, 1.0f), dark = hexColor(0x1A1A1C);
    const bool jog = p.kind == PersonKind::Jogger && p.speed > 1.8f;
    const float amp = std::min(1.0f, p.speed / std::max(0.6f, p.walkSpeed * 0.8f));
    const float D = (jog ? 2.3f : 1.45f) * s * amp, c = p.crouch;
    const float bob = (jog ? 0.035f : 0.015f) * s * amp * std::cos(4.0f * PI * p.phase);
    const float hipY = (0.93f - 0.42f * c) * s + bob;
    const float lean = 0.04f + (jog ? 0.14f : 0.0f) + 0.6f * c;
    const float thigh = 0.45f * s, shin = 0.44f * s, ankle = 0.07f * s;

    // ---- Legs ----
    glm::vec3 kneeL[2];
    for (int k = 0; k < 2; ++k) {
        const float sg = k ? 1.0f : -1.0f;
        const glm::vec3 hip(sg * 0.095f * s * w, hipY, 0.0f);
        const float q = std::fmod(p.phase + (k ? 0.5f : 0.0f), 1.0f);
        float fz, fy = 0.0f;
        if (q < 0.5f) {
            fz = D * 0.25f - q * D;   // planted, sliding back under the body
        } else {
            const float u = (q - 0.5f) * 2.0f;
            fz = -D * 0.25f + u * D * 0.5f;
            fy = (jog ? 0.2f : 0.1f) * s * amp * std::sin(PI * u);
        }
        fz = glm::mix(fz, (k ? 0.2f : -0.04f) * s, c);
        fy *= 1.0f - c;
        glm::vec3 ft(sg * 0.105f * s * w, ankle + fy, fz);
        glm::vec3 d = ft - hip;
        float len = glm::length(d);
        const float maxL = (thigh + shin) * 0.999f;
        if (len > maxL) { ft = hip + d / len * maxL; d = ft - hip; len = maxL; }
        const glm::vec3 dn = d / len;
        const float along = (thigh * thigh - shin * shin + len * len) / (2.0f * len);
        const float h = std::sqrt(std::max(0.0f, thigh * thigh - along * along));
        glm::vec3 bend = glm::vec3(0, 0, 1) - dn * glm::dot(dn, glm::vec3(0, 0, 1));
        bend = glm::length(bend) > 1e-4f ? glm::normalize(bend) : glm::vec3(0, 0, 1);
        const glm::vec3 knee = hip + dn * along + bend * h;
        kneeL[k] = knee;
        mb.limb(L(hip), L(knee), 0.08f * s * w, 0.062f * s * w, pants, MAT_FLAT);
        mb.limb(L(knee), L(ft), 0.058f * s * w, 0.045f * s, p.shorts || p.skirt ? skin : pants, MAT_FLAT);
        if (p.shorts) mb.limb(L(knee + (hip - knee) * 0.35f), L(knee + (hip - knee) * 0.05f), 0.066f * s * w, 0.06f * s * w, skin, MAT_FLAT);
        mb.box(root * glm::translate(glm::mat4(1.0f), ft + glm::vec3(0.0f, -ankle * 0.55f, 0.05f * s)),
               glm::vec3(0.05f, 0.045f, 0.125f) * s, shoes, MAT_FLAT);
    }
    // Hips (and a skirt).
    mb.ellipsoid(root * glm::translate(glm::mat4(1.0f), glm::vec3(0, hipY + 0.03f * s, 0)), glm::vec3(0.165f * w, 0.1f, 0.115f * w) * s,
                 pants, MAT_FLAT, 8, 5);
    if (p.skirt)
        mb.cylinder(root * glm::translate(glm::mat4(1.0f), glm::vec3(0, hipY - 0.4f * s, 0.03f * s * c)) *
                        glm::rotate(glm::mat4(1.0f), 0.5f * c, glm::vec3(1, 0, 0)),
                    0.25f * s * w, 0.165f * s * w, 0.44f * s, pants, MAT_FLAT, 10);

    // ---- Torso ----
    const glm::mat4 torso = glm::translate(glm::mat4(1.0f), glm::vec3(0, hipY + 0.02f * s, 0)) *
                            glm::rotate(glm::mat4(1.0f), lean, glm::vec3(1, 0, 0));
    auto T = [&](const glm::vec3& v) { return glm::vec3(torso * glm::vec4(v, 1.0f)); };
    mb.cylinder(root * torso * glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, 1.0f, 0.62f)), 0.165f * s * w, 0.2f * s * w, 0.5f * s, shirt,
                MAT_FLAT, 10);
    mb.ellipsoid(root * torso * glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.46f * s, 0)), glm::vec3(0.2f * w, 0.1f, 0.125f * w) * s,
                 shirt, MAT_FLAT, 10, 6);
    const glm::vec3 neck = T(glm::vec3(0, 0.55f * s, 0.0f));

    // ---- Arms ----
    const glm::mat4 inv = glm::inverse(root);
    const glm::vec3 catLocal = glm::vec3(inv * glm::vec4(p.lookAt, 1.0f));
    glm::vec3 hands[2];
    for (int k = 0; k < 2; ++k) {
        const float sg = k ? 1.0f : -1.0f;
        const glm::vec3 sh = T(glm::vec3(sg * 0.205f * s * w, 0.47f * s, 0.0f));
        // Walking: swing opposite the legs.
        const float a = (jog ? 0.55f : 0.38f) * amp * std::cos(2.0f * PI * (p.phase + (k ? 0.0f : 0.5f)));
        float b = jog ? 1.45f : 0.22f + 0.12f * std::max(0.0f, a);
        float aa = a;
        float inward = 0.0f;
        if (p.kind == PersonKind::Phone && c < 0.5f && p.state != PersonState::Startled && p.state != PersonState::Hurry) {
            aa = 0.25f; b = 1.5f; inward = 0.6f;
        }
        const glm::vec3 out(sg * 0.03f * s, 0.0f, 0.0f);
        glm::vec3 elbow = sh + out + glm::vec3(0.0f, -std::cos(aa), std::sin(aa)) * 0.28f * s;
        glm::vec3 hand = elbow + glm::vec3(0.0f, -std::cos(aa + b), std::sin(aa + b)) * 0.26f * s;
        hand.x = glm::mix(hand.x, 0.0f, inward * 0.75f);
        elbow.x = glm::mix(elbow.x, sh.x, inward * 0.3f);
        if (c > 0.01f) {   // crouched: one hand on a knee, the other held out low (then reaching for her)
            glm::vec3 tgt = k ? glm::vec3(0.12f * s, 0.32f * s, 0.5f * s) : kneeL[0] + glm::vec3(0.02f, 0.06f, 0.06f) * s;
            if (k) tgt = glm::mix(tgt, catLocal + glm::vec3(0, 0.12f, 0), p.reach);
            glm::vec3 toT = tgt - sh;
            const float reachMax = 0.53f * s, dl = glm::length(toT);
            const glm::vec3 handC = dl > reachMax ? sh + toT / dl * reachMax : tgt;
            const glm::vec3 elbowC = (sh + handC) * 0.5f + glm::vec3(sg * 0.06f * s, -0.05f * s, 0.0f);
            hand = glm::mix(hand, handC, c);
            elbow = glm::mix(elbow, elbowC, c);
        }
        hands[k] = hand;
        const glm::vec3 sleeveEnd = p.longSleeves ? elbow : sh + (elbow - sh) * 0.5f;
        mb.limb(L(sh), L(sleeveEnd), 0.058f * s * w, 0.052f * s * w, shirt, MAT_FLAT);
        if (!p.longSleeves) mb.limb(L(sleeveEnd), L(elbow), 0.045f * s, 0.042f * s, skin, MAT_FLAT);
        mb.limb(L(elbow), L(hand), 0.042f * s, 0.034f * s, p.longSleeves ? shirt : skin, MAT_FLAT);
        mb.ellipsoid(glm::translate(glm::mat4(1.0f), L(hand)), glm::vec3(0.04f, 0.048f, 0.04f) * s, skin, MAT_FLAT, 6, 4);
    }
    if (p.kind == PersonKind::Phone && c < 0.5f && p.state != PersonState::Startled && p.state != PersonState::Hurry)
        mb.box(root * glm::translate(glm::mat4(1.0f), (hands[0] + hands[1]) * 0.5f + glm::vec3(0, 0.04f * s, 0.01f)) *
                   glm::rotate(glm::mat4(1.0f), -0.6f, glm::vec3(1, 0, 0)),
               glm::vec3(0.036f, 0.07f, 0.006f) * s, dark, MAT_FLAT);
    if (p.tote) {
        const glm::vec3 sh = T(glm::vec3(-0.2f * s * w, 0.47f * s, 0.0f));
        const glm::vec3 bag(-0.27f * s * w, hipY + 0.02f * s, 0.02f * s);
        mb.box(root * glm::translate(glm::mat4(1.0f), bag), glm::vec3(0.035f, 0.15f, 0.14f) * s, hexColor(0xD8CBA8), MAT_FLAT);
        mb.beam(L(sh), L(bag + glm::vec3(0, 0.14f * s, 0)), 0.02f * s, hexColor(0xD8CBA8), MAT_FLAT);
    }

    // ---- Head ----
    mb.limb(L(neck - glm::vec3(0, 0.03f * s, 0)), L(neck + glm::vec3(0, 0.07f * s, 0)), 0.05f * s, 0.045f * s, skin, MAT_FLAT);
    const glm::vec3 hc = neck + glm::vec3(0, 0.17f * s, 0.01f * s);
    const glm::mat4 head = root * glm::translate(glm::mat4(1.0f), hc) * glm::rotate(glm::mat4(1.0f), p.headYaw, glm::vec3(0, 1, 0)) *
                           glm::rotate(glm::mat4(1.0f), p.headPitch, glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(s));
    auto H = [&](const glm::vec3& v) { return head * glm::translate(glm::mat4(1.0f), v); };
    mb.ellipsoid(head, glm::vec3(0.095f, 0.115f, 0.105f), skin, MAT_FLAT, 10, 7);
    mb.box(H({0.0f, -0.01f, 0.1f}), glm::vec3(0.014f, 0.024f, 0.018f), glm::vec4(p.skin * 0.93f, 1.0f), MAT_FLAT);
    if (p.sunglasses) {
        mb.box(H({0.0f, 0.022f, 0.094f}), glm::vec3(0.082f, 0.02f, 0.012f), dark, MAT_FLAT);
    } else {
        for (float x : {-0.036f, 0.036f}) mb.box(H({x, 0.022f, 0.097f}), glm::vec3(0.012f, 0.01f, 0.006f), dark, MAT_FLAT);
    }
    switch (p.hairStyle) {
    case HairStyle::Short:
        mb.ellipsoid(H({0.0f, 0.045f, -0.025f}), glm::vec3(0.102f, 0.09f, 0.104f), hair, MAT_FLAT, 10, 6);
        break;
    case HairStyle::Long:
        mb.ellipsoid(H({0.0f, 0.045f, -0.025f}), glm::vec3(0.104f, 0.092f, 0.106f), hair, MAT_FLAT, 10, 6);
        mb.box(H({0.0f, -0.075f, -0.07f}), glm::vec3(0.092f, 0.13f, 0.04f), hair, MAT_FLAT);
        break;
    case HairStyle::Bun:
        mb.ellipsoid(H({0.0f, 0.045f, -0.025f}), glm::vec3(0.102f, 0.09f, 0.104f), hair, MAT_FLAT, 10, 6);
        mb.ellipsoid(H({0.0f, 0.105f, -0.075f}), glm::vec3(0.048f), hair, MAT_FLAT, 6, 4);
        break;
    case HairStyle::Afro:
        mb.ellipsoid(H({0.0f, 0.06f, -0.03f}), glm::vec3(0.145f, 0.125f, 0.135f), hair, MAT_FLAT, 10, 6);
        break;
    case HairStyle::Bald:
        break;
    }
    if (p.hatStyle == HatStyle::Cap) {
        mb.ellipsoid(H({0.0f, 0.06f, -0.012f}), glm::vec3(0.108f, 0.075f, 0.114f), hat, MAT_FLAT, 10, 5);
        mb.box(H({0.0f, 0.05f, 0.125f}), glm::vec3(0.08f, 0.008f, 0.06f), hat, MAT_FLAT);
    } else if (p.hatStyle == HatStyle::SunHat) {
        const glm::vec4 straw = hexColor(0xD8C08A);
        mb.cylinder(H({0.0f, 0.055f, -0.01f}), 0.21f, 0.21f, 0.012f, straw, MAT_FLAT, 14);
        mb.cylinder(H({0.0f, 0.06f, -0.01f}), 0.105f, 0.09f, 0.09f, straw, MAT_FLAT, 12);
        mb.cylinder(H({0.0f, 0.07f, -0.01f}), 0.107f, 0.104f, 0.02f, hat, MAT_FLAT, 12);
    }
}

void PeopleSystem::buildOpaque(MeshBuilder& mb, const glm::vec3& camPos) const {
    for (const Person& p : people_) {
        const glm::vec3 d = p.pos - camPos;
        if (glm::dot(d, d) > 120.0f * 120.0f) continue;
        buildPerson(mb, p);
    }
    if (feederOut_ && glm::length(feeder_.pos - camPos) < 120.0f) buildPerson(mb, feeder_);
    // Kibble: a little brown heap with a few stray pieces round it.
    const glm::vec4 kib[3] = {hexColor(0x8A5A2B), hexColor(0x6E4320), hexColor(0xA06A35)};
    for (const FoodPile& f : food_) {
        if (glm::length(f.pos - camPos) > 60.0f) continue;
        const float m = std::sqrt(std::max(f.left, 0.0f));   // a half-eaten heap is lower and narrower
        mb.ellipsoid(glm::translate(glm::mat4(1.0f), f.pos), glm::vec3(0.11f * m, 0.045f * m, 0.11f * m), kib[0], MAT_DIRT, 8, 4);
        uint32_t s = f.seed;
        for (int i = 0; i < 20; ++i) {
            const float a = frange(s, 0.0f, 2.0f * PI), r = i < 12 ? frange(s, 0.0f, 0.09f) : frange(s, 0.11f, 0.2f);
            if (i < 12 && float(i) >= 12.0f * f.left) continue;   // pieces off the top go first
            const float y = i < 12 ? 0.033f * (1.0f - r / 0.1f) + 0.01f : 0.007f;
            mb.ellipsoid(glm::translate(glm::mat4(1.0f), f.pos + glm::vec3(std::cos(a) * r, y, std::sin(a) * r)), glm::vec3(0.013f, 0.009f, 0.013f),
                         kib[i % 3], MAT_FLAT, 5, 3);
        }
    }
}

void PeopleSystem::buildShadows(MeshBuilder& transparent, const glm::vec3& camPos) const {
    for (const Person& p : people_) {
        const glm::vec3 d = p.pos - camPos;
        if (glm::dot(d, d) > 70.0f * 70.0f) continue;
        transparent.billboard({p.pos.x, p.pos.y + 0.013f, p.pos.z}, {1, 0, 0}, {0, 0, 1}, 0.34f * p.height / 1.75f,
                              {0, 0, 0, 0.4f}, MAT_SHADOW);
    }
    if (feederOut_ && glm::length(feeder_.pos - camPos) < 70.0f)
        transparent.billboard({feeder_.pos.x, feeder_.pos.y + 0.013f, feeder_.pos.z}, {1, 0, 0}, {0, 0, 1}, 0.34f * feeder_.height / 1.75f,
                              {0, 0, 0, 0.4f}, MAT_SHADOW);
}

} // namespace catops
