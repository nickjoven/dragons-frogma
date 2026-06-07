# Cross-Network Realization

A design for taking the single-box [Windows Test Bootstrap](./WINDOWS_TEST_BOOTSTRAP.md)
and realizing it across a network — many executors, one source of truth — without
paying for fleet-wide synchronization.

The bootstrap guide ends with one assertion: *"if all of section 10 prints a
version, the box is ready for tests."* This document generalizes that from a box
to a fleet, and shows that the generalization is **cheap at all times** because
the same check that proves readiness also classifies cost.

---

## 1. Vocabulary

| Term | Meaning here |
|------|--------------|
| **Host** | Source of truth for *what the environment should be*: a version-pinned **manifest** (section 11's `$packages`, but pinned by exact version / digest). |
| **Client** | Anything that *executes tests* and must realize the manifest: a remote Windows runner, a WSL2 distro, a container, a CI agent. |
| **Network** | The boundary that makes a client's *realized* state lag the host's *declared* state. |
| **Manifest `M`** | The content-addressed desired state. Each entry is `(id, pin)` where `pin` is an exact version or artifact hash. |
| **`verify(C, M)`** | Section 10's smoke block, promoted to a predicate: does client `C` satisfy every pin in `M`? Short-circuits at the first miss. |

---

## 2. The load-bearing observation

Test environments are **mostly immutable and version-pinned**. A client almost
never needs to reflect a host change *promptly* — it needs to reflect *the
specific pins a given run requires, at the instant that run starts*.

That single fact splits the system into two planes with very different consistency
tolerances.

### Plane A — Provisioning (fully eventual)

Toolchains, runtimes, browser revisions, container images. A client may lag the
host arbitrarily — by versions, by hours, indefinitely, even offline — **as long
as** every run declares its pins and refuses to start if unmet (*read-your-pins*).
Correctness is enforced at **admission**, not at **propagation**. This tolerates
network lag, partial fleets, and cold clients for free. No barrier, no fleet sync.

### Plane B — In-run coordination (irreducibly strong, but tiny)

The small set that cannot be eventual because it is exclusive, runtime, and shared
within one run's blast radius:

- **Port bindings** (exclusive — guide §8)
- **Ephemeral services / fixtures** a run spins up
- **Certs / proxy / clock** (guide §9)

The point is how *small* Plane B is. Most of the bootstrap guide is Plane A.

---

## 3. Trivializing surfaces

A surface stops needing *diffing / reconciliation* the moment it becomes
**content-addressed**: "are host and client consistent?" degrades to "does the
client have hash `X`?" — O(1) set membership, no merge.

| Surface (guide §) | Trivialize by | Consistency cost after |
|---|---|---|
| Containers (§4) | Pin **by digest, not tag** (already content-addressed) | Free — the model to copy |
| Browsers / drivers (§6) | Pin Playwright browser **revisions**; serve from shared `PLAYWRIGHT_DOWNLOAD_HOST` | Set membership |
| Toolchains / runtimes (§5) | Pin exact versions; treat each as a read-only artifact keyed by hash, pulled lazily from a shared mirror | Set membership |
| Env / config (§9) | Declarative + **injected per-run** from the manifest, not baked into User env vars | Drift eliminated by construction |
| WSL boundary (§3) | Stop special-casing it — WSL is *just another client* behind the same manifest | Removes a code path |
| **Ports (§8)** | Cannot be made immutable — binding is exclusive/runtime | **Namespacing**, not consistency: per-run ephemeral ports + discovery, so cross-machine runs never collide. Remove fixed ports from the contract. |

Every surface except ports collapses into Plane A once content-addressed. Ports
are the one genuine Plane-B citizen, optimized by namespacing.

---

## 4. The admission gate

Promote guide §10 from a human smoke test to a hard, machine-checked gate that
runs at the start of every test run:

```
on run(required_pins ⊆ M):
    miss = verify(C, required_pins)          # short-circuits at first failing pin
    if miss == ∅:        proceed             # fixed point — see §5
    elif self_heal:      converge(C, miss)   # pull exactly the missing hashes
    else:                fail_fast(miss)      # never run against drift
```

`verify` does double duty: it is the **correctness gate** for Plane A *and* — as
the next section shows — the **cost oracle** for scheduling. One call, two jobs.

---

## 5. Tiered cost model from fixed points

A client `C` is at the **fixed point** for manifest `M` exactly when
`verify(C, M) = ∅` — i.e. `converge(M, C) = C`, convergence is a no-op. This is
plain **idempotence**, and it is what makes cost cheap to reason about *at all
times*.

### Cost is a step function, not a curve

Distance from the fixed point falls into discrete **tiers**, each a bounded
operation class:

| Tier | State | Operation | Cost |
|------|-------|-----------|------|
| **T0 — Converged** *(the fixed point)* | `verify` passes | none | `v` = N cheap version/hash checks |
| **T1 — Warm** | Artifacts in local content-addressed cache, not linked/active | local link / activate, **no network** | `ℓ` |
| **T2 — Cold** | Pins reference artifacts absent from local cache | pull **only the delta** from shared mirror | `Σ size(missing) / bandwidth` |
| **T3 — Bare** | No package-manager / runtime substrate | full bootstrap (guide §11) + T2 | `b + ` T2 |

Because every surface is content-addressed (§3), the cost curve never lands
*between* tiers — it is a step function over a hash-set difference. Three
properties follow, and each makes a curve or a discrete operation cheap:

1. **Computing the tier is itself a fixed-point check.** Classifying a client
   costs `O(v)` — run `verify`, read where it short-circuits. The cost of
   computing the cost is trivial. *(This is the same call as the §4 gate — free.)*

2. **The expensive tier pays only the delta.** Content-addressing makes T2 a set
   difference on hashes: fetch exactly the missing artifacts, never a full
   re-provision. Even the worst non-bare tier is the minimum possible transfer.

3. **Steady state is the fixed point, forever.** Convergence is **monotone** — it
   only moves clients *toward* T0, never away. Absent a manifest bump nothing
   re-tiers a client, so amortized per-run cost → `v` (trivial) at all times.
   Idempotent re-runs stay at T0 for free.

### Fleet rollouts are trivial to precompute

A manifest bump `M → M'` is the *only* thing that pushes clients up a tier, and it
pushes **exactly** the hash delta `M' \ M`. So the cost of rolling `M'` across a
fleet is set arithmetic:

```
rollout_cost(M → M') = Σ_clients  tier_cost( missing(C, M' \ M) )
```

No simulation, no diffing of whole environments — a sum over per-client hash-set
differences, each of which is one `verify` call you already have.

### Tier is the scheduling key

Route a run to the **lowest-tier client that satisfies its pins** — the one
nearest its fixed point, hence cheapest to admit. The scheduler needs no model of
the environment beyond the tier integer, which is `O(v)` to obtain. Cost-aware
placement falls out of the same `verify` call that guards correctness.

---

## 6. What the range narrowed to

The design space collapsed to two regimes the system only has to be good at:

1. **An eventually-consistent, content-addressed provisioning plane** — host
   publishes a pinned manifest; clients converge lazily and monotonically; a cheap
   per-run admission gate self-heals or fails fast. Offline-tolerant, no fleet sync.

2. **A small strongly-consistent per-run coordination plane** — ports / services /
   certs / clock, scoped to one run, solved by namespacing rather than replication.

And cost is governed by **fixed points**: the converged state is idempotent, the
cost function is a step over hash-set differences, classifying and rolling out are
both `O(v)`, and steady state sits at the trivial tier at all times.

---

## 7. Interface and medium decide trivial vs. unwieldy

The split in §2–§3 is not intrinsic to the surfaces. A surface is trivial or
unwieldy depending on **two choices that are ours to make**: the *interface*
(what you actually put on the wire) and the *medium* (the latency / bandwidth /
loss budget you put it on). The networked-games canon is the cleanest catalog of
this tradeoff — the wire can carry **state**, **deltas**, or **operations**, and
that choice dominates cost.

| System | On the wire | Cost scales with | Determinism needed | Medium it fits |
|---|---|---|---|---|
| RTS lockstep (StarCraft, AoE) | **inputs / commands** | players, not world | total (same sim everywhere) | lossy WAN OK; latency-bound by the tick barrier |
| FPS snapshot (Source/Quake) | **state deltas**, interest-culled | entities in view | none | low-latency, loss-tolerant |
| Rollback (GGPO fighters) | inputs + **re-sim on miss** | input rate | total | low-latency; affordable only because re-sim is cheap |
| Nix / Bazel | **pinned recipe + hashes** | the *delta* | total (pinned) | any; cache pull is set difference |
| DB replication | statement (op) **or** row (state) | op rate vs. row count | statement mode needs it; row mode doesn't | LAN/WAN |
| Git fetch | **objects you lack** (packfile) | missing hashes | n/a | any |

The recurring lesson is the one you named: a world with **complex geometry can
still be trivial on the network** if you ship the *recipe* (the few commands that
generate it) instead of the *result* (the geometry itself). A thousand RTS units
cost one command; a 4 GB toolchain costs one hash.

### This sharpens our two planes into one rule

- **Plane A = recipe shipping** — it is deterministic lockstep with the tick
  barrier removed. We ship the pinned manifest (the orders); every client realizes
  the same environment (determinism = pins / content-addressing); and we *don't*
  pay lockstep's latency tax because there is no per-tick advance — the cost is
  paid once, at admission. Nix and statement-based DB replication are the same shape.

- **Plane B = state sync on a fat, short medium** — ports / services / clock are
  live mutable state, like an FPS server's entities. Chatty state-sync and even a
  barrier are affordable here *precisely because the medium is cheap*: a run's
  coordination is usually co-located (same host, WSL↔Windows over localhost, LAN),
  not WAN. Interest management = a run only sees its own port namespace.

So the real trivialization test is **two gates, not one**:

1. **Is it encodable as a recipe / hash?** Toolchains, browsers, images, config —
   yes. **Ports — no**: you cannot ship "the bound socket" as a hash; binding is a
   live operation with no static encoding. *That*, not ports-as-such, is why §3
   sends ports to Plane B.
2. **Is the medium affordable for the chosen interface?** A WAN-mounted fileshare
   fails this even with the right interface — correct recipe, wrong medium.

### Three corollaries the canon hands us

- **The determinism caveat is one bug wearing three hats.** Lockstep desyncs on a
  non-deterministic sim; statement-based replication breaks on `NOW()` / `RAND()`;
  our manifest breaks on a `latest` tag or floating ref. Same failure. Recipe
  shipping is trivial *only if the recipe is deterministic* — **pin everything,
  forbid floating refs.**

- **Keyframes bound the cold path.** Video ships periodic I-frames so a decoder
  never replays from frame zero; we ship periodic **golden snapshots** (a fat base
  image) so a T3 / bare client doesn't replay the whole op-log — it pulls the
  nearest keyframe, then the delta. This is what keeps §5's T3 from degenerating.

- **Prediction is affordable for the same reason rollback is.** Clients can
  speculatively pre-warm the likely-next manifest (dead-reckoning toward T1); a
  wrong guess is cheap to discard because re-converge is a delta pull — the
  rollback bargain, trading cheap recompute for hidden latency.

---

## 8. Open parameters (next narrowing)

- **Tolerable client lag.** §2 assumes *indefinite* Plane-A lag. A hard upper
  bound would shift Plane A from "eventual" to "bounded staleness" and add a
  background re-converge sweep (still monotone, still toward T0).
- **Fleet homogeneity.** Homogeneous Windows vs. mixed Windows/WSL/container
  changes whether one manifest fans out or the host keeps a manifest *per client
  class* (the pins differ, the planes and cost model do not).
- **Mirror topology.** One shared mirror vs. peer-to-peer cache sharing among
  clients changes the constant in T2's `bandwidth`, not the tier structure.
