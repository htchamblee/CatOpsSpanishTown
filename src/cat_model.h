// cat_model.h - procedural low-poly cat (ellipsoids + tapered limbs), posed per frame.
//
// The player cat is a stray ginger tabby kitten. No collar - she's a stray, and
// intends to stay that way. FUTURE(COLLARS): collar grades (which deter human
// capture attempts) attach at CatAttachments::neck.
#pragma once

#include "mesh.h"

namespace catops {

struct CatPose {
    glm::vec3 pos{0.0f};      // feet position (world)
    float yaw = 0.0f;         // facing; 0 = +z (south)
    float scale = 1.0f;       // 1 = the kitten; grown cats are about 1.15-1.35
    float rootRoll = 0.0f;    // tilt of the whole cat (riding a leaning bike)
    float rootPitch = 0.0f;   // + = nose up
    float time = 0.0f;

    float hipHeight = 0.17f;  // body centre height above feet
    float bodyPitch = 0.0f;   // + = nose up (radians)
    float bodyRoll = 0.0f;
    float stretch = 1.0f;     // body length scale (sprinting stretches out)
    float gaitPhase = 0.0f;   // 0..1 locomotion cycle
    float stride = 0.0f;      // foot swing amplitude (m)
    float lift = 0.0f;        // foot lift height (m)
    bool gallop = false;
    bool airborne = false;
    float airTuck = 0.0f;     // -1 legs reaching down, +1 tucked

    float sit = 0.0f;         // 0..1 (smoking / lock-picking)
    float climb = 0.0f;       // 0..1 (hugging a trunk)
    float scratch = 0.0f;     // 0..1 (scratching post)
    float earsBack = 0.0f;    // 0..1 (flattened ears when sneaking)
    float tailUp = 0.6f;      // 0 = low/dragging, 1 = straight up
    float tailSway = 0.25f;   // sway amplitude
    float headPitch = 0.0f;
    float headYaw = 0.0f;
    float pawRaise = 0.0f;    // right front paw to mouth
    float swat = 0.0f;        // 0..1 progress through a claw swat (0 = not swatting)
    float swatSide = 1.0f;    // +1 right front paw, -1 left
    float ride = 0.0f;        // 0..1 astride the dirt bike: front paws on the grips, hind feet on the pegs
    glm::vec3 rideGrip{0.1f, 0.185f, 0.2f};   // right-hand grip / peg in the root frame (x mirrored for the left)
    glm::vec3 ridePeg{0.07f, -0.07f, 0.005f};
    float blink = 0.0f;       // 0..1 eyelids closed

    bool cigarette = false;
    float cigLength = 1.0f;   // 1 = fresh, 0.35 = burnt to the filter
    float ember = 0.3f;       // glow intensity

    glm::vec3 fur{0.85f, 0.52f, 0.22f};
    glm::vec3 belly{0.95f, 0.88f, 0.76f};
    glm::vec3 eyes{0.72f, 0.85f, 0.2f};
};

struct CatAttachments {
    glm::vec3 head{0.0f}, mouth{0.0f}, cigTip{0.0f}, neck{0.0f}, frontPaw{0.0f};
    glm::vec3 swatPaw{0.0f};   // the swatting paw (valid while CatPose::swat > 0)
};

CatAttachments buildCatMesh(MeshBuilder& mb, const CatPose& pose);

} // namespace catops
