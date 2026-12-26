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
 * BotLife: town visits and repair.
 */

#include "BotLife.h"
#include "BotLifeCompat.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DBCStores.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "Item.h"
#include "Bag.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "PathGenerator.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RandomPlayerbotMgr.h"
#include "ReputationMgr.h"
#include "SpellAuraEffects.h"
#include "Timer.h"
#include "WorldSession.h"
#include <cmath>
#include <mutex>
#include <sstream>

namespace
{
    // AreaTable.team: 2 = Alliance territory, 4 = Horde territory (0 = contested/none)
    bool IsEnemyTerritory(Player* bot, uint32 zoneId)
    {
        if (!zoneId)
            return false;
        AreaTableEntry const* area = sAreaTableStore.LookupEntry(zoneId);
        if (!area)
            return false;
        if (bot->GetTeam() == ALLIANCE)
            return area->team == 4;
        return area->team == 2;
    }
}

namespace
{
    uint8 TownBand(uint32 level)
    {
        if (level >= 85)
            return 3;
        if (level >= 68)
            return 2;
        if (level >= 58)
            return 1;
        return 0;
    }
}

bool BotLifeMgr::PickTownSpot(Player* bot, BotLifeInfo& t, bool sameZone)
{
    FactionTemplateEntry const* botFaction = bot->GetFactionTemplateEntry();
    uint8 band = TownBand(bot->GetLevel());
    uint32 zone = bot->GetZoneId();
    BotLifeTownSpot const* pick = nullptr;
    uint32 seen = 0;
    for (BotLifeTownSpot const& spot : _townSpots)
    {
        if (sameZone)
        {
            if (spot.map != bot->GetMapId() || spot.zone != zone || bot->GetExactDist2d(spot.x, spot.y) > 250.0f
                || bot->GetExactDist2d(spot.x, spot.y) < 10.0f)
                continue;
        }
        else if (spot.band != band)
            continue;
        // own faction's and neutral cities (Shattrath, Dalaran, Pandaria) - never the other faction's
        FactionTemplateEntry const* ft = sFactionTemplateStore.LookupEntry(spot.faction);
        if (!ft || !botFaction || ft->IsHostileTo(*botFaction) || IsEnemyTerritory(bot, spot.zone))
            continue;
        if (urand(0, seen++) == 0)
            pick = &spot;
    }
    if (!pick)
        return false;
    // stand in front of the NPC, not in it
    float angle = frand(0.0f, 2 * float(M_PI));
    SetDest(t, pick->map, pick->x + std::cos(angle) * 2.5f, pick->y + std::sin(angle) * 2.5f, pick->z, 3.0f);
    return true;
}

bool BotLifeMgr::NeedsRepair(Player* bot, uint32 belowPct) const
{
    for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
        if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
        {
            uint32 max = item->GetUInt32Value(ITEM_FIELD_MAX_DURABILITY);
            if (max && uint64(item->GetUInt32Value(ITEM_FIELD_DURABILITY)) * 100 < uint64(max) * belowPct)
                return true;
        }
    return false;
}

// A bot that stands at a repair vendor has its gear repaired there, as a player does: paid from its own purse, with the
// reputation discount of that vendor. For the bots that make no town visits (walkers, members of a group) this is the
// only repair; their gear stayed broken for good (no stats, no weapon imbue, every weapon ability refused).
Creature* BotLifeMgr::FindArmorer(Player* bot, float range)
{
    auto isVendor = [bot](Unit* u)
    {
        Creature* c = u->ToCreature();
        // a vendor serves from neutral on (an unfriendly one does not talk to the player)
        return c && c->IsAlive() && c->IsArmorer() && c->GetReactionTo(bot) >= REP_NEUTRAL && !c->GetCharmerGUID() && bot->CanSeeOrDetect(c);
    };
    std::list<Unit*> vendors;
    Trinity::UnitListSearcher<decltype(isVendor)> searcher(bot, vendors, isVendor);
    Cell::VisitAllObjects(bot, searcher, range);
    Creature* best = nullptr;
    for (Unit* u : vendors)
        if (!best || bot->GetExactDist2d(u) < bot->GetExactDist2d(best))
            best = u->ToCreature();
    return best;
}

bool BotLifeMgr::RepairAtVendor(Player* bot, float range, uint32 belowPct)
{
    if (!bot->IsAlive() || bot->IsInCombat() || !NeedsRepair(bot, belowPct))
        return false;
    Creature* vendor = FindArmorer(bot, range);
    if (!vendor)
        return false;
    uint64 const before = bot->GetMoney();
    bot->DurabilityRepairAll(true, bot->GetReputationPriceDiscount(vendor), false);
    if (NeedsRepair(bot, belowPct))
        return false;   // cannot pay
    Count(BLC_REPAIR);
    Count(BLC_REPAIR_VENDOR);
    if (_debug)
        BL_LOG_INFO("playerbots", "BotLife {} (lvl {}): repaired at {} ({}) for {} copper", bot->GetName(), uint32(bot->GetLevel()),
            vendor->GetName(), vendor->GetEntry(), before > bot->GetMoney() ? before - bot->GetMoney() : 0);
    return true;
}

bool BotLifeMgr::StartTownVisit(Player* bot, BotLifeInfo& t, uint32 now)
{
    t.nextTownVisit = now + urand(_townMinutesMin, _townMinutesMax) * MINUTE * IN_MILLISECONDS;
    if (bot->IsInCombat() || bot->GetMap()->Instanceable() || RealPlayerNear(bot, 40.0f))
        return false;
    uint32 map = bot->GetMapId();
    float x = bot->GetPositionX(), y = bot->GetPositionY(), z = bot->GetPositionZ(), o = bot->GetOrientation();
    if (!PickTownSpot(bot, t, false))
        return false;
    SetState(bot, t, BotLifeState::TOWN, now, urand(4, 9) * MINUTE * IN_MILLISECONDS);
    PickTownSpot(bot, t, false);   // SetState cleared the destination
    t.townMap = map;
    t.townX = x;
    t.townY = y;
    t.townZ = z;
    t.townO = o;
    t.townWaitUntil = 0;
    t.townBusinessDone = false;
    t.repairStage = 0;
    t.craftsLeft = _craftsPerVisit;
    t.craftSupplied = false;
    t.forgeVisited = false;
    t.craftSupplyAt = 0;
    t.craftSpell = 0;
    t.craftFailed.clear();
    t.refined = false;
    t.fireMade = false;
    // the bags and the repair first, the trip last: a teleport to a town on another map takes the
    // bot out of the world, and an item that is swapped then finds no owner (Item::GetOwner looks among the players in the
    // world) and asserts.
    ManageBags(bot, 60, false);   // materials go to the guild bank / auction house this visit, not the vendor
    // at the vendor: repair (paid, like everybody else; broken gear gives no stats)
    // a guild member repairs on the guild's account. The guild bank is shared by all maps, so
    // that happens with the rest of the town business on the world thread (RepairInTown).
    // Module: a bot of no guild bank repairs at an armorer in town (ActState, RepairAtVendor), no longer silently here.
    // arrive next to the first NPC (a hearthstone / portal trip)
    bot->TeleportTo(t.destMap, t.destX, t.destY, t.destZ + 0.5f, frand(0.0f, 2 * float(M_PI)));
    Count(BLC_TOWN_VISIT);
    if (_debug)
        BL_LOG_INFO("playerbots", "BotLife {} (lvl {}): town visit, map {} {} {}", bot->GetName(), uint32(bot->GetLevel()), t.destMap, t.destX, t.destY);
    return true;
}

void BotLifeMgr::EndTownVisit(Player* bot, BotLifeInfo& t, uint32 now)
{
    // A bot in combat cannot be teleported. Without a second try it lost its way back and
    // stayed in the city; here the visit lasts a little longer and the way back is kept.
    if (bot->IsInCombat() && (t.townMap || t.townX != 0.0f))
    {
        t.stateUntil = now + 10 * IN_MILLISECONDS;
        return;
    }
    // no armorer was in reach at any spot of this visit: repair anyway (as before), counted apart
    if (!bot->GetGroup() && !(_guildBank && bot->GetGuildId()) && NeedsRepair(bot, 100))
    {
        bot->DurabilityRepairAll(true, 1.0f, false);
        Count(BLC_REPAIR_FALLBACK);
    }
    SetState(bot, t, BotLifeState::IDLE, now, 0);
    t.townWaitUntil = 0;
    t.lastTownEnd = now ? now : 1;
    if (!t.townMap && t.townX == 0.0f)
        return;
    MapEntry const* me = sMapStore.LookupEntry(t.townMap);
    if (me && !me->Instanceable() && !bot->IsInCombat())
        bot->TeleportTo(t.townMap, t.townX, t.townY, t.townZ + 0.5f, t.townO);
    t.townMap = 0;
    t.townX = t.townY = t.townZ = 0.0f;
}

// gathering fills the bags with materials; then a town trip (guild bank, auction house) comes first
bool BotLifeMgr::BagsFullOfMaterials(Player* bot) const
{
    uint32 freeSlots = 0, materialStacks = 0;
    auto consider = [&](Item* item)
    {
        if (!item)
            ++freeSlots;
        else if (ItemTemplate const* proto = item->GetTemplate())
            if (proto->Class == ITEM_CLASS_TRADE_GOODS)
                ++materialStacks;
    };
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
        consider(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
        if (Bag* bag = bot->GetBagByPos(bagSlot))
            for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                consider(bag->GetItemByPos(uint8(slot)));
    return freeSlots < 6 && materialStacks >= 4;
}

// armor slots a bot shops for at the auction house while they are empty, grey or white
namespace
{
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

bool BotLifeMgr::HasWeakArmorSlot(Player* bot) const
{
    if (bot->GetLevel() < 5)
        return false;
    for (ArmorSlotTypes const& st : s_armorSlotTypes)
    {
        Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, st.slot);
        if (!item || item->GetTemplate()->Quality <= ITEM_QUALITY_NORMAL)
            return true;
    }
    return false;
}
