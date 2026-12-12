// cats.h - the neighbourhood's other cats: strays and porch cats that wander, loaf,
// groom, nap, greet the kitten, watch her warily, or hiss and swat at her. When they're
// hungry they go for Miss Maye's kibble piles (people.h) too.
//
// They reuse the player's cat model (cat_model.h) with their own coats and size.
// FUTURE(AI): Mom is out here somewhere; she would be one of these.
#pragma once

#include "cat_model.h"

#include <cstdint>
#include <string>
#include <vector>

namespace catops {

class World;
struct Dog;
struct FoodPile;

enum class CatTemper { Friendly, Skittish, Territorial };
enum class CatMood { Wander, Loaf, Groom, Nap, Greet, Watch, Hiss, Flee, Eat };

struct NpcCat {
    std::string name;
    CatTemper temper = CatTemper::Friendly;
    glm::vec3 home{0.0f};
    float roam = 12.0f;          // wander radius around home (m)

    glm::vec3 pos{0.0f};
    float yaw = 0.0f;            // 0 = facing +z, like the player
    float speed = 0.0f;
    float gaitPhase = 0.0f;

    CatMood mood = CatMood::Loaf;
    float moodTimer = 3.0f;
    glm::vec2 target{0.0f};      // wander goal
    glm::vec2 fleeDir{0.0f};
    float stuckTimer = 0.0f;

    float swatTime = 1e9f, swatSide = 1.0f, swatCooldown = 0.0f;
    float hitTimer = 0.0f;       // red flash after being swatted
    float grudge = 0.0f;         // seconds a swatted friendly cat stays wary
    float chatCooldown = 0.0f;   // seconds before this cat triggers another HUD message

    // Kibble (Miss Maye's piles): a hungry cat that smells one trots over and eats it.
    float full = 0.0f;           // seconds until it's hungry again
    glm::vec2 foodAt{0.0f};      // the pile it's after (Eat)
    bool eating = false;         // there, head down in it
    float detour = 0.0f;         // seconds left walking round something in the way
    glm::vec2 detourDir{0.0f};
    std::vector<glm::vec2> path; // planned route (kibble trips and the walk home), followed from pathIdx
    size_t pathIdx = 0;
    glm::vec2 pathGoal{1e9f};
    glm::vec2 skipAt{1e9f};      // a pile it couldn't get to, left alone for skipTimer seconds
    float skipTimer = 0.0f;

    // Smoothed posture (0..1)
    float sit = 0.0f, loaf = 0.0f, nap = 0.0f, groom = 0.0f, bristle = 0.0f, chew = 0.0f;

    glm::vec3 fur{0.5f}, belly{0.9f}, eyes{0.8f, 0.7f, 0.2f};
    float scale = 1.25f;
    uint32_t rng = 1;
};

struct CatEvent {
    enum Kind { Greeted, Hissed, SwattedYou, Yowled, Eating } kind;
    std::string name;
    glm::vec3 pos;
    glm::vec2 push{0.0f};        // SwattedYou: shove for the kitten (m/s)
};

class CatSystem {
public:
    // Place the neighbourhood cats at their homes (nudged clear of walls and cars).
    void spawn(const World& world);

    // catVis is Player::vis.value (0..1.5), catNoise Player::noise (0..1), catSpeed m/s.
    // Hungry cats go for kibble piles in food, eat them and erase them.
    void update(float dt, const glm::vec3& catPos, float catVis, float catNoise, float catSpeed,
                const std::vector<Dog>& dogs, std::vector<FoodPile>& food, const World& world);

    // Miss Maye shakes the kibble bag: cats within radius wake up hungry (they still won't
    // come if they're running from something or squaring up to the kitten).
    void callToFood(const glm::vec3& at, float radius);

    // The kitten swats: cats within reach in a 90-degree arc react. Returns how many were hit.
    int swattedBy(const glm::vec3& catPos, float catYaw);

    std::vector<CatEvent> takeEvents() { std::vector<CatEvent> e; e.swap(events_); return e; }

    // Cats beyond about 90 m of the camera are skipped (60 m for their shadows).
    void buildOpaque(MeshBuilder& mb, float time, const glm::vec3& camPos) const;
    void buildShadows(MeshBuilder& transparent, const glm::vec3& camPos) const;

    const std::vector<NpcCat>& cats() const { return cats_; }
    std::vector<NpcCat>& cats() { return cats_; }
    size_t count() const { return cats_.size(); }

private:
    void think(NpcCat& c, float dt, const glm::vec3& catPos, float catVis, float catNoise, float catSpeed,
               const std::vector<Dog>& dogs, std::vector<FoodPile>& food, const World& world);
    void move(NpcCat& c, glm::vec2 dir, float spd, float dt, const World& world);
    CatPose pose(const NpcCat& c, float time) const;

    struct Move { glm::vec2 dir; float speed; };
    Move move_{glm::vec2(0.0f), 0.0f};   // think()'s chosen heading and speed for this step
    std::vector<NpcCat> cats_;
    std::vector<CatEvent> events_;
    float eatChat_ = 0.0f;               // one "is wolfing down" message at a time, whoever's eating
};

} // namespace catops
