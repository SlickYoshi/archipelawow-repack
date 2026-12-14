# Mario player-model v0.6.1 — camera-framing test

This is a client-only update based on the installed and working v0.6.0 player anchor. It retains WoW collision/movement/combat and the 0.65 model scale. No server, database or DBC changes. It is not a full SM64 movement implementation or a native M2 asset replacement.

## Changes
- Optional camera centering, enabled by default: a pinned WarcraftXL `Camera.BuildMatrices` hook keeps the native orbit eye and zoom but aims the camera at player position + 1 yard vertically. It runs only for the local live player in Mario form, on the owning thread with a fresh sample. Near/first-person, invalid, distant or non-player-looking cameras pass through unchanged. The previous camera is restored automatically when the form ends; the hook never writes camera coordinates directly.
- The renderer checks the actual mesh triangles against the supplied world/view/projection clip volume. A fully outside mesh returns S_FALSE and releases native-body suppression. This does not prove that an in-frustum mesh is visible through terrain or depth testing.
- Five-second camera diagnostics log foot and chest normalized device coordinates and the viewport. New callback logs distinguish a registered seam from one actually invoked.
- F9 panel has Toggle Mario camera framing, Toggle original model suppression, and Toggle Mario form / retry (Ctrl+F8).

## Install
Upload the entire `mario-client` folder to the root of your existing repository, replacing matching files. Replace `.github/workflows/mario-player-model.yml` with the included version. Run **Build Mario player model v0.6.1** and download **Mario-PlayerModel-v0.6.1**. The workflow checks five source hashes and the artifact carries BuildInfo.json. Close WoW. On your test client use `powershell -NoProfile -File .\INSTALL-PLAYER-MODEL.ps1 -Client 'C:\Path\To\WoW-Test' -ConfirmTestCopy` from the extracted artifact, or manually back up and replace BOTH `Extensions\MarioWorldTest\MarioWorldTest.dll` and `MarioRuntime\libmario_client_host.dll`. Keep the existing framework, bridge, ROM and all other files. The installer checks the executable, ROM and DLL manifest and backs up the overwritten files.

## Test
Equip Mario Fists. Verify `v0.6.1 PLAYER MODEL loaded`, extension v601, and `Renderer build=601 (expected 601)` in Logs/wxl-core.log. Check `Camera build callback` and `Camera aim centered`. Rotate the camera, zoom in/out, walk/run and jump; compare with camera framing OFF using F9. Try a level outdoor location first and then a dungeon. Remove the weapon or use Ctrl+F8 to restore normal player. If original model and Mario overlap or the model is invisible, turn off native model suppression in F9, or Ctrl+F8. Share the new log and a short recording of the same session. Expected behavior is a fully framed Mario aligned to the character, not a second roaming model.

## Verification and limitations
Local C++ player anchor, camera aim orbit sweep, invalid/near/distant camera checks, clip-volume and projection tests passed. CTest mock bridge, preview and controller contracts 3/3 passed. The Windows DLLs have not been compiled or run here. The camera hook's runtime invocation and whether it solves the observed framing problem are unverified. The native camera target guard is conservative; some views may be left unmodified. Ground clipping, lighting, scale and accurate jump/combat animation synchronization are still provisional. No changes to existing server gameplay, talents or heirlooms. No ROM, game executable or compiled Windows DLL included.
