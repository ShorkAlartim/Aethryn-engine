#include "aethryn/net.hpp"

#include <algorithm>
#include <cstring>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace aethryn {

namespace {

#if defined(_WIN32)
using NativeSocket = SOCKET;
constexpr NativeSocket kInvalidSocket = INVALID_SOCKET;

bool ensureSockets() {
    static const bool ok = []() {
        WSADATA data{};
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return ok;
}

void closeSocket(NativeSocket socket) {
    if (socket != kInvalidSocket) closesocket(socket);
}

bool wouldBlock() {
    const int code = WSAGetLastError();
    return code == WSAEWOULDBLOCK || code == WSAEINTR;
}

bool setNonBlocking(NativeSocket socket) {
    u_long mode = 1;
    return ioctlsocket(socket, FIONBIO, &mode) == 0;
}
#else
using NativeSocket = int;
constexpr NativeSocket kInvalidSocket = -1;

bool ensureSockets() { return true; }

void closeSocket(NativeSocket socket) {
    if (socket != kInvalidSocket) ::close(socket);
}

bool wouldBlock() {
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
}

bool setNonBlocking(NativeSocket socket) {
    const int flags = fcntl(socket, F_GETFL, 0);
    if (flags < 0) return false;
    return fcntl(socket, F_SETFL, flags | O_NONBLOCK) == 0;
}
#endif

NativeSocket native(std::uintptr_t socket) {
    return static_cast<NativeSocket>(socket);
}

std::uintptr_t opaque(NativeSocket socket) {
    return static_cast<std::uintptr_t>(socket);
}

bool isInvalid(NativeSocket socket) {
#if defined(_WIN32)
    return socket == INVALID_SOCKET;
#else
    return socket < 0;
#endif
}

} // namespace

Net::Net() = default;

Net::~Net() {
    close();
}

void Net::close() {
    if (started_) {
        closeSocket(native(socket_));
    }
    socket_ = ~std::uintptr_t(0);
    started_ = false;
    connected_ = false;
    hostMode_ = false;
    peerIp_.clear();
    peerPort_ = 0;
    hostPort_ = 0;
    lastError_.clear();
}

std::string Net::role() const {
    if (!started_) return "";
    return hostMode_ ? "host" : "client";
}

bool Net::openSocket(bool host, std::string& error) {
    if (!ensureSockets()) {
        error = "network initialization failed";
        return false;
    }

    const NativeSocket socket = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (isInvalid(socket)) {
        error = "cannot create UDP socket";
        return false;
    }

    if (!setNonBlocking(socket)) {
        error = "cannot make UDP socket non-blocking";
        closeSocket(socket);
        return false;
    }

    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = htons(host ? hostPort_ : 0);

    if (bind(socket, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
        error = host ? "cannot bind UDP port " + std::to_string(hostPort_)
                     : "cannot bind local UDP socket";
        closeSocket(socket);
        return false;
    }

    socket_ = opaque(socket);
    started_ = true;
    hostMode_ = host;
    connected_ = false;
    return true;
}

bool Net::host(uint16_t port, std::string& error) {
    close();
    hostPort_ = port;
    if (!openSocket(true, error)) return false;
    return true;
}

bool Net::join(const std::string& address, uint16_t port, std::string& error) {
    close();

    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(port);
    if (inet_pton(AF_INET, address.c_str(), &target.sin_addr) != 1) {
        error = "invalid IPv4 address '" + address + "'";
        return false;
    }

    peerIp_ = address;
    peerPort_ = port;
    if (!openSocket(false, error)) return false;

    // Force an immediate HELLO on the first poll.
    lastHello_ = Clock::now() - std::chrono::seconds(2);
    return true;
}

bool Net::sendRaw(const std::string& message) {
    if (!started_ || peerIp_.empty() || peerPort_ == 0) return false;

    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(peerPort_);
    if (inet_pton(AF_INET, peerIp_.c_str(), &target.sin_addr) != 1) {
        lastError_ = "invalid peer address";
        return false;
    }

    const NativeSocket socket = native(socket_);
#if defined(_WIN32)
    const int sent = ::sendto(socket, message.data(), static_cast<int>(message.size()), 0,
                              reinterpret_cast<const sockaddr*>(&target), sizeof(target));
#else
    const ssize_t sent = ::sendto(socket, message.data(), message.size(), 0,
                                  reinterpret_cast<const sockaddr*>(&target), sizeof(target));
#endif
    if (sent < 0) {
        lastError_ = "UDP send failed";
        return false;
    }
    return true;
}

bool Net::send(const std::string& message) {
    if (!connected_) return false;
    return sendRaw(message);
}

void Net::tick() {
    if (!started_ || hostMode_ || connected_) return;
    const Clock::time_point now = Clock::now();
    if (now - lastHello_ < std::chrono::milliseconds(500)) return;
    lastHello_ = now;
    sendRaw("HELLO");
}

std::string Net::poll() {
    tick();
    if (!started_) return "";

    const NativeSocket socket = native(socket_);
    char buffer[2048];

    for (int i = 0; i < 32; ++i) {
        sockaddr_in from{};
        socklen_t fromLength = sizeof(from);
#if defined(_WIN32)
        const int received = ::recvfrom(socket, buffer, static_cast<int>(sizeof(buffer) - 1), 0,
                                        reinterpret_cast<sockaddr*>(&from), &fromLength);
#else
        const ssize_t received = ::recvfrom(socket, buffer, sizeof(buffer) - 1, 0,
                                            reinterpret_cast<sockaddr*>(&from), &fromLength);
#endif
        if (received <= 0) {
            if (received < 0 && !wouldBlock()) {
                lastError_ = "UDP receive failed";
            }
            break;
        }

        buffer[received] = '\0';
        const std::string message(buffer, static_cast<size_t>(received));

        char ip[INET_ADDRSTRLEN]{};
        if (!inet_ntop(AF_INET, &from.sin_addr, ip, sizeof(ip))) continue;
        const uint16_t fromPort = ntohs(from.sin_port);
        const std::string fromIp(ip);

        if (hostMode_) {
            if (!connected_) {
                if (message == "HELLO") {
                    peerIp_ = fromIp;
                    peerPort_ = fromPort;
                    connected_ = true;
                    sendRaw("WELCOME");
                }
                continue;
            }
            if (fromIp != peerIp_ || fromPort != peerPort_) continue;
            if (message == "HELLO") {
                sendRaw("WELCOME");
                continue;
            }
            if (message == "WELCOME") continue;
            return message;
        }

        if (fromIp != peerIp_ || fromPort != peerPort_) continue;
        if (!connected_) {
            if (message == "WELCOME") {
                connected_ = true;
                continue;
            }
            if (message == "HELLO") continue;
            // A game message can arrive before WELCOME on loopback; the peer
            // address already matched, so accept it and treat the link as up.
            connected_ = true;
            return message;
        }
        if (message == "WELCOME" || message == "HELLO") continue;
        return message;
    }

    return "";
}

} // namespace aethryn
