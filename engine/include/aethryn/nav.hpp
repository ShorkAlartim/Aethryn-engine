#pragma once

#include "aethryn/common.hpp"

#include <cstdint>
#include <vector>

namespace aethryn {

class World;

struct NavPoint {
    Vec3 position;
    bool jump = false;
};

class NavGrid {
public:
    bool build(World& world, const Vec3& origin, const Vec3& size,
               float cellSize, float agentRadius, float maxJumpHeight);
    std::vector<NavPoint> findPath(const Vec3& start, const Vec3& end) const;

    bool ready() const { return ready_; }
    float cellSize() const { return cellSize_; }
    int width() const { return width_; }
    int depth() const { return depth_; }
    void clear();

    bool isBlocked(const Vec3& point) const;
    bool isJumpable(const Vec3& point) const;

private:
    bool ready_ = false;
    Vec3 origin_;
    float cellSize_ = 1.0f;
    float agentRadius_ = 0.4f;
    float maxJumpHeight_ = 1.3f;
    int width_ = 0;
    int depth_ = 0;
    std::vector<uint8_t> blocked_;
    std::vector<uint8_t> jumpable_;

    bool inBounds(int x, int z) const;
    int index(int x, int z) const;
    int cellX(float worldX) const;
    int cellZ(float worldZ) const;
    Vec3 cellCenter(int x, int z) const;
    int nearestWalkable(int x, int z) const;
    Vec3 nearestWalkableCenter(const Vec3& point) const;
};

} // namespace aethryn
