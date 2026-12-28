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
 * BotLife as a module of its own next to mod_playerbots: the auction house, the professions, the guilds, flight paths,
 * boats and zeppelins, and the social life of the random bots.
 *
 * This file is the small core the parts hang on: the state per bot, the caches the parts read, and the tick that decides
 * when BotLife steers a bot and when the playerbots engine does. Fighting, resting, gear and death stay with the
 * playerbots engine, and so does questing unless BotLife.Quests is on (BotLifeQuest.cpp); BotLife only takes a bot that is alone, alive, out of combat and in the open world.
 *
 * The parts themselves (BotLifeAuction.cpp, BotLifeProfession.cpp, BotLifeGuild.cpp, BotLifeFerry.cpp, BotLifeSocial.cpp,
 * BotLifeTaxi.cpp, BotLifeTravel.cpp, BotLifeTown.cpp) each have a file of their own.
 */

#include "BotLife.h"
#include "BotLifeCompat.h"
#include "Bag.h"
#include "Config.h"
#include "Creature.h"
#include "DatabaseEnv.h"
#include "DBCStores.h"
#include "Group.h"
#include "Item.h"
#include "LootMgr.h"
#include "Map.h"
#include "MapManager.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RandomItemManager.h"
#include "RandomPlayerbotMgr.h"
#include "StatsWeightCalculator.h"
#include "Timer.h"
#include "World.h"
#include "WorldSession.h"
#include <algorithm>
#include <mutex>
#include <set>
#include <unordered_set>

BotLifeMgr* BotLifeMgr::instance()
{
    static BotLifeMgr instance;
    return &instance;
}

void BotLifeMgr::LoadConfig()
{
    _enabled = sConfigMgr->GetBoolDefault("BotLife.Enable", true);
    _chat = sConfigMgr->GetBoolDefault("BotLife.Chat", true);
    _emotes = sConfigMgr->GetBoolDefault("BotLife.Emotes", true);
    _zoneChat = sConfigMgr->GetBoolDefault("BotLife.ZoneChat", true);
    _guildEvents = sConfigMgr->GetBoolDefault("BotLife.GuildEvents", true);
    LoadGuildConfig();
    LoadProfessionConfig();
    LoadAuctionConfig();
    // boats and zeppelins
    _ferry = sConfigMgr->GetBoolDefault("BotLife.Ferry", false);
    _ferryChance = uint32(std::min(100, std::max(0, sConfigMgr->GetIntDefault("BotLife.FerryChance", 25))));
    _ferryDockRange = float(std::max(50, sConfigMgr->GetIntDefault("BotLife.FerryDockRange", 300)));
    _ferryDockWait = uint32(std::max(1, sConfigMgr->GetIntDefault("BotLife.FerryDockWaitMin", 12)));
    _ferryRide = uint32(std::max(1, sConfigMgr->GetIntDefault("BotLife.FerryRideMin", 20)));
    _ferryRetryAfterFail = uint32(std::max(0, sConfigMgr->GetIntDefault("BotLife.FerryRetryAfterFailMin", 10)));
    // flight paths
    _taxi = sConfigMgr->GetBoolDefault("BotLife.Taxi", true);
    _taxiMinDist = float(std::max(200, sConfigMgr->GetIntDefault("BotLife.TaxiMinDistance", 800)));
    _taxiMasterRange = float(std::max(50, sConfigMgr->GetIntDefault("BotLife.TaxiMasterRange", 300)));
    _taxiPerMinute = uint32(std::max(1, sConfigMgr->GetIntDefault("BotLife.TaxiPerMinute", 6)));
    _taxiCooldown = uint32(std::max(0, sConfigMgr->GetIntDefault("BotLife.TaxiCooldown", 600)));
    _townVisits = sConfigMgr->GetBoolDefault("BotLife.TownVisits", true);
    _townMinutesMin = std::max(5, sConfigMgr->GetIntDefault("BotLife.TownMinutesMin", 40));
    _townMinutesMax = std::max<uint32>(_townMinutesMin, sConfigMgr->GetIntDefault("BotLife.TownMinutesMax", 90));
    _debug = sConfigMgr->GetBoolDefault("BotLife.Debug", false);
    _useMoveFarTo = sConfigMgr->GetBoolDefault("BotLife.UseMoveFarTo", false);
    _vendorGear = sConfigMgr->GetBoolDefault("BotLife.VendorGear", true);
    _ghostRevive = sConfigMgr->GetBoolDefault("BotLife.GhostRevive", true);
    _guildChatInterval = std::max(30, sConfigMgr->GetIntDefault("BotLife.GuildChatInterval", 150));
    _zoneChatInterval = std::max(60, sConfigMgr->GetIntDefault("BotLife.ZoneChatInterval", 240));
    _calendarSignups = std::max(0, sConfigMgr->GetIntDefault("BotLife.CalendarSignups", 20));
    _eventRaidSize = std::max(1, sConfigMgr->GetIntDefault("BotLife.EventRaidSize", 20));
    _travel = false;
    _quests = _loot = sConfigMgr->GetBoolDefault("BotLife.Quests", false);
    _rest = _quests && sConfigMgr->GetBoolDefault("BotLife.Rest", true);
    _questMinLevel = std::max(1, sConfigMgr->GetIntDefault("BotLife.QuestMinLevel", 1));
    _questMaxLevel = std::max<uint32>(_questMinLevel, sConfigMgr->GetIntDefault("BotLife.QuestMaxLevel", 10));
    _maxQuests = std::max(1, sConfigMgr->GetIntDefault("BotLife.MaxQuests", 3));
    _questTimeout = std::max(300, sConfigMgr->GetIntDefault("BotLife.QuestTimeout", 1500)) * IN_MILLISECONDS;
    _questLearning = sConfigMgr->GetBoolDefault("BotLife.QuestLearning", true);
    _relocate = sConfigMgr->GetBoolDefault("BotLife.RelocateForLevel", false);
    _partiesEnabled = _quests && sConfigMgr->GetBoolDefault("BotLife.Parties", false);
    _partyShare = std::min(80, std::max(0, sConfigMgr->GetIntDefault("BotLife.PartyShare", 25)));
    _partySizeMax = uint32(std::min(5, std::max(2, sConfigMgr->GetIntDefault("BotLife.PartySizeMax", 3))));
    _partyMinutesMin = std::max(5, sConfigMgr->GetIntDefault("BotLife.PartyMinutesMin", 30));
    _partyMinutesMax = std::max<uint32>(_partyMinutesMin, sConfigMgr->GetIntDefault("BotLife.PartyMinutesMax", 75));
    _guildGroups = sConfigMgr->GetBoolDefault("BotLife.GuildGroups", true);
    _dungeonsEnabled = sConfigMgr->GetBoolDefault("BotLife.Dungeons", false);
    _heroicDungeons = sConfigMgr->GetBoolDefault("BotLife.HeroicDungeons", false);
    _dungeonParties = std::max(0, sConfigMgr->GetIntDefault("BotLife.DungeonParties", 6));
    _dungeonMinutes = std::max(10, sConfigMgr->GetIntDefault("BotLife.DungeonMinutes", 50));
    _badDungeonHours = uint32(std::max(1, sConfigMgr->GetIntDefault("BotLife.BadDungeonRetryHours", 3)));
    _badDungeonDays = uint32(std::max(1, sConfigMgr->GetIntDefault("BotLife.BadDungeonRetryDays", 3)));
    _dungeonFocusChance = uint32(std::min(100, std::max(0, sConfigMgr->GetIntDefault("BotLife.DungeonFocusChance", 0))));
    _raidsEnabled = _battlegrounds = _duels = _levelBalance = false;
}

// The caches the parts in this module read: the flight points per map, the open-world creature spawns (service NPCs for
// the town visits and the guild bankers), a level band per zone (archaeology keeps a small bot out of a zone that is too
// high) and the service NPCs of the cities.
void BotLifeMgr::LoadCaches()
{
    LoadBotGuilds();
    if (_dungeonsEnabled || _lfgLead)
        LoadDungeons();
    uint32 oldMSTime = getMSTime();
    LoadConfig();
    if (!_enabled)
    {
        BL_LOG_INFO("server.loading", ">> BotLife disabled");
        return;
    }

    // flight paths: the flight points of the taxi network per map (the DBC does not change at runtime)
    _taxiNodesByMap.clear();
    for (uint32 i = 1; i < sTaxiNodesStore.GetNumRows(); ++i)
    {
        TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(i);
        if (!node)
            continue;
        uint32 const field = (i - 1) / 8;
        if (field >= TaxiMaskSize)
            break;
        if ((sTaxiNodesMask[field] & (1 << ((i - 1) % 8))) == 0)   // no taxi path from or to it
            continue;
        _taxiNodesByMap[node->map_id].push_back(i);
    }

    // game event spawns, creature spawns and everything the quests need (BotLifeQuest.cpp)
    LoadQuestCaches();

    // zone level bands from the plain hostile creatures that stand there
    _zoneLevels.clear();
    std::unordered_map<uint32, std::vector<uint8>> zoneLevelSamples;
    for (auto const& cs : _creatureSpawns)
    {
        CreatureTemplate const* ct = sObjectMgr->GetCreatureTemplate(cs.first);
        if (!ct || ct->rank != CREATURE_ELITE_NORMAL || !ct->lootid || ct->npcflag)
            continue;
        if (ct->type == CREATURE_TYPE_CRITTER || ct->type == CREATURE_TYPE_NON_COMBAT_PET || ct->type == CREATURE_TYPE_TOTEM)
            continue;
        if (ct->minlevel < 1 || ct->maxlevel > 93 || ct->minlevel > ct->maxlevel)
            continue;
        FactionTemplateEntry const* ft = sFactionTemplateStore.LookupEntry(ct->faction);
        if (!ft || (!ft->IsHostileToPlayers() && !ft->IsNeutralToAll()))
            continue;
        for (BotLifeSpawn const& s : cs.second)
            if (s.zone)
                zoneLevelSamples[s.zone].push_back(uint8((ct->minlevel + ct->maxlevel) / 2));
    }
    for (auto& zs : zoneLevelSamples)
    {
        if (zs.second.size() < 12)
            continue;
        std::sort(zs.second.begin(), zs.second.end());
        BotLifeZoneLevels zl;
        zl.low = zs.second[zs.second.size() / 10];
        zl.high = zs.second[(zs.second.size() * 9) / 10];
        _zoneLevels[zs.first] = zl;
    }

    // town spots: service NPCs (vendor, trainer, banker, auctioneer, innkeeper) in the cities
    _townSpots.clear();
    {
        static std::unordered_map<uint32, uint8> const cities = {
            { 1637, 0 }, { 1638, 0 }, { 1497, 0 }, { 3487, 0 },     // Orgrimmar, Thunder Bluff, Undercity, Silvermoon
            { 1519, 0 }, { 1537, 0 }, { 1657, 0 }, { 3557, 0 },     // Stormwind, Ironforge, Darnassus, Exodar
            { 3703, 1 }, { 4395, 2 }, { 5840, 3 }, { 6553, 3 }, { 6141, 3 } };   // Shattrath, Dalaran, Vale / Shrines
        uint32 flags = UNIT_NPC_FLAG_VENDOR | UNIT_NPC_FLAG_TRAINER | UNIT_NPC_FLAG_BANKER | UNIT_NPC_FLAG_AUCTIONEER | UNIT_NPC_FLAG_INNKEEPER;
        for (auto const& cs : _creatureSpawns)
        {
            CreatureTemplate const* ct = sObjectMgr->GetCreatureTemplate(cs.first);
            if (!ct || !(ct->npcflag & flags))
                continue;
            for (BotLifeSpawn const& s : cs.second)
            {
                auto city = cities.find(s.zone);
                if (city == cities.end())
                    continue;
                BotLifeTownSpot spot;
                spot.map = s.map;
                spot.zone = s.zone;
                spot.x = s.x;
                spot.y = s.y;
                spot.z = s.z;
                spot.faction = ct->faction;
                spot.band = city->second;
                _townSpots.push_back(spot);
            }
        }
    }

    LoadGrindSpots();
    LoadBankerSpots();
    LoadTexts();
    _statsSince = getMSTime();
    _loaded = true;

    BL_LOG_INFO("server.loading", ">> BotLife (module): {} creature entries with spawns, {} zone level bands, {} town spots, {} maps with flight points in {} ms",
        _creatureSpawns.size(), _zoneLevels.size(), _townSpots.size(), _taxiNodesByMap.size(), GetMSTimeDiffToNow(oldMSTime));
}

// ---------------------------------------------------------------------------------------------
// state per bot

BotLifeInfo& BotLifeMgr::Info(Player* bot)
{
    ObjectGuid const guid = bot->GetGUID();
    {
        std::shared_lock<std::shared_mutex> read(_infoLock);
        auto itr = _info.find(guid);
        if (itr != _info.end())
            return *itr->second;
    }
    std::unique_lock<std::shared_mutex> write(_infoLock);
    std::unique_ptr<BotLifeInfo>& slot = _info[guid];
    if (!slot)
        slot = std::make_unique<BotLifeInfo>();
    return *slot;
}

void BotLifeMgr::ForgetBot(ObjectGuid guid)
{
    std::unique_lock<std::shared_mutex> write(_infoLock);
    _info.erase(guid);
}

// ---------------------------------------------------------------------------------------------
// what the playerbots engine does here

// no walkers (quest test bots) in this module
bool BotLifeMgr::IsWalker(Player* /*bot*/) const
{
    return false;
}

// A profession tool (pick, knife, hammer...) goes to the bags, never into the hand: Player::StoreNewItemInBestSlots wears it
// when the main hand is empty, and then it stays there as the weapon. With no room, leave the bot alone for
// BotLife.ToolBackoffMinutes.
bool BotLifeMgr::GiveProfessionTool(Player* bot, uint32 item)
{
    BotLifeInfo& t = Info(bot);
    uint32 const now = getMSTime();
    if (t.nextToolTry && int32(now - t.nextToolTry) < 0)
        return false;
    ItemPosCountVec storeDest;
    if (bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, storeDest, item, 1) != EQUIP_ERR_OK)
    {
        t.nextToolTry = now + _toolBackoffMs;
        return false;
    }
    return bot->StoreNewItem(storeDest, item, true) != nullptr;
}

namespace
{
    bool IsProfessionTool(ItemTemplate const* proto)
    {
        return proto->Class == ITEM_CLASS_WEAPON && proto->SubClass == ITEM_SUBCLASS_WEAPON_MISCELLANEOUS && proto->TotemCategory;
    }

    // a weapon this bot may carry in the main hand, by the rules of the engine (class, spec, level, race)
    bool IsMainHandWeapon(Player* bot, ItemTemplate const* proto)
    {
        return proto && proto->Class == ITEM_CLASS_WEAPON && proto->SubClass != ITEM_SUBCLASS_WEAPON_MISCELLANEOUS
            && proto->SubClass != ITEM_SUBCLASS_WEAPON_FISHING_POLE && !proto->Duration && sRandomItemMgr->IsEquipCandidate(bot, proto);
    }
}

// The main hand: a profession tool goes back to the bags, and an empty hand gets a weapon - the best one the bot owns, else one
// from the item lists of the engine. BotFactory::InitEquipment is not used: it goes over every slot and destroys what it replaces.
bool BotLifeMgr::EnsureWeapon(Player* bot)
{
    if (!bot->IsAlive() || bot->IsInCombat())
        return false;
    BotLifeInfo& t = Info(bot);
    uint32 const now = getMSTime();
    if (Item* hand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND))
    {
        if (!IsProfessionTool(hand->GetTemplate()))
            return false;
        uint32 const tool = hand->GetEntry();
        ItemPosCountVec store;
        bool const room = bot->CanStoreItem(NULL_BAG, NULL_SLOT, store, hand, false) == EQUIP_ERR_OK;
        if (room)
        {
            bot->RemoveItem(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND, true);
            bot->StoreItem(store, hand, true);
        }
        else   // vendor goods, EnsureProfessions gives a new one when there is room
            bot->DestroyItem(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND, true);
        BL_LOG_INFO("playerbots", "BotLife {} (lvl {}, class {}): tool {} out of the main hand, {}", bot->GetName(), uint32(bot->GetLevel()),
            uint32(bot->GetClass()), tool, room ? "to the bags" : "destroyed, bags full");
        t.nextWeaponTry = 0;
    }
    if (t.nextWeaponTry && int32(now - t.nextWeaponTry) < 0)
        return false;
    t.nextWeaponTry = now + 30 * MINUTE * IN_MILLISECONDS;

    StatsWeightCalculator calculator(bot);
    uint16 dest = 0;

    Item* own = nullptr;
    float best = 0.0f;
    auto consider = [&](Item* item)
    {
        if (!item || !IsMainHandWeapon(bot, item->GetTemplate()))
            return;
        float const score = calculator.CalculateItem(item->GetEntry(), item->GetItemRandomPropertyId(), EQUIPMENT_SLOT_MAINHAND);
        uint16 pos = 0;
        if ((own && score <= best) || bot->CanEquipItem(EQUIPMENT_SLOT_MAINHAND, pos, item, false) != EQUIP_ERR_OK)
            return;
        own = item;
        best = score;
        dest = pos;
    };
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
        consider(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    for (uint8 b = INVENTORY_SLOT_BAG_START; b < INVENTORY_SLOT_BAG_END; ++b)
        if (Bag* bag = bot->GetBagByPos(b))
            for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                consider(bag->GetItemByPos(uint8(slot)));
    if (own)
    {
        uint32 const entry = own->GetEntry();
        bot->RemoveItem(own->GetBagSlot(), own->GetSlot(), true);
        bot->EquipItem(dest, own, true);
        bot->AutoUnequipOffhandIfNeed();
        BL_LOG_INFO("playerbots", "BotLife {} (lvl {}, class {}): empty main hand, own weapon {} equipped", bot->GetName(),
            uint32(bot->GetLevel()), uint32(bot->GetClass()), entry);
        return true;
    }

    // the engine's lists by required level: the ten levels up to this one, white and green only
    uint32 const level = bot->GetLevel();
    uint32 found = 0;
    for (uint32 required = level; required > (level > 10 ? level - 10 : 0); --required)
        for (uint32 type : { INVTYPE_WEAPON, INVTYPE_WEAPONMAINHAND, INVTYPE_2HWEAPON, INVTYPE_RANGED, INVTYPE_RANGEDRIGHT })
            for (uint32 id : sRandomItemMgr->GetEquipmentNew(required, type))
            {
                ItemTemplate const* proto = sObjectMgr->GetItemTemplate(id);
                if (!proto || (proto->Quality != ITEM_QUALITY_NORMAL && proto->Quality != ITEM_QUALITY_UNCOMMON)
                    || proto->Bonding == BIND_QUEST || !IsMainHandWeapon(bot, proto))
                    continue;
                float const score = calculator.CalculateItem(id, 0, EQUIPMENT_SLOT_MAINHAND);
                uint16 pos = 0;
                if ((found && score <= best) || bot->CanEquipNewItem(EQUIPMENT_SLOT_MAINHAND, pos, id, false) != EQUIP_ERR_OK)
                    continue;
                found = id;
                best = score;
                dest = pos;
            }
    if (found && bot->EquipNewItem(dest, found, true))
    {
        bot->AutoUnequipOffhandIfNeed();
        BL_LOG_INFO("playerbots", "BotLife {} (lvl {}, class {}): empty main hand, new weapon {} equipped", bot->GetName(), level,
            uint32(bot->GetClass()), found);
        return true;
    }
    BL_LOG_INFO("playerbots", "BotLife {} (lvl {}, class {}): empty main hand, no weapon found (candidate {})", bot->GetName(), level,
        uint32(bot->GetClass()), found);
    return false;
}

// Gear the auction house brought: the playerbots engine wears what is better (its "equip upgrades" action).
void BotLifeMgr::EquipBagUpgrades(Player* bot)
{
    if (PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot))
        botAI->DoSpecificAction("equip upgrades");
}

// VendorGear, DeathKnightWeapon and HandleDeath: BotLifeGear.cpp

// ---------------------------------------------------------------------------------------------
// loot of a gathering cast (herb, ore, skin, fish)

// The bot walks the loot slots itself instead of reading a loot window, so it has to apply what the window hides for a
// player: conditions, smart loot (recipe without skill rank or already known), team, and quest items nobody needs.
bool BotMayTakeLoot(Player* bot, Loot* loot, LootItem* item)
{
    if (!item->AllowedForPlayer(bot, loot->GetSource()))
        return false;
    if (!item->is_world_drop || item->type != LOOT_ITEM_TYPE_ITEM)
        return true;
    if (ItemTemplate const* proto = sObjectMgr->GetItemTemplate(item->itemid))
        if (!(proto->Flags & ITEM_PROTO_FLAG_SMART_LOOT) && proto->RequiredSkill
            && (bot->GetSkillValue(proto->RequiredSkill) < proto->RequiredSkillRank || bot->HasSpell(proto->Spells[1].SpellId)))
            return false;
    // the recipes and the treasure the player view hides by hand
    if ((item->itemid == 100910 && bot->HasSpell(139176)) || (item->itemid == 100864 && bot->HasSpell(142976))
        || (item->itemid == 100863 && bot->HasSpell(143011)) || (item->itemid == 100865 && bot->HasSpell(143255)))
        return false;
    if (item->itemid == 87391 && !bot->HasAura(130653) && !bot->HasAura(135855) && !bot->HasAura(105699))
        return false;
    // A world drop sits in items[] at 100 %; a player's loot view rolls its chance per player. Do the same here, with a
    // roll that is a fixed function of (bot, corpse, item): a bot that comes back to the same corpse gets the same answer
    // instead of a new chance each visit. World drops only exist on creatures.
    Object* source = loot->GetSource();
    if (!source || source->GetTypeId() != TYPEID_UNIT)
        return false;
    Creature* creature = source->ToCreature();
    auto const* worldDrop = sLootMgr->GetWorldDrop(creature);
    if (!worldDrop)
        return false;
    auto itr = worldDrop->find(item->itemid);
    if (itr == worldDrop->end())
        return false;
    float chance = itr->second.GetChance(creature->GetLevel());
    if (creature->isElite())
        AddPct(chance, 20.0f);
    uint64 h = bot->GetGUID().GetCounter() * 0x9E3779B97F4A7C15ULL;
    h ^= (creature->GetGUID().GetCounter() + 0x7F4A7C15ULL) * 0xC2B2AE3D27D4EB4FULL;
    h ^= (uint64(item->itemid) + 0x165667B1ULL) * 0x27D4EB2F165667C5ULL;
    // the spawn keeps its GUID over respawns; the respawn time is set at death, so each kill is a new roll
    h ^= uint64(creature->GetRespawnTime()) * 0x94D049BB133111EBULL;
    h ^= h >> 29;
    h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 32;
    return float(h % 10000) < chance * 100.0f;
}

// ---------------------------------------------------------------------------------------------
// the tick

// World-thread code (guild events) queues a reset or a teleport of a bot; the bot runs it on its own thread.
bool BotLifeMgr::RunPendingActions(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    BotLifeInfo& t = Info(bot);
    if (!t.teleQueued && !t.resetQueued && !t.combatStopQueued)
        return false;
    bool acted = false;
    if (t.combatStopQueued)
    {
        t.combatStopQueued = false;
        if (!bot->IsBeingTeleported())
        {
            bot->CombatStop(true);
            acted = true;
        }
    }
    if (t.resetQueued)
    {
        t.resetQueued = false;
        if (!bot->IsBeingTeleported())
        {
            botAI->Reset();
            acted = true;
        }
    }
    if (t.teleQueued)
    {
        if (!bot->IsBeingTeleported())
        {
            t.teleQueued = false;
            t.teleRetries = 0;
            if (!bot->TeleportTo(t.teleMap, t.teleX, t.teleY, t.teleZ, t.teleO))
                BL_LOG_INFO("playerbots", "BotLife: teleport of {} to map {} at {:.0f} {:.0f} {:.0f} refused (from map {})", bot->GetName(),
                    t.teleMap, t.teleX, t.teleY, t.teleZ, bot->GetMapId());
            acted = true;
        }
        else if (++t.teleRetries > 40)
        {
            t.teleQueued = false;
            t.teleRetries = 0;
        }
    }
    return acted;
}

// Called for every bot before the playerbots engine runs. True: BotLife steers the bot this tick and the engine waits.
bool BotLifeMgr::UpdateBot(PlayerbotAI* botAI, uint32 /*elapsed*/)
{
    if (!_enabled || !_loaded || !botAI)
        return false;
    Player* bot = botAI->GetBot();
    if (!bot || !bot->IsInWorld() || !bot->GetSession() || bot->IsBeingTeleported())
        return false;
    if (!sRandomPlayerbotMgr->IsRandomBot(bot))
        return false;

    BotLifeInfo& t = Info(bot);
    uint32 now = getMSTime();

    // in a dungeon finder group with a real player no bot keeps a bot party state. Only the bot itself is changed here (map
    // thread); PartyUpdate() cleans the party list.
    if (t.party)
        if (Group* lfg = bot->GetGroup())
            if (lfg->isLFGGroup())
                for (GroupReference* ref = lfg->GetFirstMember(); ref; ref = ref->next())
                    if (Player* member = ref->GetSource())
                        if (member->GetSession() && !member->GetSession()->IsBot())
                        {
                            DropPartyState(bot);
                            break;
                        }

    if (RunPendingActions(botAI))
        return true;

    // the dungeon finder: a proposal is answered by the engine, a queue that is about to form is waited for, and inside the tank leads
    if (_lfgFill || _lfgLead)
    {
        if (t.lfgAsked && !bot->GetGroup() && !t.ferryPhase && !bot->IsInFlight())
            return false;
        if (LfgQueueHold(bot, t))
            return true;
        // An order of the player waits: this update is for the engine. Otherwise a long walk or a wait of the lead let the order expire.
        // lfgMaster is only set in a dungeon finder group with a player; the state of the run stays as it is.
        if (t.lfgMaster && BotLifeOrderWaits(botAI))
            return false;
        bool lfgSteered = false;
        if (LfgMemberUpdate(botAI, t, now, lfgSteered))
            return lfgSteered;
    }

    // before the flights: a bot in the air for more than half a minute was seeded to a duel spot as soon as it landed
    if (QuestBand(bot))
    {
        t.questBandBot = bot->GetLevel() <= _questMaxLevel || ActiveQuestCount(bot) ? 1 : 0;
        KeepOffDuelSpots(botAI, t, now);
    }

    // explore quests: report the area triggers the bot walks into (the bots of the quest engine only)
    if (QuestBand(bot) && bot->IsAlive() && !bot->IsInFlight())
        CheckAreaTriggers(bot, t, now);

    if (t.ferryPhase && FerryTick(bot, t, now))
        return true;

    // flight paths: a bot that sits on a taxi is followed until it lands, whoever sent it up
    if (_taxi && t.taxiPhase != 2 && !bot->GetGroup() && (bot->IsInFlight() || !bot->m_taxi.empty()))
    {
        if (t.taxiPhase == 1)   // took off on the way to its flight master: the parked destination counts again
            SetDest(t, t.taxiDestMap, t.taxiDestX, t.taxiDestY, t.taxiDestZ, t.taxiArriveDist);
        t.taxiPhase = 2;
        t.taxiSince = now;
        t.taxiLegSince = now;
        t.taxiFrom = bot->m_taxi.GetTaxiSource();
        t.taxiTo = bot->m_taxi.GetTaxiDestination();
        t.taxiWalkDist = 0.0f;
        t.taxiNodes.clear();
    }
    if (t.taxiPhase == 2 && TaxiFlightTick(bot, t, now))
        return true;

    // guild bankers stand at the guild bank of their city
    if (now >= t.nextBankerCheck)
    {
        t.nextBankerCheck = now + 10000;
        bool banker = _guildBankers && IsBanker(bot->GetGUID());
        if (banker != t.banker)
        {
            t.banker = banker;
            t.bankerStep = 0;
            t.bankerDestSet = false;
            t.bankerWaitUntil = 0;
            if (banker)
                SetState(bot, t, BotLifeState::IDLE, now, 0);
        }
    }
    if (t.banker && !bot->GetGroup() && !bot->InBattleground() && !botAI->HasRealPlayerMaster())
        return BankerUpdate(botAI, t, now);

    // a party BotLife formed itself: the leader lives its bot life, the others follow it
    bool const instanceParty = bot->GetGroup() && t.party == BOTLIFE_PARTY_DUNGEON && _dungeonsEnabled;
    bool const ownParty = instanceParty || (bot->GetGroup() && t.party == BOTLIFE_PARTY_WORLD && _partiesEnabled);
    bool const foreignGroup = bot->GetGroup() && !ownParty;

    // a bot in a group, in a battleground, in an instance or with a real player as its master belongs to the engine
    if (foreignGroup || bot->InBattleground() || (bot->GetMap()->Instanceable() && !instanceParty) || botAI->HasRealPlayerMaster() || !bot->IsAlive())
    {
        // a bot that dies during its town visit keeps the visit: the engine revives it and the way back is still due
        bool const deadInTown = t.state == BotLifeState::TOWN && !bot->IsAlive() && !bot->GetGroup() && !bot->InBattleground()
            && !bot->GetMap()->Instanceable() && !botAI->HasRealPlayerMaster();
        if (t.state != BotLifeState::IDLE && !deadInTown)
            SetState(bot, t, BotLifeState::IDLE, now, 0);
        // a lone dead bot in the open world: the engine runs it back; BotLife only revives a ghost that is stuck
        if (!bot->IsAlive() && !foreignGroup && !bot->InBattleground() && !bot->GetMap()->Instanceable() && !botAI->HasRealPlayerMaster()
            && _ghostRevive)
            return HandleDeath(bot, t, now);
        if (bot->IsAlive())
            t.deadSince = 0;
        return false;
    }

    bool const partyMember = ownParty && bot->GetGroup()->GetLeaderGUID() != bot->GetGUID();
    if (partyMember && instanceParty)
        return PartyFollowerUpdate(botAI, t, now);
    if (partyMember && !bot->IsInCombat())   // a world party: every bot does the quests itself, those of the leader first
        PartyTakeQuests(bot, t, now);
    if (instanceParty)   // outside while the party is inside: the world thread brings the leader back
        return bot->GetMap()->IsDungeon() && DungeonLeaderUpdate(botAI, t, now);

    // A player whispers to a bot that lives its own life ("invite", "who"): this update is for the engine, the state stays. A bot on its way
    // to a quest or at work in town never carried out such an order, it expired after half a minute.
    if (BotLifeWhisperWaits(botAI))
        return false;
    // The same for an invitation to the group of a player: the engine answers it. For a minute: an invitation the engine does not answer stays,
    // the inviter may be gone.
    if (Group* invitation = bot->GetGroupInvite())
    {
        if (t.invitedBy != invitation->GetLeaderGUID())
        {
            t.invitedBy = invitation->GetLeaderGUID();
            t.invitedUntil = now + MINUTE * IN_MILLISECONDS;
        }
        if (now < t.invitedUntil)
            if (Player* inviter = ObjectAccessor::FindPlayer(t.invitedBy))
                if (inviter->GetSession() && !inviter->GetSession()->IsBot())
                    return false;
    }
    else
        t.invitedBy.Clear();

    if (now >= t.nextGearCheck && !bot->IsInCombat())
    {
        t.nextGearCheck = now + 60000;
        EnsureWeapon(bot);
        if (_professions)
            EnsureProfessions(bot);
    }

    // loot our kills first (only the bots of the quest engine queue them)
    if (_loot && QuestBand(bot) && !bot->IsInCombat() && (!t.lootTarget.IsEmpty() || !t.lootQueue.empty()) && DoLoot(bot, t, now))
        return true;

    // the bags: open containers, read recipes, sell when fewer than four slots are free
    if (now >= t.nextBagCheck && !bot->IsInCombat())
    {
        t.nextBagCheck = now + urand(45000, 75000);
        ManageBags(bot, 4, true, &t);
    }

    if (bot->IsInCombat())
    {
        // a mob out of reach or one that cannot be hurt holds up every other order
        if (QuestBand(bot) && DropFruitlessFight(bot, t, now))
            return true;
        Dismount(bot);
        t.lastCombat = now;
        t.resting = false;
        return false;   // the engine fights
    }

    // sit down after a hard fight (only the bots of the quest engine: it walks to the next target without waiting)
    if (_rest && QuestBand(bot) && !bot->HasUnitState(UNIT_STATE_CASTING) && DoRest(bot, t, now))
        return true;

    if (_professions && !bot->IsMounted() && GatherBusiness(botAI, t, now))
        return true;
    if (_professions && _fishing && !bot->IsMounted() && FishBusiness(botAI, t, now))
        return true;

    // a cast that BotLife started (crafting, a survey) is not walked away from
    if (bot->HasUnitState(UNIT_STATE_CASTING))
        return t.state != BotLifeState::IDLE;

    if (_chat || _emotes)
        SocialTick(botAI, t, now);

    if (now >= t.nextThink)
    {
        t.nextThink = now + urand(2500, 4500);
        Think(botAI, t, now);
    }
    return Act(botAI, t, now);
}

bool BotLifeMgr::QuestBand(Player* bot) const
{
    if (!_quests || bot->GetLevel() < _questMinLevel)
        return false;
    // two levels of grace: a bot that levels out of the band hands in what it has
    return bot->GetLevel() <= _questMaxLevel
        || (bot->GetLevel() <= _questMaxLevel + 2 && const_cast<BotLifeMgr*>(this)->Info(bot).questBandBot);
}

// low on health or mana: sit and regenerate, about as fast as food and drink of the level do
bool BotLifeMgr::DoRest(Player* bot, BotLifeInfo& t, uint32 now)
{
    if (BotLifeShelledGround(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))
    {
        if (t.resting && bot->IsSitState())
            bot->SetStandState(UNIT_STAND_STATE_STAND);
        t.resting = false;
        return false;
    }
    bool const usesMana = bot->GetPowerType() == POWER_MANA && bot->GetMaxPower(POWER_MANA) > 0;
    auto manaPct = [bot]() { return 100.0f * bot->GetPower(POWER_MANA) / bot->GetMaxPower(POWER_MANA); };
    if (!t.resting)
    {
        if (bot->GetHealthPct() >= 50.0f && (!usesMana || manaPct() >= 30.0f))
            return false;
        t.resting = true;
        t.lastRegen = now;
        bot->StopMoving();
        bot->SetStandState(UNIT_STAND_STATE_SIT);
        return true;
    }
    if (now - t.lastRegen >= 1000)
    {
        t.lastRegen = now;
        bot->ModifyHealth(int32(bot->GetMaxHealth() * 0.07f));
        if (usesMana)
            bot->ModifyPower(POWER_MANA, int32(bot->GetMaxPower(POWER_MANA) * 0.07f));
    }
    if (bot->GetHealthPct() >= 95.0f && (!usesMana || manaPct() >= 90.0f))
    {
        t.resting = false;
        bot->SetStandState(UNIT_STAND_STATE_STAND);
        return false;
    }
    if (!bot->IsSitState())
        bot->SetStandState(UNIT_STAND_STATE_SIT);
    return true;
}

void BotLifeMgr::Think(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    if (t.state != BotLifeState::IDLE && t.stateUntil && now >= t.stateUntil)
    {
        if (t.state == BotLifeState::TOWN)
        {
            EndTownVisit(bot, t, now);
            return;
        }
        QuestTimeout(bot, t, now);
        SetState(bot, t, BotLifeState::IDLE, now, 0);
    }
    // level/zone fit: a bot that does not belong in its zone moves to one that fits (BotLife.RelocateForLevel)
    if (_relocate && now >= t.nextZoneCheck && t.state != BotLifeState::TOWN)
    {
        t.nextZoneCheck = now + urand(60000, 120000);
        if (!ZoneFitsLevel(bot) && RelocateForLevel(bot))
        {
            SetState(bot, t, BotLifeState::IDLE, now, 0);
            return;
        }
    }
    if (t.state == BotLifeState::IDLE)
        DecideNext(botAI, t, now);
    else
        QuestThink(botAI, t, now);
}

// An idle bot: time for the town (repair, guild bank, auction house, crafting) or for a dig?
void BotLifeMgr::DecideNext(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    if (_townVisits && bot->GetLevel() >= 10)
    {
        if (!t.nextTownVisit)
            t.nextTownVisit = now + urand(5, _townMinutesMax) * MINUTE * IN_MILLISECONDS;   // spread the first visits
        // full bags bring the visit forward, but not within half an hour of the last one (bags that a
        // visit could not empty would send the bot straight back)
        // broken gear brings it forward too, with the same half hour between visits (a bot that cannot pay would loop)
        else if ((now >= t.nextTownVisit
            || ((!t.lastTownEnd || now - t.lastTownEnd >= 30 * MINUTE * IN_MILLISECONDS) && (BagsFullOfMaterials(bot) || NeedsRepair(bot))))
            && StartTownVisit(bot, t, now))
            return;
    }
    if (QuestBand(bot) && QuestDecide(bot, t, now))
        return;
    if (_professions && _archaeology && bot->HasSkill(SKILL_ARCHAEOLOGY))
    {
        if (!t.nextDig)
            t.nextDig = now + urand(1, _digMinutes) * MINUTE * IN_MILLISECONDS;   // spread the first trips
        else if (now >= t.nextDig && StartDig(bot, t, now))
            return;
    }
}

bool BotLifeMgr::Act(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    t.wantMount = false;
    bool result = t.taxiPhase == 1 ? TaxiWalkTick(bot, t, now) : ActState(botAI, t, now);
    if (t.wantMount)
        t.lastWantMount = now;
    else if (result && bot->IsMounted() && now - t.lastWantMount > 4000)
        Dismount(bot);
    return result;
}

bool BotLifeMgr::ActState(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    switch (t.state)
    {
        case BotLifeState::TOWN:
            if (t.hasDest && !Arrived(bot, t))
            {
                Travel(bot, t, now);
                if (!t.hasDest)                 // stuck: another NPC
                    PickTownSpot(bot, t, true);
                return true;
            }
            if (t.repairStage < 2 && !(_guildBank && bot->GetGuildId()) && NeedsRepair(bot, 100))
            {
                // any damage: a visit repairs everything, like the old silent repair. The spots are all kinds of town NPCs; when no
                // armorer is within 30 yd of this one the bot walks to the nearest armorer of the town (one try per spot).
                if (t.repairStage == 0)
                {
                    t.repairStage = 1;
                    if (!RepairAtVendor(bot, 30.0f, 100))
                        if (Creature* armorer = FindArmorer(bot, 150.0f))
                        {
                            t.repairStage = 2;
                            float angle = frand(0.0f, 2 * float(M_PI));
                            SetDest(t, armorer->GetMapId(), armorer->GetPositionX() + std::cos(angle) * 2.5f, armorer->GetPositionY() + std::sin(angle) * 2.5f, armorer->GetPositionZ(), 3.0f);
                            return true;
                        }
                }
            }
            else if (t.repairStage == 2)
            {
                t.repairStage = 3;
                RepairAtVendor(bot, 30.0f, 100);
            }
            if (!t.townWaitUntil)
            {
                bot->StopMoving();
                t.townWaitUntil = now + urand(15, 60) * IN_MILLISECONDS;
                if (_emotes && urand(0, 99) < 25)
                    bot->HandleEmoteCommand(urand(0, 1) ? EMOTE_ONESHOT_TALK : EMOTE_ONESHOT_POINT);
            }
            if (!t.forgeVisited)
            {
                t.forgeVisited = true;
                if (_professions && t.craftsLeft && GoToForge(bot, t))
                {
                    t.townWaitUntil = 0;
                    return true;
                }
            }
            // crafting with full bags: first the town business (guild bank, auction house) to make room
            if (!t.craftSupplied && !t.townBusinessDone && t.craftsLeft && BagsFullOfMaterials(bot)
                && ((bot->GetGuildId() && _guildBank) || _auctions))
            {
                t.townBusinessDone = true;
                QueueTownBusiness(bot->GetGUID());
                t.craftSupplyAt = now + 4000;
                if (t.townWaitUntil < now + 12000)
                    t.townWaitUntil = now + 12000;
                return true;
            }
            if (!t.craftSupplied && now < t.craftSupplyAt)
                return true;
            if (!t.craftSupplied)
            {
                t.craftSupplied = true;
                if (_professions && _guildBank && bot->GetGuildId() && t.craftsLeft)
                {
                    QueueCraftSupply(bot->GetGUID());
                    t.nextCraft = now + 3000;
                    if (t.townWaitUntil < now + 8000)
                        t.townWaitUntil = now + 8000;
                    return true;
                }
            }
            if (CraftBusiness(botAI, t, now))
            {
                if (t.townWaitUntil < now + 5000)
                    t.townWaitUntil = now + 5000;
                return true;
            }
            if (!t.townBusinessDone && ((bot->GetGuildId() && _guildBank) || _auctions))
            {
                t.townBusinessDone = true;
                QueueTownBusiness(bot->GetGUID());
            }
            if (now >= t.townWaitUntil)
            {
                t.townWaitUntil = 0;
                if (t.repairStage != 2)
                    t.repairStage = 0;
                PickTownSpot(bot, t, true);
            }
            return true;
        case BotLifeState::GO_GRIND:        // a plain travel order ('.botlife taxi test')
            if (Travel(bot, t, now))
                return true;
            SetState(bot, t, BotLifeState::IDLE, now, 0);
            return false;
        case BotLifeState::DIG:
            return DigBusiness(botAI, t, now);
        default:
            return QuestAct(botAI, t, now);
    }
}

void BotLifeMgr::QueueCombatStop(Player* member)
{
    if (member && GET_PLAYERBOT_AI(member))
        Info(member).combatStopQueued = true;
}

void BotLifeMgr::CombatPotion(Player* bot, BotLifeInfo& t, uint32 now)
{
    if (now < t.nextPotion || bot->GetHealthPct() >= 35.0f || !bot->IsAlive())
        return;
    uint32 level = bot->GetLevel();
    uint32 spell = level >= 85 ? 105708     // Master Healing Potion
        : level >= 80 ? 78989                 // Mythical Healing Potion
        : level >= 70 ? 43185                 // Runic Healing Potion
        : level >= 55 ? 28495                 // Super Healing Potion
        : level >= 45 ? 17534                 // Major Healing Potion
        : level >= 35 ? 4042                  // Superior Healing Potion
        : level >= 21 ? 2024                  // Greater Healing Potion
        : level >= 12 ? 441                   // Healing Potion
        : 439;                                // Minor Healing Potion
    t.nextPotion = now + 60000;
    bot->CastSpell(bot, spell, true);
    Count(BLC_POTION);
}

bool BotLifeMgr::CombatSelfHeal(Player* bot, BotLifeInfo& t, uint32 now)
{
    if (now < t.nextSelfHeal || bot->GetHealthPct() >= 45.0f || bot->HasUnitState(UNIT_STATE_CASTING) || !bot->IsAlive())
        return false;
    static std::unordered_map<uint8, std::vector<uint32>> const heals = {
        { CLASS_PRIEST,  { 2061, 2050 } },      // Flash Heal, Heal
        { CLASS_DRUID,   { 8936, 5185 } },      // Regrowth, Healing Touch
        { CLASS_SHAMAN,  { 8004, 331 } },       // Healing Surge, Healing Wave
        { CLASS_PALADIN, { 19750, 85673 } },    // Flash of Light, Word of Glory
        { CLASS_MONK,    { 116694 } } };        // Surging Mist
    auto it = heals.find(bot->GetClass());
    if (it == heals.end())
        return false;
    t.nextSelfHeal = now + 4000;
    for (uint32 spell : it->second)
    {
        if (!bot->HasSpell(spell) || bot->HasSpellCooldown(spell))
            continue;
        // druids in cat / bear form would have to shift out first; leave those to the potion
        if (bot->GetShapeshiftForm() != FORM_NONE && bot->GetShapeshiftForm() != FORM_MOONKIN && bot->GetShapeshiftForm() != FORM_TREE)
            return false;
        bot->StopMoving();
        uint32 hpBefore = bot->GetHealth();
        bot->CastSpell(bot, spell, false);
        if (bot->IsNonMeleeSpellCasted(false) || bot->GetHealth() > hpBefore)
        {
            Count(BLC_SELF_HEAL);
            return true;
        }
    }
    return false;
}

// A fight whose victim reaches no new lowest health for a minute is dropped. Covers bots without a group and the members
// (leader and followers) of a bots-only open-world party; groups with a real player and instance parties are left alone.
static bool FruitlessFightApplies(Player* bot, BotLifeInfo const& t)
{
    Group* group = bot->GetGroup();
    if (!group)
        return true;
    if (t.party != BOTLIFE_PARTY_WORLD)
        return false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = member ? GET_PLAYERBOT_AI(member) : nullptr;
        if (!memberAI || memberAI->IsRealPlayer() || memberAI->HasRealPlayerMaster())
            return false;
    }
    return true;
}

bool BotLifeMgr::DropFruitlessFight(Player* bot, BotLifeInfo& t, uint32 now)
{
    // A fight that goes nowhere blocks every other order: a mob out of reach, one that cannot be hurt, one an NPC is already
    // fighting. Nothing moves for a minute: drop it, leave it alone.
    if (Unit* fightTarget = bot->GetVictim())
    {
        if (fightTarget->GetTypeId() == TYPEID_UNIT && FruitlessFightApplies(bot, t) && !bot->GetMap()->Instanceable())
        {
            float const victimHp = fightTarget->GetHealthPct();
            float const botHp = bot->GetHealthPct();
            uint32 const lastSeen = t.fightSeen;
            t.fightSeen = now;
            // only progress on the victim counts: a bot that stands out of reach loses a little health and regenerates it
            // again, and that kept the timer running for good
            // and only a new lowest health is progress: a monster that heals itself, or one that is healed while a tank
            // spec scratches it, moves up and down for hours (four bots stood in such a fight from login on)
            // another victim alone is no progress: a tank that turns from one monster to the next and back never ran out
            // of time. The clock starts anew when there was no fight just before, or when the last victim died.
            bool const sameVictim = fightTarget->GetGUID() == t.fightVictim;
            bool fresh = now - lastSeen > 10000;
            if (!sameVictim && !fresh)
            {
                Unit* const last = t.fightVictim.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*bot, t.fightVictim);
                fresh = !last || !last->IsAlive();
            }
            if (!sameVictim || fresh)
            {
                t.fightVictim = fightTarget->GetGUID();
                t.fightVictimHp = victimHp;
                t.fightBotHp = botHp;
                if (fresh)
                    t.fightSince = now;
            }
            else if (victimHp <= t.fightVictimHp - 1.0f)
            {
                t.fightVictimHp = victimHp;
                t.fightBotHp = botHp;
                t.fightSince = now;
            }
            if (now - t.fightSince > 60000)
            {
                BL_LOG_INFO("playerbots", "BotLife: {} drops a fruitless fight with {} ({}) at {:.0f} yd, its health {:.0f}%, left alone for 5 minutes",
                    bot->GetName(), fightTarget->GetName(), fightTarget->GetEntry(), bot->GetDistance(fightTarget), victimHp);
                t.avoidCreature[fightTarget->GetEntry()] = now + 5 * MINUTE * IN_MILLISECONDS;
                t.fightVictim = ObjectGuid::Empty;
                t.ignoreTargetsUntil = now + 30000;
                // a bot on its own remembers the creature (LeaveDroppedFight); a second drop of the same kind while
                // the first is still remembered means that walking away did not help: no second walk
                if (!bot->GetGroup())
                {
                    uint32 const until = now + 5 * MINUTE * IN_MILLISECONDS;
                    bool const again = !t.droppedFoe.IsEmpty() && now < t.droppedFoeUntil && t.droppedFoe.GetEntry() == fightTarget->GetEntry();
                    t.droppedFoeUntil = again ? std::max(t.droppedFoeUntil, until) : until;
                    t.droppedFoe = fightTarget->GetGUID();
                    t.droppedFoeStage = again ? 2 : 0;
                    t.droppedFoeDeadline = now;
                }
                bot->AttackStop();
                bot->CombatStop(false);
                return true;
            }
        }
    }
    else
        t.fightVictim = ObjectGuid::Empty;
    return false;
}

