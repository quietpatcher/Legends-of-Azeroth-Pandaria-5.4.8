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

#include "ScriptPCH.h"
#include "TemporarySummon.h"
#include "SpellScript.h"

/*######
## Quest 14239: Don't Go Into the Light!
##
## The goblin washes up near death on the flotsam off Shipwreck Shore. Doc Zapnozzle (36608) tells Geargrinder Gizmo
## who is lying there, tries his wet jumper cables and leaves the rest to the goblin; only then the quest is taken
## and handed in. The Near Death! aura (69010) is not applied: its invisibility (type 7) hides Doc and Gizmo from the
## goblin himself (WorldObject::CanDetectInvisibilityOf) and nothing in the 5.4.8 data gives them the detection.
######*/

namespace DontGoIntoTheLight
{
    enum
    {
        QUEST_LIFE_SAVINGS              = 14126,
        QUEST_DONT_GO_INTO_THE_LIGHT    = 14239,
        NPC_GEARGRINDER_GIZMO           = 36600,
        SPELL_JUMPER_CABLES             = 69022,

        SAY_DOC_GIZMO                   = 0,
        SAY_DOC_THATS_HIM               = 1,
        SAY_DOC_STAY_BACK               = 2,
        SAY_DOC_CLEAR                   = 3,
        SAY_DOC_UP_TO_HIM               = 4,
        SAY_DOC_RIGHT_CHOICE            = 5,
        SAY_DOC_SEE_YOU                 = 6,
        SAY_GIZMO_THOUGHT_DEAD          = 1,

        EVENT_DOC_THATS_HIM             = 1,
        EVENT_GIZMO_THOUGHT_DEAD        = 2,
        EVENT_DOC_STAY_BACK             = 3,
        EVENT_DOC_CLEAR                 = 4,
        EVENT_DOC_UP_TO_HIM             = 5,
        EVENT_DOC_SEE_YOU               = 6
    };
}

struct npc_lost_isles_doc_zapnozzle : public ScriptedAI
{
    npc_lost_isles_doc_zapnozzle(Creature* creature) : ScriptedAI(creature), _scanTimer(2000) { }

    void OnQuestAccept(Player* player, Quest const* quest) override
    {
        if (quest->GetQuestId() != DontGoIntoTheLight::QUEST_DONT_GO_INTO_THE_LIGHT)
            return;

        // whatever was left of the resuscitation is over
        if (player->GetGUID() == _playerGUID)
        {
            _events.Reset();
            _playerGUID.Clear();
        }

        Talk(DontGoIntoTheLight::SAY_DOC_RIGHT_CHOICE, player);
        _events.ScheduleEvent(DontGoIntoTheLight::EVENT_DOC_SEE_YOU, 5000);
    }

    void UpdateAI(uint32 diff) override
    {
        if (_playerGUID.IsEmpty())
        {
            if (_scanTimer <= diff)
            {
                _scanTimer = 1000;
                LookForTheNextOne();
            }
            else
                _scanTimer -= diff;
        }

        _events.Update(diff);
        while (uint32 eventId = _events.ExecuteEvent())
        {
            if (eventId == DontGoIntoTheLight::EVENT_DOC_SEE_YOU)
            {
                Talk(DontGoIntoTheLight::SAY_DOC_SEE_YOU);
                continue;
            }

            Player* player = ObjectAccessor::GetPlayer(*me, _playerGUID);
            if (!player || player->GetQuestStatus(DontGoIntoTheLight::QUEST_DONT_GO_INTO_THE_LIGHT) != QUEST_STATUS_NONE || !me->IsWithinDist(player, 30.0f))
            {
                _events.CancelEvent(DontGoIntoTheLight::EVENT_DOC_THATS_HIM);
                _events.CancelEvent(DontGoIntoTheLight::EVENT_GIZMO_THOUGHT_DEAD);
                _events.CancelEvent(DontGoIntoTheLight::EVENT_DOC_STAY_BACK);
                _events.CancelEvent(DontGoIntoTheLight::EVENT_DOC_CLEAR);
                _events.CancelEvent(DontGoIntoTheLight::EVENT_DOC_UP_TO_HIM);
                _playerGUID.Clear();
                continue;
            }

            switch (eventId)
            {
                case DontGoIntoTheLight::EVENT_DOC_THATS_HIM:
                    Talk(DontGoIntoTheLight::SAY_DOC_THATS_HIM, player);
                    _events.ScheduleEvent(DontGoIntoTheLight::EVENT_GIZMO_THOUGHT_DEAD, 6000);
                    break;
                case DontGoIntoTheLight::EVENT_GIZMO_THOUGHT_DEAD:
                    if (Creature* gizmo = me->FindNearestCreature(DontGoIntoTheLight::NPC_GEARGRINDER_GIZMO, 30.0f))
                        gizmo->AI()->Talk(DontGoIntoTheLight::SAY_GIZMO_THOUGHT_DEAD, player);
                    _events.ScheduleEvent(DontGoIntoTheLight::EVENT_DOC_STAY_BACK, 5000);
                    break;
                case DontGoIntoTheLight::EVENT_DOC_STAY_BACK:
                    Talk(DontGoIntoTheLight::SAY_DOC_STAY_BACK, player);
                    _events.ScheduleEvent(DontGoIntoTheLight::EVENT_DOC_CLEAR, 5000);
                    break;
                case DontGoIntoTheLight::EVENT_DOC_CLEAR:
                    Talk(DontGoIntoTheLight::SAY_DOC_CLEAR, player);
                    me->CastSpell(player, DontGoIntoTheLight::SPELL_JUMPER_CABLES, true);
                    _events.ScheduleEvent(DontGoIntoTheLight::EVENT_DOC_UP_TO_HIM, 5000);
                    break;
                case DontGoIntoTheLight::EVENT_DOC_UP_TO_HIM:
                    Talk(DontGoIntoTheLight::SAY_DOC_UP_TO_HIM, player);
                    _playerGUID.Clear();
                    break;
                default:
                    break;
            }
        }
    }

private:
    void LookForTheNextOne()
    {
        std::list<Player*> players;
        me->GetPlayerListInGrid(players, 15.0f);
        for (Player* player : players)
        {
            if (!player->IsAlive() || _seen.count(player->GetGUID()))
                continue;
            if (player->GetQuestStatus(DontGoIntoTheLight::QUEST_LIFE_SAVINGS) != QUEST_STATUS_REWARDED ||
                player->GetQuestStatus(DontGoIntoTheLight::QUEST_DONT_GO_INTO_THE_LIGHT) != QUEST_STATUS_NONE)
                continue;

            if (_seen.size() > 200)
                _seen.clear();
            _seen.insert(player->GetGUID());
            _playerGUID = player->GetGUID();
            Talk(DontGoIntoTheLight::SAY_DOC_GIZMO, player);
            _events.ScheduleEvent(DontGoIntoTheLight::EVENT_DOC_THATS_HIM, 6000);
            return;
        }
    }

    EventMap _events;
    ObjectGuid _playerGUID;
    std::set<ObjectGuid> _seen;
    uint32 _scanTimer;
};

/*######
## Quest 14021: Miner Troubles
##
## Foreman Dampwick sends his last Frightened Miner (35813) into the Kaja'mite Cavern with an ore cart; the goblin
## keeps the Smart Mining Monkeys off him while he works the Kaja'mite Ore deposits. The credit comes when he is done
## with the last one. A miner that dies is replaced by Dampwick on request (gossip, 68069).
######*/

namespace MinerTroubles
{
    enum
    {
        QUEST_MINER_TROUBLES            = 14021,
        NPC_FRIGHTENED_MINER            = 35813,
        NPC_ORE_CART                    = 35814,
        NPC_KILL_CREDIT                 = 35816,
        SPELL_ORE_CART_CHAIN            = 68122,

        SAY_START                       = 0,
        SAY_CAVE_PAINTINGS              = 1,
        SAY_FINAL_DEPOSIT               = 4,
        SAY_REACH_DEPOSIT               = 5,
        SAY_LEAVE_DEPOSIT               = 6,

        POINT_DEPOSIT                   = 1,
        POINT_LEAVE                     = 2,

        STATE_START                     = 0,
        STATE_MOVE                      = 1,
        STATE_MINE                      = 2,
        STATE_LEAVE                     = 3,

        START_TIME                      = 3000,
        MINE_TIME                       = 10000,
        LEG_TIME_MAX                    = 90000,
        LEAVE_TIME                      = 8000
    };

    // the spot of the last miner next to Foreman Dampwick, the first cave painting, the mouth of the cavern
    Position const MinerStart   = { 492.4184f, 2976.321f, 8.040207f, 4.80f };
    Position const CavePainting = { 567.0f,  2947.0f,  3.0f,  0.0f };
    Position const CavernMouth  = { 522.0f,  2967.0f,  8.0f,  0.0f };

    // the Kaja'mite Ore deposits (gameobject 195622) from the mouth of the cavern to its far end
    Position const Deposits[] =
    {
        { 577.785f, 2904.27f, -6.97f, 0.0f },
        { 601.269f, 2889.74f, -6.28f, 0.0f },
        { 607.663f, 2855.47f, -7.24f, 0.0f },
        { 668.467f, 2949.86f, -0.03f, 0.0f }
    };
    uint32 const DepositCount = sizeof(Deposits) / sizeof(Deposits[0]);

    // explicit way points per leg, taken from the walkable navmesh (map 648): leg 1 runs from the start along the ledge to
    // (512.7, 2966.8) and through the cavern mouth, never over the beach or the sea; each leg then ends on its deposit
    // leg 1, up to deposit 1
    Position const Leg1[] =
    {
        { 512.00f, 2976.13f, 8.59f, 0.0f },
        { 512.67f, 2966.80f, 10.06f, 0.0f },
        { 526.00f, 2963.87f, 8.19f, 0.0f },
        { 557.47f, 2932.93f, 1.62f, 0.0f },
        { 565.20f, 2933.33f, 1.09f, 0.0f },
        { 578.53f, 2957.20f, -1.31f, 0.0f },
        { 587.87f, 2961.73f, -2.38f, 0.0f },
        { 594.67f, 2960.00f, -3.44f, 0.0f },
        { 592.40f, 2944.00f, -6.38f, 0.0f },
        { 579.47f, 2918.93f, -6.24f, 0.0f }
    };
    // leg 2, up to deposit 2
    Position const Leg2[] =
    {
        { 577.73f, 2884.93f, -7.71f, 0.0f },
        { 592.53f, 2886.40f, -6.51f, 0.0f },
        { 597.33f, 2893.47f, -6.24f, 0.0f }
    };
    // leg 3, up to deposit 3
    Position const Leg3[] =
    {
        { 597.33f, 2893.47f, -6.24f, 0.0f },
        { 592.53f, 2886.40f, -6.51f, 0.0f },
        { 599.60f, 2880.00f, -5.98f, 0.0f },
        { 600.13f, 2870.53f, -5.71f, 0.0f },
        { 610.80f, 2858.67f, -6.24f, 0.0f }
    };
    // leg 4, up to deposit 4
    Position const Leg4[] =
    {
        { 612.93f, 2880.27f, -4.78f, 0.0f },
        { 625.73f, 2901.33f, -2.51f, 0.0f },
        { 629.33f, 2922.67f, -0.51f, 0.0f },
        { 652.80f, 2934.27f, 1.62f, 0.0f },
        { 661.33f, 2935.47f, 0.16f, 0.0f }
    };

    struct LegPath { Position const* points; uint32 count; };
    LegPath const Legs[] =
    {
        { Leg1, sizeof(Leg1) / sizeof(Leg1[0]) },
        { Leg2, sizeof(Leg2) / sizeof(Leg2[0]) },
        { Leg3, sizeof(Leg3) / sizeof(Leg3[0]) },
        { Leg4, sizeof(Leg4) / sizeof(Leg4[0]) }
    };

    void SummonMiner(Player* player)
    {
        if (player->GetQuestStatus(QUEST_MINER_TROUBLES) != QUEST_STATUS_INCOMPLETE)
            return;

        // one miner at a time
        std::list<Creature*> miners;
        player->GetCreatureListWithEntryInGrid(miners, NPC_FRIGHTENED_MINER, 300.0f);
        for (Creature* miner : miners)
            if (miner->IsAlive() && miner->IsSummon() && miner->ToTempSummon()->GetSummonerGUID() == player->GetGUID())
                return;

        player->SummonCreature(NPC_FRIGHTENED_MINER, MinerStart, TEMPSUMMON_TIMED_OR_CORPSE_DESPAWN, 900s);
    }
}

struct npc_lost_isles_frightened_miner : public ScriptedAI
{
    npc_lost_isles_frightened_miner(Creature* creature) : ScriptedAI(creature),
        _state(MinerTroubles::STATE_START), _deposit(0), _timer(MinerTroubles::START_TIME), _checkTimer(500), _saidPaintings(false) { }

    void IsSummonedBy(Unit* summoner) override
    {
        Player* player = summoner->ToPlayer();
        if (!player)
            return;

        _playerGUID = player->GetGUID();
        // keeps being updated while he walks away from the goblin
        me->setActive(true);
        // keeps the template faction (35, friendly to all): the Smart Mining Monkeys (faction 14) leave him alone, as in
        // the ref escort; taking the goblin's faction made them attack and kill the unescorted miner at deposit 1
        me->SetReactState(REACT_PASSIVE);
        me->SetWalk(false);

        if (Creature* cart = me->SummonCreature(MinerTroubles::NPC_ORE_CART, me->GetPositionX() - 1.5f, me->GetPositionY(), me->GetPositionZ(), me->GetOrientation(), TEMPSUMMON_MANUAL_DESPAWN))
        {
            _cartGUID = cart->GetGUID();
            cart->SetReactState(REACT_PASSIVE);
            cart->GetMotionMaster()->MoveFollow(me, 1.5f, float(M_PI));
            me->CastSpell(cart, MinerTroubles::SPELL_ORE_CART_CHAIN, true);
        }
    }

    void JustDied(Unit* killer) override
    {
        TC_LOG_INFO("scripts", "Miner Troubles: miner died in state {} (leg {}) at ({:.1f}, {:.1f}, {:.1f}), killer {}", uint32(_state), _deposit + 1,
            me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), killer ? killer->GetName() : "none");
        DespawnCart();
    }

    void OnDespawn() override
    {
        TC_LOG_INFO("scripts", "Miner Troubles: miner despawned in state {} (leg {}) at ({:.1f}, {:.1f}, {:.1f}), alive {}", uint32(_state), _deposit + 1,
            me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), me->IsAlive());
    }

    // no running back to Foreman Dampwick after a monkey: he goes on with his work
    void EnterEvadeMode(EvadeReason why) override
    {
        _EnterEvadeMode(why);
    }

    void UpdateAI(uint32 diff) override
    {
        if (_playerGUID.IsEmpty() || !me->IsAlive())
            return;

        if (_checkTimer <= diff)
        {
            _checkTimer = 500;

            Player* player = ObjectAccessor::GetPlayer(*me, _playerGUID);
            _legTime += 500;
            if (_state != MinerTroubles::STATE_LEAVE && (!player || player->GetQuestStatus(MinerTroubles::QUEST_MINER_TROUBLES) != QUEST_STATUS_INCOMPLETE))
            {
                // the quest was dropped or the goblin is gone
                TC_LOG_INFO("scripts", "Miner Troubles: leg {} despawn, {} (state {})", _deposit + 1, player ? "quest no longer incomplete" : "goblin not found", uint32(_state));
                DespawnCart();
                me->DespawnOrUnsummon();
                return;
            }

            if (_state == MinerTroubles::STATE_MOVE)
                Walk(player);
        }
        else
            _checkTimer -= diff;

        if (_timer > diff)
        {
            _timer -= diff;
            return;
        }

        Player* player = ObjectAccessor::GetPlayer(*me, _playerGUID);
        switch (_state)
        {
            case MinerTroubles::STATE_START:
                Talk(MinerTroubles::SAY_START, player);
                StartLeg();
                break;
            case MinerTroubles::STATE_MOVE:
                // did not get there: work where he stands
                StartMining(player);
                break;
            case MinerTroubles::STATE_MINE:
                me->SetEmoteState(EMOTE_ONESHOT_NONE);
                if (++_deposit >= MinerTroubles::DepositCount)
                {
                    // done: out on his own
                    _state = MinerTroubles::STATE_LEAVE;
                    _timer = MinerTroubles::LEAVE_TIME;
                    me->GetMotionMaster()->MovePoint(MinerTroubles::POINT_LEAVE, MinerTroubles::CavernMouth);
                }
                else
                {
                    Talk(MinerTroubles::SAY_LEAVE_DEPOSIT, player);
                    TC_LOG_INFO("scripts", "Miner Troubles: leg {} mining done, going on to leg {}", _deposit, _deposit + 1);
                    StartLeg();
                }
                break;
            case MinerTroubles::STATE_LEAVE:
                TC_LOG_INFO("scripts", "Miner Troubles: all deposits done, miner leaves the cavern and despawns");
                DespawnCart();
                me->DespawnOrUnsummon();
                _timer = 60000;
                break;
            default:
                break;
        }
    }

private:
    void StartLeg()
    {
        _state = MinerTroubles::STATE_MOVE;
        _timer = MinerTroubles::LEG_TIME_MAX;
        _wp = 0;
        _legTime = 0;
        TC_LOG_INFO("scripts", "Miner Troubles: leg {} start at ({:.1f}, {:.1f}, {:.1f}), {} way points", _deposit + 1, me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), MinerTroubles::Legs[_deposit].count);
        MoveOn();
    }

    // next way point of the leg, the deposit itself after the last one
    void MoveOn()
    {
        MinerTroubles::LegPath const& leg = MinerTroubles::Legs[_deposit];
        me->GetMotionMaster()->MovePoint(MinerTroubles::POINT_DEPOSIT, _wp < leg.count ? leg.points[_wp] : MinerTroubles::Deposits[_deposit]);
    }

    void Walk(Player* player)
    {
        if (!_saidPaintings && me->GetExactDist2d(&MinerTroubles::CavePainting) < 20.0f)
        {
            _saidPaintings = true;
            Talk(MinerTroubles::SAY_CAVE_PAINTINGS, player);
        }

        if (me->GetExactDist2d(&MinerTroubles::Deposits[_deposit]) < 4.0f)
            StartMining(player);
        else
        {
            MinerTroubles::LegPath const& leg = MinerTroubles::Legs[_deposit];
            if (_wp < leg.count && me->GetExactDist2d(&leg.points[_wp]) < 2.5f)
            {
                TC_LOG_DEBUG("scripts", "Miner Troubles: leg {} way point {}/{} reached at ({:.1f}, {:.1f}, {:.1f})", _deposit + 1, _wp + 1, leg.count, me->GetPositionX(), me->GetPositionY(), me->GetPositionZ());
                ++_wp;
                MoveOn();
            }
            else if (!me->isMoving())
                MoveOn();
        }
    }

    void StartMining(Player* player)
    {
        float const left = me->GetExactDist2d(&MinerTroubles::Deposits[_deposit]);
        TC_LOG_INFO("scripts", "Miner Troubles: leg {} {} at ({:.1f}, {:.1f}, {:.1f}) after {} ms, {:.1f} yd from the deposit", _deposit + 1,
            left < 4.0f ? "end" : "TIMEOUT", me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), _legTime, left);
        _state = MinerTroubles::STATE_MINE;
        _timer = MinerTroubles::MINE_TIME;
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        me->SetFacingTo(me->GetAngle(&MinerTroubles::Deposits[_deposit]));
        me->SetEmoteState(EMOTE_STATE_WORK_MINING);

        if (_deposit + 1 < MinerTroubles::DepositCount)
        {
            Talk(MinerTroubles::SAY_REACH_DEPOSIT, player);
            return;
        }

        Talk(MinerTroubles::SAY_FINAL_DEPOSIT, player);
        if (player)
            player->RewardPlayerAndGroupAtEvent(MinerTroubles::NPC_KILL_CREDIT, player);
    }

    void DespawnCart()
    {
        if (Creature* cart = ObjectAccessor::GetCreature(*me, _cartGUID))
            cart->DespawnOrUnsummon();
        _cartGUID.Clear();
    }

    ObjectGuid _playerGUID;
    ObjectGuid _cartGUID;
    uint8 _state;
    uint32 _deposit;
    uint32 _wp = 0;
    uint32 _legTime = 0;
    uint32 _timer;
    uint32 _checkTimer;
    bool _saidPaintings;
};

class quest_lost_isles_miner_troubles : public QuestScript
{
public:
    quest_lost_isles_miner_troubles() : QuestScript("quest_lost_isles_miner_troubles") { }

    void OnQuestStatusChange(Player* player, Quest const* /*quest*/, QuestStatus oldStatus, QuestStatus newStatus) override
    {
        if (newStatus == QUEST_STATUS_INCOMPLETE && oldStatus != QUEST_STATUS_INCOMPLETE)
            MinerTroubles::SummonMiner(player);
    }
};

// 68069 Miner Troubles: New Miner from Gossip ("Er, Dampwick, I need another miner....")
class spell_lost_isles_new_miner : public SpellScript
{
    PrepareSpellScript(spell_lost_isles_new_miner);

    void HandleAfterHit()
    {
        if (Player* player = GetHitPlayer())
            MinerTroubles::SummonMiner(player);
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_lost_isles_new_miner::HandleAfterHit);
    }
};

/*######
## Quest 14243: Warchief's Revenge
##
## Thrall turns the goblin into a Cyclone of the Elements (68408 summons the vehicle 36178, ride spell 68436) that he
## steers over the Alliance ships himself; its Lightning Strike (68445) slays the Alliance Sailors. With fifty of them
## dead the cyclone takes him to the Wild Overlook (quest script below).
######*/

namespace WarchiefsRevenge
{
    enum
    {
        QUEST_WARCHIEFS_REVENGE = 14243,
        NPC_CYCLONE             = 36178,
        MAP_LOST_ISLES          = 648
    };

    Position const WildOverlook = { 871.797f, 2768.51f, 119.17f, 0.0f };
}

// The cyclone is a vehicle whose passenger steers (VehicleSeat 5746): Vehicle::AddPassenger charms it (SetCharmedBy ->
// CreatureAI::OnCharmed disables the creature AI, Unit::UpdateCharmAI swaps in PossessedAI), so neither UpdateAI nor
// PassengerBoarded of a creature script runs while the goblin rides. The end of the ride is therefore driven from the
// quest: 50 sailors slain (COMPLETE) takes him to the Wild Overlook, dropping the quest (NONE) lets the storm go of him.
class CycloneExitEvent : public BasicEvent
{
public:
    CycloneExitEvent(Player* player, bool toOverlook) : _player(player), _toOverlook(toOverlook) { }

    bool Execute(uint64 /*time*/, uint32 /*diff*/) override
    {
        Unit* base = _player->GetVehicleBase();
        if (!base || base->GetEntry() != WarchiefsRevenge::NPC_CYCLONE)
            return true;

        Creature* cyclone = base->ToCreature();
        _player->ExitVehicle();
        if (cyclone)
            cyclone->DespawnOrUnsummon(1000);
        if (_toOverlook)
            _player->TeleportTo(WarchiefsRevenge::MAP_LOST_ISLES, WarchiefsRevenge::WildOverlook.GetPositionX(), WarchiefsRevenge::WildOverlook.GetPositionY(),
                WarchiefsRevenge::WildOverlook.GetPositionZ(), WarchiefsRevenge::WildOverlook.GetOrientation());
        return true;
    }

private:
    Player* _player;
    bool _toOverlook;
};

class quest_lost_isles_warchiefs_revenge : public QuestScript
{
public:
    quest_lost_isles_warchiefs_revenge() : QuestScript("quest_lost_isles_warchiefs_revenge") { }

    void OnQuestStatusChange(Player* player, Quest const* /*quest*/, QuestStatus /*oldStatus*/, QuestStatus newStatus) override
    {
        if (newStatus != QUEST_STATUS_COMPLETE && newStatus != QUEST_STATUS_NONE)
            return;

        Unit* base = player->GetVehicleBase();
        if (!base || base->GetEntry() != WarchiefsRevenge::NPC_CYCLONE)
            return;

        // not from inside the kill or quest handler that got us here
        player->m_Events.AddEvent(new CycloneExitEvent(player, newStatus == QUEST_STATUS_COMPLETE), player->m_Events.CalculateTime(500));
    }
};

// 68408 Warchief's Revenge: Quest Accept (from Thrall, on accept and when the goblin comes back without his cyclone)
class spell_lost_isles_warchiefs_revenge_accept : public SpellScript
{
    PrepareSpellScript(spell_lost_isles_warchiefs_revenge_accept);

    SpellCastResult CheckCast()
    {
        Player* player = GetCaster()->ToPlayer();
        if (!player || player->GetVehicle() || player->GetQuestStatus(WarchiefsRevenge::QUEST_WARCHIEFS_REVENGE) != QUEST_STATUS_INCOMPLETE)
            return SPELL_FAILED_DONT_REPORT;
        return SPELL_CAST_OK;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_lost_isles_warchiefs_revenge_accept::CheckCast);
    }
};

/*######
## Quest 14236: Weed Whacker
##
## The Weed Whacker (item 49108, spell 68211) is a toggle: the dummy effect starts the Weed Whacker aura (68212) while
## the quest is incomplete and removes it with the next use. The aura sets the channel vehicle (493), links the buff
## 68824 and ticks 68213 (200 damage and a short knock back in 7 yards) every 500 ms; the plants (Poison Spitter 35896,
## Strangle Vine 35995) carry kill credit 35897 for the objective "Deadly Jungle Plants mowed down".
######*/

namespace WeedWhacker
{
    enum
    {
        QUEST_WEED_WHACKER              = 14236,
        SPELL_WEED_WHACKER_AURA         = 68212,
        SPELL_WEED_WHACKER_BUFF         = 68824
    };
}

// 68211 Weed Whacker: toggles the Weed Whacker aura
class spell_lost_isles_weed_whacker : public SpellScript
{
    PrepareSpellScript(spell_lost_isles_weed_whacker);

    void HandleDummy(SpellEffIndex effIndex)
    {
        PreventHitDefaultEffect(effIndex);

        Player* player = GetCaster()->ToPlayer();
        if (!player)
            return;

        if (player->HasAura(WeedWhacker::SPELL_WEED_WHACKER_AURA))
        {
            player->RemoveAurasDueToSpell(WeedWhacker::SPELL_WEED_WHACKER_AURA);
            player->RemoveAurasDueToSpell(WeedWhacker::SPELL_WEED_WHACKER_BUFF);
            return;
        }

        if (player->GetQuestStatus(WeedWhacker::QUEST_WEED_WHACKER) != QUEST_STATUS_INCOMPLETE)
            return;

        player->CastSpell(player, WeedWhacker::SPELL_WEED_WHACKER_AURA, true);
        player->CastSpell(player, WeedWhacker::SPELL_WEED_WHACKER_BUFF, true);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_lost_isles_weed_whacker::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

/*######
## Quest 25110: Kaja'Cola Gives You IDEAS! (TM)
##
## The reward spell 73604 summons Assistant Greely (39199) as a guardian of the player (73603) and starts the aura
## 73607, which the zone casts again while the quest is rewarded (spell_area). The aura triggers the dummy 73631 on
## the Assistant Greely who stands in the Gallywix Labor Mine (38124, 12 yards): a player who has lost his own
## assistant (logout, death) gets her back there. She gives and takes the follow-up quests 25122 and 25123.
######*/

namespace KajaColaGivesYouIdeas
{
    enum
    {
        QUEST_KAJA_COLA_GIVES_YOU_IDEAS = 25110,
        NPC_ASSISTANT_GREELY_SUMMON     = 39199,
        SPELL_SUMMON_ASSISTANT_GREELY   = 73603
    };
}

// 73631 Kaja'Cola Gives You IDEAS! (TM): Dummy To Assistant Greely
class spell_kcgyi_assistant_greely : public SpellScript
{
    PrepareSpellScript(spell_kcgyi_assistant_greely);

    void HandleDummy(SpellEffIndex effIndex)
    {
        PreventHitDefaultEffect(effIndex);

        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!player || !player->IsAlive() || !GetHitUnit())
            return;

        if (player->GetQuestStatus(KajaColaGivesYouIdeas::QUEST_KAJA_COLA_GIVES_YOU_IDEAS) != QUEST_STATUS_REWARDED)
            return;

        // one assistant per player: the dummy may hit more than once, the summon is made at the first hit
        std::list<Creature*> minions;
        player->GetAllMinionsByEntry(minions, KajaColaGivesYouIdeas::NPC_ASSISTANT_GREELY_SUMMON);
        if (!minions.empty())
            return;

        player->CastSpell(player, KajaColaGivesYouIdeas::SPELL_SUMMON_ASSISTANT_GREELY, true);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_kcgyi_assistant_greely::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

/*######
## Quest 25251: Final Confrontation
##
## Thrall (39594) fights Trade Prince Gallywix (39582) on the terrace at the Gallywix Docks; the goblin arrives in the
## Ultimate Footbomb Uniform (39598) and helps. Thrall alone does not bring the Trade Prince down. Once a goblin has
## joined, Gallywix uses his spells and gives up instead of dying: the goblins who fought get the credit, he talks it
## out with Thrall and leaves. The reward spell 74916 takes the goblin out of the uniform.
######*/

namespace FinalConfrontation
{
    enum
    {
        QUEST_FINAL_CONFRONTATION       = 25251,
        NPC_THRALL                      = 39594,
        NPC_FOOTBOMB_UNIFORM            = 39598,

        SPELL_CALL_A_MEETING            = 81000,
        SPELL_DOWNSIZING                = 74003,
        SPELL_REVENUE_STREAM            = 74005,
        SPELL_UNLOAD_TOXIC_ASSETS       = 74000,
        SPELL_YOURE_FIRED               = 74004,

        FACTION_FRIENDLY                = 35,

        // Trade Prince Gallywix
        SAY_REVENUE_STREAM_1            = 0,
        SAY_AGGRO                       = 1,
        SAY_REVENUE_STREAM_2            = 2,
        SAY_TRAITOR                     = 3,
        SAY_TOXIC_ASSETS_1              = 4,
        SAY_DOWNSIZING_1                = 5,
        SAY_TOXIC_ASSETS_2              = 6,
        SAY_DOWNSIZING_2                = 7,
        SAY_UNCLE                       = 8,
        SAY_BEATEN                      = 9,
        SAY_YOUR_GOBLIN                 = 10,
        SAY_AS_YOU_SAY                  = 11,

        // Thrall
        SAY_THRALL_THINKS               = 0,
        SAY_THRALL_REMAIN               = 1,
        SAY_THRALL_REPRESENTATIVE       = 2,
        SAY_THRALL_NEW_HOME             = 3,

        EVENT_DOWNSIZING                = 1,
        EVENT_REVENUE_STREAM,
        EVENT_UNLOAD_TOXIC_ASSETS,
        EVENT_YOURE_FIRED,
        EVENT_CALL_A_MEETING,
        EVENT_OUTRO_BEATEN,
        EVENT_OUTRO_YOUR_GOBLIN,
        EVENT_OUTRO_THRALL_THINKS,
        EVENT_OUTRO_THRALL_REMAIN,
        EVENT_OUTRO_THRALL_REPRESENTATIVE,
        EVENT_OUTRO_THRALL_NEW_HOME,
        EVENT_OUTRO_AS_YOU_SAY,
        EVENT_OUTRO_LEAVE,

        CHECK_TIME                      = 1000
    };

    const float YELL_RANGE = 45.0f;
    const float FIGHT_RANGE = 60.0f;
}

struct npc_lost_isles_gallywix_final : public ScriptedAI
{
    npc_lost_isles_gallywix_final(Creature* creature) : ScriptedAI(creature),
        _engaged(false), _surrendered(false), _surrenderPending(false), _yelled(false), _checkTimer(FinalConfrontation::CHECK_TIME) { }

    void Reset() override
    {
        _events.Reset();
        _engaged = false;
        _surrendered = false;
        _surrenderPending = false;
        _yelled = false;
        _checkTimer = FinalConfrontation::CHECK_TIME;
        me->RestoreFaction();
        me->RemoveFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC);
        me->SetReactState(REACT_AGGRESSIVE);
    }

    void MoveInLineOfSight(Unit* who) override
    {
        if (_surrendered)
            return;

        ScriptedAI::MoveInLineOfSight(who);
    }

    void DamageTaken(Unit* attacker, uint32& damage) override
    {
        if (_surrendered)
        {
            damage = 0;
            return;
        }

        if (!_engaged && attacker && attacker != me)
            if (Player* player = attacker->GetCharmerOrOwnerPlayerOrPlayerItself())
                Engage(player);

        // Thrall alone does not bring him down
        if (!_engaged)
        {
            damage = 0;
            return;
        }

        if (damage >= me->GetHealth())
        {
            // he gives up instead of dying; the rest follows at the next update, outside the damage handling
            damage = me->GetHealth() > 1 ? me->GetHealth() - 1 : 0;
            _surrendered = true;
            _surrenderPending = true;
        }
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_surrendered)
            return;

        ScriptedAI::EnterEvadeMode(why);
    }

    void UpdateAI(uint32 diff) override
    {
        if (_surrenderPending)
        {
            _surrenderPending = false;
            Surrender();
        }

        if (_surrendered)
        {
            // a spell that was already under way may have put him back in combat
            if (me->IsInCombat())
                StopFighting();

            _events.Update(diff);
            while (uint32 eventId = _events.ExecuteEvent())
                Outro(eventId);
            return;
        }

        if (_checkTimer <= diff)
        {
            _checkTimer = FinalConfrontation::CHECK_TIME;
            Check();
        }
        else
            _checkTimer -= diff;

        if (!UpdateVictim())
            return;

        if (_engaged)
        {
            _events.Update(diff);

            if (me->HasUnitState(UNIT_STATE_CASTING))
                return;

            if (uint32 eventId = _events.ExecuteEvent())
            {
                Unit* victim = me->GetVictim();
                switch (eventId)
                {
                    case FinalConfrontation::EVENT_DOWNSIZING:
                        Talk(urand(0, 1) ? FinalConfrontation::SAY_DOWNSIZING_1 : FinalConfrontation::SAY_DOWNSIZING_2, victim);
                        DoCastVictim(FinalConfrontation::SPELL_DOWNSIZING);
                        _events.ScheduleEvent(FinalConfrontation::EVENT_DOWNSIZING, urand(32000, 36000));
                        break;
                    case FinalConfrontation::EVENT_REVENUE_STREAM:
                        Talk(urand(0, 1) ? FinalConfrontation::SAY_REVENUE_STREAM_1 : FinalConfrontation::SAY_REVENUE_STREAM_2, victim);
                        DoCastVictim(FinalConfrontation::SPELL_REVENUE_STREAM);
                        _events.ScheduleEvent(FinalConfrontation::EVENT_REVENUE_STREAM, urand(20000, 35000));
                        break;
                    case FinalConfrontation::EVENT_UNLOAD_TOXIC_ASSETS:
                        Talk(urand(0, 1) ? FinalConfrontation::SAY_TOXIC_ASSETS_1 : FinalConfrontation::SAY_TOXIC_ASSETS_2, victim);
                        DoCastVictim(FinalConfrontation::SPELL_UNLOAD_TOXIC_ASSETS);
                        _events.ScheduleEvent(FinalConfrontation::EVENT_UNLOAD_TOXIC_ASSETS, urand(25000, 40000));
                        break;
                    case FinalConfrontation::EVENT_YOURE_FIRED:
                        DoCastVictim(FinalConfrontation::SPELL_YOURE_FIRED);
                        _events.ScheduleEvent(FinalConfrontation::EVENT_YOURE_FIRED, urand(17000, 20000));
                        break;
                    case FinalConfrontation::EVENT_CALL_A_MEETING:
                        DoCastAOE(FinalConfrontation::SPELL_CALL_A_MEETING);
                        _events.ScheduleEvent(FinalConfrontation::EVENT_CALL_A_MEETING, urand(30000, 40000));
                        break;
                    default:
                        break;
                }
                return;
            }
        }

        DoMeleeAttackIfReady();
    }

private:
    Creature* GetThrall() const
    {
        return me->FindNearestCreature(FinalConfrontation::NPC_THRALL, FinalConfrontation::FIGHT_RANGE, true);
    }

    // a goblin, his uniform or anything else of his that is on the threat list and still around
    bool HasGoblinAttacker() const
    {
        for (ThreatReference const* ref : me->GetThreatManager().GetUnsortedThreatList())
            if (Unit* victim = ref->GetVictim())
                if (victim->IsAlive() && victim->GetCharmerOrOwnerPlayerOrPlayerItself() && me->IsWithinDistInMap(victim, FinalConfrontation::FIGHT_RANGE))
                    return true;

        return false;
    }

    void Engage(Player* player)
    {
        _engaged = true;
        _yelled = true;
        Talk(FinalConfrontation::SAY_AGGRO, player);

        _events.Reset();
        _events.ScheduleEvent(FinalConfrontation::EVENT_REVENUE_STREAM, urand(1000, 3000));
        _events.ScheduleEvent(FinalConfrontation::EVENT_UNLOAD_TOXIC_ASSETS, urand(4000, 5800));
        _events.ScheduleEvent(FinalConfrontation::EVENT_DOWNSIZING, urand(6000, 7000));
        _events.ScheduleEvent(FinalConfrontation::EVENT_YOURE_FIRED, 8000);
        _events.ScheduleEvent(FinalConfrontation::EVENT_CALL_A_MEETING, urand(14000, 18000));

        if (Creature* thrall = GetThrall())
            if (!thrall->GetVictim() && thrall->IsAIEnabled)
                thrall->AI()->AttackStart(me);
    }

    void Check()
    {
        // the yell for a goblin who comes for the quest
        bool questGoblin = false;
        std::list<Player*> players;
        me->GetPlayerListInGrid(players, FinalConfrontation::YELL_RANGE);
        for (Player* player : players)
        {
            if (player->IsAlive() && player->GetQuestStatus(FinalConfrontation::QUEST_FINAL_CONFRONTATION) == QUEST_STATUS_INCOMPLETE)
            {
                questGoblin = true;
                if (!_yelled && !_engaged)
                    Talk(FinalConfrontation::SAY_TRAITOR, player);
                break;
            }
        }
        _yelled = questGoblin || _engaged;

        bool goblin = HasGoblinAttacker();
        if (!_engaged && goblin)
        {
            for (ThreatReference const* ref : me->GetThreatManager().GetUnsortedThreatList())
            {
                Unit* victim = ref->GetVictim();
                Player* player = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
                if (player)
                {
                    Engage(player);
                    break;
                }
            }
        }
        else if (_engaged && !goblin)
        {
            // the goblins are gone: back to the stand-off with Thrall
            _engaged = false;
            _events.Reset();
            me->SetFullHealth();
        }

        if (!_engaged)
            if (Creature* thrall = GetThrall())
                if (thrall->GetHealth() < thrall->GetMaxHealth())
                    thrall->SetFullHealth();
    }

    void StopFighting()
    {
        me->AttackStop();
        me->GetThreatManager().RemoveMeFromThreatLists();
        me->GetThreatManager().ClearAllThreat();
        me->CombatStop(true);
    }

    void Surrender()
    {
        _engaged = false;
        _events.Reset();

        // credit for every goblin who fought, on foot or in the uniform
        std::vector<Player*> goblins;
        for (ThreatReference const* ref : me->GetThreatManager().GetUnsortedThreatList())
        {
            Unit* victim = ref->GetVictim();
            Player* player = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
            if (player && std::find(goblins.begin(), goblins.end(), player) == goblins.end())
                goblins.push_back(player);
        }

        me->InterruptNonMeleeSpells(false);
        me->RemoveAurasDueToSpell(FinalConfrontation::SPELL_UNLOAD_TOXIC_ASSETS);
        me->RemoveAurasDueToSpell(FinalConfrontation::SPELL_REVENUE_STREAM);
        me->SetFaction(FinalConfrontation::FACTION_FRIENDLY);
        me->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC);
        me->SetReactState(REACT_PASSIVE);
        StopFighting();
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MoveIdle();
        me->StopMoving();

        for (Player* player : goblins)
            player->KilledMonsterCredit(me->GetEntry());

        if (Creature* thrall = GetThrall())
        {
            if (thrall->IsAIEnabled)
                thrall->AI()->EnterEvadeMode();
            me->SetFacingToObject(thrall);
        }

        Talk(FinalConfrontation::SAY_UNCLE);
        _events.ScheduleEvent(FinalConfrontation::EVENT_OUTRO_BEATEN, 6000);
    }

    void ThrallTalk(uint8 id)
    {
        if (Creature* thrall = GetThrall())
            if (thrall->IsAIEnabled)
                thrall->AI()->Talk(id, me);
    }

    void Outro(uint32 eventId)
    {
        switch (eventId)
        {
            case FinalConfrontation::EVENT_OUTRO_BEATEN:
                Talk(FinalConfrontation::SAY_BEATEN);
                _events.ScheduleEvent(FinalConfrontation::EVENT_OUTRO_YOUR_GOBLIN, 10000);
                break;
            case FinalConfrontation::EVENT_OUTRO_YOUR_GOBLIN:
                if (Creature* thrall = GetThrall())
                    me->SetFacingToObject(thrall);
                Talk(FinalConfrontation::SAY_YOUR_GOBLIN);
                _events.ScheduleEvent(FinalConfrontation::EVENT_OUTRO_THRALL_THINKS, 6000);
                break;
            case FinalConfrontation::EVENT_OUTRO_THRALL_THINKS:
                ThrallTalk(FinalConfrontation::SAY_THRALL_THINKS);
                _events.ScheduleEvent(FinalConfrontation::EVENT_OUTRO_THRALL_REMAIN, 5000);
                break;
            case FinalConfrontation::EVENT_OUTRO_THRALL_REMAIN:
                ThrallTalk(FinalConfrontation::SAY_THRALL_REMAIN);
                _events.ScheduleEvent(FinalConfrontation::EVENT_OUTRO_THRALL_REPRESENTATIVE, 7000);
                break;
            case FinalConfrontation::EVENT_OUTRO_THRALL_REPRESENTATIVE:
                ThrallTalk(FinalConfrontation::SAY_THRALL_REPRESENTATIVE);
                _events.ScheduleEvent(FinalConfrontation::EVENT_OUTRO_THRALL_NEW_HOME, 11000);
                break;
            case FinalConfrontation::EVENT_OUTRO_THRALL_NEW_HOME:
                ThrallTalk(FinalConfrontation::SAY_THRALL_NEW_HOME);
                _events.ScheduleEvent(FinalConfrontation::EVENT_OUTRO_AS_YOU_SAY, 9000);
                break;
            case FinalConfrontation::EVENT_OUTRO_AS_YOU_SAY:
                Talk(FinalConfrontation::SAY_AS_YOU_SAY);
                _events.ScheduleEvent(FinalConfrontation::EVENT_OUTRO_LEAVE, 8000);
                break;
            case FinalConfrontation::EVENT_OUTRO_LEAVE:
                // comes back as the Trade Prince who still has to be dealt with (spawn time of the spawn)
                me->DespawnOrUnsummon();
                // the spawn time counts from the moment he leaves: a forced despawn adds the corpse time of an elite (5 minutes) on top
                me->SetRespawnTime(me->GetRespawnDelay());
                me->SaveRespawnTime();
                break;
            default:
                break;
        }
    }

    EventMap _events;
    bool _engaged;
    bool _surrendered;
    bool _surrenderPending;
    bool _yelled;
    uint32 _checkTimer;
};

// 74916 - Final Confrontation: Quest Complete
class spell_lost_isles_final_confrontation_complete : public SpellScript
{
    PrepareSpellScript(spell_lost_isles_final_confrontation_complete);

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        Unit* target = GetHitUnit();
        if (!target)
            return;

        Creature* uniform = target->GetVehicleCreatureBase();
        if (!uniform || uniform->GetEntry() != FinalConfrontation::NPC_FOOTBOMB_UNIFORM)
            return;

        target->ExitVehicle();
        uniform->DespawnOrUnsummon(500);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_lost_isles_final_confrontation_complete::HandleScript, EFFECT_1, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

void AddSC_lost_isles()
{
    new creature_script<npc_lost_isles_doc_zapnozzle>("npc_lost_isles_doc_zapnozzle");
    new creature_script<npc_lost_isles_frightened_miner>("npc_lost_isles_frightened_miner");
    new quest_lost_isles_miner_troubles();
    new spell_script<spell_lost_isles_new_miner>("spell_lost_isles_new_miner");
    new quest_lost_isles_warchiefs_revenge();
    new spell_script<spell_lost_isles_warchiefs_revenge_accept>("spell_lost_isles_warchiefs_revenge_accept");
    new spell_script<spell_lost_isles_weed_whacker>("spell_lost_isles_weed_whacker");
    new spell_script<spell_kcgyi_assistant_greely>("spell_kcgyi_assistant_greely");
    new creature_script<npc_lost_isles_gallywix_final>("npc_lost_isles_gallywix_final");
    new spell_script<spell_lost_isles_final_confrontation_complete>("spell_lost_isles_final_confrontation_complete");
}
