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
 * BotLife: parties of random bots of the quest engine. A party has a bot leader that keeps living its bot life (travel, quests);
 * the members follow and assist the leader, loot, rest and share the leader's quests. Parties are formed and disbanded on the
 * world thread (map threads idle).
 */

#include "BotLife.h"
#include "BotLifeCompat.h"

#include "Creature.h"
#include "Group.h"
#include "GroupMgr.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include "QuestDef.h"
#include "Random.h"
#include "RandomPlayerbotMgr.h"
#include "Timer.h"
#include "Config.h"
#include "DatabaseEnv.h"
#include "GameTime.h"
#include "InstanceScript.h"
#include "MoveSpline.h"
#include "PathGenerator.h"
#include "DisableMgr.h"
#include "MMapFactory.h"
#include "World.h"
#include "ServerFacade.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <sstream>
#include <random>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

// a player in contact with lava or slime: whoever gets up or is summoned next to it burns within seconds
static bool InLavaOrSlime(Player const* p)
{
    return (p->GetMap()->GetLiquidStatus(p->GetPhaseMask(), p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(),
        MAP_LIQUID_TYPE_MAGMA | MAP_LIQUID_TYPE_SLIME, nullptr, p->GetCollisionHeight()) & MAP_LIQUID_STATUS_IN_CONTACT) != 0;
}

static bool OnShelledGround(Player const* p)
{
    return BotLifeShelledGround(p->GetMapId(), p->GetPositionX(), p->GetPositionY(), p->GetPositionZ());
}

namespace
{
    constexpr float PARTY_GATHER_DIST = 45.0f;       // leader waits when a member is further away
    constexpr float PARTY_FAR_DIST = 200.0f;         // member is summoned after being this far for a while
    constexpr float PARTY_FORM_DIST = 500.0f;        // world party: members are looked for this near
    constexpr float PARTY_SHARE_DIST = 100.0f;
    constexpr uint32 PARTY_CHECK_MS = 30000;
    constexpr uint32 PARTY_APART_MS = 5 * MINUTE * IN_MILLISECONDS;     // this long too far away: the member leaves
    constexpr uint32 PARTY_NOTHING_MS = 3 * MINUTE * IN_MILLISECONDS;   // this long no quest in common: the member leaves
    constexpr uint32 PARTY_NO_GAIN_MS = 8 * MINUTE * IN_MILLISECONDS;   // nothing handed in, no objective moved: it ends
    constexpr uint32 PARTY_PAUSE_MS = 10 * MINUTE * IN_MILLISECONDS;    // before a bot joins another one
    constexpr uint32 PARTY_MAX_WAIT_MS = 25000;
    constexpr uint32 PARTY_MAX_NEW_PER_TICK = 6;

    std::mt19937& PartyRng()
    {
        static std::mt19937 rng(std::random_device{}());   // world thread only
        return rng;
    }

    bool IsSoloCandidate(Player* bot)
    {
        if (!bot || !bot->IsInWorld() || !bot->GetSession() || bot->GetGroup())
            return false;
        if (!bot->IsAlive() || bot->IsInCombat() || bot->IsBeingTeleported() || bot->IsInFlight() || bot->InBattleground()
            || bot->GetVehicle() || !sBotLife->QuestBand(bot))   // the bots of the quest engine only
            return false;
        Map* map = bot->GetMap();
        if (!map || map->Instanceable())
            return false;
        PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
        if (!botAI || botAI->IsRealPlayer() || botAI->HasRealPlayerMaster() || sBotLife->Info(bot).party)
            return false;
        uint32 const pause = sBotLife->Info(bot).partyPauseUntil;
        if (pause && int32(getMSTime() - pause) < 0)
            return false;
        return sRandomPlayerbotMgr->IsRandomBot(bot);
    }

    void ResetPartyState(Player* bot)
    {
        PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
        if (!botAI)
            return;
        BotLifeInfo& t = sBotLife->Info(bot);
        t.party = BOTLIFE_PARTY_NONE;
        t.partyWaitSince = 0;
        t.partyShareAt = 0;
        t.state = BotLifeState::IDLE;
        t.hasDest = false;
        t.path.clear();
        t.pathIdx = 0;
        t.questId = 0;
        t.npcEntry = 0;
        t.nextThink = 0;
        t.dungeonTarget = 0;
        t.dungeonTargetSince = 0;
        t.dungeonEngageSince = 0;
        t.dungeonSkip.clear();
        t.dungeonDone = false;
        t.dungeonKills = 0;
        t.dungeonBosses = 0;
        t.ResetDungeonExtras();
    }

    // back to a solo random bot
    void ReleaseBot(Player* bot)
    {
        ResetPartyState(bot);
        if (PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot))
        {
            // its own quests waited while the party did those of the leader: the time-out of a quest starts again
            for (auto& started : sBotLife->Info(bot).questStarted)
                started.second = getMSTime();
            botAI->SetMaster(nullptr);
            botAI->ResetStrategies();
        }
    }
}

// ---------------------------------------------------------------------------------------------
// world thread

// A bot that left its party (dungeon finder, group removed) must not keep the party state: with it, a tank does not lead and a healer
// does not resurrect in a dungeon finder group. A player who is now its master keeps that role.
void BotLifeMgr::DropPartyState(Player* bot)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI || !Info(bot).party)
        return;
    BL_LOG_INFO("playerbots", "BotLife: {} drops the state of its former bot party (type {}, {})", bot->GetName(),
        uint32(Info(bot).party), bot->GetGroup() ? (bot->GetGroup()->isLFGGroup() ? "now in a dungeon finder group" : "now in a group") : "now without a group");
    if (botAI->HasRealPlayerMaster())
        ResetPartyState(bot);
    else
        ReleaseBot(bot);
}

void BotLifeMgr::PartyUpdate(uint32 now)
{
    if (!_partiesEnabled && !_dungeonsEnabled && !_raidsEnabled)
        return;

    // 1. maintain the existing parties
    uint32 members = 0;
    for (auto it = _parties.begin(); it != _parties.end();)
    {
        BotLifeParty& party = it->second;
        Group* group = sGroupMgr->GetGroupByGUID(it->first);
        if (!group)
        {
            for (ObjectGuid const& guid : party.members)
                if (Player* member = ObjectAccessor::FindConnectedPlayer(guid))
                {
                    if (!member->GetGroup())
                        ReleaseBot(member);
                    else if (member->GetGroup()->isLFGGroup())
                        DropPartyState(member);   // the party broke up when the dungeon finder took a member
                }
            it = _parties.erase(it);
            continue;
        }

        // a member that left by any other way (dungeon finder proposal, leave or uninvite) is forgotten
        party.members.erase(std::remove_if(party.members.begin(), party.members.end(), [&](ObjectGuid const& guid)
        {
            if (group->IsMember(guid))
                return false;
            if (Player* member = ObjectAccessor::FindConnectedPlayer(guid))
                DropPartyState(member);
            party.farSince.erase(guid);
            party.origin.erase(guid);
            return true;
        }), party.members.end());

        // a real player joined: the party is theirs now, bot life lets go
        bool realPlayer = false;
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
        {
            Player* member = ObjectAccessor::FindConnectedPlayer(slot.guid);
            PlayerbotAI* memberAI = member ? GET_PLAYERBOT_AI(member) : nullptr;
            if (member && (!memberAI || memberAI->IsRealPlayer()))
                realPlayer = true;
        }
        if (realPlayer)
        {
            for (ObjectGuid const& guid : party.members)
                if (Player* member = ObjectAccessor::FindConnectedPlayer(guid))
                    if (PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member))
                        Info(member).party = BOTLIFE_PARTY_NONE;
            it = _parties.erase(it);
            continue;
        }

        Player* leader = ObjectAccessor::FindConnectedPlayer(group->GetLeaderGUID());
        bool disband = !leader || !leader->IsInWorld() || group->GetMembersCount() < 2 || leader->GetGUID() != party.leader;
        if (!disband && party.type != BOTLIFE_PARTY_WORLD)
        {
            // dungeon / raid: resurrect, regroup, wipes, cleared or out of time
            if (!party.until || MaintainInstanceParty(group, party, leader, now))
                disband = true;
            else
            {
                members += group->GetMembersCount();
                ++it;
                continue;
            }
        }
        char const* reason = "leader gone";
        if (!disband && now >= party.until && !leader->IsInCombat())
        {
            disband = true;
            reason = "time is up";
        }
        if (!disband)
        {
            reason = PartyCheckWorld(group, party, leader, now);
            if (!reason)
            {
                members += group->GetMembersCount();
                ++it;
                continue;
            }
        }
        if (_debug && party.type == BOTLIFE_PARTY_WORLD)
            BL_LOG_INFO("playerbots", "BotLife: party of {} ends after {} min: {}", leader ? leader->GetName() : std::string("-"),
                (now - party.formedAt) / MINUTE / IN_MILLISECONDS, reason);

        DisbandParty(it->first, party);
        it = _parties.erase(it);
    }

    if (now < _nextPartyForm)
        return;
    _nextPartyForm = now + 20000;

    DisbandOrphanGroups();

    // 2. dungeon and raid groups
    if (_dungeonsEnabled && _dungeonParties)
        FormInstanceParties(now, false);
    if (_raidsEnabled && _raidParties)
        FormInstanceParties(now, true);

    if (!_partiesEnabled)
        return;
    // 3. new parties up to the wanted share of the bots of the quest engine
    uint32 total = 0;
    for (auto const& pair : sRandomPlayerbotMgr->GetAllBots())
        if (pair.second && pair.second->IsInWorld() && QuestBand(pair.second))
            ++total;
    uint32 target = total * _partyShare / 100;
    if (members + 1 < target)
        FormWorldParties(now, target - members);
}

void BotLifeMgr::DisbandOrphanGroups()
{
    std::unordered_set<uint32> seen;
    std::vector<Group*> orphans;
    for (auto const& pair : sRandomPlayerbotMgr->GetAllBots())
    {
        Player* bot = pair.second;
        Group* group = bot ? bot->GetGroup() : nullptr;
        if (!group || !seen.insert(group->GetLowGUID()).second || _parties.count(group->GetLowGUID()))
            continue;
        if (group->isBGGroup() || group->isBFGroup() || group->isLFGGroup())
            continue;
        bool real = false;
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
        {
            Player* member = ObjectAccessor::FindConnectedPlayer(slot.guid);
            PlayerbotAI* memberAI = member ? GET_PLAYERBOT_AI(member) : nullptr;
            // offline members: only random bots are allowed to be dropped (a real player's group stays). The account decides:
            // a bot that has left the current rotation is still a bot, and its old group kept the online members idle for good.
            if (!member)
            {
                if (!sPlayerbotAIConfig->IsInRandomAccountList(sObjectMgr->GetPlayerAccountIdByGUID(slot.guid)))
                    real = true;
                continue;
            }
            if (!memberAI || memberAI->IsRealPlayer() || !sRandomPlayerbotMgr->IsRandomBot(member)
                || !QuestBand(member))   // left over from before a restart, not a group of the playerbots engine
                real = true;
        }
        if (!real)
            orphans.push_back(group);
    }

    for (Group* group : orphans)
    {
        std::vector<ObjectGuid> guids;
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            guids.push_back(slot.guid);
        group->Disband(true);
        for (ObjectGuid const& guid : guids)
            if (Player* member = ObjectAccessor::FindConnectedPlayer(guid))
                if (!member->GetGroup())
                    ReleaseBot(member);
        Count(BLC_ORPHAN_GROUP);
    }
}

void BotLifeMgr::RecordDungeonRun(BotLifeDungeon const& d, BotLifeParty const& party, Player* leader, char const* result, uint32 now)
{
    PlayerbotAI* leaderAI = leader ? GET_PLAYERBOT_AI(leader) : nullptr;
    uint32 bossesKilled = leaderAI ? sBotLife->Info(leader).dungeonBosses : 0;
    uint32 bossesTotal = d.bosses;
    BotLifeBossCount const count = CountBosses(d, leader);
    if (count.known)
    {
        BL_LOG_INFO("playerbots", "BotLife: boss count {} ({}): {} of {} down, the leader counted {} of {}, still alive: {}", d.name, result,
            count.down, count.total, bossesKilled, d.bosses, count.alive.empty() ? std::string("-") : count.alive);
        bossesKilled = count.down;
        bossesTotal = count.total;
    }
    if (!strcmp(result, "already-done"))
    {
        // neither a failed run nor a success
    }
    else if (!bossesKilled && strcmp(result, "cleared"))
        ++_dungeonRecord[d.id].first;
    else
        ++_dungeonRecord[d.id].second;
    std::string name = d.name;
    PlayerbotsDatabase.EscapeString(name);
    BotLifeExecute(BL_SQL("INSERT INTO botlife_dungeon_runs (ts, dungeon, name, raid, leader_level, result, kills, bosses, bosses_total, wipes, minutes) "
        "VALUES (UNIX_TIMESTAMP(), {}, '{}', {}, {}, '{}', {}, {}, {}, {}, {})", d.id, name, d.raid ? 1 : 0, leader ? uint32(leader->GetLevel()) : 0,
        result, leaderAI ? sBotLife->Info(leader).dungeonKills : 0, bossesKilled, bossesTotal, party.wipes,
        (now - party.formedAt) / MINUTE / IN_MILLISECONDS));
    // a run that left bosses standing is kept apart with their names: "cleared" only says that the last boss died
    if (count.known && count.down < count.total && strcmp(result, "already-done"))
    {
        std::string alive = count.alive.substr(0, 500);
        PlayerbotsDatabase.EscapeString(alive);
        BotLifeExecute(BL_SQL("INSERT INTO botlife_dungeon_missed (ts, dungeon, name, leader, result, bosses, bosses_total, alive) "
            "VALUES (UNIX_TIMESTAMP(), {}, '{}', '{}', '{}', {}, {}, '{}')", d.id, name, leader ? leader->GetName() : std::string(), result,
            count.down, count.total, alive));
    }
    LogRunEnd(d, party, leader, result);
}

bool BotLifeDungeonHandInPending(Player* leader);   // BotLifeDungeon.cpp
bool BotLifeFinalBossDown(Player* leader, uint32 dungeonId);   // BotLifeDungeon.cpp
bool BotLifeNaralexOpen(Player* leader);   // BotLifeDungeon.cpp
bool BotLifeAltarBossLeft(Player* leader, uint32 dungeonId);
bool BotLifeHasFinalBoss(uint32 dungeonId);   // BotLifeDungeon.cpp

struct NavMeshTile
{
    int x;
    int y;
    uint64 size;
};

// The navmesh tiles on disk per map. The directory holds thousands of files, so it is read once, at startup.
static std::unordered_map<uint32, std::vector<NavMeshTile>> const& NavMeshTiles()
{
    static std::unordered_map<uint32, std::vector<NavMeshTile>> const tiles = []
    {
        std::unordered_map<uint32, std::vector<NavMeshTile>> found;
        std::error_code error;
        for (auto const& file : std::filesystem::directory_iterator(sWorld->GetDataPath() + "mmaps", error))
        {
            uint32 mapId = 0;
            int x = 0, y = 0, end = 0;
            std::string const name = file.path().filename().string();
            if (sscanf(name.c_str(), "%4u_%2d_%2d.mmtile%n", &mapId, &x, &y, &end) == 3 && end == int(name.size()))
                found[mapId].push_back({ x, y, uint64(file.file_size(error)) });
        }
        return found;
    }();
    return tiles;
}

void BotLifeListNavMeshTiles()
{
    NavMeshTiles();
}

// The navmesh of a map is loaded tile by tile with its grids. A route through a part of the dungeon where nobody has been yet
// does not exist for the path search, and the leader gave its target up as unreachable. Only the navmesh is loaded here, no
// grids and no creatures. World thread: no map searches a path while the tiles are added.
static void LoadDungeonNavMesh(uint32 mapId)
{
    if (!DisableMgr::IsPathfindingEnabled(mapId))
        return;
    uint32 const start = getMSTime();
    auto const& tiles = NavMeshTiles();
    auto const ofMap = tiles.find(mapId);
    if (ofMap == tiles.end())
        return;
    uint32 loaded = 0;
    uint64 bytes = 0;
    for (NavMeshTile const& tile : ofMap->second)
        if (MMAP::MMapFactory::createOrGetMMapManager()->loadMap(mapId, tile.x, tile.y))
        {
            ++loaded;
            bytes += tile.size;
        }
    BL_LOG_INFO("playerbots", "BotLife: navmesh of map {}: {} of {} tiles loaded now, {} kB, {} ms", mapId, loaded, ofMap->second.size(), bytes / 1024,
        getMSTimeDiff(start, getMSTime()));
}

bool BotLifeMgr::MaintainInstanceParty(Group* group, BotLifeParty& party, Player* leader, uint32 now)
{
    if (party.dungeon < 0 || uint32(party.dungeon) >= _dungeons.size())
        return true;
    BotLifeDungeon const& d = _dungeons[party.dungeon];
    PlayerbotAI* leaderAI = GET_PLAYERBOT_AI(leader);
    if (leader->GetMapId() == d.map && leader->GetInstanceId() && party.meshInstance != leader->GetInstanceId())
    {
        party.meshInstance = leader->GetInstanceId();
        LoadDungeonNavMesh(d.map);
    }
    // the last encounter of this dungeon finder entry is down - that is the clear (maps with several
    // wings counted the other wings' bosses too); the dungeon's quests are handed in first (up to three minutes)
    if (leaderAI)
        sBotLife->Info(leader).dungeonLfgId = d.id;   // read by the leader on the map thread
    bool const finalDown = leaderAI && leader->GetMapId() == d.map && BotLifeFinalBossDown(leader, d.id);
    if (finalDown && !sBotLife->Info(leader).dungeonDone && !leader->IsInCombat())
    {
        static std::unordered_map<uint32, uint32> s_finalSince;
        uint32& since = s_finalSince[group->GetLowGUID()];
        if (!since)
            since = now;
        if (!BotLifeDungeonHandInPending(leader) || now - since >= 3 * MINUTE * IN_MILLISECONDS)
        {
            s_finalSince.erase(group->GetLowGUID());
            sBotLife->Info(leader).dungeonDone = true;
        }
    }
    if (leaderAI && sBotLife->Info(leader).dungeonDone)
    {
        // the last boss was already dead when the party came in and it killed nothing: not a clear
        if (finalDown && !sBotLife->Info(leader).dungeonKills && !sBotLife->Info(leader).dungeonBosses)
        {
            RecordDungeonRun(d, party, leader, "already-done", now);
            BL_LOG_INFO("playerbots", "BotLife: {} entered a finished {} (last boss already dead, nothing killed)", leader->GetName(), d.name);
            return true;
        }
        Count(BLC_DUNGEON_CLEARED);
        // nothing left to fight but bosses still standing is not a clear
        // with a known last encounter only its death is a clear; otherwise all bosses of the entry
        bool const incomplete = finalDown ? false : BotLifeHasFinalBoss(d.id) || (d.bosses && sBotLife->Info(leader).dungeonBosses < d.bosses);
        RecordDungeonRun(d, party, leader, incomplete ? "incomplete" : "cleared", now);
        BL_LOG_INFO("playerbots", "BotLife: {} {} {} ({} kills, {} bosses of {}, {} wipes, {} min)", leader->GetName(),
            incomplete ? "ends without the last boss:" : "cleared", d.name,
            sBotLife->Info(leader).dungeonKills, sBotLife->Info(leader).dungeonBosses, d.bosses, party.wipes, (now - party.formedAt) / MINUTE / IN_MILLISECONDS);
        return true;
    }
    // the last boss is dead and only the hand-in of the quests or the end of a fight is waited for: five minutes more
    if (now >= party.until && !(finalDown && now - party.until < 5 * MINUTE * IN_MILLISECONDS))
    {
        Count(BLC_DUNGEON_TIMEOUT);
        RecordDungeonRun(d, party, leader, "timeout", now);
        BL_LOG_INFO("playerbots", "BotLife: {} ran out of time in {} ({} kills, {} bosses of {}, {} wipes)", leader->GetName(), d.name,
            leaderAI ? sBotLife->Info(leader).dungeonKills : 0, leaderAI ? sBotLife->Info(leader).dungeonBosses : 0, d.bosses, party.wipes);
        return true;
    }

    // an add the party has to kill during a boss fight, as a real group does: the leader puts the skull on
    // the nearest one and the damage dealers switch to it (their dps target takes the skull first). Echo of Sylvanas (End
    // Time): one Risen Ghoul of Calling of the Highborne has to die before the ring reaches her. Warlord Kalithresh (The Steamvault):
    // a Naga Distiller channels Warlord's Rage into him, 18% more damage every 3 seconds for 12 seconds; it stops when it dies, and
    // his own Warlord's Rage does not take effect then. Only the one that channels: the others cannot be attacked.
    if (leaderAI && leader->GetMapId() == d.map && leader->IsAlive() && leader->IsInCombat())
    {
        static constexpr struct { uint32 first, second; bool channels; } killFirst[] =   // boss, add, only while the add channels
        {
            { 54123, 54191, false },
            { 17798, 17954, true },
        };
        for (auto const& kf : killFirst)
        {
            Creature* boss = leader->FindNearestCreature(kf.first, 100.0f, true);
            if (!boss || !boss->IsInCombat())
                continue;
            ObjectGuid const marked = group->GetTargetIcon(7);
            Creature* current = marked ? ObjectAccessor::GetCreature(*leader, marked) : nullptr;
            bool const marksAdd = current && current->IsAlive() && current->GetEntry() == kf.second;
            if (marksAdd && (!kf.channels || current->GetCurrentSpell(CURRENT_CHANNELED_SPELL)))
                break;
            Creature* add = nullptr;
            if (!kf.channels)
                add = leader->FindNearestCreature(kf.second, 60.0f, true);
            else
            {
                std::list<Creature*> adds;
                leader->GetCreatureListWithEntryInGrid(adds, kf.second, 60.0f);
                for (Creature* c : adds)
                    if (c->IsAlive() && c->GetCurrentSpell(CURRENT_CHANNELED_SPELL)
                        && !c->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE)
                        && (!add || leader->GetExactDist(c) < leader->GetExactDist(add)))
                        add = c;
            }
            if (add)
            {
                group->SetTargetIcon(7, leader->GetGUID(), add->GetGUID(), 0);
                BL_LOG_INFO("playerbots", "BotLife: {} marks {} ({}) with the skull in {} ({} in combat)", leader->GetName(),
                    add->GetName(), add->GetEntry(), d.name, boss->GetName());
            }
            else if (marksAdd)   // its channel is over and it cannot be attacked any more: back to the boss
                group->SetTargetIcon(7, leader->GetGUID(), boss->GetGUID(), 0);
            break;
        }
    }

    // once a minute where the run stands: the stall detail only exists at the end of the run
    {
        static thread_local std::unordered_map<uint32, uint32> s_beat;
        uint32& lastBeat = s_beat[group->GetLowGUID()];
        if (leaderAI && leader->GetMapId() == d.map && now - lastBeat >= 60000)
        {
            lastBeat = now;
            BotLifeInfo const& lt = sBotLife->Info(leader);
            std::ostringstream members;
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* m = ref->GetSource())
                    members << ' ' << m->GetName() << (m->IsAlive() ? ':' : '!') << (m->IsInCombat() ? 'c' : '-')
                        << int(m->GetExactDist(leader)) << "yd/" << int(m->GetHealthPct()) << "%/"
                        << (m->GetMaxPower(POWER_MANA) ? int(100 * m->GetPower(POWER_MANA) / m->GetMaxPower(POWER_MANA)) : -1);
            BL_LOG_INFO("playerbots", "DUNGEONBEAT {}: leader {} at {:.0f} {:.0f} {:.0f}, state {}, moving {}, target spawn {} hasDest {} dist {:.0f}, engage {} s, partywait {} s, "
                "kills {}, no kill for {} s, victim {}, combat {} |{}",
                d.name, leader->GetName(), leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ(), uint32(lt.state),
                leader->isMoving() ? 1 : 0, lt.dungeonTarget, lt.hasDest ? 1 : 0,
                lt.hasDest ? leader->GetExactDist(lt.destX, lt.destY, lt.destZ) : -1.0f,
                lt.dungeonEngageSince ? (now - lt.dungeonEngageSince) / IN_MILLISECONDS : 0,
                lt.partyWaitSince ? (now - lt.partyWaitSince) / IN_MILLISECONDS : 0, lt.dungeonKills,
                party.lastKillTime ? (now - party.lastKillTime) / IN_MILLISECONDS : 0,
                leader->GetVictim() ? leader->GetVictim()->GetName() : std::string("-"), leader->IsInCombat() ? 1 : 0, members.str());
        }
    }

    // stalled: no kill for a long time (closed doors, scripted events the bots cannot start)
    uint32 kills = leaderAI ? sBotLife->Info(leader).dungeonKills : 0;
    // a boss kill the counter missed is added within ten seconds
    if (kills && now - party.lastBossCount > 10 * IN_MILLISECONDS)
    {
        party.lastBossCount = now;
        BotLifeBossCount const count = CountBosses(d, leader);
        if (count.known && count.down > sBotLife->Info(leader).dungeonBosses)
        {
            BL_LOG_INFO("playerbots", "BotLife: {} in {}: {} bosses are down, {} were counted (leader on map {}, alive {})", leader->GetName(), d.name,
                count.down, sBotLife->Info(leader).dungeonBosses, leader->GetMapId(), leader->IsAlive() ? 1 : 0);
            sBotLife->Info(leader).dungeonBosses = count.down;
        }
    }
    // a boss that goes down without a death (Master Snowdrift yields) is progress as well; party.lastBosses
    // is kept by the partial check below
    if (kills != party.lastKills || !party.lastKillTime || (leaderAI && sBotLife->Info(leader).dungeonBosses != party.lastBosses))
    {
        party.lastKills = kills;
        party.lastKillTime = now;
    }
    // an event in which nothing dies is no stall. Shado-Pan Monastery: the novices and the two champions of
    // Master Snowdrift yield instead of dying and the party gets to his room four to five minutes after its last kill, so the
    // eight minutes ran out in the middle of the event, at a moment the leader was out of combat between two rounds. A party
    // of which a member fought within the last minute is not stalled; from fifteen minutes without a kill the old rule holds.
    bool partyFights = leader->IsInCombat();
    for (GroupReference* ref = group->GetFirstMember(); ref && !partyFights; ref = ref->next())
        if (Player* member = ref->GetSource())
            partyFights = member->GetMapId() == d.map && member->IsAlive() && member->IsInCombat();
    if (partyFights)
        party.lastFightTime = now;
    // not before Mutanus: the spawn bosses are all down while the event still has to be walked and run
    bool allBossesDown = leaderAI && d.bosses && sBotLife->Info(leader).dungeonBosses >= d.bosses && !BotLifeNaralexOpen(leader)
        && !BotLifeAltarBossLeft(leader, d.id);
    // the leader counts every creature that is a boss somewhere, also one that is not on the list of this entry (Princess Moira beside the
    // Emperor, a boss of the other wing of Blackrock Depths): the bosses themselves have the last word
    if (allBossesDown)
    {
        BotLifeBossCount const count = CountBosses(d, leader);
        if (count.known && count.down < count.total)
            allBossesDown = false;
    }
    bool const quiet = allBossesDown || !party.lastFightTime || now - party.lastFightTime > MINUTE * IN_MILLISECONDS
        || now - party.lastKillTime > 15 * MINUTE * IN_MILLISECONDS;
    // with every boss down the run is a clear, and three quiet minutes are enough (Shadowfang Keep: 5 of
    // 5 bosses after 7 minutes, then 8 more looking at trash nobody could reach, and booked as "stalled" 13 times of 14)
    if (kills == party.lastKills && now - party.lastKillTime > (allBossesDown ? 3u : 8u) * MINUTE * IN_MILLISECONDS
        && !leader->IsInCombat() && quiet)
    {
        // the quests of the dungeon are handed in first - up to three more minutes (world thread)
        {
            static std::unordered_map<uint32, uint32> s_handInSince;
            if (allBossesDown && leader->GetMapId() == d.map && BotLifeDungeonHandInPending(leader))
            {
                uint32& since = s_handInSince[group->GetLowGUID()];
                if (!since)
                    since = now;
                if (now - since < 3 * MINUTE * IN_MILLISECONDS)
                    return false;
            }
            s_handInSince.erase(group->GetLowGUID());
        }
        Count(allBossesDown ? BLC_DUNGEON_CLEARED : BLC_DUNGEON_STALLED);
        RecordDungeonRun(d, party, leader, allBossesDown ? "cleared" : "stalled", now);
        BL_LOG_INFO("playerbots", "BotLife: {} {} {} ({} kills, {} bosses of {}, {} wipes, {} min)", leader->GetName(),
            allBossesDown ? "cleared" : "stalled in", d.name,
            kills, leaderAI ? sBotLife->Info(leader).dungeonBosses : 0, d.bosses, party.wipes, (now - party.formedAt) / MINUTE / IN_MILLISECONDS);
        if (leaderAI)
        {
            BotLifeInfo const& lt = sBotLife->Info(leader);
            BL_LOG_INFO("playerbots", "BotLife: stall detail {}: pos {} {} {}, target spawn {}, hasDest {} dest {} {} {} dist {}, waitSince {}, skipped {}, combat {}",
                leader->GetName(), leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ(), lt.dungeonTarget, lt.hasDest,
                lt.destX, lt.destY, lt.destZ, lt.hasDest ? leader->GetExactDist(lt.destX, lt.destY, lt.destZ) : -1.0f,
                lt.partyWaitSince ? (now - lt.partyWaitSince) / IN_MILLISECONDS : 0, uint32(lt.dungeonSkip.size()), leader->IsInCombat());
        }
        if (!kills)
            MarkBadDungeon(d, "stalled");
        return true;
    }

    // bosses left that the bots cannot start (scripted events, e.g. Vazruden in Hellfire Ramparts, the Sunken
    // Temple statues) kept a party killing trash until the 50 min timeout. With a boss down and no boss for 15 min
    // (raids 25) the run ends as "partial" - it still counts as a run with a boss, so the dungeon stays in rotation.
    uint32 bosses = leaderAI ? sBotLife->Info(leader).dungeonBosses : 0;
    if (bosses != party.lastBosses || !party.lastBossTime)
    {
        party.lastBosses = bosses;
        party.lastBossTime = now;
    }
    // a party that still kills is on its way to the next boss: it gets ten minutes more
    // (party.lastKillTime is kept by the stall check above)
    uint32 const sinceBoss = now - party.lastBossTime;
    // after a wipe the party walks back to the boss through ground it already cleared (Scarlet Monastery: 260 yd,
    // 2-3 minutes, no kill): the idle time is six minutes then, otherwise the run ended 'partial' on the way to the second try
    bool const idle = now - party.lastKillTime > (party.wipes ? 6u : 3u) * MINUTE * IN_MILLISECONDS;
    if (bosses && !leader->IsInCombat() && bosses == party.lastBosses
        && ((idle && sinceBoss > (d.raid ? 25u : 15u) * MINUTE * IN_MILLISECONDS)
            || sinceBoss > (d.raid ? 35u : 25u) * MINUTE * IN_MILLISECONDS))
    {
        Count(BLC_DUNGEON_STALLED);
        RecordDungeonRun(d, party, leader, "partial", now);
        BL_LOG_INFO("playerbots", "BotLife: {} ends {} partially ({} kills, {} bosses of {}, {} wipes, {} min)", leader->GetName(), d.name,
            kills, bosses, d.bosses, party.wipes, (now - party.formedAt) / MINUTE / IN_MILLISECONDS);
        return true;
    }

    // a run with no boss down at all after 18 minutes is unwinnable for the bots (an untriggered scripted
    // event or an unreachable first boss). The 8-minute stall check misses it when the party keeps killing trash/adds (its
    // kill count keeps rising) or stays in perpetual combat, so it otherwise runs to the 50-minute hard timeout with a full
    // party stuck. End it early, free the party, and take the dungeon out of rotation until the encounter is fixed.
    // (a kill-gate takes its time - forty hozen before Ook-Ook comes down)
    // End Time too: its echoes stand far apart, Jaina comes after sixteen staff fragments
    // Zul'Farrak too: the nearest-first route clears 90-130 trash before the first boss (first boss after
    // 8-18 min).
    // Gnomeregan too: apart from Crowd Pummeler 9-60 the first boss falls only after 15-17 min.
    // Mogu'shan Palace too: the Trial of the King counts only when all three lords are down, and the
    // 18 minutes cut off half of the runs, some while a lord or Gekkan was being fought.
    // The Black Morass: while the event runs its first boss (Chrono Lord Deja, the sixth rift) is still to come, 4-5 minutes after the start,
    // and runs were cut off just after it had started. At 35 minutes it is over anyway.
    bool const eventRuns = d.map == 269 && leader->GetMapId() == d.map && leader->GetInstanceScript()
        && leader->GetInstanceScript()->GetData(1) == IN_PROGRESS   // TYPE_MEDIVH (the_black_morass.h)
        && now - party.formedAt < 35 * MINUTE * IN_MILLISECONDS;
    // the lead has a boss as its target: on its way to him, or in the fight. Dire Maul: two parties were sent home at 4 and 44 yards from
    // Zevrim Thornhoof. Such a party gets the thirty minutes of the dungeons with a long way to the first boss
    bool const bossAhead = leaderAI && now - party.formedAt < 30 * MINUTE * IN_MILLISECONDS && leader->GetMapId() == d.map
        && IsBossSpawn(d.map, sBotLife->Info(leader).dungeonTarget);
    if (!bosses && !eventRuns && !bossAhead && now - party.formedAt > (HasKillGate(d.map) || d.map == 938 || d.map == 209 || d.map == 90 || d.map == 994 ? 30u : 18u) * MINUTE * IN_MILLISECONDS)
    {
        Count(BLC_DUNGEON_STALLED);
        RecordDungeonRun(d, party, leader, "stalled", now);
        BL_LOG_INFO("playerbots", "BotLife: {} stuck with no boss in {} ({} kills, 0 bosses of {}, {} min) - ending early",
            leader->GetName(), d.name, kills, d.bosses, (now - party.formedAt) / MINUTE / IN_MILLISECONDS);
        MarkBadDungeon(d, "no boss in 18 min");
        return true;
    }

    std::vector<Player*> players;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (Player* p = ObjectAccessor::FindConnectedPlayer(slot.guid))
            if (p->IsInWorld())
                players.push_back(p);

    // Every death of a member inside, with or without a killer: lava and falls do not reach OnPlayerKilledByCreature, and a wipe
    // without a killer in the log cannot be explained afterwards (world thread only)
    static std::unordered_set<ObjectGuid::LowType> s_down;
    static std::unordered_set<ObjectGuid::LowType> s_burning;   // what brought a member into the lava is only visible while it lives
    for (Player* p : players)
    {
        if (!p->IsAlive() || !InLavaOrSlime(p))
            s_burning.erase(p->GetGUID().GetCounter());
        else if (!p->IsBeingTeleported() && s_burning.insert(p->GetGUID().GetCounter()).second)
            BL_LOG_INFO("playerbots", "BotLife: {} stands in lava or slime in {}, map {} at {:.0f} {:.0f} {:.0f}, {}, movement {}, combat {}, victim {}",
                p->GetName(), d.name, p->GetMapId(), p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(), p == leader ? "leader" : "member",
                uint32(p->GetMotionMaster()->GetCurrentMovementGeneratorType()), p->IsInCombat() ? 1 : 0,
                p->GetVictim() ? p->GetVictim()->GetName() : std::string("-"));
        if (p->IsAlive())
            s_down.erase(p->GetGUID().GetCounter());
        else if (!p->IsBeingTeleported() && s_down.insert(p->GetGUID().GetCounter()).second)
        {
            if (leaderAI && OnShelledGround(p))
                ++sBotLife->Info(leader).shelledDeaths;
            BL_LOG_INFO("playerbots", "BotLife: {} is down in {}, map {} at {:.0f} {:.0f} {:.0f}, in lava or slime {}",
                p->GetName(), d.name, p->GetMapId(), p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(), InLavaOrSlime(p) ? 1 : 0);
        }
    }

    // the minute after a wipe, every member every 3 seconds (world thread only)
    static std::unordered_map<ObjectGuid::LowType, std::pair<uint32, uint32>> s_wipeDiag;   // leader -> (until, next log)
    auto diagIt = s_wipeDiag.find(leader->GetGUID().GetCounter());
    if (diagIt != s_wipeDiag.end())
    {
        if (now > diagIt->second.first)
            s_wipeDiag.erase(diagIt);
        else if (now >= diagIt->second.second)
        {
            diagIt->second.second = now + 3000;
            for (Player* p : players)
            {
                PlayerbotAI* pAI = GET_PLAYERBOT_AI(p);
                BL_LOG_INFO("playerbots", "BotLife: after-wipe {}: map {} at {:.0f} {:.0f} {:.0f}, alive {}, ghost {}, health {}/{}, teleporting {}, queued {}",
                    p->GetName(), p->GetMapId(), p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(), p->IsAlive() ? 1 : 0,
                    p->HasAuraType(SPELL_AURA_GHOST) ? 1 : 0, p->GetHealth(), p->GetMaxHealth(), p->IsBeingTeleported() ? 1 : 0,
                    pAI && sBotLife->Info(p).teleQueued ? 1 : 0);
            }
        }
    }

    // the one everybody gathers at: the leader when alive inside, otherwise another living member inside
    Player* anchor = nullptr;
    bool combat = false;
    bool teleporting = false;
    for (Player* p : players)
    {
        if (p->IsBeingTeleported())
        {
            teleporting = true;
            continue;
        }
        if (p->IsAlive() && p->GetMapId() == d.map && (!anchor || p == leader))
            anchor = p;
        if (p->IsInCombat())
            combat = true;
    }
    if (teleporting)
        return false;

    // in combat for minutes while the rest is dead or outside (unreachable attacker, evading boss): start over
    bool someoneMissing = false;
    for (Player* p : players)
        // an ALIVE member on another map is a straggler that never got in (refused entry), not a
        // casualty: counting it turned every fight of 120 s into a "wipe" of four living members and sent the party back to the entrance
        if (!p->IsAlive() || (p->GetMapId() != d.map && p->HasAuraType(SPELL_AURA_GHOST)))
            someoneMissing = true;
    // only an attackable attacker counts (not Summon Enabler Stalker and other triggers)
    auto HasFightableAttackerP = [](Player* member)
    {
        for (Unit* a : member->getAttackers())
            if (a && a->IsAlive() && !a->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) && !a->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE)
                && !a->HasUnitFlag(UNIT_FLAG_IMMUNE_TO_PC)
                && !(a->ToCreature() && (a->ToCreature()->GetCreatureTemplate()->flags_extra & CREATURE_FLAG_EXTRA_TRIGGER)))
                return true;
        return false;
    };
    // everybody alive and inside, in combat for a minute with no victim and no attacker
    // (a lingering combat state after a wipe recovery): say what holds them and clear it
    if (anchor && combat && !someoneMissing)
    {
        bool phantom = true;
        for (Player* p : players)
            if (p->GetVictim() || HasFightableAttackerP(p) || (p->GetPet() && p->GetPet()->GetVictim()))   // (attackerfilter)
                phantom = false;
        static std::unordered_map<ObjectGuid::LowType, uint32> s_phantomSince;   // leader -> since
        uint32& since = s_phantomSince[leader->GetGUID().GetCounter()];
        if (!phantom)
            since = 0;
        else if (!since)
            since = now;
        else if (now - since > 60000)
        {
            since = 0;
            for (Player* p : players)
            {
                BL_LOG_INFO("playerbots", "BotLife: phantom combat {} in {}: victim {}, attackers {}, pet {}, in combat {} - clearing",
                    p->GetName(), d.name, p->GetVictim() ? p->GetVictim()->GetName() : "-", uint32(p->getAttackers().size()),
                    p->GetPet() ? (p->GetPet()->IsInCombat() ? "in combat" : "idle") : "none", p->IsInCombat() ? 1 : 0);
                QueueCombatStop(p);
            }
        }
    }
    if (anchor && combat && someoneMissing)
    {
        // somebody is dead or outside and nobody inside fights any more (no victim, no attacker that can be
        // fought): the combat state lingers. Clear it after 20 s so the dead get up at the anchor - no restart at the entrance and
        // no wipe counted (a dead leader released outside left the rest standing for two minutes)
        bool lingering = true;
        for (Player* p : players)
            if (p->IsAlive() && p->GetMapId() == d.map && (p->GetVictim() || HasFightableAttackerP(p) || (p->GetPet() && p->GetPet()->GetVictim())))
                lingering = false;
        static std::unordered_map<ObjectGuid::LowType, uint32> s_lingerSince;   // leader -> since
        uint32& lingerSince = s_lingerSince[leader->GetGUID().GetCounter()];
        if (!lingering)
            lingerSince = 0;
        else if (!lingerSince)
            lingerSince = now;
        else if (now - lingerSince > 20000)
        {
            lingerSince = 0;
            uint32 cleared = 0;
            for (Player* p : players)
                if (p->IsAlive() && p->IsInCombat())
                {
                    QueueCombatStop(p);
                    ++cleared;
                }
            party.stuckCombatSince = 0;
            BL_LOG_INFO("playerbots", "BotLife: lingering combat in {} with members down (leader {}): cleared for {} - the dead get up, no wipe",
                d.name, leader->GetName(), cleared);
            return false;
        }
        if (!party.stuckCombatSince)
            party.stuckCombatSince = now;
        else if (now - party.stuckCombatSince > 120000)
        {
            party.stuckCombatSince = 0;
            for (Player* p : players)
                QueueCombatStop(p);   // CombatStop(true) interrupts casts; run on the bot own thread
            anchor = nullptr;
            party.allDeadSince = now - 15000;
        }
    }
    else
        party.stuckCombatSince = 0;

    if (!anchor)
    {
        // everybody dead (or outside): wipe, everybody back to the entrance
        if (!party.allDeadSince)
        {
            party.allDeadSince = now;
            return false;
        }
        if (now - party.allDeadSince < 15000)
            return false;
        party.allDeadSince = 0;
        // a "wipe" with nobody inside is an entrance that refuses the party, not a fight that was lost
        {
            uint32 inside = 0, alive = 0;
            for (Player* p : players)
            {
                if (p->GetMapId() == d.map)
                    ++inside;
                if (p->IsAlive())
                    ++alive;
            }
            BL_LOG_INFO("playerbots", "BotLife: wipe {} in {}: {} of {} inside, {} alive, leader {} on map {} at {:.0f} {:.0f} {:.0f}, {} kills",
                party.wipes + 1, d.name, inside, uint32(players.size()), alive, leader->GetName(), leader->GetMapId(),
                leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ(), kills);
            // every member - where the way back after a wipe fails
            for (Player* p : players)
                BL_LOG_INFO("playerbots", "BotLife:   {} {} map {} at {:.0f} {:.0f} {:.0f}, health {}/{}, ghost {}, death state {}, in combat {}",
                    p->GetName(), p->IsAlive() ? "alive" : "dead", p->GetMapId(), p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(),
                    p->GetHealth(), p->GetMaxHealth(), p->HasAuraType(SPELL_AURA_GHOST) ? 1 : 0, uint32(p->getDeathState()), p->IsInCombat() ? 1 : 0);
        }
        if (++party.wipes >= 4)
        {
            Count(BLC_DUNGEON_WIPEOUT);
            RecordDungeonRun(d, party, leader, "wipeout", now);
            // wiping without a single kill: something about this dungeon (water, falling, scripted start) is beyond the bots
            if (!leaderAI || !sBotLife->Info(leader).dungeonKills)
                MarkBadDungeon(d, "wipeout");
            BL_LOG_INFO("playerbots", "BotLife: {} gives up {} after {} wipes ({} kills, {} bosses)", leader->GetName(), d.name, party.wipes,
                leaderAI ? sBotLife->Info(leader).dungeonKills : 0, leaderAI ? sBotLife->Info(leader).dungeonBosses : 0);
            return true;
        }
        if (leaderAI)
            sBotLife->Info(leader).ClearNoPathSkips();   // the no path skips of this run are tried again after the wipe
        party.lastKillTime = now;   // the revive and the walk back to the boss are not an idle party: the idle clock starts at the wipe
        Count(BLC_DUNGEON_WIPE);
        s_wipeDiag[leader->GetGUID().GetCounter()] = { now + 60000, now };
        for (Player* p : players)
        {
            if (!p->IsAlive())
            {
                p->ResurrectPlayer(1.0f);
                p->SpawnCorpseBones();
                BL_LOG_INFO("playerbots", "BotLife: after-wipe rez {}: alive {}, ghost {}, health {}/{}", p->GetName(), p->IsAlive() ? 1 : 0,
                    p->HasAuraType(SPELL_AURA_GHOST) ? 1 : 0, p->GetHealth(), p->GetMaxHealth());
            }
            QueueTeleport(p, d.map, d.x + frand(-2.0f, 2.0f), d.y + frand(-2.0f, 2.0f), d.z, d.o);
        }
        if (leaderAI)
        {
            sBotLife->Info(leader).dungeonTarget = 0;
            sBotLife->Info(leader).hasDest = false;
        }
        return false;
    }
    party.allDeadSince = 0;
    if (combat)
        return false;

    // Blackrock Depths: the anchor stood in the lava lake (the navmesh has walkable floor polys under the lava), every
    // member got up 2 yd next to it and burned again 15-20 s later - most of the lava deaths were such
    // re-deaths. Nobody gets up and nobody is pulled in while the anchor is in lava or slime: it walks out or dies, and an
    // all-dead party takes the normal wipe path back to the entrance.
    if (InLavaOrSlime(anchor))
        return false;

    // after the fight: the dead get up, stragglers come back
    for (Player* p : players)
    {
        if (p == anchor)
            continue;
        bool inHarm = false;
        if (!p->IsAlive())
        {
            // died in lava or slime - gets up at the anchor, not in it again (Ragefire Chasm death loop)
            inHarm = InLavaOrSlime(p);
            bool const diedShelled = OnShelledGround(p);
            p->ResurrectPlayer(0.7f);
            p->SpawnCorpseBones();
            Count(BLC_DUNGEON_REZ);
            // under bombs nobody gets up: they do so at the anchor, or at the shelter that the anchor walks to when it is under them too
            inHarm = inHarm || diedShelled;
            float x = 0.0f, y = 0.0f, z = 0.0f;
            if (OnShelledGround(anchor) && BotLifeShelter(anchor, x, y, z))
            {
                BL_LOG_INFO("playerbots", "BotLife: {} gets up at the shelter in {}", p->GetName(), d.name);
                QueueTeleport(p, d.map, x + frand(-2.0f, 2.0f), y + frand(-2.0f, 2.0f), z + 0.5f, anchor->GetOrientation());
                continue;
            }
        }
        // nobody is pulled onto shelled ground: the anchor comes to the shelter
        if (p->FindMap() == anchor->FindMap() && OnShelledGround(anchor))
            continue;
        if (inHarm || p->FindMap() != anchor->FindMap() || p->GetExactDist(anchor) > 60.0f)
            QueueTeleport(p, anchor->GetMapId(), anchor->GetPositionX() + frand(-2.0f, 2.0f), anchor->GetPositionY() + frand(-2.0f, 2.0f),
                anchor->GetPositionZ() + 0.5f, anchor->GetOrientation());
    }
    return false;
}

void BotLifeMgr::FormWorldParties(uint32 now, uint32 wanted)
{
    // candidates grouped by map + zone + team
    std::map<std::tuple<uint32, uint32, uint32>, std::vector<Player*>> buckets;
    for (auto const& pair : sRandomPlayerbotMgr->GetAllBots())
    {
        Player* bot = pair.second;
        if (IsBanker(bot->GetGUID()) || IsWalker(bot) || !IsSoloCandidate(bot))
            continue;
        buckets[std::make_tuple(bot->GetMapId(), bot->GetZoneId(), uint32(bot->GetTeam()))].push_back(bot);
    }

    uint32 formed = 0;
    std::vector<std::vector<Player*>*> order;
    for (auto& b : buckets)
        if (b.second.size() >= 2)
            order.push_back(&b.second);
    std::shuffle(order.begin(), order.end(), PartyRng());

    for (std::vector<Player*>* bucket : order)
    {
        if (formed >= PARTY_MAX_NEW_PER_TICK || wanted < 2)
            break;
        std::vector<Player*>& bots = *bucket;
        std::shuffle(bots.begin(), bots.end(), PartyRng());
        std::vector<bool> used(bots.size(), false);
        for (size_t i = 0; i < bots.size() && formed < PARTY_MAX_NEW_PER_TICK && wanted >= 2; ++i)
        {
            if (used[i])
                continue;
            Player* leader = bots[i];
            uint32 size = urand(2, _partySizeMax);
            // nearest bots of about the same level
            std::vector<std::pair<float, size_t>> near;
            for (size_t j = 0; j < bots.size(); ++j)
            {
                if (j == i || used[j])
                    continue;
                int32 diff = int32(bots[j]->GetLevel()) - int32(leader->GetLevel());
                if (diff < -3 || diff > 3)
                    continue;
                // only bots that can work together: quests in common, or quests of the leader the other one can take. The most
                // of those first, then a guild mate, then the nearest.
                float const dist = leader->GetExactDist(bots[j]);
                uint32 const common = dist < PARTY_FORM_DIST ? PartyCommonQuests(leader, bots[j]) : 0;
                if (!common)
                    continue;
                bool const mate = _guildGroups && leader->GetGuildId() && bots[j]->GetGuildId() == leader->GetGuildId();
                near.emplace_back(dist - common * 10000.0f - (mate ? 5000.0f : 0.0f), j);
            }
            if (near.empty())
                continue;
            std::sort(near.begin(), near.end());
            std::vector<Player*> members;
            for (auto const& n : near)
            {
                if (members.size() + 1 >= size)
                    break;
                members.push_back(bots[n.second]);
                used[n.second] = true;
            }
            used[i] = true;
            uint32 minutes = urand(_partyMinutesMin, _partyMinutesMax);
            if (CreateParty(leader, members, BOTLIFE_PARTY_WORLD, minutes * MINUTE * IN_MILLISECONDS))
            {
                ++formed;
                wanted = wanted > members.size() + 1 ? wanted - uint32(members.size() + 1) : 0;
            }
        }
    }
}

bool BotLifeMgr::CreateParty(Player* leader, std::vector<Player*> const& members, uint8 type, uint32 durationMs)
{
    if (!leader || members.empty() || leader->GetGroup())
        return false;

    Group* group = new Group();
    if (!group->Create(leader))
    {
        delete group;
        return false;
    }
    sGroupMgr->AddGroup(group);
    group->SetLootMethod(NEED_BEFORE_GREED);   // free for all never rolls
    if (type == BOTLIFE_PARTY_RAID)
        group->ConvertToRaid();
    else if (type == BOTLIFE_PARTY_DUNGEON)
        group->SetDungeonDifficulty(DUNGEON_DIFFICULTY_NORMAL);

    BotLifeParty party;
    party.type = type;
    party.leader = leader->GetGUID();
    party.members.push_back(leader->GetGUID());
    party.formedAt = getMSTime();
    party.until = party.formedAt + durationMs;

    for (Player* member : members)
    {
        if (!member || member->GetGroup() || group->IsFull())
            continue;
        if (!group->AddMember(member))
            continue;
        party.members.push_back(member->GetGUID());
        if (PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member))
        {
            ResetPartyState(member);
            Info(member).party = type;
            // a member of a world party does the quests itself, next to the leader; the others follow
            if (type != BOTLIFE_PARTY_WORLD)
                memberAI->SetMaster(leader);
            memberAI->ResetStrategies();
            if (type != BOTLIFE_PARTY_WORLD)
                memberAI->ChangeStrategy("+follow", BOT_STATE_NON_COMBAT);
        }
        // members of a world party meet up with the leader
        if (type == BOTLIFE_PARTY_WORLD && (member->FindMap() != leader->FindMap() || member->GetExactDist(leader) > 120.0f))
            QueueTeleport(member, leader->GetMapId(), leader->GetPositionX() + frand(-3.0f, 3.0f),
                leader->GetPositionY() + frand(-3.0f, 3.0f), leader->GetPositionZ() + 0.5f, leader->GetOrientation());
    }

    if (party.members.size() < 2)
    {
        group->Disband(true);
        return false;
    }

    if (PlayerbotAI* leaderAI = GET_PLAYERBOT_AI(leader))
    {
        ResetPartyState(leader);
        Info(leader).party = type;
        leaderAI->ResetStrategies();   // the group strategies (tank, threat), as the members get
    }

    Count(BLC_PARTY_FORMED);
    if (_debug)
    {
        std::string names;
        for (ObjectGuid const& guid : party.members)
            if (Player* member = guid == party.leader ? nullptr : ObjectAccessor::FindConnectedPlayer(guid))
                names += fmt::format("{}{} (lvl {}, {} in common)", names.empty() ? "" : ", ", member->GetName(), uint32(member->GetLevel()),
                    PartyCommonQuests(leader, member));
        BL_LOG_INFO("playerbots", "BotLife: party {} formed by {} (lvl {}, zone {}) with {} members, {} min: {}",
            uint32(type), leader->GetName(), uint32(leader->GetLevel()), leader->GetZoneId(), party.members.size(), durationMs / MINUTE / IN_MILLISECONDS, names);
    }
    _parties[group->GetLowGUID()] = std::move(party);
    return true;
}

void BotLifeMgr::DisbandParty(uint32 groupLow, BotLifeParty& party)
{
    std::vector<Player*> players;
    for (ObjectGuid const& guid : party.members)
        if (Player* member = ObjectAccessor::FindConnectedPlayer(guid))
            players.push_back(member);

    // dungeon / raid parties: everybody back to where they were
    if (party.type != BOTLIFE_PARTY_WORLD)
    {
        for (Player* member : players)
        {
            if (member->IsBeingTeleported())
                continue;
            if (!member->IsAlive())
            {
                member->ResurrectPlayer(1.0f);
                member->SpawnCorpseBones();
            }
            auto loc = party.origin.find(member->GetGUID());
            if (loc != party.origin.end())
                QueueTeleport(member, loc->second.map, loc->second.x, loc->second.y, loc->second.z, loc->second.o);
            else
                QueueTeleport(member, member->m_homebindMapId, member->m_homebindX, member->m_homebindY, member->m_homebindZ, member->GetOrientation());
        }
    }

    if (Group* group = sGroupMgr->GetGroupByGUID(groupLow))
        group->Disband(true);

    for (Player* member : players)
    {
        if (!member->GetGroup())
            ReleaseBot(member);
        if (party.type == BOTLIFE_PARTY_WORLD)
            Info(member).partyPauseUntil = getMSTime() + PARTY_PAUSE_MS;
    }
    Count(BLC_PARTY_DISBANDED);
}

// ---------------------------------------------------------------------------------------------
// map thread (the bot's own map; party members on the same map are updated by the same thread)

template <class F>
void BotLifeMgr::ForEachPartyMemberNear(Player* bot, float dist, F&& fn)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsInWorld() || member->GetMap() != bot->GetMap())
            continue;
        if (bot->GetExactDist(member) > dist)
            continue;
        fn(member);
    }
}

bool BotLifeMgr::PartyFollowerUpdate(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsAlive() || bot->IsBeingTeleported() || bot->IsInFlight())
        return false;

    // the party fights - no looting, resting or chatting; the engine (heal / assist) gets the update
    Player* hurt = nullptr;
    bool partyFights = false;
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member->GetMap() == bot->GetMap() && member->IsAlive())
                {
                    // the keep-up below exists for a healer that is too far behind; it used to switch on only when a
                    // fighting member was within 40 yd - at 45 yd (the gather distance of the leader) it never did, and the combat
                    // engine, which does not follow, left the healer standing
                    if (member != bot && member->IsInCombat() && bot->GetExactDist(member) < PARTY_FAR_DIST)
                        partyFights = true;
                    if (bot->GetExactDist(member) < 40.0f && (!hurt || member->GetHealthPct() < hurt->GetHealthPct()))
                        hurt = member;
                }
    // a healer keeps up with the leader (the tank) while the party fights - out of reach or sight it cannot
    // heal it; the combat engine does not follow
    bool const engineFight = partyFights && EngineRunsBossFight(botAI);
    if (partyFights && !engineFight && PlayerBotSpec::IsHeal(bot, true) && !bot->HasUnitState(UNIT_STATE_CASTING))
        if (Group* group = bot->GetGroup())
            if (Player* leader = [&]() -> Player*
                {
                    // the tank, not the party leader (who is often a DPS); the leader without a tank
                    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                        if (Player* member = ref->GetSource())
                            if (member != bot && member->IsAlive() && member->GetMap() == bot->GetMap() && PlayerBotSpec::IsTank(member, true))
                                return member;
                    return ObjectAccessor::GetPlayer(*bot, group->GetLeaderGUID());
                }())
                if (leader != bot && leader->IsAlive() && leader->GetMap() == bot->GetMap()
                    && (bot->GetExactDist(leader) > 30.0f || !bot->IsWithinLOSInMap(leader)))
                {
                    // a follow already running on this leader is left alone: MoveFollow every 1.5 s cancelled
                    // and restarted the spline (stutter)
                    Unit* followed = bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE ? sServerFacade->GetChaseTarget(bot) : nullptr;
                    bool const followingLeader = bot->isMoving() && followed && followed->GetGUID() == leader->GetGUID();
                    if (!followingLeader && (!bot->isMoving() || now - t.lastMoveOrder > 1500))
                    {
                        bot->GetMotionMaster()->MoveFollow(leader, 10.0f, float(M_PI));
                        t.lastMoveOrder = now;
                    }
                    return true;
                }
    if (partyFights && !bot->IsInCombat())
    {
        t.resting = false;
        t.lootTarget.Clear();
        if (bot->IsSitState())
            bot->SetStandState(UNIT_STAND_STATE_STAND);
        return false;
    }
    if (bot->IsInCombat())
    {
        if (DropFruitlessFight(bot, t, now))
            return true;
        Dismount(bot);
        CombatPotion(bot, t, now);
        if (!engineFight && CombatSelfHeal(bot, t, now))
            return true;
        t.lastCombat = now;
        t.resting = false;
        return false;
    }
    if (bot->HasUnitState(UNIT_STATE_CASTING))
        return false;

    if (now >= t.nextRidingCheck)
    {
        t.nextRidingCheck = now + urand(8, 12) * MINUTE * IN_MILLISECONDS;
        EnsureRiding(bot);
    }

    if (_loot && (!t.lootTarget.IsEmpty() || !t.lootQueue.empty()) && DoLoot(bot, t, now))
        return true;

    if (now >= t.nextBagCheck)
    {
        t.nextBagCheck = now + urand(45000, 75000);
        AcceptFromStarterItem(bot, t, now);
        ManageBags(bot, 4, true, &t);
        RepairAtVendor(bot);   // the members of a group make no town visits
    }

    if (_rest && DoRest(bot, t, now))
        return true;

    if (_chat || _emotes)
        SocialTick(botAI, t, now);

    // ride when the leader rides
    if (Group* group = bot->GetGroup())
        if (Player* leader = ObjectAccessor::GetPlayer(*bot, group->GetLeaderGUID()))
        {
            if (leader->IsMounted() && !bot->IsMounted())
                MountUp(bot);
            else if (!leader->IsMounted() && bot->IsMounted())
                Dismount(bot);
        }

    return false;   // engine: follow + assist the leader
}

// Distance from the lead to a real player of its group along the mmap path (not as the crow flies): a player behind a wall or a
// stair is "far" although he is close in a straight line. Cached for 2 s (a path per tick is too much); falls back to the plain
// distance when there is no complete path (then nothing changes against the straight-line rule).
static float RealPlayerDist(Player* bot, Player* member, BotLifeInfo& t, uint32 now)
{
    float const air = bot->GetExactDist(member);
    if (air > 60.0f)
        return air;   // far anyway, no path needed
    if (t.realPathGuid == member->GetGUID() && t.realPathAt && now - t.realPathAt < 2000)
        return std::max(air, t.realPathDist);
    float result = air;
    PathGenerator path(bot);
    path.CalculatePath(member->GetPositionX(), member->GetPositionY(), member->GetPositionZ(), false);
    if (!(path.GetPathType() & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE)))
    {
        // close by: the mmap path can detour around brambles and ledges (Razorfen Kraul: 28 yd of path with the player
        // 10 yd away), so the path length counts only from 20 yd
        if (air > 20.0f)
        {
            float len = 0.0f;
            G3D::Vector3 const* prev = nullptr;
            for (G3D::Vector3 const& pt : path.GetPath())
            {
                if (prev)
                    len += (pt - *prev).length();
                prev = &pt;
            }
            result = std::max(air, len);
        }
        // behind a closed door he is not within reach, however close: the lead holds (> 25 yd)
        if (sBotLife->ClosedDoorBetween(bot, path))
            result = std::max(result, 26.0f);
    }
    t.realPathGuid = member->GetGUID();
    t.realPathAt = now;
    t.realPathDist = result;
    return result;
}

// A one-way drop/jump link is one near vertical spline segment with no floor under it: stopping or re-pathing on it
// leaves the bot hanging in the air (Wailing Caverns). Judged on the segment, not on the floor height, because
// geometry just under the line (a rock in the Wailing Caverns shaft) would read as ground halfway down.
static bool MidDrop(Player* bot)
{
    if (bot->IsInWater() || bot->IsFlying() || bot->movespline->Finalized())
        return false;
    auto const& spline = bot->movespline->_Spline();
    int32 const idx = bot->movespline->_currentSplineIdx();
    G3D::Vector3 const& from = spline.getPoint(idx);
    G3D::Vector3 const& to = spline.getPoint(idx + 1);
    float const dz = std::fabs(from.z - to.z);
    return dz > 4.0f && dz > 2.0f * (from.xy() - to.xy()).length();
}

// The lead of a dungeon finder group stands on a piece of navmesh without a way to the rest (a niche in the Stonecore): every target
// reads "no path" and the player waits for nothing. When that lasts 30 seconds out of combat, the lead - only the lead - goes to the
// player. Not when the player is the one who is cut off, nor for a closed door. At most three times per run.
bool BotLifeMgr::RescueCutOffLead(Player* bot, BotLifeInfo& t, Group* group, uint32 now)
{
    if (now < t.cutOffCheckAt || t.cutOffRescues >= 3)
        return false;
    t.cutOffCheckAt = now + 5000;
    Player* real = nullptr;
    bool ready = bot->IsAlive() && !bot->IsInCombat() && !bot->GetTransport() && !bot->GetVehicle() && !bot->IsInWater() && !MidDrop(bot);
    for (GroupReference* ref = group->GetFirstMember(); ref && ready; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsInWorld() || member->FindMap() != bot->FindMap())
            continue;
        if (member->IsInCombat())
            ready = false;
        else if (member->GetSession() && !member->GetSession()->IsBot() && member->IsAlive() && !member->IsBeingTeleported()
            && !member->IsFlying() && !member->IsFalling() && !member->IsInWater() && !member->GetTransport() && !member->GetVehicle()
            && (!real || bot->GetExactDist(member) < bot->GetExactDist(real)))
            real = member;
    }
    bool cutOff = false;
    if (ready && real)
    {
        PathGenerator path(bot);
        path.CalculatePath(real->GetPositionX(), real->GetPositionY(), real->GetPositionZ(), false);
        cutOff = (path.GetPathType() & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE)) && !ClosedDoorBetween(bot, path)
            && !WalksToEntrance(bot) && WalksToEntrance(real);
    }
    if (!cutOff)
    {
        t.cutOffSince = 0;
        return false;
    }
    if (!t.cutOffSince)
        t.cutOffSince = now;
    if (now - t.cutOffSince < 30000)
        return false;
    ++t.cutOffRescues;
    BL_LOG_INFO("playerbots", "BotLife {}: map {} lead is cut off at {:.0f} {:.0f} {:.0f}, no way on foot for 30 s, brought to the real player {}",
        bot->GetName(), bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), real->GetName());
    SkipDungeonTrash(bot, t, "cut off");
    t.cutOffSince = 0;
    t.meshInstance = 0;   // not back to this place
    t.realWaitSince = 0;
    t.realWalkBack = false;
    t.hasDest = false;
    t.path.clear();
    bot->StopMoving();
    QueueTeleport(bot, bot->GetMapId(), real->GetPositionX(), real->GetPositionY(), real->GetPositionZ() + 0.5f, real->GetOrientation());
    Count(BLC_UNSTUCK);
    return true;
}

bool BotLifeMgr::PartyLeaderWait(Player* bot, BotLifeInfo& t, uint32 now)
{
    bool wait = false;
    Group* group = bot->GetGroup();
    // the lead bot of a dungeon finder
    // group with a real player waits for that player - while he has not loaded into the instance yet, and while he is more than
    // 40 yd away (until he is within 30 yd), so at the entrance and after every fight. Time-out 5 minutes (AFK player); after that
    // the lead goes on until the player is within reach again. Bots without a real player / bot parties: unchanged.
    if (group->isLFGGroup() && !t.party && t.lfgLeadInstance && t.lfgLeadInstance == bot->GetInstanceId())
    {
        if (RescueCutOffLead(bot, t, group, now))
            return true;
        bool realFar = false, farInMap = false;
        Player* farPlayer = nullptr;
        // the lead keeps within 25 yd (path distance) of the real player outside combat: it stops at > 25 yd and
        // goes on once he is within 15 yd again (hysteresis). A client can only start /follow within 28 yd (CheckInteractDistance 4)
        // and its follow is a straight line, so a lead further away than that is lost to him.
        float const enter = t.realWaitSince ? 15.0f : 25.0f;
        float farDist = 0.0f;
        for (GroupReference* ref = group->GetFirstMember(); ref && !realFar; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || !member->GetSession() || member->GetSession()->IsBot() || !member->IsAlive())
                continue;   // a dead player: the rez-wait handles him
            Map* memberMap = member->IsInWorld() ? member->FindMap() : nullptr;
            if (!memberMap || memberMap != bot->GetMap())
                realFar = true;   // not in the instance (yet): still loading / on the way
            else
            {
                float const pd = RealPlayerDist(bot, member, t, now);
                if (pd > enter)
                {
                    realFar = true;
                    farInMap = true;
                    farPlayer = member;
                    farDist = pd;
                }
            }
        }
        // cut off by a closed lever door: straight back to the lever, not the 15 minute hold below. Out of combat only
        {
            bool fights = bot->IsInCombat();
            for (GroupReference* r3 = group->GetFirstMember(); r3 && !fights; r3 = r3->next())
                if (Player* m3 = r3->GetSource())
                    fights = m3->FindMap() == bot->FindMap() && m3->IsInCombat();
            if (!fights && !MidDrop(bot) && sBotLife->WalkBackToLever(bot, t, farInMap ? farPlayer : nullptr, now))
            {
                t.realWalkBack = false;
                t.realWaitSince = 0;
                t.realWaitGaveUp = false;
                return true;
            }
        }
        // a real player who is alive, in this instance and > 40 yd
        // away is not left behind (he cannot /follow a lead he does not see). the limit is now 25 yd of path (was 40 yd).
        // The lead walks back to him (the group follows the lead as usual) until it is within ~12 yd, then waits as below (until 15 yd). Only with a
        // walkable mmap path and when nobody of the group is in combat.
        if (!farPlayer || !farInMap)
            t.realWalkBack = false;
        else
        {
            float const dist = farDist;
            bool inCombat = bot->IsInCombat();
            for (GroupReference* r2 = group->GetFirstMember(); r2 && !inCombat; r2 = r2->next())
                if (Player* m2 = r2->GetSource())
                    inCombat = m2->IsInCombat();
            // Wailing Caverns: the lead took the one-way drop off the Crag and the player is still up there. The
            // only way back on foot is the whole loop (and the player would follow it down again): stand at the bottom and wait.
            bool const dropAbove = bot->GetMapId() == 43 && bot->GetPositionZ() < -90.0f
                && farPlayer->GetPositionZ() - bot->GetPositionZ() > 30.0f && bot->GetExactDist2d(farPlayer) < 80.0f;
            if (dist <= 15.0f || inCombat || dropAbove)
                t.realWalkBack = false;
            else if (t.realWalkBack || dist > 40.0f)   // 25-40 yd: the lead only holds (below); walking back at 25 yd pushed it to and fro
            {
                if ((!t.realWalkAt || now - t.realWalkAt >= 1500) && !MidDrop(bot))
                {
                    PathGenerator path(bot);
                    path.CalculatePath(farPlayer->GetPositionX(), farPlayer->GetPositionY(), farPlayer->GetPositionZ(), false);
                    // never back through a closed door: the bot has no collision, the player has
                    if ((path.GetPathType() & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE)) || ClosedDoorBetween(bot, path))
                        t.realWalkBack = false;
                    else
                    {
                        if (!t.realWalkBack)
                            BL_LOG_INFO("playerbots", "BotLife {}: walks back to the real player {} ({} yd by path, 40 yd limit)", bot->GetName(), farPlayer->GetName(), uint32(dist));
                        t.realWalkBack = true;
                        t.realWalkAt = now;
                        bot->GetMotionMaster()->MovePoint(0, farPlayer->GetPositionX(), farPlayer->GetPositionY(), farPlayer->GetPositionZ(), true);
                    }
                }
                if (t.realWalkBack)
                    return true;
            }
        }
        // after the time-out the wait is not given up for good. A player
        // who is still in the map and > 40 yd behind is waited for again (new 90 s) each time the lead has come 60 yd further since it
        // gave up, or the run has booked another boss since (the next boss / door): otherwise the group finishes without the player.
        if (realFar && farInMap && t.realWaitGaveUp
            && (bot->GetExactDist(t.realGaveX, t.realGaveY, t.realGaveZ) >= 60.0f || t.dungeonBosses != t.realGaveBosses))
        {
            t.realWaitGaveUp = false;
            if (t.realWaitRounds < 250)
                ++t.realWaitRounds;
            BL_LOG_INFO("playerbots", "BotLife {}: the real player of the dungeon finder group is still > 25 yd behind (lead moved on / next boss), waits again", bot->GetName());
        }
        if (!realFar)
        {
            t.realWaitLogAt = 0;
            if (t.realWaitSince)
                BL_LOG_INFO("playerbots", "BotLife {}: the real player of the dungeon finder group is within reach, the lead goes on", bot->GetName());
            t.realWaitSince = 0;
            t.realWaitGaveUp = false;
            t.realWaitRounds = 0;
        }
        else if (!t.realWaitGaveUp)
        {
            if (!t.realWaitSince)
            {
                t.realWaitSince = now;
                BL_LOG_INFO("playerbots", "BotLife {}: waits for the real player of the dungeon finder group (not in the instance or > 25 yd by path)", bot->GetName());
            }
            if (now - t.realWaitSince > (farInMap ? 900000u : 300000u))   // 15 min for a player who is in the instance, 5 min while he is not there
            {
                t.realWaitGaveUp = true;
                t.realWaitSince = 0;
                t.realGaveX = bot->GetPositionX();
                t.realGaveY = bot->GetPositionY();
                t.realGaveZ = bot->GetPositionZ();
                t.realGaveBosses = t.dungeonBosses;
                BL_LOG_INFO("playerbots", "BotLife {}: waited {} for the real player, goes on without him (waits again after 60 yd / the next boss)", bot->GetName(),
                    farInMap ? "15 minutes" : "5 minutes");
            }
            else
            {
                // log every 30 s so a client run shows the lead standing still for the player
                if (!t.realWaitLogAt || now - t.realWaitLogAt >= 30000)
                {
                    t.realWaitLogAt = now;
                    BL_LOG_INFO("playerbots", "BotLife {}: holds for the real player {} ({} yd by path, waits until 15 yd, {} s)", bot->GetName(),
                        farPlayer ? farPlayer->GetName() : std::string("-"), uint32(farDist), uint32((now - t.realWaitSince) / 1000));
                }
                if (bot->isMoving() && !MidDrop(bot))
                    bot->StopMoving();
                return true;
            }
        }
    }
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsInWorld() || member->GetMap() != bot->GetMap() || !member->IsAlive())
            continue;
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI)
            continue;   // real players in the group are not waited for
        float d = bot->GetExactDist(member);
        if (d > PARTY_FAR_DIST)
            continue;   // the world thread summons real stragglers
        // a healer is waited for from 30 yd (the distance its own keep-up works to), not from 45: at 45 yd it
        // is out of heal range and mostly out of sight when the pull starts
        float const gather = (t.party == BOTLIFE_PARTY_DUNGEON && PlayerBotSpec::IsHeal(member, true)) ? 30.0f : PARTY_GATHER_DIST;
        if (d > gather || member->IsInCombat() || (memberAI && (sBotLife->Info(member).resting || !sBotLife->Info(member).lootTarget.IsEmpty())))
        {
            wait = true;
            break;
        }
    }

    if (!wait)
    {
        t.partyWaitSince = 0;
        return false;
    }
    if (!t.partyWaitSince)
        t.partyWaitSince = now;
    if (now - t.partyWaitSince > PARTY_MAX_WAIT_MS)
    {
        if (now - t.partyWaitSince > PARTY_MAX_WAIT_MS * 2)
            t.partyWaitSince = 0;   // walk on for a while, then wait again
        return false;
    }
    if (bot->isMoving() && !MidDrop(bot))
        bot->StopMoving();
    return true;
}

// a quest of the leader that this bot could take over with the share button
bool BotLifeMgr::PartyCanTake(Player* member, Quest const* quest)
{
    uint32 const questId = quest->GetQuestId();
    return quest->HasFlag(QUEST_FLAGS_SHARABLE) && quest->GetQuestType() != 0 && member->GetQuestStatus(questId) == QUEST_STATUS_NONE
        && !Info(member).skipQuests.count(questId) && !IsBadQuest(questId) && QuestLevelOk(member, quest) && GetPlan(quest).supported
        && member->CanTakeQuest(quest, false) && member->CanAddQuest(quest, false);
}

// quests of the leader that the member has as well or can take over
uint32 BotLifeMgr::PartyCommonQuests(Player* leader, Player* member)
{
    uint32 common = 0;
    bool const room = ActiveQuestCount(member) < _maxQuests + 1;
    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 const questId = leader->GetQuestSlotQuestId(slot);
        if (!questId)
            continue;
        if (member->FindQuestSlot(questId) < MAX_QUEST_LOG_SIZE)
            ++common;
        else if (room && leader->GetQuestStatus(questId) == QUEST_STATUS_INCOMPLETE)
            if (Quest const* quest = sObjectMgr->GetQuestTemplate(questId))
                if (PartyCanTake(member, quest))
                    ++common;
    }
    return common;
}

// A member of a world party takes over the running quests of its leader, as a player who gets them shared.
void BotLifeMgr::PartyTakeQuests(Player* bot, BotLifeInfo& t, uint32 now)
{
    if (t.partyShareAt && int32(now - t.partyShareAt) < 0)
        return;
    t.partyShareAt = now + 15000;
    Player* leader = ObjectAccessor::GetPlayer(*bot, bot->GetGroup()->GetLeaderGUID());
    if (!leader || leader == bot || leader->GetMap() != bot->GetMap() || bot->GetExactDist(leader) > PARTY_SHARE_DIST)
        return;
    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 const questId = leader->GetQuestSlotQuestId(slot);
        if (!questId || leader->GetQuestStatus(questId) != QUEST_STATUS_INCOMPLETE || ActiveQuestCount(bot) >= _maxQuests + 1)
            continue;
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest || !PartyCanTake(bot, quest))
            continue;
        bot->AddQuestAndCheckCompletion(quest, nullptr);
        if (bot->FindQuestSlot(questId) >= MAX_QUEST_LOG_SIZE)
            continue;
        t.questStarted[questId] = now;
        Count(BLC_PARTY_QUEST_SHARED);
        if (_debug)
            BL_LOG_INFO("playerbots", "BotLife {}: takes quest {} from the party leader {}", bot->GetName(), questId, leader->GetName());
        if (t.state == BotLifeState::DO_QUEST && !PartyPrefersQuest(bot, t.questId))
            SetState(bot, t, BotLifeState::IDLE, now, 0);   // the quest of the party goes first
    }
}

// The choice between unfinished quests in a world party: a member goes for what the leader is working on, the leader for what a
// member has in its log too.
bool BotLifeMgr::PartyPrefersQuest(Player* bot, uint32 questId)
{
    Group* group = bot->GetGroup();
    if (!group || Info(bot).party != BOTLIFE_PARTY_WORLD)
        return false;
    bool const lead = group->GetLeaderGUID() == bot->GetGUID();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* other = ref->GetSource();
        if (!other || other == bot || !other->IsInWorld() || other->GetMap() != bot->GetMap())
            continue;
        if (lead ? other->GetQuestStatus(questId) == QUEST_STATUS_INCOMPLETE
            : other->GetGUID() == group->GetLeaderGUID() && Info(other).state == BotLifeState::DO_QUEST && Info(other).questId == questId)
            return true;
    }
    return false;
}

// A world party goes on as long as it is worth it. Members that are too far away or have nothing in common with the leader any
// more leave it. Returns why the whole party ends, null when it goes on. World thread.
char const* BotLifeMgr::PartyCheckWorld(Group* group, BotLifeParty& party, Player* leader, uint32 now)
{
    if (party.nextCheck && int32(now - party.nextCheck) < 0)
        return nullptr;
    party.nextCheck = now + PARTY_CHECK_MS;
    if (leader->IsBeingTeleported() || !leader->FindMap())
        return nullptr;

    uint32 gain = 0;
    std::vector<std::pair<Player*, char const*>> leaving;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* member = ObjectAccessor::FindConnectedPlayer(slot.guid);
        if (!member || !member->IsInWorld() || member->IsBeingTeleported())
            continue;
        gain += Info(member).questsRewarded * 1000;
        for (uint16 s = 0; s < MAX_QUEST_LOG_SIZE; ++s)
            if (uint32 const questId = member->GetQuestSlotQuestId(s))
                if (Quest const* quest = sObjectMgr->GetQuestTemplate(questId))
                    gain += QuestProgressValue(member, quest);
        if (member == leader)
            continue;
        auto lasts = [&](std::unordered_map<ObjectGuid, uint32>& since, bool is, uint32 limit)
        {
            if (!is)
            {
                since.erase(slot.guid);
                return false;
            }
            return now - since.emplace(slot.guid, now).first->second >= limit;
        };
        bool const apart = member->FindMap() != leader->FindMap() || member->GetExactDist(leader) > PARTY_FAR_DIST;
        if (lasts(party.farSince, apart, PARTY_APART_MS))
            leaving.emplace_back(member, "too far apart");
        else if (lasts(party.nothingSince, !PartyCommonQuests(leader, member), PARTY_NOTHING_MS))
            leaving.emplace_back(member, "nothing in common");
    }
    if (!party.gainTime || gain > party.gainValue)
        party.gainTime = now;
    party.gainValue = gain;
    if (now - party.gainTime >= PARTY_NO_GAIN_MS)
        return "no gain";

    for (auto const& out : leaving)
    {
        if (group->GetMembersCount() <= 2)
            return out.second;   // the core ends a group of one
        Player* member = out.first;
        BL_LOG_INFO("playerbots", "BotLife: {} leaves the party of {}: {}", member->GetName(), leader->GetName(), out.second);
        party.members.erase(std::remove(party.members.begin(), party.members.end(), member->GetGUID()), party.members.end());
        party.farSince.erase(member->GetGUID());
        party.nothingSince.erase(member->GetGUID());
        member->RemoveFromGroup(GROUP_REMOVEMETHOD_LEAVE);
        ReleaseBot(member);
        Info(member).partyPauseUntil = now + PARTY_PAUSE_MS;
        party.gainTime = now;
    }
    return nullptr;
}

void BotLifeMgr::PartyShareQuest(Player* leader, Quest const* /*quest*/, Creature* npc)
{
    // members take what this quest giver has for them (the leader's quest when they can, otherwise their own step of the chain)
    ForEachPartyMemberNear(leader, 40.0f, [&](Player* member)
    {
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI)
            return;
        for (uint32 questId : sObjectMgr->GetCreatureQuestRelations(npc->GetEntry()))
        {
            if (ActiveQuestCount(member) >= _maxQuests + 1)
                break;
            Quest const* q = sObjectMgr->GetQuestTemplate(questId);
            if (!q || member->GetQuestStatus(questId) != QUEST_STATUS_NONE || Info(member).skipQuests.count(questId))
                continue;
            if (!QuestLevelOk(member, q) || !GetPlan(q).supported)
                continue;
            if (!member->CanTakeQuest(q, false) || !member->CanAddQuest(q, false))
                continue;
            member->AddQuestAndCheckCompletion(q, npc);
            if (member->FindQuestSlot(questId) < MAX_QUEST_LOG_SIZE)
            {
                Info(member).questStarted[questId] = getMSTime();
                Count(BLC_PARTY_QUEST_SHARED);
            }
        }
    });
}

void BotLifeMgr::PartyTurnIn(Player* leader, Creature* npc, uint32 /*questId*/)
{
    // members hand in everything this NPC takes
    ForEachPartyMemberNear(leader, 40.0f, [&](Player* member)
    {
        for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        {
            uint32 memberQuest = member->GetQuestSlotQuestId(slot);
            if (!memberQuest || member->GetQuestStatus(memberQuest) != QUEST_STATUS_COMPLETE)
                continue;
            if (!sObjectMgr->GetCreatureQuestInvolvedRelations(npc->GetEntry()).HasQuest(memberQuest))
                continue;
            if (TurnIn(member, npc, memberQuest))
                Count(BLC_PARTY_QUEST_TURNIN);
        }
    });
}

void BotLifeMgr::PartyShareKill(Player* killer, Creature* killed)
{
    ForEachPartyMemberNear(killer, 40.0f, [&](Player* member)
    {
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI || !Info(member).party)
            return;
        BotLifeInfo& mt = Info(member);
        if (mt.lootQueue.size() >= 6)
            mt.lootQueue.pop_front();
        mt.lootQueue.push_back(killed->GetGUID());
    });
}
