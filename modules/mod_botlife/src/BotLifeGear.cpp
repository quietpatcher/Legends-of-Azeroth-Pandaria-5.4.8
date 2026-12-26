/*
 * This file is part of BotLife, a module for the Legends of Azeroth Pandaria Project (LoA-Pandaria-Playerbots by
 * 1LineAtaTime). It builds on the playerbots module, which comes from AzerothCore mod-playerbots.
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * BotLife: armor from a vendor for empty and poor slots, and the ghost that gets stuck on its way back to the corpse.
 */

#include "BotLife.h"
#include "BotLifeCompat.h"
#include "DBCStores.h"
#include "DatabaseEnv.h"
#include "Item.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RandomItemManager.h"
#include "ReputationMgr.h"
#include "Timer.h"
#include <algorithm>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace
{
    int32 GearValue(ItemTemplate const* proto)
    {
        static int32 const qualityBonus[] = { -40, -20, 0, 24, 48, 60, 60, 0 };
        if (proto->Quality == ITEM_QUALITY_HEIRLOOM)
            return 1000000;   // scales with the level
        return int32(proto->ItemLevel) * 4 + qualityBonus[std::min<uint32>(proto->Quality, 7)];
    }

    // armor a vendor in the world sells for plain gold (no tokens, reputation, skill or limited stock), by inventory type,
    // with the factions of its vendors
    struct VendorArmor { ItemTemplate const* proto; std::vector<FactionTemplateEntry const*> sellers; };
    std::once_flag s_vendorArmorOnce;
    std::unordered_map<uint32, std::vector<VendorArmor>> s_vendorArmor;

    // the same rule as Player::GetNPCIfCanInteractWith: not hostile and not unfriendly
    bool CanBuyFrom(Player* bot, std::vector<FactionTemplateEntry const*> const& sellers)
    {
        FactionTemplateEntry const* own = bot->GetFactionTemplateEntry();
        return std::any_of(sellers.begin(), sellers.end(), [&](FactionTemplateEntry const* seller)
        {
            FactionEntry const* faction = seller->faction ? sFactionStore.LookupEntry(seller->faction) : nullptr;
            if (faction && faction->reputationListID >= 0)
                return bot->GetReputationMgr().GetRank(faction) > REP_UNFRIENDLY;
            return own && !seller->IsHostileTo(*own);
        });
    }

    void LoadVendorArmor()
    {
        uint32 count = 0;
        if (QueryResult result = WorldDatabase.Query("SELECT DISTINCT v.item, c.faction FROM npc_vendor v JOIN item_template t ON t.entry = v.item "
            "JOIN creature_template c ON c.entry = v.entry JOIN creature s ON s.id = v.entry WHERE v.item > 0 AND v.ExtendedCost = 0 AND v.maxcount = 0 AND v.type <= 1 AND t.class = 4 AND t.Quality <= 2 AND t.BuyPrice > 0 "
            "AND t.RequiredReputationFaction = 0 AND t.RequiredSkill = 0 ORDER BY v.item"))
        {
            do
            {
                Field* f = result->Fetch();
                ItemTemplate const* proto = sObjectMgr->GetItemTemplate(f[0].GetUInt32());
                FactionTemplateEntry const* seller = sFactionTemplateStore.LookupEntry(f[1].GetUInt16());
                if (!proto || !seller)
                    continue;
                std::vector<VendorArmor>& list = s_vendorArmor[proto->InventoryType];
                if (list.empty() || list.back().proto != proto)
                {
                    list.push_back({ proto, {} });
                    ++count;
                }
                list.back().sellers.push_back(seller);
            } while (result->NextRow());
        }
        BL_LOG_INFO("playerbots", "BotLife: {} vendor armor pieces for bots", count);
    }

    struct ArmorSlotTypes { uint8 slot; uint32 types[2]; };
    ArmorSlotTypes const s_armorSlotTypes[] =
    {
        { EQUIPMENT_SLOT_HEAD, { INVTYPE_HEAD, 0 } }, { EQUIPMENT_SLOT_SHOULDERS, { INVTYPE_SHOULDERS, 0 } },
        { EQUIPMENT_SLOT_CHEST, { INVTYPE_CHEST, INVTYPE_ROBE } }, { EQUIPMENT_SLOT_WAIST, { INVTYPE_WAIST, 0 } },
        { EQUIPMENT_SLOT_LEGS, { INVTYPE_LEGS, 0 } }, { EQUIPMENT_SLOT_FEET, { INVTYPE_FEET, 0 } },
        { EQUIPMENT_SLOT_WRISTS, { INVTYPE_WRISTS, 0 } }, { EQUIPMENT_SLOT_HANDS, { INVTYPE_HANDS, 0 } },
        { EQUIPMENT_SLOT_BACK, { INVTYPE_CLOAK, 0 } },
    };
}

// The fit of a piece to the bot (class, race, armor type of the spec, stats) comes from the
// playerbots engine (RandomItemManager::IsEquipCandidate).
void BotLifeMgr::VendorGear(Player* bot)
{
    if (!_vendorGear || bot->GetLevel() < 5)
        return;
    std::call_once(s_vendorArmorOnce, LoadVendorArmor);
    uint64 budget = bot->GetMoney() / 3;
    uint32 const level = bot->GetLevel();
    uint32 bought = 0;
    for (ArmorSlotTypes const& st : s_armorSlotTypes)
    {
        Item* current = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, st.slot);
        if (current && current->GetTemplate()->Quality >= ITEM_QUALITY_UNCOMMON)
            continue;   // only over an empty slot or a grey / white piece
        int32 const currentValue = current ? GearValue(current->GetTemplate()) : -1000;
        ItemTemplate const* best = nullptr;
        for (uint32 type : st.types)
        {
            if (!type)
                continue;
            auto itr = s_vendorArmor.find(type);
            if (itr == s_vendorArmor.end())
                continue;
            for (VendorArmor const& armor : itr->second)
            {
                ItemTemplate const* proto = armor.proto;
                if (proto->RequiredLevel > level || proto->ItemLevel + 15 < level || proto->BuyPrice > budget)
                    continue;
                if (bot->CanUseItem(proto) != EQUIP_ERR_OK || !sRandomItemMgr->IsEquipCandidate(bot, proto))
                    continue;
                if (GearValue(proto) <= currentValue + 4 || (best && GearValue(proto) <= GearValue(best)))
                    continue;
                if (!CanBuyFrom(bot, armor.sellers))
                    continue;
                best = proto;
            }
        }
        if (!best)
            continue;
        ItemPosCountVec dest;
        if (bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, best->ItemId, 1) != EQUIP_ERR_OK)
            break;   // bags full
        if (!bot->StoreNewItem(dest, best->ItemId, true))
            continue;
        bot->ModifyMoney(-int64(best->BuyPrice));
        budget -= std::min<uint64>(budget, best->BuyPrice);
        ++bought;
        Count(BLC_VENDOR_GEAR);
        if (_debug)
            BL_LOG_INFO("playerbots", "BotLife {} (lvl {}): bought {} (ilvl {}) at a vendor for {}", bot->GetName(), level, best->Name1,
                best->ItemLevel, current ? current->GetTemplate()->Name1 : "an empty slot");
    }
    if (bought)
        EquipBagUpgrades(bot);
}

void BotLifeMgr::DeathKnightWeapon(Player* /*bot*/)
{
}

// The engine releases the spirit and runs back to the corpse; when that takes too long (ghost stuck at a graveyard or on
// the way) the bot is revived at its corpse, if nobody is watching.
bool BotLifeMgr::HandleDeath(Player* bot, BotLifeInfo& t, uint32 now)
{
    if (!t.deadSince)
    {
        t.deadSince = now ? now : 1;
        Count(BLC_DEATH);
        return false;
    }
    if (now - t.deadSince < 4 * MINUTE * IN_MILLISECONDS || !bot->HasPlayerFlag(PLAYER_FLAGS_GHOST) || bot->IsBeingTeleported())
        return false;
    if (bot->GetMap()->Instanceable() || RealPlayerNear(bot, 150.0f))
        return false;
    WorldLocation corpse = bot->GetCorpseLocation();
    t.deadSince = 0;
    bot->ResurrectPlayer(0.5f);
    bot->SpawnCorpseBones();
    if (corpse.GetMapId() != MAPID_INVALID && !(corpse.GetPositionX() == 0.0f && corpse.GetPositionY() == 0.0f))
    {
        MapEntry const* me = sMapStore.LookupEntry(corpse.GetMapId());
        if (me && !me->Instanceable())
            bot->TeleportTo(corpse.GetMapId(), corpse.GetPositionX(), corpse.GetPositionY(), corpse.GetPositionZ() + 0.5f, bot->GetOrientation());
    }
    Count(BLC_GHOST_REVIVE);
    if (_debug)
        BL_LOG_INFO("playerbots", "BotLife {}: ghost for too long, revived at corpse", bot->GetName());
    return true;
}
