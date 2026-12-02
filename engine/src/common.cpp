#include "aethryn/common.hpp"

#include <sstream>

namespace aethryn {

float radians(float degreesValue) { return degreesValue * (kPi / 180.0f); }
float degrees(float radiansValue) { return radiansValue * (180.0f / kPi); }

Mat4::Mat4(float diagonal) {
    m[0] = diagonal;
    m[5] = diagonal;
    m[10] = diagonal;
    m[15] = diagonal;
}

Mat4 Mat4::identity() { return Mat4(1.0f); }

Mat4 Mat4::translation(const Vec3& t) {
    Mat4 r = identity();
    r.m[12] = t.x;
    r.m[13] = t.y;
    r.m[14] = t.z;
    return r;
}

Mat4 Mat4::scale(const Vec3& s) {
    Mat4 r = identity();
    r.m[0] = s.x;
    r.m[5] = s.y;
    r.m[10] = s.z;
    return r;
}

Mat4 Mat4::rotationX(float rad) {
    Mat4 r = identity();
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    r.m[5] = c;
    r.m[6] = s;
    r.m[9] = -s;
    r.m[10] = c;
    return r;
}

Mat4 Mat4::rotationY(float rad) {
    Mat4 r = identity();
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    r.m[0] = c;
    r.m[2] = -s;
    r.m[8] = s;
    r.m[10] = c;
    return r;
}

Mat4 Mat4::rotationZ(float rad) {
    Mat4 r = identity();
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    r.m[0] = c;
    r.m[1] = s;
    r.m[4] = -s;
    r.m[5] = c;
    return r;
}

Mat4 Mat4::rotationEulerDegrees(const Vec3& degreesXYZ) {
    return rotationY(radians(degreesXYZ.y)) * rotationX(radians(degreesXYZ.x)) * rotationZ(radians(degreesXYZ.z));
}

Mat4 Mat4::perspective(float fovRadians, float aspect, float zNear, float zFar) {
    Mat4 r;
    const float f = 1.0f / std::tan(fovRadians * 0.5f);
    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = (zFar + zNear) / (zNear - zFar);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * zFar * zNear) / (zNear - zFar);
    return r;
}

Mat4 Mat4::lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
    const Vec3 f = (center - eye).normalized();
    Vec3 s = cross(f, up).normalized();
    if (s.lengthSq() < 1e-8f) {
        s = Vec3{1.0f, 0.0f, 0.0f};
    }
    const Vec3 u = cross(s, f);

    Mat4 r = identity();
    r.m[0] = s.x;
    r.m[4] = s.y;
    r.m[8] = s.z;
    r.m[1] = u.x;
    r.m[5] = u.y;
    r.m[9] = u.z;
    r.m[2] = -f.x;
    r.m[6] = -f.y;
    r.m[10] = -f.z;
    r.m[12] = -dot(s, eye);
    r.m[13] = -dot(u, eye);
    r.m[14] = dot(f, eye);
    return r;
}

Mat4 Mat4::operator*(const Mat4& o) const {
    Mat4 r;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += m[k * 4 + row] * o.m[col * 4 + k];
            }
            r.m[col * 4 + row] = sum;
        }
    }
    return r;
}

Vec3 Mat4::transformPoint(const Vec3& p) const {
    const float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
    const float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
    const float z = m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14];
    const float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
    if (std::fabs(w) > 1e-8f && std::fabs(w - 1.0f) > 1e-8f) {
        return {x / w, y / w, z / w};
    }
    return {x, y, z};
}

Vec3 Mat4::transformDirection(const Vec3& d) const {
    return {m[0] * d.x + m[4] * d.y + m[8] * d.z,
            m[1] * d.x + m[5] * d.y + m[9] * d.z,
            m[2] * d.x + m[6] * d.y + m[10] * d.z};
}

std::string toString(const Vec3& v) {
    std::ostringstream os;
    os.precision(4);
    os << "vec3(" << v.x << ", " << v.y << ", " << v.z << ")";
    return os.str();
}

std::string toString(const Color& c) {
    std::ostringstream os;
    os.precision(4);
    os << "rgb(" << c.r << ", " << c.g << ", " << c.b;
    if (c.a != 1.0f) {
        os << ", " << c.a;
    }
    os << ")";
    return os.str();
}

} // namespace aethryn
