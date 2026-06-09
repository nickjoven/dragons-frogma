# dd2coop plugin

The native REFramework plugin that implements [PROTOCOL.md](../PROTOCOL.md). Built
on the **Windows** box; can't be compiled or tested from WSL/Linux.

## Layout

```
plugin/
  include/dd2coop/
    protocol.hpp   wire format (PROTOCOL.md) — no engine/OS deps
    net.hpp        UDP endpoint interface
    config.hpp     reads role/peer/port from the manifest (header-only)
    engine.hpp     the RE-Engine access interface
  src/
    net.cpp        Winsock UDP implementation
    engine.cpp     RE-Engine/DD2 access — STUBBED, fill from object explorer
    plugin.cpp     entry points + session loop (handshake, send/recv tick)
  CMakeLists.txt
```

All DD2-specific code is isolated in `engine.cpp`; everything else is transport
and session state. Making it actually sync = filling the `VERIFY ON BOX` stubs
there against the pinned game build.

## Build (Windows, MSVC)

Prereqs: Visual Studio 2022 (C++ workload) + CMake. `WINDOWS_TEST_BOOTSTRAP.md`
covers provisioning if needed.

```powershell
cd plugin
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

This fetches REFramework's headers automatically. To build offline against a
local clone:

```powershell
cmake -B build -A x64 -DREFRAMEWORK_INCLUDE="C:\path\to\reframework\include"
```

Output: `build\Release\dd2coop.dll`.

## Install (both PCs)

1. REFramework must be installed for DD2 (its `dinput8.dll` in the game folder).
2. Copy `dd2coop.dll` to `<DD2>\reframework\plugins\`.
3. Copy `manifest/dd2coop.example.toml` to `<DD2>\reframework\plugins\dd2coop.toml`
   and fill it in — **`role` and `peer_addr` differ per PC**; everything in
   `[game]`/`[reframework]`/`[plugin]` must be **identical** on both (Plane A).
4. Launch DD2 on both. Check REFramework's log / the `[dd2coop]` lines for
   "session established".

## Status

M0 scaffold: handshake (version gate), UDP transport, and the send/recv tick are
wired. `engine.cpp` is stubbed, so a session establishes and packets flow but no
pawn moves yet — that's the next step, done live on the box. See
[ARCHITECTURE.md §6](../ARCHITECTURE.md) for the M0→M4 ladder.
