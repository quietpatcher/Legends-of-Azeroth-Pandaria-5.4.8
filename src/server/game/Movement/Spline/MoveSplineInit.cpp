/*
* This file is part of the Pandaria 5.4.8 Project. See THANKS file for Copyright information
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

#include "MoveSplineInit.h"
#include <atomic>
#include <cmath>
#include <mutex>
#include <unordered_set>
#include "Log.h"
#include "MoveSpline.h"
#include "MovementPacketBuilder.h"
#include "Unit.h"
#include "Transport.h"
#include "Vehicle.h"
#include "WorldPacket.h"
#include "Opcodes.h"

// to-do #64: movement measurement, ".botlife movediag <count> [entry]"
std::atomic<int32> g_ttMoveDiagLeft{0};
std::atomic<uint32> g_ttMoveDiagEntry{0};

namespace Movement
{
    namespace
    {
        // A packed path stores every intermediate point as an offset from the middle between the first and
        // the last point: 11 bits for x and y, 10 bits for z, in steps of 0.25 yards (ByteBuffer::appendPackXYZ,
        // PacketBuilder::WriteLinearPath). An offset outside (-256, 256) yards on x or y, or outside (-128, 128)
        // yards on z, wraps around and the client moves the unit through points hundreds of yards off the path.
        // Same limits as MoveSplineInitArgs::_checkPathLengths in TrinityCore master.
        bool FitsPackedPath(PointsArray const& path, bool cyclic)
        {
            constexpr float MAX_XY_OFFSET = (1 << 10) / 4.0f;
            constexpr float MAX_Z_OFFSET = (1 << 9) / 4.0f;

            size_t const count = path.size();
            if (count < (cyclic ? 2u : 3u))
                return true;

            // a cyclic spline closes on its second point (enter_cycle), which is then packed as well
            Vector3 const& last = cyclic ? path[1] : path[count - 1];
            size_t const end = cyclic ? count : count - 1;
            Vector3 const middle = (path[0] + last) / 2.0f;
            for (size_t i = 1; i < end; ++i)
            {
                Vector3 const offset = middle - path[i];
                if (std::fabs(offset.x) >= MAX_XY_OFFSET || std::fabs(offset.y) >= MAX_XY_OFFSET || std::fabs(offset.z) >= MAX_Z_OFFSET)
                    return false;
            }

            return true;
        }

        void LogUnpackedPath(Unit const* unit, PointsArray const& path)
        {
            static std::mutex lock;
            static std::unordered_set<uint32> reported;

            // one line per creature entry (all players share entry 0)
            {
                std::lock_guard<std::mutex> guard(lock);
                if (!reported.insert(unit->GetEntry()).second)
                    return;
            }

            Vector3 const& first = path.front();
            Vector3 const& last = path.back();
            TC_LOG_WARN("server", "MoveSplineInit::Launch: path of {} (entry {}, map {}) with {} points from {:.1f} {:.1f} {:.1f} to {:.1f} {:.1f} {:.1f} does not fit the packed format, sent uncompressed",
                unit->GetName(), unit->GetEntry(), unit->GetMapId(), path.size(), first.x, first.y, first.z, last.x, last.y, last.z);
        }
    }

    UnitMoveType SelectSpeedType(uint32 moveFlags)
    {
        if (moveFlags & MOVEMENTFLAG_FLYING)
        {
            if (moveFlags & MOVEMENTFLAG_BACKWARD /*&& speed_obj.flight >= speed_obj.flight_back*/)
                return MOVE_FLIGHT_BACK;
            else
                return MOVE_FLIGHT;
        }
        else if (moveFlags & MOVEMENTFLAG_SWIMMING)
        {
            if (moveFlags & MOVEMENTFLAG_BACKWARD /*&& speed_obj.swim >= speed_obj.swim_back*/)
                return MOVE_SWIM_BACK;
            else
                return MOVE_SWIM;
        }
        else if (moveFlags & MOVEMENTFLAG_WALKING)
        {
            //if (speed_obj.run > speed_obj.walk)
            return MOVE_WALK;
        }
        else if (moveFlags & MOVEMENTFLAG_BACKWARD /*&& speed_obj.run >= speed_obj.run_back*/)
            return MOVE_RUN_BACK;

        // Flying creatures use MOVEMENTFLAG_CAN_FLY or MOVEMENTFLAG_DISABLE_GRAVITY
        // Run speed is their default flight speed.
        return MOVE_RUN;
    }

    int32 MoveSplineInit::Launch()
    {
        MoveSpline& move_spline = *unit->movespline;

        Location real_position(unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZMinusOffset(), unit->GetOrientation());
        // Elevators also use MOVEMENTFLAG_ONTRANSPORT but we do not keep track of their position changes
        if (unit->GetTransGUID())
        {
            real_position.x = unit->GetTransOffsetX();
            real_position.y = unit->GetTransOffsetY();
            real_position.z = unit->GetTransOffsetZ();
            real_position.orientation = unit->GetTransOffsetO();
        }

        // there is a big chance that current position is unknown if current state is not finalized, need compute it
        // this also allows calculate spline position and update map position in much greater intervals
        // Don't compute for transport movement if the unit is in a motion between two transports
        if (!move_spline.Finalized() && move_spline.onTransport == (unit->GetTransGUID() != 0))
            real_position = move_spline.ComputePosition();

        // should i do the things that user should do? - no.
        if (args.path.empty())
            return 0;

        // correct first vertex
        args.path[0] = real_position;
        args.initialOrientation = real_position.orientation;
        args.flags.enter_cycle = args.flags.cyclic;
        move_spline.onTransport = (unit->GetTransGUID() != 0);

        uint32 moveFlags = unit->m_movementInfo.GetMovementFlags();
        moveFlags |= MOVEMENTFLAG_FORWARD;

        if (moveFlags & MOVEMENTFLAG_ROOT)
            moveFlags &= ~MOVEMENTFLAG_MASK_MOVING;

        if (!args.HasVelocity)
        {
            if (unit->GetTotalAuraEffectValue(SPELL_AURA_MOD_DECREASE_SPEED) < -99.0f)
                return 0;

            // If spline is initialized with SetWalk method it only means we need to select
            // walk move speed for it but not add walk flag to unit
            uint32 moveFlagsForSpeed = moveFlags;
            if (args.flags.walkmode)
                moveFlagsForSpeed |= MOVEMENTFLAG_WALKING;
            else
                moveFlagsForSpeed &= ~MOVEMENTFLAG_WALKING;

            args.velocity = unit->GetSpeed(SelectSpeedType(moveFlagsForSpeed));
        }

        args.velocity = std::min(args.velocity, args.flags.catmullrom || args.flags.flying || args.flags.falling || args.flags.parabolic ? 50.0f : std::max(28.0f, unit->GetSpeed(MOVE_RUN) * 4.0f));

        // to-do #64: the speed a creature really gets
        if (g_ttMoveDiagLeft.load(std::memory_order_relaxed) > 0 && unit->GetTypeId() == TYPEID_UNIT && !unit->IsControlledByPlayer()
            && (!g_ttMoveDiagEntry.load(std::memory_order_relaxed) || unit->GetEntry() == g_ttMoveDiagEntry.load(std::memory_order_relaxed))
            && g_ttMoveDiagLeft.fetch_sub(1) > 0)
        {
            float length = 0.0f;
            for (size_t i = 1; i < args.path.size(); ++i)
                length += (args.path[i] - args.path[i - 1]).length();
            TC_LOG_INFO("server", "MOVEDIAG {} ({}) map {} at {:.0f} {:.0f}: velocity {:.2f} walkmode {} hasVelocity {} moveFlags 0x{:X} combat {} water {} length {:.1f} | speed walk {:.2f} run {:.2f} swim {:.2f}",
                unit->GetName(), unit->GetEntry(), unit->GetMapId(), unit->GetPositionX(), unit->GetPositionY(), args.velocity,
                args.flags.walkmode ? 1 : 0, args.HasVelocity ? 1 : 0, moveFlags, unit->IsInCombat() ? 1 : 0, unit->IsInWater() ? 1 : 0,
                length, unit->GetSpeed(MOVE_WALK), unit->GetSpeed(MOVE_RUN), unit->GetSpeed(MOVE_SWIM));
        }

        if (!args.Validate(unit))
            return 0;

        // safety net: a path that is too long for the packed format goes out in full floats instead
        if (!args.flags.uncompressedPath && !FitsPackedPath(args.path, args.flags.cyclic))
        {
            args.flags.uncompressedPath = true;
            LogUnpackedPath(unit, args.path);
        }

        unit->m_movementInfo.SetMovementFlags(moveFlags);
        move_spline.Initialize(args);

        WorldPacket data(SMSG_MONSTER_MOVE, 64);
        PacketBuilder::WriteMonsterMove(move_spline, data, unit);
        unit->SendMessageToSet(&data, true);

        return move_spline.Duration();
    }

    void MoveSplineInit::Stop()
    {
        MoveSpline& move_spline = *unit->movespline;

        // No need to stop if we are not moving
        if (move_spline.Finalized())
            return;

        Location loc = move_spline.ComputePosition();
        args.flags = MoveSplineFlag::Done;
        unit->m_movementInfo.RemoveMovementFlag(MOVEMENTFLAG_FORWARD);
        move_spline.Initialize(args);

        WorldPacket data(SMSG_MONSTER_MOVE, 64);

        PacketBuilder::WriteStopMovement(loc, args.splineId, data, unit);
        unit->SendMessageToSet(&data, true);
    }

    MoveSplineInit::MoveSplineInit(Unit* m) : unit(m)
    {
        args.splineId = splineIdGen.NewId();
        // Elevators also use MOVEMENTFLAG_ONTRANSPORT but we do not keep track of their position changes
        args.TransformForTransport = unit->GetTransGUID();
        // mix existing state into new
        args.flags.walkmode = unit->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_WALKING);
        args.flags.flying = unit->m_movementInfo.HasMovementFlag(MovementFlags(MOVEMENTFLAG_CAN_FLY | MOVEMENTFLAG_DISABLE_GRAVITY));
        args.flags.smoothGroundPath = true; // enabled by default, CatmullRom mode or client config "pathSmoothing" will disable this
    }

    void MoveSplineInit::SetFacing(const Unit* target)
    {
        args.flags.EnableFacingTarget();
        args.facing.target = target->GetGUID();
    }

    void MoveSplineInit::SetFacing(float angle)
    {
        if (args.TransformForTransport)
        {
            if (Unit* vehicle = unit->GetVehicleBase())
                angle -= vehicle->GetOrientation();
            else if (Transport* transport = unit->GetTransport())
                angle -= transport->GetOrientation();
        }

        args.facing.angle = G3D::wrap(angle, 0.f, (float)G3D::twoPi());
        args.flags.EnableFacingAngle();
    }

    void MoveSplineInit::MoveTo(const Vector3& dest, bool generatePath, bool forceDestination)
    {
        if (generatePath)
        {
            PathGenerator path(unit);
            bool result = path.CalculatePath(dest.x, dest.y, dest.z, forceDestination);
            if (result && !(path.GetPathType() & PATHFIND_NOPATH))
            {
                MovebyPath(path.GetPath());
                return;
            }
        }

        args.path_Idx_offset = 0;
        args.path.resize(2);
        TransportPathTransform transform(unit, args.TransformForTransport);
        args.path[1] = transform(dest);
    }

    void MoveSplineInit::SetFall()
    {
        args.flags.EnableFalling();
        args.flags.fallingSlow = unit->HasUnitMovementFlag(MOVEMENTFLAG_FALLING_SLOW);
    }

    Vector3 TransportPathTransform::operator()(Vector3 input)
    {
        if (_transformForTransport)
            if (TransportBase* transport = _owner->GetDirectTransport())
                transport->CalculatePassengerOffset(input.x, input.y, input.z);

        return input;
    }
}
