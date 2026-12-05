/*
 * mod-dungeon-master — ClasslessRewards.h
 * Classless realm rewards: when mod-classless-wildcard is built into the same
 * server, Heroes are rewarded with that module's own gear, heirlooms and
 * Reroll Scrolls instead of Dungeon Master's normal gear.
 *
 * Part of the classless fork of mod-dungeon-master (original by trauntrow).
 * AGPL v3, like the rest of this module.
 */

#ifndef DM_CLASSLESS_REWARDS_H
#define DM_CLASSLESS_REWARDS_H

#include "Define.h"
#include <string>
#include <vector>

class Player;

namespace DungeonMaster
{

// Send the client an item's details (name, stats, icon) before the item
// itself arrives, so bags, loot and mail show it at once instead of
// "Retrieving item information" until a relog. Safe for any item and any
// player; does nothing without a session.
void PrimeItemCache(Player* player, uint32 itemEntry);

namespace ClasslessRewards
{
    // Read the classless item pool from item_template. Called with the rest
    // of Dungeon Master's data at startup.
    void Load();

    // Built with mod-classless-wildcard, switched on in the config, and the
    // pool is not empty.
    bool IsActive();

    // A Hero: not an exempt (bot/system) account of the classless module.
    // False whenever the classless rewards are not active.
    bool IsHero(Player* player);

    // A classless gear piece for this level and quality (2 green, 3 blue,
    // 4 epic): from the newest band at or below the level (within 10 levels),
    // any armour type. Every piece exists in all three qualities (the
    // originals plus dm_classless_quality_versions.sql); if a quality is
    // missing, any quality of that band is used. 0 if the pool is empty.
    uint32 PickGear(uint8 level, uint8 quality);

    // Completion reward for a Hero, in place of Dungeon Master's own pick:
    // a classless piece of the quality Dungeon Master rolled.
    void GiveGearReward(Player* player, uint8 level, uint8 quality);

    // Extras after a run clear (normal runs and every roguelike floor).
    // `rewardMultiplier` is the difficulty tier's RewardMultiplier;
    // `roguelikeFloor` is the floor just cleared, 0 for a normal run.
    void OnRunCleared(Player* player, uint8 level, float rewardMultiplier, uint32 roguelikeFloor);

    // For `.dm classless`: pool sizes by level band and quality.
    std::vector<std::string> StatusLines();
}

} // namespace DungeonMaster

#endif // DM_CLASSLESS_REWARDS_H
