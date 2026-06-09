#include "dd2coop/engine.hpp"

#include <reframework/API.hpp>

// RE-Engine / DD2 access layer. The REFramework call *patterns* below are real
// (verified against praydog/reframework's API). The type/method *names* and field
// offsets are marked `VERIFY ON BOX` — confirm each in REFramework's object
// explorer (the in-game ImGui menu) against the pinned DD2 build, then replace
// the stub bodies. Until then these no-op so the plugin loads and networks
// cleanly while syncing nothing.

namespace dd2coop::engine {

using reframework::API;

namespace {
bool g_ready = false;
bool g_have_pawn = false;

// Cached SDK handles, resolved once in init().
// API::TypeDefinition* g_transform_t = nullptr;   // "via.Transform"
// API::Method*         g_get_position = nullptr;  // via.Transform.get_Position
// API::Method*         g_set_position = nullptr;  // via.Transform.set_Position
// ... etc.

void log(const char* msg) {
    if (auto* api = API::get()) api->log_info("[dd2coop/engine] %s", msg);
}
} // namespace

bool init() {
    if (g_ready) return true;
    auto* api = API::get();
    if (!api) return false;          // SDK not up yet
    auto* tdb = api->tdb();
    if (!tdb) return false;

    // --- Pattern to follow (from the canonical example plugin) -----------------
    // const auto t   = tdb->find_type("via.Transform");                  // VERIFY
    // g_get_position = t->find_method("get_Position");                   // VERIFY
    // g_set_position = t->find_method("set_Position");                   // VERIFY
    // To reach the player: find DD2's character/player manager singleton, e.g.
    //   auto mgr_t = tdb->find_type("app.CharacterManager");             // VERIFY name
    //   auto get_player = mgr_t->find_method("get_ManualPlayer");        // VERIFY name
    //   auto player = get_player->call<API::ManagedObject*>(ctx, mgr);
    //   auto xform  = player->call<API::ManagedObject*>("get_Transform");
    // Cache the GameObject/Transform of the Arisen and of each pawn slot.
    // ---------------------------------------------------------------------------

    (void)tdb;
    g_ready = true;                  // flip to real readiness once handles resolve
    log("init: SDK reachable (handles still stubbed — see VERIFY notes)");
    return g_ready;
}

bool ready() { return g_ready; }

bool sample_local_avatar(AvatarState& out) {
    if (!g_ready) return false;
    // VERIFY ON BOX: read the Arisen's Transform position/rotation and current
    // motion id/phase, e.g.:
    //   auto pos = g_get_position->call<via::vec4>(ctx, xform);   out.pos = {pos.x..}
    //   auto rot = g_get_rotation->call<via::quat>(ctx, xform);   out.rot = {...}
    //   motion id via the MotionFsm2 / motion component on the player.
    out = AvatarState{};             // stub: zeros until filled
    return false;                    // false => "nothing to send yet"
}

void apply_remote_avatar(const AvatarState& in) {
    if (!g_ready || !g_have_pawn) return;
    // VERIFY ON BOX: write `in` onto the taken-over pawn. Prefer driving the
    // pawn's motion/locomotion node (smooth, engine-native) over teleporting the
    // Transform; PROTOCOL carries both pos/rot and motion/phase to allow either:
    //   g_set_position->call<void>(ctx, pawn_xform, via::vec4{in.pos[0],...});
    //   set motion id/phase on the pawn's motion component.
    (void)in;
}

bool claim_remote_pawn() {
    if (!g_ready) return false;
    // VERIFY ON BOX: pick a pawn slot (e.g. the main pawn), then suppress its AI
    // brain so our apply_remote_avatar() drives it instead of the game AI. The
    // mechanism (disable brain component vs. inject input) is the first thing to
    // settle live (ARCHITECTURE.md §1).
    g_have_pawn = true;              // stub: pretend claimed
    log("claim_remote_pawn: stubbed (no real pawn driven yet)");
    return g_have_pawn;
}

uint32_t game_build(uint32_t manifest_fallback) {
    // VERIFY ON BOX: if the build id is reachable from the engine, read it here.
    // Otherwise the manifest value (from the pinned appmanifest) is the contract.
    return manifest_fallback;
}

} // namespace dd2coop::engine
