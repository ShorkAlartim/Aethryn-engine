#include "aethryn/physics.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace aethryn {

namespace {

struct Body {
    Entity* entity = nullptr;
    uint32_t id = 0;
    Vec3 position;
    Vec3 offset;
    Vec3 center;
    Vec3 half{0.5f, 0.5f, 0.5f};
    float radius = 0.5f;
    bool sphere = false;
    bool trigger = false;
    bool dynamic = false;
    float invMass = 0.0f;
    float restitution = 0.1f;
    float friction = 0.6f;
    Vec3 velocity;
};

Vec3 clampVec(const Vec3& value, float minValue, float maxValue) {
    return {std::clamp(value.x, minValue, maxValue),
            std::clamp(value.y, minValue, maxValue),
            std::clamp(value.z, minValue, maxValue)};
}

Body makeBody(Entity& entity) {
    Body body;
    body.entity = &entity;
    body.id = entity.id;
    body.position = getVec3Field(entity, "Transform", "position", {});
    body.offset = getVec3Field(entity, "Collider", "offset", {});
    const Vec3 scale = absVec(getVec3Field(entity, "Transform", "scale", {1.0f, 1.0f, 1.0f}));
    body.center = body.position + body.offset;

    const std::string shape = getStringField(entity, "Collider", "shape", "box");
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

bool collide(const Body& a, const Body& b, Vec3& normal, float& depth) {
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

std::pair<uint32_t, uint32_t> pairKey(uint32_t a, uint32_t b) {
    return a < b ? std::make_pair(a, b) : std::make_pair(b, a);
}

} // namespace

void Physics::reset() {
    activeCollisions_.clear();
    activeTriggers_.clear();
}

void Physics::step(World& world, double dt, std::vector<CollisionEvent>& events) {
    const float delta = static_cast<float>(std::clamp(dt, 0.0, 0.05));
    if (delta <= 0.0f) return;

    std::vector<Body> bodies;
    for (Entity* entity : world.all()) {
        if (!entity || !world.getComponent(*entity, "Collider") || !world.getComponent(*entity, "Transform")) {
            continue;
        }
        if (!getBoolField(*entity, "Collider", "enabled", true)) {
            continue;
        }
        Body body = makeBody(*entity);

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

    std::set<std::pair<uint32_t, uint32_t>> currentCollisions;
    std::set<std::pair<uint32_t, uint32_t>> currentTriggers;

    for (size_t i = 0; i < bodies.size(); ++i) {
        for (size_t j = i + 1; j < bodies.size(); ++j) {
            Body& a = bodies[i];
            Body& b = bodies[j];
            if (!a.dynamic && !b.dynamic && !a.trigger && !b.trigger) {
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

            const float correctionMagnitude = std::max(depth - 0.001f, 0.0f) * 0.8f / invSum;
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
                const float mu = std::sqrt(std::max(0.0f, a.friction * b.friction));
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

        const Body body = makeBody(*entity);
        float t = 0.0f;
        Vec3 normal{0.0f, 1.0f, 0.0f};
        bool hit = false;
        if (body.sphere) {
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
