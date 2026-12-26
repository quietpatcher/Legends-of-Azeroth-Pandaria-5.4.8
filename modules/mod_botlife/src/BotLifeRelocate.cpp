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
 * BotLife: moving a bot to an area that fits its level (RelocateForLevel) and the grind spots it picks from.
 *
 * off by default (BotLife.RelocateForLevel = 0). The playerbots engine of this core places bots
 * for their level itself; the caller in Think() only runs when the key is on. No walkers, no die loop memory (the engine
 * revives), no quest engine.
 */

#include "BotLife.h"
#include "BotLifeCompat.h"
#include "DBCStores.h"
#include "DatabaseEnv.h"
#include "Group.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Random.h"
#include "Timer.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr uint32 MAX_BOTLIFE_LEVEL = 93;

    bool IsEnemyTerritoryOf(Player* bot, uint32 zoneId)
    {
        if (!zoneId)
            return false;
        AreaTableEntry const* area = sAreaTableStore.LookupEntry(zoneId);
        if (!area)
            return false;
        return bot->GetTeam() == ALLIANCE ? area->team == 4 : area->team == 2;
    }

    float Dist2d(float ax, float ay, float bx, float by)
    {
        return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
    }
}

// Grind spots per map and level, from the plain hostile creature spawns (LoadCaches has read them) and the curated farm
// spots of the playerbots database.
void BotLifeMgr::LoadGrindSpots()
{
    _grind.clear();
    uint32 grindCount = 0;
    for (auto const& cs : _creatureSpawns)
    {
        CreatureTemplate const* ct = sObjectMgr->GetCreatureTemplate(cs.first);
        if (!ct || ct->rank != CREATURE_ELITE_NORMAL || !ct->lootid || ct->npcflag)
            continue;
        if (ct->type == CREATURE_TYPE_CRITTER || ct->type == CREATURE_TYPE_NON_COMBAT_PET || ct->type == CREATURE_TYPE_TOTEM)
            continue;
        if (ct->unit_flags & (UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_IMMUNE_TO_PC))
            continue;
        if (ct->minlevel < 1 || ct->maxlevel > MAX_BOTLIFE_LEVEL || ct->minlevel > ct->maxlevel)
            continue;
        FactionTemplateEntry const* ft = sFactionTemplateStore.LookupEntry(ct->faction);
        if (!ft || (!ft->IsHostileToPlayers() && !ft->IsNeutralToAll()))
            continue;
        for (BotLifeSpawn const& s : cs.second)
        {
            auto& levels = _grind[s.map];
            if (levels.empty())
                levels.resize(MAX_BOTLIFE_LEVEL + 1);
            BotLifeGrindSpot spot;
            spot.x = s.x;
            spot.y = s.y;
            spot.z = s.z;
            spot.zone = s.zone;
            spot.faction = ct->faction;
            levels[ct->minlevel].push_back(spot);
            if (ct->maxlevel != ct->minlevel)
                levels[ct->maxlevel].push_back(spot);
            ++grindCount;
        }
    }
    // farm spots from the playerbots database (curated), valid for their whole level range
    if (QueryResult result = PlayerbotsDatabase.Query("SELECT z.MapId, z.ZoneId, s.X, s.Y, s.Z, s.MinLevel, s.MaxLevel, s.TeamsDisabled "
        "FROM playerbot_farming_spot s JOIN playerbot_farming_zone z ON z.ZoneId = s.ZoneId"))
    {
        do
        {
            Field* f = result->Fetch();
            uint32 map = f[0].GetUInt32();
            uint32 minL = std::max<uint32>(1, f[5].GetUInt32());
            uint32 maxL = std::min<uint32>(MAX_BOTLIFE_LEVEL, f[6].GetUInt32());
            if (minL > maxL || maxL - minL > 15)
                continue;
            auto& levels = _grind[map];
            if (levels.empty())
                levels.resize(MAX_BOTLIFE_LEVEL + 1);
            BotLifeGrindSpot spot;
            spot.zone = uint16(f[1].GetUInt32());
            spot.x = f[2].GetFloat();
            spot.y = f[3].GetFloat();
            spot.z = f[4].GetFloat();
            spot.teamDisabled = f[7].GetUInt32();
            for (uint32 l = minL; l <= maxL; ++l)
                levels[l].push_back(spot);
        } while (result->NextRow());
    }
    BL_LOG_INFO("server.loading", ">> BotLife (module): {} grind spots on {} maps", grindCount, _grind.size());
}

// The death knight starting chain is the work of the playerbots engine here.
bool BotLifeMgr::DeathKnightChainOpen(Player* /*bot*/) const
{
    return false;
}

void BotLifeMgr::DeathKnightChainWatch(Player* /*bot*/, BotLifeInfo& /*t*/, uint32 /*now*/)
{
}

uint32 BotLifeMgr::MapPopulation(uint32 mapId) const
{
    switch (mapId)
    {
        case 0:   return _mapPop[0].load(std::memory_order_relaxed);
        case 1:   return _mapPop[1].load(std::memory_order_relaxed);
        case 530: return _mapPop[2].load(std::memory_order_relaxed);
        case 571: return _mapPop[3].load(std::memory_order_relaxed);
        case 870: return _mapPop[4].load(std::memory_order_relaxed);
        case 1064: return _mapPop[5].load(std::memory_order_relaxed);
        default:  return 0;
    }
}

void BotLifeMgr::AdjustMapPopulation(uint32 mapId, int32 delta)
{
    int idx = mapId == 0 ? 0 : mapId == 1 ? 1 : mapId == 530 ? 2 : mapId == 571 ? 3 : mapId == 870 ? 4 : mapId == 1064 ? 5 : -1;
    if (idx < 0)
        return;
    if (delta < 0)
    {
        uint32 cur = _mapPop[idx].load(std::memory_order_relaxed);
        while (cur && !_mapPop[idx].compare_exchange_weak(cur, cur - 1, std::memory_order_relaxed)) { }
    }
    else
        _mapPop[idx].fetch_add(uint32(delta), std::memory_order_relaxed);
}

// the continent of a level band, the same bands RelocateForLevel picks a spot on
bool BotLifeMgr::MapFitsLevel(uint32 map, uint32 level) const
{
    if (level < 58)
        return map == 0 || map == 1;
    if (level < 68)
        return map == 530;
    if (level < 80)
        return map == 571;
    if (level < 85)
        return map == 0 || map == 1 || map == 646;
    return map == 870 || map == 1064;
}

bool BotLifeMgr::ZoneFitsLevel(Player* bot) const
{
    // scripted/phased starting-zone maps (Ebon Hold, Wandering Isle, Gilneas, Lost Isles): bots cannot progress there
    switch (bot->GetMapId())
    {
        case 860:
            // the Wandering Isle is mostly plain phase 1: a pandaren without a faction quests there first
            if (_pandarenIsle && bot->GetRace() == RACE_PANDAREN_NEUTRAL && bot->GetLevel() < 10)
                break;
            return false;
        case 609:
            return DeathKnightChainOpen(bot);
        case 654: case 648:
            return false;
        default:
            break;
    }
    if (IsEnemyTerritoryOf(bot, bot->GetZoneId()))
        return false;
    // a bot alone in a dungeon or raid (its party is not restored after a restart) stays there for good
    if (bot->GetMap()->Instanceable() && !bot->InBattleground() && !bot->GetGroup())
        return false;
    int32 level = bot->GetLevel();
    if (!MapFitsLevel(bot->GetMapId(), uint32(level)))
        return false;
    auto it = _zoneLevels.find(bot->GetZoneId());
    if (it == _zoneLevels.end())
        return true;
    // a starter area (band up to level 6) is left two levels above its band, not six
    if (level > int32(it->second.high) + (it->second.high <= 6 ? 2 : 6))
        return false;
    if (level + 4 < int32(it->second.low))
        return false;
    return true;
}

// where a low-level bot belongs - the start area of its race. Goblins and worgen start on a map of their own that bots
// skip (Kezan, Gilneas): the start area of the orcs / the night elves instead.
bool BotLifeMgr::HomeStart(Player* bot, uint32& map, float& x, float& y) const
{
    uint8 race = bot->GetRace();
    if (race == RACE_GOBLIN)
        race = RACE_ORC;
    else if (race == RACE_WORGEN)
        race = RACE_NIGHTELF;
    PlayerInfo const* info = sObjectMgr->GetPlayerInfo(race, bot->GetClass());
    if (!info || info->mapId == 609)
        info = sObjectMgr->GetPlayerInfo(race, CLASS_WARRIOR);   // a class the stand-in race does not have, or a death knight
    if (!info || info->mapId == 648 || info->mapId == 654 || info->mapId == 860 || info->mapId == 609)
        return false;
    map = info->mapId;
    x = info->positionX;
    y = info->positionY;
    return true;
}

bool BotLifeMgr::RelocateForLevel(Player* bot)
{
    uint32 now = getMSTime();
    if (now - _relocateRefill > 500)
    {
        _relocateTokens = std::min<uint32>(_relocateTokens + (now - _relocateRefill) / 500, 40);
        _relocateRefill = now;
    }
    if (!_relocateTokens)
        return false;

    BotLifeInfo& info = Info(bot);
    uint32 level = bot->GetLevel();
    FactionTemplateEntry const* homeFaction = bot->GetFactionTemplateEntry();
    // a pull-out of a die loop: no spot within the radius of the place that kept killing
    BotLifeInfo const* avoid = info.dieLoopUntil && now < info.dieLoopUntil ? &info : nullptr;
    auto nearDieLoop = [&](uint32 spotMap, BotLifeGrindSpot const& spot)
    {
        return avoid && avoid->dieLoopMap == spotMap && Dist2d(avoid->dieLoopX, avoid->dieLoopY, spot.x, spot.y) < _dieLoopRadius;
    };
    // below level 10 first a spot near the start area of the bot's race
    uint32 homeMap = 0;
    float hx = 0.0f, hy = 0.0f;
    if (level < _homeStartLevel && !(bot->GetMapId() == 860 && bot->GetRace() == RACE_PANDAREN_NEUTRAL)
        && HomeStart(bot, homeMap, hx, hy))
    {
        auto mapIt = _grind.find(homeMap);
        if (mapIt != _grind.end() && mapIt->second.size() > level && !mapIt->second[level].empty())
        {
            std::vector<BotLifeGrindSpot> const& spots = mapIt->second[level];
            for (uint32 attempt = 0; attempt < 40; ++attempt)
            {
                BotLifeGrindSpot const& spot = spots[urand(0, spots.size() - 1)];
                if (Dist2d(hx, hy, spot.x, spot.y) > 2500.0f || nearDieLoop(homeMap, spot))
                    continue;
                if ((spot.teamDisabled && spot.teamDisabled == bot->GetTeam()) || IsEnemyTerritoryOf(bot, spot.zone))
                    continue;
                if (spot.faction && homeFaction)
                    if (FactionTemplateEntry const* ft = sFactionTemplateStore.LookupEntry(spot.faction))
                        if (ft->IsFriendlyTo(*homeFaction))
                            continue;
                auto zl = _zoneLevels.find(spot.zone);
                if (zl != _zoneLevels.end() && (int32(level) > int32(zl->second.high) + 6 || int32(level) + 4 < int32(zl->second.low)))
                    continue;
                --_relocateTokens;
                Count(BLC_RELOCATE);
                if (homeMap != bot->GetMapId() && FerryPlan(bot, info, homeMap, spot.x, spot.y, spot.z, now))
                    return true;
                AdjustMapPopulation(bot->GetMapId(), -1);
                AdjustMapPopulation(homeMap, +1);
                if (_taxi)
                    TaxiLearnNearest(bot, homeMap, spot.x, spot.y, spot.z);
                bot->TeleportTo(homeMap, spot.x, spot.y, spot.z + 0.5f, frand(0.0f, 2 * float(M_PI)));
                return true;
            }
        }
    }
    std::vector<uint32> maps;
    // a pandaren without a faction stays on the Wandering Isle until level 10
    if (_pandarenIsle && bot->GetMapId() == 860 && bot->GetRace() == RACE_PANDAREN_NEUTRAL && level < 10)
        maps = { 860 };
    else if (level < 58)
        maps = { 0, 1 };
    else if (level < 68)
        maps = { 530 };
    else if (level < 80)
        maps = { 571 };
    else if (level < 85)
        maps = { 0, 1 };
    else if (level < 90 || MapPopulation(1064) >= 150)
        maps = { 870 };
    else
        maps = { 870, 1064 };   // the Isle of Thunder takes some level-90 bots off Pandaria (capped at 150)
    // stay on the current map when it has a fitting area
    if (std::find(maps.begin(), maps.end(), bot->GetMapId()) != maps.end())
        maps.insert(maps.begin(), bot->GetMapId());
    // with two fitting continents take the less crowded one first
    if (maps.size() > 1)
        std::stable_sort(maps.begin(), maps.end(), [this](uint32 a, uint32 b) { return MapPopulation(a) < MapPopulation(b); });

    FactionTemplateEntry const* botFaction = bot->GetFactionTemplateEntry();
    for (uint32 map : maps)
    {
        auto mapIt = _grind.find(map);
        if (mapIt == _grind.end() || mapIt->second.size() <= level)
            continue;
        std::vector<BotLifeGrindSpot> const& spots = mapIt->second[level];
        if (spots.empty())
            continue;
        for (uint32 attempt = 0; attempt < 25; ++attempt)
        {
            BotLifeGrindSpot const& spot = spots[urand(0, spots.size() - 1)];
            if (spot.teamDisabled && spot.teamDisabled == bot->GetTeam())
                continue;
            if (nearDieLoop(map, spot))
                continue;
            if (IsEnemyTerritoryOf(bot, spot.zone))
                continue;
            if (spot.faction && botFaction)
                if (FactionTemplateEntry const* ft = sFactionTemplateStore.LookupEntry(spot.faction))
                    if (ft->IsFriendlyTo(*botFaction))
                        continue;
            auto zl = _zoneLevels.find(spot.zone);
            if (zl != _zoneLevels.end() && (int32(level) > int32(zl->second.high) + 6 || int32(level) + 4 < int32(zl->second.low)))
                continue;
            --_relocateTokens;
            Count(BLC_RELOCATE);
            if (_debug)
                BL_LOG_INFO("playerbots", "BotLife {} (lvl {}): zone {} does not fit, relocating to map {} zone {}",
                    bot->GetName(), level, bot->GetZoneId(), map, spot.zone);
            if (map != bot->GetMapId() && FerryPlan(bot, info, map, spot.x, spot.y, spot.z, now))
                return true;   // by boat or zeppelin; FerryFinish teleports to the spot at the end
            AdjustMapPopulation(bot->GetMapId(), -1);
            AdjustMapPopulation(map, +1);
            if (_taxi)
                TaxiLearnNearest(bot, map, spot.x, spot.y, spot.z);
            bot->TeleportTo(map, spot.x, spot.y, spot.z + 0.5f, frand(0.0f, 2 * float(M_PI)));
            return true;
        }
    }
    return false;
}
