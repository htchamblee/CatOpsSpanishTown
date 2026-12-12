// game.h - owns the window and every subsystem; runs the main loop.
//
// Frame flow:
//   poll input -> fixed-step simulation (player, tools, effects, camera)
//   -> build dynamic meshes (cat, smoke, toys, overlay) -> renderer.drawFrame()
//
// FUTURE(NPCs/AI): an NpcSystem (dogs, humans, other cats) updates after the
//   player and reads Player::vis / Player::noise for perception checks.
// FUTURE(COMBAT): a CombatSystem consumes Stats::attackMult and storedAttackBonus.
// FUTURE(ADOPTION): when a human catches the cat, switch to an AdoptionEscape
//   minigame state (see GameState below) instead of game over.
// FUTURE(STORY): quest flags (find Mom, stop the Shoppes at Spanish Town mall).
#pragma once

#include "camera.h"
#include "effects.h"
#include "bike.h"
#include "cats.h"
#include "npc.h"
#include "people.h"
#include "input.h"
#include "inventory.h"
#include "mesh.h"
#include "player.h"
#include "renderer.h"
#include "world.h"

#include <string>

struct GLFWwindow;

namespace catops {

struct Options {
    int width = 1280, height = 720;
    bool fullscreen = false;
    bool validation = false;
    bool demo = false;       // scripted attract mode (also used for automated smoke tests)
    long maxFrames = 0;      // 0 = run until closed
    bool customSpawn = false; // --spawn X Z YAWDEG (dev/testing)
    float spawnX = 0.0f, spawnZ = 0.0f, spawnYawDeg = 0.0f;
    int maxParticles = 2000; // 0 = default cap, reduces particle pool for low-resource mode
    float startTime = -1.0f; // dev: time of day to start at (0 midnight, 0.5 noon); < 0 = default
    bool startOnBike = false; // dev: --bike starts astride the dirt bike
};

enum class GameState { Playing /*, FUTURE: AdoptionEscape, Cutscene, Paused */ };

class Game {
public:
    int run(const Options& opt);

private:
    void update(float dt, bool firstSubstep);
    void render(float frameDt);
    void buildOverlay(MeshBuilder& ui);
    void say(const std::string& msg);
    PlayerInput gatherInput(bool first);
    void demoScript(PlayerInput& in, bool first);
    void toggleBike();
    ToolContext toolContext();

    static void onFramebufferResize(GLFWwindow* w, int, int);
    static void onScroll(GLFWwindow* w, double, double dy);
    static void onKey(GLFWwindow* w, int key, int scancode, int action, int mods);

    Options opt_;
    GLFWwindow* window_ = nullptr;
    Renderer renderer_;
    Input input_;
    World world_;
    Player player_;
    ChaseCamera camera_;
    Inventory inventory_;
    Effects effects_;
    NpcSystem npc_;
    CatSystem cats_;
    PeopleSystem people_;
    DirtBike bike_;
    bool bikeUnlocked_ = true;     // FUTURE(SECRET): false until the player finds the bike
    float exhaustAccum_ = 0.0f;
    GameState state_ = GameState::Playing;

    MeshBuilder dynOpaque_, dynTransparent_, ui_;
    std::vector<DrawItem> staticDraws_;   // this frame's visible static-world draws
    CullStats cullStats_;
    static constexpr float kDetailDistance = 70.0f;  // detail layer (props, sign text, grass) cut-off
    float time_ = 0.0f;
    float fps_ = 0.0f;
    bool showOverlay_ = true;
    std::string message_;
    float messageTimer_ = 0.0f;
    bool pendingLight_ = false, pendingExhale_ = false;
    float wispAccum_ = 0.0f, sparkleAccum_ = 0.0f;
    float demoTime_ = 0.0f;
    float dayTime_ = 0.3f;  // 0..1 full day cycle (16 minutes real time); 0 = midnight, 0.5 = noon
    bool clickConsumed_ = false;   // this frame's left click recaptured the mouse
    bool grabHeld_ = false;        // the left button is still down from the click that grabbed the mouse
    int demoStep_ = 0;
};

} // namespace catops
