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
 * BotLife: walking to a destination, mounting, and the queued teleport.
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
    constexpr float MAX_TRAVEL_DIST = 3000.0f;
}

namespace
{
    uint32 BotMountSpell(Player* bot)
    {
        bool horde = bot->GetTeam() == HORDE;
        if (bot->GetLevel() >= 40)
            return horde ? 23250 : 23229;   // Swift Brown Wolf / Swift Brown Steed
        if (bot->GetLevel() >= 20)
            return horde ? 6654 : 458;      // Brown Wolf / Brown Horse
        return 0;
    }
}

void BotLifeMgr::QueueTeleport(Player* member, uint32 map, float x, float y, float z, float o)
{
    PlayerbotAI* ai = member ? GET_PLAYERBOT_AI(member) : nullptr;
    if (!ai)
        return;   // only random bots are relocated this way; real players are never touched cross-thread
    BotLifeInfo& mt = Info(member);
    mt.teleQueued = true;
    mt.teleMap = map;
    mt.teleX = x;
    mt.teleY = y;
    mt.teleZ = z;
    mt.teleO = o;
}

void BotLifeMgr::QueueReset(Player* member)
{
    PlayerbotAI* ai = member ? GET_PLAYERBOT_AI(member) : nullptr;
    if (ai)
        Info(member).resetQueued = true;
}

void BotLifeMgr::SetState(Player* bot, BotLifeInfo& t, BotLifeState state, uint32 now, uint32 duration)
{
    if (_debug && t.state != state)
        BL_LOG_INFO("playerbots", "BotLife {} ({}): state {} -> {} (quest {}, npc {})", bot->GetName(), uint32(bot->GetLevel()),
            uint32(t.state), uint32(state), t.questId, t.npcEntry);

    t.state = state;
    t.stateSince = now;
    t.stateUntil = duration ? now + duration : 0;
    t.path.clear();
    t.pathIdx = 0;
    t.stuck = 0;
    t.lastProgressCheck = 0;
    t.targetWaitSince = 0;
    if (t.taxiPhase == 1)   // a new state sets its own destination: the walk to the flight master is off
    {
        t.taxiPhase = 0;
        t.taxiNodes.clear();
        t.taxiForced = false;
    }
    if (state == BotLifeState::IDLE || state == BotLifeState::REST)
    {
        t.hasDest = false;
        t.questId = 0;
        t.npcEntry = 0;
        t.useGo.Clear();
    }
}

void BotLifeMgr::SetDest(BotLifeInfo& t, uint32 map, float x, float y, float z, float arriveDist)
{
    t.hasDest = true;
    t.destMap = map;
    t.destX = x;
    t.destY = y;
    t.destZ = z;
    t.arriveDist = arriveDist;
    t.path.clear();
    t.pathIdx = 0;
    t.stuck = 0;
    t.lastProgressCheck = 0;
}

bool BotLifeMgr::Arrived(Player* bot, BotLifeInfo const& t) const
{
    return t.hasDest && bot->GetMapId() == t.destMap && bot->GetExactDist2d(t.destX, t.destY) <= t.arriveDist
        && std::fabs(bot->GetPositionZ() - t.destZ) < 12.0f;
}

void BotLifeMgr::EnsureRiding(Player* bot)
{
    if (bot->GetLevel() >= 20 && !bot->HasSpell(33388))
        bot->LearnSpell(33388, false);      // Apprentice Riding
    if (bot->GetLevel() >= 40 && !bot->HasSpell(33391))
        bot->LearnSpell(33391, false);      // Journeyman Riding
    if (uint32 spell = BotMountSpell(bot))
        if (!bot->HasSpell(spell))
            bot->LearnSpell(spell, false);
}

bool BotLifeMgr::MountUp(Player* bot)
{
    uint32 spell = BotMountSpell(bot);
    if (!spell || bot->IsMounted() || bot->IsInCombat() || bot->IsInWater() || bot->GetVehicle() || bot->IsInFlight()
        || bot->HasUnitState(UNIT_STATE_CASTING) || !bot->HasSpell(spell))
        return false;
    if (bot->GetShapeshiftForm() != FORM_NONE)
        return false;
    Map* map = bot->GetMap();
    // (battlegrounds are instanceable too, and there everybody rides)
    if ((map->Instanceable() && !map->IsBattleground()) || !map->IsOutdoors(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ()))
        return false;
    bot->CastSpell(bot, spell, true);
    if (!bot->IsMounted())
        return false;
    Count(BLC_MOUNT);
    return true;
}

void BotLifeMgr::Dismount(Player* bot)
{
    if (bot->IsMounted())
        bot->RemoveAurasByType(SPELL_AURA_MOUNTED);
}

bool BotLifeMgr::RealPlayerNear(Player* bot, float dist) const
{
    Map::PlayerList const& players = bot->GetMap()->GetPlayers();
    for (Map::PlayerList::const_iterator itr = players.begin(); itr != players.end(); ++itr)
    {
        Player* p = itr->GetSource();
        if (!p || p == bot || !p->GetSession() || p->GetSession()->IsBot())
            continue;
        if (p->IsInWorld() && bot->GetExactDist(p) < dist)
            return true;
    }
    return false;
}

bool CalculateDungeonPath(PathGenerator& path, float x, float y, float z);   // BotLifeDungeon.cpp

void BotLifeMgr::BuildPath(Player* bot, BotLifeInfo& t)
{
    t.path.clear();
    t.pathIdx = 0;
    PathGenerator path(bot);
    path.CalculatePath(t.destX, t.destY, t.destZ, false);
    if (!(path.GetPathType() & (PATHFIND_NORMAL | PATHFIND_INCOMPLETE)))
        return;
    Movement::PointsArray const& points = path.GetPath();
    t.path.reserve(points.size());
    for (G3D::Vector3 const& p : points)
        t.path.push_back({ p.x, p.y, p.z });
}

bool BotLifeMgr::Travel(Player* bot, BotLifeInfo& t, uint32 now)
{
    // another map: only the travel graph of the playerbots engine (boat, zeppelin, flight path, portal) gets a bot there
    if (t.hasDest && _useMoveFarTo && bot->GetMapId() != t.destMap && !bot->IsInFlight())
    {
        if (bot->IsSitState())
            bot->SetStandState(UNIT_STAND_STATE_STAND);
        return MoveFar(bot, t, t.destMap, t.destX, t.destY, t.destZ) || bot->IsInFlight() || bot->GetTransport();
    }
    if (!t.hasDest || bot->GetMapId() != t.destMap)
    {
        t.hasDest = false;
        return false;
    }

    float d = bot->GetExactDist(t.destX, t.destY, t.destZ);
    if (Arrived(bot, t))
        return false;

    // Acherus floats above the Scarlet Enclave; its floors are joined by teleport pads and the ground by
    // gryphons and a portal - no walkable way, and the navmesh knows none. A bot takes the pad straight to where it goes.
    if (bot->GetMapId() == 609 && d > 30.0f && std::fabs(bot->GetPositionZ() - t.destZ) > 25.0f
        && (bot->GetPositionZ() > 300.0f || t.destZ > 300.0f) && !bot->IsInCombat())
    {
        Count(BLC_DK_PORTAL);
        t.path.clear();
        t.pathIdx = 0;
        t.lastProgressCheck = 0;
        bot->TeleportTo(609, t.destX, t.destY, t.destZ + 0.5f, bot->GetOrientation());
        return true;
    }

    if (d > MAX_TRAVEL_DIST * 1.5f)
    {
        t.hasDest = false;
        return false;
    }

    // flight paths: a long way on this continent - to the flight master instead when a flight pays off
    if (_taxi && !_useMoveFarTo && !t.taxiPhase && d >= _taxiMinDist && now >= t.taxiNextCheck)
    {
        t.taxiNextCheck = now + MINUTE * IN_MILLISECONDS;
        if (TaxiPlan(bot, t, now, d))
            d = bot->GetExactDist(t.destX, t.destY, t.destZ);
    }

    if (bot->IsSitState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);

    // longer trips on a mount
    if (d > 40.0f)
    {
        t.wantMount = true;
        if (d > 100.0f && !bot->IsMounted() && MountUp(bot))
            t.lastMoveOrder = 0;   // speed changed: new move order right away
    }

    // progress / stuck detection
    if (!t.lastProgressCheck)
    {
        t.lastProgressCheck = now;
        t.lastDist = d;
        t.lastPosX = bot->GetPositionX();
        t.lastPosY = bot->GetPositionY();
        t.detour = 0;
        t.bestDist = d;
        t.bestDistAt = now;
    }
    else if (now - t.lastProgressCheck >= 8000)
    {
        // with a real navmesh path the way round a mountain or a lake leads away from the destination
        // for a while. Not closer but still covering ground is a detour (two minutes of it at most); stuck is standing.
        float const moved = bot->GetExactDist2d(t.lastPosX, t.lastPosY);
        if (t.lastDist - d >= 3.0f)
        {
            t.stuck = 0;
            t.detour = 0;
        }
        else if (moved >= 15.0f && t.detour < 15)
            ++t.detour;
        else
            ++t.stuck;
        // pacing to and fro looks like progress every other step: only a new record counts
        if (d < t.bestDist - 3.0f)
        {
            t.bestDist = d;
            t.bestDistAt = now;
        }
        else if (now - t.bestDistAt >= 240000 && t.stuck < 6)
            t.stuck = 6;
        t.lastPosX = bot->GetPositionX();
        t.lastPosY = bot->GetPositionY();
        t.lastDist = d;
        t.lastProgressCheck = now;
        if (_taxi)
            TaxiLearnNearby(bot, 30.0f);   // a flight master passed on the way is a flight point known
        if (t.stuck >= 2)
        {
            t.path.clear();
            t.pathIdx = 0;
        }
        if (t.stuck >= 6)
        {
            // ~50 seconds without progress: give up this destination
            // almost at a quest area whose centre cannot be reached (cliff, water): work from here
            if (t.state == BotLifeState::DO_QUEST && d < 80.0f && !t.taxiPhase)
            {
                t.destX = bot->GetPositionX();
                t.destY = bot->GetPositionY();
                t.destZ = bot->GetPositionZ();
                t.stuck = 0;
                t.path.clear();
                t.pathIdx = 0;
                t.lastProgressCheck = 0;
                return false;
            }
            Count(BLC_STUCK);
            if (_debug)
                BL_LOG_INFO("playerbots", "BotLife {}: stuck traveling (state {}) at {} {} {} map {}, dest {} {} {} dist {}", bot->GetName(),
                    uint32(t.state), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), bot->GetMapId(), t.destX, t.destY, t.destZ, d);
            // nobody watching: a bot does not stay stuck on terrain the navmesh does not know
            if (t.state != BotLifeState::AT_GRIND && !bot->GetMap()->Instanceable() && !RealPlayerNear(bot, 150.0f))
            {
                Count(BLC_UNSTUCK);
                t.stuck = 0;
                t.path.clear();
                t.pathIdx = 0;
                t.lastProgressCheck = 0;
                bot->TeleportTo(t.destMap, t.destX, t.destY, t.destZ + 0.5f, bot->GetOrientation());
                return true;
            }
            if (t.state == BotLifeState::GO_QUESTGIVER && t.npcEntry)
                t.avoidNpc[t.npcEntry] = now + 30 * MINUTE * IN_MILLISECONDS;
            else if ((t.state == BotLifeState::GO_TURNIN || t.state == BotLifeState::DO_QUEST) && t.questId)
                t.questRetarget += 2;
            t.hasDest = false;
            t.stateUntil = now;   // Think() handles the timeout
            return false;
        }
    }

    // (the next stretch is ordered 15 yd before the waypoint - a bot that waits for its next think at
    // every waypoint moves in fits and starts)
    if (bot->isMoving() && now - t.lastMoveOrder < 5000 && bot->GetExactDist2d(t.wpX, t.wpY) > 15.0f)
        return true;
    if (now - t.lastMoveOrder < 1000)
        return true;

    // the movement of the playerbots engine: path, stuck recovery and the travel graph are its own
    if (_useMoveFarTo)
    {
        MoveFar(bot, t, t.destMap, t.destX, t.destY, t.destZ);
        t.lastMoveOrder = now;
        t.wpX = bot->GetPositionX();
        t.wpY = bot->GetPositionY();
        return true;
    }

    // In an instance nothing is walked without a path: the core and the step below answer "no path" with a straight line, off a
    // ledge, through a wall or into lava. The leader stands still until the target times out; when it stands beside the navmesh itself
    // the recovery of DungeonLeaderUpdate brings it back. The last 10 yards in sight are walked anyway (a lever on a wall).
    if (bot->GetMap()->IsDungeon() && (d > 10.0f || !bot->IsWithinLOS(t.destX, t.destY, t.destZ + 2.0f)))
    {
        PathGenerator check(bot);
        if (CalculateDungeonPath(check, t.destX, t.destY, t.destZ))
        {
            t.noWaySince = 0;
            // only the corners of the way are known: walk to the first one that is not underfoot, from there the search is done anew
            Movement::PointsArray const& corners = check.GetPath();
            size_t next = 1;
            while (next + 1 < corners.size() && bot->GetExactDist(corners[next].x, corners[next].y, corners[next].z) < 4.0f)
                ++next;
            bot->GetMotionMaster()->MovePoint(0, corners[next].x, corners[next].y, corners[next].z, true);
            t.lastMoveOrder = now;
            t.wpX = corners[next].x;
            t.wpY = corners[next].y;
            t.path.clear();
            t.pathIdx = 0;
            return true;
        }
        // An incomplete path of a single point is "incomplete" and "no path" at once, and where the bot already stands on the closest
        // point the path generator adds the destination itself: the core walks both in a straight line as well
        G3D::Vector3 const pathEnd = check.GetActualEndPosition();
        bool const straight = (check.GetPathType() & PATHFIND_INCOMPLETE) && !(check.GetPathType() & PATHFIND_FARFROMPOLY)
            && check.GetPath().size() == 2 && (pathEnd - check.GetEndPosition()).length() < 1.0f;
        if (straight || (check.GetPathType() & PATHFIND_NOPATH) || !(check.GetPathType() & (PATHFIND_NORMAL | PATHFIND_INCOMPLETE)))
        {
            if (now - t.noPathLogAt > 30000)
            {
                t.noPathLogAt = now;
                BL_LOG_INFO("playerbots", "BotLife {}: map {} no walkable path from {:.0f} {:.0f} {:.0f} to {:.0f} {:.0f} {:.0f} (type {}), no straight step",
                    bot->GetName(), bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), t.destX, t.destY, t.destZ,
                    uint32(check.GetPathType()));
            }
            if (!t.noWaySince || now - t.noWayAt > 5000)
                t.noWaySince = now;
            t.noWayAt = now;
            t.lastMoveOrder = now;
            t.path.clear();
            t.pathIdx = 0;
            return true;
        }
        t.noWaySince = 0;
    }

    float wx = t.destX, wy = t.destY, wz = t.destZ;
    if (d > 60.0f)
    {
        if (t.pathIdx >= t.path.size())
            BuildPath(bot, t);

        if (t.path.size() > 1)
        {
            // walk the cached path in chunks of ~40 yards
            uint32 idx = std::max<uint32>(t.pathIdx, 1);
            while (idx + 1 < t.path.size() && bot->GetExactDist(t.path[idx].x, t.path[idx].y, t.path[idx].z) < 40.0f)
                ++idx;
            wx = t.path[idx].x;
            wy = t.path[idx].y;
            wz = t.path[idx].z;
            t.pathIdx = idx + 1;
        }
        else if (bot->GetMap()->IsDungeon())
        {
            t.lastMoveOrder = now;
            return true;   // no straight step in an instance, see above
        }
        else
        {
            // no navmesh path: step straight towards the destination
            float angle = bot->GetAngle(t.destX, t.destY);
            wx = bot->GetPositionX() + std::cos(angle) * 35.0f;
            wy = bot->GetPositionY() + std::sin(angle) * 35.0f;
            wz = bot->GetPositionZ() + 2.0f;
            bot->UpdateAllowedPositionZ(wx, wy, wz);
        }
    }

    bot->GetMotionMaster()->MovePoint(0, wx, wy, wz, true);
    t.lastMoveOrder = now;
    t.wpX = wx;
    t.wpY = wy;
    return true;
}
