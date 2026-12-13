# Client integration milestone 0.4.0

This is a **native host SDK and standalone controller preview**, not a playable WoW patch. No game executable is modified or launched. No injection, offsets, anti-cheat changes, network packets, or automatic combat are supplied. The v0.3.0 server module, SQL, talents and gear are unchanged. No ROM or upstream copyrighted model sources are redistributed.

## What is implemented

- `client/libsm64_bridge/host/mario_client.{h,cpp}`: native XInput polling from the Windows system directory (1.4, 1.3, 9.1.0 fallback), radial deadzones, analog axes, camera yaw/pitch deltas, rising-edge game/menu commands, controller disconnect/focus gating, bounded rumble on explicit host request. Configurable deadzones, trigger threshold, camera speeds and controller index. Button remapping is not yet implemented. The non-Windows poll returns disconnected. No XInput hardware was tested.
- `mc_tick`: explicit host entry point combines raw controller state with real Mario physics at 30 Hz. Only ticks when focus, enrollment, approved map and permission to move are supplied, with menus closed. These flags are local host inputs, not proof of server enrollment or permission. Suspends queued inputs when inactive. Held action buttons/triggers are suppressed until released after reconnect/focus/menu transitions; analog sticks remain live upon regain. The true game host must correct position and recreate the scene after logout/map change, death or large teleport. Menu actions are semantic events only. No game client calls yet.
- `host/d3d9_renderer.{h,cpp}`: Windows Direct3D 9 fixed-function renderer using the bridge's animated world-space vertices and local RGBA atlas. Pads the atlas to power-of-two width, blends atlas color with vertex color using atlas alpha, depth tests, and captures/restores device state plus transforms. Must be called within a valid world render pass with correct device and matrices. Uses D3D9 managed texture (not D3D9Ex). Release before session/ROM change, device reset or unload; caller owns device and thread. Does not discover the device, hide the native model, implement custom Metal/Frog/Hammer materials, or perform camera/lighting integration. Windows source is uncompiled and untested. WoW's internal render-state cache must also be considered by a future hook. OpenGL renderer is not supplied.
- `tools/client_preflight.py`: read-only PE32/x86 and SHA-256 verification of the exact uploaded executable, plus optional DLL architecture checks. Executable SHA-256 `aa63a5750d60ef16746c686b3d5e26876d98953eab08b1c026cd0faf78e88cb8`. Static imports include OPENGL32 and DINPUT8, but not XInput or D3D9. The binary contains `d3d9.dll` and `Direct3DCreate9` strings, consistent with dynamically loaded D3D9; this is not confirmation of a running render backend. No client offsets are guessed.
- `tools/preview.py --controller-host`: optional controller input in the existing offline, untextured debug viewer. The connected controller takes priority over keyboard movement, keyboard remains fallback on disconnect. X/Y/D-pad/etc. display a diagnostic command only. It does not implement WoW inventory, loot, gossip, action bars or graphical menu navigation.

## Build/test on Windows

Use a 32-bit MinGW-w64 C/C++ compiler and matching 32-bit Python in an MSYS2 MINGW32 shell, CMake and GNU make. Keep upstream source/build directories separate from prior x64 builds: extract a fresh libsm64 source copy. Do not copy any DLL into the WoW directory yet. The Windows path has not been verified in this environment. The offline builder expects upstream make and compiler commands available in PATH. If an upstream build fails, preserve its log. Use the user's own original files, not a redistributed ROM or executable.

From `client/libsm64_bridge` (adjust the file paths):

```sh
python tools/client_preflight.py --wow /c/Games/WoW/Wow.exe
python tools/build_native.py --source /c/dev/libsm64-master --geo '/c/dev/Pasted markdown(7).md' --model '/c/dev/Pasted markdown (2)(1).md' --rom /c/dev/baserom.us.z64 --generator 'MinGW Makefiles' --make mingw32-make
```

Use Windows-native paths if your Python does not interpret MSYS path syntax. If using the MSYS shell GNU make and `MinGW Makefiles` generator together, ensure CMake finds the native mingw32-make program; the `--make` argument controls upstream make, not CMake's build program. The helper builds native libsm64, the bridge and the host DLL, copies sm64.dll next to the bridge, then runs both real native smoke test suites. For manually built libraries, use the printed filenames (MinGW generally prefixes DLL names with `lib`). Make sure runtime dependencies are available to the local preview. The Python host must match DLL bitness.

```sh
python tools/client_preflight.py --wow /c/Games/WoW/Wow.exe --dll build-real/libmario_bridge.dll --dll build-real/libmario_client_host.dll --dll build-real/sm64.dll
python tools/preview.py --bridge build-real/libmario_bridge.dll --controller-host build-real/libmario_client_host.dll --rom /c/dev/baserom.us.z64
```

Controller: LS move, RS yaw (pitch delta is exported but viewer ignores it), A jump, B attack, LT crouch/ground pound; X interact, Y power-up, RT secondary, LB/RB target cycle, D-pad actions, View map, Menu game menu. Other commands are preview diagnostics only. `M`/`R` on keyboard toggle local Metal flag/reset. No server required. Standalone preview is not the D3D9 adapter's rendering output.

## Next host integration steps and acceptance gates

1. On a copied client running an isolated test realm, establish the actual 32-bit Windows build and physical controller polling. Run the native smoke tests. Test disconnected controller, focus, held buttons, menu confirm/cancel, rumble stop.
2. Identify the selected render backend, world-render and update callbacks and player transform/camera matrices on this exact client build. No hooks were located in this release. Invoke `mc_d3d9_draw` in a valid world pass, confirm depth, texture, camera, renderer state restoration, device reset and original model suppression only for an enrolled Mario.
3. Export true ADT/WMO/M2 collision to correctly wound, bounded local triangles. Test a static small map before streaming cells. Navmesh alone is not sufficient. Add server control-state/correction handling, death, logout and map/instance transitions. Validate speed, collision and movement packets on server; do not disable general movement checks.
4. Route semantic commands to permitted game interactions, trainer gossip, talent menus, looting and targeting. Actual combat uses existing native spell checks and server-derived talent cooldowns. Client attack hints are not proof of contact or permission; server validates enrollment, authoritative movement, target, LOS, range, control state and rate. Do not send raw damage or triggered bypass casts. No menu/interaction or combat network protocol implemented in this release.
5. Only after these gates should the mod replace native movement on a live realm. Existing characters not enrolled must remain unchanged. No deployment has been performed.
