#pragma once

#include <chrono>
#include <cstdint>
#include <string>

namespace aethryn {

// Small, 1-to-1 UDP transport used by the FPS multiplayer prototype.
// It is intentionally dependency-free: POSIX sockets on Linux, Winsock on
// Windows. Messages are plain strings; reliability and ordering are left to
// the game script (state snapshots are idempotent).
class Net {
public:
    Net();
    ~Net();

    bool host(uint16_t port, std::string& error);
    bool join(const std::string& address, uint16_t port, std::string& error);
    void close();

    bool started() const { return started_; }
    bool connected() const { return connected_; }
    std::string role() const;
    std::string peer() const { return peerIp_; }
    std::string lastError() const { return lastError_; }

    bool send(const std::string& message);
    std::string poll();

private:
    using Clock = std::chrono::steady_clock;

    bool openSocket(bool host, std::string& error);
    bool sendRaw(const std::string& message);
    void tick();

    std::uintptr_t socket_ = ~std::uintptr_t(0);
    bool started_ = false;
    bool connected_ = false;
    bool hostMode_ = false;

    std::string peerIp_;
    uint16_t peerPort_ = 0;
    uint16_t hostPort_ = 0;

    Clock::time_point lastHello_{};
    std::string lastError_;
};

} // namespace aethryn
