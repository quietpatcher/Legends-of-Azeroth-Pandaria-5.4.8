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
 * BotLife: flight paths.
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
#include "MoveSpline.h"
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
#include "WaypointMovementGenerator.h"
#include "WorldSession.h"
#include <cmath>
#include <mutex>
#include <sstream>


// ---------------------------------------------------------------------------------------------
// flight paths: a bot with a far destination on its continent takes a flight master, as a player does.
//
// Travel() asks TaxiPlan() once a minute for a destination at least BotLife.TaxiMinDistance away. The plan needs a flight
// master of the bot's faction within BotLife.TaxiMasterRange, a flight point the bot KNOWS near the destination, a route
// between them over known points (the client routes over discovered points only), the money for it, and the flight has to
// take at least 60% of the way on foot away. The real destination is parked; the bot walks to the flight master (phase 1,
// TaxiWalkTick), learns that point as a player does when it talks to the flight master, and boards through the core's
// Player::ActivateTaxiPathTo - the path the client's CMSG_ACTIVATE_TAXI_EXPRESS takes. In the air (phase 2) the core flies
// the bot; TaxiFlightTick() stands in for the client's CMSG_MOVE_SPLINE_DONE at the end of every leg
// (WorldSession::HandleMoveSplineDoneOpcode): the next leg, or the landing. Then Travel() carries on to the destination.
//
// Flight points a bot knows: a character starts with the points of its race (PlayerTaxi::InitTaxiNodesForLevel); it learns
// one when it talks to a flight master (boarding), when it passes within 30 yd of one while traveling, and when bot life
// relocates it into a zone for its level (RelocateForLevel): that teleport stands in for the journey a player makes into
// the zone, on which the player would have come by the zone's flight point.

namespace
{
    float Dist2d(float x1, float y1, float x2, float y2)
    {
        float dx = x1 - x2, dy = y1 - y2;
        return std::sqrt(dx * dx + dy * dy);
    }

    bool TaxiNodeForTeam(TaxiNodesEntry const* node, uint32 team)
    {
        // the mount of the faction, as ObjectMgr::GetNearestTaxiNode checks it (index 1 alliance, 0 horde)
        return node && node->MountCreatureID[team == ALLIANCE ? 1 : 0] != 0;
    }

    char const* TaxiNodeName(uint32 id)
    {
        TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(id);
        return node && node->name ? node->name : "?";
    }
}

bool BotLifeMgr::TaxiPlan(Player* bot, BotLifeInfo& t, uint32 now, float walkDist)
{
    if (!bot->IsAlive() || bot->IsInCombat() || bot->IsInFlight() || bot->IsBeingTeleported() || bot->GetGroup() || bot->GetVehicle()
        || bot->GetTransport() || bot->InBattleground() || bot->InBattlegroundQueue() || bot->GetMap()->Instanceable()
        || bot->HasUnitState(UNIT_STATE_STUNNED | UNIT_STATE_ROOT) || !bot->m_taxi.empty() || IsWalker(bot) || t.banker)
        return false;
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI || botAI->HasRealPlayerMaster())
        return false;
    uint32 const team = bot->GetTeam();
    if (team != ALLIANCE && team != HORDE)
        return false;   // a pandaren without a faction has no flight master yet
    if (!t.taxiForced && _taxiCooldown && t.taxiLandedAt && now - t.taxiLandedAt < _taxiCooldown * IN_MILLISECONDS)
        return false;
    auto mapIt = _taxiNodesByMap.find(bot->GetMapId());
    if (mapIt == _taxiNodesByMap.end())
        return false;

    // the nearest flight master within reach, and the known flight point nearest to the destination
    uint32 from = 0, to = 0;
    float fromDist = _taxiMasterRange, toDist = walkDist;
    for (uint32 id : mapIt->second)
    {
        TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(id);
        if (!TaxiNodeForTeam(node, team))
            continue;
        float const dBot = bot->GetExactDist(node->x, node->y, node->z);
        if (dBot < fromDist)
        {
            fromDist = dBot;
            from = id;
        }
        if (!bot->m_taxi.IsTaximaskNodeKnown(id))
            continue;
        float const dx = node->x - t.destX, dy = node->y - t.destY, dz = node->z - t.destZ;
        float const dDest = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (dDest < toDist)
        {
            toDist = dDest;
            to = id;
        }
    }
    if (!from || !to || from == to)
        return false;
    // the flight has to take most of the way away: what stays on foot (to the flight master, from the landing point) under 40%
    if (fromDist + toDist > walkDist * 0.4f)
        return false;
    std::vector<uint32> nodes;
    uint32 cost = 0;
    if (!TaxiRoute(bot, from, to, nodes, cost) || bot->GetMoney() < cost)
        return false;
    // so many boardings per minute server-wide: hundreds of bots must not take off together
    if (!t.taxiForced)
    {
        uint32 const minute = now / (MINUTE * IN_MILLISECONDS);
        if (_taxiMinute.exchange(minute) != minute)
            _taxiMinuteCount.store(0);
        if (_taxiMinuteCount.fetch_add(1) >= _taxiPerMinute)
            return false;
    }

    TaxiNodesEntry const* src = sTaxiNodesStore.LookupEntry(from);
    t.taxiDestMap = t.destMap;
    t.taxiDestX = t.destX;
    t.taxiDestY = t.destY;
    t.taxiDestZ = t.destZ;
    t.taxiArriveDist = t.arriveDist;
    t.taxiWalkDist = walkDist;
    t.taxiFrom = from;
    t.taxiTo = to;
    t.taxiNodes = std::move(nodes);
    t.taxiCost = cost;
    t.taxiPhase = 1;
    t.taxiSince = now;
    SetDest(t, bot->GetMapId(), src->x, src->y, src->z, 5.0f);
    BL_LOG_INFO("playerbots", "BotLife taxi: {} ({}) walks {:.0f} yd to the flight master at {} ({}) for a flight to {} ({}), {} leg(s), {} copper, {:.0f} yd on foot left instead of {:.0f}",
        bot->GetName(), uint32(bot->GetLevel()), fromDist, TaxiNodeName(from), from, TaxiNodeName(to), to, uint32(t.taxiNodes.size() - 1), cost,
        toDist, walkDist);
    return true;
}

bool BotLifeMgr::TaxiRoute(Player* bot, uint32 from, uint32 to, std::vector<uint32>& nodes, uint32& cost) const
{
    // breadth-first over the taxi paths between flight points the bot knows (a client routes over discovered points only),
    // on the bot's map; at most six legs
    uint32 const mapId = bot->GetMapId();
    uint32 const team = bot->GetTeam();
    std::unordered_map<uint32, uint32> prev;
    prev[from] = from;
    std::deque<std::pair<uint32, uint8>> open;
    open.emplace_back(from, 0);
    bool found = false;
    while (!open.empty() && !found)
    {
        uint32 const cur = open.front().first;
        uint8 const depth = open.front().second;
        open.pop_front();
        auto src = sTaxiPathSetBySource.find(cur);
        if (src == sTaxiPathSetBySource.end())
            continue;
        for (auto const& dest : src->second)
        {
            uint32 const next = dest.first;
            if (prev.count(next))
                continue;
            TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(next);
            if (!TaxiNodeForTeam(node, team) || node->map_id != mapId)
                continue;
            if (next != to && !bot->m_taxi.IsTaximaskNodeKnown(next))
                continue;
            prev[next] = cur;
            if (next == to)
            {
                found = true;
                break;
            }
            if (depth + 1 < 6)
                open.emplace_back(next, uint8(depth + 1));
        }
    }
    if (!found)
        return false;
    nodes.clear();
    for (uint32 n = to; n != from; n = prev[n])
        nodes.push_back(n);
    nodes.push_back(from);
    std::reverse(nodes.begin(), nodes.end());
    cost = 0;
    for (size_t i = 1; i < nodes.size(); ++i)
    {
        uint32 path = 0, price = 0;
        sObjectMgr->GetTaxiPath(nodes[i - 1], nodes[i], path, price);
        if (!path)
            return false;
        cost += price;
    }
    return true;
}

Creature* BotLifeMgr::FindFlightMaster(Player* bot, TaxiNodesEntry const* node) const
{
    auto isMaster = [bot](Unit* u)
    {
        Creature* c = u->ToCreature();
        return c && c->IsAlive() && c->IsTaxi() && !c->IsHostileTo(bot) && !c->GetCharmerGUID();
    };
    std::list<Unit*> masters;
    Trinity::UnitListSearcher<decltype(isMaster)> searcher(bot, masters, isMaster);
    Cell::VisitAllObjects(bot, searcher, 30.0f);
    Creature* best = nullptr;
    float bestDist = 30.0f;   // the one that belongs to this node: nearest to the node position
    for (Unit* u : masters)
    {
        float const d = u->GetExactDist(node->x, node->y, node->z);
        if (d < bestDist)
        {
            bestDist = d;
            best = u->ToCreature();
        }
    }
    return best;
}

bool BotLifeMgr::TaxiWalkTick(Player* bot, BotLifeInfo& t, uint32 now)
{
    TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(t.taxiFrom);
    if (!_taxi)
    {
        TaxiAbort(bot, t, now, "BotLife.Taxi turned off");
        return true;
    }
    if (!node || !bot->IsAlive() || bot->GetGroup() || bot->GetMap()->Instanceable() || bot->InBattleground() || bot->GetVehicle()
        || bot->GetMapId() != node->map_id)
    {
        TaxiAbort(bot, t, now, "no longer fit for a flight");
        return true;
    }
    // (module) two minutes instead of four: it is 300 yd at most, and some flight masters cannot be reached on the navmesh
    if (now - t.taxiSince > 2 * MINUTE * IN_MILLISECONDS)
    {
        TaxiAbort(bot, t, now, "did not reach the flight master in time");
        return true;
    }
    if (!t.hasDest || t.destMap != node->map_id || Dist2d(t.destX, t.destY, node->x, node->y) > 40.0f)
    {
        // the state logic set another destination in the meantime (a quest objective moved, a town spot): that one counts,
        // the walk to the flight master is off and nothing is restored
        t.taxiPhase = 0;
        t.taxiNodes.clear();
        t.taxiForced = false;
        return false;
    }
    if (bot->IsInCombat())
        return false;

    float const dNode = bot->GetExactDist(node->x, node->y, node->z);
    Creature* master = dNode < 20.0f ? FindFlightMaster(bot, node) : nullptr;
    if (dNode < 20.0f && !master)
    {
        TaxiAbort(bot, t, now, "no flight master at the node");
        return true;
    }
    // the core wants the bot within twice the interaction distance of the node, the client within interaction distance of the NPC
    bool const atMaster = master && bot->IsWithinDistInMap(master, INTERACTION_DISTANCE - 0.5f) && dNode <= 2 * INTERACTION_DISTANCE - 1.0f;
    if (!atMaster)
    {
        if (master && Arrived(bot, t))
        {
            if (t.arriveDist > 3.0f)   // the flight master stands a few yards off the node: the last steps go to it
                SetDest(t, bot->GetMapId(), master->GetPositionX(), master->GetPositionY(), master->GetPositionZ(), 3.0f);
            else
            {
                TaxiAbort(bot, t, now, "cannot get next to the flight master");
                return true;
            }
        }
        Travel(bot, t, now);
        if (!t.hasDest)
            TaxiAbort(bot, t, now, "stuck on the way to the flight master");
        return true;
    }

    // at the flight master: talk to it (the point becomes known, as WorldSession::SendLearnNewTaxiNode does for a client)
    Dismount(bot);   // Player::ActivateTaxiPathTo refuses a mounted player
    if (bot->isMoving())
        bot->StopMoving();
    bot->SetFacingToObject(master);
    if (bot->m_taxi.SetTaximaskNode(t.taxiFrom))
        Count(BLC_TAXI_NODE);
    // the real destination is back in place before take-off: the landing hands the bot straight back to Travel()
    SetDest(t, t.taxiDestMap, t.taxiDestX, t.taxiDestY, t.taxiDestZ, t.taxiArriveDist);
    if (!bot->ActivateTaxiPathTo(t.taxiNodes, master))
    {
        if (bot->IsBeingTeleported())   // InstantFlightPaths: the core sent the bot straight to the landing point
            TaxiLanded(bot, t, now);
        else
            TaxiAbort(bot, t, now, "the core refused the flight");
        return true;
    }
    t.taxiPhase = 2;
    t.taxiSince = now;
    t.taxiLegSince = now;
    Count(BLC_TAXI_FLIGHT);
    BL_LOG_INFO("playerbots", "BotLife taxi: {} boards at {} ({}) for {} ({}), {} leg(s), {} copper", bot->GetName(), TaxiNodeName(t.taxiFrom),
        t.taxiFrom, TaxiNodeName(t.taxiTo), t.taxiTo, uint32(t.taxiNodes.size() - 1), t.taxiCost);
    return true;
}

// A flight path over two maps (The Exodar - Rut'theran Village, Tranquillien - Light's Hope Chapel, Sandy Beach - Orgrimmar) stops at the last
// point of the first map until the client reports the end of the spline; WorldSession::HandleMoveSplineDoneOpcode then teleports the player to
// the first point of the other map and the worldport answer takes the flight up from there. This is that step for a bot. The playerbots engine
// has one too, but it does not run while TaxiFlightTick() holds the bot. False: the other map does not take the bot.
static bool TaxiCrossMap(Player* bot)
{
    MotionMaster* motion = bot->GetMotionMaster();
    if (motion->GetCurrentMovementGeneratorType() != FLIGHT_MOTION_TYPE || !bot->movespline->Finalized())
        return true;
    auto* flight = static_cast<FlightPathMovementGenerator*>(motion->top());
    TaxiPathNodeList const& points = flight->GetPath();
    uint32 next = flight->GetCurrentNode();
    while (next < points.size() && points[next].MapId == bot->GetMapId())
        ++next;
    if (!next || next >= points.size())
        return true;   // no other map ahead
    TaxiPathNodeEntry const& point = points[next];
    // Player::ContinueTaxiFlight starts one point after the last one
    bot->m_taxi.SetLastNodeIndex(next - 1);
    return bot->TeleportTo(point.MapId, point.LocX, point.LocY, point.LocZ, bot->GetOrientation(), TELE_TO_NOT_LEAVE_TAXI);
}

bool BotLifeMgr::TaxiFlightTick(Player* bot, BotLifeInfo& t, uint32 now)
{
    if (bot->IsBeingTeleported())
        return true;
    if (bot->IsInFlight() || bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FLIGHT_MOTION_TYPE)
    {
        // The playerbots engine starts the next leg itself (ContinueTaxiIfLanded runs before this hook), so the end of a leg is never seen
        // here and the clock of the first leg ran on over the whole route: another start node is another leg.
        if (uint32 const from = bot->m_taxi.GetTaxiSource())
            if (from != t.taxiLegFrom)
            {
                t.taxiLegFrom = from;
                t.taxiLegSince = now;
            }
        if (now - t.taxiLegSince > 12 * MINUTE * IN_MILLISECONDS)   // the longest leg takes under eight minutes, a route of several legs more than twelve
        {
            BL_LOG_INFO("playerbots", "BotLife taxi: {} hangs on the leg {} -> {} at {:.0f} {:.0f} {:.0f} map {}, {} s in the air, end of the path {}", bot->GetName(),
                bot->m_taxi.GetTaxiSource(), bot->m_taxi.GetTaxiDestination(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                bot->GetMapId(), (now - t.taxiSince) / IN_MILLISECONDS, bot->movespline->Finalized());
            bot->GetMotionMaster()->MovementExpired(false);
            bot->CleanupAfterTaxiFlight();
            TaxiAbort(bot, t, now, "flight time ran out");
        }
        else if (!TaxiCrossMap(bot))
        {
            bot->GetMotionMaster()->MovementExpired(false);
            bot->CleanupAfterTaxiFlight();
            TaxiAbort(bot, t, now, "the next map of the flight refused the bot");
        }
        return true;
    }
    // the spline of this leg has ended - what a client reports with CMSG_MOVE_SPLINE_DONE (HandleMoveSplineDoneOpcode)
    if (!bot->m_taxi.empty())
    {
        if (uint32 next = bot->m_taxi.NextTaxiDestination())
        {
            uint32 const source = bot->m_taxi.GetTaxiSource();
            uint32 path = 0, cost = 0;
            sObjectMgr->GetTaxiPath(source, next, path, cost);
            uint32 const mount = sObjectMgr->GetTaxiMountDisplayId(source, bot->GetTeam());
            // the next leg starts where the last one ended; a bot that was teleported away in between does not fly on
            TaxiNodesEntry const* here = sTaxiNodesStore.LookupEntry(source);
            if (path && mount && here && bot->GetMapId() == here->map_id && bot->GetExactDist(here->x, here->y, here->z) < 60.0f)
            {
                bot->GetSession()->SendDoFlight(mount, path, 1);   // the start node of the leg is where the bot is
                t.taxiLegSince = now;
                return true;
            }
            bot->m_taxi.ClearTaxiDestinations();   // a leg without path or mount: down here
        }
    }
    bot->CleanupAfterTaxiFlight();
    bot->SetFallInformation(0, bot->GetPositionZ());
    TaxiLanded(bot, t, now);
    return true;
}

void BotLifeMgr::TaxiLanded(Player* bot, BotLifeInfo& t, uint32 now)
{
    uint32 const seconds = (now - t.taxiSince) / IN_MILLISECONDS;
    t.taxiPhase = 0;
    t.taxiLandedAt = now;
    t.taxiNextCheck = now + MINUTE * IN_MILLISECONDS;
    t.taxiForced = false;
    t.taxiNodes.clear();
    // a fresh travel order from the landing point
    t.path.clear();
    t.pathIdx = 0;
    t.lastProgressCheck = 0;
    t.lastMoveOrder = 0;
    t.stuck = 0;
    Count(BLC_TAXI_LANDED);
    BL_LOG_INFO("playerbots", "BotLife taxi: {} landed at {} ({}) after {} s, {:.0f} yd left to its destination (instead of {:.0f} on foot)",
        bot->GetName(), TaxiNodeName(t.taxiTo), t.taxiTo, seconds, t.hasDest ? bot->GetExactDist(t.destX, t.destY, t.destZ) : 0.0f, t.taxiWalkDist);
}

void BotLifeMgr::TaxiAbort(Player* bot, BotLifeInfo& t, uint32 now, char const* why)
{
    BL_LOG_INFO("playerbots", "BotLife taxi: {} gives up its flight {} ({}) -> {} ({}): {}", bot->GetName(), TaxiNodeName(t.taxiFrom), t.taxiFrom,
        TaxiNodeName(t.taxiTo), t.taxiTo, why);
    if (t.taxiPhase == 1)   // the real destination is still parked: on foot after all
        SetDest(t, t.taxiDestMap, t.taxiDestX, t.taxiDestY, t.taxiDestZ, t.taxiArriveDist);
    else
    {
        t.path.clear();
        t.pathIdx = 0;
        t.lastProgressCheck = 0;
    }
    if (!bot->IsInFlight() && !bot->m_taxi.empty())
        bot->CleanupAfterTaxiFlight();
    t.taxiPhase = 0;
    t.taxiNodes.clear();
    t.taxiForced = false;
    t.taxiNextCheck = now + 10 * MINUTE * IN_MILLISECONDS;
    Count(BLC_TAXI_ABORT);
}

void BotLifeMgr::TaxiLearnNearby(Player* bot, float range)
{
    uint32 const team = bot->GetTeam();
    if (team != ALLIANCE && team != HORDE)
        return;
    auto mapIt = _taxiNodesByMap.find(bot->GetMapId());
    if (mapIt == _taxiNodesByMap.end())
        return;
    for (uint32 id : mapIt->second)
    {
        TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(id);
        if (!TaxiNodeForTeam(node, team) || bot->GetExactDist(node->x, node->y, node->z) > range || !bot->m_taxi.SetTaximaskNode(id))
            continue;
        Count(BLC_TAXI_NODE);
        if (_debug)
            BL_LOG_INFO("playerbots", "BotLife taxi: {} passes the flight master of {} ({}) and knows the point now", bot->GetName(), TaxiNodeName(id), id);
    }
}

void BotLifeMgr::TaxiLearnNearest(Player* bot, uint32 mapId, float x, float y, float z)
{
    // the relocation teleport stands in for the journey a player makes into the zone; that player would have come by the
    // zone's flight point, so the bot knows the point nearest to where it arrives (a zone away at most)
    uint32 const team = bot->GetTeam();
    if (team != ALLIANCE && team != HORDE)
        return;
    auto mapIt = _taxiNodesByMap.find(mapId);
    if (mapIt == _taxiNodesByMap.end())
        return;
    uint32 best = 0;
    float bestDist = 1500.0f;
    for (uint32 id : mapIt->second)
    {
        TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(id);
        if (!TaxiNodeForTeam(node, team))
            continue;
        float const dx = node->x - x, dy = node->y - y, dz = node->z - z;
        float const d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d < bestDist)
        {
            bestDist = d;
            best = id;
        }
    }
    if (best && bot->m_taxi.SetTaximaskNode(best))
    {
        Count(BLC_TAXI_NODE);
        if (_debug)
            BL_LOG_INFO("playerbots", "BotLife taxi: {} moves into the zone of {} ({}) and knows the point now", bot->GetName(), TaxiNodeName(best), best);
    }
}

std::string BotLifeMgr::TaxiStatus()
{
    std::ostringstream out;
    out << "taxi: " << (_taxi ? "on" : "off") << ", destination at least " << uint32(_taxiMinDist) << " yd away, flight master within "
        << uint32(_taxiMasterRange) << " yd, " << _taxiPerMinute << " boardings/min, cooldown " << _taxiCooldown << " s | flights "
        << _counters[BLC_TAXI_FLIGHT].load() << ", landed " << _counters[BLC_TAXI_LANDED].load() << ", given up " << _counters[BLC_TAXI_ABORT].load()
        << ", points learned " << _counters[BLC_TAXI_NODE].load() << "\n";
    uint32 const now = getMSTime();
    uint32 listed = 0;
    for (auto const& pair : sRandomPlayerbotMgr->GetAllBots())
    {
        Player* bot = pair.second;
        if (!bot || !bot->IsInWorld())
            continue;
        PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
        if (!botAI || !Info(bot).taxiPhase)
            continue;
        BotLifeInfo const& t = Info(bot);
        out << (t.taxiPhase == 1 ? "  to the flight master: " : "  in the air: ") << bot->GetName() << " " << TaxiNodeName(t.taxiFrom) << " (" << t.taxiFrom
            << ") -> " << TaxiNodeName(t.taxiTo) << " (" << t.taxiTo << "), " << (t.taxiNodes.empty() ? 0 : uint32(t.taxiNodes.size() - 1)) << " leg(s), "
            << (now - t.taxiSince) / IN_MILLISECONDS << " s" << (t.taxiForced ? ", forced" : "") << ", map " << bot->GetMapId() << " "
            << int32(bot->GetPositionX()) << " " << int32(bot->GetPositionY()) << " " << int32(bot->GetPositionZ())
            << (bot->IsInFlight() ? ", in flight" : "") << "\n";
        if (++listed >= 30)
        {
            out << "  ...\n";
            break;
        }
    }
    if (!listed)
        out << "  no bot on a flight errand right now\n";
    return out.str();
}

std::string BotLifeMgr::TaxiNodes(std::string const& name)
{
    Player* bot = ObjectAccessor::FindPlayerByName(name);
    if (!bot || !bot->IsInWorld())
        return "taxi: " + name + " is not online";
    std::ostringstream out;
    uint32 known = 0, onMap = 0;
    out << "taxi: " << name << " (" << (bot->GetTeam() == ALLIANCE ? "Alliance" : bot->GetTeam() == HORDE ? "Horde" : "no faction") << ", map "
        << bot->GetMapId() << ") knows:";
    for (uint32 i = 1; i < sTaxiNodesStore.GetNumRows() && (i - 1) / 8 < TaxiMaskSize; ++i)
    {
        TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(i);
        if (!node || !bot->m_taxi.IsTaximaskNodeKnown(i))
            continue;
        ++known;
        if (node->map_id != bot->GetMapId())
            continue;
        ++onMap;
        out << " " << TaxiNodeName(i) << " (" << i << ", " << uint32(bot->GetExactDist(node->x, node->y, node->z)) << " yd)";
    }
    out << " | " << known << " known, " << onMap << " on this map";
    return out.str();
}

std::string BotLifeMgr::TaxiTest(std::string const& name, float x, float y, float z)
{
    Player* bot = ObjectAccessor::FindPlayerByName(name);
    if (!bot || !bot->IsInWorld())
        return "taxi: " + name + " is not online";
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI || !sRandomPlayerbotMgr->IsRandomBot(bot))
        return "taxi: " + name + " is not a random bot";
    if (!_taxi)
        return "taxi: BotLife.Taxi is off";
    if (IsWalker(bot))
        return "taxi: " + name + " is a walker; walkers do not fly";
    BotLifeInfo& t = Info(bot);
    if (t.taxiPhase)
        return "taxi: " + name + " is already on a flight errand (phase " + std::to_string(t.taxiPhase) + ")";
    if (bot->GetGroup() || bot->GetMap()->Instanceable() || bot->InBattleground() || !bot->IsAlive())
        return "taxi: " + name + " is grouped, in an instance, in a battleground or dead";
    uint32 const now = getMSTime();
    // a plain travel order to the point, as to a grind spot: Travel() asks TaxiPlan() for the flight the usual way
    SetState(bot, t, BotLifeState::GO_GRIND, now, 15 * MINUTE * IN_MILLISECONDS);
    SetDest(t, bot->GetMapId(), x, y, z, 12.0f);
    t.taxiNextCheck = 0;
    t.taxiLandedAt = 0;
    t.taxiForced = true;   // no rate limit, no cooldown; the distance rule (BotLife.TaxiMinDistance) still applies
    t.nextThink = now + 10000;
    std::ostringstream out;
    out << "taxi: " << name << " travels to " << int32(x) << " " << int32(y) << " " << int32(z) << " on map " << bot->GetMapId() << " ("
        << uint32(bot->GetExactDist(x, y, z)) << " yd); the plan follows within seconds in the 'BotLife taxi:' log lines, '.botlife taxi status' shows the errand";
    return out.str();
}
