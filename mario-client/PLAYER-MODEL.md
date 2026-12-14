> Historical v0.7.0 instructions; the v0.8.0 server pilot is described in MARIO_PHYSICS_V080.md at the repository root.

# Mario playable movement v0.7.0 — first in-game control milestone

This version extends v0.6.1. The Mario heirloom weapon activates the anchored player model. XInput controller input now drives the real Wrath client through normal movement key bindings. Real libsm64 runs at 30 Hz on an invisible flat animation/intent stage. Its horizontal velocity, facing, native attack hints and controller inputs feed a stateful adapter. The actual WoW player still owns the real world position, movement flags, collision, speed and jump arc. There are no raw player position writes, spoofed packets, movement-check changes, database edits, or server-side patches.

This is NOT full SM64 physics in Azeroth. Analog stick magnitude affects native SM64 motion/pose and steering intent; the actual Warcraft player still uses its existing walk/run speeds and jump height. Triple jumps, wall kicks, long jumps, backflips, ground-pound damage, sliding, water physics, full environmental collision import, controller menus, auto-attack suppression and complete attachment hiding are future milestones. Native SM64 Z actions animate but do not change WoW movement rules or damage. Mounts, vehicles, taxis, flight, swimming, death/ghost and disallowed UI states restore/release the controller as in the previous form gate. Use normal keyboard and mouse for those cases and for NPC menus, loot, inventory, quest dialog and text.

## Install (existing v0.6.1 test client)

Upload the entire `mario-client` directory to your existing repository. Replace `.github/workflows/mario-player-model.yml` with the included version. GitHub may hide the `.github` folder when uploading; use the separately supplied workflow if needed. Run **Build Mario playable movement v0.7.0**; artifact **Mario-Playable-v0.7.0**. The workflow rejects stale/mixed source based on ten normalized SHA256 hashes and validates PE32 x86 DLLs. Close WoW. From the extracted artifact run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\INSTALL-PLAYER-MODEL.ps1 -Client 'C:\Games\WoW-Test' -ConfirmTestCopy
```

Or manually back up and replace exactly these two DLLs from that artifact:

- `Extensions/MarioWorldTest/MarioWorldTest.dll`
- `MarioRuntime/libmario_client_host.dll`

The unchanged `sm64.dll`, `libmario_bridge.dll`, ROM, framework, original game files, DBC/MPQ patch and private server stay installed. No server rebuild. Restore your previous two DLLs from the backup to roll back. Use only your separate private-server test client.

## Controls and setup

Equip the existing Mario Fists. Connect Xbox/XInput controller index 0. Close the F9 overlay, leave the sticks centered and buttons released for one frame to arm. Verify standard WoW bindings: Move Forward W or Up, Turn Left A or Left, Turn Right D or Right, Jump Space. The adapter also recognizes a limited set of simple unmodified keys (see source). If A/D are strafe, bind turn left/right to arrow keys. No bindings are altered automatically.

| Input | Effect in v0.7.0 |
|---|---|
| Left stick | Camera-relative SM64 velocity drives actual WoW forward movement and turning; stop/coast bounded to 180 ms |
| Right stick | Native camera MoveView functions; if restricted or unavailable, use mouse; actual Windows behavior unverified |
| A | One normal WoW jump per fresh press; libsm64 jump pose |
| B | Native punch-punch-kick events activate action buttons 1/2 if they contain matching current Mario spell IDs |
| LT | libsm64 crouch/ground-pound pose only; no new ground-pound spell |
| Y / RT | Your configured action buttons 3 / 4 |
| D-pad up/right/down/left | Your configured action buttons 5/6/7/8 |
| RB / LB | Next / previous enemy if bound to a supported simple key |
| X | Interact with target if `INTERACTTARGET` has a supported simple binding (e.g. F) |
| View / Menu | World map if bound; Escape opens game menu (close UI with mouse/keyboard) |

Drag the currently learned **Mario Punch** onto visible action bar button 1, and **Mario Kick** onto button 2. Bind these to `1` and `2`. The driver reads the actual visible ActionButton slot and spell ID, including all seven recovery variants of each move. No arbitrary spell/macro is fired for B. Normal WoW spell casting, target, range, cooldown and existing server talent rules determine whether damage happens. No GCD bypass; unsuccessful native attacks are not retried. After changing a talent rank that changes the spell ID, drag the new ability onto the slot again. Assign Y/RT/D-pad actions as desired. Native auto-attacks are unchanged in this milestone.

The native XInput reader is in-process, but the movement adapter temporarily uses standard Windows keyboard events for the game's existing bindings. It only presses keys while the owned game window is foreground, releases owned keys on focus loss, overlay, UI text/menu, disconnect, form change or invalid draw, and requires neutral controller input before rearming. Keyboard/mouse movement has priority over the controller when detected. A blocked or failed input is not bypassed. F9 > Toggle Mario controller input disables/retries the adapter. Ctrl+F8 disables Mario form and restores original model. Do not mix held controller and keyboard movement during early testing.

## Verification

Expected log lines: `v0.7.0 PLAYER MODEL loaded`, extension `v700`, `Renderer build=700 (expected 700)`, `Mario controller connected; native movement adapter armed after neutral input.`, `First controller-driven native movement request (libsm64 velocity -> WoW bindings).` When B generates a mapped attack: `Native SM64 impact ... -> action button ... (server validates cast/GCD)`. A request log is not proof of movement/damage; test those in the live game. If controls do not respond, verify the bindings, F9 closed, stick neutral, and no open menu/chat, then send the same-session wxl-core.log. Check movement in an open flat area first; then approach a wall, release stick, jump, rotate camera, target low-level enemy, punch/kick and check GCD. Test focus loss/disconnect and unequip before using in a dungeon.

## Tests performed

Local Linux real libsm64 built from the pinned source and locally supplied geometry, with the supplied SHA1-verified ROM. Real integration tests cover four directions, one-sided collision, native jump peak 3.58 yards, native punch/punch/kick and ground-pound hints, analog half/full stick differences, adapter stop/turn, focus reset and one native jump request. The 360-degree synthetic steering, 180 ms coast, impact deduplication, exact spell ID whitelist, camera/anchor/projection tests and existing bridge/controller/preview regression suite pass. Actual Windows extension compilation, Win32 input delivery to Wow.exe, Lua API behavior, right-stick camera, GCD timing and player movement in-game remain unverified. No ROM or binary is bundled in this source release.
