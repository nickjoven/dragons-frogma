# dragons-frogma

An attempt at a **network co-op mod for Dragon's Dogma 2** (Steam, RE Engine) —
two players, one shared world, over a local network.

> **Status: design / pre-alpha.** No gameplay code yet. The architecture is
> settled (see below); the next step is a REFramework native plugin built on the
> Windows side. This repo currently holds the design and the protocol the plugin
> will implement.

## The one decision that shapes everything

The remote player is realized by **taking over a Pawn**, not by spawning a new
networked avatar. DD2's engine already simulates pawns — spawned, animated,
pathed, collidable, damageable — so we override *who drives an existing entity*
instead of building one from scratch. The topology is **host-authoritative**:
one shared world owned by the host, each peer drives its own avatar, monsters and
world state replicate host → client. The wire carries **state snapshots, not
lockstep inputs** (DD2's simulation is non-deterministic and unbounded).

This is the approach the (closed-source) **DD2gether** WIP mod demonstrates on
video — pawn takeover, locomotion-based movement, monster sync. We reimplement it
from the design up.

## Repo map

| File | What it is |
|------|------------|
| [ARCHITECTURE.md](./ARCHITECTURE.md) | DD2-specific design: pawn takeover, host authority, what syncs |
| [PROTOCOL.md](./PROTOCOL.md) | The v0 wire protocol the plugin implements (UDP, LAN) |
| [CROSS_NETWORK.md](./CROSS_NETWORK.md) | The abstract design this is grounded in (consistency planes, interface/medium, cost model) |
| [manifest/dd2coop.example.toml](./manifest/dd2coop.example.toml) | Plane-A version pinning — both PCs must match before a session |
| [WINDOWS_TEST_BOOTSTRAP.md](./WINDOWS_TEST_BOOTSTRAP.md) | Provisioning the Windows dev/test boxes (this *is* Plane A in practice) |

## Reading order

Start with [ARCHITECTURE.md](./ARCHITECTURE.md) for the concrete plan, then
[PROTOCOL.md](./PROTOCOL.md) for the wire format. [CROSS_NETWORK.md](./CROSS_NETWORK.md)
is the theory the concrete choices fall out of — read it if you want the *why*.

## Disclaimers

Unofficial, not affiliated with or endorsed by Capcom. Intended for **offline /
private LAN play between machines you own**, at your own risk. Modding can break
saves and violate online terms — keep it off official servers.
