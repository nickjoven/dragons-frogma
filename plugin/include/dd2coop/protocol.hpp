// Wire protocol v0 — see PROTOCOL.md. Pure data; no engine or OS dependencies.
// x86-64 little-endian on both peers, so packed structs serialize by memcpy.
#pragma once
#include <cstdint>

namespace dd2coop {

inline constexpr char     kMagic[4]     = {'D', 'D', '2', 'C'};
inline constexpr uint8_t  kProtoVersion = 0;       // bump on ANY wire change
inline constexpr uint16_t kFlagReliable = 0x0001;  // Header.flags bit0

// Keep in sync with [plugin].version in the manifest. Goes into Hello.plugin_ver.
inline constexpr uint32_t kPluginVersion = 0;      // 0.0.0

enum class MsgType : uint8_t {
    Hello        = 0x01,  // handshake + version admission gate
    Welcome      = 0x02,  // host -> client: accepted, slot assigned
    Reject       = 0x03,  // host -> client: version mismatch / refused
    AvatarState  = 0x10,  // controlled-avatar transform + motion (the M0 payload)
    MonsterState = 0x20,  // host -> client (M1)
    Event        = 0x30,  // discrete action (M2)
    Damage       = 0x31,  // host -> client (M2)
    Flag         = 0x40,  // host -> client (M4)
    Ping         = 0x7E,  // RTT / keepalive
    Bye          = 0x7F,  // clean disconnect
};

#pragma pack(push, 1)

struct Header {           // 12 bytes
    char     magic[4];
    uint8_t  proto;
    uint8_t  type;
    uint16_t flags;
    uint32_t seq;
};
static_assert(sizeof(Header) == 12, "Header must be 12 bytes (PROTOCOL.md)");

// Hello body. A length-prefixed peer_name (u8 len + UTF-8 bytes) trails it on the
// wire; not part of this fixed-size struct.
struct HelloBody {
    uint8_t  proto;
    uint32_t game_build;     // Steam build id of the running DD2
    uint32_t rf_version;     // REFramework version, packed (major<<16|minor<<8|patch)
    uint32_t plugin_ver;     // == kPluginVersion
    uint8_t  plugin_hash[8]; // first 8 bytes of the plugin sha256
};

struct AvatarState {        // MsgType::AvatarState
    uint32_t tick;          // sender's local tick when sampled
    float    pos[3];        // world position
    float    rot[4];        // quaternion (x, y, z, w)
    float    vel[3];        // linear velocity (extrapolation between snapshots)
    uint32_t motion;        // current motion / animation id
    float    phase;         // normalized phase [0,1) within the motion
};

#pragma pack(pop)

// Pack/unpack the REFramework version triple the way Hello expects it.
inline uint32_t pack_rf_version(int major, int minor, int patch) {
    return (uint32_t(major) << 16) | (uint32_t(minor & 0xFF) << 8) | uint32_t(patch & 0xFF);
}

} // namespace dd2coop
