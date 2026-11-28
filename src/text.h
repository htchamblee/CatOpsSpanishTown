// text.h - tiny built-in 5x7 bitmap font rendered as coloured quads.
// Used for the debug overlay (screen space) and for street signs / the
// developer's sign in the vacant lot (world space). No texture required.
#pragma once

#include "mesh.h"
#include <string>

namespace catops {

// origin = top-left corner of the first glyph; right/down = unit axes of the
// text plane; px = size of one font pixel. Lower-case is drawn as upper-case.
void drawText(MeshBuilder& mb, const glm::vec3& origin, const glm::vec3& right, const glm::vec3& down,
              float px, const std::string& s, const glm::vec4& color, int mat);

// Width of a string in the same units as px (6 font pixels per character).
inline float textWidth(const std::string& s, float px) { return float(s.size()) * 6.0f * px; }
constexpr float kTextLineHeight = 9.0f; // in font pixels

} // namespace catops
