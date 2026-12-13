# Mario v0.5.0 — experimental in-world renderer

This **client-only source overlay** adds the first actual in-world integration seam, targeting the uploaded x86 WoW 3.3.5a executable (SHA-256 `aa63a5750d60ef16746c686b3d5e26876d98953eab08b1c026cd0faf78e88cb8`). It does not update any server executable, SQL, DBC or talent definition. It does not yet replace the player, hide the native character, send movement/attack packets or integrate the camera/menus. The rendered Mario is a local-only controllable test actor, not visible to other players. XInput analog movement, A jump, B attack, LT crouch/ground pound use the real libsm64 simulation. The normal WoW camera remains in control; right stick does not change it in this test. Metal Cap toggle is local/visual experiment only, not server mitigation. No controller hardware or Windows runtime test was available here.

## Architecture

Uses WarcraftXL's documented extension ABI and SDK, pinned to `f39aa1c9f2020d0968def3de895283cf0412e7cd` (v1.1) from https://github.com/WarcraftXL/core. `OnWorldSceneEnd` supplies the live device and world depth surface; camera matrices are read via the SDK. All callbacks gate on world state, explicit activation and process focus; input and native simulation are kept on the render owner thread. The original client stays intact on disk; the upstream D3D9 proxy is loaded by the copied client. Do not use on official or third-party realms without authorization. No anti-cheat modifications.

A 13x13 terrain height grid (2-yard spacing) is generated with client SDK raycasts around a point three yards in front of the player. The sample patch has 288 possible triangles, oriented upward; missing or steep discontinuous cells are skipped. This is a **temporary approximation of real ground**, not full ADT/WMO/M2 collision. It cannot reliably handle indoor multi-floor geometry, walls, trees, water, bridges, moving platforms or dungeons. Use only flat open terrain. The test actor resets if it exceeds the safe patch radius/height, and stops on map change. No automatic world streaming or authoritative physics yet. The local model can be occluded by terrain, and camera state, depth binding and D3D9 state restoration must be validated on Windows. D3D9Ex dynamic texture allocation has a managed fallback for ordinary D3D9. Incompatible draw errors stop the test. The underlying bridge remains ABI v1.

## Build using existing GitHub fork

1. Extract the source overlay into the **root** of your `archipelawow-repack` fork, ensuring `mario-client/` and `.github/workflows/mario-client.yml` are committed on the default branch. If the hidden folder is omitted, manually create that workflow file with its contents. Do not replace the previous server build workflow.
2. Actions > **Build Mario client render test** > Run workflow. The workflow fetches the pinned framework and the libsm64 commit from your uploaded archive (`fd11813208272b4271d92bd92feb8f3fdbe61be5`, https://github.com/libsm64/libsm64), builds 32-bit DLLs, checks the terrain mesh test and architecture, then publishes `Mario-Client-Render-TEST`. Upstream libsm64's importer fetches its pinned geometry files; the user's ROM is not needed for CI. No ROM, WoW executable or extracted ROM textures are included. CI requires network access and the MSYS2 MINGW32 toolchain. The Windows workflow has NOT been executed by us, so a successful build is not guaranteed.
3. Download and extract the artifact, then make a full separate copy of your existing WoW client (including its already installed Mario MPQ). Leave the current ArchipelaWoW server as-is. The artifact contains the upstream framework DLL/proxy, MarioRuntime libraries, and `Extensions/MarioWorldTest/MarioWorldTest.dll`.
4. Close WoW. From PowerShell in the extracted artifact folder:

```
powershell -NoProfile -ExecutionPolicy Bypass -File .\INSTALL-TEST.ps1 -Client "C:\Games\WoW-Mario-Test" -Rom "C:\Games\baserom.us.z64" -ConfirmTestCopy
```

Use YOUR real paths. The script checks the executable SHA-256 and ROM SHA-1, refuses to overwrite any existing proxy/runtime/plugin, and does not touch the server or existing MPQs. Use the test copy only. If an existing graphics proxy conflicts, do not replace it. This installer is source-reviewed but not executed on Windows here.
5. Run the copied `Wow.exe` from its own directory with `-d3d9` (or ensure `SET gxApi "d3d9"` in the copied client's `WTF/Config.wtf`). Connect only to your private authorized test realm; if using the launcher verify it does not start the original client instead. If the client fails to launch, remove the copied proxy/framework or use the untouched original client. Do not replace your current installation.
6. Log into a disposable character, stand still in open flat ground, face a visible empty spot, close the WXL overlay if open, press **Ctrl+F8**. A separate Mario should appear roughly three yards in front of your WoW character. Allow a second for initialization. Use left stick, A, B, LT. Press **Ctrl+F9** to toggle local Metal Cap; press **Ctrl+F8** again to stop. Use the ordinary mouse camera to view him. This is local rendering, not playable character movement.
7. Test focus loss, walking out of range, resize, toggling, logout and map transition. If Mario does not appear, send the WarcraftXL startup/runtime log, any crash log, the Actions log and screenshot of what happened. The log should show `MarioWorldTest` loaded, spawn triangle count, attack hints (debug level) or specific errors. Do not send credentials or ROM in logs.

## Rollback

Close WoW. In the **test copy only**, remove `d3d9.dll`, `WarcraftXL.dll`, `MarioRuntime/`, and `Extensions/MarioWorldTest/` installed by this package. Keep the original MPQ and launcher. The original `Wow.exe`, server databases, characters and module files were not edited. Framework configuration/logs can be retained as diagnostics. If the test copy is disposable, simply delete it.

## Verification limits / next gate

Actual Linux libsm64 compilation and ROM-driven smoke tests passed; analog half/full deflection, jump, wall, punch-punch-kick, ground pound, cap flag, mesh/atlas, and correction verified. The new C++ terrain triangulator tests passed. Windows DLLs, upstream framework loader compatibility with this specific exe, true in-game draw, XInput hardware, and terrain raycasts are unverified. No new server build is required for this experiment. After real in-world render confirmation, replace native character visuals only when enrollment is confirmed, implement full collision and a server-validated movement/correction protocol, then route attack hints through normal Mario spell casts and add controller menu/interaction/camera handling. Never trust client attack hints as damage or bypass normal server movement checks.

## Source and licensing

The bridge remains GPL-2.0-or-later. The extension is GPL-3.0-or-later to match the framework. Upstream source commits and build instructions are above; dependency licenses remain in the upstream repositories and are copied in the build artifact. Use only your own lawfully obtained game assets and ROM, locally. This is an unofficial private-server interoperability experiment.
