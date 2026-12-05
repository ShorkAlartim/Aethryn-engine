#include "aethryn/physics.hpp"
#include "aethryn/assets.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <memory>

namespace aethryn {

namespace {

struct MeshTriangle {
    Vec3 a;
    Vec3 b;
    Vec3 c;
    Vec3 normal;
    Vec3 min;
    Vec3 max;
};

struct MeshShape {
    std::vector<MeshTriangle> triangles;
    Vec3 min;
    Vec3 max;
};

struct HullShape {
    std::vector<MeshTriangle> triangles;
    std::vector<Vec3> vertices;
    std::vector<Vec3> normals;
    std::vector<Vec3> edges;
    Vec3 min;
    Vec3 max;
    Vec3 center;
};

std::map<std::string, std::shared_ptr<HullShape>>& hullCache() {
    static std::map<std::string, std::shared_ptr<HullShape>> cache;
    return cache;
}

std::shared_ptr<HullShape> loadHullShape(const std::string& assetRoot, const std::string& asset,
                                         const Mat4& transform, const std::string& signature) {
    if (asset.empty()) return nullptr;
    const std::string resolved = resolveAssetPath(assetRoot, asset);
    const std::string key = resolved + "|" + signature;
    auto& cache = hullCache();
    const auto found = cache.find(key);
    if (found != cache.end()) return found->second;

    MeshData data;
    std::string error;
    if (!loadMeshFile(resolved, data, error)) {
        std::fprintf(stderr, "[aethryn] hull collider '%s': %s\n", asset.c_str(), error.c_str());
        return nullptr;
    }

    auto shape = std::make_shared<HullShape>();
    shape->min = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
                  std::numeric_limits<float>::max()};
    shape->max = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
                  -std::numeric_limits<float>::max()};

    const auto addUnique = [](std::vector<Vec3>& list, const Vec3& value, bool signInvariant) {
        for (const Vec3& existing : list) {
            const float alignment = dot(existing, value);
            if (signInvariant ? std::fabs(alignment) > 0.9999f : alignment > 0.9999f) return;
        }
        list.push_back(value);
    };
    const auto addVertex = [](std::vector<Vec3>& list, const Vec3& value) {
        for (const Vec3& existing : list) {
            if ((existing - value).lengthSq() < 1e-10f) return;
        }
        list.push_back(value);
    };

    for (size_t i = 0; i + 2 < data.indices.size(); i += 3) {
        const MeshVertex& mv0 = data.vertices[data.indices[i]];
        const MeshVertex& mv1 = data.vertices[data.indices[i + 1]];
        const MeshVertex& mv2 = data.vertices[data.indices[i + 2]];
        MeshTriangle tri;
        tri.a = transform.transformPoint({mv0.px, mv0.py, mv0.pz});
        tri.b = transform.transformPoint({mv1.px, mv1.py, mv1.pz});
        tri.c = transform.transformPoint({mv2.px, mv2.py, mv2.pz});
        tri.normal = cross(tri.b - tri.a, tri.c - tri.a).normalized();
        if (tri.normal.lengthSq() < 1e-8f) continue;
        tri.min = minVec(tri.a, minVec(tri.b, tri.c));
        tri.max = maxVec(tri.a, maxVec(tri.b, tri.c));
        shape->min = minVec(shape->min, tri.min);
        shape->max = maxVec(shape->max, tri.max);
        shape->triangles.push_back(tri);
        addVertex(shape->vertices, tri.a);
        addVertex(shape->vertices, tri.b);
        addVertex(shape->vertices, tri.c);
        addUnique(shape->normals, tri.normal, false);
        addUnique(shape->edges, (tri.b - tri.a).normalized(), true);
        addUnique(shape->edges, (tri.c - tri.b).normalized(), true);
        addUnique(shape->edges, (tri.a - tri.c).normalized(), true);
    }
    if (shape->triangles.empty()) return nullptr;
    shape->center = (shape->min + shape->max) * 0.5f;
    cache[key] = shape;
    return shape;
}

std::map<std::string, std::shared_ptr<MeshShape>>& meshCache() {
    static std::map<std::string, std::shared_ptr<MeshShape>> cache;
    return cache;
}

std::shared_ptr<MeshShape> loadMeshShape(const std::string& assetRoot, const std::string& asset,
                                         const Mat4& transform, const std::string& signature) {
    if (asset.empty()) return nullptr;
    const std::string resolved = resolveAssetPath(assetRoot, asset);
    const std::string key = resolved + "|" + signature;
    auto& cache = meshCache();
    const auto found = cache.find(key);
    if (found != cache.end()) return found->second;

    MeshData data;
    std::string error;
    if (!loadMeshFile(resolved, data, error)) {
        std::fprintf(stderr, "[aethryn] mesh collider '%s': %s\n", asset.c_str(), error.c_str());
        return nullptr;
    }

    auto shape = std::make_shared<MeshShape>();
    shape->min = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
                  std::numeric_limits<float>::max()};
    shape->max = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
                  -std::numeric_limits<float>::max()};
    for (size_t i = 0; i + 2 < data.indices.size(); i += 3) {
        const MeshVertex& mv0 = data.vertices[data.indices[i]];
        const MeshVertex& mv1 = data.vertices[data.indices[i + 1]];
        const MeshVertex& mv2 = data.vertices[data.indices[i + 2]];
        MeshTriangle tri;
        tri.a = transform.transformPoint({mv0.px, mv0.py, mv0.pz});
        tri.b = transform.transformPoint({mv1.px, mv1.py, mv1.pz});
        tri.c = transform.transformPoint({mv2.px, mv2.py, mv2.pz});
        tri.normal = cross(tri.b - tri.a, tri.c - tri.a).normalized();
        if (tri.normal.lengthSq() < 1e-8f) continue;
        tri.min = minVec(tri.a, minVec(tri.b, tri.c));
        tri.max = maxVec(tri.a, maxVec(tri.b, tri.c));
        shape->min = minVec(shape->min, tri.min);
        shape->max = maxVec(shape->max, tri.max);
        shape->triangles.push_back(tri);
    }
    if (shape->triangles.empty()) return nullptr;
    cache[key] = shape;
    return shape;
}

struct Body {
    Entity* entity = nullptr;
    uint32_t id = 0;
    Vec3 position;
    Vec3 offset;
    Vec3 center;
    Vec3 half{0.5f, 0.5f, 0.5f};
    float radius = 0.5f;
    bool sphere = false;
    bool slope = false;
    bool obb = false;
    bool mesh = false;
    bool hull = false;
    std::shared_ptr<MeshShape> meshShape;
    std::shared_ptr<HullShape> hullShape;
    Vec3 obbAxes[3];
    Vec3 obbHalf;
    std::string slopeDirection = "north";
    bool trigger = false;
    bool dynamic = false;
    float invMass = 0.0f;
    float restitution = 0.1f;
    float friction = 0.6f;
    float sideFriction = 0.0f;
    Vec3 velocity;
};

Vec3 clampVec(const Vec3& value, float minValue, float maxValue) {
    return {std::clamp(value.x, minValue, maxValue),
            std::clamp(value.y, minValue, maxValue),
            std::clamp(value.z, minValue, maxValue)};
}

Body makeBody(Entity& entity, const std::string& assetRoot) {
    Body body;
    body.entity = &entity;
    body.id = entity.id;
    body.position = getVec3Field(entity, "Transform", "position", {});
    body.offset = getVec3Field(entity, "Collider", "offset", {});
    const Vec3 scale = absVec(getVec3Field(entity, "Transform", "scale", {1.0f, 1.0f, 1.0f}));
    body.center = body.position + body.offset;

    const std::string shape = getStringField(entity, "Collider", "shape", "box");
    if (shape == "hull") {
        body.hull = true;
        const Vec3 position = getVec3Field(entity, "Transform", "position", {});
        const Vec3 rotation = getVec3Field(entity, "Transform", "rotation", {});
        const Vec3 scale = getVec3Field(entity, "Transform", "scale", {1.0f, 1.0f, 1.0f});
        const Mat4 transform =
            Mat4::translation(position) * Mat4::rotationEulerDegrees(rotation) * Mat4::scale(scale);
        char signature[256];
        std::snprintf(signature, sizeof(signature), "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f",
                      position.x, position.y, position.z, rotation.x, rotation.y, rotation.z,
                      scale.x, scale.y, scale.z);
        std::string asset = getStringField(entity, "Collider", "asset", "");
        if (asset.empty()) asset = getStringField(entity, "Model", "path", "");
        body.hullShape = loadHullShape(assetRoot, asset, transform, signature);
        body.trigger = getBoolField(entity, "Collider", "trigger", false);
        if (!body.hullShape) {
            body.hull = false;
            body.half = {0.0f, 0.0f, 0.0f};
            body.center = position;
            return body;
        }
        body.center = body.hullShape->center;
        body.half = (body.hullShape->max - body.hullShape->min) * 0.5f;
        const double colliderFriction = getNumberField(entity, "Collider", "friction", -1.0);
        if (colliderFriction >= 0.0) {
            body.friction = static_cast<float>(std::clamp(colliderFriction, 0.0, 1.0));
        }
        body.sideFriction = static_cast<float>(std::clamp(
            getNumberField(entity, "Collider", "side_friction", 0.0), 0.0, 1.0));
        return body;
    }
    if (shape == "mesh") {
        body.mesh = true;
        const Vec3 position = getVec3Field(entity, "Transform", "position", {});
        const Vec3 rotation = getVec3Field(entity, "Transform", "rotation", {});
        const Vec3 scale = getVec3Field(entity, "Transform", "scale", {1.0f, 1.0f, 1.0f});
        const Mat4 transform =
            Mat4::translation(position) * Mat4::rotationEulerDegrees(rotation) * Mat4::scale(scale);
        char signature[256];
        std::snprintf(signature, sizeof(signature), "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f",
                      position.x, position.y, position.z, rotation.x, rotation.y, rotation.z,
                      scale.x, scale.y, scale.z);
        std::string asset = getStringField(entity, "Collider", "asset", "");
        if (asset.empty()) asset = getStringField(entity, "Model", "path", "");
        body.meshShape = loadMeshShape(assetRoot, asset, transform, signature);
        body.trigger = getBoolField(entity, "Collider", "trigger", false);
        if (!body.meshShape) {
            body.mesh = false;
            body.half = {0.0f, 0.0f, 0.0f};
            body.center = position;
            return body;
        }
        body.center = (body.meshShape->min + body.meshShape->max) * 0.5f;
        body.half = (body.meshShape->max - body.meshShape->min) * 0.5f;
        const double colliderFriction = getNumberField(entity, "Collider", "friction", -1.0);
        if (colliderFriction >= 0.0) {
            body.friction = static_cast<float>(std::clamp(colliderFriction, 0.0, 1.0));
        }
        body.sideFriction = static_cast<float>(std::clamp(
            getNumberField(entity, "Collider", "side_friction", 0.0), 0.0, 1.0));
        return body;
    }
    if (shape == "obb") {
        body.obb = true;
        body.obbAxes[0] = getVec3Field(entity, "Collider", "axis_x", {1.0f, 0.0f, 0.0f}).normalized();
        body.obbAxes[1] = getVec3Field(entity, "Collider", "axis_y", {0.0f, 1.0f, 0.0f}).normalized();
        body.obbAxes[2] = getVec3Field(entity, "Collider", "axis_z", {0.0f, 0.0f, 1.0f}).normalized();
        const Vec3 size = getVec3Field(entity, "Collider", "size", {1.0f, 1.0f, 1.0f});
        body.obbHalf = absVec(size * scale) * 0.5f;
        body.obbHalf = {std::max(0.001f, body.obbHalf.x), std::max(0.001f, body.obbHalf.y),
                        std::max(0.001f, body.obbHalf.z)};
        body.half = {
            body.obbHalf.x * std::fabs(body.obbAxes[0].x) +
                body.obbHalf.y * std::fabs(body.obbAxes[1].x) +
                body.obbHalf.z * std::fabs(body.obbAxes[2].x),
            body.obbHalf.x * std::fabs(body.obbAxes[0].y) +
                body.obbHalf.y * std::fabs(body.obbAxes[1].y) +
                body.obbHalf.z * std::fabs(body.obbAxes[2].y),
            body.obbHalf.x * std::fabs(body.obbAxes[0].z) +
                body.obbHalf.y * std::fabs(body.obbAxes[1].z) +
                body.obbHalf.z * std::fabs(body.obbAxes[2].z)};
        body.trigger = false;
        return body;
    }
    body.sphere = shape == "sphere";
    if (body.sphere) {
        body.radius = static_cast<float>(getNumberField(entity, "Collider", "radius", 0.5)) *
                      std::max({scale.x, scale.y, scale.z});
        body.radius = std::max(0.001f, body.radius);
    } else {
        const Vec3 size = getVec3Field(entity, "Collider", "size", {1.0f, 1.0f, 1.0f});
        body.half = absVec(size * scale) * 0.5f;
        body.half = {std::max(0.001f, body.half.x), std::max(0.001f, body.half.y), std::max(0.001f, body.half.z)};
    }

    body.slope = shape == "slope";
    if (body.slope) {
        body.slopeDirection = getStringField(entity, "Collider", "direction", "north");
        body.trigger = false;
        return body;
    }

    body.trigger = getBoolField(entity, "Collider", "trigger", false);
    if (entity.components.find("Rigidbody") != entity.components.end()) {
        const std::string type = getStringField(entity, "Rigidbody", "type", "static");
        body.dynamic = type == "dynamic";
        if (body.dynamic) {
            const double mass = std::max(0.0001, getNumberField(entity, "Rigidbody", "mass", 1.0));
            body.invMass = static_cast<float>(1.0 / mass);
        }
        body.velocity = getVec3Field(entity, "Rigidbody", "velocity", {});
        body.restitution = static_cast<float>(std::clamp(
            getNumberField(entity, "Rigidbody", "restitution", 0.1), 0.0, 1.0));
        body.friction = static_cast<float>(std::clamp(
            getNumberField(entity, "Rigidbody", "friction", 0.6), 0.0, 1.0));
    }
    const double colliderFriction = getNumberField(entity, "Collider", "friction", -1.0);
    if (colliderFriction >= 0.0) {
        body.friction = static_cast<float>(std::clamp(colliderFriction, 0.0, 1.0));
    }
    body.sideFriction = static_cast<float>(std::clamp(
        getNumberField(entity, "Collider", "side_friction", 0.0), 0.0, 1.0));
    return body;
}

void writeTransformPosition(Body& body) {
    setField(*body.entity, "Transform", "position", Value::fromVec3(body.position));
    body.center = body.position + body.offset;
}

void moveBody(Body& body, const Vec3& delta) {
    body.position += delta;
    writeTransformPosition(body);
}

void writeVelocity(Body& body) {
    if (body.dynamic) {
        setField(*body.entity, "Rigidbody", "velocity", Value::fromVec3(body.velocity));
    }
}

bool sphereSphere(const Body& a, const Body& b, Vec3& normal, float& depth) {
    const Vec3 delta = b.center - a.center;
    const float distanceSq = delta.lengthSq();
    const float radius = a.radius + b.radius;
    if (distanceSq >= radius * radius) {
        return false;
    }
    const float len = std::sqrt(distanceSq);
    if (len < 1e-5f) {
        normal = {0.0f, 1.0f, 0.0f};
        depth = radius;
    } else {
        normal = delta / len;
        depth = radius - len;
    }
    return true;
}

bool boxBox(const Body& a, const Body& b, Vec3& normal, float& depth) {
    const Vec3 delta = b.center - a.center;
    const float overlapX = a.half.x + b.half.x - std::fabs(delta.x);
    const float overlapY = a.half.y + b.half.y - std::fabs(delta.y);
    const float overlapZ = a.half.z + b.half.z - std::fabs(delta.z);
    if (overlapX <= 0.0f || overlapY <= 0.0f || overlapZ <= 0.0f) {
        return false;
    }

    if (overlapX <= overlapY && overlapX <= overlapZ) {
        normal = {delta.x < 0.0f ? -1.0f : 1.0f, 0.0f, 0.0f};
        depth = overlapX;
    } else if (overlapY <= overlapZ) {
        normal = {0.0f, delta.y < 0.0f ? -1.0f : 1.0f, 0.0f};
        depth = overlapY;
    } else {
        normal = {0.0f, 0.0f, delta.z < 0.0f ? -1.0f : 1.0f};
        depth = overlapZ;
    }
    return true;
}

// normal points from the sphere towards the box.
bool sphereBox(const Body& sphere, const Body& box, Vec3& normal, float& depth) {
    const Vec3 minCorner = box.center - box.half;
    const Vec3 maxCorner = box.center + box.half;
    const Vec3 closest{std::clamp(sphere.center.x, minCorner.x, maxCorner.x),
                       std::clamp(sphere.center.y, minCorner.y, maxCorner.y),
                       std::clamp(sphere.center.z, minCorner.z, maxCorner.z)};
    const Vec3 delta = sphere.center - closest;
    const float distanceSq = delta.lengthSq();
    if (distanceSq > 1e-10f) {
        const float len = std::sqrt(distanceSq);
        if (len >= sphere.radius) {
            return false;
        }
        normal = -(delta / len);
        depth = sphere.radius - len;
        return true;
    }

    // Sphere center is inside the box: push out through the nearest face.
    const Vec3 centerDelta = sphere.center - box.center;
    const float distX = box.half.x - std::fabs(centerDelta.x);
    const float distY = box.half.y - std::fabs(centerDelta.y);
    const float distZ = box.half.z - std::fabs(centerDelta.z);
    if (distX <= distY && distX <= distZ) {
        normal = {centerDelta.x < 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f};
        depth = sphere.radius + distX;
    } else if (distY <= distZ) {
        normal = {0.0f, centerDelta.y < 0.0f ? 1.0f : -1.0f, 0.0f};
        depth = sphere.radius + distY;
    } else {
        normal = {0.0f, 0.0f, centerDelta.z < 0.0f ? 1.0f : -1.0f};
        depth = sphere.radius + distZ;
    }
    return true;
}

bool obbAabb(const Body& obb, const Body& box, Vec3& normal, float& depth) {
    const Vec3 centerDelta = box.center - obb.center;
    float bestDepth = std::numeric_limits<float>::max();
    Vec3 bestAxis{0.0f, 1.0f, 0.0f};

    const auto testAxis = [&](Vec3 axis) {
        const float lengthSq = axis.lengthSq();
        if (lengthSq < 1e-10f) return true;
        axis = axis / std::sqrt(lengthSq);
        const float obbRadius = obb.obbHalf.x * std::fabs(dot(obb.obbAxes[0], axis)) +
                                obb.obbHalf.y * std::fabs(dot(obb.obbAxes[1], axis)) +
                                obb.obbHalf.z * std::fabs(dot(obb.obbAxes[2], axis));
        const float boxRadius = box.half.x * std::fabs(axis.x) +
                                box.half.y * std::fabs(axis.y) +
                                box.half.z * std::fabs(axis.z);
        const float distance = dot(centerDelta, axis);
        const float overlap = obbRadius + boxRadius - std::fabs(distance);
        if (overlap <= 0.0f) return false;
        if (overlap < bestDepth) {
            bestDepth = overlap;
            bestAxis = distance >= 0.0f ? axis : -axis;
        }
        return true;
    };

    const Vec3 worldAxes[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    for (const Vec3& axis : obb.obbAxes) {
        if (!testAxis(axis)) return false;
    }
    for (const Vec3& axis : worldAxes) {
        if (!testAxis(axis)) return false;
    }
    for (const Vec3& obbAxis : obb.obbAxes) {
        for (const Vec3& worldAxis : worldAxes) {
            if (!testAxis(cross(obbAxis, worldAxis))) return false;
        }
    }
    if (bestDepth == std::numeric_limits<float>::max()) return false;
    normal = bestAxis;
    depth = bestDepth;
    return true;
}

bool rayObb(const Vec3& origin, const Vec3& direction, const Body& body,
            float maxDistance, float& t, Vec3& normal) {
    const Vec3 localOrigin{
        dot(origin - body.center, body.obbAxes[0]),
        dot(origin - body.center, body.obbAxes[1]),
        dot(origin - body.center, body.obbAxes[2])};
    const Vec3 localDirection{
        dot(direction, body.obbAxes[0]),
        dot(direction, body.obbAxes[1]),
        dot(direction, body.obbAxes[2])};
    float tMin = 0.0f;
    float tMax = maxDistance;
    int axis = -1;
    float sign = 1.0f;
    const float origins[3] = {localOrigin.x, localOrigin.y, localOrigin.z};
    const float dirs[3] = {localDirection.x, localDirection.y, localDirection.z};
    const float mins[3] = {-body.obbHalf.x, -body.obbHalf.y, -body.obbHalf.z};
    const float maxs[3] = {body.obbHalf.x, body.obbHalf.y, body.obbHalf.z};
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(dirs[i]) < 1e-8f) {
            if (origins[i] < mins[i] || origins[i] > maxs[i]) return false;
            continue;
        }
        float t1 = (mins[i] - origins[i]) / dirs[i];
        float t2 = (maxs[i] - origins[i]) / dirs[i];
        float s = -1.0f;
        if (t1 > t2) {
            std::swap(t1, t2);
            s = 1.0f;
        }
        if (t1 > tMin) {
            tMin = t1;
            axis = i;
            sign = s;
        }
        tMax = std::min(tMax, t2);
        if (tMin > tMax) return false;
    }
    if (axis < 0 || tMin < 0.0f || tMin > maxDistance) return false;
    Vec3 localNormal{0.0f, 0.0f, 0.0f};
    if (axis == 0) localNormal.x = sign;
    else if (axis == 1) localNormal.y = sign;
    else localNormal.z = sign;
    normal = (body.obbAxes[0] * localNormal.x + body.obbAxes[1] * localNormal.y +
              body.obbAxes[2] * localNormal.z).normalized();
    if (dot(normal, direction) > 0.0f) normal = -normal;
    t = tMin;
    return true;
}

Vec3 triangleCenter(const MeshTriangle& tri) {
    return (tri.a + tri.b + tri.c) * (1.0f / 3.0f);
}

Vec3 closestPointOnTriangle(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c) {
    const Vec3 ab = b - a;
    const Vec3 ac = c - a;
    const Vec3 ap = p - a;
    const float d1 = dot(ab, ap);
    const float d2 = dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return a;
    const Vec3 bp = p - b;
    const float d3 = dot(ab, bp);
    const float d4 = dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const float v = d1 / (d1 - d3);
        return a + ab * v;
    }
    const Vec3 cp = p - c;
    const float d5 = dot(ab, cp);
    const float d6 = dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const float w = d2 / (d2 - d6);
        return a + ac * w;
    }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return b + (c - b) * w;
    }
    const float denom = 1.0f / (va + vb + vc);
    const float v = vb * denom;
    const float w = vc * denom;
    return a + ab * v + ac * w;
}

bool sphereTriangle(const Body& sphere, const MeshTriangle& tri, Vec3& normal, float& depth) {
    const Vec3 q = closestPointOnTriangle(sphere.center, tri.a, tri.b, tri.c);
    const Vec3 delta = q - sphere.center;
    const float distanceSq = delta.lengthSq();
    if (distanceSq > sphere.radius * sphere.radius) return false;
    const float distance = std::sqrt(distanceSq);
    normal = distance > 1e-6f ? delta / distance : tri.normal;
    if (dot(normal, triangleCenter(tri) - sphere.center) < 0.0f) normal = -normal;
    depth = sphere.radius - distance;
    return depth > 0.0f;
}

bool pointInTriangle(const Vec3& p, const MeshTriangle& tri) {
    const Vec3 c1 = cross(tri.b - tri.a, p - tri.a);
    const Vec3 c2 = cross(tri.c - tri.b, p - tri.b);
    const Vec3 c3 = cross(tri.a - tri.c, p - tri.c);
    const float d1 = dot(c1, tri.normal);
    const float d2 = dot(c2, tri.normal);
    const float d3 = dot(c3, tri.normal);
    return (d1 >= -1e-5f && d2 >= -1e-5f && d3 >= -1e-5f) ||
           (d1 <= 1e-5f && d2 <= 1e-5f && d3 <= 1e-5f);
}

bool aabbTriangle(const Body& box, const MeshTriangle& tri, Vec3& normal, float& depth) {
    const Vec3 center = box.center;
    const Vec3 extent = box.half;

    const float planeDistance = dot(center - tri.a, tri.normal);
    const float support = extent.x * std::fabs(tri.normal.x) +
                          extent.y * std::fabs(tri.normal.y) +
                          extent.z * std::fabs(tri.normal.z);
    if (std::fabs(planeDistance) <= support) {
        const Vec3 projected = center - tri.normal * planeDistance;
        if (pointInTriangle(projected, tri)) {
            normal = planeDistance >= 0.0f ? -tri.normal : tri.normal;
            depth = support - std::fabs(planeDistance);
            return depth > 0.0f;
        }
    }

    const Vec3 closest = closestPointOnTriangle(center, tri.a, tri.b, tri.c);
    Vec3 delta = closest - center;
    const float distanceSq = delta.lengthSq();
    if (distanceSq < 1e-12f) {
        normal = planeDistance >= 0.0f ? -tri.normal : tri.normal;
        depth = support;
        return depth > 0.0f;
    }
    const float distance = std::sqrt(distanceSq);
    const Vec3 direction = delta / distance;

    // Near a coplanar seam the closest point lies on an edge, but the real
    // contact is still the face. Use the face normal instead of an edge normal.
    if (std::fabs(dot(direction, tri.normal)) > 0.85f) {
        const float faceDepth = support - std::fabs(planeDistance);
        if (faceDepth <= 0.0f) return false;
        normal = planeDistance >= 0.0f ? -tri.normal : tri.normal;
        depth = faceDepth;
        return true;
    }

    const float directionalSupport = extent.x * std::fabs(direction.x) +
                                     extent.y * std::fabs(direction.y) +
                                     extent.z * std::fabs(direction.z);
    if (distance >= directionalSupport) return false;
    normal = direction;
    depth = directionalSupport - distance;
    return depth > 0.0f;
}

bool trianglesContact(const Body& a, const std::vector<MeshTriangle>& triangles,
                      Vec3& normal, float& depth) {
    const Vec3 aHalf = a.sphere ? Vec3{a.radius, a.radius, a.radius} : a.half;
    bool found = false;
    float best = 0.0f;
    Vec3 bestNormal{0.0f, 1.0f, 0.0f};
    for (const MeshTriangle& tri : triangles) {
        if (a.center.x + aHalf.x < tri.min.x - 0.02f || a.center.x - aHalf.x > tri.max.x + 0.02f ||
            a.center.y + aHalf.y < tri.min.y - 0.02f || a.center.y - aHalf.y > tri.max.y + 0.02f ||
            a.center.z + aHalf.z < tri.min.z - 0.02f || a.center.z - aHalf.z > tri.max.z + 0.02f) {
            continue;
        }
        Vec3 n;
        float d = 0.0f;
        const bool hit = a.sphere ? sphereTriangle(a, tri, n, d) : aabbTriangle(a, tri, n, d);
        if (hit && d > best) {
            best = d;
            bestNormal = n;
            found = true;
        }
    }
    if (!found) return false;
    normal = bestNormal;
    depth = best;
    return true;
}

bool meshContact(const Body& a, const Body& b, Vec3& normal, float& depth) {
    if (!b.meshShape || a.mesh) return false;
    return trianglesContact(a, b.meshShape->triangles, normal, depth);
}

bool boxHull(const Body& box, const Body& hull, Vec3& normal, float& depth) {
    if (!hull.hullShape) return false;
    const HullShape& shape = *hull.hullShape;
    if (shape.vertices.empty() || shape.normals.empty()) return false;

    float best = std::numeric_limits<float>::max();
    Vec3 bestAxis{0.0f, 1.0f, 0.0f};
    const auto testAxis = [&](Vec3 axis) {
        const float lengthSq = axis.lengthSq();
        if (lengthSq < 1e-10f) return true;
        axis = axis * (1.0f / std::sqrt(lengthSq));
        float hullMin = std::numeric_limits<float>::max();
        float hullMax = -std::numeric_limits<float>::max();
        for (const Vec3& vertex : shape.vertices) {
            const float projection = dot(vertex, axis);
            hullMin = std::min(hullMin, projection);
            hullMax = std::max(hullMax, projection);
        }
        const float centerProjection = dot(box.center, axis);
        const float radius = box.half.x * std::fabs(axis.x) + box.half.y * std::fabs(axis.y) +
                             box.half.z * std::fabs(axis.z);
        const float boxMin = centerProjection - radius;
        const float boxMax = centerProjection + radius;
        const float overlap = std::min(hullMax, boxMax) - std::max(hullMin, boxMin);
        if (overlap <= 0.0f) return false;
        if (overlap < best) {
            best = overlap;
            bestAxis = axis;
        }
        return true;
    };

    const Vec3 boxAxes[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    for (const Vec3& axis : boxAxes) {
        if (!testAxis(axis)) return false;
    }
    for (const Vec3& axis : shape.normals) {
        if (!testAxis(axis)) return false;
    }
    for (const Vec3& edge : shape.edges) {
        for (const Vec3& axis : boxAxes) {
            if (!testAxis(cross(edge, axis))) return false;
        }
    }
    if (best == std::numeric_limits<float>::max()) return false;
    if (dot(bestAxis, shape.center - box.center) < 0.0f) bestAxis = -bestAxis;
    normal = bestAxis;
    depth = best;
    return true;
}

bool rayTriangle(const Vec3& origin, const Vec3& direction, const MeshTriangle& tri,
                 float maxDistance, float& t, Vec3& normal) {
    const Vec3 edge1 = tri.b - tri.a;
    const Vec3 edge2 = tri.c - tri.a;
    const Vec3 pvec = cross(direction, edge2);
    const float det = dot(edge1, pvec);
    if (std::fabs(det) < 1e-8f) return false;
    const float invDet = 1.0f / det;
    const Vec3 tvec = origin - tri.a;
    const float u = dot(tvec, pvec) * invDet;
    if (u < 0.0f || u > 1.0f) return false;
    const Vec3 qvec = cross(tvec, edge1);
    const float v = dot(direction, qvec) * invDet;
    if (v < 0.0f || u + v > 1.0f) return false;
    const float hit = dot(edge2, qvec) * invDet;
    if (hit < 0.0f || hit > maxDistance) return false;
    t = hit;
    normal = tri.normal;
    if (dot(normal, direction) > 0.0f) normal = -normal;
    return true;
}

bool collide(const Body& a, const Body& b, Vec3& normal, float& depth) {
    if (b.hull) {
        if (!b.hullShape || a.hull) return false;
        if (a.sphere) return trianglesContact(a, b.hullShape->triangles, normal, depth);
        return boxHull(a, b, normal, depth);
    }
    if (b.mesh) return meshContact(a, b, normal, depth);
    if (a.mesh || a.hull) return false;
    if (a.obb || b.obb) {
        if (a.obb && b.obb) return false;
        if (b.obb) {
            Vec3 n;
            float d = 0.0f;
            if (!obbAabb(b, a, n, d)) return false;
            normal = -n;
            depth = d;
            return true;
        }
        return obbAabb(a, b, normal, depth);
    }

    if (a.sphere && b.sphere) {
        return sphereSphere(a, b, normal, depth);
    }
    if (!a.sphere && !b.sphere) {
        return boxBox(a, b, normal, depth);
    }
    if (a.sphere && !b.sphere) {
        return sphereBox(a, b, normal, depth);
    }
    Vec3 reversedNormal;
    float reversedDepth = 0.0f;
    if (!sphereBox(b, a, reversedNormal, reversedDepth)) {
        return false;
    }
    normal = -reversedNormal;
    depth = reversedDepth;
    return true;
}

bool raySphere(const Vec3& origin, const Vec3& direction, const Body& body, float maxDistance, float& t) {
    const Vec3 oc = origin - body.center;
    const float b = dot(oc, direction);
    const float c = oc.lengthSq() - body.radius * body.radius;
    const float discriminant = b * b - c;
    if (discriminant < 0.0f) return false;
    const float sqrtD = std::sqrt(discriminant);
    float hit = -b - sqrtD;
    if (hit < 0.0f) hit = -b + sqrtD;
    if (hit < 0.0f || hit > maxDistance) return false;
    t = hit;
    return true;
}

bool rayBox(const Vec3& origin, const Vec3& direction, const Body& body, float maxDistance, float& t, Vec3& normal) {
    const Vec3 minCorner = body.center - body.half;
    const Vec3 maxCorner = body.center + body.half;
    float tMin = 0.0f;
    float tMax = maxDistance;
    int axis = -1;
    float sign = 1.0f;
    const float origins[3] = {origin.x, origin.y, origin.z};
    const float dirs[3] = {direction.x, direction.y, direction.z};
    const float mins[3] = {minCorner.x, minCorner.y, minCorner.z};
    const float maxs[3] = {maxCorner.x, maxCorner.y, maxCorner.z};

    for (int i = 0; i < 3; ++i) {
        if (std::fabs(dirs[i]) < 1e-8f) {
            if (origins[i] < mins[i] || origins[i] > maxs[i]) return false;
            continue;
        }
        float t1 = (mins[i] - origins[i]) / dirs[i];
        float t2 = (maxs[i] - origins[i]) / dirs[i];
        float s = -1.0f;
        if (t1 > t2) {
            std::swap(t1, t2);
            s = 1.0f;
        }
        if (t1 > tMin) {
            tMin = t1;
            axis = i;
            sign = s;
        }
        tMax = std::min(tMax, t2);
        if (tMin > tMax) return false;
    }
    if (tMin > maxDistance) return false;
    t = tMin;
    normal = {0.0f, 0.0f, 0.0f};
    if (axis == 0) normal.x = sign;
    else if (axis == 1) normal.y = sign;
    else if (axis == 2) normal.z = sign;
    else normal = {0.0f, 1.0f, 0.0f};
    return true;
}

float slopeT(const Body& slope, const Vec3& point) {
    float t = 0.5f;
    const float width = std::max(0.0001f, slope.half.x * 2.0f);
    const float depth = std::max(0.0001f, slope.half.z * 2.0f);
    if (slope.slopeDirection == "south") {
        t = (point.z - (slope.center.z - slope.half.z)) / depth;
    } else if (slope.slopeDirection == "east") {
        t = (point.x - (slope.center.x - slope.half.x)) / width;
    } else if (slope.slopeDirection == "west") {
        t = ((slope.center.x + slope.half.x) - point.x) / width;
    } else {
        t = ((slope.center.z + slope.half.z) - point.z) / depth;
    }
    return std::clamp(t, 0.0f, 1.0f);
}

float slopeSurfaceY(const Body& slope, const Vec3& point) {
    return (slope.center.y - slope.half.y) + slopeT(slope, point) * slope.half.y * 2.0f;
}

Vec3 slopeNormal(const Body& slope) {
    const float height = std::max(0.0001f, slope.half.y * 2.0f);
    Vec3 n{0.0f, 1.0f, 0.0f};
    if (slope.slopeDirection == "south") {
        n = {0.0f, 1.0f, -height / std::max(0.0001f, slope.half.z * 2.0f)};
    } else if (slope.slopeDirection == "east") {
        n = {-height / std::max(0.0001f, slope.half.x * 2.0f), 1.0f, 0.0f};
    } else if (slope.slopeDirection == "west") {
        n = {height / std::max(0.0001f, slope.half.x * 2.0f), 1.0f, 0.0f};
    } else {
        n = {0.0f, 1.0f, height / std::max(0.0001f, slope.half.z * 2.0f)};
    }
    return n.normalized();
}

bool raySlope(const Vec3& origin, const Vec3& direction, const Body& slope,
              float maxDistance, float& t, Vec3& normal) {
    const Vec3 n = slopeNormal(slope);
    const float denom = dot(n, direction);
    if (std::fabs(denom) < 1e-8f) return false;
    const Vec3 planePoint{slope.center.x, slope.center.y, slope.center.z};
    const float planeD = dot(n, planePoint);
    const float hit = (planeD - dot(n, origin)) / denom;
    if (hit < 0.0f || hit > maxDistance) return false;
    const Vec3 point = origin + direction * hit;
    if (std::fabs(point.x - slope.center.x) > slope.half.x + 0.01f ||
        std::fabs(point.z - slope.center.z) > slope.half.z + 0.01f) {
        return false;
    }
    const float base = slope.center.y - slope.half.y;
    if (point.y < base - 0.01f || point.y > base + slope.half.y * 2.0f + 0.01f) {
        return false;
    }
    t = hit;
    normal = n;
    return true;
}

std::pair<uint32_t, uint32_t> pairKey(uint32_t a, uint32_t b) {
    return a < b ? std::make_pair(a, b) : std::make_pair(b, a);
}

} // namespace

void Physics::reset() {
    activeCollisions_.clear();
    activeTriggers_.clear();
    meshCache().clear();
    hullCache().clear();
}

void Physics::step(World& world, double dt, std::vector<CollisionEvent>& events) {
    const float delta = static_cast<float>(std::clamp(dt, 0.0, 0.05));
    if (delta <= 0.0f) return;

    const auto entities = world.all();
    std::vector<Body> bodies;
    std::vector<Body> slopes;
    bodies.reserve(entities.size());
    slopes.reserve(4);
    for (Entity* entity : entities) {
        if (!entity || !world.getComponent(*entity, "Collider") || !world.getComponent(*entity, "Transform")) {
            continue;
        }
        if (!getBoolField(*entity, "Collider", "enabled", true)) {
            continue;
        }
        Body body = makeBody(*entity, assetRoot);
        if (body.slope) {
            slopes.push_back(body);
            continue;
        }

        if (body.dynamic) {
            const bool useGravity = getBoolField(*entity, "Rigidbody", "gravity", true);
            if (useGravity) {
                body.velocity += gravity * delta;
            }
            const double damping = std::clamp(getNumberField(*entity, "Rigidbody", "damping", 0.0), 0.0, 10.0);
            body.velocity *= static_cast<float>(std::max(0.0, 1.0 - damping * delta));
            if (!body.velocity.isFinite()) body.velocity = {};
            body.velocity = clampVec(body.velocity, -1000.0f, 1000.0f);
            body.position += body.velocity * delta;
            if (!body.position.isFinite()) body.position = {};
            writeTransformPosition(body);
            writeVelocity(body);
        }
        bodies.push_back(body);
    }

    // Slope colliders are one-way walkable surfaces.
    if (!slopes.empty()) {
        for (Body& body : bodies) {
            if (!body.dynamic) continue;
            for (const Body& slope : slopes) {
                if (body.center.x < slope.center.x - slope.half.x ||
                    body.center.x > slope.center.x + slope.half.x ||
                    body.center.z < slope.center.z - slope.half.z ||
                    body.center.z > slope.center.z + slope.half.z) {
                    continue;
                }
                const float surfaceY = slopeSurfaceY(slope, body.center);
                const float bottom = body.center.y - (body.sphere ? body.radius : body.half.y);
                const float lift = surfaceY - bottom;
                if (lift > 0.0f && lift <= 0.8f && body.velocity.y <= 1.0f) {
                    moveBody(body, Vec3{0.0f, lift, 0.0f});
                    if (body.velocity.y < 0.0f) body.velocity.y = 0.0f;
                    writeVelocity(body);
                }
            }
        }
    }

    std::set<std::pair<uint32_t, uint32_t>> currentCollisions;
    std::set<std::pair<uint32_t, uint32_t>> currentTriggers;

    std::vector<size_t> dynamicIndices;
    dynamicIndices.reserve(bodies.size());
    for (size_t i = 0; i < bodies.size(); ++i) {
        if (bodies[i].dynamic) dynamicIndices.push_back(i);
    }

    for (size_t i : dynamicIndices) {
        Body& a = bodies[i];

        for (size_t j = 0; j < bodies.size(); ++j) {
            if (j == i) continue;
            Body& b = bodies[j];
            if (b.dynamic && j < i) continue;

            const Vec3 aHalf = a.sphere ? Vec3{a.radius, a.radius, a.radius} : a.half;
            const Vec3 bHalf = b.sphere ? Vec3{b.radius, b.radius, b.radius} : b.half;
            if (std::fabs(a.center.x - b.center.x) > aHalf.x + bHalf.x + 0.02f ||
                std::fabs(a.center.y - b.center.y) > aHalf.y + bHalf.y + 0.02f ||
                std::fabs(a.center.z - b.center.z) > aHalf.z + bHalf.z + 0.02f) {
                continue;
            }

            Vec3 normal;
            float depth = 0.0f;
            if (!collide(a, b, normal, depth) || depth <= 0.0f) {
                continue;
            }

            const auto key = pairKey(a.id, b.id);
            if (a.trigger || b.trigger) {
                currentTriggers.insert(key);
                if (activeTriggers_.find(key) == activeTriggers_.end()) {
                    events.push_back(CollisionEvent{a.id, b.id, true});
                }
                continue;
            }

            currentCollisions.insert(key);
            if (activeCollisions_.find(key) == activeCollisions_.end()) {
                events.push_back(CollisionEvent{a.id, b.id, false});
            }

            const float invSum = a.invMass + b.invMass;
            if (invSum <= 0.0f) {
                continue;
            }

            // Walkable mesh surfaces lift the body vertically instead of
            // pushing it along the slope normal (which would shove it back).
            if ((b.mesh || b.hull) && b.invMass <= 0.0f && normal.y < -0.5f) {
                if (a.invMass > 0.0f) {
                    const float lift = std::min(depth / std::max(0.2f, -normal.y), 0.8f);
                    moveBody(a, Vec3{0.0f, lift, 0.0f});
                    if (a.velocity.y < 0.0f) a.velocity.y = 0.0f;
                    writeVelocity(a);
                }
                continue;
            }

            const float correctionMagnitude = std::max(depth - 0.001f, 0.0f) * 1.0f / invSum;
            const Vec3 correction = normal * correctionMagnitude;
            if (a.invMass > 0.0f) moveBody(a, -correction * a.invMass);
            if (b.invMass > 0.0f) moveBody(b, correction * b.invMass);

            Vec3 relativeVelocity = b.velocity - a.velocity;
            const float velocityAlongNormal = dot(relativeVelocity, normal);
            if (velocityAlongNormal > 0.0f) {
                writeVelocity(a);
                writeVelocity(b);
                continue;
            }

            float restitution = std::min(a.restitution, b.restitution);
            if (std::fabs(velocityAlongNormal) < 0.5f) {
                restitution = 0.0f;
            }
            const float impulseMagnitude = -(1.0f + restitution) * velocityAlongNormal / invSum;
            const Vec3 impulse = normal * impulseMagnitude;
            a.velocity -= impulse * a.invMass;
            b.velocity += impulse * b.invMass;

            relativeVelocity = b.velocity - a.velocity;
            Vec3 tangent = relativeVelocity - normal * dot(relativeVelocity, normal);
            const float tangentLength = tangent.length();
            if (tangentLength > 1e-4f) {
                tangent = tangent / tangentLength;
                float frictionImpulse = -dot(relativeVelocity, tangent) / invSum;
                const bool sideContact = std::fabs(normal.y) < 0.6f;
                const float frictionA = sideContact ? a.sideFriction : a.friction;
                const float frictionB = sideContact ? b.sideFriction : b.friction;
                const float mu = std::sqrt(std::max(0.0f, frictionA * frictionB));
                frictionImpulse = std::clamp(frictionImpulse, -impulseMagnitude * mu, impulseMagnitude * mu);
                const Vec3 friction = tangent * frictionImpulse;
                a.velocity -= friction * a.invMass;
                b.velocity += friction * b.invMass;
            }

            if (!a.velocity.isFinite()) a.velocity = {};
            if (!b.velocity.isFinite()) b.velocity = {};
            writeVelocity(a);
            writeVelocity(b);
        }
    }

    activeCollisions_ = std::move(currentCollisions);
    activeTriggers_ = std::move(currentTriggers);
}

bool Physics::raycast(World& world, const Vec3& origin, const Vec3& direction,
                      float maxDistance, uint32_t ignoreEntity, RayHit& out) {
    out = RayHit{};
    const Vec3 dir = direction.normalized();
    if (dir.lengthSq() < 1e-8f || maxDistance <= 0.0f) {
        return false;
    }

    float nearest = maxDistance;
    bool found = false;

    for (Entity* entity : world.all()) {
        if (!entity || entity->id == ignoreEntity) continue;
        if (!world.getComponent(*entity, "Collider") || !world.getComponent(*entity, "Transform")) continue;
        if (!getBoolField(*entity, "Collider", "enabled", true)) continue;

        const Body body = makeBody(*entity, assetRoot);
        float t = 0.0f;
        Vec3 normal{0.0f, 1.0f, 0.0f};
        bool hit = false;
        if (body.obb) {
            hit = rayObb(origin, dir, body, nearest, t, normal);
        } else if (body.mesh || body.hull) {
            const auto* triangles = body.hull ? (body.hullShape ? &body.hullShape->triangles : nullptr)
                                              : (body.meshShape ? &body.meshShape->triangles : nullptr);
            if (triangles) {
                for (const MeshTriangle& tri : *triangles) {
                    float triT = 0.0f;
                    Vec3 triNormal{0.0f, 1.0f, 0.0f};
                    if (rayTriangle(origin, dir, tri, nearest, triT, triNormal) && triT < nearest) {
                        nearest = triT;
                        hit = true;
                        t = triT;
                        normal = triNormal;
                    }
                }
            }
        } else if (body.slope) {
            hit = raySlope(origin, dir, body, nearest, t, normal);
        } else if (body.sphere) {
            hit = raySphere(origin, dir, body, nearest, t);
            if (hit) {
                normal = (origin + dir * t - body.center).normalized();
            }
        } else {
            hit = rayBox(origin, dir, body, nearest, t, normal);
        }

        if (hit && t <= nearest) {
            nearest = t;
            found = true;
            out.hit = true;
            out.entity = entity->id;
            out.point = origin + dir * t;
            out.normal = normal;
            out.distance = t;
        }
    }
    return found;
}

} // namespace aethryn
