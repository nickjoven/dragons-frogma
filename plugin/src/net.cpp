#include "dd2coop/net.hpp"

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>

namespace dd2coop {

namespace {
// One-time Winsock init for the process. REFramework plugins share the game's
// process, which already inits Winsock, but calling WSAStartup again is safe
// (refcounted) and keeps us self-contained.
struct WsaGuard {
    bool ok = false;
    WsaGuard() {
        WSADATA d{};
        ok = (WSAStartup(MAKEWORD(2, 2), &d) == 0);
    }
    ~WsaGuard() {
        if (ok) WSACleanup();
    }
};
WsaGuard g_wsa;
} // namespace

UdpSocket::~UdpSocket() { close(); }

bool UdpSocket::open(const char* bind_addr, uint16_t port) {
    close();
    SOCKET s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return false;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (::inet_pton(AF_INET, bind_addr, &addr.sin_addr) != 1) {
        addr.sin_addr.s_addr = INADDR_ANY;
    }
    if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        ::closesocket(s);
        return false;
    }

    u_long nonblocking = 1;
    ::ioctlsocket(s, FIONBIO, &nonblocking);

    sock_ = static_cast<uintptr_t>(s);
    return true;
}

void UdpSocket::close() {
    if (sock_ != kInvalid) {
        ::closesocket(static_cast<SOCKET>(sock_));
        sock_ = kInvalid;
    }
    have_peer_ = false;
}

bool UdpSocket::set_peer(const char* addr, uint16_t port) {
    in_addr ia{};
    if (::inet_pton(AF_INET, addr, &ia) != 1) return false;
    peer_ip_ = ia.s_addr;       // already network order
    peer_port_ = htons(port);
    have_peer_ = true;
    return true;
}

int UdpSocket::send(const void* data, int len) {
    if (sock_ == kInvalid || !have_peer_) return -1;
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = peer_ip_;
    to.sin_port = peer_port_;
    return ::sendto(static_cast<SOCKET>(sock_), static_cast<const char*>(data), len, 0,
                    reinterpret_cast<sockaddr*>(&to), sizeof(to));
}

int UdpSocket::recv(void* buf, int max_len) {
    if (sock_ == kInvalid) return -1;
    sockaddr_in from{};
    int fromlen = sizeof(from);
    int n = ::recvfrom(static_cast<SOCKET>(sock_), static_cast<char*>(buf), max_len, 0,
                       reinterpret_cast<sockaddr*>(&from), &fromlen);
    if (n == SOCKET_ERROR) {
        return (WSAGetLastError() == WSAEWOULDBLOCK) ? 0 : -1;
    }
    // Drop datagrams not from our configured peer (2-peer session).
    if (have_peer_ && (from.sin_addr.s_addr != peer_ip_ || from.sin_port != peer_port_)) {
        return 0;
    }
    return n;
}

} // namespace dd2coop
