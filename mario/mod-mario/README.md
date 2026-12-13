# Update v0.4.0 — native client host SDK

See [CLIENT_INTEGRATION.md](CLIENT_INTEGRATION.md) for XInput, real native simulation tests, the unverified D3D9 adapter and Windows build instructions. **Not yet a playable WoW patch**; no actual client hooks, movement packets or combat synchronization. See [SERVER_DATA_SAFETY.md](SERVER_DATA_SAFETY.md) before starting a rebuilt server. Server source and migrations are unchanged from v0.3.0.

# Update v0.3.0 — trainer-managed heirlooms

See [GEAR.md](GEAR.md) for new equipment, installation and test requirements. Adds 4,032 generated item records and an Item.dbc builder, persistent specialization focus and five endgame gear ranks. The new feature is disabled by default. The exact supplied core headers passed a C++ syntax check; full worldserver linking and live tests remain pending. Native client/XInput integration status is unchanged.

# Update v0.2.2 — native libsm64 verified

The real native library and bridge were compiled and smoke-tested on Linux x86-64 with the provided geometry and US ROM. Start with `client/libsm64_bridge/README.md` and `TEST_RESULTS_0.2.2.txt` for the current state and one-command local native build. This does not install a playable Warcraft client modification. Older notes below describe earlier milestones; server module compilation remains unverified.

# mod-mario — v0.2.0 (native bridge milestone)

New: see [libsm64 bridge setup and limitations](client/libsm64_bridge/README.md). The original server prototype below is unchanged. The bridge is an independent CMake project; build it separately from worldserver, and do not install its mock library. No client hooks or playable WoW movement are included yet.

# mod-mario — v0.1.0 experimental combat prototype

AzerothCore / Wrath of the Lich King 3.3.5a (client build 12340). Adds a server-side Mario progression overlay and custom spells. This is **source code**, not a compiled worldserver or a completed native class. No Nintendo or Blizzard game assets are distributed. The player uses a disposable ordinary WoW character for this test. libsm64 rendering, physical movement, authentic animations, new race/class selection and classless integration are separate future client/core work.

## What is in this version

- 56 ranked talents across three 11-tier trees, with one point per level from 10, maximum 71 at level 80; each capstone can be reached with exactly 51 points. Requires 5 points in earlier tiers per tier and specific prerequisite ranks.
- NPC gossip trainer for enrollment, talent purchases, viewing talent descriptions, and resetting. Builds persist by character GUID in `mod_mario_build`; allocation validated server-side. Normal class talent purchases blocked while Mario enrollment is active, but existing native spells/talents, auto-attacks and gear remain. This is not balanced for mixed builds or PvP. Use a fresh disposable character (e.g. Warrior without native talent investments), not an existing main.
- Punch, Kick, Fire Flower and Metal Cap are learned at enrollment. Ice Flower, Taunt, Spell Reflect, Frog Suit and Hammer Bros. Suit with Hammer Toss are talent unlocks. All damage formulas and stats are provisional; no mana/rage/energy costs for this prototype.
- Standard WoW spellbook/action bar spells via generated custom Spell.dbc (60 new records). Original WoW visuals/icons reused as placeholders. Server uses native spell targeting, cooldown, armor/mitigation, threat, taunt and reflection infrastructure with custom scripts. The DBC generator refuses duplicate custom IDs. It generates a new file, never writes to the source folder.

## Trees and tuning

**Brawler (physical DPS):** Punch and Kick deal physical damage, with attack-power scaling and ranked damage talents. Quick Hands steps the requested individual/shared global recovery through 1500, 1300, 1150, 1000, 850 and 700 ms. The 51-point Super Mario Combo capstone targets 350 ms. The per-hit coefficient is reduced at faster stages to limit runaway DPS. Native engine GCD limits, server tick and client spell queuing may prevent achieving the target; measure on the actual server. This does not implement SM64's actual attack frames or automatic punch-punch-kick combo sequence yet. Spell variants have separate IDs; re-drag the spell after a cooldown talent upgrade/reset. It is intentional that a native action button does not automatically switch to the new ID in this prototype.

**Metal Cap (tank):** Base active Metal Cap: +50% armor and 20% damage reduction, 15 seconds, 60-second cooldown. Talents add passive armor, stamina, dodge and threat, and can improve the cap to +80% armor, 35% base damage reduction and a 45-second cooldown, with a further magic damage reduction from late tiers. Effects are handled by the native aura system, so exact effective mitigation depends on stacking and core behavior. Taunt unlocks at tier 3. Spell Reflect unlocks at tier 7 (30 points in earlier tiers). It targets one reflectable hostile spell over 5 seconds, 30-second base cooldown. Late talents reduce cooldown by up to 15 seconds and enhance magical defenses. Mirror Metal (51-point capstone) targets up to three reflected spells in the same window. It does not bypass unreflectable boss mechanics. Native proc consumption and exact aura stacking must be verified in-game.

**Power-Ups (ranged DPS):** Fire Flower launches fire damage, Ice Flower deals frost damage and a 40% slow for 6 seconds, Hammer Bros. Suit enables physical Hammer Toss for 60 seconds, Frog Suit provides underwater breathing and +50% swim speed for 60 seconds (+75% with Aquatic Acrobat). Metal Cap, Hammer Suit and Frog Suit are mutually exclusive. Fire and Ice are direct attack spells rather than actual outfit transformations in this version. The 51-point Power-Up Master capstone adds 15% damage to fire, ice and hammer attacks. Frog jumping physics, bounce projectiles, hammer arcs, and costumes are deferred to the client integration.

The complete talent catalogue is in `src/MarioTalents.h` and `TALENTS.md`. Talent rows are zero-based stable IDs; never reorder deployed definitions without a migration. All values are untested balance starting points.

## Install on an isolated test realm

1. Back up all three databases, your server DBC directory, client patches and character files. Use a test realm. This prototype targets recent AzerothCore master APIs (not a specific verified commit). Older forks may require adaptations, notably PlayerScript hook names and `removeSpell` signature. Do not run on production.
2. Extract the archive so the folder is exactly `azerothcore-wotlk/modules/mod-mario/`. Run CMake configure again and rebuild `worldserver` using your normal AzerothCore toolchain. Loader: `Addmod_marioScripts`. No custom core patch is required by design for this stage.
3. Reserve spell IDs 90000–90131 (sparse) and NPC entry 900100. Inspect any existing custom modules/DBC and run the read-only checks in `tools/preflight_world.sql` against the world DB before installing. Resolve any conflicts before continuing. Never overwrite another module's IDs. A fresh install should return no conflicts. SQL defaults and model table assume recent AzerothCore.
4. Use matching 3.3.5a DBCs from your own client/server data extraction. Use the same source DBC set for both client and server so IDs/records agree. The input folder must contain `Spell.dbc`, `SpellRange.dbc`, `SpellDuration.dbc`. From the module folder (Windows PowerShell example):

   ```powershell
   py -3 tools/build_spell_dbc.py --source "C:\AzerothCore\data\dbc" --out "C:\MarioBuild\dbc"
   ```

   Copy the generated `Spell.dbc` into your worldserver's `DataDir/dbc/Spell.dbc` (backup first). In an MPQ editor, build a new highest-priority, unused client patch archive (e.g. `Data/patch-M.MPQ` if supported by your client) containing the generated file at **DBFilesClient\Spell.dbc**. Use the matching modified client to connect. The tool does not create an MPQ, and no real Blizzard DBC files are included. If your source is localized, original rows are preserved; the new spell text is English. If a required duration/visual is missing or a conflicting ID exists, generation fails rather than guessing. Real-file compatibility is unverified. Use the actual input data when reporting generator errors.
5. Apply `data/sql/db-characters/2026_12_12_00_mario.sql` to your character database and `data/sql/db-world/2026_12_12_00_mario.sql` to your world database unless your AzerothCore module updater already applies them. Do not apply over collisions. Ensure startup reports no missing spell IDs, invalid aura script bindings, proc errors, or NPC template errors. Do not enable the module if validation fails. SQL scripts are additive except for refreshing this module's named script bindings and proc hit masks.
6. Copy the installed `mod_mario.conf.dist` to `mod_mario.conf` in your modules config folder if your installation does not do this automatically. Set `Mario.Enable = 1` and initially leave `Mario.PublicEnrollment = 0`. Restart the worldserver. Administrator enrollment only by default; public enrollment can be explicitly enabled for a test realm.
7. Log in with a GM account on a test character, stand on clear ground and use `.npc add 900100` to spawn the Mushroom Kingdom Trainer. NPC location is intentionally not fixed. Interact with the trainer and choose enrollment. The gossip menu lists each tree and ranks, and clicking a legal talent buys one rank. Descriptions are printed to system chat. Points are calculated from character level. Drag Mario spells from the spellbook to the action bar. At level 80, use `.levelup` or your normal GM tools on a fresh test character if needed.
8. To reset, use the trainer. Reset/purchase is restricted to out of combat, alive, with no active Mario form or Mario cooldown to avoid rank-swap cooldown bypass. To fully unenroll a test character, log it out, delete only its row from `mod_mario_build`, and remove its custom spells/auras before reconnecting (or delete the disposable character). On deleting a character, clean up orphan rows manually. If downgrading a character's level invalidates the build, the module suspends it; restore the original level or have an administrator reset the stored ranks to 56 zeroes while logged out. Do not remove the module/DBC until custom spells and aura rows are removed from test characters. Disable with `Mario.Enable=0`, restart, log enrolled characters in once with custom DBC still installed so the module can remove its spells/auras, then back up before uninstalling.

## Tests and known limitations

Run standalone tests from this directory (Linux/macOS with g++):

```sh
g++ -std=c++17 -Wall -Wextra -pedantic -Isrc tests/talent_test.cpp -o /tmp/mario-test && /tmp/mario-test
python3 tests/test_dbc.py
```

These passed during package creation: point budget, talent ranks and prerequisites, exact 51-point access for all three trees, spell variant selection, serialization and synthetic WDBC output/collision refusal. Full AzerothCore compilation and runtime testing **not performed** because no source checkout, world DB, or real client DBCs were supplied and network access from the build container was unavailable. The module's actual server API compatibility, native spell cooldown limits, damage formulas, reflection proc charges, threat and aura stacking are unverified. See `TEST_PLAN.md` for first integration test steps. No libsm64 binary or client injection code is provided; native Mario physics are not yet present.

Reference docs: https://www.azerothcore.org/wiki/create-a-module ; https://www.azerothcore.org/wiki/spell ; https://www.azerothcore.org/wiki/spell_script_names ; https://www.azerothcore.org/wiki/spell_proc ; https://www.azerothcore.org/wiki/hooks-script-reference . libsm64 reference: https://github.com/libsm64/libsm64 .

License: GPL-2.0-or-later for original module source and tools; no rights to third-party game assets are granted.
