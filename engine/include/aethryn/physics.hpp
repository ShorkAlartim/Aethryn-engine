#pragma once

#include "aethryn/common.hpp"
#include "aethryn/world.hpp"

#include <set>
#include <utility>
#include <vector>

namespace aethryn {

struct CollisionEvent {
    uint32_t a = 0;
    uint32_t b = 0;
    bool trigger = false;
};

struct RayHit {
    bool hit = false;
    uint32_t entity = 0;
    Vec3 point;
    Vec3 normal{0.0f, 1.0f, 0.0f};
    float distance = 0.0f;
};

class Physics {
public:
    Vec3 gravity{0.0f, -9.81f, 0.0f};
    std::string assetRoot;

    void step(World& world, double dt, std::vector<CollisionEvent>& events);
    bool raycast(World& world, const Vec3& origin, const Vec3& direction,
                 float maxDistance, uint32_t ignoreEntity, RayHit& out);
    void reset();

private:
    std::set<std::pair<uint32_t, uint32_t>> activeCollisions_;
    std::set<std::pair<uint32_t, uint32_t>> activeTriggers_;
};

} // namespace aethryn
