// cat_model.cpp - builds the cat mesh from a CatPose.
#include "cat_model.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

namespace catops {

namespace {
const float PI = 3.14159265f;
const glm::vec3 AX(1, 0, 0), AY(0, 1, 0), AZ(0, 0, 1);
glm::vec3 xfp(const glm::mat4& m, const glm::vec3& p) { return glm::vec3(m * glm::vec4(p, 1.0f)); }
float smoothstep01(float x) { x = x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); return x * x * (3.0f - 2.0f * x); }

// Swat keyframes for the striking front paw, in the cat's root frame relative to its shoulder:
// cock the paw up and out (0..0.35), slash forward and across (0.35..0.6), settle back (0.6..1).
// Returns the paw target and how strongly it overrides the normal foot placement.
glm::vec3 swatPawTarget(const glm::vec3& shoulder, float side, float s, float& weight) {
    const glm::vec3 cocked = shoulder + glm::vec3(side * 0.03f, 0.11f, 0.05f);
    const glm::vec3 struck = shoulder + glm::vec3(-side * 0.05f, 0.015f, 0.2f);
    if (s < 0.35f) { weight = smoothstep01(s / 0.35f); return cocked; }
    if (s < 0.6f) {
        weight = 1.0f;
        float k = smoothstep01((s - 0.35f) / 0.25f);
        glm::vec3 p = glm::mix(cocked, struck, k);
        p.y += std::sin(k * PI) * 0.03f;                 // arc over the top
        return p;
    }
    weight = 1.0f - smoothstep01((s - 0.6f) / 0.4f);
    return struck;
}
}

CatAttachments buildCatMesh(MeshBuilder& mb, const CatPose& P) {
    CatAttachments out;
    const glm::vec4 fur(P.fur, 1.0f), belly(P.belly, 1.0f);
    const glm::vec4 furDark(P.fur * 0.62f, 1.0f);
    const glm::vec4 pink = hexColor(0xE89AA6), black = hexColor(0x121212);

    const float k = P.scale;   // everything below is modelled at kitten size and scaled here
    glm::mat4 root = glm::rotate(glm::translate(glm::mat4(1.0f), P.pos), P.yaw, AY);
    root = glm::scale(glm::rotate(glm::rotate(root, P.rootRoll, AZ), -P.rootPitch, AX), glm::vec3(k));

    // ---- Body frame -------------------------------------------------------
    // A swat rears the front up a little and leans into the striking side.
    const float swatRear = P.swat > 0.0f ? std::sin(std::min(P.swat / 0.55f, 1.0f) * PI * 0.5f) * (1.0f - smoothstep01((P.swat - 0.55f) / 0.45f)) : 0.0f;
    float pitch = P.bodyPitch + P.sit * 0.78f + P.climb * 1.25f + P.scratch * 1.0f + swatRear * 0.32f;
    glm::vec3 bodyC(0.0f, P.hipHeight + P.sit * 0.06f + P.scratch * 0.05f + swatRear * 0.03f, -P.sit * 0.05f - swatRear * 0.02f);
    glm::mat4 bodyLocal = glm::translate(glm::mat4(1.0f), bodyC);
    bodyLocal = glm::rotate(bodyLocal, -pitch, AX);          // -angle about x lifts the nose (+z) up
    bodyLocal = glm::rotate(bodyLocal, P.bodyRoll - P.swatSide * swatRear * 0.14f, AZ);
    glm::mat4 body = root * bodyLocal;
    const float s = P.stretch;

    mb.ellipsoid(body, {0.074f, 0.078f, 0.19f * s}, fur, MAT_FUR, 12, 8);                         // torso
    mb.ellipsoid(glm::translate(body, {0, 0.006f, 0.12f * s}), {0.07f, 0.075f, 0.085f}, fur, MAT_FUR, 10, 7);   // chest
    mb.ellipsoid(glm::translate(body, {0, -0.02f, 0.13f * s}), {0.05f, 0.05f, 0.06f}, belly, MAT_FLAT, 8, 6);   // bib
    mb.ellipsoid(glm::translate(body, {0, 0.0f, -0.13f * s}), {0.077f, 0.08f, 0.09f}, fur, MAT_FUR, 10, 7);   // haunch

    // ---- Head ---------------------------------------------------------------
    glm::mat4 head = glm::translate(body, {0.0f, 0.085f, 0.22f * s});
    head = glm::rotate(head, pitch * 0.75f, AX);                        // keep the head mostly level
    head = glm::rotate(head, P.headYaw, AY);
    head = glm::rotate(head, -P.headPitch, AX);
    mb.ellipsoid(head, {0.066f, 0.06f, 0.063f}, fur, MAT_FUR, 10, 7);
    mb.ellipsoid(glm::translate(head, {0, -0.022f, 0.05f}), {0.036f, 0.026f, 0.026f}, belly, MAT_FLAT, 8, 5);   // muzzle
    mb.aabb(xfp(head, {-0.008f, -0.006f, 0.074f}), xfp(head, {0.008f, 0.004f, 0.08f}), pink, MAT_FLAT);           // nose
    for (float sx : {-1.0f, 1.0f}) {
        glm::mat4 e = glm::translate(head, {sx * 0.028f, 0.012f, 0.05f});
        glm::vec3 eyeR(0.014f, 0.012f * (1.0f - 0.85f * P.blink), 0.009f);
        mb.ellipsoid(e, eyeR, glm::vec4(P.eyes, 1.0f), MAT_UNLIT, 6, 4);
        mb.box(glm::translate(e, {0, 0, 0.007f}), {0.0028f, eyeR.y * 0.85f, 0.003f}, black, MAT_UNLIT);       // slit pupil
        // Ears: triangular cones, flatten back when sneaking.
        glm::mat4 ear = glm::translate(head, {sx * 0.036f, 0.04f, -0.005f});
        ear = glm::rotate(ear, -sx * (0.32f + P.earsBack * 0.6f), AZ);
        ear = glm::rotate(ear, -P.earsBack * 0.9f, AX);
        mb.cylinder(ear, 0.026f, 0.0f, 0.055f, fur, MAT_FUR, 3, true);
        mb.cylinder(glm::translate(ear, {0, 0.004f, 0.006f}), 0.016f, 0.0f, 0.04f, pink, MAT_FLAT, 3, false);
        // Whiskers
        for (int k = 0; k < 2; ++k) {
            glm::vec3 a = xfp(head, {sx * 0.025f, -0.024f - 0.006f * k, 0.07f});
            glm::vec3 b = xfp(head, {sx * 0.085f, -0.02f - 0.016f * k, 0.065f});
            mb.beam(a, b, 0.0025f * k, hexColor(0xF5F5F0), MAT_UNLIT);
        }
    }
    out.head = xfp(head, {0, 0, 0});
    out.mouth = xfp(head, {0.012f, -0.036f, 0.066f});
    out.neck = xfp(body, {0.0f, 0.04f, 0.17f * s});

    // ---- Cigarette (dangling from the corner of the mouth, noir style) -------
    if (P.cigarette) {
        glm::vec3 dirLocal = glm::normalize(glm::vec3(0.35f, -0.3f, 1.0f));
        glm::vec3 m0 = glm::vec3(0.012f, -0.036f, 0.066f);
        float filt = 0.016f, len = 0.065f * P.cigLength;
        glm::vec3 m1 = m0 + dirLocal * filt, m2 = m0 + dirLocal * len;
        mb.limb(xfp(head, m0), xfp(head, m1), 0.0042f * k, 0.0042f * k, hexColor(0xD9963F), MAT_FLAT, 5);
        mb.limb(xfp(head, m1), xfp(head, m2), 0.0042f * k, 0.0042f * k, hexColor(0xF6F4EE), MAT_FLAT, 5);
        glm::vec3 ember = glm::mix(glm::vec3(0.35f, 0.05f, 0.02f), glm::vec3(1.0f, 0.55f, 0.1f), P.ember);
        mb.limb(xfp(head, m2), xfp(head, m2 + dirLocal * 0.006f), 0.0045f * k, 0.0035f * k, glm::vec4(ember, 1.0f), MAT_UNLIT, 5);
        out.cigTip = xfp(head, m2 + dirLocal * 0.007f);
    }

    // ---- Legs ---------------------------------------------------------------
    // Each leg runs from a hip/shoulder pivot (on the pitched body) to a foot
    // target in the root frame, with a knee offset. Grounded feet always reach
    // the ground, so sitting / sneaking / climbing all fall out of the same code.
    struct LegDef { glm::vec3 pivot; float phaseOff; bool front; float side; };
    const float fz = 0.12f * s, bz = -0.13f * s;
    LegDef legs[4] = {
        {{-0.045f, -0.03f, fz}, 0.0f, true, -1.0f},
        {{0.045f, -0.03f, fz}, 0.5f, true, 1.0f},
        {{-0.05f, -0.03f, bz}, 0.75f, false, -1.0f},
        {{0.05f, -0.03f, bz}, 0.25f, false, 1.0f},
    };
    if (P.gallop) { legs[0].phaseOff = 0.0f; legs[1].phaseOff = 0.1f; legs[2].phaseOff = 0.5f; legs[3].phaseOff = 0.6f; }
    glm::mat4 rootInv = glm::inverse(root);
    glm::vec3 mouthRoot = xfp(rootInv, out.mouth);

    for (const LegDef& L : legs) {
        glm::vec3 pivotR = xfp(bodyLocal, L.pivot);   // in root (feet) space
        glm::vec3 foot;
        float ph = (P.gaitPhase + L.phaseOff) * 2.0f * PI;
        if (P.airborne) {
            float reach = L.front ? 0.06f : -0.05f;
            foot = pivotR + glm::vec3(0.0f, -0.12f + P.airTuck * 0.05f, reach * (1.0f - P.airTuck));
        } else {
            float swing = std::sin(ph) * P.stride;
            float lift = std::max(0.0f, std::cos(ph)) * P.lift;
            foot = glm::vec3(pivotR.x, lift, pivotR.z + swing);
            if (!L.front) foot.z += P.sit * 0.1f;            // hind feet tuck forward when sitting
            if (L.front) foot.z -= P.sit * 0.02f;
        }
        if (P.climb > 0.0f) {
            float off = std::sin(ph) * 0.03f;
            glm::vec3 onTrunk = pivotR + glm::vec3(0.0f, (L.front ? 0.04f : -0.02f) + off, 0.07f);
            foot = glm::mix(foot, onTrunk, P.climb);
        }
        if (P.scratch > 0.0f && L.front) {
            float w = std::sin(P.time * 14.0f + (L.side > 0 ? 0.0f : PI)) * 0.035f;
            glm::vec3 onPost = glm::vec3(pivotR.x * 0.7f, pivotR.y + 0.03f + w, pivotR.z + 0.11f);
            foot = glm::mix(foot, onPost, P.scratch);
        }
        if (L.front && L.side > 0 && P.pawRaise > 0.0f) {
            foot = glm::mix(foot, mouthRoot + glm::vec3(0.005f, -0.025f, 0.01f), P.pawRaise);
        }
        if (P.ride > 0.0f) {
            glm::vec3 g = L.front ? P.rideGrip : P.ridePeg;
            foot = glm::mix(foot, glm::vec3(L.side * g.x, g.y, g.z), P.ride);
        }
        const bool swatting = P.swat > 0.0f && L.front && L.side * P.swatSide > 0.0f;
        if (swatting) {
            float w = 0.0f;
            glm::vec3 target = swatPawTarget(pivotR, L.side, P.swat, w);
            foot = glm::mix(foot, target, w);
        }
        glm::vec3 a = xfp(root, pivotR), b = xfp(root, foot);
        // knee: front legs bend slightly back, hind legs bend forward (hocks back)
        glm::vec3 mid = (a + b) * 0.5f;
        glm::vec3 fwd = xfp(root, glm::vec3(0, 0, 1)) - xfp(root, glm::vec3(0));
        fwd = glm::normalize(fwd);
        float legLen = glm::length(b - a) / k;
        float bend = (std::max(0.0f, 0.17f - legLen) * 0.8f + 0.012f) * k;
        glm::vec3 knee = mid + fwd * (L.front ? -bend : bend) + glm::vec3(0, 0.0f, 0);
        mb.limb(a, knee, 0.022f * k, 0.017f * k, fur, MAT_FUR, 5);
        mb.limb(knee, b, 0.017f * k, 0.014f * k, fur, MAT_FUR, 5);
        glm::mat4 paw = glm::scale(glm::rotate(glm::translate(glm::mat4(1.0f), b + glm::vec3(0, 0.01f * k, 0)), P.yaw, AY), glm::vec3(k));
        mb.ellipsoid(paw, {0.02f, 0.013f, 0.027f}, belly, MAT_FLAT, 6, 4);   // white socks
        if (L.front && L.side > 0) out.frontPaw = b;
        if (swatting) {
            out.swatPaw = b;
            if (P.swat > 0.25f && P.swat < 0.8f) {          // claws out for the strike
                glm::vec3 fwdW = glm::normalize(xfp(root, glm::vec3(-L.side * 0.25f, -0.1f, 1.0f)) - xfp(root, glm::vec3(0.0f)));
                glm::vec3 sideW = glm::normalize(glm::cross(fwdW, glm::vec3(0, 1, 0)));
                for (int c = -1; c <= 1; ++c) {
                    glm::vec3 c0 = b + (sideW * (0.009f * float(c)) + fwdW * 0.02f + glm::vec3(0, 0.008f, 0)) * k;
                    mb.limb(c0, c0 + (fwdW * 0.018f + glm::vec3(0, -0.006f, 0)) * k, 0.0024f * k, 0.0006f * k, hexColor(0xF2EFE6), MAT_FLAT, 4);
                }
            }
        }
    }

    // ---- Tail -----------------------------------------------------------------
    glm::vec3 t = xfp(body, {0.0f, 0.04f, -0.19f * s});
    const int segs = 8;
    float basePitch = -0.3f + P.tailUp * 1.25f - pitch * 0.6f;   // tail stays expressive whatever the body does
    glm::vec3 prev = t;
    for (int i = 0; i < segs; ++i) {
        float k = float(i) / float(segs - 1);
        float yawA = std::sin(P.time * 2.1f - k * 2.2f) * P.tailSway * (0.3f + k);
        float pitchA = basePitch + k * (P.tailUp > 0.5f ? 0.9f : 0.3f);
        if (P.tailUp > 0.5f && k > 0.7f) pitchA -= (k - 0.7f) * 4.0f;   // question-mark hook at the tip
        glm::vec3 dirR(std::sin(yawA) * std::cos(pitchA), std::sin(pitchA), -std::cos(yawA) * std::cos(pitchA));
        glm::vec3 dirW = glm::vec3(root * glm::vec4(dirR, 0.0f));
        glm::vec3 next = prev + glm::normalize(dirW) * (0.042f * P.scale);
        float r0 = glm::mix(0.02f, 0.012f, k) * P.scale, r1 = glm::mix(0.02f, 0.012f, k + 1.0f / segs) * P.scale;
        mb.limb(prev, next, r0, r1, k > 0.8f ? furDark : fur, MAT_FUR, 5);
        prev = next;
    }
    return out;
}

} // namespace catops
