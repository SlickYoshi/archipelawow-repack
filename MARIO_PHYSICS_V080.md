# Mario physics pilot v0.8.0 — read before installing

Experimental **private test realm only**. This source release is not a verified live build. It changes both the server and client. It does not yet provide general Azeroth traversal or full playable Mario combat.

## What is different

v0.7.0 used a flat animation simulation and converted it to W/A/D/Space. The new *optional* Stratholme mode uses controller input messages containing only sequence, two normalized axes, camera yaw and A/B/Z button bits. AzerothCore verifies that the player is an enrolled Mario with generated main-hand heirloom, admin account, alive, unmounted, stationary on entry, in map 329, out of combat and within three yards of the validated start. There can be only one active physics session per worldserver process. libsm64 runs on the server using the exact exported mesh. The server drives the actual character using native, linear `MoveSplineInit` segments. Client position reports for ordinary movement are ignored **only while that player has the explicit server-control lease**; core ACK handling and other characters' movement/anti-cheat remain unchanged. No arbitrary client coordinates, client position writes, teleport-per-frame or global anti-cheat changes.

The server checks the export hash, floor, finite/bounded step, player state and dynamic-object line of sight. An expired input lease (900 ms, checked during player updates), state change, scene change, invalid step, dynamic obstruction, large native position divergence or emergency stop releases the pilot. **Do not use a valuable character or production realm.** Releasing while airborne can return the player to native fall handling; logouts/teleports/knockback interactions are not live-tested. The client keeps its normal anchored visual layer; exact server animation pose synchronization is not implemented. The spline speed cap and server update cadence can alter wall-clock timing and interpolation (the simulator's internal step is 1/30 second). The original keyboard adapter remains available outside the pilot.

## GitHub build

1. Back up the currently working repository (or use a test branch). Upload the package's `mario-client/` tree, the listed `mario/mod-mario/src/` files and `mario/mod-mario/conf/mod_mario.conf.dist`, `mario-physics-tests/`, `MARIO_PHYSICS_V080.md`, and both workflow files, preserving paths. Do not replace the rest of `mario/`, database SQL, or baseline manifest. The package's `mod_mario.cpp` preserves the known HasSpellCooldown hotfix used by the installed November 22 repack. If you have since edited that file, merge only the appended `MarioPhysicsEligible` function.
2. Actions -> **Build Mario physics client v0.8.0**. Artifact: `Mario-Physics-Client-v0.8.0` (x86).
3. Actions -> **Build Mario server physics pilot v0.8.0**. Artifacts: `ArchipelaWoW-Mario-Physics-v0.8.0` (repack) and `Mario-Physics-ServerRuntime-x64-v0.8.0` (native x64 DLLs). Both jobs need to succeed. The pinned 2026.11.22.16 baseline is unchanged.
4. Use a disposable test server and test client. Stop worldserver/authserver/MySQL and make a database backup before changing the repack. Do not install via a launcher fresh-install or update action. On a **test copy**, copy the new matching server `bin` executables and required bundled DLLs as in the previous repack upgrade; merge server source and .dist files; do not overwrite the working `.conf` files, existing `data` or MySQL database. No new SQL or DBC changes are included. If the repack build does not succeed, keep the old server intact.
5. Create a separate local folder, e.g. `C:\MarioPhysicsServer`. Extract the x64 runtime DLLs into that folder (`sm64.dll`, `libmario_bridge.dll`, and bundled runtime dependency DLLs). Copy your locally owned US big-endian `baserom.us.z64` (8 MiB, SHA1 9bef1128717f958171a4afac3ed78ee2bb4e86ce) and your **exact** previously exported `mario-collision.obj` into the same folder. Its SHA256 is `b9afdd9647504c5bdb8cdd88ca13c3ef801ad30f19bc548ac373cf21d8610e6a`. Do not put x64 DLLs in the WoW client folder. Do not upload the ROM or collision file to GitHub.
6. In the active server module config (where Mario.Enable and Mario.Gear.Enable currently work), add:

```
Mario.Physics.Enable = 1
Mario.Physics.AssetDir = "C:/MarioPhysicsServer"
```

The new option defaults off. Start the test realm and ensure it boots normally. Keep the existing Mario enrollment/gear options enabled. Test with an admin account and a disposable enrolled Mario.

7. Close WoW; upgrade the x86 test client using the new client's INSTALL-PLAYER-MODEL.ps1 or replace `Extensions/MarioWorldTest/MarioWorldTest.dll` and `MarioRuntime/libmario_client_host.dll` from **the client artifact**. The existing client ROM, 32-bit `sm64.dll`, `libmario_bridge.dll`, WXL framework and DBC patches stay in place. Confirm `v800` and `Renderer build=800` in Logs/wxl-core.log.

## Test the live pilot

Stand at map 329 (Stratholme), X=3509.56, Y=-3390.44, Z=134.26, within three yards of the start (the server also checks a valid floor). Admin `.go xyz 3509.56 -3390.44 134.26 329` may be used if supported by your command set. Stay out of combat, preferably on a disposable GM-mode test character. Have the heirloom weapon equipped and an Xbox controller connected. The renderer must be working. Close the overlay and chat, release all buttons and stick, then press Ctrl+F7 once and release Ctrl. The F9 panel also has a toggle; closing that overlay is required before activation. Opening it during active control stops the pilot.

Expected: client `Requested server physics lease.` followed by `Server-authoritative physics pilot READY.`; server `Mario physics pilot started ... (1112 triangles)` and chat message. Do not move until the READY confirmation. If no reply arrives, the client releases the request; verify server logs and configuration. If the client loses control or becomes stuck, press Ctrl+F7 again, wait for the watchdog, and if necessary log out or restart the test server with `Mario.Physics.Enable = 0`. Never leave the test realm running unattended with a stuck pilot.

| Test | Input |
|---|---|
| Walk/run | Left stick, vary deflection |
| Jump | A |
| Long jump | Run, hold LT, press A |
| Ground pound | A, then LT while airborne |
| Backflip | Stand, hold LT, press A |
| Slide kick | Run, LT then B |
| Wall kick | Jump toward a wall, press A on wall contact |

The available movement area is the conservative 24-yard square around the exported center (vertical ±18 yards). The pilot stops rather than simulate beyond it. Ledge grabs are possible only where native collision and geometry support them; no ledge was reproduced in the previous Stratholme sweep. Dynamic doors, transports, water, moving platforms, collision streaming, combat, spells/GCD, armor attachment hiding and exact pose synchronization are **not implemented by this release**. Ground-pound/attack events are logged only; pilot exits when combat starts. The original body suppression remains whatever was verified in v0.7.0.

## Diagnostics and rollback

Upload client `wxl-core.log` and worldserver logs after the first attempt. The server logs native action numbers, tick and authoritative position, and ground-pound impacts. Check that both the server lease and the client READY message are present. A successful native action log is not proof the client displayed the same animation or that the spline reached its target. If the client doesn't react, this is a server-owned movement transport or client control issue, not proof of broken libsm64.

Disable `Mario.Physics.Enable`, restart the test server and restore the two backed-up client DLLs to return to the previous behavior. Use your server backup if the server binary itself needs rollback. No SQL migrations or persistent physics state are introduced.

## Validation

- New server source: GNU C++20 syntax check against the uploaded AzerothCore archive. The installed pinned core's script, spline, client control and line-of-sight declarations were also checked directly. Integration syntax check against the newer uploaded archive required a *temporary test-only* adaptation to its changed cooldown API; the distributed source retains the pinned repack's HasSpellCooldown fix.
- Real Linux x64 libsm64 bridge and exact Stratholme OBJ: protocol parser, neutral arming, held-button edge latch, stale sequence rejection, region/speed bounds, all 252 weapons, ground pound (one landing), backflip, long jump. See `mario-physics-tests/local-test-results.txt`.
- **Not verified:** Windows build of these new files, x64 DLL loading by the repack, in-game self-whisper addon delivery, server spline control of the local player, network cadence, full model/pose behavior. The CI workflows compile on GitHub; they have not been run here.
