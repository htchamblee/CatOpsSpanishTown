// player.h - the stray cat: movement, collision, stealth and stats.
#pragma once

#include "cat_model.h"
#include "world.h"

#include <glm/glm.hpp>
#include <string>
#include <vector>

namespace catops {

enum class Action { None, Smoking, Scratching, Picking };
enum class Grime { None, Dirt, Soot, Ash };

const char* grimeName(Grime g);
glm::vec3 grimeColor(Grime g);

struct PlayerInput {
    glm::vec2 move{0.0f};      // x = strafe right, y = forward (camera relative)
    bool sprint = false;
    bool crouchHeld = false;   // Ctrl (hold)
    bool crouchToggle = false; // C (toggle) - pressed this frame
    bool jump = false;         // pressed this frame
    glm::vec3 camForward{0, 0, -1};
    glm::vec3 camRight{1, 0, 0};
};

// Everything that feeds the visibility number, for the debug overlay.
struct Visibility {
    float value = 1.0f;          // 0 = invisible, 1 = plainly visible in open daylight
    bool crouched = false, inTallGrass = false, inBush = false, underCover = false;
    bool inShade = false, inSun = false, againstWall = false;
    float camo = 0.0f;           // 0..1 fur / backdrop colour match
    const char* label() const;
};

struct Stats {
    float adrenaline = 25.0f;    // 0..100
    float stealthMod = 1.0f;     // multiplies visibility (lower = sneakier)
    float speedMult = 1.0f;
    float attackMult = 1.0f;     // FUTURE(COMBAT): scales claw/bite damage
    float storedAttackBonus = 0.0f;  // banked by the scratching post
};

struct Buffs {
    float catnip = 0.0f;         // seconds remaining
    float cool = 0.0f;           // post-cigarette "cool" seconds remaining
    float fed = 0.0f;            // seconds of "well fed" left (kibble from Miss Odile)
    Grime grime = Grime::None;
    float grimeTime = 0.0f;      // seconds remaining
    static constexpr float kGrimeDuration = 75.0f;
};

class Player {
public:
    // Tunables (metres, seconds)
    static constexpr float kRadius = 0.15f;
    static constexpr float kStandH = 0.28f;
    static constexpr float kCrouchH = 0.16f;
    static constexpr float kStep = 0.22f;
    static constexpr float kMantle = 1.15f;
    static constexpr float kGravity = 14.0f;
    static constexpr float kSneak = 0.9f, kWalk = 1.7f, kSprint = 4.6f;
    static constexpr float kJump = 4.8f, kSprintJump = 5.3f;
    static constexpr float kClimbSpeed = 1.1f;

    void reset(const glm::vec3& pos, float yaw);
    void update(float dt, float time, const PlayerInput& in, World& world);

    // Dirt bike (bike.h). While riding, the bike drives and the cat sits on it: ride() replaces
    // update() each step. root/lean/pitch place her on the seat; vel and groundY come from the bike.
    void ride(float dt, float time, const glm::vec3& root, float bikeYaw, float lean, float pitch,
              const glm::vec3& bikeVel, float bikeGroundY, const World& world);
    // Hop off to 'at' (feet position), facing yaw.
    void dismount(const glm::vec3& at, float facing);

    // Actions (return false if the cat is busy / airborne)
    bool startSmoking();
    bool startScratching();
    bool startPicking(const glm::vec3& doorPos);
    bool canAct() const;
    // Claw swat (left click): plays the swat animation, alternating paws.
    void startSwat();
    bool swatting() const { return swatTime_ < kSwatDuration; }
    float swatProgress() const { return swatTime_ / kSwatDuration; }
    static constexpr float kSwatDuration = 0.32f;
    // Sprint toggle is on AND the cat is actually running (not standing, not crouched).
    bool isSprinting() const { return sprinting && speedNow_ > 0.1f && !crouching; }
    void applyGrime(Grime g);
    void addAdrenaline(float a);

    CatPose pose() const;

    // One-frame events for effects (cleared at the start of update()).
    bool evLightUp = false;      // lighter flick
    bool evExhale = false;       // big smoke puff
    bool evFinishedSmoke = false;
    bool evFinishedScratch = false;
    bool evFinishedPick = false;
    bool evLanded = false;
    float evLandSpeed = 0.0f;

    // ---- State (public for the debug overlay) ------------------------------
    glm::vec3 pos{0.0f}, vel{0.0f};
    float yaw = 0.0f;
    bool grounded = true, crouching = false, crouchToggled = false, sprinting = false;
    bool climbing = false, wallPress = false, riding = false;
    float height = kStandH;
    float groundY = 0.0f;        // support height below the cat (for the blob shadow)
    float noise = 0.0f;          // 0..1 - FUTURE(AI): feeds hearing checks
    Action action = Action::None;
    float actionTime = 0.0f;
    Stats stats;
    Buffs buffs;
    Visibility vis;
    glm::vec3 furBase{0.85f, 0.52f, 0.22f};   // ginger tabby
    glm::vec3 furNow{0.85f, 0.52f, 0.22f};

    // Combat
    float attackCooldown_ = 0.0f;  // seconds remaining until next attack allowed

    static constexpr float kSmokeDuration = 7.0f;
    static constexpr float kScratchDuration = 1.8f;
    static constexpr float kPickDuration = 2.2f;

private:
    void tickTimers(float dt, float time);   // buffs, grime, cooldowns, one-frame events
    void updateAction(float dt, const PlayerInput& in);
    void updateClimb(float dt, const PlayerInput& in, const World& world);
    void moveAndCollide(float dt, const glm::vec2& wish, const World& world);
    // Clamber onto a box the cat is pressed against (fence, porch, car). Returns true on success.
    bool tryMantle(const glm::vec2& wishDir, const World& world);
    void updateStats(float dt);
    void updateVisibility(const World& world);

    std::vector<Contact> contacts_;
    int climbBox_ = -1;
    float wallTimer_ = 0.0f;
    glm::vec2 wallNormal_{0.0f};
    float gaitPhase_ = 0.0f, speedNow_ = 0.0f;
    float time_ = 0.0f;
    float landNoise_ = 0.0f;
    float rideLean_ = 0.0f, ridePitch_ = 0.0f;
    float swatTime_ = 1e9f;          // time since the last swat started
    float swatSide_ = -1.0f;         // which front paw swats next flips each time
    bool shiftHeld_ = false;  // shift key state from previous frame (edge detect)
    float lungeSpeed_ = 0.0f; // temporary speed boost when lunging out of crouch
    bool crouchSuppressed_ = false;  // lunged while Ctrl held: ignore Ctrl until released
    glm::vec3 visualOffset_{0.0f};   // smooths discontinuities (step-ups, mantles)
};

} // namespace catops
