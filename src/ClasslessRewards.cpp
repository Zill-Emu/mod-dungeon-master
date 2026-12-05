/*
 * mod-dungeon-master — ClasslessRewards.cpp
 * Classless realm rewards. See ClasslessRewards.h.
 *
 * Part of the classless fork of mod-dungeon-master (original by trauntrow).
 * AGPL v3, like the rest of this module.
 *
 * mod-classless-wildcard is optional: built without it (no ClasslessMgr.h on
 * the include path), every function here reports "not active" and Dungeon
 * Master hands out its normal rewards. PrimeItemCache works either way.
 */

#include "ClasslessRewards.h"
#include "DMConfig.h"
#include "Chat.h"
#include "DatabaseEnv.h"
#include "Item.h"
#include "Log.h"
#include "Mail.h"
#include "ObjectMgr.h"
#include "Opcodes.h"
#include "Player.h"
#include "Random.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>
#include <cstdio>

#if __has_include("ClasslessMgr.h")
#include "ClasslessMgr.h"
#define DM_HAS_CLASSLESS 1
#else
#define DM_HAS_CLASSLESS 0
#endif

namespace DungeonMaster
{

void PrimeItemCache(Player* player, uint32 itemEntry)
{
    if (!player || !itemEntry)
        return;
    WorldSession* session = player->GetSession();
    if (!session || !sObjectMgr->GetItemTemplate(itemEntry))
        return;

    // The same answer the client gets when it asks about an item itself,
    // sent before it has to ask.
    WorldPacket query(CMSG_ITEM_QUERY_SINGLE, 4);
    query << uint32(itemEntry);
    session->HandleItemQuerySingleOpcode(query);
}

namespace ClasslessRewards
{
namespace
{
    struct PoolItem
    {
        uint32 entry = 0;
        uint8  reqLevel = 0;
        uint8  quality = 0;
    };

    constexpr uint8  HEIRLOOM_QUALITY = 7;
    // How far below a level a piece may sit and still be "for" that level:
    // the classless gear comes in bands about ten levels apart.
    constexpr uint8  LEVEL_WINDOW = 10;
    // dm_classless_quality_versions.sql: a version's entry is the original's
    // + VERSION_STEP * (quality - 1), so all versions sit in
    // [RangeMin + VERSION_STEP, RangeMax + 3 * VERSION_STEP].
    constexpr uint32 VERSION_STEP = 10000;

    std::vector<PoolItem> g_gear;        // Quality 2-4, originals and versions
    std::vector<PoolItem> g_heirlooms;   // Quality 7

    // Items at or below `level`, no more than one band beneath it. Falls back
    // to the highest band the level clears, then to the lowest band there is.
    // `quality` 0 = any; otherwise only that quality, unless the chosen band
    // has none of it, in which case any quality of that band.
    uint32 PickForLevel(std::vector<PoolItem> const& pool, uint8 level, uint8 quality = 0)
    {
        if (pool.empty())
            return 0;

        std::vector<PoolItem const*> band;
        for (PoolItem const& it : pool)
            if (it.reqLevel <= level && it.reqLevel + LEVEL_WINDOW > level)
                band.push_back(&it);

        if (band.empty())
        {
            uint8 best = 0;
            bool any = false;
            for (PoolItem const& it : pool)
                if (it.reqLevel <= level && (!any || it.reqLevel > best))
                {
                    best = it.reqLevel;
                    any = true;
                }
            if (!any)
            {
                best = pool.front().reqLevel;
                for (PoolItem const& it : pool)
                    best = std::min(best, it.reqLevel);
            }
            for (PoolItem const& it : pool)
                if (it.reqLevel == best)
                    band.push_back(&it);
        }

        std::vector<uint32> eligible;
        if (quality)
            for (PoolItem const* it : band)
                if (it->quality == quality)
                    eligible.push_back(it->entry);
        if (eligible.empty())
            for (PoolItem const* it : band)
                eligible.push_back(it->entry);

        if (eligible.empty())
            return 0;
        return eligible[urand(0, uint32(eligible.size() - 1))];
    }

    void Say(Player* player, std::string const& text)
    {
        if (player && player->GetSession())
            ChatHandler(player->GetSession()).SendSysMessage(text);
    }

    std::string ItemName(uint32 entry)
    {
        if (ItemTemplate const* t = sObjectMgr->GetItemTemplate(entry))
            return t->Name1;
        return "item " + std::to_string(entry);
    }

    // Into the bags, or by mail when they are full. The client is told what
    // the item is first.
    bool GiveItem(Player* player, uint32 entry, uint32 count, char const* what)
    {
        if (!player || !entry || !count || !sObjectMgr->GetItemTemplate(entry))
            return false;

        PrimeItemCache(player, entry);
        std::string const name = ItemName(entry);
        std::string const amount = count > 1 ? " x" + std::to_string(count) : std::string();

        ItemPosCountVec dest;
        if (player->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, entry, count) == EQUIP_ERR_OK)
        {
            if (Item* item = player->StoreNewItem(dest, entry, true))
            {
                player->SendNewItem(item, count, true, false);
                Say(player, "|cFFFFD700[Dungeon Master]|r " + std::string(what) + ": |cFFFFFFFF" + name + "|r" + amount);
                return true;
            }
        }

        Item* mailItem = Item::CreateItem(entry, count, player);
        if (!mailItem)
        {
            LOG_ERROR("module", "DungeonMaster: Classless: could not create item {} for {}", entry, player->GetName());
            return false;
        }
        CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
        MailDraft("Dungeon Master Reward", "Your bags were full. Here is your reward!")
            .AddItem(mailItem)
            .SendMailTo(trans,
                MailReceiver(player, player->GetGUID().GetCounter()),
                MailSender(MAIL_NORMAL, 0, MAIL_STATIONERY_GM));
        CharacterDatabase.CommitTransaction(trans);
        Say(player, "|cFFFFD700[Dungeon Master]|r " + std::string(what) + " (bags full, mailed): |cFFFFFFFF" + name + "|r" + amount);
        return true;
    }

    // A classless heirloom the Hero does not own yet (bags and bank).
    // False when they own every one.
    bool GiveHeirloom(Player* player, char const* what)
    {
        std::vector<uint32> missing;
        for (PoolItem const& it : g_heirlooms)
            if (!player->HasItemCount(it.entry, 1, true))
                missing.push_back(it.entry);
        if (missing.empty())
            return false;
        uint32 const entry = missing[urand(0, uint32(missing.size() - 1))];
        LOG_INFO("module", "DungeonMaster: Classless: heirloom {} for {} ({})", entry, player->GetName(), what);
        return GiveItem(player, entry, 1, what);
    }

#if DM_HAS_CLASSLESS
    bool IsWildcard(Player* player)
    {
        return sClasslessMgr->IsWildcard(player);
    }

    uint32 ScrollItemId()
    {
        return sClasslessMgr->cfg.wcScrollItemId;
    }
#else
    bool IsWildcard(Player*) { return false; }
    uint32 ScrollItemId() { return 0; }
#endif
}

void Load()
{
    g_gear.clear();
    g_heirlooms.clear();

#if DM_HAS_CLASSLESS
    uint32 const lo = sDMConfig->GetClasslessRangeMin();
    uint32 const hi = sDMConfig->GetClasslessRangeMax();
    QueryResult result = WorldDatabase.Query(
        "SELECT entry, RequiredLevel, Quality FROM item_template "
        "WHERE (entry BETWEEN {} AND {} OR entry BETWEEN {} AND {}) AND class IN (2, 4)",
        lo, hi, lo + VERSION_STEP, hi + 3 * VERSION_STEP);
    if (result)
    {
        do
        {
            Field* f = result->Fetch();
            PoolItem it;
            it.entry = f[0].Get<uint32>();
            it.reqLevel = uint8(std::min<uint32>(f[1].Get<uint32>(), 80));
            it.quality = uint8(f[2].Get<uint32>());
            if (it.quality == HEIRLOOM_QUALITY)
                g_heirlooms.push_back(it);
            else if (it.quality >= 2 && it.quality <= 4)
                g_gear.push_back(it);
        } while (result->NextRow());
    }

    LOG_INFO("module", "DungeonMaster: Classless rewards {} -- {} gear pieces in all qualities, {} heirlooms (items {}-{} and their quality versions)",
        sDMConfig->IsClasslessEnabled() ? "enabled" : "disabled in config", g_gear.size(), g_heirlooms.size(), lo, hi);
#else
    LOG_INFO("module", "DungeonMaster: mod-classless-wildcard not found, normal rewards for everyone");
#endif
}

bool IsActive()
{
#if DM_HAS_CLASSLESS
    return sDMConfig->IsClasslessEnabled() && sClasslessMgr->cfg.enabled && !g_gear.empty();
#else
    return false;
#endif
}

bool IsHero(Player* player)
{
#if DM_HAS_CLASSLESS
    return player && IsActive() && !sClasslessMgr->IsExempt(player);
#else
    (void)player;
    return false;
#endif
}

uint32 PickGear(uint8 level, uint8 quality)
{
    return PickForLevel(g_gear, level, std::clamp<uint8>(quality, 2, 4));
}

void GiveGearReward(Player* player, uint8 level, uint8 quality)
{
    if (!player)
        return;

    uint32 const entry = PickGear(level, quality);
    if (!entry)
    {
        LOG_ERROR("module", "DungeonMaster: Classless: no gear piece for {} (level {})", player->GetName(), level);
        Say(player, "|cFFFF0000[Dungeon Master]|r No classless gear found for your level. Gold only.");
        return;
    }

    LOG_INFO("module", "DungeonMaster: Classless: giving {} to {} (level {}, quality {})",
        entry, player->GetName(), level, quality);
    GiveItem(player, entry, 1, "You received");
}

void OnRunCleared(Player* player, uint8 level, float rewardMultiplier, uint32 roguelikeFloor)
{
    if (!IsHero(player))
        return;

    uint32 const every = sDMConfig->GetClasslessMilestoneEvery();
    bool const milestone = roguelikeFloor && every && (roguelikeFloor % every) == 0;

    if (!roguelikeFloor)
    {
        // A normal run: the heirloom chance grows with the difficulty tier.
        float const chance = std::min(100.0f,
            sDMConfig->GetClasslessHeirloomChance() * std::max(1.0f, rewardMultiplier));
        if (roll_chance_f(chance))
            GiveHeirloom(player, "Heirloom");
    }
    else if (milestone)
    {
        char buf[128];
        snprintf(buf, sizeof(buf), "Floor %u milestone", roguelikeFloor);
        if (!GiveHeirloom(player, buf))
        {
            // Every heirloom already owned: gold instead, 1 gold per level.
            uint32 const gold = uint32(level) * 10000;
            player->ModifyMoney(gold);
            snprintf(buf, sizeof(buf),
                "|cFFFFD700[Dungeon Master]|r Floor %u milestone: you own every heirloom, %u gold instead.",
                roguelikeFloor, gold / 10000);
            Say(player, buf);
        }
    }

    // Reroll Scrolls for Wildcard Heroes: every normal clear, and every
    // roguelike milestone (one per floor would be far too many).
    uint32 const scrolls = sDMConfig->GetClasslessScrollsPerClear();
    if (scrolls && (!roguelikeFloor || milestone) && IsWildcard(player))
        GiveItem(player, ScrollItemId(), scrolls, "Reroll Scrolls");
}

std::vector<std::string> StatusLines()
{
    std::vector<std::string> lines;
#if DM_HAS_CLASSLESS
    char buf[160];
    snprintf(buf, sizeof(buf), "Classless rewards: %s (config %s, classless module %s)",
        IsActive() ? "ACTIVE" : "inactive",
        sDMConfig->IsClasslessEnabled() ? "on" : "off",
        sClasslessMgr->cfg.enabled ? "on" : "off");
    lines.emplace_back(buf);

    static uint32 const bands[][2] = { { 1, 20 }, { 21, 40 }, { 41, 60 }, { 61, 80 } };
    for (auto const& band : bands)
    {
        uint32 count[5] = { 0, 0, 0, 0, 0 };
        for (PoolItem const& it : g_gear)
            if (it.reqLevel >= band[0] && it.reqLevel <= band[1] && it.quality <= 4)
                ++count[it.quality];
        snprintf(buf, sizeof(buf), "  Levels %u-%u: %u green, %u blue, %u epic",
            band[0], band[1], count[2], count[3], count[4]);
        lines.emplace_back(buf);
    }
    snprintf(buf, sizeof(buf), "  Heirlooms: %u", uint32(g_heirlooms.size()));
    lines.emplace_back(buf);
    snprintf(buf, sizeof(buf), "  Heirloom chance %.1f%% (x tier), scrolls %u, milestone every %u floors",
        sDMConfig->GetClasslessHeirloomChance(),
        sDMConfig->GetClasslessScrollsPerClear(), sDMConfig->GetClasslessMilestoneEvery());
    lines.emplace_back(buf);
#else
    lines.emplace_back("Classless rewards: mod-classless-wildcard is not built into this server.");
#endif
    return lines;
}

} // namespace ClasslessRewards
} // namespace DungeonMaster
