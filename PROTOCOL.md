# Wire Protocol v0

The protocol the REFramework plugin implements. Deliberately minimal — enough for
the **M0 presence** milestone (handshake + one synced pawn), with room to grow per
[ARCHITECTURE.md §6](./ARCHITECTURE.md).

- **Transport:** UDP, LAN. One socket per peer. Two roles: **host** (authoritative)
  and **client**. v0 is strictly 2-peer.
- **Byte order:** little-endian (both PCs are x86-64 Windows).
- **Units:** game world units; transforms as the engine reports them (no rescale).

---

## Packet header (12 bytes)

| Offset | Size | Field | Notes |
|-------:|-----:|-------|-------|
| 0 | 4 | `magic` | ASCII `"DD2C"` (0x44 0x44 0x32 0x43) |
| 4 | 1 | `proto` | protocol version; **must match peer** (see Hello) |
| 5 | 1 | `type` | message type (below) |
| 6 | 2 | `flags` | bit0 = reliable (expects ack) |
| 8 | 4 | `seq` | per-sender monotonic sequence number |

Reliable messages (flags.bit0) are retransmitted until acked; unreliable ones are
fire-and-forget and superseded by the next snapshot.

---

## Message types

| `type` | Name | Dir | Reliable | Purpose |
|-------:|------|-----|----------|---------|
| 0x01 | `Hello` | both | yes | handshake + **version admission gate** |
| 0x02 | `Welcome` | host→client | yes | accept + assign pawn slot |
| 0x03 | `Reject` | host→client | yes | version mismatch / full / refused |
| 0x10 | `AvatarState` | both | no | controlled-avatar transform + motion (the M0 payload) |
| 0x20 | `MonsterState` | host→client | no | authoritative monster snapshot (M1) |
| 0x30 | `Event` | both | yes | discrete action: attack/skill/hit (M2) |
| 0x31 | `Damage` | host→client | yes | resolved damage / death (M2) |
| 0x40 | `Flag` | host→client | yes | quest/world flag delta (M4) |
| 0x7E | `Ping` | both | no | RTT / keepalive |
| 0x7F | `Bye` | both | yes | clean disconnect |

### Hello (the admission gate)

```
proto        u8     protocol version
game_build   u32    Steam build id of the running DD2
rf_version   u32    REFramework version (packed)
plugin_ver   u32    this plugin's version
plugin_hash  u8[8]  first 8 bytes of the plugin sha256
peer_name    str    UTF-8, length-prefixed u8
```

Receiver **must reject** (0x03) unless `proto`, `game_build`, `rf_version`,
`plugin_ver`, and `plugin_hash` all match its own. This is
[CROSS_NETWORK.md §7](./CROSS_NETWORK.md)'s determinism caveat enforced on the
wire — mismatched builds read memory at wrong offsets, so the session must not
start. Matches the manifest in [manifest/dd2coop.example.toml](./manifest/dd2coop.example.toml).

### AvatarState (M0 payload)

```
tick     u32      sender's local tick when sampled
pos      f32[3]   world position
rot      f32[4]   quaternion (x,y,z,w)
vel      f32[3]   linear velocity (for extrapolation between snapshots)
motion   u32      current motion / animation id
phase    f32      normalized phase [0,1) within the motion (for blend matching)
```

### MonsterState (M1)

A snapshot may carry several monsters:

```
count    u16
repeat count times:
  net_id   u32     stable host-assigned id for this monster
  pos      f32[3]
  rot      f32[4]
  hp       f32     current / max packed as ratio, or raw — TBD on the box
  state    u16     coarse action/state enum
```

---

## Timing & authority rules

- **Send rate:** `AvatarState` and `MonsterState` at **20–30 Hz**. `Ping` at 1 Hz.
- **Interpolation:** receiver buffers remote snapshots and renders ~100 ms in the
  past (snapshot interpolation), extrapolating with `vel` if a packet is late.
  Keeps motion smooth on LAN jitter without rollback.
- **Authority:** host is authoritative for monsters, damage, and world flags;
  each peer is authoritative for its own avatar's input/transform. Conflicts
  resolve host-side; stale snapshots (older `seq`/`tick` per entity) are dropped.
- **Liveness:** 3 missed `Ping` windows → treat peer as gone, surface a reconnect
  prompt (do **not** desync the world silently).

---

## Open / verify-on-box

- Exact `motion` id space and whether `phase` is readable per-motion — confirm in
  REFramework's object explorer.
- Whether driving the pawn via motion-state or via input injection is cleaner
  (ARCHITECTURE §1). The protocol carries both transform and motion to support
  either; trim once decided.
- `hp` encoding and the `state` enum for monsters — fill from live inspection.
