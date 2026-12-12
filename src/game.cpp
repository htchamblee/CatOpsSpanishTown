// game.cpp - main loop, input mapping, dynamic mesh assembly and the debug overlay.
#include "game.h"
#include "text.h"

#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace catops {

namespace {
const float PI = 3.14159265f;
const glm::vec3 kSunDir = glm::normalize(glm::vec3(-0.45f, 0.78f, 0.42f));   // afternoon sun from the south-west
const float kFog = 0.0016f;
// Day/night cycle (full cycle = kDayLength real seconds).
// Returns sun direction (y < 0 = below horizon = night) and sky color.
static glm::vec3 computeSunDir(float dayTime) {
    float angle = dayTime * 2.0f * PI;
    float elevation = -cosf(angle);   // starts at -1 (midnight), peaks at 1 (noon)
    glm::vec3 dir(-sinf(angle) * 0.6f, elevation, -0.45f);
    return glm::normalize(dir);
}

static glm::vec3 computeSkyColor(float dayTime) {
    float elev = -cosf(dayTime * 2.0f * PI);
    // Use same transition as dayFactor so sky and ambient dim together.
    float t = std::clamp((elev + 0.08f) / 0.16f, 0.0f, 1.0f);
    glm::vec3 night(0.03f, 0.03f, 0.06f);
    glm::vec3 day(0.45f, 0.6f, 0.88f);
    return glm::mix(night, day, t);
}
const float kFixedStep = 1.0f / 120.0f;
const float kDayLength = 960.0f;   // seconds of play per full day (16 minutes)
} // namespace

void Game::onFramebufferResize(GLFWwindow* w, int, int) {
    static_cast<Game*>(glfwGetWindowUserPointer(w))->renderer_.notifyResized();
}
void Game::onScroll(GLFWwindow* w, double, double dy) {
    static_cast<Game*>(glfwGetWindowUserPointer(w))->input_.addScroll(dy);
}

void Game::onKey(GLFWwindow* w, int key, int, int action, int) {
    if (action == GLFW_PRESS) static_cast<Game*>(glfwGetWindowUserPointer(w))->input_.latchKey(key);
}

void Game::say(const std::string& msg) {
    message_ = msg;
    messageTimer_ = 4.5f;
    std::printf("[cat] %s\n", msg.c_str());
}

ToolContext Game::toolContext() {
    return ToolContext{player_, effects_, world_, camera_.forward(), [this](const std::string& m) { say(m); }};
}

// ============================================================================
int Game::run(const Options& opt) {
    opt_ = opt;
    if (!glfwInit()) throw std::runtime_error("glfwInit failed");
    if (!glfwVulkanSupported()) throw std::runtime_error("GLFW reports no Vulkan loader/driver");
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    GLFWmonitor* mon = opt.fullscreen ? glfwGetPrimaryMonitor() : nullptr;
    window_ = glfwCreateWindow(opt.width, opt.height, "CatOps: Spanish Town", mon, nullptr);
    if (!window_) throw std::runtime_error("glfwCreateWindow failed");
    glfwSetWindowUserPointer(window_, this);
    glfwSetFramebufferSizeCallback(window_, onFramebufferResize);
    glfwSetScrollCallback(window_, onScroll);
    glfwSetKeyCallback(window_, onKey);

    world_.build();
    dayTime_ = opt.demo ? 0.5f : 0.3f;   // start mid-morning (demo: frozen at noon)
    if (opt.startTime >= 0.0f) dayTime_ = std::fmod(opt.startTime, 1.0f);
    npc_.loadDogs(world_.dogs());
    cats_.spawn(world_);
    people_.init(world_);
    effects_.setMaxParticles(opt_.maxParticles);
    renderer_.init(window_, opt.validation);
    renderer_.uploadScene(world_.scene());
    input_.init(window_);
    glm::vec3 spawn = world_.spawnPoint();
    float spawnYaw = world_.spawnYaw();
    if (opt.customSpawn) {
        spawn = {opt.spawnX, 0.0f, opt.spawnZ};
        spawn.y = world_.supportHeight({spawn.x, spawn.z}, 0.1f, 0.5f);   // ground level, not rooftops
        spawnYaw = glm::radians(opt.spawnYawDeg);
    }
    player_.reset(spawn, spawnYaw);
    camera_.yaw = spawnYaw + PI;
    if (opt.startOnBike && bikeUnlocked_) toggleBike();
    say("N 8th Street, Spanish Town. Mom's out there somewhere. Stay feral.");
    std::printf("[npc] dogs: %zu  cats: %zu  sidewalk nodes: %zu\n", npc_.count(), cats_.count(), people_.nodeCount());

    double last = glfwGetTime(), fpsTimer = 0.0;
    long frames = 0, fpsFrames = 0;
    while (!glfwWindowShouldClose(window_)) {
        glfwPollEvents();
        input_.update();
        double now = glfwGetTime();
        float realDt = float(now - last);
        float dt = std::min(realDt, 0.1f);
        last = now;
        if (opt_.demo) dt = 1.0f / 60.0f;   // deterministic attract mode

        // System keys
        if (input_.pressed(GLFW_KEY_ESCAPE)) {
            if (input_.captured()) input_.setCaptured(false);
            else glfwSetWindowShouldClose(window_, GLFW_TRUE);
        }
        clickConsumed_ = false;
        if (!input_.captured() && input_.mousePressed(GLFW_MOUSE_BUTTON_LEFT)) {
            input_.setCaptured(true);
            clickConsumed_ = true;   // this click only grabs the mouse
            grabHeld_ = true;        // ...and holding it on afterwards is not a wheelie
        }
        if (!input_.mouseDown(GLFW_MOUSE_BUTTON_LEFT)) grabHeld_ = false;
        if (input_.pressed(GLFW_KEY_F1)) showOverlay_ = !showOverlay_;
        if (input_.pressed(GLFW_KEY_F2)) camera_.overview = (camera_.overview + 1) % 3;   // map views of the block

        // Fixed-step simulation keeps physics stable and frame-rate independent.
        int steps = std::max(1, int(std::ceil(dt / kFixedStep)));
        float h = dt / float(steps);
        for (int i = 0; i < steps; ++i) update(h, i == 0);
        render(dt);

        ++frames;
        ++fpsFrames;
        fpsTimer += realDt;
        if (fpsTimer >= 0.5) {
            fps_ = float(fpsFrames / fpsTimer);
            fpsFrames = 0;
            fpsTimer = 0.0;
        }
        if (opt_.maxFrames > 0 && frames >= opt_.maxFrames) break;
    }
    renderer_.shutdown();
    glfwDestroyWindow(window_);
    glfwTerminate();
    return 0;
}

// ============================================================================
PlayerInput Game::gatherInput(bool first) {
    PlayerInput in;
    if (input_.down(GLFW_KEY_W)) in.move.y += 1.0f;
    if (input_.down(GLFW_KEY_S)) in.move.y -= 1.0f;
    if (input_.down(GLFW_KEY_D)) in.move.x += 1.0f;
    if (input_.down(GLFW_KEY_A)) in.move.x -= 1.0f;
    if (glm::length(in.move) > 1.0f) in.move = glm::normalize(in.move);
    in.sprint = input_.down(GLFW_KEY_LEFT_SHIFT) || input_.down(GLFW_KEY_RIGHT_SHIFT);
    in.crouchHeld = input_.down(GLFW_KEY_LEFT_CONTROL) || input_.down(GLFW_KEY_RIGHT_CONTROL);
    in.crouchToggle = first && input_.pressed(GLFW_KEY_C);
    in.jump = first && input_.pressed(GLFW_KEY_SPACE);
    in.camForward = camera_.flatForward();
    in.camRight = camera_.flatRight();
    return in;
}

// Scripted attract mode: walks, sneaks, smokes, sprints, jumps and uses tools.
void Game::demoScript(PlayerInput& in, bool first) {
    float t = demoTime_;
    in = PlayerInput{};
    in.camForward = camera_.flatForward();
    in.camRight = camera_.flatRight();
    if (t < 2.5f) in.move.y = 1.0f;
    else if (t < 4.5f) { in.move.y = 1.0f; in.crouchHeld = true; }
    else if (t < 13.0f) { /* smoking */ }
    else if (t < 15.5f) { in.move = {0.3f, 1.0f}; in.sprint = true; }   // Shift: sprint on
    else if (t < 15.6f) in.move.y = 0.6f;                                  // release Shift...
    else if (t < 15.7f) { in.move.y = 0.6f; in.sprint = true; }           // ...and tap it again: sprint off
    else if (t < 17.0f) in.move.y = 0.6f;
    camera_.yaw += (t > 4.5f && t < 13.0f ? 0.25f : 0.0f) * kFixedStep;   // slow orbit while smoking

    if (!first) return;
    auto at = [&](int step, float when) { return demoStep_ == step && t >= when; };
    ToolContext ctx = toolContext();
    if (at(0, 5.0f)) { inventory_.smoke(ctx); ++demoStep_; }
    else if (at(1, 14.5f)) { in.jump = true; ++demoStep_; }
    else if (at(2, 16.0f)) { while (inventory_.current().id != ToolId::ToyMouse) inventory_.cycle(1); inventory_.useCurrent(ctx); ++demoStep_; }
    else if (at(3, 17.0f)) { while (inventory_.current().id != ToolId::Grime) inventory_.cycle(1); ++demoStep_; inventory_.useCurrent(ctx); }
    else if (at(4, 18.0f)) { inventory_.useCurrent(ctx); ++demoStep_; }   // soot
    else if (at(5, 19.0f)) { while (inventory_.current().id != ToolId::Catnip) inventory_.cycle(1); inventory_.useCurrent(ctx); ++demoStep_; }
}

// The dirt bike (B): hop off where you are, climb back on when close, or summon it.
void Game::toggleBike() {
    if (bike_.ridden) {
        if (!bike_.grounded) return;
        bike_.ridden = false;
        bike_.speed = 0.0f;   // she hits the brake and puts the stand down
        glm::vec3 right(-std::cos(bike_.yaw), 0.0f, std::sin(bike_.yaw));
        glm::vec2 p(bike_.pos.x + right.x * 0.42f, bike_.pos.z + right.z * 0.42f);
        world_.resolveCircle(p, 0.13f, bike_.pos.y + 0.22f, bike_.pos.y + 0.28f, nullptr);
        player_.dismount({p.x, world_.supportHeight(p, 0.1f, bike_.pos.y + 0.22f), p.y}, bike_.yaw);
        say("You kick the stand down and hop off.");
        return;
    }
    if (!player_.canAct()) return;
    glm::vec2 d(bike_.pos.x - player_.pos.x, bike_.pos.z - player_.pos.z);
    if (bike_.placed && glm::length(d) < 1.5f && std::fabs(bike_.pos.y - player_.pos.y) < 0.6f) {
        bike_.ridden = true;
        say("Back in the saddle.");
    } else {
        bike_.place(player_.pos, player_.yaw, world_);
        bike_.ridden = true;
        say("A cat-sized dirt bike. Don't ask where it came from. (W/S throttle, A/D steer, Shift boost, B hop off)");
    }
}

void Game::update(float dt, bool first) {
    if (state_ != GameState::Playing) return;   // FUTURE(ADOPTION): AdoptionEscape / Cutscene states update here
    time_ += dt;
    if (opt_.demo) demoTime_ += dt;
    if (!opt_.demo) dayTime_ = std::fmod(dayTime_ + dt / kDayLength, 1.0f);
    if (first) camera_.look(input_.mouseDelta());

    PlayerInput in = gatherInput(first);
    if (opt_.demo) demoScript(in, first);

    ToolContext ctx = toolContext();
    if (first && !opt_.demo) {
        if (input_.pressed(GLFW_KEY_Q)) inventory_.cycle(1);
        if (input_.scroll() > 0.0f) inventory_.cycle(-1);
        if (input_.scroll() < 0.0f) inventory_.cycle(1);
        if (input_.pressed(GLFW_KEY_E)) inventory_.useCurrent(ctx);
        if (input_.pressed(GLFW_KEY_F)) inventory_.smoke(ctx);
    }

    // Dirt bike: B summons it and climbs on, B again hops off (it stays parked), B near it climbs back on.
    if (first && !opt_.demo && bikeUnlocked_ && input_.pressed(GLFW_KEY_B)) toggleBike();
    if (bike_.ridden) {
        BikeInput bi;
        bi.throttle = in.move.y;
        bi.steer = in.move.x;
        bi.boost = in.sprint;
        bi.jump = in.jump;
        bi.wheelie = input_.captured() && !grabHeld_ && input_.mouseDown(GLFW_MOUSE_BUTTON_LEFT);
        bike_.update(dt, bi, world_);
        player_.ride(dt, time_, bike_.riderRoot(), bike_.yaw, bike_.lean, bike_.totalPitch(), bike_.velocity(), bike_.pos.y, world_);
        if (bike_.landSpeed > 4.0f) effects_.dustBurst(bike_.pos, glm::vec3(0.6f, 0.56f, 0.48f));
        if (bike_.frontSlam > 0.0f && std::fabs(bike_.speed) > 4.0f) effects_.dustBurst(bike_.frontWheelBottom(), glm::vec3(0.6f, 0.56f, 0.48f));
    } else {
        if (bike_.placed) bike_.update(dt, BikeInput{}, world_);   // parked (or coasting to a stop)
        player_.update(dt, time_, in, world_);
    }
    inventory_.update(dt, ctx);
    npc_.update(dt, player_.pos, world_);
    npc_.reactToCat(player_.pos, glm::length(player_.vel), player_.noise);
    cats_.update(dt, player_.pos, player_.vis.value, player_.noise, glm::length(glm::vec2(player_.vel.x, player_.vel.z)),
                 npc_.dogs(), people_.food(), world_);
    {   // people are out while the sun is well up
        const float elev = -std::cos(dayTime_ * 2.0f * PI);
        const float daylight = std::clamp((elev - 0.1f) / 0.3f, 0.0f, 1.0f);
        people_.update(dt, daylight, dayTime_, player_.pos, player_.vis.value, glm::length(glm::vec2(player_.vel.x, player_.vel.z)),
                       camera_.position(), camera_.forward(), world_);
    }
    for (const PersonEvent& e : people_.takeEvents()) {
        std::string who = e.desc;
        if (!who.empty()) who[0] = char(std::toupper(static_cast<unsigned char>(who[0])));
        switch (e.kind) {
        case PersonEvent::Coaxing: say(who + " crouches down: \"Here kitty-kitty!\""); break;
        case PersonEvent::Startled: say(who + " jumps out of your way. \"Whoa!\""); break;
        case PersonEvent::Swatted: say("\"Ow! Bad kitty!\" " + who + " hurries off."); break;
        case PersonEvent::FeederOut: say("Miss Maye steps out of 721 with a bag of kibble for the strays."); break;
        case PersonEvent::FeederHello: say("Miss Maye: \"Well, look at you, baby! Go on and eat, there's plenty.\""); break;
        case PersonEvent::FeederPorch:
            cats_.callToFood(e.at, 30.0f);
            if (e.heard) say("Miss Maye shakes the kibble bag on her front walk. \"Come on, babies!\" Black cats come running.");
            break;
        case PersonEvent::FeederSwatted: say("Miss Maye laughs: \"Feisty! Just like your mama.\""); break;
        case PersonEvent::Ate:
            say("You wolf down a little pile of kibble. Belly full.");
            player_.buffs.fed = std::min(180.0f, player_.buffs.fed + 60.0f * std::max(e.amount, 0.25f));
            break;
        case PersonEvent::Scooped:
            say(who + " scoops you up! You twist free and drop to the sidewalk.");
            player_.vel.x += e.push.x;
            player_.vel.z += e.push.y;
            player_.addAdrenaline(10.0f);
            effects_.dustBurst(player_.pos + glm::vec3(0, 0.2f, 0), glm::vec3(0.75f, 0.7f, 0.62f));
            break;
        }
    }
    for (const CatEvent& e : cats_.takeEvents()) {
        switch (e.kind) {
        case CatEvent::Greeted: say(e.name + " trills and bumps heads with you."); break;
        case CatEvent::Hissed: say(e.name + " puffs up and hisses. This is his turf."); break;
        case CatEvent::Yowled: say(e.name + " yowls and bolts. Rude."); break;
        case CatEvent::Eating: say(e.name + " is wolfing down Miss Maye's kibble."); break;
        case CatEvent::SwattedYou:
            say(e.name + " swats you across the ear!");
            player_.vel.x += e.push.x;
            player_.vel.z += e.push.y;
            player_.addAdrenaline(8.0f);
            effects_.dustBurst(player_.pos + glm::vec3(0, 0.2f, 0), glm::vec3(0.75f, 0.7f, 0.62f));
            break;
        }
    }

    // Left-click basic attack: claw swipe in a 90-degree arc in front of the cat.
    // The click that recaptures the mouse after Esc is not an attack.
    if (first && !clickConsumed_ && input_.captured() && input_.mousePressed(GLFW_MOUSE_BUTTON_LEFT) &&
        player_.attackCooldown_ <= 0.0f && player_.canAct()) {
        player_.attackCooldown_ = 0.3f;
        player_.startSwat();
        for (const DogHit& h : npc_.checkAttack(player_.pos, player_.yaw, player_.stats.attackMult)) {
            effects_.showDamage(h.pos, h.damage);
            effects_.dustBurst(h.pos - glm::vec3(0, 0.4f, 0), glm::vec3(0.9f, 0.4f, 0.15f));
            if (h.routed) say("The dog yelps and bolts. Nobody messes with the feral of 8th Street.");
        }
        cats_.swattedBy(player_.pos, player_.yaw);
        people_.swattedBy(player_.pos, player_.yaw);
    }

    pendingLight_ |= player_.evLightUp;
    pendingExhale_ |= player_.evExhale;
    if (player_.evLanded && player_.evLandSpeed > 4.0f)
        effects_.dustBurst(player_.pos, glm::vec3(0.6f, 0.56f, 0.48f));
    effects_.update(dt, world_);

    // Camera framing depends on what the cat is doing.
    if (player_.riding) {
        // Swing round behind the bike once it's moving; the mouse can still look around.
        float spd = std::fabs(bike_.speed);
        float want = bike_.yaw + (bike_.speed < -0.5f ? 0.0f : PI);
        float d = std::remainder(want - camera_.yaw, 2.0f * PI);
        camera_.yaw += d * (1.0f - std::exp(-dt * 2.2f * std::clamp(spd / 5.0f, 0.0f, 1.0f)));
        glm::vec3 f(bike_.pos.x, bike_.visY + 0.55f, bike_.pos.z);
        camera_.update(dt, f, 2.0f + std::min(spd, 30.0f) * 0.035f, world_);
        messageTimer_ = std::max(0.0f, messageTimer_ - dt);
        return;
    }
    float dist = 1.9f;
    if (player_.action == Action::Smoking) dist = 1.35f;
    else if (player_.climbing) dist = 2.3f;
    else if (player_.isSprinting()) dist = 2.4f;
    else if (player_.crouching) dist = 1.55f;
    glm::vec3 focus = player_.pose().pos + glm::vec3(0, player_.crouching ? 0.28f : 0.45f, 0);
    // Under a car / low porch: keep the camera's focus below the ceiling so it can look along the gap.
    float ceilY = world_.ceilingAbove({player_.pos.x, player_.pos.z}, 0.1f, player_.pos.y + 0.05f, player_.pos.y + 0.6f);
    if (ceilY < player_.pos.y + 0.6f) focus.y = std::min(focus.y, player_.pos.y + (ceilY - player_.pos.y) * 0.5f);
    camera_.update(dt, focus, dist, world_);

    messageTimer_ = std::max(0.0f, messageTimer_ - dt);
}

// ============================================================================
void Game::render(float frameDt) {
    dynOpaque_.clear();
    npc_.buildOpaque(dynOpaque_, time_);
    cats_.buildOpaque(dynOpaque_, time_, camera_.position());
    people_.buildOpaque(dynOpaque_, camera_.position());
    dynTransparent_.clear();
    ui_.clear();

    glm::mat4 view = camera_.view();
    glm::vec3 camRight(view[0][0], view[1][0], view[2][0]);
    glm::vec3 camUp(view[0][1], view[1][1], view[2][1]);

    CatPose pose = player_.pose();
    CatAttachments att = buildCatMesh(dynOpaque_, pose);
    if (bike_.placed) {
        bike_.buildMesh(dynOpaque_);
        if (bike_.ridden) {   // two-stroke smoke, thicker on the throttle
            exhaustAccum_ += frameDt * (3.0f + 25.0f * bike_.throttleNow);
            while (exhaustAccum_ >= 1.0f) { effects_.smokeWisp(bike_.exhaustTip()); exhaustAccum_ -= 1.0f; }
        }
    }
    glm::vec3 catFwd(std::sin(player_.yaw), 0.0f, std::cos(player_.yaw));

    // Scratching post prop materialises while in use (the cat travels light... ish).
    if (player_.action == Action::Scratching) {
        glm::vec3 b = player_.pos + catFwd * 0.3f;
        dynOpaque_.aabb(b + glm::vec3(-0.14f, 0, -0.14f), b + glm::vec3(0.14f, 0.03f, 0.14f), hexColor(0x9A7A5A), MAT_WOOD);
        dynOpaque_.cylinder(glm::translate(glm::mat4(1.0f), b + glm::vec3(0, 0.03f, 0)), 0.045f, 0.045f, 0.5f,
                            hexColor(0xC8B48A), MAT_DIRT, 8);
    }

    // Smoke & ember
    if (pose.cigarette) {
        wispAccum_ += frameDt * 14.0f;
        while (wispAccum_ >= 1.0f) { effects_.smokeWisp(att.cigTip); wispAccum_ -= 1.0f; }
        glm::vec3 ember = glm::mix(glm::vec3(1.0f, 0.3f, 0.05f), glm::vec3(1.0f, 0.7f, 0.25f), pose.ember);
        dynTransparent_.billboard(att.cigTip, camRight, camUp, 0.01f + 0.012f * pose.ember, glm::vec4(ember, 0.85f), MAT_EMBER);
    }
    if (pendingLight_) { effects_.lighterSpark(att.cigTip); pendingLight_ = false; }
    if (pendingExhale_) { effects_.smokePuff(att.mouth, glm::normalize(catFwd + glm::vec3(0, 0.6f, 0))); pendingExhale_ = false; }
    if (player_.buffs.catnip > 0.0f) {
        sparkleAccum_ += frameDt * 20.0f;
        while (sparkleAccum_ >= 1.0f) { effects_.sparkle(player_.pos, glm::vec3(0.6f, 1.0f, 0.3f)); sparkleAccum_ -= 1.0f; }
    }

    effects_.buildOpaque(dynOpaque_);

    // Blob shadows (cheap stand-in for real shadow mapping; FUTURE: shadow maps).
    {
        float above = std::max(0.0f, pose.pos.y - player_.groundY);
        float s = 0.22f * (1.0f - std::min(above, 2.0f) * 0.3f);
        glm::vec3 c(pose.pos.x, player_.groundY + 0.012f, pose.pos.z);
        if (!player_.riding) dynTransparent_.billboard(c, {1, 0, 0}, {0, 0, 1}, s, {0, 0, 0, 0.5f}, MAT_SHADOW);
        if (bike_.placed) {
            float g = world_.supportHeight({bike_.pos.x, bike_.pos.z}, 0.15f, bike_.pos.y + 0.05f);
            for (float t : {-0.2f, 0.0f, 0.2f})
                dynTransparent_.billboard(glm::vec3(bike_.pos.x, g + 0.012f, bike_.pos.z) + bike_.forward() * t, {1, 0, 0}, {0, 0, 1},
                                          0.15f, {0, 0, 0, 0.4f}, MAT_SHADOW);
        }
        cats_.buildShadows(dynTransparent_, camera_.position());
        people_.buildShadows(dynTransparent_, camera_.position());
        for (const ToyMouse& m : effects_.mice()) {
            float g = world_.supportHeight({m.pos.x, m.pos.z}, 0.03f, m.pos.y + 0.01f);
            dynTransparent_.billboard({m.pos.x, g + 0.012f, m.pos.z}, {1, 0, 0}, {0, 0, 1}, 0.06f, {0, 0, 0, 0.4f}, MAT_SHADOW);
        }
    }
    effects_.buildTransparent(dynTransparent_, camera_.position(), camRight, camUp);
    {   // window glass (the Capitol Grocery's storefront...) after the rest of the blended pass
        const auto& g = world_.glassVerts();
        dynTransparent_.verts.insert(dynTransparent_.verts.end(), g.begin(), g.end());
    }
    // Damage numbers as screen-space UI overlay.
    float dmgAspect = renderer_.height() > 0 ? float(renderer_.width()) / float(renderer_.height()) : 16.0f / 9.0f;
    effects_.buildDamageUI(ui_, camera_.projection(dmgAspect) * view, int(renderer_.width()), int(renderer_.height()));
    FrameParams fp;
    float aspect = renderer_.height() > 0 ? float(renderer_.width()) / float(renderer_.height()) : 16.0f / 9.0f;
    fp.viewProj = camera_.projection(aspect) * view;
    // Frustum-cull the static world per chunk; small props / sign text / grass only near the camera.
    cullScene(world_.scene(), fp.viewProj, camera_.position(), kDetailDistance, staticDraws_, &cullStats_);
    fp.staticDraws = &staticDraws_;
    if (showOverlay_) buildOverlay(ui_);

    fp.camPos = camera_.position();
    fp.sunDir = computeSunDir(dayTime_);
    fp.skyColor = computeSkyColor(dayTime_);
    // Fog thicker at dawn/dusk (low sun angle)
    float sunElev = -cosf(dayTime_ * 2.0f * PI);
    float fogBoost = std::max(0.0f, 1.0f - sunElev * 2.0f); fp.fogDensity = kFog * (0.5f + fogBoost * 0.8f);
    // Lamp intensity: bright at night (sun below horizon), dim during day
    float lampIntensity = glm::smoothstep(-0.3f, 0.3f, -sunElev) * 3.0f;
    fp.time = time_;
    fp.lampIntensity = lampIntensity;  // passed to shader as point light intensity
    fp.lamps = &world_.lamps();
    // sky.w = isUI flag: 0 for normal rendering, 1 for UI mode
    fp.opaque = &dynOpaque_.verts;
    fp.transparent = &dynTransparent_.verts;
    fp.ui = &ui_.verts;
    renderer_.drawFrame(fp);
}

// ============================================================================
// Minimal debug overlay: position, adrenaline, tool, visibility state.
// ============================================================================
void Game::buildOverlay(MeshBuilder& ui) {
    const float px = std::max(1.0f, std::round(float(renderer_.height()) / 720.0f * 2.0f));
    const float lh = kTextLineHeight * px;
    const glm::vec3 R(1, 0, 0), D(0, 1, 0);
    const glm::vec4 white(0.95f, 0.95f, 0.92f, 1.0f), pink(1.0f, 0.55f, 0.75f, 1.0f), dim(0.7f, 0.75f, 0.8f, 1.0f),
        yellow(1.0f, 0.85f, 0.35f, 1.0f);
    char buf[256];
    struct Line { std::string s; glm::vec4 c; };
    std::vector<Line> lines;
    const Player& p = player_;

    std::snprintf(buf, sizeof buf, "CATOPS: SPANISH TOWN  //  BATON ROUGE   %.0f FPS", fps_);
    lines.push_back({buf, pink});
    std::snprintf(buf, sizeof buf, "POS X %.2f  Y %.2f  Z %.2f   (%.0f M %s OF SPANISH TOWN RD, %.0f M %s OF N 8TH)", p.pos.x, p.pos.y,
                  p.pos.z, std::fabs(p.pos.z), p.pos.z >= 0.0f ? "SOUTH" : "NORTH", std::fabs(p.pos.x), p.pos.x >= 0.0f ? "EAST" : "WEST");
    lines.push_back({buf, white});
    std::snprintf(buf, sizeof buf, "SCENE CHUNKS %d/%d  DRAWS %d  INSTANCES %d  TRIS %.0fK", cullStats_.chunksVisible,
                  cullStats_.chunksTotal, cullStats_.draws, int(cullStats_.instances), double(cullStats_.triangles) / 1000.0);
    lines.push_back({buf, dim});
    std::snprintf(buf, sizeof buf, "PEOPLE OUT %zu  CATS %zu  DOGS %zu", people_.count(), cats_.count(), npc_.count());
    lines.push_back({buf, dim});

    std::string st;
    if (p.riding) { std::snprintf(buf, sizeof buf, "RIDING %.0f KM/H", std::fabs(bike_.speed) * 3.6f); st = buf; }
    else if (p.climbing) st = "CLIMBING";
    else if (p.action == Action::Smoking) st = "SMOKING";
    else if (p.action == Action::Scratching) st = "SCRATCHING";
    else if (p.action == Action::Picking) st = "PICKING LOCK";
    else if (!p.grounded) st = "AIRBORNE";
    else if (p.isSprinting()) st = "SPRINTING";
    else if (p.crouching) st = glm::length(glm::vec2(p.vel.x, p.vel.z)) > 0.1f ? "SNEAKING" : "CROUCHED";
    else st = glm::length(glm::vec2(p.vel.x, p.vel.z)) > 0.1f ? "WALKING" : "IDLE";
    if (p.sprinting && !p.isSprinting() && !p.crouching) st += " | SPRINT ON";
    if (p.wallPress) st += " | AGAINST WALL";
    if (p.vis.underCover) st += " | UNDER COVER";
    if (p.vis.inTallGrass) st += " | TALL GRASS";
    if (p.vis.inBush) st += " | IN BUSH";
    if (npc_.anyBarking()) st += " | DOG BARKING";
    lines.push_back({"STATE: " + st, white});

    int bars = int(std::round(p.stats.adrenaline / 5.0f));
    std::string bar(size_t(bars), '#');
    bar += std::string(size_t(20 - bars), '.');
    std::snprintf(buf, sizeof buf, "ADRENALINE %3.0f [%s]", p.stats.adrenaline, bar.c_str());
    lines.push_back({buf, p.stats.adrenaline > 60.0f ? yellow : white});

    std::string f;
    if (p.vis.crouched) f += " CROUCH";
    if (p.vis.inTallGrass) f += " GRASS";
    if (p.vis.inBush) f += " BUSH";
    if (p.vis.underCover) f += " COVER";
    if (p.vis.inShade) f += " SHADE";
    if (p.vis.inSun) f += " SUN";
    if (p.vis.againstWall) f += " WALL";
    std::snprintf(buf, sizeof buf, "VISIBILITY %.2f %-9s [%s ] CAMO %2.0f%%", p.vis.value, p.vis.label(), f.c_str(), p.vis.camo * 100.0f);
    glm::vec4 vc = p.vis.value < 0.2f ? glm::vec4(0.5f, 1.0f, 0.6f, 1) : (p.vis.value < 0.45f ? glm::vec4(0.75f, 1.0f, 0.6f, 1) :
                   (p.vis.value < 0.8f ? yellow : glm::vec4(1.0f, 0.5f, 0.4f, 1)));
    lines.push_back({buf, vc});
    std::snprintf(buf, sizeof buf, "NOISE %.2f   SPEED X%.2f   ATTACK X%.2f   STEALTH MOD X%.2f", p.noise, p.stats.speedMult,
                  p.stats.attackMult, p.stats.stealthMod);
    lines.push_back({buf, white});

    const ToolSlot& cur = inventory_.current();
    if (cur.count >= 0) std::snprintf(buf, sizeof buf, "TOOL: < %s X%d >", cur.name, cur.count);
    else std::snprintf(buf, sizeof buf, "TOOL: < %s >", cur.name);
    lines.push_back({buf, yellow});
    std::string inv = "INV:";
    for (const ToolSlot& s : inventory_.slots()) {
        inv += " ";
        inv += s.name;
        if (s.count >= 0) inv += " " + std::to_string(s.count);
        inv += " |";
    }
    inv.pop_back();
    lines.push_back({inv, dim});

    std::string buffs = "BUFFS:";
    if (p.buffs.catnip > 0) { std::snprintf(buf, sizeof buf, " CATNIP %.0fS", p.buffs.catnip); buffs += buf; }
    if (p.buffs.cool > 0) { std::snprintf(buf, sizeof buf, " COOL %.0fS", p.buffs.cool); buffs += buf; }
    if (p.buffs.fed > 0) { std::snprintf(buf, sizeof buf, " FED %.0fS", p.buffs.fed); buffs += buf; }
    if (p.buffs.grime != Grime::None) { std::snprintf(buf, sizeof buf, " FUR %s %.0fS", grimeName(p.buffs.grime), p.buffs.grimeTime); buffs += buf; }
    if (p.stats.storedAttackBonus > 0) { std::snprintf(buf, sizeof buf, " ATK BANK +%.2f", p.stats.storedAttackBonus); buffs += buf; }
    if (buffs.size() == 6) buffs += " NONE";
    lines.push_back({buffs, dim});

    // Context prompts
    std::string prompt;
    if (cur.id == ToolId::Hairpin && world_.nearestDoor(p.pos, 1.3f)) prompt = "[E] PICK LOCK";
    for (const Box& b : world_.boxes()) {
        if (!(b.flags & COL_CLIMBABLE) || p.climbing) continue;
        glm::vec2 q = glm::clamp(glm::vec2(p.pos.x, p.pos.z), glm::vec2(b.mn.x, b.mn.z), glm::vec2(b.mx.x, b.mx.z));
        if (glm::length(q - glm::vec2(p.pos.x, p.pos.z)) < Player::kRadius + 0.1f && p.pos.y < b.mx.y) {
            prompt += prompt.empty() ? "[SPACE] CLIMB TREE (FACE THE TRUNK)" : "   [SPACE] CLIMB TREE";
            break;
        }
    }
    if (p.climbing) prompt = "W/S CLIMB   A/D CIRCLE TRUNK   SPACE JUMP OFF";
    if (!prompt.empty()) lines.push_back({prompt, pink});
    if (messageTimer_ > 0.0f) lines.push_back({"> " + message_, glm::vec4(1.0f, 1.0f, 1.0f, std::min(1.0f, messageTimer_))});

    // Panel + text
    float w = 0.0f;
    for (const Line& l : lines) w = std::max(w, textWidth(l.s, px));
    float x0 = 10.0f, y0 = 10.0f, pad = 6.0f * px / 2.0f;
    glm::vec4 panel(0.05f, 0.04f, 0.08f, 0.55f);
    ui.quadUV({x0 - pad, y0 - pad, 0}, {x0 + w + pad, y0 - pad, 0}, {x0 + w + pad, y0 + lh * float(lines.size()) + pad, 0},
              {x0 - pad, y0 + lh * float(lines.size()) + pad, 0}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, panel, MAT_UNLIT);
    float y = y0;
    for (const Line& l : lines) {
        drawText(ui, {x0, y, 0}, R, D, px, l.s, l.c, MAT_UNLIT);
        y += lh;
    }

    // Controls footer
    std::string help = "WASD MOVE  MOUSE LOOK  SHIFT SPRINT  CTRL/C SNEAK  SPACE JUMP/CLIMB  E USE  Q/WHEEL TOOL  F SMOKE  F1 HUD  F2 MAP CAM  ESC";
    float hpx = std::max(1.0f, px - 1.0f);
    float hw = textWidth(help, hpx);
    float hy = float(renderer_.height()) - kTextLineHeight * hpx - 8.0f;
    ui.quadUV({4, hy - 4, 0}, {hw + 14, hy - 4, 0}, {hw + 14, hy + 8 * hpx + 2, 0}, {4, hy + 8 * hpx + 2, 0}, {0, 0}, {1, 0},
              {1, 1}, {0, 1}, panel, MAT_UNLIT);
    drawText(ui, {10, hy, 0}, R, D, hpx, help, dim, MAT_UNLIT);
    if (!input_.captured()) {
        std::string m = "MOUSE RELEASED - CLICK TO RESUME, ESC AGAIN TO QUIT";
        float mw = textWidth(m, px);
        drawText(ui, {(float(renderer_.width()) - mw) * 0.5f, float(renderer_.height()) * 0.5f, 0}, R, D, px, m, yellow, MAT_UNLIT);
    }
}

} // namespace catops
