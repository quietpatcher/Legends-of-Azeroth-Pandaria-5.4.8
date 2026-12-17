/*
 * Bot life: parties of random bots. A party has a bot leader that keeps living its bot life
 * (travel, quests, grinding); the members follow and assist the leader, loot, rest and share
 * the leader's quests. Parties are formed and disbanded on the world thread (map threads idle).
 */

#include "BotLife.h"
#include "CharacterCache.h"
#include "PlayerbotAIConfig.h"

#include "Creature.h"
#include "DatabaseEnv.h"
#include "Group.h"
#include "GroupMgr.h"
#include "Log.h"
#include "LootMgr.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "PathGenerator.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "QuestDef.h"
#include "Random.h"
#include "RandomPlayerbotMgr.h"
#include "ServerFacade.h"
#include "Timer.h"

#include <algorithm>
#include <map>
#include <sstream>
#include <random>
#include <tuple>
#include <unordered_map>
#include <sstream>
#include <mutex>
#include "PlayerbotSpec.h"
#include "Map.h"
#include "Action.h"
#include "AiObjectContext.h"

// (217) a player in contact with lava or slime: whoever gets up or is summoned next to it burns within seconds
static bool InLavaOrSlime(Player const* p)
{
    return (p->GetMap()->GetLiquidStatus(p->GetPhaseMask(), p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(),
        MAP_LIQUID_TYPE_MAGMA | MAP_LIQUID_TYPE_SLIME, nullptr, p->GetCollisionHeight()) & MAP_LIQUID_STATUS_IN_CONTACT) != 0;
}

namespace
{
    constexpr float PARTY_GATHER_DIST = 45.0f;       // leader waits when a member is further away
    constexpr float PARTY_FAR_DIST = 200.0f;         // member is summoned after being this far for a while
    constexpr uint32 PARTY_FAR_SUMMON_MS = 90000;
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
            || bot->GetVehicle() || bot->GetLevel() < 10)
            return false;
        Map* map = bot->GetMap();
        if (!map || map->Instanceable())
            return false;
        PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
        if (!botAI || botAI->IsRealPlayer() || botAI->HasRealPlayerMaster() || botAI->life.party)
            return false;
        return sRandomPlayerbotMgr->IsRandomBot(bot);
    }

    void ResetPartyState(Player* bot)
    {
        PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
        if (!botAI)
            return;
        BotLifeInfo& t = botAI->life;
        t.party = BOTLIFE_PARTY_NONE;
        t.partyWaitSince = 0;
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
            botAI->SetMaster(nullptr);
            botAI->ResetStrategies();
        }
    }
}

// ---------------------------------------------------------------------------------------------
// world thread

void BotLifeMgr::PartyUpdate(uint32 now)
{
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
                    if (!member->GetGroup())
                        ReleaseBot(member);
            it = _parties.erase(it);
            continue;
        }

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
                        memberAI->life.party = BOTLIFE_PARTY_NONE;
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
        if (!disband && now >= party.until && !leader->IsInCombat())
            disband = true;

        if (!disband)
        {
            // stragglers (different map or far away for a while) are brought back to the leader
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
            {
                if (slot.guid == party.leader)
                    continue;
                Player* member = ObjectAccessor::FindConnectedPlayer(slot.guid);
                if (!member || !member->IsInWorld())
                    continue;
                bool far = member->FindMap() != leader->FindMap() || member->GetExactDist(leader) > PARTY_FAR_DIST;
                if (!far || !member->IsAlive() || member->IsInCombat() || leader->IsInCombat() || member->IsBeingTeleported()
                    || leader->IsBeingTeleported() || leader->IsInFlight() || !leader->IsAlive()
                    || InLavaOrSlime(leader))   // (217) no summon into the lava next to the leader
                {
                    party.farSince.erase(slot.guid);
                    continue;
                }
                auto far_it = party.farSince.find(slot.guid);
                if (far_it == party.farSince.end())
                    party.farSince[slot.guid] = now;
                else if (now - far_it->second > PARTY_FAR_SUMMON_MS)
                {
                    party.farSince.erase(far_it);
                    QueueTeleport(member, leader->GetMapId(), leader->GetPositionX() + frand(-3.0f, 3.0f),
                        leader->GetPositionY() + frand(-3.0f, 3.0f), leader->GetPositionZ() + 0.5f, leader->GetOrientation());
                    Count(BLC_PARTY_SUMMON);
                }
            }
            members += group->GetMembersCount();
            ++it;
            continue;
        }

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

    // 3. new world parties up to the wanted share of the random bots
    if (!_partiesEnabled)
        return;
    uint32 total = uint32(sRandomPlayerbotMgr->GetAllBots().size());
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
                if (!sPlayerbotAIConfig->IsInRandomAccountList(sCharacterCache->GetCharacterAccountIdByGuid(slot.guid)))
                    real = true;
                continue;
            }
            if (!memberAI || memberAI->IsRealPlayer() || !sRandomPlayerbotMgr->IsRandomBot(member))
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
    uint32 bossesKilled = leaderAI ? leaderAI->life.dungeonBosses : 0;
    if (!strcmp(result, "already-done"))
    {
        // (finished-instance) neither a failed run nor a success
    }
    else if (!bossesKilled && strcmp(result, "cleared"))
        ++_dungeonRecord[d.id].first;
    else
        ++_dungeonRecord[d.id].second;
    std::string name = d.name;
    PlayerbotsDatabase.EscapeString(name);
    PlayerbotsDatabase.PExecute("INSERT INTO tt_botlife_dungeon_runs (ts, dungeon, name, raid, leader_level, result, kills, bosses, bosses_total, wipes, minutes) "
        "VALUES (UNIX_TIMESTAMP(), {}, '{}', {}, {}, '{}', {}, {}, {}, {}, {})", d.id, name, d.raid ? 1 : 0, leader ? uint32(leader->GetLevel()) : 0,
        result, leaderAI ? leaderAI->life.dungeonKills : 0, leaderAI ? leaderAI->life.dungeonBosses : 0, d.bosses, party.wipes,
        (now - party.formedAt) / MINUTE / IN_MILLISECONDS);
    LogRunEnd(d, party, leader, result);
}

bool BotLifeDungeonHandInPending(Player* leader);   // , BotLifeDungeon.cpp
bool BotLifeFinalBossDown(Player* leader, uint32 dungeonId);   // , BotLifeDungeon.cpp
bool BotLifeHasFinalBoss(uint32 dungeonId);   // (final-clear) BotLifeDungeon.cpp

bool BotLifeMgr::MaintainInstanceParty(Group* group, BotLifeParty& party, Player* leader, uint32 now)
{
    if (party.dungeon < 0 || uint32(party.dungeon) >= _dungeons.size())
        return true;
    BotLifeDungeon const& d = _dungeons[party.dungeon];
    PlayerbotAI* leaderAI = GET_PLAYERBOT_AI(leader);
    // the last encounter of this dungeon finder entry is down - that is the clear (maps with several
    // wings counted the other wings' bosses too); the dungeon's quests are handed in first (up to three minutes)
    bool const finalDown = leaderAI && leader->GetMapId() == d.map && BotLifeFinalBossDown(leader, d.id);
    if (finalDown && !leaderAI->life.dungeonDone && !leader->IsInCombat())
    {
        static std::unordered_map<uint32, uint32> s_finalSince;
        uint32& since = s_finalSince[group->GetLowGUID()];
        if (!since)
            since = now;
        if (!BotLifeDungeonHandInPending(leader) || now - since >= 3 * MINUTE * IN_MILLISECONDS)
        {
            s_finalSince.erase(group->GetLowGUID());
            leaderAI->life.dungeonDone = true;
        }
    }
    if (leaderAI && leaderAI->life.dungeonDone)
    {
        // (finished-instance) the last boss was already dead when the party came in and it killed nothing: not a clear
        if (finalDown && !leaderAI->life.dungeonKills && !leaderAI->life.dungeonBosses)
        {
            RecordDungeonRun(d, party, leader, "already-done", now);
            TC_LOG_INFO("playerbots", "BotLife: {} entered a finished {} (last boss already dead, nothing killed)", leader->GetName(), d.name);
            return true;
        }
        Count(BLC_DUNGEON_CLEARED);
        // nothing left to fight but bosses still standing is not a clear
        // (final-clear) with a known last encounter only its death is a clear; otherwise all bosses of the entry
        bool const incomplete = finalDown ? false : BotLifeHasFinalBoss(d.id) || (d.bosses && leaderAI->life.dungeonBosses < d.bosses);
        RecordDungeonRun(d, party, leader, incomplete ? "incomplete" : "cleared", now);
        TC_LOG_INFO("playerbots", "BotLife: {} {} {} ({} kills, {} bosses of {}, {} wipes, {} min)", leader->GetName(),
            incomplete ? "ends without the last boss:" : "cleared", d.name,
            leaderAI->life.dungeonKills, leaderAI->life.dungeonBosses, d.bosses, party.wipes, (now - party.formedAt) / MINUTE / IN_MILLISECONDS);
        return true;
    }
    if (now >= party.until)
    {
        Count(BLC_DUNGEON_TIMEOUT);
        RecordDungeonRun(d, party, leader, "timeout", now);
        TC_LOG_INFO("playerbots", "BotLife: {} ran out of time in {} ({} kills, {} bosses of {}, {} wipes)", leader->GetName(), d.name,
            leaderAI ? leaderAI->life.dungeonKills : 0, leaderAI ? leaderAI->life.dungeonBosses : 0, d.bosses, party.wipes);
        return true;
    }

    // (kill-first-adds) an add the party has to kill during a boss fight, as a real group does: the leader puts the skull on
    // the nearest one and the damage dealers switch to it (their dps target takes the skull first). Echo of Sylvanas (End
    // Time): one Risen Ghoul of Calling of the Highborne has to die before the ring reaches her.
    if (leaderAI && leader->GetMapId() == d.map && leader->IsAlive() && leader->IsInCombat())
    {
        static std::pair<uint32, uint32> const killFirst[] = { { 54123, 54191 } };   // boss, add
        for (auto const& kf : killFirst)
        {
            Creature* boss = leader->FindNearestCreature(kf.first, 100.0f, true);
            if (!boss || !boss->IsInCombat())
                continue;
            ObjectGuid const marked = group->GetTargetIcon(7);
            Creature* current = marked ? ObjectAccessor::GetCreature(*leader, marked) : nullptr;
            if (current && current->IsAlive() && current->GetEntry() == kf.second)
                break;
            if (Creature* add = leader->FindNearestCreature(kf.second, 60.0f, true))
            {
                group->SetTargetIcon(7, leader->GetGUID(), add->GetGUID(), 0);
                TC_LOG_INFO("playerbots", "BotLife: {} marks {} ({}) with the skull in {} ({} in combat)", leader->GetName(),
                    add->GetName(), add->GetEntry(), d.name, boss->GetName());
            }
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
            BotLifeInfo const& lt = leaderAI->life;
            std::ostringstream members;
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* m = ref->GetSource())
                    members << ' ' << m->GetName() << (m->IsAlive() ? ':' : '!') << (m->IsInCombat() ? 'c' : '-')
                        << int(m->GetExactDist(leader)) << "yd/" << int(m->GetHealthPct()) << "%/"
                        << (m->GetMaxPower(POWER_MANA) ? int(100 * m->GetPower(POWER_MANA) / m->GetMaxPower(POWER_MANA)) : -1);
            TC_LOG_INFO("playerbots", "DUNGEONBEAT {}: leader {} at {:.0f} {:.0f} {:.0f}, state {}, moving {}, target spawn {} hasDest {} dist {:.0f}, engage {} s, partywait {} s, "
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
    uint32 kills = leaderAI ? leaderAI->life.dungeonKills : 0;
    if (kills != party.lastKills || !party.lastKillTime)
    {
        party.lastKills = kills;
        party.lastKillTime = now;
    }
    // with every boss down the run is a clear, and three quiet minutes are enough (Shadowfang Keep: 5 of
    // 5 bosses after 7 minutes, then 8 more looking at trash nobody could reach, and booked as "stalled" 13 times of 14)
    else if (now - party.lastKillTime > ((leaderAI && d.bosses && leaderAI->life.dungeonBosses >= d.bosses) ? 3u : 8u) * MINUTE * IN_MILLISECONDS
        && !leader->IsInCombat())
    {
        bool const allBossesDown = leaderAI && d.bosses && leaderAI->life.dungeonBosses >= d.bosses;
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
        TC_LOG_INFO("playerbots", "BotLife: {} stalled in {} ({} kills, {} bosses of {}, {} wipes, {} min)", leader->GetName(), d.name,
            kills, leaderAI ? leaderAI->life.dungeonBosses : 0, d.bosses, party.wipes, (now - party.formedAt) / MINUTE / IN_MILLISECONDS);
        if (leaderAI)
        {
            BotLifeInfo const& lt = leaderAI->life;
            TC_LOG_INFO("playerbots", "BotLife: stall detail {}: pos {} {} {}, target spawn {}, hasDest {} dest {} {} {} dist {}, waitSince {}, skipped {}, combat {}",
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
    uint32 bosses = leaderAI ? leaderAI->life.dungeonBosses : 0;
    if (bosses != party.lastBosses || !party.lastBossTime)
    {
        party.lastBosses = bosses;
        party.lastBossTime = now;
    }
    // a party that still kills is on its way to the next boss: it gets ten minutes more
    // (party.lastKillTime is kept by the stall check above)
    uint32 const sinceBoss = now - party.lastBossTime;
    // (344-idle) after a wipe the party walks back to the boss through ground it already cleared (Scarlet Monastery: 260 yd,
    // 2-3 minutes, no kill): the idle time is six minutes then, otherwise the run ended 'partial' on the way to the second try
    bool const idle = now - party.lastKillTime > (party.wipes ? 6u : 3u) * MINUTE * IN_MILLISECONDS;
    if (bosses && !leader->IsInCombat() && bosses == party.lastBosses
        && ((idle && sinceBoss > (d.raid ? 25u : 15u) * MINUTE * IN_MILLISECONDS)
            || sinceBoss > (d.raid ? 35u : 25u) * MINUTE * IN_MILLISECONDS))
    {
        Count(BLC_DUNGEON_STALLED);
        RecordDungeonRun(d, party, leader, "partial", now);
        TC_LOG_INFO("playerbots", "BotLife: {} ends {} partially ({} kills, {} bosses of {}, {} wipes, {} min)", leader->GetName(), d.name,
            kills, bosses, d.bosses, party.wipes, (now - party.formedAt) / MINUTE / IN_MILLISECONDS);
        return true;
    }

    // a run with no boss down at all after 18 minutes is unwinnable for the bots (an untriggered scripted
    // event or an unreachable first boss). The 8-minute stall check misses it when the party keeps killing trash/adds (its
    // kill count keeps rising) or stays in perpetual combat, so it otherwise runs to the 50-minute hard timeout with a full
    // party stuck. End it early, free the party, and take the dungeon out of rotation until the encounter is fixed.
    // 
    // (end-time-30-min) End Time too: its echoes stand far apart, Jaina comes after sixteen staff fragments
    // (zf-first-boss-30-min, 439) Zul'Farrak too: the nearest-first route clears 90-130 trash before the first boss (first boss after
    // 8-18 min on dev and prod). Three prod runs of 30-31 Oct (96 / 82 / 39 kills, 1-2 min from Antu'sul / Theka) were cut at 18 min.
    if (!bosses && now - party.formedAt > (HasKillGate(d.map) || d.map == 938 || d.map == 209 ? 30u : 18u) * MINUTE * IN_MILLISECONDS)
    {
        Count(BLC_DUNGEON_STALLED);
        RecordDungeonRun(d, party, leader, "stalled", now);
        TC_LOG_INFO("playerbots", "BotLife: {} stuck with no boss in {} ({} kills, 0 bosses of {}, {} min) - ending early",
            leader->GetName(), d.name, kills, d.bosses, (now - party.formedAt) / MINUTE / IN_MILLISECONDS);
        MarkBadDungeon(d, "no boss in 18 min");
        return true;
    }

    std::vector<Player*> players;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (Player* p = ObjectAccessor::FindConnectedPlayer(slot.guid))
            if (p->IsInWorld())
                players.push_back(p);

    // diagnostics: the minute after a wipe, every member every 3 seconds (world thread only)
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
                TC_LOG_INFO("playerbots", "BotLife: after-wipe {}: map {} at {:.0f} {:.0f} {:.0f}, alive {}, ghost {}, health {}/{}, teleporting {}, queued {}",
                    p->GetName(), p->GetMapId(), p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(), p->IsAlive() ? 1 : 0,
                    p->HasAuraType(SPELL_AURA_GHOST) ? 1 : 0, p->GetHealth(), p->GetMaxHealth(), p->IsBeingTeleported() ? 1 : 0,
                    pAI && pAI->life.teleQueued ? 1 : 0);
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
        // (344-straggler) an ALIVE member on another map is a straggler that never got in (refused entry, see 344-difficulty), not a
        // casualty: counting it turned every fight of 120 s into a "wipe" of four living members (22 + 15 + 12 of 247 Scarlet
        // Monastery wipes on 27/28-10 had 4-5 alive at the wipe) and sent the party back to the entrance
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
                TC_LOG_INFO("playerbots", "BotLife: phantom combat {} in {}: victim {}, attackers {}, pet {}, in combat {} - clearing",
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
            TC_LOG_INFO("playerbots", "BotLife: lingering combat in {} with members down (leader {}): cleared for {} - the dead get up, no wipe",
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
            TC_LOG_INFO("playerbots", "BotLife: wipe {} in {}: {} of {} inside, {} alive, leader {} on map {} at {:.0f} {:.0f} {:.0f}, {} kills",
                party.wipes + 1, d.name, inside, uint32(players.size()), alive, leader->GetName(), leader->GetMapId(),
                leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ(), kills);
            // every member - where the way back after a wipe fails
            for (Player* p : players)
                TC_LOG_INFO("playerbots", "BotLife:   {} {} map {} at {:.0f} {:.0f} {:.0f}, health {}/{}, ghost {}, death state {}, in combat {}",
                    p->GetName(), p->IsAlive() ? "alive" : "dead", p->GetMapId(), p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(),
                    p->GetHealth(), p->GetMaxHealth(), p->HasAuraType(SPELL_AURA_GHOST) ? 1 : 0, uint32(p->getDeathState()), p->IsInCombat() ? 1 : 0);
        }
        if (++party.wipes >= 4)
        {
            Count(BLC_DUNGEON_WIPEOUT);
            RecordDungeonRun(d, party, leader, "wipeout", now);
            // wiping without a single kill: something about this dungeon (water, falling, scripted start) is beyond the bots
            if (!leaderAI || !leaderAI->life.dungeonKills)
                MarkBadDungeon(d, "wipeout");
            TC_LOG_INFO("playerbots", "BotLife: {} gives up {} after {} wipes ({} kills, {} bosses)", leader->GetName(), d.name, party.wipes,
                leaderAI ? leaderAI->life.dungeonKills : 0, leaderAI ? leaderAI->life.dungeonBosses : 0);
            return true;
        }
        if (leaderAI)
            leaderAI->life.ClearNoPathSkips();   // (344-nopath) the no path skips of this run are tried again after the wipe
        party.lastKillTime = now;   // (344-idle) the revive and the walk back to the boss are not an idle party: the idle clock starts at the wipe
        Count(BLC_DUNGEON_WIPE);
        s_wipeDiag[leader->GetGUID().GetCounter()] = { now + 60000, now };   // diagnostics: 
        for (Player* p : players)
        {
            if (!p->IsAlive())
            {
                p->ResurrectPlayer(1.0f);
                p->SpawnCorpseBones();
                TC_LOG_INFO("playerbots", "BotLife: after-wipe rez {}: alive {}, ghost {}, health {}/{}", p->GetName(), p->IsAlive() ? 1 : 0,
                    p->HasAuraType(SPELL_AURA_GHOST) ? 1 : 0, p->GetHealth(), p->GetMaxHealth());
            }
            QueueTeleport(p, d.map, d.x + frand(-2.0f, 2.0f), d.y + frand(-2.0f, 2.0f), d.z, d.o);
        }
        if (leaderAI)
        {
            leaderAI->life.dungeonTarget = 0;
            leaderAI->life.hasDest = false;
        }
        return false;
    }
    party.allDeadSince = 0;
    if (combat)
        return false;

    // (217) Blackrock Depths: the anchor stood in the lava lake (the navmesh has walkable floor polys under the lava), every
    // member got up 2 yd next to it and burned again 15-20 s later - 674 of 785 lava deaths on dev (25/26-10) were such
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
            p->ResurrectPlayer(0.7f);
            p->SpawnCorpseBones();
            Count(BLC_DUNGEON_REZ);
        }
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
        if (IsBanker(bot->GetGUID()) || IsLfgBot(bot->GetGUID()) || IsWalker(bot) || !IsSoloCandidate(bot))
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
            uint32 size = urand(2, 3);
            // nearest bots of about the same level
            std::vector<std::pair<float, size_t>> near;
            for (size_t j = 0; j < bots.size(); ++j)
            {
                if (j == i || used[j])
                    continue;
                int32 diff = int32(bots[j]->GetLevel()) - int32(leader->GetLevel());
                if (diff < -3 || diff > 3)
                    continue;
                // a guild mate in the zone before a stranger next door
                bool const mate = _guildGroups && leader->GetGuildId() && bots[j]->GetGuildId() == leader->GetGuildId();
                near.emplace_back(leader->GetExactDist(bots[j]) + (mate ? 0.0f : 100000.0f), j);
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
    group->SetLootMethod(NEED_BEFORE_GREED);   // FFA never rolled, BotRollChoice hook never fired - need/greed requires a real roll method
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
            memberAI->life.party = type;
            memberAI->SetMaster(leader);
            memberAI->ResetStrategies();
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
        leaderAI->life.party = type;
        leaderAI->ResetStrategies();   // the group strategies (tank, threat), as the members get
    }

    Count(BLC_PARTY_FORMED);
    if (_debug)
        TC_LOG_INFO("playerbots", "BotLife: party {} formed by {} (lvl {}, zone {}) with {} members, {} min",
            uint32(type), leader->GetName(), uint32(leader->GetLevel()), leader->GetZoneId(), party.members.size(), durationMs / MINUTE / IN_MILLISECONDS);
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
                    // (344-healerrange) the keep-up below exists for a healer that is too far behind; it used to switch on only when a
                    // fighting member was within 40 yd - at 45 yd (the gather distance of the leader) it never did, and the combat
                    // engine, which does not follow, left the healer standing (deathdiag: dist 45 los 0 casting 0 engine 0 incombat 0)
                    if (member != bot && member->IsInCombat() && bot->GetExactDist(member) < PARTY_FAR_DIST)
                        partyFights = true;
                    if (bot->GetExactDist(member) < 40.0f && (!hurt || member->GetHealthPct() < hurt->GetHealthPct()))
                        hurt = member;
                }
    // diagnostics: what a healer of a dungeon party does while its group fights
    if (partyFights && (t.party == BOTLIFE_PARTY_DUNGEON || t.party == BOTLIFE_PARTY_RAID) && PlayerBotSpec::IsHeal(bot, true))
    {
        static std::mutex s_healDiagLock;
        static std::unordered_map<ObjectGuid::LowType, uint32> s_healDiag;
        bool due = false;
        {
            std::lock_guard<std::mutex> guard(s_healDiagLock);
            uint32& next = s_healDiag[bot->GetGUID().GetCounter()];
            if (now >= next)
            {
                next = now + 15000;
                due = true;
            }
        }
        if (due)
        {
            static char const* const heals[] = { "flash heal", "heal", "renew", "power word: shield", "penance", "healing wave",
                "healing surge", "riptide", "healing touch", "regrowth", "rejuvenation", "holy light", "flash of light",
                "word of glory", "holy shock", "soothing mist", "surging mist", "renewing mist" };
            std::ostringstream known, strategies;
            for (char const* name : heals)
                if (uint32 id = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get())
                    known << ' ' << name << ':' << id;
            for (std::string const& s : botAI->GetStrategies(BOT_STATE_COMBAT))
                strategies << ' ' << s;
            // (part 2: whom the engine would heal, and whether the party heal actions can and want to)
            Unit* toHeal = botAI->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get();
            known << " | to heal " << (toHeal ? toHeal->GetName() : std::string("-")) << ' ' << (toHeal ? uint32(toHeal->GetHealthPct()) : 0u) << "%";
            if (toHeal && toHeal != bot)
                known << " dist " << uint32(bot->GetExactDist(toHeal)) << " los " << (bot->IsWithinLOSInMap(toHeal) ? 1 : 0);
            known << " moving " << (bot->isMoving() ? 1 : 0) << " motion " << uint32(bot->GetMotionMaster()->GetCurrentMovementGeneratorType()) << " |";
            // (healer-mana) what the mana depends on: chi and Mana Tea stacks (monk), spirit and intellect (all)
            {
                Aura const* tea = bot->GetAura(115867);
                known << " chi " << bot->GetPower(POWER_CHI) << '/' << bot->GetMaxPower(POWER_CHI) << " manatea " << (tea ? uint32(tea->GetStackAmount()) : 0u)
                      << " spi " << uint32(bot->GetStat(STAT_SPIRIT)) << " int " << uint32(bot->GetStat(STAT_INTELLECT)) << " |";
            }
            static char const* const partyHeals[] = { "flash heal on party", "power word: shield on party", "renew on party",
                "lesser healing wave on party", "riptide on party", "soothing mist on party", "renewing mist on party",
                "flash of light on party", "holy light on party", "rejuvenation on party", "regrowth on party", "healing touch on party" };
            for (char const* name : partyHeals)
                if (Action* action = botAI->GetAiObjectContext()->GetAction(name))
                    known << ' ' << name << ':' << (action->isPossible() ? 'P' : 'p') << (action->isUseful() ? 'U' : 'u');
            TC_LOG_INFO("playerbots", "BotLife healdiag {}: cls {} spec {} lvl {}, engine {}, in combat {}, casting {}, resting {}, looting {}, mana {}%, lowest {} {:.0f}% | combat strategies:{} | heals:{}",
                bot->GetName(), uint32(bot->GetClass()), uint32(bot->GetSpecialization()), uint32(bot->GetLevel()), uint32(botAI->GetState()),
                bot->IsInCombat() ? 1 : 0, bot->HasUnitState(UNIT_STATE_CASTING) ? 1 : 0, t.resting ? 1 : 0, t.lootTarget.IsEmpty() ? 0 : 1,
                uint32(bot->GetPowerPct(POWER_MANA)), hurt ? hurt->GetName() : std::string("-"), hurt ? hurt->GetHealthPct() : 100.0f,
                strategies.str(), known.str());
        }
    }
    // a healer keeps up with the leader (the tank) while the party fights - out of reach or sight it cannot
    // heal it; the combat engine does not follow
    if (partyFights && PlayerBotSpec::IsHeal(bot, true) && !bot->HasUnitState(UNIT_STATE_CASTING))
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
                    // (301-movement) a follow already running on this leader is left alone: MoveFollow every 1.5 s cancelled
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
        if (CombatSelfHeal(bot, t, now))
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
        // close by: the mmap path can detour around brambles and ledges (Razorfen Kraul 15-11: 28 yd of path with the player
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
        // (smart-lever) behind a closed door he is not within reach, however close: the lead holds (> 25 yd)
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

bool BotLifeMgr::PartyLeaderWait(Player* bot, BotLifeInfo& t, uint32 now)
{
    bool wait = false;
    Group* group = bot->GetGroup();
    // ev_sunken_temple_alliance.txt + ev_strat_service_alliance.txt, voorstel A: the lead bot of a dungeon finder
    // group with a real player waits for that player - while he has not loaded into the instance yet, and while he is more than
    // 40 yd away (until he is within 30 yd), so at the entrance and after every fight. Time-out 5 minutes (AFK player); after that
    // the lead goes on until the player is within reach again. Bots without a real player / bot parties: unchanged.
    if (group->isLFGGroup() && !t.party && t.lfgLeadInstance && t.lfgLeadInstance == bot->GetInstanceId())
    {
        bool realFar = false, farInMap = false;
        Player* farPlayer = nullptr;
        // DG-FOLLOW (15-11): the lead keeps within 25 yd (path distance) of the real player outside combat: it stops at > 25 yd and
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
        // state/dungeons_client.md  11::16: a real player who is alive, in this instance and > 40 yd
        // away is not left behind (he cannot /follow a lead he does not see). DG-FOLLOW (15-11): the limit is now 25 yd of path (was 40 yd).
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
            if (dist <= 15.0f || inCombat)
                t.realWalkBack = false;
            else if (t.realWalkBack || dist > 40.0f)   // 25-40 yd: the lead only holds (below); walking back at 25 yd pushed it to and fro
            {
                if ((!t.realWalkAt || now - t.realWalkAt >= 1500) && !MidDrop(bot))
                {
                    PathGenerator path(bot);
                    path.CalculatePath(farPlayer->GetPositionX(), farPlayer->GetPositionY(), farPlayer->GetPositionZ(), false);
                    // (smart-lever) never back through a closed door: the bot has no collision, the player has
                    if ((path.GetPathType() & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE)) || ClosedDoorBetween(bot, path))
                        t.realWalkBack = false;
                    else
                    {
                        if (!t.realWalkBack)
                            TC_LOG_INFO("playerbots", "BotLife {}: walks back to the real player {} ({} yd by path, 40 yd limit)", bot->GetName(), farPlayer->GetName(), uint32(dist));
                        t.realWalkBack = true;
                        t.realWalkAt = now;
                        bot->GetMotionMaster()->MovePoint(0, farPlayer->GetPositionX(), farPlayer->GetPositionY(), farPlayer->GetPositionZ(), true);
                    }
                }
                if (t.realWalkBack)
                    return true;
            }
        }
        // ev_strat_service_alliance_run3.txt, point 3: after the time-out the wait is not given up for good. A player
        // who is still in the map and > 40 yd behind is waited for again (new 90 s) each time the lead has come 60 yd further since it
        // gave up, or the run has booked another boss since (the next boss / door): run3 cleared 7 bosses without him.
        if (realFar && farInMap && t.realWaitGaveUp
            && (bot->GetExactDist(t.realGaveX, t.realGaveY, t.realGaveZ) >= 60.0f || t.dungeonBosses != t.realGaveBosses))
        {
            t.realWaitGaveUp = false;
            if (t.realWaitRounds < 250)
                ++t.realWaitRounds;
            TC_LOG_INFO("playerbots", "BotLife {}: the real player of the dungeon finder group is still > 25 yd behind (lead moved on / next boss), waits again", bot->GetName());
        }
        if (!realFar)
        {
            t.realWaitLogAt = 0;
            if (t.realWaitSince)
                TC_LOG_INFO("playerbots", "BotLife {}: the real player of the dungeon finder group is within reach, the lead goes on", bot->GetName());
            t.realWaitSince = 0;
            t.realWaitGaveUp = false;
            t.realWaitRounds = 0;
        }
        else if (!t.realWaitGaveUp)
        {
            if (!t.realWaitSince)
            {
                t.realWaitSince = now;
                TC_LOG_INFO("playerbots", "BotLife {}: waits for the real player of the dungeon finder group (not in the instance or > 25 yd by path)", bot->GetName());
            }
            if (now - t.realWaitSince > (farInMap ? 900000u : 300000u))   // DG-FOLLOW: 15 min for a player who is in the instance, 5 min while he is not there
            {
                t.realWaitGaveUp = true;
                t.realWaitSince = 0;
                t.realGaveX = bot->GetPositionX();
                t.realGaveY = bot->GetPositionY();
                t.realGaveZ = bot->GetPositionZ();
                t.realGaveBosses = t.dungeonBosses;
                TC_LOG_INFO("playerbots", "BotLife {}: waited {} for the real player, goes on without him (waits again after 60 yd / the next boss)", bot->GetName(),
                    farInMap ? "15 minutes" : "5 minutes");
            }
            else
            {
                // DG-FOLLOW (15-11): log every 30 s so a client run shows the lead standing still for the player
                if (!t.realWaitLogAt || now - t.realWaitLogAt >= 30000)
                {
                    t.realWaitLogAt = now;
                    TC_LOG_INFO("playerbots", "BotLife {}: holds for the real player {} ({} yd by path, waits until 15 yd, {} s)", bot->GetName(),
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
        // (344-healergather) a healer is waited for from 30 yd (the distance its own keep-up works to), not from 45: at 45 yd it
        // is out of heal range and mostly out of sight when the pull starts
        float const gather = (t.party == BOTLIFE_PARTY_DUNGEON && PlayerBotSpec::IsHeal(member, true)) ? 30.0f : PARTY_GATHER_DIST;
        if (d > gather || member->IsInCombat() || (memberAI && (memberAI->life.resting || !memberAI->life.lootTarget.IsEmpty())))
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
            if (!q || member->GetQuestStatus(questId) != QUEST_STATUS_NONE || memberAI->life.skipQuests.count(questId))
                continue;
            if (!QuestLevelOk(member, q) || !GetPlan(q).supported)
                continue;
            if (!member->CanTakeQuest(q, false) || !member->CanAddQuest(q, false))
                continue;
            member->AddQuestAndCheckCompletion(q, npc);
            if (member->FindQuestSlot(questId) < MAX_QUEST_LOG_SIZE)
            {
                memberAI->life.questStarted[questId] = getMSTime();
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
        if (!memberAI || !memberAI->life.party)
            return;
        BotLifeInfo& mt = memberAI->life;
        if (mt.lootQueue.size() >= 6)
            mt.lootQueue.pop_front();
        mt.lootQueue.push_back(killed->GetGUID());
    });
}
