/*
 * mod-dungeon-master — dm_player_script.cpp
 * Player death handling: blocks spirit release, checks for wipe.
 */

#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "DungeonMasterMgr.h"
#include "DMConfig.h"

using namespace DungeonMaster;

class dm_player_script : public PlayerScript
{
public:
    dm_player_script() : PlayerScript("dm_player_script", {
        PLAYERHOOK_ON_PLAYER_KILLED_BY_CREATURE,
        PLAYERHOOK_ON_GIVE_EXP
    }) {}

    // Classless fork: the core also pays its normal kill XP for the creatures of a run, next to the
    // Dungeon Master's own award (DungeonMasterMgr::GiveKillXP). Unless Rewards.CoreKillXP is on, drop the
    // core's share inside a run, so DungeonMaster.Rewards.XP* settings decide the XP.
    void OnPlayerGiveXP(Player* player, uint32& amount, Unit* victim, uint8 xpSource) override
    {
        if (!sDMConfig->IsEnabled() || sDMConfig->GetCoreKillXP() || !player || !victim)
            return;

        if (xpSource != PlayerXPSource::XPSOURCE_KILL || !victim->IsCreature())
            return;

        Session* session = sDungeonMasterMgr->GetSessionByPlayer(player->GetGUID());
        if (!session || !session->IsActive() || player->GetMapId() != session->MapId)
            return;

        amount = 0;
    }

    void OnPlayerKilledByCreature(Creature* /*killer*/, Player* player) override
    {
        if (!sDMConfig->IsEnabled() || !player)
            return;

        Session* session = sDungeonMasterMgr->GetSessionByPlayer(player->GetGUID());
        if (!session || !session->IsActive())
            return;

        if (player->GetMapId() != session->MapId)
            return;

        sDungeonMasterMgr->HandlePlayerDeath(player, session);
    }
};

void AddSC_dm_player_script()
{
    new dm_player_script();
}
