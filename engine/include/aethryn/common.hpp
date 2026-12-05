#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <algorithm>

namespace aethryn {

constexpr float kPi = 3.14159265358979323846f;

float radians(float degrees);
float degrees(float radiansF);

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    explicit Vec3(float v) : x(v), y(v), z(v) {}

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator*(const Vec3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3 operator/(const Vec3& o) const { return {x / o.x, y / o.y, z / o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }

    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }

    float lengthSq() const { return x * x + y * y + z * z; }
    float length() const { return std::sqrt(lengthSq()); }
    Vec3 normalized() const {
        const float len = length();
        return len > 1e-8f ? Vec3{x / len, y / len, z / len} : Vec3{0.0f, 0.0f, 0.0f};
    }
    bool isFinite() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(z); }
};

inline Vec3 operator*(float s, const Vec3& v) { return v * s; }
inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float distance(const Vec3& a, const Vec3& b) { return (a - b).length(); }
inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
inline Vec3 minVec(const Vec3& a, const Vec3& b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
inline Vec3 maxVec(const Vec3& a, const Vec3& b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }
inline Vec3 absVec(const Vec3& v) { return {std::fabs(v.x), std::fabs(v.y), std::fabs(v.z)}; }

struct Color {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;

    Color() = default;
    Color(float r_, float g_, float b_, float a_ = 1.0f) : r(r_), g(g_), b(b_), a(a_) {}
};

inline uint32_t colorToRGBA8(const Color& c) {
    auto clamp01 = [](float v) { return std::max(0.0f, std::min(1.0f, v)); };
    const uint32_t r = static_cast<uint32_t>(clamp01(c.r) * 255.0f + 0.5f);
    const uint32_t g = static_cast<uint32_t>(clamp01(c.g) * 255.0f + 0.5f);
    const uint32_t b = static_cast<uint32_t>(clamp01(c.b) * 255.0f + 0.5f);
    const uint32_t a = static_cast<uint32_t>(clamp01(c.a) * 255.0f + 0.5f);
    return r | (g << 8) | (b << 16) | (a << 24);
}

struct Mat4 {
    // Column-major storage, compatible with OpenGL / sokol_gfx.
    float m[16] = {};

    Mat4() = default;
    explicit Mat4(float diagonal);

    static Mat4 identity();
    static Mat4 translation(const Vec3& t);
    static Mat4 scale(const Vec3& s);
    static Mat4 rotationX(float rad);
    static Mat4 rotationY(float rad);
    static Mat4 rotationZ(float rad);
    // Yaw (Y), pitch (X), roll (Z), input in degrees.
    static Mat4 rotationEulerDegrees(const Vec3& degreesXYZ);
    static Mat4 perspective(float fovRadians, float aspect, float zNear, float zFar);
    static Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up);

    Mat4 operator*(const Mat4& o) const;
    Vec3 transformPoint(const Vec3& p) const;
    Vec3 transformDirection(const Vec3& d) const;
    const float* data() const { return m; }
    float* data() { return m; }
};

struct CameraState {
    Vec3 position{0.0f, 4.0f, 10.0f};
    Vec3 lookAt{0.0f, 1.0f, 0.0f};
    float fov = 60.0f;
    float nearPlane = 0.1f;
    float farPlane = 500.0f;
};

struct LightState {
    Vec3 direction{-0.45f, -1.0f, -0.35f};
    Color color{1.0f, 0.96f, 0.88f, 1.0f};
    float intensity = 1.0f;
};

struct Config {
    int width = 1280;
    int height = 720;
    std::string title = "Aethryn";
    bool vsync = true;
    bool resizable = true;
    bool escapeQuits = false;
    bool alwaysOnTop = false;
    Vec3 gravity{0.0f, -9.81f, 0.0f};
    Color clearColor{0.075f, 0.095f, 0.14f, 1.0f};
    float ambient = 0.30f;
    bool showStats = false;
};

struct MenuState {
    bool visible = false;
    std::string title = "MULTIPLAYER";
    std::string server = "127.0.0.1";
    int port = 7777;
    int focus = 0; // 0 = server, 1 = port, 2 = connect, 3 = resume
    bool connectRequested = false;
    bool resumeRequested = false;
    std::string status;
};

struct HudState {
    bool visible = false;
    bool crosshair = false;
    float health = 100.0f;
    float healthMax = 100.0f;
    int ammo = 0;
    int ammoReserve = 0;
    int score = 0;
    int wave = 0;
    float hitMarker = 0.0f;
    std::string message;
    MenuState menu;
};

std::string toString(const Vec3& v);
std::string toString(const Color& c);

} // namespace aethryn
