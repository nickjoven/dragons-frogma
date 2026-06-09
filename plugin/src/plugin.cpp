// dd2coop — REFramework native plugin entry point and session loop.
// Built against praydog/reframework plugin API 1.15.x. M0 milestone: handshake
// (version admission gate) + one synced avatar over LAN. Game access is isolated
// in engine.cpp; this file is transport + session state only.
#include <reframework/API.hpp>

#include "dd2coop/protocol.hpp"
#include "dd2coop/net.hpp"
#include "dd2coop/config.hpp"
#include "dd2coop/engine.hpp"

#include <chrono>
#include <cstring>

using namespace dd2coop;
using reframework::API;
using clock_t_ = std::chrono::steady_clock;

namespace {

enum class State { Idle, Handshaking, Established };

Config      g_cfg;
UdpSocket   g_sock;
State       g_state = State::Idle;
HelloBody   g_self{};           // our own Hello fields, for sending and for the gate
uint32_t    g_send_seq = 0;

clock_t_::time_point g_last_hello{};
clock_t_::time_point g_last_send{};
std::chrono::milliseconds g_tick_interval{33};

void logi(const char* m) { if (auto* a = API::get()) a->log_info("[dd2coop] %s", m); }
void logw(const char* m) { if (auto* a = API::get()) a->log_warn("[dd2coop] %s", m); }

// --- packet helpers --------------------------------------------------------

void send_msg(MsgType type, const void* body, int body_len, bool reliable) {
    uint8_t buf[1024];
    if (sizeof(Header) + body_len > (int)sizeof(buf)) return;
    Header h{};
    std::memcpy(h.magic, kMagic, 4);
    h.proto = kProtoVersion;
    h.type  = static_cast<uint8_t>(type);
    h.flags = reliable ? kFlagReliable : 0;
    h.seq   = g_send_seq++;
    std::memcpy(buf, &h, sizeof(h));
    if (body_len) std::memcpy(buf + sizeof(h), body, body_len);
    g_sock.send(buf, sizeof(h) + body_len);
    // NOTE: reliability (ack/retransmit) for `reliable` msgs is not yet
    // implemented — Hello/Welcome are simply resent by the loop. TODO before M2.
}

void send_hello() {
    uint8_t body[64];
    std::memcpy(body, &g_self, sizeof(g_self));
    int off = sizeof(g_self);
    const char* name = g_cfg.role.c_str();        // peer_name (u8 len + bytes)
    uint8_t nl = static_cast<uint8_t>(g_cfg.role.size() & 0x7F);
    body[off++] = nl;
    std::memcpy(body + off, name, nl);
    off += nl;
    send_msg(MsgType::Hello, body, off, true);
}

bool gate_ok(const HelloBody& peer) {
    return peer.proto      == g_self.proto
        && peer.game_build == g_self.game_build
        && peer.rf_version == g_self.rf_version
        && peer.plugin_ver == g_self.plugin_ver
        && std::memcmp(peer.plugin_hash, g_self.plugin_hash, 8) == 0;
}

void establish() {
    g_state = State::Established;
    engine::claim_remote_pawn();   // represent the remote peer as a taken-over pawn
    logi("session established");
}

// --- receive dispatch ------------------------------------------------------

void on_hello(const uint8_t* body, int len) {
    if (len < (int)sizeof(HelloBody)) return;
    HelloBody peer{};
    std::memcpy(&peer, body, sizeof(peer));
    if (!gate_ok(peer)) {
        logw("rejecting peer: version/build mismatch (Plane-A gate)");
        send_msg(MsgType::Reject, nullptr, 0, true);
        return;
    }
    // Host accepts and welcomes; client that receives a Hello mid-handshake just
    // proceeds (both ends symmetric for M0 presence).
    if (g_cfg.is_host()) send_msg(MsgType::Welcome, nullptr, 0, true);
    if (g_state != State::Established) establish();
}

void on_avatar(const uint8_t* body, int len) {
    if (g_state != State::Established || len < (int)sizeof(AvatarState)) return;
    AvatarState s{};
    std::memcpy(&s, body, sizeof(s));
    engine::apply_remote_avatar(s);
}

void dispatch(MsgType type, const uint8_t* body, int len) {
    switch (type) {
        case MsgType::Hello:       on_hello(body, len); break;
        case MsgType::Welcome:     if (g_state != State::Established) establish(); break;
        case MsgType::Reject:      logw("peer rejected us (Plane-A gate)"); g_state = State::Idle; break;
        case MsgType::AvatarState: on_avatar(body, len); break;
        case MsgType::Bye:         logi("peer disconnected"); g_state = State::Idle; break;
        default: break;            // MonsterState/Event/Damage/Flag: M1+
    }
}

void pump_recv() {
    uint8_t buf[1500];
    for (int i = 0; i < 64; ++i) {
        int n = g_sock.recv(buf, sizeof(buf));
        if (n <= 0) break;
        if (n < (int)sizeof(Header)) continue;
        Header h{};
        std::memcpy(&h, buf, sizeof(h));
        if (std::memcmp(h.magic, kMagic, 4) != 0 || h.proto != kProtoVersion) continue;
        dispatch(static_cast<MsgType>(h.type), buf + sizeof(h), n - (int)sizeof(h));
    }
}

// --- per-frame tick (REFramework application-entry hook) -------------------

void on_update() {
    // Resolve SDK handles once they're available; cheap no-op afterwards.
    engine::init();

    pump_recv();

    const auto now = clock_t_::now();

    // Client drives the handshake by resending Hello until established.
    if (g_state == State::Handshaking && !g_cfg.is_host()) {
        if (now - g_last_hello > std::chrono::milliseconds(500)) {
            send_hello();
            g_last_hello = now;
        }
    }

    // Send our avatar at the configured tick rate.
    if (g_state == State::Established && now - g_last_send >= g_tick_interval) {
        AvatarState s{};
        if (engine::sample_local_avatar(s)) {
            send_msg(MsgType::AvatarState, &s, sizeof(s), false);
        }
        g_last_send = now;
    }
}

// --- startup ---------------------------------------------------------------

bool start_session(const REFrameworkPluginInitializeParam* param) {
    // Config: try the manifest next to the plugin, then cwd.
    if (!load_config("reframework/plugins/dd2coop.toml", g_cfg) &&
        !load_config("dd2coop.toml", g_cfg)) {
        logw("no dd2coop.toml found — using defaults (role=host)");
    }
    if (g_cfg.tick_hz > 0)
        g_tick_interval = std::chrono::milliseconds(1000 / g_cfg.tick_hz);

    // Build our Hello / admission-gate identity.
    g_self.proto      = kProtoVersion;
    g_self.game_build = engine::game_build(g_cfg.game_build);
    g_self.plugin_ver = kPluginVersion;
    if (param && param->version)
        g_self.rf_version = pack_rf_version(param->version->major,
                                            param->version->minor,
                                            param->version->patch);
    // TODO: real sha256 of this module -> plugin_hash. Stub: both PCs run the
    // same build so identical bytes still gate-match; replace before release.
    std::memset(g_self.plugin_hash, 0xAB, sizeof(g_self.plugin_hash));

    if (!g_sock.open(g_cfg.bind_addr.c_str(), g_cfg.port)) {
        logw("failed to bind UDP socket");
        return false;
    }
    if (!g_cfg.peer_addr.empty())
        g_sock.set_peer(g_cfg.peer_addr.c_str(), g_cfg.port);

    g_state = State::Handshaking;  // host waits for Hello; client resends Hello
    logi(g_cfg.is_host() ? "role=host, waiting for client" : "role=client, dialing host");
    return true;
}

} // namespace

extern "C" __declspec(dllexport)
void reframework_plugin_required_version(REFrameworkPluginVersion* version) {
    version->major = REFRAMEWORK_PLUGIN_VERSION_MAJOR;
    version->minor = REFRAMEWORK_PLUGIN_VERSION_MINOR;
    version->patch = REFRAMEWORK_PLUGIN_VERSION_PATCH;
}

extern "C" __declspec(dllexport)
bool reframework_plugin_initialize(const REFrameworkPluginInitializeParam* param) {
    API::initialize(param);
    if (!start_session(param)) return false;

    // Per-frame game-thread tick. VERIFY ON BOX: "UpdateBehavior" is the usual RE
    // Engine application entry for the main update step; confirm the exact name
    // exposed for the pinned DD2 build. (on_present is a render-thread fallback.)
    param->functions->on_pre_application_entry("UpdateBehavior", &on_update);

    API::get()->log_info("[dd2coop] initialized (proto v%u)", (unsigned)kProtoVersion);
    return true;
}
