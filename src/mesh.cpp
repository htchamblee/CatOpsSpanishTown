// mesh.cpp - primitive generators for MeshBuilder.
#include "mesh.h"

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

namespace catops {

glm::vec4 hexColor(uint32_t c, float a) {
    return {((c >> 16) & 255) / 255.0f, ((c >> 8) & 255) / 255.0f, (c & 255) / 255.0f, a};
}

void MeshBuilder::vertex(const glm::vec3& p, const glm::vec3& n, const glm::vec4& c, const glm::vec2& uv, int mat) {
    verts.push_back({p, n, c, uv, float(mat)});
    layers.push_back(layer);
}

static glm::vec3 safeNormal(const glm::vec3& v) {
    float l = glm::length(v);
    return l > 1e-12f ? v / l : glm::vec3(0, 1, 0);
}

void MeshBuilder::triangle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec4& color,
                           int mat, glm::vec2 uva, glm::vec2 uvb, glm::vec2 uvc) {
    glm::vec3 n = safeNormal(glm::cross(b - a, c - a));
    vertex(a, n, color, uva, mat);
    vertex(b, n, color, uvb, mat);
    vertex(c, n, color, uvc, mat);
}

void MeshBuilder::quadUV(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d,
                         glm::vec2 ua, glm::vec2 ub, glm::vec2 uc, glm::vec2 ud, const glm::vec4& color, int mat) {
    glm::vec3 n = safeNormal(glm::cross(b - a, d - a));
    vertex(a, n, color, ua, mat); vertex(b, n, color, ub, mat); vertex(c, n, color, uc, mat);
    vertex(a, n, color, ua, mat); vertex(c, n, color, uc, mat); vertex(d, n, color, ud, mat);
}

void MeshBuilder::quad(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d,
                       const glm::vec4& color, int mat) {
    float u = glm::length(b - a), v = glm::length(d - a);
    quadUV(a, b, c, d, {0, 0}, {u, 0}, {u, v}, {0, v}, color, mat);
}

void MeshBuilder::groundRect(float x0, float z0, float x1, float z1, float y, const glm::vec4& color, int mat) {
    if (x0 > x1) std::swap(x0, x1);
    if (z0 > z1) std::swap(z0, z1);
    // a->b along +z, a->d along +x  => cross = +y
    quadUV({x0, y, z0}, {x0, y, z1}, {x1, y, z1}, {x1, y, z0},
           {x0, z0}, {x0, z1}, {x1, z1}, {x1, z0}, color, mat);
}

void MeshBuilder::box(const glm::mat4& xf, const glm::vec3& h, const glm::vec4& color, int mat) {
    struct Face { glm::vec3 n, u, v; };
    static const Face faces[6] = {
        {{ 1, 0, 0}, { 0, 0, -1}, {0, 1, 0}},
        {{-1, 0, 0}, { 0, 0,  1}, {0, 1, 0}},
        {{ 0, 0, 1}, { 1, 0,  0}, {0, 1, 0}},
        {{ 0, 0,-1}, {-1, 0,  0}, {0, 1, 0}},
        {{ 0, 1, 0}, { 1, 0,  0}, {0, 0, -1}},
        {{ 0,-1, 0}, { 1, 0,  0}, {0, 0, 1}},
    };
    glm::mat3 nm = glm::inverseTranspose(glm::mat3(xf));
    for (const Face& f : faces) {
        float hu = std::fabs(f.u.x) * h.x + std::fabs(f.u.y) * h.y + std::fabs(f.u.z) * h.z;
        float hv = std::fabs(f.v.x) * h.x + std::fabs(f.v.y) * h.y + std::fabs(f.v.z) * h.z;
        glm::vec3 c = f.n * h;
        glm::vec3 p[4] = {c - f.u * hu - f.v * hv, c + f.u * hu - f.v * hv,
                          c + f.u * hu + f.v * hv, c - f.u * hu + f.v * hv};
        glm::vec2 uv[4] = {{0, 0}, {2 * hu, 0}, {2 * hu, 2 * hv}, {0, 2 * hv}};
        glm::vec3 n = safeNormal(nm * f.n);
        glm::vec3 w[4];
        for (int i = 0; i < 4; ++i) w[i] = glm::vec3(xf * glm::vec4(p[i], 1.0f));
        vertex(w[0], n, color, uv[0], mat); vertex(w[1], n, color, uv[1], mat); vertex(w[2], n, color, uv[2], mat);
        vertex(w[0], n, color, uv[0], mat); vertex(w[2], n, color, uv[2], mat); vertex(w[3], n, color, uv[3], mat);
    }
}

void MeshBuilder::aabb(const glm::vec3& mn, const glm::vec3& mx, const glm::vec4& color, int mat) {
    glm::vec3 lo = glm::min(mn, mx), hi = glm::max(mn, mx);
    box(glm::translate(glm::mat4(1.0f), (lo + hi) * 0.5f), (hi - lo) * 0.5f, color, mat);
}

void MeshBuilder::ellipsoid(const glm::mat4& xf, const glm::vec3& r, const glm::vec4& color, int mat,
                            int slices, int stacks) {
    glm::mat3 nm = glm::inverseTranspose(glm::mat3(xf));
    auto emit = [&](float phi, float th) {
        glm::vec3 unit(std::sin(phi) * std::cos(th), std::cos(phi), std::sin(phi) * std::sin(th));
        glm::vec3 lp = unit * r;
        glm::vec3 ln = safeNormal(unit / r);
        vertex(glm::vec3(xf * glm::vec4(lp, 1.0f)), safeNormal(nm * ln), color, {lp.z, lp.y + lp.x}, mat);
    };
    const float PI = 3.14159265f;
    for (int i = 0; i < stacks; ++i) {
        float p0 = PI * i / stacks, p1 = PI * (i + 1) / stacks;
        for (int j = 0; j < slices; ++j) {
            float t0 = 2 * PI * j / slices, t1 = 2 * PI * (j + 1) / slices;
            emit(p0, t0); emit(p1, t0); emit(p1, t1);
            emit(p0, t0); emit(p1, t1); emit(p0, t1);
        }
    }
}

void MeshBuilder::cylinder(const glm::mat4& xf, float r0, float r1, float h, const glm::vec4& color, int mat,
                           int segs, bool caps) {
    glm::mat3 nm = glm::inverseTranspose(glm::mat3(xf));
    const float PI = 3.14159265f;
    auto P = [&](const glm::vec3& p) { return glm::vec3(xf * glm::vec4(p, 1.0f)); };
    auto Nn = [&](const glm::vec3& n) { return safeNormal(nm * n); };
    float slope = (r0 - r1);
    for (int i = 0; i < segs; ++i) {
        float a0 = 2 * PI * i / segs, a1 = 2 * PI * (i + 1) / segs;
        glm::vec3 d0(std::cos(a0), 0, std::sin(a0)), d1(std::cos(a1), 0, std::sin(a1));
        glm::vec3 b0 = d0 * r0, b1 = d1 * r0;
        glm::vec3 t0 = d0 * r1 + glm::vec3(0, h, 0), t1 = d1 * r1 + glm::vec3(0, h, 0);
        glm::vec3 n0 = Nn(glm::vec3(d0.x * h, slope, d0.z * h)), n1 = Nn(glm::vec3(d1.x * h, slope, d1.z * h));
        float u0 = a0 * r0, u1 = a1 * r0;
        vertex(P(b0), n0, color, {u0, 0}, mat); vertex(P(b1), n1, color, {u1, 0}, mat); vertex(P(t1), n1, color, {u1, h}, mat);
        vertex(P(b0), n0, color, {u0, 0}, mat); vertex(P(t1), n1, color, {u1, h}, mat); vertex(P(t0), n0, color, {u0, h}, mat);
        if (caps) {
            glm::vec3 nb = Nn({0, -1, 0});
            vertex(P({0, 0, 0}), nb, color, {0, 0}, mat); vertex(P(b1), nb, color, {b1.x, b1.z}, mat); vertex(P(b0), nb, color, {b0.x, b0.z}, mat);
            if (r1 > 0.0f) {
                glm::vec3 nt = Nn({0, 1, 0});
                vertex(P({0, h, 0}), nt, color, {0, 0}, mat); vertex(P(t0), nt, color, {t0.x, t0.z}, mat); vertex(P(t1), nt, color, {t1.x, t1.z}, mat);
            }
        }
    }
}

glm::mat4 frameAlong(const glm::vec3& a, const glm::vec3& b, float* len) {
    glm::vec3 d = b - a;
    float l = glm::length(d);
    if (len) *len = l;
    glm::vec3 y = l > 1e-6f ? d / l : glm::vec3(0, 1, 0);
    glm::vec3 ref = std::fabs(y.y) < 0.95f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
    glm::vec3 x = glm::normalize(glm::cross(ref, y));
    glm::vec3 z = glm::cross(x, y);
    glm::mat4 m(1.0f);
    m[0] = glm::vec4(x, 0); m[1] = glm::vec4(y, 0); m[2] = glm::vec4(z, 0); m[3] = glm::vec4(a, 1);
    return m;
}

void MeshBuilder::limb(const glm::vec3& a, const glm::vec3& b, float r0, float r1, const glm::vec4& color, int mat,
                       int segs) {
    float len;
    glm::mat4 m = frameAlong(a, b, &len);
    if (len < 1e-5f) return;
    cylinder(m, r0, r1, len, color, mat, segs, true);
}

void MeshBuilder::beam(const glm::vec3& a, const glm::vec3& b, float t, const glm::vec4& color, int mat) {
    float len;
    glm::mat4 m = frameAlong(a, b, &len);
    if (len < 1e-5f) return;
    m = glm::translate(m, glm::vec3(0, len * 0.5f, 0));
    box(m, glm::vec3(t * 0.5f, len * 0.5f, t * 0.5f), color, mat);
}

void MeshBuilder::gableRoof(const glm::vec3& mn, const glm::vec3& mx, float ridgeH, bool ridgeAlongZ,
                            const glm::vec4& roofColor, const glm::vec4& gableColor, int gableMat) {
    float y0 = mn.y, yr = mn.y + ridgeH;
    glm::vec4 soffit = glm::vec4(glm::vec3(roofColor) * 0.6f, 1.0f);
    if (ridgeAlongZ) {
        float xm = (mn.x + mx.x) * 0.5f;
        glm::vec3 A(mn.x, y0, mn.z), B(mn.x, y0, mx.z), C(xm, yr, mx.z), D(xm, yr, mn.z);
        glm::vec3 E(mx.x, y0, mn.z), F(mx.x, y0, mx.z);
        quad(A, B, C, D, roofColor, MAT_ROOF);
        quad(F, E, D, C, roofColor, MAT_ROOF);
        triangle(A, D, E, gableColor, gableMat, {0, 0}, {xm - mn.x, ridgeH}, {mx.x - mn.x, 0});
        triangle(B, F, C, gableColor, gableMat, {0, 0}, {mx.x - mn.x, 0}, {xm - mn.x, ridgeH});
        quad(A, E, F, B, soffit, MAT_FLAT);
    } else {
        float zm = (mn.z + mx.z) * 0.5f;
        glm::vec3 A(mn.x, y0, mn.z), B(mx.x, y0, mn.z), C(mx.x, yr, zm), D(mn.x, yr, zm);
        glm::vec3 E(mn.x, y0, mx.z), F(mx.x, y0, mx.z);
        quad(A, B, C, D, roofColor, MAT_ROOF);
        quad(F, E, D, C, roofColor, MAT_ROOF);
        triangle(A, D, E, gableColor, gableMat, {0, 0}, {zm - mn.z, ridgeH}, {mx.z - mn.z, 0});
        triangle(B, F, C, gableColor, gableMat, {0, 0}, {mx.z - mn.z, 0}, {zm - mn.z, ridgeH});
        quad(A, E, F, B, soffit, MAT_FLAT);
    }
}

void MeshBuilder::hipRoof(const glm::vec3& mn, const glm::vec3& mx, float h, const glm::vec4& c) {
    float y0 = mn.y, yr = mn.y + h;
    glm::vec4 soffit = glm::vec4(glm::vec3(c) * 0.6f, 1.0f);
    float dx = mx.x - mn.x, dz = mx.z - mn.z;
    glm::vec3 A(mn.x, y0, mn.z), B(mn.x, y0, mx.z), E(mx.x, y0, mn.z), F(mx.x, y0, mx.z);
    if (dz >= dx) {   // ridge along z
        float xm = (mn.x + mx.x) * 0.5f, half = dx * 0.5f;
        float r0 = mn.z + half, r1 = mx.z - half;
        glm::vec3 R0(xm, yr, r0), R1(xm, yr, r1);
        quad(A, B, R1, R0, c, MAT_ROOF);
        quad(F, E, R0, R1, c, MAT_ROOF);
        triangle(E, A, R0, c, MAT_ROOF, {dx, 0}, {0, 0}, {half, half * 1.2f});
        triangle(B, F, R1, c, MAT_ROOF, {0, 0}, {dx, 0}, {half, half * 1.2f});
    } else {          // ridge along x
        float zm = (mn.z + mx.z) * 0.5f, half = dz * 0.5f;
        float r0 = mn.x + half, r1 = mx.x - half;
        glm::vec3 R0(r0, yr, zm), R1(r1, yr, zm);
        quad(E, A, R0, R1, c, MAT_ROOF);
        quad(B, F, R1, R0, c, MAT_ROOF);
        triangle(A, B, R0, c, MAT_ROOF, {0, 0}, {dz, 0}, {half, half * 1.2f});
        triangle(F, E, R1, c, MAT_ROOF, {0, 0}, {dz, 0}, {half, half * 1.2f});
    }
    quad(A, E, F, B, soffit, MAT_FLAT);
}

void MeshBuilder::billboard(const glm::vec3& c, const glm::vec3& right, const glm::vec3& up, float s,
                            const glm::vec4& color, int mat) {
    glm::vec3 r = right * s, u = up * s;
    quadUV(c - r - u, c + r - u, c + r + u, c - r + u, {0, 0}, {1, 0}, {1, 1}, {0, 1}, color, mat);
}

} // namespace catops
