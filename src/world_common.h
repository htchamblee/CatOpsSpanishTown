// world_common.h - palette and small helpers shared by world.cpp and neighborhood.cpp.
// Internal to the world builder; everything has internal linkage.
#pragma once

#include "world.h"

#include <glm/glm.hpp>
#include <cmath>
#include <cstdint>

namespace catops {
namespace {
const float PI = 3.14159265f;
const glm::vec3 UP(0, 1, 0);
const float L = mapdim::kBlockLength;

const uint32_t kRoofPalette[] = {0x4A4B50, 0x3D6B55, 0x5A4A42, 0xA3A8AE, 0x55595F};
const uint32_t kShutterPalette[] = {0x2E4A3A, 0x1F2A36, 0x6B2B3A, 0xF3F1E7, 0x3B5C7A};
const uint32_t kCarPalette[] = {0x8FA3A0, 0xC9CDD2, 0x2E2E30, 0xD9D4C7, 0x9E2B25, 0x2F4F7F, 0x6F8F6A, 0x7B8A93};

const glm::vec4 kTrim = hexColor(0xF4F2EA);
const glm::vec4 kGlass = hexColor(0x2B3A4A);
const glm::vec4 kConcrete = hexColor(0xB5B2AA);
const glm::vec4 kAsphalt = hexColor(0x3A3B3E);
const glm::vec4 kGrass = hexColor(0x5E8C3A);
const glm::vec4 kBrick = hexColor(0x9A4A3A);
const glm::vec4 kBark = hexColor(0x4F4034);
const glm::vec4 kFenceWood = hexColor(0x8A6A4A);
const glm::vec4 kPorchWood = hexColor(0x9B8468);
const glm::vec4 kLeaf = hexColor(0x2F5A2A);
const glm::vec4 kMoss = hexColor(0x9AA38A);

template <size_t N>
inline glm::vec4 pick(Rng& r, const uint32_t (&arr)[N]) { return hexColor(arr[size_t(r.irange(0, int(N) - 1))]); }

inline glm::vec4 jitter(const glm::vec4& c, Rng& r, float amt) {
    float k = 1.0f + r.range(-amt, amt);
    return glm::vec4(glm::clamp(glm::vec3(c) * k, 0.0f, 1.0f), c.a);
}

// Instanced plants pick their variant and yaw from a hash of where they stand, not
// from the layout stream, so adding or changing prototypes never reshuffles the map.
inline uint32_t posHash(const glm::vec3& p, uint32_t salt) {
    uint32_t h = salt * 0x9E3779B9u;
    for (float f : {p.x, p.y, p.z}) {
        uint32_t u = uint32_t(int32_t(std::lround(f * 100.0f)));
        h ^= u + 0x7F4A7C15u + (h << 6) + (h >> 2);
        h *= 0x85EBCA6Bu;
        h ^= h >> 13;
    }
    return h;
}
inline float hash01(uint32_t h) { return float(h >> 8) * (1.0f / 16777216.0f); }
} // namespace
} // namespace catops
