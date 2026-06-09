// Minimal non-blocking UDP endpoint for the 2-peer LAN session. Winsock lives in
// net.cpp so this header stays free of <winsock2.h>.
#pragma once
#include <cstdint>

namespace dd2coop {

class UdpSocket {
public:
    UdpSocket() = default;
    ~UdpSocket();
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;

    // Bind a non-blocking UDP socket. bind_addr like "0.0.0.0".
    bool open(const char* bind_addr, uint16_t port);
    void close();

    // The single peer we talk to (v0 is strictly 2-peer).
    bool set_peer(const char* addr, uint16_t port);

    // Returns bytes sent, or -1 on error. No-op (-1) if no peer set.
    int send(const void* data, int len);

    // Non-blocking receive of one datagram. Returns bytes read, 0 if none
    // pending, -1 on error. Only accepts datagrams from the configured peer.
    int recv(void* buf, int max_len);

    bool valid() const { return sock_ != kInvalid; }

private:
    static constexpr uintptr_t kInvalid = ~uintptr_t(0);
    uintptr_t sock_      = kInvalid; // SOCKET
    uint32_t  peer_ip_   = 0;        // network byte order
    uint16_t  peer_port_ = 0;        // network byte order
    bool      have_peer_ = false;
};

} // namespace dd2coop
