# Mario native bridge — integration milestone 0.2.0

This is a standalone C++17 adapter for the public libsm64 API. It is not a WoW client plugin or a replacement for the original server module. The server module, SQL and talent definitions are unchanged from 0.1.0. No game ROM, Blizzard data, libsm64 binary, or client executable is included. The adapter uses a single local Mario on a single owning thread. Never load it into a live client yet.

## Build and run (Windows standalone test)

Use a matching 64-bit Python with Tkinter, CMake, Git, and MSYS2 MinGW 64-bit toolchain. The future in-process client adapter must instead match the architecture of your actual WoW.exe (typically 32-bit for 3.3.5a); verify it before building. In a MinGW shell, from a separate work directory:

```sh
git clone https://github.com/libsm64/libsm64.git
cd libsm64
git rev-parse HEAD  # record the exact version used
make lib
```

Follow upstream build prerequisites: https://github.com/libsm64/libsm64 . Its build may need network access to fetch model source. Use the public header generated at `dist/include/libsm64.h` and matching `dist/sm64.dll`. Then from this bridge folder (adjust absolute paths):

```sh
cmake -S . -B build-real -G "MinGW Makefiles" \
  -DMB_BUILD_REAL=ON -DMB_BUILD_TESTS=OFF \
  -DSM64_INCLUDE_DIR=C:/dev/libsm64/dist/include \
  -DSM64_LIBRARY=C:/dev/libsm64/dist/sm64.dll
cmake --build build-real
```

Copy `sm64.dll` into the same directory as the generated `libmario_bridge.dll` (MinGW naming may vary; locate the actual file). The MinGW runtime DLLs, if required, must also be accessible from that directory. Use the same bitness for all DLLs and Python. GCC/MinGW supports linking directly to the upstream DLL; if your toolchain needs an import library, generate one for the same DLL or use its matching import library instead. Do not use the test mock DLL.

```powershell
py -3 tools/preview.py --bridge build-real/libmario_bridge.dll --rom C:/MyROMs/sm64.us.z64 --trace
py -3 tools/preview.py --bridge build-real/libmario_bridge.dll --rom C:/MyROMs/sm64.us.z64
```

For Linux, set `SM64_LIBRARY` to the built `dist/libsm64.so`, and use `--bridge build-real/libmario_bridge.so`. If the dynamic loader cannot find libsm64, set `LD_LIBRARY_PATH` to the libsm64 dist directory. The preview verifies an original US big-endian ROM (SHA-1 `9bef1128717f958171a4afac3ed78ee2bb4e86ce`). If calling the C ABI directly, the host must verify the full ROM hash before invoking `mb_open`; the native bridge checks only size and magic. Never submit a ROM file to the server. Keep all extracted assets local.

### Controls

WASD movement, Space jump, F attack, Ctrl crouch, left/right arrow camera yaw, M toggle local Metal Cap test, R reset position. The default scene contains a floor, vertical wall and ramp. The viewer displays untextured vertex-colored geometry and state; it is a debug projection, not the Warcraft renderer or a gameplay-quality textured viewer. Native texture UV and atlas data are exported by the C ABI for a later renderer. No audio initialization is implemented. Trace mode prints positions, actions, animation IDs/frames, mesh vertex counts and candidate attack events over 180 ticks. It is a manual diagnostic, not an assertion of exact SM64 movement. No actual Warcraft data is used.

For a custom test scene, export **collision-only** triangles in WoW XYZ coordinates, yards, as a triangulated OBJ, with positive face indices and Z up. `--obj path.obj --origin X Y Z --spawn X Y Z --scale 50`. Use small scenes; keep all vertices and Mario inside ±8000 SM64 units relative to origin. Floors need upward-facing winding. Orient walls toward the collidable side; do not duplicate reversed triangles at the same position (real tests showed that this can push Mario through the wall). Use a properly wound solid mesh for walls requiring collision on both sides. The converter rejects nonfinite coordinates, removes triangles that collapse after rounding, and refuses oversized scenes. A real WoW ADT/WMO/M2 collision exporter is not included; importing an OBJ is only the adapter boundary. Do not use navmesh as a substitute for full wall/ceiling collision.

## Native bridge API and limitations

- `mb_open` initializes libsm64 and a single scene using a caller-verified ROM. `mb_load_scene` replaces collision after destroying Mario; an invalid input before replacement keeps the current scene, a failed spawn after replacement stops simulation. `mb_close` frees resources. Scene replacement resets local tick counter, water and cap state. The host must reapply server aura state.
- `mb_update` runs a fixed 30 Hz step with at most 8 steps per frame, bounds long frame stalls, latches brief button presses, normalizes diagonal input and returns position/velocity/facing, animation state and attack hints. WoW coordinates `(x,y,z)` map to SM64 `(y,z,x)` relative to scene origin, with the provisional scale 50 SM64 units per yard. This cyclic transform preserves winding. Actual character size/speed calibration must be tested. Velocity is returned in yards per second.
- `mb_copy_mesh` converts positions and normals into WoW axes and preserves UV/color; caller allocates up to 3072 vertices. `mb_copy_atlas` copies the 704×64 RGBA atlas. A future renderer must use texture coordinates, lighting, depth testing, appropriate color modulation and a Metal Cap material; the local viewer only shows vertex colors. One simulation thread owns all calls; do not call from a render worker or server concurrently.
- `mb_correct` clears momentum and suppresses attack hints until an inactive attack frame, but does not reset native action state; for death, teleports, large corrections, instance transitions or state desync, recreate the scene/Mario. No movement packet is sent.
- `mb_set_metal` mirrors a local flag and `mb_set_water` accepts a single water-plane elevation. Neither is authoritative. No live aura/health synchronization, water volume lookup, moving platforms, vehicle, dynamic doors, streaming, fall damage, or WoW camera collision implemented. Cap visuals/physics require real-library testing. The server remains the only source of Warcraft damage reduction and spell reflection.
- Attack hints use native punch/kick flags or selected kick/ground-pound actions; they are deduplicated on entry to the attack state. They are *not* per-target hit detection or proof of contact. Exact active hit frames, repeated punch timing and punch-punch-kick sequence require actual libsm64 traces. Ground pound has no previous module spell and intentionally cannot resolve to a combat cast yet.

## Server boundary / next core integration

`server/attack_policy.h` is a pure, separately tested adapter that maps Punch/Kick hints to `Mario::Punch/Kick + SpeedStage(serverBuild)`. It reads only a server-provided valid Build. It is not wired into a packet handler. The prior normal spellbook/action-bar casts continue to work independently, subject to the original module's runtime caveats. Do not allow a hint to invoke a triggered cast or raw damage. On an isolated authorized realm, a future handler must verify Mario enrollment, session/map/instance, monotonic sequence and rate, authoritative positions, control state, target faction/validity, range and line of sight, then invoke the native non-triggered spell cast respecting cooldowns and GCD. Use one attack path per input so action bars and hints cannot double hit. Do not disable movement checks or trust local invulnerability, health, cap state, positions, talent allocation or hit claims. Ground pound needs a new server-owned spell and verified landing/contact checks. Existing 350 ms capstone is a cooldown target, not a guarantee that the WoW client can cast that fast. Use actual traces to tune it rather than accelerating the libsm64 simulation.

The next milestone requires the user's exact 3.3.5a build, verified client architecture and isolated test realm. Build a client host with explicit renderer/input/movement integration and a collision exporter using client assets or the corresponding AzerothCore extractor code; prototype inside a small static test map, then validate movement and synchronization with the core. No offsets, binary patch or anti-cheat changes are supplied in this milestone. Keep custom movement restricted to enrolled Mario characters and approved test maps until it has been validated. Fire/Ice Flower, Hammer Bros. Suit and Frog Suit remain server spell prototypes; their models, projectiles and movement behavior need separate development.

## Standalone tests

```sh
cmake -S . -B build-test
cmake --build build-test
ctest --test-dir build-test --output-on-failure
```

These tests use a deliberately fake libsm64 implementation and synthetic data to verify our adapter, never to establish actual SM64 physics. The mock shared library is for the ctypes test only and is not a playable build. Production builds use the real upstream header, not the test declarations. The original 0.2.0 tests did not compile or execute the real library. In 0.2.2 the real library was built and smoke-tested with the supplied US ROM and geometry; see the new section below. The Windows instructions, graphical preview and complete AzerothCore compile are unverified. See `TEST_RESULTS_0.2.0.txt` at the module root.

Upstream API references: https://github.com/libsm64/libsm64/blob/master/src/libsm64.h ; https://github.com/libsm64/libsm64/blob/master/src/libsm64.c ; https://github.com/libsm64/libsm64/blob/master/src/decomp/include/sm64.h ; https://github.com/libsm64/libsm64/blob/master/test/main.cpp . Original adapter files GPL-2.0-or-later; upstream library and game assets retain their own terms. Review licensing before distributing any combined binary.

## 0.2.1 — uploaded source / offline preparation

The uploaded libsm64 archive (commit `fd11813208272b4271d92bd92feb8f3fdbe61be5`) omits generated Mario model sources. Obtain the two raw C files from the exact revision used by its importer:

- https://raw.githubusercontent.com/n64decomp/sm64/06ec56df7f951f88da05f468cdcacecba496145a/actors/mario/geo.inc.c
- https://raw.githubusercontent.com/n64decomp/sm64/06ec56df7f951f88da05f468cdcacecba496145a/actors/mario/model.inc.c

Save as `geo.inc.c` and `model.inc.c` (raw text, not GitHub HTML). In this bridge directory run:

```sh
python tools/prepare_upstream.py --source /path/to/libsm64-master --geo /path/to/geo.inc.c --model /path/to/model.inc.c
```

This executes the supplied upstream importer with local inputs instead of HTTP, regenerating its four geometry files in `src/decomp/mario` (overwrites previous generated files). It checks the pinned importer URL and basic file markers, not authenticity of downloaded file contents. Then run `make lib` in the upstream directory and follow the real bridge build steps above. At 0.2.1 only header compilation had passed; 0.2.2 resolves the missing inputs and tests the real library. No ROM, external geometry or upstream binary is included. See `TEST_RESULTS_0.2.1.txt` in the module root.


## 0.2.2 — verified native physics

The supplied pasted Markdown files contain the needed C geometry and model definitions. The preparation utility now accepts a single fenced C block or raw C. Build and test locally from this directory, using Python, CMake, GNU make and GCC/G++ (on Windows, use a compatible MinGW toolchain and matching Python architecture; the Windows path has not been tested):

```sh
python tools/build_native.py --source /path/to/libsm64-master --geo /path/to/geo.inc.c --model /path/to/model.inc.c --rom /path/to/baserom.us.z64
```

Use the original uploaded .md files directly if desired. On Windows pass `--make mingw32-make` if that is the make command installed. Run the printed preview command to open the local geometry viewer. No Warcraft client is involved. The library compile produced upstream compiler warnings but completed on Linux x86-64. All actual tests are in `tests/test_real.py`, and all output and remaining limitations are recorded in `TEST_RESULTS_0.2.2.txt`. The preview is still untextured; the Metal flag and nonempty atlas were checked, not the rendered metal effect. Corrected camera-relative movement (+X forward at yaw zero, -Y right), and corrected wall winding in the training scene. Ground-pound hints remain disconnected from actual server damage. The client patch, WoW collision exporter, server sync and full AzerothCore build remain outstanding. The module package does not include the user ROM, model source, or any compiled native binaries.

## 0.4.0 — native controller host SDK

See [CLIENT_INTEGRATION.md](../../CLIENT_INTEGRATION.md) for the new XInput host, D3D9 source adapter and standalone controller preview. The actual game client is not hooked. The build helper also builds and tests the controller host.
