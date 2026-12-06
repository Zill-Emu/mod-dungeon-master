/*
 * mod-dungeon-master — classless fork: expansion progression.
 *
 * With mod-classless-progression built into the same server, Dungeon Master only offers dungeons from
 * expansions that every player in the party has opened (Outland for TBC dungeons, Northrend for WotLK ones).
 * Without that module this does nothing.
 */

#ifndef DM_CLASSLESS_PROGRESSION_HOOK_H
#define DM_CLASSLESS_PROGRESSION_HOOK_H

#include "DMTypes.h"
#include "Group.h"
#include "Player.h"
#include <algorithm>
#include <vector>

#if __has_include("ClasslessProgression.h")
#include "ClasslessProgression.h"
#define DM_HAS_CLASSLESS_PROGRESSION 1
#endif

namespace DungeonMaster
{

// The player and the group members who are in the world
inline std::vector<Player*> ProgressionPartyOf(Player* player)
{
    std::vector<Player*> party;
    if (!player)
        return party;

    party.push_back(player);
    if (Group* group = player->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member != player && member->IsInWorld())
                    party.push_back(member);
    return party;
}

// Removes the dungeons some player of the party may not enter yet
inline void FilterDungeonsByProgression(std::vector<const DungeonInfo*>& dungeons, std::vector<Player*> const& party)
{
#ifdef DM_HAS_CLASSLESS_PROGRESSION
    dungeons.erase(std::remove_if(dungeons.begin(), dungeons.end(), [&party](DungeonInfo const* dungeon)
    {
        if (!dungeon)
            return true;
        for (Player* player : party)
            if (player && !sClasslessProgression->CanEnterDungeon(player, dungeon->MapId))
                return true;
        return false;
    }), dungeons.end());
#else
    (void)dungeons;
    (void)party;
#endif
}

} // namespace DungeonMaster

#endif
