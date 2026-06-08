# Architecture — DD2 Network Co-op

This grounds the abstract design in [CROSS_NETWORK.md](./CROSS_NETWORK.md) into
the specifics of Dragon's Dogma 2 on the RE Engine. Where the abstract doc says
"surface," "plane," or "interface," this doc says *pawn*, *transform*, *motion*.

---

## 1. The game-native choice: pawn control

The remote player is not a new entity we build — it is an **existing Pawn whose
controller we override.** DD2 already spawns AI pawns (the Arisen's main pawn plus
two hired pawns) that the engine fully simulates: skeletal animation, locomotion,
pathing, collision, damage, AI brain. Building a networked avatar from scratch
would mean re-creating all of that; **takeover reuses it.**

In the language of [CROSS_NETWORK.md §3/§7](./CROSS_NETWORK.md), this is the
trivialization move: pick the interface the engine makes cheap. A from-scratch
avatar is the *unwieldy* surface; overriding a pawn's input/locomotion is the
*trivial* one, because the engine pays the simulation cost.

**Mechanism (to verify in REFramework's object explorer on the Windows box):**
suppress the pawn's AI brain / input source and feed it remote state instead —
either by driving its motion/locomotion node directly from networked transform +
motion id, or by injecting input into its controller. Which of those is cleaner
is the first thing to determine live; the protocol supports both (it carries
transform *and* motion state).

---

## 2. Topology: one host-authoritative world

```
        PC-A (HOST, authoritative)              PC-B (CLIENT)
   ┌──────────────────────────────┐      ┌──────────────────────────────┐
   │ Arisen-A (local input)        │      │ Arisen-B (local input)        │
   │ Pawn slot ◄── net input ──────┼──────┼─ drives ── Arisen-B's stream  │
   │ Monsters (authoritative) ─────┼──────┼─► replicated (render only)    │
   │ Quest/world flags (auth) ─────┼──────┼─► replicated                  │
   └──────────────────────────────┘      └──────────────────────────────┘
```

- **Each peer owns its own avatar's input.** PC-B's player drives Arisen-B; that
  input/state streams to PC-A, where it drives a taken-over pawn.
- **The host owns the shared world.** Monsters, HP, quest/world flags are
  authoritative on the host and replicate to the client, which renders them but
  does not simulate them authoritatively.
- **Damage is resolved host-side**, then replicated — avoids two machines
  disagreeing on a kill.

Both PCs still run their own DD2 process rendering their own screen; what's shared
is the *authoritative state*, not the rendering.

---

## 3. Mapping to the two planes

### Plane A — Provisioning (build parity)

This is the make-or-break safety rail. Runtime mods read the game's **type
layouts and memory** via REFramework; those change with every game patch. If the
two PCs run different builds, reads land at the wrong offsets → desync or crash.
So both PCs must pin **identical**: Steam build id, REFramework version, and this
plugin's version/hash. See [manifest/dd2coop.example.toml](./manifest/dd2coop.example.toml).

This is exactly the determinism caveat from [CROSS_NETWORK.md §7](./CROSS_NETWORK.md):
a floating version is the `latest`-tag / `NOW()` desync bug. **Pin everything.**
The version handshake (PROTOCOL §Hello) is the admission gate — a session refuses
to start unless both sides match.

### Plane B — Coordination (live sync)

The per-run, live state sync: avatar transforms, motion state, monster snapshots,
discrete events. Runs over **LAN (M0/M2 in §8 terms)** — sub-ms, fat, lossless
enough that we can afford chatty UDP at 20–30 Hz without rollback machinery. Host
authority handles the consistency that matters; everything else is best-effort
eventual.

---

## 4. Interface: state-sync, not lockstep

Lockstep (ship only inputs, every peer re-simulates identically) is **off the
table** — DD2's simulation is non-deterministic (physics, AI, timing) and
unbounded (entity count), so re-simulation would diverge instantly. We use the
**snapshot / state-sync** interface ([CROSS_NETWORK.md §7](./CROSS_NETWORK.md),
FPS row): periodic authoritative snapshots + interpolation on the receiving side.

---

## 5. What syncs, by entity

| Entity | Owner | Synced state | Rate |
|--------|-------|--------------|------|
| Remote avatar (taken-over pawn) | the remote peer | transform (pos/rot), motion id + blend/phase, velocity | 20–30 Hz |
| Monsters | host | transform, HP, current action/state | 20–30 Hz (host → client) |
| Discrete actions | actor's owner | attack / skill / hit events (reliable) | event-driven |
| Damage results | host | resolved damage, deaths | event-driven |
| Quest / world flags | host | flag deltas | event-driven |

Transforms/motion are unreliable+interpolated (a stale snapshot is superseded by
the next). Actions/damage/flags are reliable (must not be dropped).

---

## 6. MVP roadmap

Climb the same ladder DD2gether evidently climbed — smallest provable thing first:

- **M0 — Presence.** Handshake (version gate) + one taken-over pawn synced on
  **locomotion only**. Both PCs see that pawn move correctly in a combat-free
  space. *Proves transport + takeover + interpolation.*
- **M1 — Monster sync.** Host replicates monster transforms/HP/state; client
  renders the same fight.
- **M2 — Combat.** Action events + host-authoritative damage resolution.
- **M3 — Party.** Multiple pawns / full party, hiring, formation.
- **M4 — World.** Quest/flag sync, shared progression, edge cases (cutscenes,
  fast travel, area transitions).

Each rung is independently testable on the two PCs and maps to a protocol
capability bump.

---

## 7. Reference

**DD2gether** (WIP, closed-source, [video](https://www.youtube.com/watch?v=EB-OpQQ0UIg))
demonstrates pawn takeover + locomotion movement + monster sync working in DD2.
It ships no code, so this project reimplements the approach from the design up —
but its existence proves the architecture is achievable, which de-risks every
decision above.
