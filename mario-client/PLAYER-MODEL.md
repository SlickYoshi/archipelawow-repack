# Mario player-model v0.6.0 — experimental private client

This replaces the roaming local preview with a player-anchored native SM64 pose. The original WoW player remains authoritative for location, orientation, movement, collision, spells and combat. A flat invisible simulation stage generates idle/run/jump poses; its independent translation is removed before drawing. World-space render scale is provisionally 0.65. No movement packets, server code, databases, or DBC files are changed. Controller-driven actual-player movement is not part of this milestone.

## Build and verify

1. Upload the entire `mario-client` folder to the root of your existing repository, overwriting matching files. Do not put it inside another folder. Commit to the default branch.
2. Add `.github/workflows/mario-player-model.yml` (create that exact path on GitHub if the dot-folder isn't uploaded).
3. Select **Build Mario player model v0.6.0** in Actions. The workflow refuses stale/mixed source files and builds from the pinned WarcraftXL and libsm64 revisions.
4. Download **Mario-PlayerModel-v0.6.0**, not the previous `Mario-Client-Render-TEST` artifact. Extract completely. `BuildInfo.json` should say `0.6.0` and show the commit and run ID.
5. Close WoW. Use the following PowerShell command from the extracted artifact, substituting your exact existing TEST client directory: `powershell -NoProfile -File .\INSTALL-PLAYER-MODEL.ps1 -Client 'C:\Path\To\WoW-Test' -ConfirmTestCopy`. It checks the original executable, ROM and artifact hashes and backs up the two overwritten DLLs. Alternatively manually back up and replace `Extensions\MarioWorldTest\MarioWorldTest.dll` and `MarioRuntime\libmario_client_host.dll` together. Existing framework, bridge, ROM, client patches and server files stay unchanged. Launch Wow.exe directly from that exact client folder.
6. Confirm `Logs\wxl-core.log` reports `v0.6.0 PLAYER MODEL loaded`, `extensions: loaded 'MarioWorldTest' v600`, and on equipping the weapon `Renderer build=600 (expected 600)`.

## Test in game

Equip Mario Fists (all 252 variants are recognized). Stand on flat ground, walk, run, rotate camera, turn character, jump, then remove weapon. The model should follow the player rather than spawn nearby. No controller or hotkey required. F9 opens `Mario Player Model v0.6.0`; Ctrl+F8 toggles form off/on for equipped character, and is also a retry after a startup failure. F9's suppression toggle restores the original body independently. Switching away from Mario weapons restores original appearance; mounted/dead/swimming/flying/taxi/vehicle states attempt to suspend the form using native Lua queries. The precise states depend on client APIs.

Body suppression is experimental: WXL named M2.IsDrawable hook only returns false for the exact local player body instance, from two pinned world element queue call sites, after a recent successful Mario draw. It does not mutate model fields, shared assets, or other characters. Other call sites and failed hook/draw conditions leave original model alone. No guarantee the particular WoW build will invoke these call sites with the body pointer, or that equipment attachments/shadows are suppressed. Look for `Native body world-queue suppression observed` in the log. If it does not appear, both models may remain visible. A successful draw isn't proof of actual pixels or correct depth. If invisible or overlapping, disable original suppression or Ctrl+F8 and upload log/screenshot. Do not use a production client for this test.

## Rollback

Close game and restore the two DLLs from the timestamped `MarioBackups` folder, or restore your manual backups. No database changes to undo.

## Verification scope

Local C++ anchor test, 360-degree yaw sweep, observed movement sampling, call-site filter, weapon IDs, projection and mock bridge tests only. Windows compilation, in-game graphics, native body suppression and animation quality require the next Windows run and live test. This is not an M2 replacement asset and does not make remote players see Mario. Full SM64 controller physics and combat synchronization are a later step.

Additional local real-library verification: rebuilt the pinned libsm64 and bridge using supplied ROM/source inputs; original jump, punch/kick, wall and controller smoke tests passed. `wxl/test_pose_real.cpp` ran 900 actual native simulation ticks with five pose-stage recenterings, validating root alignment and finite vertex bounds. Animated model Z ranged from -0.268 to 2.109 yards relative to the player, so foot alignment remains provisional. No ROM, compiled Windows DLL or game executable is included in this source package.
