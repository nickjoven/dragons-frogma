// The ONLY place RE-Engine / DD2 specifics live. Everything here is a stub until
// the type/method names are confirmed in REFramework's object explorer on the
// Windows box (see ARCHITECTURE.md §1 and PROTOCOL.md "verify-on-box").
//
// The rest of the plugin talks to the game exclusively through this interface, so
// filling these in is the whole "make it actually sync" job — and it's isolated.
#pragma once
#include "dd2coop/protocol.hpp"

namespace dd2coop::engine {

// Resolve and cache type/method handles. Safe to call every frame; does the real
// work once the REFramework SDK is ready and then no-ops. Returns ready().
bool init();

// True once the handles needed for M0 (avatar transform + motion) are resolved.
bool ready();

// Sample the LOCAL controllable avatar (the Arisen) into `out` for sending.
// Returns false if the avatar isn't in the world yet (menus, loading).
bool sample_local_avatar(AvatarState& out);

// Drive the taken-over remote pawn from a received snapshot. No-op until a pawn
// slot has been claimed (see claim_remote_pawn).
void apply_remote_avatar(const AvatarState& in);

// Claim a pawn slot to be driven by the remote peer (suppress its AI brain).
// Called once after the handshake. Returns false if no pawn is available yet.
bool claim_remote_pawn();

// Steam build id of the running game, for the Hello admission gate. Falls back to
// the manifest value if it can't be read from the engine.
uint32_t game_build(uint32_t manifest_fallback);

} // namespace dd2coop::engine
