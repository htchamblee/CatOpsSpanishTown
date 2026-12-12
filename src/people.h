// people.h - the neighbourhood's people: walkers, joggers and phone-gazers who stroll
// the sidewalks in the daytime and go home at dusk.
//
// They follow a graph built from every street's sidewalk (World::walkLanes): straight
// on, round the corner or across at the crosswalk. New people only appear, and leaving
// people only vanish, out of the camera's sight.
//
// Most people don't care about a stray kitten. Cat lovers who spot her crouch down
// and coax her over; get within reach and they try to scoop her up (she wriggles free).
// Swat one and they yank their hand back and hurry off. Sprint past close and they jump.
//
// Miss Maye, who lives at 721 N 8th, comes out every morning with a bag of kibble and
// leaves a little pile every 20 m down the east sidewalk of N 8th for the strays, then
// walks home up the other side. The kitten can eat the piles (they make her "well fed").
#pragma once

#include "mesh.h"

#include <cstdint>
#include <string>
#include <vector>

namespace catops {

class World;

enum class PersonKind { Walker, Jogger, Phone };
enum class PersonState { Walk, Pause, Notice, Coax, Reach, Startled, Hurry };
enum class HairStyle { Short, Long, Bun, Afro, Bald };
enum class HatStyle { None, Cap, SunHat };

struct Person {
    PersonKind kind = PersonKind::Walker;
    PersonState state = PersonState::Walk;
    glm::vec3 pos{0.0f};
    float yaw = 0.0f;            // 0 = facing +z, like the kitten
    float speed = 0.0f;          // actual, m/s
    float walkSpeed = 1.3f;
    float phase = 0.0f;          // gait cycle 0..1
    int from = 0, to = 0;        // graph nodes: walking from -> to
    float keepRight = 0.3f;      // offset to the right of the sidewalk's centreline
    float timer = 0.0f, pauseIn = 20.0f, stuck = 0.0f, cooldown = 0.0f;
    bool catLover = false;
    float headYaw = 0.0f, headPitch = 0.0f;   // relative to the body
    float crouch = 0.0f, reach = 0.0f;        // smoothed 0..1
    glm::vec3 lookAt{0.0f};
    uint32_t rng = 1;

    // Looks
    float height = 1.75f, build = 1.0f;
    glm::vec3 skin{0.8f}, hair{0.2f}, shirt{0.5f}, pants{0.3f}, shoes{0.9f}, hat{0.5f};
    HairStyle hairStyle = HairStyle::Short;
    HatStyle hatStyle = HatStyle::None;
    bool shorts = false, skirt = false, longSleeves = false, sunglasses = false, tote = false;
    std::string desc;            // "someone in a purple T-shirt"
};

struct FoodPile {
    glm::vec3 pos;
    uint32_t seed;
    float left = 1.0f;           // 1 = untouched; a cat eating it whittles it down
};

struct PersonEvent {
    enum Kind { Coaxing, Scooped, Startled, Swatted, FeederOut, FeederHello, FeederSwatted, FeederPorch, Ate } kind;
    std::string desc;
    glm::vec2 push{0.0f};        // Scooped: shove for the kitten (m/s)
    float amount = 1.0f;         // Ate: how much of the pile was left
    glm::vec3 at{0.0f};          // FeederPorch: where she's shaking the bag
    bool heard = true;           // FeederPorch: the kitten is close enough to hear it
};

class PeopleSystem {
public:
    // Builds the sidewalk graph (once).
    void init(const World& world);

    // daylight 0..1 sets how many people are out. catVis is Player::vis.value.
    // dayTime is the 0..1 clock (0.5 = noon): Miss Maye goes out at 0.31 each morning.
    void update(float dt, float daylight, float dayTime, const glm::vec3& catPos, float catVis, float catSpeed,
                const glm::vec3& camPos, const glm::vec3& camForward, const World& world);

    // The kitten swats: people within reach in her 90-degree arc react.
    int swattedBy(const glm::vec3& catPos, float catYaw);

    std::vector<PersonEvent> takeEvents() { std::vector<PersonEvent> e; e.swap(events_); return e; }

    void buildOpaque(MeshBuilder& mb, const glm::vec3& camPos) const;
    void buildShadows(MeshBuilder& transparent, const glm::vec3& camPos) const;

    size_t count() const { return people_.size(); }
    size_t nodeCount() const { return nodes_.size(); }
    const std::vector<Person>& people() const { return people_; }
    const std::vector<FoodPile>& food() const { return food_; }
    std::vector<FoodPile>& food() { return food_; }   // the neighbourhood cats eat it too
    bool feederOut() const { return feederOut_; }
    const Person& feeder() const { return feeder_; }

private:
    struct Node { glm::vec2 p; std::vector<int> nbr; };

    void spawn(const glm::vec3& camPos, const glm::vec3& camForward, bool anywhere);
    void dress(Person& p);
    void step(Person& p, float dt, const glm::vec3& catPos, float catVis, float catSpeed, const World& world);
    void move(Person& p, glm::vec2 dir, float spd, float dt, const World& world);
    int nextNode(Person& p);
    void say(PersonEvent::Kind k, const Person& p, glm::vec2 push = glm::vec2(0.0f));
    void buildPerson(MeshBuilder& mb, const Person& p) const;
    void stepFeeder(float dt, float dayTime, const glm::vec3& catPos, float catVis, const World& world);

    // Miss Maye's round: out of 721's front door, across at Spanish Town Rd, down the
    // east sidewalk dropping kibble, across at North St and home up the west side.
    struct Waypoint { glm::vec2 p; bool drop; bool porch = false; };   // porch: feed her own cats in the front yard
    std::vector<Waypoint> route_;
    std::vector<FoodPile> food_;
    Person feeder_;
    bool feederOut_ = false, feederGreeted_ = false, feederPorch_ = false;
    size_t feederWp_ = 0;
    float feederDrop_ = 0.0f, lastDayTime_ = -1.0f, doorY_ = 0.0f;
    int day_ = 0, lastRoundDay_ = -1;

    std::vector<Node> nodes_;
    std::vector<Person> people_;
    std::vector<PersonEvent> events_;
    uint32_t rng_ = 0xC0FFEE11u;
    float spawnTimer_ = 0.0f, despawnTimer_ = 0.0f, chatCooldown_ = 0.0f;
    bool started_ = false;
    glm::vec3 catPos_{0.0f};
};

} // namespace catops
