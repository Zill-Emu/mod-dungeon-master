# mod-dungeon-master: classless fork

This branch (`classless`) of Zill-Emu/mod-dungeon-master adapts
[trauntrow/mod-dungeon-master](https://github.com/trauntrow/mod-dungeon-master)
for a realm running [mod-classless-wildcard](https://github.com/DustinHendrickson/mod-classless-wildcard).
All credit for Dungeon Master itself goes to its author; licence unchanged (AGPL-3.0).
Branch `main` stays equal to upstream.

## What changes

Only when mod-classless-wildcard is built into the same server and
`DungeonMaster.Classless.Enable = 1`. Otherwise this is upstream Dungeon Master.

For Heroes (every character except accounts the classless module exempts, such as
playerbots' `rndbot` accounts):

- **Gear rewards are classless items.** Run-clear rewards, the roguelike end-of-run
  rewards and creature equipment drops (bosses, rares, elites, trash) come from the
  classless item pool for the run's level, any armour type, in the quality Dungeon
  Master rolled.
- **Every classless piece in green, blue and epic.** The classless module ships one
  quality per level band (1-20 green, 21-60 blue, 61-80 epic).
  `data/sql/db-world/dm_classless_quality_versions.sql` copies each weapon and armour
  piece into the two qualities it lacks: stats, armour, resistances, block, weapon
  damage, item level and prices scaled to green 1.00 / blue 1.25 / epic 1.50; same
  name, model and required level; disenchanting like a stock item of that quality.
  Entries: original + 10000 (green) / 20000 (blue) / 30000 (epic), i.e.
  1000200-1020999 for originals 990200-990999. Only Dungeon Master hands these out;
  the classless vendor and world drops keep the originals. The file is applied by the
  DB updater; after the classless module changes its items, force a rebuild with
  `DELETE FROM updates WHERE name = 'dm_classless_quality_versions.sql';` (world
  database) and a restart.
- **Client: install with `tools/install_client.py`.** The 3.3.5 client draws an item's
  icon from its own `Item.dbc`, which only the classless client installer writes (from
  its `items_manifest.json`). Without the versions in it they show a "?". Instead of
  the classless `install.sh`, every player runs (WoW closed):
  `python3 modules/mod-dungeon-master/tools/install_client.py "/path/to/WoW"`.
  It runs the classless installer unchanged from a temporary copy whose item list also
  holds the versions; nothing in mod-classless-wildcard is edited. Options (e.g.
  `--uninstall`) are passed on. Re-run it whenever you would re-run the classless
  installer.
- **Heirlooms.** Each normal run cleared has a `HeirloomChance` (x the difficulty
  tier's RewardMult) of a classless heirloom the Hero does not own yet.
- **Reroll Scrolls.** Wildcard Heroes get `ScrollsPerClear` Reroll Scrolls per normal
  run cleared.
- **Roguelike milestones.** Every `MilestoneEvery` floors: a guaranteed heirloom the
  Hero does not own yet (1 gold per level if they own all of them), plus the Reroll
  Scrolls for Wildcard Heroes.

Gold, XP and junk/consumable loot are unchanged. Exempt accounts get upstream rewards.

For everyone:

- **No "Retrieving item information".** Before any reward or loot item arrives, the
  server sends the client the item's details, so it shows at once instead of after a
  relog.
- **No cooldown between runs** by default (`DungeonMaster.Cooldown.Minutes = 0`;
  upstream uses 5).
- **Creature size cap.** No creature in a run except the boss (trash, elites, rares
  and their summons) is drawn more than `DungeonMaster.Scaling.MaxSizeVsPlayer` (1.5)
  times the height of a human male (`Scaling.SizeReferenceDisplay` 49), compared by
  the client's model collision height (`CreatureModelData.dbc`; bounding radius only
  for models without one). Only ever shrinks, never below `Scaling.MinCappedScale`
  (0.6); 0 switches it off.

- **Expansion progression.** With mod-classless-progression in the same server, only dungeons from
  expansions the whole party has opened are offered (menu, random pick, roguelike floors). Without it,
  nothing changes (`src/ClasslessProgressionHook.h`).

## Settings

`DungeonMaster.Classless.*` in `mod_dungeon_master.conf` (descriptions in the `.dist`):
`Enable`, `RangeMin`, `RangeMax` (read at startup; the quality versions are found
from them), `HeirloomChance`, `ScrollsPerClear`, `MilestoneEvery`. When updating from an
older config, copy the new lines into the live `.conf`; editing only the `.dist`
does nothing.

## Commands (GM)

- `.dm classless`: whether classless rewards are active, pool sizes by level band and
  quality, heirloom count, current settings.
- `.dm classlesstest [level] [quality]`: give yourself (or the selected player) one
  classless completion reward for that level (default: their level) and quality
  (2 green, 3 blue, 4 epic; default 2).

## Files changed from upstream

- New: `src/ClasslessRewards.h`, `src/ClasslessRewards.cpp`,
  `data/sql/db-world/dm_classless_quality_versions.sql`, `tools/install_client.py`,
  `README-CLASSLESS.md`.
- `src/DungeonMasterMgr.cpp`: hooks in `LoadFromDB`, `DistributeRewards`,
  `GiveItemReward`, `MailItemReward`, `FillCreatureLoot` (each marked "classless fork").
- `src/DMConfig.h`, `src/DMConfig.cpp`: the `Classless.*` settings and
  `Scaling.MaxSizeVsPlayer` / `Scaling.SizeReferenceDisplay` / `Scaling.MinCappedScale`.
- `src/DungeonMasterMgr.cpp` also: `CapCreatureSize()` after trash/elite, rare and
  summon scaling.
- `src/scripts/dm_command_script.cpp`: the two commands.
- New `src/ClasslessProgressionHook.h`, used in `src/scripts/npc_dungeon_master.cpp` (dungeon menu, random
  dungeon) and `src/RoguelikeMgr.cpp` (`SelectRandomDungeon`).
- `conf/mod_dungeon_master.conf.dist`: the `Classless.*` section, cooldown default 0.

## Merging upstream fixes

```
git fetch upstream
git switch classless
git merge upstream/main
```
Conflicts, if any, will be in the functions listed above.
