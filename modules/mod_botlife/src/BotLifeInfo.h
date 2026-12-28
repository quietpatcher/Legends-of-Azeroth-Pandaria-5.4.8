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
 * BotLife: per-bot state for traveling, questing, looting, resting and social behaviour
 * of random bots. See BotLife.h for the manager.
 */

#ifndef _BOTLIFE_INFO_H
#define _BOTLIFE_INFO_H

#include <array>
#include <memory>
#include <utility>
#include "Define.h"
#include "ObjectGuid.h"

#include <deque>
#include <map>
#include <set>
#include <unordered_map>
#include <vector>

enum class BotLifeState : uint8
{
    IDLE = 0,
    GO_GRIND,        // traveling to a grind spot
    AT_GRIND,        // grinding around a spot (engine does the fighting)
    GO_QUESTGIVER,   // traveling to a quest giver
    DO_QUEST,        // working on quest objectives
    GO_TURNIN,       // traveling to the quest ender
    REST,            // short break (sitting)
    TOWN,            // visiting a city: vendors, trainers, bank, auction house
    DIG              // archaeology - riding to / working at a dig site of the bot
};

struct BotLifePoint
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct BotLifeInfo
{
    uint32 escortStillSince = 0;     // escort quest: the giver stands still and offers it again since then
    uint32 escortStillSeen = 0;      // last time that was seen (a gap starts the wait anew)
    BotLifeState state = BotLifeState::IDLE;
    uint32 stateSince = 0;
    uint32 stateUntil = 0;           // 0 = no timeout
    uint32 nextThink = 0;
    uint32 lastCombat = 0;
    uint32 targetWaitSince = 0;      // since when a grind target keeps us from traveling
    uint32 ignoreTargetsUntil = 0;
    uint32 travelBlockedSince = 0;   // first hold of this run of holds (a respawning pack never ends a fight)
    uint32 travelBlockedLast = 0;    // last time a grind target held the walk
    uint32 travelBlockedMap = 0;     // where that run began: the log line of the cap says how far the bot came meanwhile
    float travelBlockedX = 0.0f;
    float travelBlockedY = 0.0f;
    uint32 travelCapAt = 0;          // the 45 second cap went off then and its 90 seconds are not reported yet (0 = none)
    uint32 travelCapMap = 0;
    float travelCapX = 0.0f;
    float travelCapY = 0.0f;

    // travel
    bool hasDest = false;
    uint32 destMap = 0;
    float destX = 0.0f;
    float destY = 0.0f;
    float destZ = 0.0f;
    float arriveDist = 8.0f;
    std::vector<BotLifePoint> path;
    uint32 pathIdx = 0;
    uint32 lastMoveOrder = 0;
    std::shared_ptr<class BotLifeMover> mover;   // MoveFarTo of the playerbots engine (BotLifeMover.cpp)
    class PlayerbotAI* moverAI = nullptr;
    uint32 lastProgressCheck = 0;
    float lastDist = 0.0f;
    uint8 stuck = 0;
    float bestDist = 0.0f;           // shortest distance to the destination reached so far
    uint32 bestDistAt = 0;           // when that was
    uint32 graveyardRevive = 0;      // ms time from which the dead bot revives at the graveyard instead of its corpse
    ObjectGuid fightVictim;          // victim of the running fight, its health and ours, since when
    float fightVictimHp = 0.0f;
    float fightBotHp = 0.0f;
    uint32 fightSince = 0;
    uint32 fightSeen = 0;            // last time the open-world check saw this bot with a victim
    // the creature of the last fight dropped as fruitless, until when it is remembered (ms), what the bot did about it
    // since (0 nothing yet, 1 walking out of its reach, 2 walked away once), the point it walks to and the deadline (ms)
    // of the running stage
    ObjectGuid droppedFoe;
    uint32 droppedFoeUntil = 0;
    uint8 droppedFoeStage = 0;
    uint32 droppedFoeDeadline = 0;

    // pending cross-thread actions. World-thread formation code must NOT mutate another bot directly
    // (TeleportTo/CombatStop/Reset interrupt spells + touch combat state while the bot runs on its own map thread ->
    // spell-target-list corruption -> Spell::~Spell _M_clear hang / jemalloc free crash). The world thread queues here;
    // the bot performs them on its OWN map thread from RunPendingActions (combat-stop, reset, then teleport).
    bool teleQueued = false;
    uint8 teleRetries = 0;   // (teleportretry) ticks a queued teleport waited for a running one
    bool resetQueued = false;
    bool combatStopQueued = false;
    uint32 teleMap = 0;
    float teleX = 0.0f, teleY = 0.0f, teleZ = 0.0f, teleO = 0.0f;

    // quests
    uint32 questId = 0;              // quest for DO_QUEST / GO_TURNIN
    uint32 npcEntry = 0;             // quest giver / ender entry
    bool npcIsGo = false;            // npcEntry is a game object
    uint32 questProgressValue = 0;
    uint32 questProgressTime = 0;
    uint32 questRetarget = 0;        // how often the objective destination was re-picked
    uint32 npcChase = 0;             // times the bot walked after a giver / ender on a path
    uint32 questBandBot = 0;   // took quests in the level band: finishes them after the level-up out of it
    uint32 nextStat = 0;
    uint32 nextDuelSpotHold = 0;     // next time the bot is kept off the duel spots of the playerbots engine
    // debug trace of a quest state (BotLife.Debug): a line every 10 seconds
    uint32 traceAt = 0;
    uint32 traceSteered = 0;         // ticks BotLife steered, ticks left to the engine, minimal ticks (inactive bot)
    uint32 traceEngine = 0;
    uint32 traceMinimal = 0;
    float traceX = 0.0f, traceY = 0.0f;
    uint32 questIdleSince = 0;       // nothing to fight or open at the quest spot since then
    std::unordered_map<uint32, uint32> questStarted;   // questId -> ms accepted
    std::unordered_map<uint32, uint32> avoidNpc;       // creature entry -> ms until retry (as a quest giver)
    std::unordered_map<uint32, uint32> avoidEnder;     // creature entry -> ms until retry (as a quest ender)
    bool questPoint = false;         // the objective destination is a point to stand on (area trigger), not an area
    uint32 interactUntil = 0;        // talking to / using something on a quest NPC until then
    uint32 nextInteractSearch = 0;
    uint32 nextVendorSearch = 0;     // a quest item to buy
    uint32 nextUseSearch = 0;        // the item of the quest to use
    uint32 nextQuestSpell = 0;       // next try of the spell a practice target wants
    std::unordered_map<ObjectGuid, uint32> interacted;   // quest NPC -> ms until it is tried again
    std::set<uint32> skipQuests;
    ObjectGuid questTarget;          // quest creature this bot goes for
    uint32 questTargetSince = 0;
    uint32 nextQuestTargetSearch = 0;
    std::unordered_map<ObjectGuid, uint32> badQuestTargets;   // could not be engaged: ms until retry
    ObjectGuid useGo;                // chest/object to open for an item objective
    uint32 nextGoSearch = 0;
    std::unordered_map<ObjectGuid, uint32> usedGos;   // object -> ms until it may be used again

    // loot
    std::deque<ObjectGuid> lootQueue;
    ObjectGuid lootTarget;
    uint32 lootSince = 0;

    // death
    uint32 deadSince = 0;
    uint32 vehicleCastAt = 0;
    uint32 vehicleVisitIdx = 0;      // which visit creature is next
    uint32 vehicleArriveAt = 0;      // (vehiclevisit) when the vehicle reached it
    uint32 vehicleMoveAt = 0;        // the last move order for a vehicle the bot steers
    std::string scenarioNote;      // last scenario lead note (log throttling)   // last vehicle ability cast (vehicle quests)
    uint32 nextPotion = 0;
    uint32 nextSelfHeal = 0;
    std::unordered_map<uint32, std::pair<uint32, uint32>> deathsBy;   // creature entry -> (count, last ms)
    std::unordered_map<uint32, uint32> avoidCreature;                 // creature entry -> ms until it is left alone

    // battlegrounds

    // area triggers (the client sends these; bots have no client)
    uint32 nextTriggerCheck = 0;
    std::vector<uint32> insideTriggers;

    // riding
    uint32 nextRidingCheck = 0;
    bool wantMount = false;          // set by Travel() during this update
    uint32 lastWantMount = 0;

    // ferry (BotLife.Ferry): a boat or zeppelin instead of the teleport to another continent
    uint8 ferryPhase = 0;            // 0 none, 1 walks to the dock, 2 waits for the transport, 3 rides
    uint32 ferryGuid = 0;            // spawn guid of the transport (transports table)
    uint32 ferrySince = 0;           // ms the current phase began
    uint32 ferryNextAllowed = 0;     // ms, no new trip before this (after a failure)
    uint32 ferryDockMap = 0;
    float ferryDockX = 0.0f, ferryDockY = 0.0f, ferryDockZ = 0.0f;
    uint32 ferryDestMap = 0;         // the parked relocation
    float ferryDestX = 0.0f, ferryDestY = 0.0f, ferryDestZ = 0.0f;

    // flight paths: a far destination on the same continent is reached by a flight master, as a player does.
    // The real destination is parked in taxiDest* while the bot walks to the flight master; the core flies the bot.
    uint8 taxiPhase = 0;             // 0 none, 1 on the way to the flight master, 2 in the air
    uint32 taxiFrom = 0;             // taxi node of the flight master the bot boards at
    uint32 taxiTo = 0;               // taxi node near the destination (last of taxiNodes)
    std::vector<uint32> taxiNodes;   // the node list a client sends with CMSG_ACTIVATE_TAXI_EXPRESS
    uint32 taxiCost = 0;             // copper, all legs
    uint32 taxiSince = 0;            // ms the current phase began
    uint32 taxiLegSince = 0;         // ms the current leg of the flight began
    uint32 taxiLegFrom = 0;          // taxi node that leg began at
    uint32 taxiNextCheck = 0;        // ms, the flight option is not evaluated before this
    uint32 taxiLandedAt = 0;         // ms of the last landing (cooldown)
    uint32 taxiDestMap = 0;
    float taxiDestX = 0.0f, taxiDestY = 0.0f, taxiDestZ = 0.0f, taxiArriveDist = 0.0f;
    float taxiWalkDist = 0.0f;       // yards on foot the flight replaces
    bool taxiForced = false;         // ".botlife taxi go": no rate limit, no cooldown

    // rest / regen
    bool resting = false;
    uint32 lastRegen = 0;

    // bags
    uint32 nextBagCheck = 0;

    // social
    uint32 nextSocial = 0;

    // level / zone fit
    uint32 nextZoneCheck = 0;

    // town visits
    uint32 nextTownVisit = 0;
    bool repairTrip = false;         // on its way to a repair vendor (travels as to a grind spot)
    uint32 repairVendor = 0;         // the vendor (creature entry) of that walk
    uint32 townWaitUntil = 0;
    bool townBusinessDone = false;
    uint8 repairStage = 0;      // 0 not tried at this spot, 1 tried here, 2 walking to an armorer, 3 done
    // guild banker (walks guild vault - auctioneer - mailbox in the faction capital)
    bool banker = false;
    uint32 nextBankerCheck = 0;
    uint8 bankerStep = 0;
    bool bankerDestSet = false;
    uint32 bankerWaitUntil = 0;
    uint32 bankerNextTeleport = 0;
    bool lfgMaster = false;            // in a dungeon finder group a bot leads: it does not walk after the player
    bool lfgHold = false;              // queued for a player and the queue is complete: stand still (set by the world thread)
    bool lfgAsked = false;             // has a dungeon finder proposal: the engine answers it (set by the world thread)
    uint32 lfgTestAt = 0;              // dungeon finder test - when the lead opens the event (0: done / not yet in)
    uint32 lfgLeadInstance = 0;        // instance this bot leads a group with a real player through
    std::set<uint32> gossipUsed;       // event NPCs (spawn ids) this run already talked to
    std::set<uint32> areaTriggersFired;   // scripted area triggers this run already set off
    uint32 areaTriggerCheck = 0;          // next check (ms, game time)
    uint32 purifyCheck = 0;               // next look for immortal Hatred adds
    uint32 purifyInstance = 0;            // instance id the counters below belong to (reset on a new run)
    std::map<uint32, std::pair<uint32, uint32>> purifyTries; // defender spawn id -> (attempts this run, next attempt allowed at, game ms)
    std::set<uint32> eventFarVisited;  // far event NPCs the leader already walked up to this run
    ObjectGuid escortNpc;              // event NPC we started and now stay with (escort)
    uint32 escortUntil = 0;
    uint32 altarBossAt = 0;            // last click on an altar that summons a boss (ms, game time), 0: not waiting
    uint32 altarBossClicks = 0;        // clicks of this visit
    uint32 altarBossVisits = 0;        // visits this run, more than one after a wipe
    uint32 altarBossKey = 0;           // the altar in gossipUsed
    uint32 doorNpcCheck = 0;           // next look for a path to an NPC that opens a door
    uint32 nextGossipTry = 0;
    uint32 gossipApproachKey = 0;      // the event NPC / object the bot walks up to, since when
    uint32 gossipApproachSince = 0;
    uint32 gossipApproachTick = 0;     // last tick of that approach
    std::map<uint32, uint32> gossipEmpty;   // event NPCs with nothing to say yet -> bosses down then
    uint32 nextGearCheck = 0;          // next EquipBagUpgrades
    ObjectGuid invitedBy;              // the player whose group invitation waits for an answer
    uint32 invitedUntil = 0;           // ms: until then the engine gets the updates to answer it
    // BotLifeMgr::MaintenanceTick runs for every random bot (also a minimal one) once a minute;
    // gearBandChecked is the level band (level / 10) whose gear check (EnsureGear) completed, 255 = never
    uint32 nextMaintenance = 0;
    std::deque<uint32> recentDeaths;   // death streak detection (msTime of the last deaths)
    bool relocateAfterDeaths = false;
    // die loop: the place of the last death streak; a relocation keeps away from it until dieLoopUntil (ms)
    uint32 dieLoopMap = 0;
    float dieLoopX = 0.0f;
    float dieLoopY = 0.0f;
    uint32 dieLoopUntil = 0;
    // cost watchdog: moving average of the microseconds this bot costs per map tick, since when it is over the
    // threshold, the escalation stage (0 none, 1 pulled out, 2 logout scheduled) and an order to leave the place at once
    uint32 nextWeaponTry = 0;          // empty main hand: next search for a weapon (ms)
    uint32 nextToolTry = 0;            // profession tool: no room in the bags, next try (ms)
    ObjectGuid gatherTarget;           // node or corpse being gathered
    uint32 gatherSpell = 0;
    uint32 gatherSince = 0;
    uint32 gatherCasts = 0;
    uint32 nextGatherSearch = 0;
    uint32 craftsLeft = 0;             // crafts still to do this town visit
    bool craftSupplied = false;        // the guild bank was asked for reagents this visit
    bool forgeVisited = false;         // looked for the town's anvil / forge this visit
    uint32 craftSupplyAt = 0;          // not before this (the bank / auction business runs first)
    uint32 craftSpell = 0;             // craft cast in progress
    uint32 nextCraft = 0;
    std::set<uint32> craftFailed;      // recipes that failed this visit (focus, tools, bag space)
    bool refined = false;              // herbs milled / ore prospected / gear disenchanted this visit
    bool fireMade = false;             // a cooking fire was lit this visit
    // fishing
    uint32 nextFishCheck = 0;
    uint32 nextFishSession = 0;
    uint32 fishCastsLeft = 0;
    uint32 fishNextCast = 0;
    float fishAngle = 0.0f, fishX = 0.0f, fishY = 0.0f;
    ObjectGuid fishBobber;
    // archaeology
    uint32 nextDig = 0;
    uint32 digCastAt = 0;              // a survey was cast then
    uint32 digFinds = 0;               // finds of this trip
    uint32 digMisses = 0;              // surveys in a row that dug nothing up
    // stuck detection that tells a detour from a standstill
    float lastPosX = 0.0f, lastPosY = 0.0f;
    uint8 detour = 0;
    float wpX = 0.0f, wpY = 0.0f;       // the waypoint of the last travel order
    uint32 lastTownEnd = 0;            // end of the last town visit (full bags do not start the next one at once)
    uint32 townMap = 0;
    float townX = 0.0f, townY = 0.0f, townZ = 0.0f, townO = 0.0f;   // where the bot came from

    // when the current duel (request) was first seen, and the next try to challenge another bot

    // party (set by BotLifeMgr on the world thread): 0 = none, see BotLifePartyType
    uint8 party = 0;
    uint32 partyShareAt = 0;           // world party: next look at the quests of the leader (ms)
    uint32 partyPauseUntil = 0;        // no new world party before this (ms)
    uint32 questsRewarded = 0;         // quests handed in since login, the gain of a party is measured with it
    uint32 partyWaitSince = 0;
    uint32 realWaitSince = 0;        // lead bot of a dungeon finder group waits for the real player since (0 = not waiting)
    bool realWaitGaveUp = false;     // the 5 minute time-out ran out; reset once the player is within reach again
    uint8 realWaitRounds = 0;        // how often the wait was taken up again after a time-out (then 90 s per round)
    float realGaveX = 0.0f, realGaveY = 0.0f, realGaveZ = 0.0f;   // where the lead stood when it gave up waiting
    bool realWalkBack = false;       // the lead walks back to a real player > 40 yd behind (until 15 yd)
    uint32 realWalkAt = 0;           // last MovePoint towards him
    uint32 realWaitLogAt = 0;        // last 'holds for the real player' log line (30 s)
    ObjectGuid realPathGuid;         // cache of the path distance lead -> real player
    uint32 realPathAt = 0;
    float realPathDist = 0.0f;
    uint32 cutOffCheckAt = 0;        // next check for a lead that has no way on foot to the real player
    uint32 cutOffSince = 0;
    uint32 realGaveBosses = 0;       // dungeonBosses at that moment
    uint32 lfgLeadSince = 0;         // when this bot became lead of a dungeon finder group with a real player (arrival)
    bool lfgArrivalDone = false;     // the real player was within 30 yd once, or the arrival wait (5 min) ran out
    ObjectGuid lfgCutGuid;           // cache of "real player cut off from the lead" (gate / no path / > 40 yd of path)
    uint32 lfgCutAt = 0;
    bool lfgCut = false;

    // dungeon / raid crawl (party leader)
    uint32 dungeonTarget = 0;        // creature spawn id
    uint32 dungeonTargetSince = 0;
    uint32 dungeonTargetActive = 0;  // ms spent on the current target while not waiting for the group
    uint32 dungeonLastTick = 0;
    uint32 dungeonEngageSince = 0;
    uint32 dungeonPausedAt = 0;      // last update in which the player kept the lead from going on ("stay", passive)
    std::set<uint32> dungeonSkip;
    std::set<uint32> dungeonNoPathSkip;   // (nopath) the ids in dungeonSkip that were skipped as "no path" only: given back after a wipe
    bool dungeonDone = false;
    uint32 dungeonKills = 0;
    // these sat in function-static tables that every map thread wrote to without a lock
    uint32 leadFightTick = 0;                      // last update of this leader in combat: the timers of an older fight are void
    std::pair<uint32, uint32> leadCombat{0, 0};   // dungeon leader in combat without a victim: (kills seen, since)
    std::pair<uint32, uint32> noKill{0, 0};       // dungeon leader fighting without a kill: (kills seen, since)
    uint32 rezWaitSince = 0;                       // the lead waits for a dead real player to be resurrected
    uint32 nextRezOrder = 0;                       // next walk/cast order of a healer to a dead real player
    uint8 rezFails = 0;                            // casts in a row that did not start
    bool rezWalk = false;                          // the healer is on its way to him: its ticks stay with the walk
    uint32 doorBlockedSince = 0;                   // every target of the lead lies behind a closed door
    // the open door the lead walks to first because the path to doorDetourTX/TY runs through a held door
    uint32 doorDetourSpawn = 0;                    // spawn id of that open door, 0 = none
    float doorDetourX = 0.0f, doorDetourY = 0.0f, doorDetourZ = 0.0f;
    uint32 doorDetourSince = 0;                    // start of the walk to it
    float doorCheckX = 0.0f, doorCheckY = 0.0f;   // where the lead last looked for a held door on the route to its target
    float doorDetourTX = 0.0f, doorDetourTY = 0.0f; // the destination the detour is for
    uint32 doorDetourInstance = 0;                 // instance id the detour state belongs to
    uint32 doorDetourSearchAt = 0;                 // last search (also one that found nothing)
    std::set<uint32> doorDetourTried;              // open doors already walked to for this destination
    ObjectGuid stuckAttacker;                      // (stuckattacker) attacker of a member the group could not reach: all bots go for it
    uint32 stuckAttackerUntil = 0;
    uint32 nextWalkBring = 0;                      // walker: the next try to bring it to a quest giver of its zones
    uint32 zjDiagNext = 0;                         // diagnostics of the Zar'jira fight: the next log line
    uint32 dungeonBosses = 0;
    uint32 dungeonWingArea = 0;      // set every leader tick from the group: 0 = no area wing
    uint32 dungeonWingList = 0;      // dungeon finder id of a wing from a boss list, 0 = none

    // kill-gate mobs, targets that are not in the spawn list, sealed bosses
    bool dungeonGateTarget = false;          // dungeonTarget is a kill-gate mob
    std::set<uint32> dungeonGateSkip;
    ObjectGuid dungeonDynTarget;             // summoned by an encounter / opened up during the run
    uint32 dungeonDynActive = 0;             // ms spent on it
    std::set<ObjectGuid> dungeonDynSkip;
    uint32 dungeonSealedTarget = 0;          // spawn id of the sealed boss the leader walks up to
    uint32 dungeonSealedActive = 0;
    float dungeonSealedRefDist = 0.0f;       // distance to the sealed boss at the last progress / jump (res after a wipe)
    uint32 dungeonSealedWait = 0;            // stands next to it until then
    std::set<uint32> dungeonSealedVisited;
    uint32 dungeonSealedBosses = 0;          // bosses down at the last visits
    int32 dungeonStateBase = -1;             // encounters the instance already had done when the run began
    std::map<uint32, uint32> dungeonDynPicks;   // unlisted targets taken per creature entry (endless summons)
    std::map<std::string, uint32> dungeonSkipWhy;   // skipped targets per reason

    // (nopath) a wipe gives the targets back that were only skipped as "no path" (other reasons stay)
    void ClearNoPathSkips()
    {
        for (uint32 id : dungeonNoPathSkip)
            dungeonSkip.erase(id);
        dungeonNoPathSkip.clear();
    }

    // dungeon leader: progress, off-mesh recovery, held doors, the last boss kill
    uint32 ubrsRendWaitUntil = 0;           // deadline of the hold in the UBRS arena, 0 = none
    uint32 leverBackDoor = 0;        // closed lever door that cuts the real player off; the lead walks to its lever
    uint32 leverBackInstance = 0;
    uint32 leverBackCheckAt = 0;
    float dungeonTargetBest = 0.0f;  // closest the lead has been to it
    uint32 evadeWaitSince = 0;           // the run end waits for an evading boss since
    uint32 meshCheckAt = 0;
    uint32 meshInstance = 0;              // instance of meshX/Y/Z, 0 = nothing recorded
    float meshX = 0.0f, meshY = 0.0f, meshZ = 0.0f;   // where the lead last stood on the navmesh
    uint32 offMeshSince = 0;
    bool meshWalked = false;              // the walk back was tried, the next step is the teleport
    uint8 meshRecoveries = 0;             // set-backs of this run
    uint32 meshTarget = 0;                // dungeon target at the last set-back
    uint8 cutOffRescues = 0;              // times this run the lead was brought to the real player from a cut off place
    uint32 shoreInstance = 0;             // instance of shoreX/Y/Z, 0 = nothing recorded
    float shoreX = 0.0f, shoreY = 0.0f, shoreZ = 0.0f;   // where the lead last stood with a way on foot to the rest of the dungeon
    uint32 shoreCheckAt = 0;
    uint32 noWaySince = 0;                // the walk to the destination has had no first step since
    uint32 noWayAt = 0;                   // and last had none at
    float stuckX = 0.0f, stuckY = 0.0f;   // where the lead gave up its last targets as unreachable, and how many in a row there
    uint8 stuckSkips = 0;
    std::unordered_set<uint32> bossLater; // bosses out of reach with the hops used up: put off once, the trash on the way goes first
    uint32 altarRoundAt = 0;              // the last extra round for an altar that was not used
    uint32 shelterSince = 0, shelterTick = 0, shelterTrips = 0;   // the lead's walks off shelled ground
    uint32 bossObjectTick = 0;            // the lead stood next to an object of the last boss
    uint32 shelledDeaths = 0;             // deaths of the party on shelled ground in this run
    uint8 shoreReturns = 0;               // times this run the party was brought back to that point
    uint32 shoreTarget = 0;               // dungeon target at the last of them
    uint8 meshRescues = 0;                // times this run the lead was brought to the group or the entrance instead
    uint32 noPathLogAt = 0;               // last log line of a destination without a path
    std::set<uint32> dungeonBossRetried;  // skipped bosses that were given their second try before the run ends
    uint32 dungeonBossSeen = 0;      // dungeonBosses at dungeonBossSince
    uint32 dungeonBossSince = 0;     // time of the last boss kill
    uint32 dungeonBossKills = 0;     // dungeonKills at dungeonBossSince
    uint32 dungeonLfgId = 0;         // dungeon finder id of a bot party run, 0 = unknown
    std::unordered_map<ObjectGuid, uint32> tombFarSince;
    uint32 tombCheckAt = 0;
    uint32 tombWaitLogAt = 0;
    uint32 tombHoldTick = 0;       // the lead waits in the tomb for the next of the seven
    uint32 tombHoldSince = 0;
    uint32 lfgFarLogAt = 0;        // last log line of a finder bot that stands still far from its lead
    uint32 bfTickAt = 0;           // the lead is on its way to the lever of Broggok
    uint32 bfSince = 0;
    uint32 lyceumProgressAt = 0;   // last torch looted or brazier lit
    uint32 lyceumTickAt = 0;
    uint32 barProgressAt = 0;      // last round of ale handed to Private Rocknot
    uint32 barTickAt = 0;
    uint32 gizrulInstance = 0;     // the instance in which Halycon died, and when the lead saw it
    uint32 gizrulSince = 0;

    // A boss that an event brings out again after a failed attempt (Chrono Lord Deja and Temporus in The Black Morass) counts once per
    // run. A spawned boss goes by its spawn, so two spawns of one entry are still two; a summoned one has no spawn and goes by its entry.
    std::array<uint32, 32> dungeonBossKeys{};
    uint32 dungeonBossKeyCount = 0;

    void CountBossKill(uint32 entry, uint32 spawnId)
    {
        uint32 const key = spawnId ? spawnId | 0x80000000u : entry;
        for (uint32 i = 0; i < dungeonBossKeyCount; ++i)
            if (dungeonBossKeys[i] == key)
                return;
        if (dungeonBossKeyCount < dungeonBossKeys.size())
            dungeonBossKeys[dungeonBossKeyCount++] = key;
        ++dungeonBosses;
    }

    void ResetDungeonExtras()
    {
        dungeonBossKeyCount = 0;
        dungeonGateTarget = false;
        dungeonGateSkip.clear();
        dungeonDynTarget.Clear();
        dungeonDynActive = 0;
        dungeonDynSkip.clear();
        dungeonSealedTarget = 0;
        dungeonSealedActive = 0;
        dungeonSealedRefDist = 0.0f;
        dungeonSealedWait = 0;
        dungeonSealedVisited.clear();
        dungeonSealedBosses = 0;
        dungeonStateBase = -1;
        dungeonBossSeen = 0;
        dungeonBossSince = 0;
        dungeonBossKills = 0;
        dungeonLfgId = 0;
        dungeonDynPicks.clear();
        // the event NPCs of the last run (the spawn ids are the same in every instance)
        dungeonSkipWhy.clear();
        dungeonNoPathSkip.clear();
        meshCheckAt = 0;
        meshInstance = 0;
        offMeshSince = 0;
        meshWalked = false;
        meshRecoveries = 0;
        meshTarget = 0;
        meshRescues = 0;
        shoreInstance = 0;
        shoreCheckAt = 0;
        noWaySince = 0;
        noWayAt = 0;
        stuckSkips = 0;
        bossLater.clear();
        altarRoundAt = 0;
        shelterSince = 0;
        shelterTick = 0;
        shelterTrips = 0;
        bossObjectTick = 0;
        shelledDeaths = 0;
        shoreReturns = 0;
        shoreTarget = 0;
        cutOffCheckAt = 0;
        cutOffSince = 0;
        cutOffRescues = 0;
        dungeonBossRetried.clear();
        gossipUsed.clear();
        areaTriggersFired.clear();
        ubrsRendWaitUntil = 0;
        gossipEmpty.clear();
        gossipApproachKey = 0;
        gossipApproachSince = 0;
        gossipApproachTick = 0;
        eventFarVisited.clear();
        nextGossipTry = 0;
        doorNpcCheck = 0;
        altarBossAt = 0;
        altarBossClicks = 0;
        altarBossVisits = 0;
        altarBossKey = 0;
        escortNpc.Clear();
        escortUntil = 0;
    }
};

#endif
