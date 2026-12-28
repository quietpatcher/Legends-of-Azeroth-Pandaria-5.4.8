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
 * BotLife dungeon finder: fills the queue of a real player with bots of the missing roles, and lets the tank bot lead the
 * group through the dungeon.
 *
 * What the playerbots module already does is used as it is: a bot answers the role check and the proposal through its
 * engine (LfgActions.cpp), a real player is preferred as group leader and decides on a vote kick with
 * LFG.Boot.BotsFollowLeader, and bots the engine runs queue by themselves (AiPlayerbot.RandomBotJoinLfg). What is missing
 * there is here: bots that BotLife steers never reach that action, nobody looks at which role is still missing, and inside
 * the bots only follow the player.
 */

#include "BotLife.h"
#include "BotLifeCompat.h"

#include "Group.h"
#include "LFGMgr.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "PathGenerator.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include "Random.h"
#include "RandomPlayerbotMgr.h"
#include "World.h"
#include "WorldSession.h"

#include <algorithm>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

void BotLifeSetLfgGroupWing(Group const* group, uint32 dungeonId);   // BotLifeDungeon.cpp

namespace
{
    constexpr uint32 LFG_FILL_LEVELS = 3;                 // levels between the player and a bot that fills
    constexpr uint32 LFG_FILL_LEVELS_WIDE = 10;           // when a role stays empty: the finder still checks the dungeon's own level range
    constexpr uint32 LFG_MAX_TRIES = 40;                  // joins tried for one player per round
    constexpr float LFG_FIGHT_NEAR = 60.0f;               // a fight of the group this near keeps a healer on "stay" from a dead player
    constexpr uint8 LFG_REZ_FAILS = 5;                    // resurrections in a row that did not start, then a longer pause
    constexpr uint32 LFG_REZ_PAUSE_MS = 30 * IN_MILLISECONDS;
    constexpr uint32 LFG_REVIVE_MS = 20 * IN_MILLISECONDS;
    constexpr uint32 LFG_OUTSIDE_MS = 20 * IN_MILLISECONDS;
    constexpr uint32 LFG_ALL_DEAD_MS = 60 * IN_MILLISECONDS;
    constexpr uint32 LFG_ORPHAN_MS = 120 * IN_MILLISECONDS;
    constexpr uint32 LFG_FINISHED_MS = 45 * IN_MILLISECONDS;   // loot and rolls first
    constexpr uint32 LFG_SPELL_COOLDOWN = 71328;          // Dungeon Cooldown: keeps a bot out of the next random dungeon

    enum LfgSlot { SLOT_TANK, SLOT_HEALER, SLOT_DAMAGE, SLOT_COUNT };

    bool IsReal(Player const* player)
    {
        return player && player->GetSession() && !player->GetSession()->IsBot();
    }

    // the first queue of this guid that is waiting (queued, role check or proposal); 0 = none
    uint32 WaitingQueue(ObjectGuid guid, lfg::LfgState* stateOut = nullptr)
    {
        if (lfg::PlayerQueueDataMap const* queues = sLFGMgr->GetPlayerQueues(guid))
            for (auto const& q : *queues)
            {
                lfg::LfgState const state = sLFGMgr->GetState(guid, q.first);
                if (state == lfg::LFG_STATE_QUEUED || state == lfg::LFG_STATE_ROLECHECK || state == lfg::LFG_STATE_PROPOSAL)
                {
                    if (stateOut)
                        *stateOut = state;
                    return q.first;
                }
            }
        return 0;
    }

    LfgSlot SlotOf(Player* bot)
    {
        if (PlayerBotSpec::IsTank(bot, true))
            return SLOT_TANK;
        return PlayerBotSpec::IsHeal(bot, true) ? SLOT_HEALER : SLOT_DAMAGE;
    }

    uint8 RoleOf(LfgSlot slot)
    {
        return slot == SLOT_TANK ? lfg::PLAYER_ROLE_TANK : slot == SLOT_HEALER ? lfg::PLAYER_ROLE_HEALER : lfg::PLAYER_ROLE_DAMAGE;
    }

    bool IsScenario(lfg::LFGDungeonData const* dungeon)
    {
        return dungeon->difficulty == SCENARIO_DIFFICULTY_NORMAL || dungeon->difficulty == SCENARIO_DIFFICULTY_HEROIC;
    }

    // A bot that ran one of these dungeons before is still bound to that instance. A heroic bind locks it out, and the group
    // of the finder copies the binds of its leader, which would put the player into a cleared instance.
    void ReleaseBinds(Player* bot, lfg::LfgDungeonSet const& dungeons)
    {
        bool released = false;
        for (uint32 id : dungeons)
            if (lfg::LFGDungeonData const* dungeon = sLFGMgr->GetLFGDungeon(id))
                for (uint8 difficulty = 0; difficulty < MAX_DIFFICULTY; ++difficulty)
                    if (bot->GetBoundInstance(dungeon->map, Difficulty(difficulty)))
                    {
                        bot->UnbindInstance(dungeon->map, Difficulty(difficulty));
                        released = true;
                    }
        if (released)
            sLFGMgr->InitializeLockedDungeons(bot);
    }

    // a party of random bots in the open world, which a member may leave for the queue of a player
    bool IsBotParty(Group* group)
    {
        if (group->isLFGGroup() || group->isBGGroup() || group->isBFGroup() || group->isRaidGroup())
            return false;
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
            if (!sRandomPlayerbotMgr->IsRandomBot(slot.guid.GetCounter()))
                return false;
        return true;
    }

    std::vector<Player*> RealPlayersInWorld()
    {
        std::vector<Player*> players;
        for (auto const& pair : sWorld->GetAllSessions())
            if (Player* player = pair.second ? pair.second->GetPlayer() : nullptr)
                if (IsReal(player) && player->IsInWorld())
                    players.push_back(player);
        return players;
    }

    // The dungeon finder groups with a real player, each once, with one of those players. Not to be kept: a bot that leaves can
    // end its group, and the core deletes the group with that.
    std::vector<std::pair<Group*, Player*>> RealFinderGroups(std::vector<Player*> const& players)
    {
        std::vector<std::pair<Group*, Player*>> groups;
        std::unordered_set<ObjectGuid> seen;
        for (Player* player : players)
            if (Group* group = player->GetGroup())
                if (group->isLFGGroup() && seen.insert(group->GetGUID()).second)
                    groups.emplace_back(group, player);
        return groups;
    }

    lfg::LfgState GroupState(Group* group)
    {
        uint32 const queueId = sLFGMgr->GetActiveQueueId(group->GetGUID());
        return queueId ? sLFGMgr->GetState(group->GetGUID(), queueId) : lfg::LFG_STATE_NONE;
    }

    void ReviveBot(Player* bot, float health)
    {
        bot->ResurrectPlayer(health);
        bot->SpawnCorpseBones();
    }

    void GoHome(Player* bot)
    {
        if (bot->IsInWorld() && bot->GetMap()->IsDungeon() && !bot->IsBeingTeleported())
            sBotLife->QueueTeleport(bot, bot->m_homebindMapId, bot->m_homebindX, bot->m_homebindY, bot->m_homebindZ, bot->GetOrientation());
    }

    // a timer per guid that runs while a condition holds; what was not seen in a round is forgotten
    class SinceMap
    {
    public:
        uint32 Elapsed(ObjectGuid guid, uint32 now)
        {
            _seen.insert(guid);
            return now - _since.try_emplace(guid, now).first->second;
        }
        void Restart(ObjectGuid guid, uint32 now) { _since[guid] = now; }
        void EndRound()
        {
            for (auto itr = _since.begin(); itr != _since.end();)
                itr = _seen.count(itr->first) ? std::next(itr) : _since.erase(itr);
            _seen.clear();
        }

    private:
        std::unordered_map<ObjectGuid, uint32> _since;
        std::unordered_set<ObjectGuid> _seen;
    };

    // the run is done: the bots thank the group and leave it, one a round
    void ThanksAndLeave(std::vector<std::pair<Group*, Player*>> const& groups, uint32 now)
    {
        static SinceMap finished;
        static std::unordered_set<ObjectGuid> thanked;
        std::unordered_set<ObjectGuid> current;
        for (auto const& [group, player] : groups)
        {
            if (GroupState(group) != lfg::LFG_STATE_FINISHED_DUNGEON)
                continue;
            current.insert(group->GetGUID());
            if (finished.Elapsed(group->GetGUID(), now) < LFG_FINISHED_MS)
                continue;
            std::vector<Player*> bots;
            bool fighting = false;
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* member = ref->GetSource())
                {
                    fighting = fighting || member->IsInCombat();
                    if (!IsReal(member) && member->IsInWorld() && !member->IsBeingTeleported())
                        bots.push_back(member);
                }
            if (fighting || bots.empty())
                continue;
            if (thanked.insert(group->GetGUID()).second)
            {
                static char const* const lines[] = { "Thanks for the group!", "ty all, gg", "Thanks, that was fun!",
                    "gg, thanks for the run!", "Thanks everyone, good luck out there!", "That went well, thanks all!" };
                if (PlayerbotAI* ai = GET_PLAYERBOT_AI(bots[urand(0, bots.size() - 1)]))
                    ai->SayToParty(lines[urand(0, std::size(lines) - 1)]);
                continue;   // the goodbyes start on the next round
            }
            // the last member but one ends the group: it is not touched any more after this
            Player* bot = bots.front();
            BL_LOG_INFO("playerbots", "BotLife: {} leaves the finished dungeon finder group of {}", bot->GetName(), player->GetName());
            bot->RemoveFromGroup();   // the finder takes it back to where it queued
            GoHome(bot);              // unless it has no way back
        }
        finished.EndRound();
        for (auto itr = thanked.begin(); itr != thanked.end();)
            itr = current.count(*itr) ? std::next(itr) : thanked.erase(itr);
    }

    // a finder group the players have left: its bots leave as well, or they stay inside and are lost for the next queue
    void LeaveOrphanGroups(uint32 now)
    {
        static SinceMap orphans;
        std::unordered_set<ObjectGuid> handled;
        for (auto const& entry : sRandomPlayerbotMgr->GetAllBots())
        {
            Player* bot = entry.second;
            Group* group = bot && bot->IsInWorld() ? bot->GetGroup() : nullptr;
            if (!group || !group->isLFGGroup() || bot->IsBeingTeleported() || bot->IsInCombat() || !handled.insert(group->GetGUID()).second)
                continue;
            bool botsOnly = true;   // a player who is offline keeps the group
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
                botsOnly = botsOnly && sRandomPlayerbotMgr->IsRandomBot(slot.guid.GetCounter());
            if (!botsOnly || orphans.Elapsed(group->GetGUID(), now) < LFG_ORPHAN_MS)
                continue;
            BL_LOG_INFO("playerbots", "BotLife: {} leaves a dungeon finder group without a player", bot->GetName());
            bot->RemoveFromGroup();
            GoHome(bot);
        }
        orphans.EndRound();
    }

    // Bots of a running group that are outside (never came in, or released after a wipe) are revived and brought in the way a
    // player presses 'teleport to dungeon'. When everybody inside is dead the bots release first.
    void BringInBots(std::vector<std::pair<Group*, Player*>> const& groups, uint32 now)
    {
        static SinceMap outside;
        static SinceMap allDead;
        for (auto const& [group, player] : groups)
        {
            if (GroupState(group) != lfg::LFG_STATE_DUNGEON)
                continue;
            bool anyoneAlive = false, trouble = false;
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* member = ref->GetSource())
                    if (member->IsInWorld() && member->GetMap()->IsDungeon())
                    {
                        anyoneAlive = anyoneAlive || member->IsAlive();
                        trouble = trouble || !member->IsAlive() || member->IsInCombat();
                    }
            std::vector<Player*> members;   // a teleport inside the loop must not depend on the list of the group
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                members.push_back(ref->GetSource());
            for (Player* bot : members)
            {
                if (!bot || !bot->GetSession() || !bot->GetSession()->IsBot() || !bot->IsInWorld() || bot->IsBeingTeleported())
                    continue;
                if (bot->GetMap()->IsDungeon())
                {
                    if (!bot->IsAlive() && !anyoneAlive && allDead.Elapsed(bot->GetGUID(), now) >= LFG_ALL_DEAD_MS)
                    {
                        allDead.Restart(bot->GetGUID(), now);
                        if (!bot->HasPlayerFlag(PLAYER_FLAGS_GHOST))
                            bot->BuildPlayerRepop();
                        bot->RepopAtGraveyard();
                    }
                    continue;
                }
                if (outside.Elapsed(bot->GetGUID(), now) < LFG_OUTSIDE_MS)
                    continue;
                outside.Restart(bot->GetGUID(), now);   // the next try, if this one does not work
                if (!bot->IsAlive())
                    ReviveBot(bot, 1.0f);
                if (bot->GetVehicle())
                    bot->ExitVehicle();
                bot->CombatStop(true);
                BL_LOG_INFO("playerbots", "BotLife: {} (map {}) brought into the dungeon finder dungeon of {}{}", bot->GetName(),
                    bot->GetMapId(), player->GetName(), trouble ? " at the entrance" : "");
                // without fromOpcode the finder sets it next to a member inside, which after a wipe is a corpse among the enemies
                sLFGMgr->TeleportPlayer(bot, false, trouble);
            }
        }
        outside.EndRound();
        allDead.EndRound();
    }

    // a real player of the group who lies dead on this map
    Player* DeadRealMember(Group* group, Player* bot)
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (IsReal(member) && !member->IsAlive() && member->IsInWorld() && member->FindMap() == bot->FindMap() && !member->IsGameMaster())
                    return member;
        return nullptr;
    }

    uint32 ResurrectSpell(Player* bot)
    {
        uint32 spellId = 0;
        switch (bot->GetClass())
        {
            case CLASS_PRIEST: spellId = 2006; break;
            case CLASS_PALADIN: spellId = 7328; break;
            case CLASS_SHAMAN: spellId = 2008; break;
            case CLASS_DRUID: spellId = 50769; break;
            case CLASS_MONK: spellId = 115178; break;
            default: break;
        }
        return spellId && bot->HasSpell(spellId) ? spellId : 0;
    }

    // somebody of the group fights close enough to need the healer
    bool GroupFightsNear(Player* bot, Group* group)
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member->IsInWorld() && member->FindMap() == bot->FindMap() && member->IsAlive() && member->IsInCombat()
                    && bot->GetExactDist(member) < LFG_FIGHT_NEAR)
                    return true;
        return false;
    }

    // a healer walks to the dead player and resurrects; true = this tick is used
    bool HealerResurrectsPlayer(Player* bot, BotLifeInfo& t, Group* group, uint32 now)
    {
        if (bot->IsInCombat() || bot->HasUnitState(UNIT_STATE_CASTING) || !PlayerBotSpec::IsHeal(bot, true))
            return false;
        uint32 const spellId = ResurrectSpell(bot);
        Player* dead = spellId ? DeadRealMember(group, bot) : nullptr;
        if (!dead || dead->IsRessurectRequested())
        {
            t.rezWalk = false;
            t.rezFails = 0;
            return false;
        }
        // without the mana it does not set out, or the cast fails and it walks to and fro; the engine has the tick and lets it drink
        if (!BotLifeHasPowerFor(bot, spellId))
        {
            t.rezWalk = false;
            return false;
        }
        if (now < t.nextRezOrder)   // the ticks between two orders stay with the walk, or the follow pulls the healer back
            return t.rezWalk;
        t.nextRezOrder = now + 1500;
        if (bot->GetExactDist(dead) > 25.0f || !bot->IsWithinLOSInMap(dead))
        {
            PathGenerator path(bot);
            path.CalculatePath(dead->GetPositionX(), dead->GetPositionY(), dead->GetPositionZ(), false);
            t.rezWalk = !(path.GetPathType() & PATHFIND_NOPATH);
            if (t.rezWalk)
                bot->GetMotionMaster()->MovePoint(0, dead->GetPositionX(), dead->GetPositionY(), dead->GetPositionZ(), true);
            return t.rezWalk;
        }
        t.rezWalk = false;
        bot->StopMoving();
        bot->SetFacingToObject(dead);
        bot->CastSpell(dead, spellId, false);
        if (!bot->HasUnitState(UNIT_STATE_CASTING))
        {
            // not started: it waits here for the next try and does not walk back in between, but not for ever
            t.rezWalk = ++t.rezFails < LFG_REZ_FAILS;
            if (!t.rezWalk)
            {
                t.rezFails = 0;
                t.nextRezOrder = now + LFG_REZ_PAUSE_MS;
            }
            return true;
        }
        t.rezFails = 0;
        BL_LOG_INFO("playerbots", "BotLife {}: resurrects {} (spell {}) in map {}", bot->GetName(), dead->GetName(), spellId, bot->GetMapId());
        return true;
    }
}

// ---------------------------------------------------------------------------------------------
// world thread

bool BotLifeMgr::IsLfgBot(ObjectGuid guid) const
{
    return _lfgBots.count(guid) != 0;
}

// a bot leaves its bot party for the queue of a player
void BotLifeMgr::LeaveBotParty(Player* bot)
{
    // the group is not kept: it is gone when only two were left
    auto itr = bot->GetGroup() ? _parties.find(bot->GetGroup()->GetLowGUID()) : _parties.end();
    if (itr != _parties.end())
    {
        // off the list first: a party that is disbanded sends every listed member back to where it came from
        BotLifeParty& party = itr->second;
        party.members.erase(std::remove(party.members.begin(), party.members.end(), bot->GetGUID()), party.members.end());
        party.farSince.erase(bot->GetGUID());
        party.origin.erase(bot->GetGUID());
    }
    if (bot->GetGroup())
        bot->RemoveFromGroup();
    DropPartyState(bot);   // also for a bot whose party ended when another member was taken a moment ago
}

bool BotLifeMgr::CanFillLfg(Player* bot, Player* player)
{
    if (!bot || !bot->IsInWorld() || !bot->IsAlive() || bot->IsInCombat() || bot->IsBeingTeleported() || bot->IsInFlight()
        || bot->GetTeam() != player->GetTeam() || bot->GetMap()->Instanceable() || bot->InBattleground() || bot->InBattlegroundQueue()
        || BotLifeLockedInStartZone(bot)
        || std::abs(int32(bot->GetLevel()) - int32(player->GetLevel())) > int32(LFG_FILL_LEVELS_WIDE)
        || IsBanker(bot->GetGUID()) || IsLfgBot(bot->GetGUID()) || WaitingQueue(bot->GetGUID()))
        return false;
    BotLifeInfo const& t = Info(bot);
    if (t.ferryPhase || t.taxiPhase || t.teleQueued)
        return false;
    if (Group* group = bot->GetGroup())
        if (!IsBotParty(group))
            return false;
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    return botAI && !botAI->HasRealPlayerMaster();
}

// Queue bots for the roles that are missing next to this player (or the group this player leads). The roles of the bots that
// joined before are counted, so a bot that dropped out is replaced in the next round.
void BotLifeMgr::FillLfgQueue(Player* player, uint32 queueId, uint32 now)
{
    lfg::LfgDungeonSet const dungeons = sLFGMgr->GetSelectedDungeons(player->GetGUID(), queueId);
    if (dungeons.empty())
        return;
    bool scenario = false;
    for (uint32 id : dungeons)
    {
        lfg::LFGDungeonData const* dungeon = sLFGMgr->GetLFGDungeon(id);
        if (!dungeon || (dungeon->type != lfg::LFG_TYPE_DUNGEON && dungeon->type != lfg::LFG_TYPE_HEROIC && dungeon->type != lfg::LFG_TYPE_RANDOM)
            || dungeon->category == lfg::LFG_CATEGORY_LFR || dungeon->category == lfg::LFG_CATEGORY_FLEX)
            return;   // no raids
        scenario = scenario || IsScenario(dungeon);
    }

    uint32 need[SLOT_COUNT] = { scenario ? 0u : 1u, scenario ? 0u : 1u, 3u };
    auto take = [&](uint8 roles)
    {
        if (!scenario && (roles & lfg::PLAYER_ROLE_HEALER) && need[SLOT_HEALER])
            --need[SLOT_HEALER];
        else if (!scenario && (roles & lfg::PLAYER_ROLE_TANK) && need[SLOT_TANK])
            --need[SLOT_TANK];
        else if (need[SLOT_DAMAGE])
            --need[SLOT_DAMAGE];
    };
    if (Group* group = player->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                take(sLFGMgr->GetRoles(member->GetGUID(), queueId));
    }
    else
        take(sLFGMgr->GetRoles(player->GetGUID(), queueId));
    for (auto const& entry : _lfgBots)
        if (entry.second.player == player->GetGUID())
            take(entry.second.role);

    uint32 joined = 0;
    if (need[SLOT_TANK] || need[SLOT_HEALER] || need[SLOT_DAMAGE])
    {
        std::vector<Player*> bots;
        for (auto const& entry : sRandomPlayerbotMgr->GetAllBots())
            if (CanFillLfg(entry.second, player))
                bots.push_back(entry.second);
        std::shuffle(bots.begin(), bots.end(), RandomEngine::Instance());
        // bots close to the player's level first (the others only fill a role that would stay empty), among them those
        // without a party, then those of the player's own level
        std::stable_sort(bots.begin(), bots.end(), [player](Player* a, Player* b)
        {
            auto key = [player](Player* bot)
            {
                uint32 const diff = uint32(std::abs(int32(bot->GetLevel()) - int32(player->GetLevel())));
                return std::make_tuple(diff > LFG_FILL_LEVELS ? diff : 0u, bot->GetGroup() != nullptr, diff != 0);
            };
            return key(a) < key(b);
        });
        uint32 tries = 0;
        for (Player* bot : bots)
        {
            LfgSlot const slot = scenario ? SLOT_DAMAGE : SlotOf(bot);
            if (!need[slot])
                continue;
            if (++tries > LFG_MAX_TRIES)
                break;
            lfg::LfgDungeonSet botDungeons = dungeons;
            ReleaseBinds(bot, botDungeons);
            bot->RemoveAurasDueToSpell(LFG_SPELL_COOLDOWN);
            LeaveBotParty(bot);
            sLFGMgr->JoinLfg(bot, lfg::LfgRoles(RoleOf(slot)), botDungeons, "");
            if (!WaitingQueue(bot->GetGUID()))
                continue;   // locked out of these dungeons (level, item level, deserter)
            --need[slot];
            ++joined;
            _lfgBots[bot->GetGUID()] = { player->GetGUID(), RoleOf(slot), now };
        }
    }

    // a queue that is complete forms within seconds: its bots wait for it, so that none is in a fight when it is asked.
    // While a role is missing the others go on with their quests.
    bool const complete = !need[SLOT_TANK] && !need[SLOT_HEALER] && !need[SLOT_DAMAGE];
    for (auto const& entry : _lfgBots)
        if (entry.second.player == player->GetGUID())
            if (Player* bot = ObjectAccessor::FindConnectedPlayer(entry.first))
                Info(bot).lfgHold = complete;
    if (joined)
    {
        Count(BLC_LFG_BOT_QUEUED, joined);
        BL_LOG_INFO("playerbots", "BotLife: {} bots join the dungeon finder for {} (level {}, dungeon {}, queued {} s), still missing: tank {}, healer {}, damage {}",
            joined, player->GetName(), uint32(player->GetLevel()), *dungeons.begin(),
            uint32(time(nullptr) - sLFGMgr->GetPlayerQueueData(player->GetGUID(), queueId).JoinTime), need[SLOT_TANK], need[SLOT_HEALER], need[SLOT_DAMAGE]);
    }
    if (!complete)
        Count(BLC_LFG_SHORT);
}

void BotLifeMgr::LfgUpdate(uint32 now)
{
    std::vector<Player*> const players = RealPlayersInWorld();
    ThanksAndLeave(RealFinderGroups(players), now);
    LeaveOrphanGroups(now);
    BringInBots(RealFinderGroups(players), now);   // looked up again: a group can have ended just above

    // bots that are out of the queue (in a dungeon, or it was refused), and those whose player is no longer waiting
    for (auto itr = _lfgBots.begin(); itr != _lfgBots.end();)
    {
        Player* bot = ObjectAccessor::FindConnectedPlayer(itr->first);
        uint32 const queueId = bot ? WaitingQueue(itr->first) : 0;
        if (queueId && WaitingQueue(itr->second.player))
        {
            ++itr;
            continue;
        }
        if (queueId && !bot->GetGroup())
            sLFGMgr->LeaveLfg(itr->first, queueId);
        if (bot)
            Info(bot).lfgHold = false;
        itr = _lfgBots.erase(itr);
    }

    bool waiting = false;
    for (Player* player : players)
    {
        lfg::LfgState state = lfg::LFG_STATE_NONE;
        uint32 const queueId = WaitingQueue(player->GetGUID(), &state);
        if (!queueId)
            continue;
        waiting = true;
        Group* group = player->GetGroup();
        if (!_lfgFill || state != lfg::LFG_STATE_QUEUED || (group && (group->isLFGGroup() || group->GetLeaderGUID() != player->GetGUID())))
            continue;
        if (time(nullptr) - sLFGMgr->GetPlayerQueueData(player->GetGUID(), queueId).JoinTime >= time_t(_lfgDelaySeconds))
            FillLfgQueue(player, queueId, now);
    }

    // the engine of a bot answers a proposal, so a bot that has one is not steered (also a bot that queued by itself)
    if (waiting || _lfgProposals)
    {
        _lfgProposals = false;
        for (auto const& entry : sRandomPlayerbotMgr->GetAllBots())
            if (Player* bot = entry.second)
            {
                lfg::LfgState state = lfg::LFG_STATE_NONE;
                bool const asked = WaitingQueue(bot->GetGUID(), &state) && state != lfg::LFG_STATE_QUEUED;
                Info(bot).lfgAsked = asked;
                _lfgProposals = _lfgProposals || asked;
            }
    }
}

// ---------------------------------------------------------------------------------------------
// map thread

// Outside: true = the bot stands still for a queue that is about to form.
bool BotLifeMgr::LfgQueueHold(Player* bot, BotLifeInfo& t)
{
    if (!t.lfgHold || t.lfgAsked || bot->GetGroup() || !bot->IsAlive() || bot->IsInCombat())
        return false;
    if (bot->isMoving())
        bot->StopMoving();
    return true;
}

// Inside, in a dungeon finder group with a real player. The tank bot leads as it leads a bot party, the others keep with it.
// A player who is the tank leads: then the bots follow that player, as the playerbots module has it.
// False: not our group, the normal rules apply. True: 'steered' is the answer for this tick.
bool BotLifeMgr::LfgMemberUpdate(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now, bool& steered)
{
    steered = false;
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    Map* map = bot->GetMap();
    Player* lead = nullptr;
    // "flee" and "+passive": such a bot does not fight, so it does not lead and does not walk along with the lead either. A dead one counts
    // as before, so that it is revived.
    auto passive = [](Player* member)
    {
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        return memberAI && member->IsAlive()
            && (memberAI->HasStrategy("passive", BOT_STATE_NON_COMBAT) || memberAI->HasStrategy("passive", BOT_STATE_COMBAT));
    };
    if (_lfgLead && group && group->isLFGGroup() && !t.party && map->IsDungeon() && !map->IsRaid() && !map->IsScenario())
    {
        bool hasReal = false, realTank = false;
        Player* tank = nullptr;
        Player* other = nullptr;
        Player* healer = nullptr;
        auto lower = [](Player*& best, Player* member) { if (!best || member->GetGUID() < best->GetGUID()) best = member; };
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->GetSession())
                continue;
            if (IsReal(member))
            {
                hasReal = true;
                realTank = realTank || (group->GetLfgRoles(member->GetGUID()) & lfg::PLAYER_ROLE_TANK);
            }
            else if (member->IsInWorld() && member->GetMap() == map && !passive(member))
                lower(PlayerBotSpec::IsTank(member, true) ? tank : PlayerBotSpec::IsHeal(member, true) ? healer : other, member);
        }
        if (hasReal && !realTank)
            lead = tank ? tank : other ? other : healer;   // a healer that leads stops healing
    }
    if (!lead || passive(bot))
    {
        // a lead that the player made passive goes on where it was once it may fight again: its state stays, its clocks stand still
        bool const paused = passive(bot) && t.lfgLeadInstance && t.lfgLeadInstance == bot->GetInstanceId();
        if (paused)
            HoldDungeonClocks(bot, t, now);
        if (t.lfgMaster)   // out of the dungeon, the player took the lead, or the player made the bot passive
        {
            t.lfgMaster = false;
            if (!paused)
                t.lfgLeadInstance = 0;
            if (group)   // without a group the playerbots module resets the strategies itself
                botAI->ChangeStrategy("+follow", BOT_STATE_NON_COMBAT);
        }
        return false;
    }

    // The player stays the master (the playerbots module puts that back every tick), but the bot does not walk after the player.
    t.lfgMaster = true;
    if (botAI->HasStrategy("follow", BOT_STATE_NON_COMBAT))
        botAI->ChangeStrategy("-follow", BOT_STATE_NON_COMBAT);
    if (t.state != BotLifeState::IDLE)
        SetState(bot, t, BotLifeState::IDLE, now, 0);

    if (!bot->IsAlive())
    {
        if (!t.deadSince)
            t.deadSince = now;
        Player* safe = nullptr;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member != bot && member->IsInWorld() && member->GetMap() == map)
                {
                    if (member->IsInCombat())
                        return true;
                    if (member->IsAlive() && !safe)
                        safe = member;
                }
        if (safe && now - t.deadSince > LFG_REVIVE_MS)
        {
            ReviveBot(bot, 0.5f);
            bot->NearTeleportTo(safe->GetPositionX(), safe->GetPositionY(), safe->GetPositionZ(), safe->GetOrientation());
            t.deadSince = 0;
            Count(BLC_GHOST_REVIVE);
        }
        return true;
    }
    t.deadSince = 0;

    // "stay": the bot stands where it is until "follow", the lead as well; the engine has the update. The order puts "stay" in both
    // strategy sets. When the player releases the spirit it only comes in the one outside combat, and then the group goes on as before.
    if (botAI->HasStrategy("stay", BOT_STATE_NON_COMBAT) && botAI->HasStrategy("stay", BOT_STATE_COMBAT))
    {
        if (lead == bot)
        {
            if (t.lfgLeadInstance == bot->GetInstanceId())
                HoldDungeonClocks(bot, t, now);
        }
        // a healer still brings a dead player back: it walks there and casts, then the engine walks it back to where it was told to
        // stay. During the cast the engine has to wait, that walk would break it off. A fight nearby comes first
        else if (GroupFightsNear(bot, group))
            t.rezWalk = false;
        else if (HealerResurrectsPlayer(bot, t, group, now)
            || (!bot->IsInCombat() && bot->HasUnitState(UNIT_STATE_CASTING) && PlayerBotSpec::IsHeal(bot, true) && DeadRealMember(group, bot)))
            steered = true;
        return true;
    }

    if (lead != bot)
    {
        t.lfgLeadInstance = 0;
        if (HealerResurrectsPlayer(bot, t, group, now) || PartyFollowerUpdate(botAI, t, now))
        {
            steered = true;
            return true;
        }
        Player* fighting = nullptr;
        for (GroupReference* ref = group->GetFirstMember(); ref && !fighting; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member->IsInWorld() && member->GetMap() == map && member->IsInCombat())
                    fighting = member;
        // measurement only: in the Black Morass damage dealers stood still hundreds of yards from the tank. Once per 30 s:
        // where such a bot is, whether it is held by a fight of the group, and what its movement does
        if (map->GetId() == 269 && !bot->IsInCombat() && !bot->isMoving() && bot->GetExactDist(lead) > 60.0f
            && (!t.lfgFarLogAt || now - t.lfgFarLogAt >= 30000))
        {
            t.lfgFarLogAt = now;
            PathGenerator path(bot);
            path.CalculatePath(lead->GetPositionX(), lead->GetPositionY(), lead->GetPositionZ(), false);
            BL_LOG_INFO("playerbots", "BotLife {}: map {} stands still at {:.0f} {:.0f} {:.0f}, {:.0f} yd from the lead {}: held by the fight of {} ({:.0f} yd), "
                "motion {}, last order {} s ago, path type 0x{:x} with {} points", bot->GetName(), map->GetId(), bot->GetPositionX(), bot->GetPositionY(),
                bot->GetPositionZ(), bot->GetExactDist(lead), lead->GetName(), fighting ? fighting->GetName() : std::string("nobody"),
                fighting ? bot->GetExactDist(fighting) : 0.0f, uint32(bot->GetMotionMaster()->GetCurrentMovementGeneratorType()),
                t.lastMoveOrder ? (now - t.lastMoveOrder) / 1000 : 0, uint32(path.GetPathType()), uint32(path.GetPath().size()));
        }
        if (fighting)
            return true;   // the engine fights
        if (lead->IsAlive() && !bot->HasUnitState(UNIT_STATE_CASTING) && bot->GetExactDist(lead) > 10.0f)
        {
            if (!bot->isMoving() || now - t.lastMoveOrder > 5000)
            {
                bot->GetMotionMaster()->MoveFollow(lead, 5.0f, float(M_PI) + frand(-0.8f, 0.8f));
                t.lastMoveOrder = now;
            }
            steered = true;
        }
        return true;
    }

    if (t.lfgLeadInstance != bot->GetInstanceId())
    {
        uint32 const dungeonId = sLFGMgr->GetDungeon(group->GetGUID());
        t.lfgLeadInstance = bot->GetInstanceId();
        t.lfgLeadSince = now;
        t.lfgArrivalDone = false;
        t.realWaitSince = 0;
        t.realWaitGaveUp = false;
        t.realWaitRounds = 0;
        t.rezWaitSince = 0;
        t.dungeonTarget = 0;
        t.dungeonTargetSince = 0;
        t.dungeonEngageSince = 0;
        t.dungeonSkip.clear();
        t.dungeonDone = false;
        t.dungeonKills = 0;
        t.dungeonBosses = 0;
        t.ResetDungeonExtras();
        t.dungeonLfgId = dungeonId;
        BotLifeSetLfgGroupWing(group, dungeonId);   // keep to the wing of this dungeon
        Count(BLC_LFG_LEAD);
        BL_LOG_INFO("playerbots", "BotLife {}: leads the dungeon finder group in map {} (dungeon {}, {})", bot->GetName(), bot->GetMapId(),
            dungeonId, PlayerBotSpec::IsTank(bot, true) ? "tank" : "no tank here");
    }

    // a dead player is waited for as long as a healer can still resurrect (3 minutes at most)
    if (!bot->IsInCombat() && DeadRealMember(group, bot))
    {
        bool healerAlive = false;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                healerAlive = healerAlive || (member != bot && !IsReal(member) && member->IsAlive() && member->FindMap() == map
                    && PlayerBotSpec::IsHeal(member, true));
        if (!t.rezWaitSince)
            t.rezWaitSince = now;
        if (healerAlive && now - t.rezWaitSince < 3 * MINUTE * IN_MILLISECONDS)
        {
            if (t.dungeonTargetSince)
                t.dungeonTargetSince = now;   // no progress is expected meanwhile
            if (bot->isMoving())
                bot->StopMoving();
            return true;
        }
    }
    else
        t.rezWaitSince = 0;
    steered = DungeonLeaderUpdate(botAI, t, now);
    return true;
}
