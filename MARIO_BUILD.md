# ArchipelaWoW Mario test repack — build overlay

Baseline: standard `2026.11.22.16`, AzerothCore `7712427425dd893e18481826e4bbed56c31467a8`, MySQL 8.4.9, all seven existing modules pinned by `mario/baseline-release.json`. Mario source is the existing v0.4.0 package. The previously supplied AzerothCore source ZIP identifies commit `724db589bbc52d2ebfd778b1e6f7a8c697278f8a`, not the deployed revision; previous syntax tests therefore do not establish compatibility with the deployed revision.

## Build without installing a compiler

1. Fork https://github.com/r-o-b-o-t-o/archipelawow-repack (master branch). Keep the original packaging scripts and SQL folder. Disable the original `Repack` workflow in your fork to avoid unrelated scheduled releases.
2. Extract this overlay into the root of your fork, retaining hidden `.github/workflows/mario-repack.yml`, `mario/`, and `MARIO_BUILD.md`. Commit those files. You can upload the folders via the GitHub website; if the hidden workflow file is omitted, create `.github/workflows/mario-repack.yml` explicitly and paste its contents. Do not upload your ROM, WoW executable, database or passwords.
3. In your fork's Actions tab, enable workflows if prompted, select **Build Mario test repack**, and click **Run workflow**. The workflow is manual only and publishes an artifact, not a GitHub release. It checks out exact server and module commits from the baseline, configures a static Windows x64 build, and uses the repack's existing packaging script. The workflow depends on the fork's packaging script, the hosted runner environment, and upstream dependencies remaining available. Those steps are not tested on a Windows runner yet.
4. On success, download the `ArchipelaWoW-Mario-TEST` artifact from the completed run. It contains `ArchipelaWoW-Mario-TEST.zip` and SHA256.txt. If it fails, share the failed step log; do not install partial output.

## Do not install into your live launcher yet

This is an experimental server build, not a finished Mario client. It has no in-game libsm64 hooks, no native Mario model, and no working controller-driven WoW integration. The workflow builds the x64 server, not the x86 client DLL. It intentionally does not publish an official-style update or try to redirect the launcher. The manifest build name is `mario-test` to distinguish it from your standard installation; launcher recognition/updates are not verified. Do not overwrite the official release.json or use a launcher update on a test custom build.

Keep the original installation and data. The package includes fresh server and mysql binaries, not your database. Do not replace your mysql data, config, client assets, or existing server with the archive contents. First restore a consistent backup to an isolated test realm using separate ports, MySQL instance and config. The source folder includes module SQL that may be automatically applied at startup even with the feature disabled. Run `mario-support/mod-mario/tools/preflight_world.sql` on a copy and inspect custom DBC IDs. Follow `SERVER_DATA_SAFETY.md`, `README.md` and `GEAR.md` in the included module to generate matching Spell.dbc/Item.dbc and a separate client MPQ patch. Do not apply migration SQL twice. Keep Mario disabled until startup and data checks pass. Never copy a database directory from a running MySQL service. Rollback requires matching backups of databases, binaries, configs, DBCs and client patches, not only the original EXE.

## Status

The overlay is source-only; GitHub Actions has not run. No changes to the user's launcher, live database or GitHub account have been made. The source and pin manifest are bundled, and the workflow syntax is checked locally. Compatibility with the exact pinned core and all modules, successful Windows link and packaging, live migration and gameplay are still unverified. Upstream packaging design: https://github.com/r-o-b-o-t-o/archipelawow-repack (MIT). Mario module retains its included license.
