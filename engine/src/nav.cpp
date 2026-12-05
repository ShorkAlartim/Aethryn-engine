#include "aethryn/nav.hpp"

#include "aethryn/world.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

namespace aethryn {

namespace {

struct Obstacle {
    Vec3 center;
    Vec3 half;
    bool jumpable = false;
};

} // namespace

bool NavGrid::inBounds(int x, int z) const {
    return x >= 0 && z >= 0 && x < width_ && z < depth_;
}

int NavGrid::index(int x, int z) const {
    return z * width_ + x;
}

int NavGrid::cellX(float worldX) const {
    return static_cast<int>(std::floor((worldX - origin_.x) / cellSize_));
}

int NavGrid::cellZ(float worldZ) const {
    return static_cast<int>(std::floor((worldZ - origin_.z) / cellSize_));
}

Vec3 NavGrid::cellCenter(int x, int z) const {
    return Vec3{origin_.x + (static_cast<float>(x) + 0.5f) * cellSize_,
                origin_.y,
                origin_.z + (static_cast<float>(z) + 0.5f) * cellSize_};
}

bool NavGrid::build(World& world, const Vec3& origin, const Vec3& size,
                    float cellSize, float agentRadius, float maxJumpHeight) {
    clear();
    if (cellSize < 0.2f || size.x <= 0.0f || size.z <= 0.0f) {
        return false;
    }

    origin_ = origin;
    cellSize_ = cellSize;
    agentRadius_ = std::max(0.0f, agentRadius);
    maxJumpHeight_ = std::max(0.0f, maxJumpHeight);
    width_ = std::max(1, static_cast<int>(std::ceil(size.x / cellSize_)));
    depth_ = std::max(1, static_cast<int>(std::ceil(size.z / cellSize_)));
    if (width_ > 512 || depth_ > 512 || static_cast<long long>(width_) * depth_ > 200000) {
        clear();
        return false;
    }

    blocked_.assign(static_cast<size_t>(width_) * depth_, 0);
    jumpable_.assign(static_cast<size_t>(width_) * depth_, 0);

    std::vector<Obstacle> obstacles;
    for (Entity* entity : world.all()) {
        if (!entity) continue;
        if (!world.getComponent(*entity, "Collider") || !world.getComponent(*entity, "Transform")) continue;
        if (!getBoolField(*entity, "Collider", "enabled", true)) continue;
        if (getBoolField(*entity, "Collider", "trigger", false)) continue;
        if (world.getComponent(*entity, "Rigidbody")) {
            const std::string type = getStringField(*entity, "Rigidbody", "type", "static");
            if (type == "dynamic" || type == "kinematic") continue;
        }

        const Vec3 position = getVec3Field(*entity, "Transform", "position", {});
        const Vec3 scale = absVec(getVec3Field(*entity, "Transform", "scale", {1.0f, 1.0f, 1.0f}));
        const Vec3 offset = getVec3Field(*entity, "Collider", "offset", {});
        const Vec3 center = position + offset;

        const std::string shape = getStringField(*entity, "Collider", "shape", "box");
        if (shape == "slope") {
            continue; // walkable ramp
        }

        Vec3 half;
        if (shape == "sphere") {
            const float radius = std::max(0.001f,
                static_cast<float>(getNumberField(*entity, "Collider", "radius", 0.5)) *
                std::max({scale.x, scale.y, scale.z}));
            half = Vec3{radius, radius, radius};
        } else {
            const Vec3 colliderSize = getVec3Field(*entity, "Collider", "size", {1.0f, 1.0f, 1.0f});
            half = absVec(colliderSize * scale) * 0.5f;
        }

        const float top = center.y + half.y;
        const float bottom = center.y - half.y;
        if (top <= origin_.y + 0.20f) {
            continue; // floor or a step low enough to ignore
        }
        if (bottom > origin_.y + 1.80f) {
            continue; // overhead platform: agents can walk underneath
        }

        Obstacle obstacle;
        obstacle.center = center;
        obstacle.half = half;
        obstacle.jumpable = top <= origin_.y + maxJumpHeight_ &&
                            bottom <= origin_.y + 0.75f;
        obstacles.push_back(obstacle);
    }

    for (const Obstacle& obstacle : obstacles) {
        const float extra = obstacle.jumpable ? agentRadius_ * 0.5f : agentRadius_;
        const float minX = obstacle.center.x - obstacle.half.x - extra;
        const float maxX = obstacle.center.x + obstacle.half.x + extra;
        const float minZ = obstacle.center.z - obstacle.half.z - extra;
        const float maxZ = obstacle.center.z + obstacle.half.z + extra;

        const int x0 = std::max(0, cellX(minX));
        const int x1 = std::min(width_ - 1, cellX(maxX));
        const int z0 = std::max(0, cellZ(minZ));
        const int z1 = std::min(depth_ - 1, cellZ(maxZ));

        for (int z = z0; z <= z1; ++z) {
            for (int x = x0; x <= x1; ++x) {
                const Vec3 center = cellCenter(x, z);
                if (center.x < minX || center.x > maxX || center.z < minZ || center.z > maxZ) {
                    continue;
                }
                const int i = index(x, z);
                if (obstacle.jumpable) {
                    if (!blocked_[static_cast<size_t>(i)]) {
                        jumpable_[static_cast<size_t>(i)] = 1;
                    }
                } else {
                    blocked_[static_cast<size_t>(i)] = 1;
                    jumpable_[static_cast<size_t>(i)] = 0;
                }
            }
        }
    }

    ready_ = true;
    return true;
}

int NavGrid::nearestWalkable(int x, int z) const {
    if (inBounds(x, z) && !blocked_[static_cast<size_t>(index(x, z))]) {
        return index(x, z);
    }
    const int maxRadius = std::max(width_, depth_);
    for (int radius = 1; radius <= maxRadius; ++radius) {
        for (int dz = -radius; dz <= radius; ++dz) {
            for (int dx = -radius; dx <= radius; ++dx) {
                if (std::max(std::abs(dx), std::abs(dz)) != radius) continue;
                const int nx = x + dx;
                const int nz = z + dz;
                if (inBounds(nx, nz) && !blocked_[static_cast<size_t>(index(nx, nz))]) {
                    return index(nx, nz);
                }
            }
        }
    }
    return -1;
}

Vec3 NavGrid::nearestWalkableCenter(const Vec3& point) const {
    const int start = nearestWalkable(cellX(point.x), cellZ(point.z));
    if (start < 0) return point;
    return cellCenter(start % width_, start / width_);
}

std::vector<NavPoint> NavGrid::findPath(const Vec3& start, const Vec3& end) const {
    if (!ready_ || blocked_.empty()) return {};

    const int startCell = nearestWalkable(cellX(start.x), cellZ(start.z));
    const int goalCell = nearestWalkable(cellX(end.x), cellZ(end.z));
    if (startCell < 0 || goalCell < 0) return {};
    if (startCell == goalCell) return {};

    const int count = width_ * depth_;
    const float inf = std::numeric_limits<float>::infinity();
    std::vector<float> g(static_cast<size_t>(count), inf);
    std::vector<int> parent(static_cast<size_t>(count), -1);
    std::vector<uint8_t> closed(static_cast<size_t>(count), 0);

    auto heuristic = [&](int cell) {
        const int x = cell % width_;
        const int z = cell / width_;
        const int gx = goalCell % width_;
        const int gz = goalCell / width_;
        const int dx = std::abs(x - gx);
        const int dz = std::abs(z - gz);
        const int diagonal = std::min(dx, dz);
        return static_cast<float>(std::max(dx, dz)) +
               (1.41421356f - 1.0f) * static_cast<float>(diagonal);
    };

    using QueueItem = std::pair<float, int>;
    std::priority_queue<QueueItem, std::vector<QueueItem>, std::greater<QueueItem>> open;
    g[static_cast<size_t>(startCell)] = 0.0f;
    open.push({heuristic(startCell), startCell});

    const int dirs[8][2] = {
        {1, 0}, {-1, 0}, {0, 1}, {0, -1},
        {1, 1}, {1, -1}, {-1, 1}, {-1, -1},
    };

    while (!open.empty()) {
        const auto [fScore, current] = open.top();
        (void)fScore;
        open.pop();
        if (closed[static_cast<size_t>(current)]) continue;
        if (current == goalCell) break;
        closed[static_cast<size_t>(current)] = 1;

        const int cx = current % width_;
        const int cz = current / width_;
        for (const auto& dir : dirs) {
            const int nx = cx + dir[0];
            const int nz = cz + dir[1];
            if (!inBounds(nx, nz)) continue;
            const int neighbor = index(nx, nz);
            if (blocked_[static_cast<size_t>(neighbor)]) continue;

            if (dir[0] != 0 && dir[1] != 0) {
                if (blocked_[static_cast<size_t>(index(cx + dir[0], cz))] ||
                    blocked_[static_cast<size_t>(index(cx, cz + dir[1]))]) {
                    continue;
                }
            }

            float cost = (dir[0] != 0 && dir[1] != 0) ? 1.41421356f : 1.0f;
            if (jumpable_[static_cast<size_t>(neighbor)]) {
                cost += 0.25f;
            }
            const float tentative = g[static_cast<size_t>(current)] + cost;
            if (tentative < g[static_cast<size_t>(neighbor)]) {
                g[static_cast<size_t>(neighbor)] = tentative;
                parent[static_cast<size_t>(neighbor)] = current;
                open.push({tentative + heuristic(neighbor), neighbor});
            }
        }
    }

    if (parent[static_cast<size_t>(goalCell)] < 0) return {};

    std::vector<int> cells;
    for (int cell = goalCell; cell != startCell && cell >= 0; cell = parent[static_cast<size_t>(cell)]) {
        cells.push_back(cell);
    }
    std::reverse(cells.begin(), cells.end());

    std::vector<NavPoint> points;
    points.reserve(cells.size());
    for (int cell : cells) {
        NavPoint point;
        point.position = cellCenter(cell % width_, cell / width_);
        point.jump = jumpable_[static_cast<size_t>(cell)] != 0;
        points.push_back(point);
    }
    return points;
}

bool NavGrid::isBlocked(const Vec3& point) const {
    if (!ready_) return true;
    const int x = cellX(point.x);
    const int z = cellZ(point.z);
    if (!inBounds(x, z)) return true;
    return blocked_[static_cast<size_t>(index(x, z))] != 0;
}

bool NavGrid::isJumpable(const Vec3& point) const {
    if (!ready_) return false;
    const int x = cellX(point.x);
    const int z = cellZ(point.z);
    if (!inBounds(x, z)) return false;
    return jumpable_[static_cast<size_t>(index(x, z))] != 0;
}

void NavGrid::clear() {
    ready_ = false;
    width_ = 0;
    depth_ = 0;
    blocked_.clear();
    jumpable_.clear();
}

} // namespace aethryn
