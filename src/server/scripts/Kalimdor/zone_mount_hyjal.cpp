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
#include "Vehicle.h"
#include "AchievementMgr.h"
#include "CombatAI.h"
#include "Random.h"

enum Spells
{
    // Garr
    SPELL_ANTIMAGIC_PULSE   = 93506,
    SPELL_MAGMA_SHACKLES    = 93507,
    SPELL_MASSIVE_ERUPTION  = 93508,

    // Firesworn
    SPELL_ERUPTION          = 93512,
    SPELL_IMMOLATE          = 93663,

    // Misc
    SPELL_EMERALD_DREAM_EFF = 75243,
};

enum eQuests
{
    QUEST_THROUGH_THE_DREAM = 25325,
};

enum Events
{
    // Garr
    EVENT_MAGMA_SHACKLES    = 1,
    EVENT_MASSIVE_ERUPTION  = 2,
    EVENT_ANTIMAGIC_PULSE   = 3,

    // Firesworn
    EVENT_IMMOLATE          = 4,
};

class npc_garr : public CreatureScript
{
    public:
        npc_garr() : CreatureScript("npc_garr") { }

        struct npc_garrAI : public ScriptedAI
        {
            npc_garrAI(Creature* creature) : ScriptedAI(creature)
            {
                me->ApplySpellImmune(0, IMMUNITY_EFFECT, SPELL_EFFECT_KNOCK_BACK, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_GRIP, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_STUN, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_FEAR, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_ROOT, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_FREEZE, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_POLYMORPH, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_HORROR, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_SAPPED, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_CHARM, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_DISORIENTED, true);
                me->ApplySpellImmune(0, IMMUNITY_STATE, SPELL_AURA_MOD_CONFUSE, true);
            }
            
            EventMap events;

            void Reset() override
            {
                me->setActive(true);
                events.Reset();
            }

            void JustEngagedWith(Unit* /*who*/) override
            {
                events.ScheduleEvent(EVENT_MAGMA_SHACKLES, 30000);
                events.ScheduleEvent(EVENT_MASSIVE_ERUPTION, 32000);
                events.ScheduleEvent(EVENT_ANTIMAGIC_PULSE, urand(12000, 16000));
            }

            void UpdateAI(uint32 diff) override
            {
                if (!UpdateVictim())
                    return;
                
                events.Update(diff);

                if (me->HasUnitState(UNIT_STATE_CASTING))
                    return;
                
                if (uint32 eventId = events.ExecuteEvent())
                {
                    switch (eventId)
                    {
                        case EVENT_MAGMA_SHACKLES:
                            DoCastAOE(SPELL_MAGMA_SHACKLES);
                            events.ScheduleEvent(EVENT_MAGMA_SHACKLES, 30000);
                            break;
                        case EVENT_MASSIVE_ERUPTION:
                            DoCastAOE(SPELL_MASSIVE_ERUPTION);
                            events.ScheduleEvent(EVENT_MASSIVE_ERUPTION, 30000);
                            break;
                        case EVENT_ANTIMAGIC_PULSE:
                            if (Unit* pTarget = SelectTarget(SELECT_TARGET_RANDOM, 0, 0.0f, true))
                                DoCast(pTarget, SPELL_ANTIMAGIC_PULSE);
                            events.ScheduleEvent(EVENT_ANTIMAGIC_PULSE, urand(12000, 16000));
                            break;
                    }
                }

                DoMeleeAttackIfReady();
            }
        };

        CreatureAI* GetAI(Creature* creature) const override
        {
            return new npc_garrAI(creature);
        }
};

class npc_garr_firesworn : public CreatureScript
{
    public:
        npc_garr_firesworn() : CreatureScript("npc_garr_firesworn") { }

        struct npc_garr_fireswornAI : public ScriptedAI
        {
            npc_garr_fireswornAI(Creature* creature) : ScriptedAI(creature)
            {
                me->ApplySpellImmune(0, IMMUNITY_EFFECT, SPELL_EFFECT_KNOCK_BACK, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_GRIP, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_STUN, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_FEAR, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_ROOT, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_FREEZE, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_POLYMORPH, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_HORROR, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_SAPPED, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_CHARM, true);
                me->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_DISORIENTED, true);
                me->ApplySpellImmune(0, IMMUNITY_STATE, SPELL_AURA_MOD_CONFUSE, true);
            }
            
            EventMap events;

            void Reset() override
            {
                events.Reset();
            }

            void JustEngagedWith(Unit* /*who*/) override
            {
                events.ScheduleEvent(EVENT_IMMOLATE, urand(5000, 7000));
            }

            void JustDied(Unit* /*killer*/) override
            {
                DoCastAOE(SPELL_ERUPTION);
            }

            void UpdateAI(uint32 diff) override
            {
                if (!UpdateVictim())
                    return;
                
                events.Update(diff);
                
                if (me->HasUnitState(UNIT_STATE_CASTING))
                    return;
                
                if (uint32 eventId = events.ExecuteEvent())
                {
                    switch (eventId)
                    {
                        case EVENT_IMMOLATE:
                            DoCast(me->GetVictim(), SPELL_IMMOLATE);
                            events.ScheduleEvent(EVENT_IMMOLATE, urand(10000, 14000));
                            break;
                    }
                }
                DoMeleeAttackIfReady();
            }   
        };

        CreatureAI* GetAI(Creature* creature) const override
        {
            return new npc_garr_fireswornAI(creature);
        }
};

/* class npc_lycanthoth : public CreatureScript
{
    public:
        npc_lycanthoth() : CreatureScript("npc_lycanthoth") { }

        struct npc_lycanthothAI : public ScriptedAI
        {
            npc_lycanthothAI(Creature* creature) : ScriptedAI(creature) { }

            void JustDied(Unit* killer) override
            {
                Unit* originalKiller = killer->GetCharmerOrOwnerOrSelf();
                if (originalKiller && (originalKiller->GetTypeId() == TYPEID_PLAYER))
                    killer->CastSpell(killer, (originalKiller->ToPlayer()->GetTeamId() == TEAM_HORDE ? 74077 : 74078), true);
            } 
        };

        CreatureAI* GetAI(Creature* creature) const override
        {
            return new npc_lycanthothAI(creature);
        }
}; */

class npc_marion_wormswing : public CreatureScript
{
    public:
        npc_marion_wormswing() : CreatureScript("npc_marion_wormswing") { }

        struct npc_marion_wormswingAI : public ScriptedAI
        {
            npc_marion_wormswingAI(Creature* creature) : ScriptedAI(creature) { }

            void DamageTaken(Unit* attacker, uint32& damage) override
            {
                if (damage > me->GetHealth() || me->HealthBelowPct(50) || me->HealthBelowPctDamaged(50, damage))
                {
                    if (Player* owner = attacker->GetCharmerOrOwnerPlayerOrPlayerItself())
                        if (owner->GetQuestStatus(25731) == QUEST_STATUS_INCOMPLETE)
                        {
                            owner->KilledMonsterCredit(41169, ObjectGuid::Empty);
                            owner->KilledMonsterCredit(41170, ObjectGuid::Empty);
                        }
                    me->SetFaction(35);
                    me->DespawnOrUnsummon(5000);
                }
            }
        };

        CreatureAI* GetAI(Creature* creature) const override
        {
            return new npc_marion_wormswingAI(creature);
        }
};

/* class go_harpy_signal_fire : public GameObjectScript
{
    public:
        go_harpy_signal_fire() : GameObjectScript("go_harpy_signal_fire") { }

        bool OnGossipHello(Player* player, GameObject* go) override
        {
            if (!go->FindNearestCreature(41112, 100.0f) && player->GetQuestStatus(25731) == QUEST_STATUS_INCOMPLETE)
                go->SummonCreature(41112, player->GetPositionX(), player->GetPositionY(), player->GetPositionZ(), player->GetOrientation(), TEMPSUMMON_TIMED_DESPAWN, 60000ms);
            return false;
        }
}; */

enum TrampolineSpells
{
    TRAMPOLINE_BOUNCE_1             = 79024,
    TRAMPOLINE_BOUNCE_2             = 79040,
    TRAMPOLINE_BOUNCE_3             = 79043,
    TRAMPOLINE_BOUNCE_4             = 79044,
    TRAMPOLINE_BOUNCE_5             = 79046,
    BOUNCE_ACHIEVEMENT_APPLY_AURA   = 95531,
};

class npc_soft_target : public CreatureScript
{
    public:
        npc_soft_target() : CreatureScript("npc_soft_target") { }

        struct npc_soft_targetAI : public ScriptedAI
        {
            npc_soft_targetAI(Creature* creature) : ScriptedAI(creature)
            {
                timer = 0;
                clearTimer = 0;
            }

            void UpdateAI(uint32 diff) override
            {
                if (timer <= diff)
                {
                    std::list<Player*> players;
                    Trinity::AnyPlayerInObjectRangeCheck check(me, 10.0f);
                    Trinity::PlayerListSearcher<Trinity::AnyPlayerInObjectRangeCheck> searcher(me, players, check);
                    me->VisitNearbyWorldObject(10.0f, searcher);

                    for (std::list<Player*>::iterator itr = players.begin(); itr != players.end(); ++itr)
                    {
                        if (Player* player = *itr)
                        {
                            if (player->IsFalling() || me->GetExactDist2d(player) > 2.5f || player->GetPositionZ() > 1366.0f)
                                continue;

                            std::map<uint64, uint32>::const_iterator itr = immunityTime.find(player->GetGUID());
                            if (itr != immunityTime.end() && getMSTime() < itr->second)
                                continue;

                            DoCast(player, BOUNCE_ACHIEVEMENT_APPLY_AURA, true);
                            DoCast(player, RAND(TRAMPOLINE_BOUNCE_1, TRAMPOLINE_BOUNCE_2, TRAMPOLINE_BOUNCE_3, TRAMPOLINE_BOUNCE_4, TRAMPOLINE_BOUNCE_5), true);
                            immunityTime[player->GetGUID()] = getMSTime() + 1000;
                        }
                    }

                    timer = 300;
                    clearTimer = 60000;
                }
                else
                    timer -= diff;

                if (clearTimer)
                {
                    if (clearTimer <= diff)
                    {
                        immunityTime.clear();
                        clearTimer = 0;
                    }
                    else
                        clearTimer -= diff;
                }
            }

        private:
            uint32 timer, clearTimer;
            std::map<uint64, uint32> immunityTime;
        };

        CreatureAI* GetAI(Creature* creature) const override
        {
            return new npc_soft_targetAI(creature);
        }
};

enum AngryLittleSquirrelEnums
{
    SPELL_ANGRY_LITTLE_ACORN = 96514,
};

class npc_angry_little_squirrel : public CreatureScript
{
    public:
        npc_angry_little_squirrel() : CreatureScript("npc_angry_little_squirrel") { }

        struct npc_angry_little_squirrelAI : public ScriptedAI
        {
            npc_angry_little_squirrelAI(Creature* creature) : ScriptedAI(creature), timer(0) { }

            void UpdateAI(uint32 diff) override
            {
                if (timer <= diff)
                {
                    std::list<Player*> players;
                    Trinity::AnyPlayerInObjectRangeCheck check(me, 10.0f);
                    Trinity::PlayerListSearcher<Trinity::AnyPlayerInObjectRangeCheck> searcher(me, players, check);
                    me->VisitNearbyWorldObject(10.0f, searcher);

                    std::list<Unit*> enemies;

                    for (std::list<Player*>::iterator itr = players.begin(); itr != players.end(); ++itr)
                        if (Player* player = *itr)
                            if (player->IsInCombat())
                                for (auto const& threatEntry : player->GetThreatManager().GetThreatenedByMeList())
                                    if (Unit* enemy = threatEntry.second->GetOwner())
                                        if (enemy->GetTypeId() == TYPEID_UNIT && me->IsValidAttackTarget(enemy))
                                            enemies.push_back(enemy);

                    if (!enemies.empty())
                    {
                        if (Unit* target = Trinity::Containers::SelectRandomContainerElement(enemies))
                        {
                            me->SetFacingToObject(target);
                            DoCast(target, SPELL_ANGRY_LITTLE_ACORN);
                        }
                    }

                    timer = 5000;
                }
                else
                    timer -= diff;
            }

        private:
            uint32 timer;
        };

        CreatureAI* GetAI(Creature* creature) const override
        {
            return new npc_angry_little_squirrelAI(creature);
        }
};

class npc_wings_of_aviana : public CreatureScript
{
    public:
        npc_wings_of_aviana() : CreatureScript("npc_wings_of_aviana") { }

        struct npc_wings_of_avianaAI : public VehicleAI
        {
            npc_wings_of_avianaAI(Creature* creature) : VehicleAI(creature) { }

            void PassengerBoarded(Unit* who, int8 seatId, bool boarded) override
            {
                me->SetSpeed(MOVE_FLIGHT, me->GetSpeedRate(MOVE_RUN));
            }
        };

        CreatureAI* GetAI(Creature* creature) const override
        {
            return new npc_wings_of_avianaAI(creature);
        }
};

enum FlamewakerSentinelEnums
{
    SPELL_GRABBED           = 98169,
    NPC_WAVE_GENESIS_BUNNY  = 53099,
    POINT_LAVA              = 1,
};

class npc_flamewaker_sentinel : public CreatureScript
{
    public:
        npc_flamewaker_sentinel() : CreatureScript("npc_flamewaker_sentinel") { }

        struct npc_flamewaker_sentinelAI : public ScriptedAI
        {
            npc_flamewaker_sentinelAI(Creature* creature) : ScriptedAI(creature)
            {
                timer = 5000;
                me->SetReactState(REACT_DEFENSIVE);
            }

            void MovementInform(uint32 type, uint32 pointId) override
            {
                if (type == POINT_MOTION_TYPE && pointId == POINT_LAVA && me->GetVehicleKit())
                {
                    timer = 30000;
                    if (Unit* passenger = me->GetVehicleKit()->GetPassenger(0))
                        passenger->ExitVehicle(GetClosestCreatureWithEntry(me, NPC_WAVE_GENESIS_BUNNY, 50.0f));

                    me->SetWalk(false);
                    if (me->GetVictim())
                        me->GetMotionMaster()->MoveChase(me->GetVictim());
                }
            }

            void UpdateAI(uint32 diff) override
            {
                if (!UpdateVictim())
                    return;

                if (timer <= diff)
                {
                    if (roll_chance_i(50))
                    {
                        timer = 60000;
                        std::list<Unit*> targets;
                        SelectTargetList(targets, 2, SELECT_TARGET_TOPAGGRO);
                        if (targets.size() >= 2)
                        {
                            if (Unit* target = targets.front())
                            {
                                target->CastSpell(me, SPELL_GRABBED, true);
                                if (Unit* bunny = GetClosestCreatureWithEntry(me, NPC_WAVE_GENESIS_BUNNY, 50.0f))
                                {
                                    float x, y, z;
                                    bunny->GetNearPoint(me, x, y, z, 2.5f, bunny->GetAngle(me));
                                    z += 5;
                                    me->UpdateAllowedPositionZ(x, y, z);
                                    me->SetWalk(true);
                                    me->GetMotionMaster()->MovePoint(POINT_LAVA, x, y, z, false);
                                    timer = 70000;
                                }
                            }
                        }
                    }
                    else
                        timer = 30000;
                }
                else
                    timer -= diff;

                if (me->GetVictim() && !me->GetVictim()->HasAura(SPELL_GRABBED))
                    DoMeleeAttackIfReady();
            }

        private:
            uint32 timer;
        };

        CreatureAI* GetAI(Creature* creature) const override
        {
            return new npc_flamewaker_sentinelAI(creature);
        }
};

class npc_flame_lieutenant : public CreatureScript
{
    public:
        npc_flame_lieutenant() : CreatureScript("npc_flame_lieutenant") { }

        struct npc_flame_lieutenantAI : public ScriptedAI
        {
            npc_flame_lieutenantAI(Creature* creature) : ScriptedAI(creature)
            {
                me->SetReactState(REACT_DEFENSIVE);
            }

            // TODO someday: The rest of the AI
        };

        CreatureAI* GetAI(Creature* creature) const override
        {
            return new npc_flame_lieutenantAI(creature);
        }
};

enum MorthisWhisperwingEnums
{
    QUEST_FIRE_IN_THE_SKIES     = 29290,
    NPC_FLAMEWAKER_CENTURION    = 53308,
    NPC_CINDERWEB_MATRIARCH     = 53479,
    NPC_MOLTEN_LORD             = 53310,
    SPELL_RAGEPYRE              = 101098,
    SPELL_FLASHFIRE             = 101099,
    SPELL_HEATFLAYER            = 101101,
    SPELL_BLAZEFURY             = 101097,
    SPELL_HATESPARK             = 101100,
    SPELL_SINGESLAYER           = 101103,
};

class npc_morthis_whisperwing : public CreatureScript
{
    public:
        npc_morthis_whisperwing() : CreatureScript("npc_morthis_whisperwing") { }

        bool OnQuestAccept(Player* player, Creature* creature, Quest const* quest) override
        {
            if (!player || !creature || !quest || quest->GetQuestId() != QUEST_FIRE_IN_THE_SKIES)
                return false;

            for (uint32 i = 0; i < 100; ++i)
                player->KilledMonsterCredit(NPC_FLAMEWAKER_CENTURION, ObjectGuid::Empty);
            for (uint32 i = 0; i < 40; ++i)
                player->KilledMonsterCredit(NPC_CINDERWEB_MATRIARCH, ObjectGuid::Empty);
            for (uint32 i = 0; i < 3; ++i)
                player->KilledMonsterCredit(NPC_MOLTEN_LORD, ObjectGuid::Empty);

            player->CastSpell(player, SPELL_RAGEPYRE, true);
            player->CastSpell(player, SPELL_FLASHFIRE, true);
            player->CastSpell(player, SPELL_HEATFLAYER, true);
            player->CastSpell(player, SPELL_BLAZEFURY, true);
            player->CastSpell(player, SPELL_HATESPARK, true);
            player->CastSpell(player, SPELL_SINGESLAYER, true);

            return true;
        }
};

enum q25464
{
    QUEST_THE_RETUN_OF_BARON_GEDDON = 25464,
    OBJECTIVE_BARON_GEDDON_WEAKENED = 266276,

    SPELL_INFERNO                   = 74813,
    SPELL_WEAKENING                 = 75192,
    SPELL_LIVING_BOMB               = 82924,

    EVENT_INFERNO                   = 1,

    SAY_GEDDON_LIVING_BOMB          = 0,

    NPC_BARON_GEDDON                = 40147,
    NPC_GALROND_OF_THE_CLAW         = 40148,

    SAY_GALROND_WARNING             = 0,
};

Position galrondRetreat = { 5468.942f, -2800.561f, 1518.113f };

class npc_baron_geddon : public CreatureScript
{
    public:
        npc_baron_geddon() : CreatureScript("npc_baron_geddon") { }

        struct npc_baron_geddonAI : public ScriptedAI
        {
            npc_baron_geddonAI(Creature* creature) : ScriptedAI(creature)
            {
                SetCombatMovement(false);
            }

            EventMap events;

            void Reset() override
            {
                events.Reset();
            }

            void JustEngagedWith(Unit* /*who*/) override
            {
                events.ScheduleEvent(EVENT_INFERNO, 18000);
            }

            void DamageTaken(Unit* /*attacker*/, uint32& damage) override
            {
                if (me->GetHealth() <= damage)
                    damage = 0;
            }

            void UpdateAI(uint32 diff) override
            {
                events.Update(diff);

                if (me->HasUnitState(UNIT_STATE_CASTING))
                    return;

                if (uint32 eventId = events.ExecuteEvent())
                {
                    switch (eventId)
                    {
                        case EVENT_INFERNO:
                            DoCast(SPELL_INFERNO);
                            if (Creature* galrond = me->FindNearestCreature(NPC_GALROND_OF_THE_CLAW, 50.0f, true))
                            {
                                if (Player* player = galrond->FindNearestPlayer(50.0f))
                                    if (player->GetQuestStatus(QUEST_THE_RETUN_OF_BARON_GEDDON) == QUEST_STATUS_INCOMPLETE)
                                        galrond->AI()->Talk(SAY_GALROND_WARNING);
                                galrond->GetMotionMaster()->MovePoint(1, galrondRetreat);

                                uint32 delay = 0;
                                galrond->m_Events.Schedule(delay += 3000, [galrond]() { galrond->GetMotionMaster()->MoveIdle(); });
                                galrond->m_Events.Schedule(delay += 5000, [galrond]() { galrond->GetMotionMaster()->MoveTargetedHome(); });
                            }
                            events.ScheduleEvent(EVENT_INFERNO, 18000);
                            break;
                    }
                }
                DoMeleeAttackIfReady();
            }
        };

        CreatureAI* GetAI(Creature* creature) const override
        {
            return new npc_baron_geddonAI(creature);
        }
};

enum asHyjalBurnsTypes
{
    SPELL_HYJAL_INTRO_FLIGHT_SUMM = 73518,
    SPELL_HYJAL_INTRO_PORT        = 73519,
    SPELL_ARONUS_CUSTOM_RIDE      = 76649,

    QUEST_AS_HYJAL_BURNS = 25316,

    TALK_INTRO = 0,
    TALK_SPECIAL_1,
    TALK_SPECIAL_2,
};

const Position aronusFlyPos  = { 7733.60f, -2507.66f, 499.51f, 0.0f };
const Position aronusTelePos = { 4688.42f, -3206.25f, 1130.532f, 3.074446f };

const Position aronusFlyPath1[3] =
{
    { 4639.80f, -3203.77f, 1080.91f, 0.0f },
    { 4626.59f, -3267.07f, 1068.14f, 0.0f },
    { 4619.12f, -3283.12f, 1058.53f, 0.0f },
};

const Position aronusFlyPath2[4] =
{
    { 4671.70f, -3222.37f, 1098.02f, 0.0f },
    { 4670.71f, -3150.38f, 1106.82f, 0.0f },
    { 4455.97f, -3121.23f, 1086.35f, 0.0f },
    { 4419.07f, -3123.98f, 1094.57f, 0.0f },
};

const Position aronusFlyPath3[5] =
{
    { 4320.86f, -3151.21f, 1080.19f, 0.0f },
    { 4236.82f, -3117.47f, 1067.25f, 0.0f },
    { 4174.11f, -3031.53f, 1045.60f, 0.0f },
    { 4137.78f, -3020.57f, 1038.21f, 0.0f },
    { 4090.87f, -3039.72f, 1003.84f, 0.0f },
};

const Position aronusFlyPath4[10] =
{
    { 4201.70f, -3100.97f, 1053.17f, 0.0f },
    { 4461.28f, -3101.87f, 1113.38f, 0.0f },
    { 4679.03f, -3176.81f, 1238.66f, 0.0f },
    { 4860.93f, -3407.13f, 1451.36f, 0.0f },
    { 4986.73f, -3519.42f, 1587.79f, 0.0f },
    { 5174.43f, -3554.13f, 1686.15f, 0.0f },
    { 5367.66f, -3691.16f, 1661.98f, 0.0f },
    { 5491.47f, -3818.22f, 1663.15f, 0.0f },
    { 5551.23f, -3706.56f, 1623.92f, 0.0f },
    { 5533.11f, -3630.15f, 1578.64f, 0.0f },
};

// Aronus 39140
struct npc_hyjal_aronus : public ScriptedAI
{
    npc_hyjal_aronus(Creature* creature) : ScriptedAI(creature)
    {
        me->SetFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_SPELLCLICK);
    }

    void OnSpellClick(Unit* clicker, bool& /*result*/) override
    {
        if (clicker && clicker->ToPlayer() && clicker->ToPlayer()->GetQuestStatus(QUEST_AS_HYJAL_BURNS) == QUEST_STATUS_COMPLETE)
            clicker->CastSpell(clicker, SPELL_HYJAL_INTRO_FLIGHT_SUMM, true);
    }

    void UpdateAI(uint32 /*diff*/) override { }
};

// Aronus Ride 39128
struct npc_hyjal_aronus_ride : public ScriptedAI
{
    npc_hyjal_aronus_ride(Creature* creature) : ScriptedAI(creature) { }

    TaskScheduler scheduler;
    ObjectGuid targetGUID;
    uint32 delay;

    void IsSummonedBy(Unit* summoner) override
    {
        targetGUID = summoner->GetGUID();
        me->OverrideInhabitType(INHABIT_AIR);
        me->SetAnimTier(AnimTier::Fly);
        me->UpdateMovementFlags();
        me->SetSpeed(MOVE_FLIGHT, 2.5f);
        delay = 0;

        scheduler
            .Schedule(Milliseconds(1500), [this](TaskContext context)
        {
            me->GetMotionMaster()->MovePoint(0, aronusFlyPos);

            delay = me->GetSplineDuration();
            scheduler
                .Schedule(Milliseconds(delay), [this](TaskContext context)
            {
                DoCast(me, SPELL_HYJAL_INTRO_PORT);

                if (Player* target = ObjectAccessor::GetPlayer(*me, targetGUID))
                {
                    target->UpdatePosition(aronusTelePos);
                    target->Relocate(aronusTelePos);
                }
            });

            scheduler
                .Schedule(Milliseconds(delay += 1500), [this](TaskContext context)
            {
                me->GetMotionMaster()->MovePoint(0, aronusTelePos.GetPositionX() + 5.0f, aronusTelePos.GetPositionY(), aronusTelePos.GetPositionZ(), aronusTelePos.GetOrientation()); // updating
            });

            scheduler
                .Schedule(Milliseconds(delay += 2000), [this](TaskContext context)
            {
                me->StopMoving();
                Movement::MoveSplineInit init(me);
                for (auto itr : aronusFlyPath1)
                    init.Path().push_back(G3D::Vector3(itr.GetPositionX(), itr.GetPositionY(), itr.GetPositionZ()));

                init.SetFly();
                init.Launch();

                delay = me->GetSplineDuration() + 1500;
                scheduler
                    .Schedule(Milliseconds(delay), [this](TaskContext context)
                {
                    Talk(TALK_INTRO);
                });

                scheduler
                    .Schedule(Milliseconds(delay += 1000), [this](TaskContext context)
                {
                    me->StopMoving();
                    Movement::MoveSplineInit init(me);
                    for (auto itr : aronusFlyPath2)
                        init.Path().push_back(G3D::Vector3(itr.GetPositionX(), itr.GetPositionY(), itr.GetPositionZ()));

                    init.SetFly();
                    init.Launch();

                    scheduler
                        .Schedule(Milliseconds(me->GetSplineDuration()), [this](TaskContext context)
                    {
                        Talk(TALK_SPECIAL_1);

                        me->SetSpeed(MOVE_FLIGHT, 4.0f);
                        me->StopMoving();
                        Movement::MoveSplineInit init(me);
                        for (auto itr : aronusFlyPath3)
                            init.Path().push_back(G3D::Vector3(itr.GetPositionX(), itr.GetPositionY(), itr.GetPositionZ()));

                        init.SetFly();
                        init.Launch();

                        scheduler
                            .Schedule(Milliseconds(me->GetSplineDuration() + 7800), [this](TaskContext context)
                        {
                            Talk(TALK_SPECIAL_2);

                            me->StopMoving();
                            Movement::MoveSplineInit init(me);
                            for (auto itr : aronusFlyPath4)
                                init.Path().push_back(G3D::Vector3(itr.GetPositionX(), itr.GetPositionY(), itr.GetPositionZ()));

                            init.SetFly();
                            init.SetSmooth();
                            init.Launch();

                            scheduler
                                .Schedule(Milliseconds(me->GetSplineDuration() + 1000), [this](TaskContext context)
                            {
                                if (Player* target = ObjectAccessor::GetPlayer(*me, targetGUID))
                                {
                                    target->RemoveAurasDueToSpell(SPELL_ARONUS_CUSTOM_RIDE);
                                    target->_ExitVehicle();
                                    me->DespawnOrUnsummon(500);
                                }
                            });
                        });
                    });
                });
            });
        });
    }

    void UpdateAI(uint32 diff) override
    {
        scheduler.Update(diff);
    }
};

class at_king_of_the_spider_hill : public AreaTriggerScript
{
    public:
        at_king_of_the_spider_hill() : AreaTriggerScript("at_king_of_the_spider_hill") { }
     
        bool OnTrigger(Player* player, const AreaTriggerEntry* /*trigger*/) override
        {
            if (player)
                player->CompletedAchievement(sAchievementMgr->GetAchievement(5872));

            return true;
        }
};

uint32 const sethriasRoostSummonSpells[] = { 96544, 96545, 96546, 96547, 96564, 96584, 96585, 96586, 96587, 96588, 96589, 96590, 96595, 96596, 96597, 96598, 96599, 96600, 96601, 96603, 96604, 96605, 96606, 96607, 96608, 96610, 96611, 96612, 96622, 96623, 96624, 96625, 96626, 96627, 96628, 96629, 99021, 99022, 99023, 99024, 99027, 99028, 99030, 99032 };

class spell_sethrias_roost_squad_aura : public SpellScriptLoader
{
    public:
        spell_sethrias_roost_squad_aura() : SpellScriptLoader("spell_sethrias_roost_squad_aura") { }

        class spell_sethrias_roost_squad_aura_AuraScript : public AuraScript
        {
            static std::set<uint32> sethriasRoostSummonCreatures;

            PrepareAuraScript(spell_sethrias_roost_squad_aura_AuraScript);

            bool Validate(SpellInfo const* /*spellInfo*/) override
            {
                sethriasRoostSummonCreatures.clear();
                for (uint32 i = 0; i < sizeof(sethriasRoostSummonSpells) / sizeof(sethriasRoostSummonSpells[0]); ++i)
                {
                    SpellInfo const* spell = sSpellMgr->GetSpellInfo(sethriasRoostSummonSpells[i]);
                    if (!spell || spell->Effects[EFFECT_0].Effect != SPELL_EFFECT_SUMMON || !spell->Effects[EFFECT_0].MiscValue)
                        return false;

                    sethriasRoostSummonCreatures.insert(spell->Effects[EFFECT_0].MiscValue);
                }
                return true;
            }

            void OnApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
            {
                uint32 spell = sethriasRoostSummonSpells[urand(0, sizeof(sethriasRoostSummonSpells) / sizeof(sethriasRoostSummonSpells[0]) - 1)];
                if (Unit* target = GetTarget())
                {
                    target->CastSpell(target, spell, true);

                    for (Unit::ControlList::iterator itr = target->m_Controlled.begin(); itr != target->m_Controlled.end(); ++itr)
                        if (Unit* controlled = *itr)
                            if (controlled->GetTypeId() == TYPEID_UNIT && sethriasRoostSummonCreatures.find(controlled->GetEntry()) != sethriasRoostSummonCreatures.end())
                                if (!controlled->GetVictim())
                                    controlled->GetMotionMaster()->MoveFollow(target, PET_FOLLOW_ANGLE, PET_FOLLOW_DIST);
                }
            }

            void OnRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
            {
                if (Unit* target = GetTarget())
                    for (Unit::ControlList::iterator itr = target->m_Controlled.begin(); itr != target->m_Controlled.end(); ++itr)
                        if (Unit* controlled = *itr)
                            if (controlled->GetTypeId() == TYPEID_UNIT && sethriasRoostSummonCreatures.find(controlled->GetEntry()) != sethriasRoostSummonCreatures.end())
                                controlled->ToCreature()->DespawnOrUnsummon(1);
            }

            void Register() override
            {
                AfterEffectApply += AuraEffectApplyFn(spell_sethrias_roost_squad_aura_AuraScript::OnApply, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
                AfterEffectRemove += AuraEffectRemoveFn(spell_sethrias_roost_squad_aura_AuraScript::OnRemove, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
            }
        };

        AuraScript* GetAuraScript() const override
        {
            return new spell_sethrias_roost_squad_aura_AuraScript();
        }
};

std::set<uint32> spell_sethrias_roost_squad_aura::spell_sethrias_roost_squad_aura_AuraScript::sethriasRoostSummonCreatures = std::set<uint32>();

class spell_weakening : public SpellScriptLoader
{
    public:
        spell_weakening() : SpellScriptLoader("spell_weakening") { }

        class spell_weakening_AuraScript : public AuraScript
        {
            PrepareAuraScript(spell_weakening_AuraScript);

            void OnUpdate(AuraEffect* /*aurEff*/)
            {
                WorldObject* target = GetOwner();
                Unit* caster = GetCaster();

                if (!caster || !target || target->GetEntry() != NPC_BARON_GEDDON)
                    return;

                if (Player* player = caster->ToPlayer())
                    if (player->GetQuestObjectiveCounter(OBJECTIVE_BARON_GEDDON_WEAKENED) == 19 && !player->HasAura(SPELL_LIVING_BOMB))
                    {
                        target->ToCreature()->AddAura(SPELL_LIVING_BOMB, player);
                        target->ToCreature()->AI()->Talk(SAY_GEDDON_LIVING_BOMB, player);
                    }

            }

            void Register() override
            {
                OnEffectUpdatePeriodic += AuraEffectUpdatePeriodicFn(spell_weakening_AuraScript::OnUpdate, EFFECT_0, SPELL_AURA_PERIODIC_TRIGGER_SPELL);
            }
        };

        AuraScript* GetAuraScript() const override
        {
            return new spell_weakening_AuraScript();
        }
};

class spell_geddon_inferno: public SpellScriptLoader
{
    public:
        spell_geddon_inferno() : SpellScriptLoader("spell_geddon_inferno") { }

        class spell_geddon_inferno_SpellScript : public SpellScript
        {
            PrepareSpellScript(spell_geddon_inferno_SpellScript);

            void HandleScript()
            {
                if (!GetCaster() || !GetHitPlayer())
                    return;

                uint32 baseDamage = 0;
                uint32 ticks = 1;

                if (AuraEffect const* aurEff = GetCaster()->GetAuraEffect(SPELL_INFERNO, EFFECT_0))
                    ticks = aurEff->GetTickNumber();

                switch (ticks)
                {
                    case 1:
                    case 2:
                        baseDamage = 1500;
                        break;
                    case 3:
                    case 4:
                        baseDamage = 3000;
                        break;
                    case 5:
                    case 6:
                        baseDamage = 6000;
                        break;
                    case 7:
                        baseDamage = 15000;
                        break;
                    case 8:
                        baseDamage = 30000; // possible changed after WoD (value from legion retail)
                        break;
                }

                SetHitDamage(baseDamage);
            }

            void Register() override
            {
                BeforeHit += SpellHitFn(spell_geddon_inferno_SpellScript::HandleScript);
            }
        };

        SpellScript* GetSpellScript() const override
        {
            return new spell_geddon_inferno_SpellScript();
        }
};

// 74180 - Twilight Firelance Equipped
class spell_twilight_firelance_equipped : public AuraScript
{
    PrepareAuraScript(spell_twilight_firelance_equipped);

    void UpdateVisibility(AuraEffect const*, AuraEffectHandleModes)
    {
        // Update Aviana's Guardians spellclick at client
        std::list<Creature*> list;
        GetUnitOwner()->GetCreatureListWithEntryInGridAppend(list, 40720, 50.0f);
        GetUnitOwner()->GetCreatureListWithEntryInGridAppend(list, 40723, 50.0f);
        for (auto& itr : list)
        {
            itr->ForceValuesUpdateAtIndex(UNIT_FIELD_NPC_FLAGS);
            itr->UpdateObjectVisibility();
        }
    }

    void Register() override
    {
        OnEffectApply  += AuraEffectApplyFn (spell_twilight_firelance_equipped::UpdateVisibility, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
        OnEffectRemove += AuraEffectRemoveFn(spell_twilight_firelance_equipped::UpdateVisibility, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// AreaTrigger 5876
class AreaTrigger_at_hyjal_alysra : public AreaTriggerScript
{
    public:
        AreaTrigger_at_hyjal_alysra() : AreaTriggerScript("AreaTrigger_at_hyjal_alysra") { }

        bool OnTrigger(Player* player, AreaTriggerEntry const* trigger) override
        {
            if (player->GetQuestStatus(QUEST_THROUGH_THE_DREAM) == QUEST_STATUS_INCOMPLETE)
                player->CompleteQuest(QUEST_THROUGH_THE_DREAM);

            return false;
        }
};

// Firelands invasion chain at the Sanctuary of Malorne.
// Quest 29198 The Sanctuary Must Not Fall: the player stays with Malfurion while he summons Malorne.
// Order and timing of the lines follow a retail recording of the quest; the spells are the 5.4.8 client spells of the event.
enum SanctuaryMustNotFall
{
    QUEST_THE_SANCTUARY_MUST_NOT_FALL       = 29198,

    NPC_HAMUUL_INVASION                     = 52838,
    NPC_MALFURION_INVASION                  = 52845,
    NPC_MATOCLAW                            = 52669,
    NPC_RAGING_INVADER                      = 52557,
    NPC_MALORNE_EVENT_CONTROLLER            = 53257,
    NPC_LORD_RHYOLITH_INVASION              = 53258,
    NPC_MALORNE_INVASION                    = 52665,
    NPC_MALORNE_EVENT_CAMERA                = 53260,

    SPELL_SANCTUARY_SUMMON_CONTROLLER       = 98644, // summons 53257 next to Malfurion, 80 s marker aura on the player
    SPELL_SANCTUARY_SUMMON_RHYOLITH         = 98645,
    SPELL_SANCTUARY_SUMMON_MALORNE          = 97976, // also summons the camera (98677) and hides the player
    SPELL_SANCTUARY_SUMMON_CAMERA           = 98677,
    SPELL_SANCTUARY_MALORNE_BEAM            = 101284,
    SPELL_SANCTUARY_FAIL_QUEST              = 101264,

    // creature_text groups
    SAY_CONTROLLER_STAY                     = 0, // "Stay by Malfurion's side while he summons Malorne!"
    SAY_CONTROLLER_RETURN                   = 1, // "Return to Malfurion to protect the Sanctuary of Malorne."
    SAY_MATOCLAW_GIVE_UP                    = 0,
    SAY_MATOCLAW_REPEL                      = 1,
    SAY_MATOCLAW_THAT_THING                 = 2,
    SAY_MALFURION_FOOT_SOLDIERS             = 2,
    SAY_MALFURION_SOMETHING_LARGER          = 3,
    SAY_MALFURION_HOLD_THE_LINE             = 5,
    SAY_HAMUUL_HOLD_THEM_BACK               = 2,
    SAY_HAMUUL_STAND_STRONG                 = 3,
    SAY_HAMUUL_PATIENCE                     = 4,
    SAY_RHYOLITH_BURN                       = 0,
    SAY_RHYOLITH_SUCCUMB                    = 1,

    EVENT_SANCTUARY_CHECK_PLAYER            = 1,
    EVENT_SANCTUARY_MATOCLAW_GIVE_UP,
    EVENT_SANCTUARY_MATOCLAW_REPEL,
    EVENT_SANCTUARY_MALFURION_FOOT_SOLDIERS,
    EVENT_SANCTUARY_WAVE,
    EVENT_SANCTUARY_MALFURION_LARGER,
    EVENT_SANCTUARY_HAMUUL_PATIENCE,
    EVENT_SANCTUARY_SUMMON_RHYOLITH,
    EVENT_SANCTUARY_MATOCLAW_THAT_THING,
    EVENT_SANCTUARY_HAMUUL_HOLD_THEM_BACK,
    EVENT_SANCTUARY_RHYOLITH_BURN,
    EVENT_SANCTUARY_MALFURION_HOLD_THE_LINE,
    EVENT_SANCTUARY_RHYOLITH_SUCCUMB,
    EVENT_SANCTUARY_HAMUUL_STAND_STRONG,
    EVENT_SANCTUARY_SUMMON_MALORNE,
    EVENT_SANCTUARY_MALORNE_BEAM,
    EVENT_SANCTUARY_FINISH,
};

// spell_target_position of 98644, 98645 and 97976
Position const sanctuaryControllerPos = { 4416.09f, -2075.99f, 1210.32f, 5.54896f };
Position const sanctuaryRhyolithPos   = { 4498.07f, -2054.66f, 1200.56f, 0.0f };
Position const sanctuaryMalornePos    = { 4438.38f, -2093.93f, 1205.73f, 0.0f };

// Raging Invaders seen on their way to the Sanctuary in the phase 432 sniff
Position const sanctuaryInvaderPos[3] =
{
    { 4487.1f, -2065.9f, 1205.8f, 3.6f },
    { 4485.2f, -2070.4f, 1205.9f, 3.6f },
    { 4475.8f, -2102.6f, 1198.2f, 2.9f },
};

// How far the player may move from Malfurion before the quest fails. The fail itself is retail (spell 101264); the distance is an estimate.
float const sanctuaryLeashRange = 50.0f;

static Creature* FindInvasionSummonOf(WorldObject const* source, uint32 entry, ObjectGuid summonerGuid, float range)
{
    std::list<Creature*> creatures;
    source->GetCreatureListWithEntryInGrid(creatures, entry, range);
    for (Creature* creature : creatures)
        if (creature->IsAlive() && creature->IsSummon() && creature->ToTempSummon()->GetSummonerGUID() == summonerGuid)
            return creature;

    return nullptr;
}

// Quest 29195 A Ritual of Flame: the druids open the portal on Nordune Ridge while Charred Invaders come through it, then Leyara lands.
// The event is shared by everyone on the Ridge and runs in a loop, as in the retail recordings of the quest:
// the "Ritual Progress" bar (spell 97956, UnitPowerBar 63, maximum 105) fills at about one point per second, at the maximum the bar goes away and Leyara
// lands, she yells, fights and leaves wounded ("No matter. I shall watch Hyjal burn from afar."), which gives the credit; the bar then starts again.
enum RitualOfFlame
{
    QUEST_A_RITUAL_OF_FLAME                 = 29195,

    NPC_RITUAL_OF_FLAME_CONTROLLER          = 52967,
    NPC_CHARRED_INVADER                     = 52853,
    NPC_LEYARA_RITUAL                       = 52863,

    SPELL_RITUAL_POWER_BAR                  = 97956,  // A Ritual of Flame: Power Bar (Player)
    SPELL_LEYARA_METEOR_SMASH_BIRTH         = 101481, // Meteor Smash Birth - Leyara
    SPELL_LEYARA_SWIFT_FLIGHT_FORM          = 97723,  // Swift Flight Form (Leyara as a fire hawk, 53254)

    // creature_text groups
    SAY_HAMUUL_HOLD_YOUR_FIRE               = 0,
    SAY_HAMUUL_FLAME_DRUID                  = 1,
    SAY_MALFURION_LEYARA_IS_THAT_YOU        = 0,
    SAY_MALFURION_MORE_DANGEROUS            = 1,
    SAY_LEYARA_MINIONS                      = 0,
    SAY_LEYARA_WRATH                        = 1,
    SAY_LEYARA_DIE                          = 2,
    SAY_LEYARA_NO_MATTER                    = 3,

    ACTION_LEYARA_ATTACK                    = 1,
    ACTION_LEYARA_LEAVE                     = 2,
    ACTION_RITUAL_LEYARA_GONE               = 3,

    POINT_LEYARA_AWAY                       = 1,

    EVENT_RITUAL_INVADER                    = 1,
    EVENT_RITUAL_MALFURION_LEYARA,
    EVENT_RITUAL_LEYARA_MINIONS,
    EVENT_RITUAL_LEYARA_WRATH,
    EVENT_RITUAL_LEYARA_DIE,
    EVENT_RITUAL_LEYARA_TIMEOUT,
    EVENT_RITUAL_HAMUUL_FLAME_DRUID,
    EVENT_RITUAL_MALFURION_MORE_DANGEROUS,
    EVENT_LEYARA_FLIGHT_FORM,
    EVENT_LEYARA_FLY_AWAY,

    RITUAL_PROGRESS_MAX                     = 105,    // UnitPowerBar 63
};

// The portal (gameobject 208900). The 4.3.4 sniff has 30 of its 34 Charred Invaders at this one point: they come out of the portal one by one.
Position const ritualPortalPos = { 4601.9f, -2096.6f, 1238.6f, 0.14f };

// The other Charred Invader positions of the sniff, used as the points the invaders walk to.
Position const ritualInvaderDest[3] =
{
    { 4607.6f, -2094.1f, 1238.9f, 0.41f },
    { 4620.2f, -2083.6f, 1237.5f, 1.04f },
    { 4625.6f, -2094.6f, 1238.4f, 3.94f },
};

// Leyara in the sniff (phase 433)
Position const ritualLeyaraPos = { 4628.5f, -2093.3f, 1237.9f, 0.03f };

// Estimate: where Leyara flies to before she disappears (the point LegionCore uses; no retail path known).
Position const ritualLeyaraAwayPos = { 4566.86f, -2122.41f, 1268.04f, 0.0f };

// Estimates, not from a source: who takes part (distance to the controller), how often an invader comes through (the recordings show one or two alive
// at a time), how many may be alive, and the distance to Leyara that still earns the credit (LegionCore uses 20 yd).
float const ritualRange             = 100.0f;
uint32 const ritualInvaderInterval  = 6000;
uint32 const ritualInvaderCap       = 3;
float const ritualCreditRange       = 20.0f;

// Estimate: Leyara leaves at this health. One recording shows her leaving with about 17% left; LegionCore uses 1%.
int32 const ritualLeyaraLeavePct    = 20;

// Leyara 52863 as summoned by the event controller. The phase 433 spawn of the same entry is left alone.
struct npc_hyjal_leyara_ritual : public ScriptedAI
{
    npc_hyjal_leyara_ritual(Creature* creature) : ScriptedAI(creature) { }

    void IsSummonedBy(Unit* summoner) override
    {
        if (!summoner || summoner->GetEntry() != NPC_RITUAL_OF_FLAME_CONTROLLER)
            return;

        eventActive = true;
        controllerGuid = summoner->GetGUID();

        // "Druids, hold your fire! She is unarmed!": nobody fights her until she calls her minions.
        me->SetReactState(REACT_PASSIVE);
        me->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC);
        DoCast(me, SPELL_LEYARA_METEOR_SMASH_BIRTH, true);
    }

    void DoAction(int32 action) override
    {
        if (!eventActive || leaving)
            return;

        switch (action)
        {
            case ACTION_LEYARA_ATTACK:
                // Her 5.4.8 template faction (2371) is already hostile to players and to the Guardians of Hyjal, so only the immunity is lifted.
                me->RemoveFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC);
                me->SetReactState(REACT_AGGRESSIVE);
                if (Player* player = me->SelectNearestPlayer(40.0f))
                    AttackStart(player);
                break;
            case ACTION_LEYARA_LEAVE:
                Leave();
                break;
            default:
                break;
        }
    }

    void DamageTaken(Unit* attacker, uint32& damage) override
    {
        if (!eventActive)
            return;

        if (leaving)
        {
            damage = 0;
            return;
        }

        if (attacker)
            if (Player* player = attacker->GetCharmerOrOwnerPlayerOrPlayerItself())
                attackers.insert(player->GetGUID());

        // She does not die here: she leaves wounded.
        if (damage >= me->GetHealth())
            damage = me->GetHealth() - 1;

        if (me->HealthBelowPctDamaged(ritualLeyaraLeavePct, damage))
            Leave();
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (eventActive && type == POINT_MOTION_TYPE && id == POINT_LEYARA_AWAY)
            me->DespawnOrUnsummon();
    }

    void UpdateAI(uint32 diff) override
    {
        if (!eventActive)
        {
            ScriptedAI::UpdateAI(diff);
            return;
        }

        if (leaving)
        {
            events.Update(diff);
            while (uint32 eventId = events.ExecuteEvent())
            {
                switch (eventId)
                {
                    case EVENT_LEYARA_FLIGHT_FORM:
                        DoCast(me, SPELL_LEYARA_SWIFT_FLIGHT_FORM, true);
                        events.ScheduleEvent(EVENT_LEYARA_FLY_AWAY, 1000);
                        break;
                    case EVENT_LEYARA_FLY_AWAY:
                        me->SetCanFly(true);
                        me->SetDisableGravity(true);
                        me->GetMotionMaster()->MovePoint(POINT_LEYARA_AWAY, ritualLeyaraAwayPos, false);
                        me->DespawnOrUnsummon(15000);
                        break;
                    default:
                        break;
                }
            }

            return;
        }

        if (!UpdateVictim())
            return;

        DoMeleeAttackIfReady();
    }

private:
    void Leave()
    {
        leaving = true;
        Talk(SAY_LEYARA_NO_MATTER);

        // Credit "Open the portal to the Firelands": everyone on the quest who fought her or stands near her.
        std::list<Player*> players;
        me->GetPlayerListInGrid(players, ritualRange);
        for (Player* player : players)
            if (player->GetQuestStatus(QUEST_A_RITUAL_OF_FLAME) == QUEST_STATUS_INCOMPLETE &&
                (player->IsWithinDist(me, ritualCreditRange) || attackers.count(player->GetGUID())))
                player->KilledMonsterCredit(NPC_LEYARA_RITUAL);

        me->SetFaction(35);
        me->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC);
        me->SetReactState(REACT_PASSIVE);
        me->AttackStop();
        me->CombatStop(true);
        me->GetThreatManager().ClearAllThreat();
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MoveIdle();

        // Estimate: two seconds between her last line and the flight form (LegionCore).
        events.Reset();
        events.ScheduleEvent(EVENT_LEYARA_FLIGHT_FORM, 2000);

        if (Creature* controller = ObjectAccessor::GetCreature(*me, controllerGuid))
            controller->AI()->DoAction(ACTION_RITUAL_LEYARA_GONE);
    }

    EventMap events;
    std::set<ObjectGuid> attackers;
    ObjectGuid controllerGuid;
    bool eventActive = false;
    bool leaving = false;
};

// A Ritual of Flame Event Controller 52967
struct npc_hyjal_ritual_of_flame_controller : public ScriptedAI
{
    npc_hyjal_ritual_of_flame_controller(Creature* creature) : ScriptedAI(creature) { }

    void DoAction(int32 action) override
    {
        if (action != ACTION_RITUAL_LEYARA_GONE)
            return;

        // The bar starts again; Hamuul and Malfurion talk about her. Hamuul's line comes 9 s after hers in the recording, the 4 s to Malfurion's answer
        // are an estimate.
        leyaraGuid = ObjectGuid::Empty;
        progress = 0;
        events.CancelEvent(EVENT_RITUAL_MALFURION_LEYARA);
        events.CancelEvent(EVENT_RITUAL_LEYARA_MINIONS);
        events.CancelEvent(EVENT_RITUAL_LEYARA_WRATH);
        events.CancelEvent(EVENT_RITUAL_LEYARA_DIE);
        events.CancelEvent(EVENT_RITUAL_LEYARA_TIMEOUT);
        events.ScheduleEvent(EVENT_RITUAL_HAMUUL_FLAME_DRUID, 9000);
        events.ScheduleEvent(EVENT_RITUAL_MALFURION_MORE_DANGEROUS, 13000);
    }

    void UpdateAI(uint32 diff) override
    {
        if (tickTimer <= diff)
        {
            Tick();
            tickTimer = 1000;
        }
        else
            tickTimer -= diff;

        events.Update(diff);

        while (uint32 eventId = events.ExecuteEvent())
        {
            switch (eventId)
            {
                case EVENT_RITUAL_INVADER:
                    if (active)
                    {
                        SummonInvader();
                        events.ScheduleEvent(EVENT_RITUAL_INVADER, ritualInvaderInterval);
                    }
                    break;
                case EVENT_RITUAL_MALFURION_LEYARA:
                    NearbyTalk(NPC_MALFURION_INVASION, SAY_MALFURION_LEYARA_IS_THAT_YOU);
                    break;
                case EVENT_RITUAL_LEYARA_MINIONS:
                    if (Creature* leyara = ObjectAccessor::GetCreature(*me, leyaraGuid))
                    {
                        leyara->AI()->Talk(SAY_LEYARA_MINIONS);
                        leyara->AI()->DoAction(ACTION_LEYARA_ATTACK);
                    }
                    break;
                case EVENT_RITUAL_LEYARA_WRATH:
                    if (Creature* leyara = ObjectAccessor::GetCreature(*me, leyaraGuid))
                        leyara->AI()->Talk(SAY_LEYARA_WRATH);
                    break;
                case EVENT_RITUAL_LEYARA_DIE:
                    if (Creature* leyara = ObjectAccessor::GetCreature(*me, leyaraGuid))
                        leyara->AI()->Talk(SAY_LEYARA_DIE);
                    break;
                case EVENT_RITUAL_LEYARA_TIMEOUT:
                    if (Creature* leyara = ObjectAccessor::GetCreature(*me, leyaraGuid))
                        leyara->AI()->DoAction(ACTION_LEYARA_LEAVE);
                    break;
                case EVENT_RITUAL_HAMUUL_FLAME_DRUID:
                    NearbyTalk(NPC_HAMUUL_INVASION, SAY_HAMUUL_FLAME_DRUID);
                    break;
                case EVENT_RITUAL_MALFURION_MORE_DANGEROUS:
                    NearbyTalk(NPC_MALFURION_INVASION, SAY_MALFURION_MORE_DANGEROUS);
                    break;
                default:
                    break;
            }
        }
    }

private:
    // Once per second: one point of progress for everyone on the quest. The 5.4.8 aura names a server-side spell (100061) every 20 s for this, which is
    // not in the client data; the rate comes from the recordings (44/105 to 105/105 in 59 s, and 104 s from Leyara leaving to her next landing).
    void Tick()
    {
        std::list<Player*> players;
        me->GetPlayerListInGrid(players, ritualRange);
        players.remove_if([](Player* player) { return player->GetQuestStatus(QUEST_A_RITUAL_OF_FLAME) != QUEST_STATUS_INCOMPLETE; });

        // Nobody on the quest: the event rests (estimate; on retail there was always someone).
        if (players.empty())
        {
            if (active)
                StopRitual();
            return;
        }

        if (!active)
        {
            active = true;
            progress = 0;
            events.ScheduleEvent(EVENT_RITUAL_INVADER, ritualInvaderInterval);
        }

        // Leyara is here: no bar until she has left.
        if (!leyaraGuid.IsEmpty())
        {
            if (!ObjectAccessor::GetCreature(*me, leyaraGuid))
                DoAction(ACTION_RITUAL_LEYARA_GONE);
            return;
        }

        ++progress;
        if (progress >= RITUAL_PROGRESS_MAX)
        {
            for (Player* player : players)
                player->RemoveAurasDueToSpell(SPELL_RITUAL_POWER_BAR);
            StartLeyara();
            return;
        }

        for (Player* player : players)
        {
            if (!player->HasAura(SPELL_RITUAL_POWER_BAR))
                player->CastSpell(player, SPELL_RITUAL_POWER_BAR, true);
            player->SetPower(POWER_ALTERNATE_POWER, progress);
        }
    }

    // Lines and their times after the landing follow the chat log of a retail recording (0 s, 3 s, 10 s, 21 s, 24 s).
    void StartLeyara()
    {
        Creature* leyara = me->SummonCreature(NPC_LEYARA_RITUAL, ritualLeyaraPos, TEMPSUMMON_MANUAL_DESPAWN);
        if (!leyara)
        {
            progress = 0;
            return;
        }

        leyaraGuid = leyara->GetGUID();
        NearbyTalk(NPC_HAMUUL_INVASION, SAY_HAMUUL_HOLD_YOUR_FIRE);
        events.ScheduleEvent(EVENT_RITUAL_MALFURION_LEYARA, 3000);
        events.ScheduleEvent(EVENT_RITUAL_LEYARA_MINIONS, 10000);
        events.ScheduleEvent(EVENT_RITUAL_LEYARA_WRATH, 21000);
        events.ScheduleEvent(EVENT_RITUAL_LEYARA_DIE, 24000);
        // Estimate: if nobody wounds her she leaves by herself after two minutes, so the event cannot hang.
        events.ScheduleEvent(EVENT_RITUAL_LEYARA_TIMEOUT, 120000);
    }

    void SummonInvader()
    {
        std::list<Creature*> invaders;
        me->GetCreatureListWithEntryInGrid(invaders, NPC_CHARRED_INVADER, ritualRange);
        uint32 alive = 0;
        for (Creature* invader : invaders)
            if (invader->IsAlive())
                ++alive;

        if (alive >= ritualInvaderCap)
            return;

        if (Creature* invader = me->SummonCreature(NPC_CHARRED_INVADER, ritualPortalPos, TEMPSUMMON_TIMED_DESPAWN_OUT_OF_COMBAT, 30000ms))
        {
            Position const& dest = ritualInvaderDest[urand(0, 2)];
            invader->SetHomePosition(dest);
            invader->GetMotionMaster()->MovePoint(0, dest);
        }
    }

    void StopRitual()
    {
        active = false;
        progress = 0;
        events.CancelEvent(EVENT_RITUAL_INVADER);
        events.CancelEvent(EVENT_RITUAL_MALFURION_LEYARA);
        events.CancelEvent(EVENT_RITUAL_LEYARA_MINIONS);
        events.CancelEvent(EVENT_RITUAL_LEYARA_WRATH);
        events.CancelEvent(EVENT_RITUAL_LEYARA_DIE);
        events.CancelEvent(EVENT_RITUAL_LEYARA_TIMEOUT);
        events.CancelEvent(EVENT_RITUAL_HAMUUL_FLAME_DRUID);
        events.CancelEvent(EVENT_RITUAL_MALFURION_MORE_DANGEROUS);

        if (Creature* leyara = ObjectAccessor::GetCreature(*me, leyaraGuid))
            leyara->DespawnOrUnsummon();
        leyaraGuid = ObjectGuid::Empty;
    }

    void NearbyTalk(uint32 entry, uint8 group)
    {
        if (Creature* speaker = me->FindNearestCreature(entry, 60.0f))
            speaker->AI()->Talk(group);
    }

    EventMap events;
    ObjectGuid leyaraGuid;
    uint32 tickTimer = 1000;
    int32 progress = 0;
    bool active = false;
};

// 97956 - A Ritual of Flame: Power Bar (Player)
class spell_hyjal_ritual_of_flame_power_bar : public AuraScript
{
    PrepareAuraScript(spell_hyjal_ritual_of_flame_power_bar);

    void HandlePeriodic(AuraEffect const* /*aurEff*/)
    {
        // The triggered spell (100061) is not in the client data; the event controller fills the bar.
        PreventDefaultAction();

        // The bar goes away for a player who gave up the quest or left the Ridge.
        Player* player = GetUnitOwner()->ToPlayer();
        if (!player || player->GetQuestStatus(QUEST_A_RITUAL_OF_FLAME) != QUEST_STATUS_INCOMPLETE ||
            player->GetMapId() != 1 || player->GetExactDist2d(ritualPortalPos) > 2.0f * ritualRange)
            Remove();
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_hyjal_ritual_of_flame_power_bar::HandlePeriodic, EFFECT_2, SPELL_AURA_PERIODIC_TRIGGER_SPELL);
    }
};

// Quest 29197 Caught Unawares: the screen line "You must stay by X's side!" (broadcast_text 51552-51554).
// Estimate: it is sent when the player leaves the "Protecting ..." area aura of a druid whose objective is still open; the text is 5.4.8 data, the
// moment is taken from its wording.
enum CaughtUnawares
{
    QUEST_CAUGHT_UNAWARES                   = 29197,

    NPC_ELDERLIMB_FIELD                     = 52906,
    NPC_THISALEE_CROW_FIELD                 = 52907,
    NPC_THOLO_WHITEHOOF_FIELD               = 52903,

    SPELL_PROTECTING_ELDERLIMB              = 97890,
    SPELL_PROTECTING_THISALEE               = 98613,
    SPELL_PROTECTING_THOLO_AND_ANREN        = 98614,

    // quest_objective ids
    OBJECTIVE_NEAR_ELDERLIMB                = 265258,
    OBJECTIVE_NEAR_THISALEE                 = 265259,
    OBJECTIVE_NEAR_THOLO_AND_ANREN          = 265260,

    // creature_text groups
    SAY_ELDERLIMB_STAY                      = 3,
    SAY_THISALEE_STAY                       = 3,
    SAY_THOLO_STAY                          = 4,
};

// 97890 - Protecting Elderlimb, 98613 - Protecting Thisalee, 98614 - Protecting Tholo and Anren
class spell_hyjal_protecting_druid : public AuraScript
{
    PrepareAuraScript(spell_hyjal_protecting_druid);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Player* player = GetTarget()->ToPlayer();
        if (!player || !player->IsInWorld() || !player->IsAlive() || player->GetQuestStatus(QUEST_CAUGHT_UNAWARES) != QUEST_STATUS_INCOMPLETE)
            return;

        uint32 entry = 0;
        uint32 objective = 0;
        uint8 group = 0;
        switch (GetId())
        {
            case SPELL_PROTECTING_ELDERLIMB:
                entry = NPC_ELDERLIMB_FIELD;
                objective = OBJECTIVE_NEAR_ELDERLIMB;
                group = SAY_ELDERLIMB_STAY;
                break;
            case SPELL_PROTECTING_THISALEE:
                entry = NPC_THISALEE_CROW_FIELD;
                objective = OBJECTIVE_NEAR_THISALEE;
                group = SAY_THISALEE_STAY;
                break;
            case SPELL_PROTECTING_THOLO_AND_ANREN:
                entry = NPC_THOLO_WHITEHOOF_FIELD;
                objective = OBJECTIVE_NEAR_THOLO_AND_ANREN;
                group = SAY_THOLO_STAY;
                break;
            default:
                return;
        }

        if (player->GetQuestObjectiveCounter(objective) >= 6)
            return;

        if (Creature* druid = player->FindNearestCreature(entry, 150.0f))
            druid->AI()->Talk(group, player);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_hyjal_protecting_druid::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// Arch Druid Hamuul Runetotem 52838
class npc_hyjal_hamuul_invasion : public CreatureScript
{
    public:
        npc_hyjal_hamuul_invasion() : CreatureScript("npc_hyjal_hamuul_invasion") { }

        bool OnQuestAccept(Player* player, Creature* /*creature*/, Quest const* quest) override
        {
            // The bar appears on accept; the event controller on the Ridge sets its value.
            if (quest->GetQuestId() == QUEST_A_RITUAL_OF_FLAME)
                player->CastSpell(player, SPELL_RITUAL_POWER_BAR, true);

            if (quest->GetQuestId() == QUEST_THE_SANCTUARY_MUST_NOT_FALL)
            {
                player->CastSpell(player, SPELL_SANCTUARY_SUMMON_CONTROLLER, true);
                if (!FindInvasionSummonOf(player, NPC_MALORNE_EVENT_CONTROLLER, player->GetGUID(), 100.0f))
                    player->SummonCreature(NPC_MALORNE_EVENT_CONTROLLER, sanctuaryControllerPos, TEMPSUMMON_TIMED_DESPAWN, 80000ms);
            }

            return false;
        }
};

// Malorne Event Controller 53257, one per player (summoned by 98644)
struct npc_hyjal_malorne_event_controller : public ScriptedAI
{
    npc_hyjal_malorne_event_controller(Creature* creature) : ScriptedAI(creature), summons(me) { }

    void IsSummonedBy(Unit* summoner) override
    {
        Player* player = summoner->ToPlayer();
        if (!player || player->GetQuestStatus(QUEST_THE_SANCTUARY_MUST_NOT_FALL) != QUEST_STATUS_INCOMPLETE)
        {
            me->DespawnOrUnsummon();
            return;
        }

        playerGuid = player->GetGUID();
        Talk(SAY_CONTROLLER_STAY, player);

        events.ScheduleEvent(EVENT_SANCTUARY_CHECK_PLAYER, 1000);
        events.ScheduleEvent(EVENT_SANCTUARY_MATOCLAW_GIVE_UP, 3000);
        events.ScheduleEvent(EVENT_SANCTUARY_MATOCLAW_REPEL, 8000);
        events.ScheduleEvent(EVENT_SANCTUARY_WAVE, 10000);
        events.ScheduleEvent(EVENT_SANCTUARY_MALFURION_FOOT_SOLDIERS, 12000);
        events.ScheduleEvent(EVENT_SANCTUARY_MALFURION_LARGER, 20000);
        events.ScheduleEvent(EVENT_SANCTUARY_HAMUUL_PATIENCE, 25000);
        events.ScheduleEvent(EVENT_SANCTUARY_SUMMON_RHYOLITH, 30000);
        events.ScheduleEvent(EVENT_SANCTUARY_MATOCLAW_THAT_THING, 31000);
        events.ScheduleEvent(EVENT_SANCTUARY_HAMUUL_HOLD_THEM_BACK, 36000);
        events.ScheduleEvent(EVENT_SANCTUARY_RHYOLITH_BURN, 38000);
        events.ScheduleEvent(EVENT_SANCTUARY_MALFURION_HOLD_THE_LINE, 41000);
        events.ScheduleEvent(EVENT_SANCTUARY_RHYOLITH_SUCCUMB, 44000);
        events.ScheduleEvent(EVENT_SANCTUARY_HAMUUL_STAND_STRONG, 45000);
        events.ScheduleEvent(EVENT_SANCTUARY_SUMMON_MALORNE, 47000);
        events.ScheduleEvent(EVENT_SANCTUARY_MALORNE_BEAM, 50000);
        events.ScheduleEvent(EVENT_SANCTUARY_FINISH, 60000);
    }

    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
    }

    void UpdateAI(uint32 diff) override
    {
        if (playerGuid.IsEmpty())
            return;

        events.Update(diff);

        while (uint32 eventId = events.ExecuteEvent())
        {
            Player* player = ObjectAccessor::GetPlayer(*me, playerGuid);
            if (!player || !player->IsAlive() || !player->IsWithinDist(me, sanctuaryLeashRange) ||
                player->GetQuestStatus(QUEST_THE_SANCTUARY_MUST_NOT_FALL) != QUEST_STATUS_INCOMPLETE)
            {
                Fail(player);
                return;
            }

            switch (eventId)
            {
                case EVENT_SANCTUARY_CHECK_PLAYER:
                    events.ScheduleEvent(EVENT_SANCTUARY_CHECK_PLAYER, 1000);
                    break;
                case EVENT_SANCTUARY_MATOCLAW_GIVE_UP:
                    NearbyTalk(NPC_MATOCLAW, SAY_MATOCLAW_GIVE_UP);
                    break;
                case EVENT_SANCTUARY_MATOCLAW_REPEL:
                    NearbyTalk(NPC_MATOCLAW, SAY_MATOCLAW_REPEL);
                    break;
                case EVENT_SANCTUARY_MALFURION_FOOT_SOLDIERS:
                    NearbyTalk(NPC_MALFURION_INVASION, SAY_MALFURION_FOOT_SOLDIERS);
                    break;
                case EVENT_SANCTUARY_WAVE:
                    SummonWave(player);
                    if (!waveStopped)
                        events.ScheduleEvent(EVENT_SANCTUARY_WAVE, 8000);
                    break;
                case EVENT_SANCTUARY_MALFURION_LARGER:
                    NearbyTalk(NPC_MALFURION_INVASION, SAY_MALFURION_SOMETHING_LARGER);
                    break;
                case EVENT_SANCTUARY_HAMUUL_PATIENCE:
                    NearbyTalk(NPC_HAMUUL_INVASION, SAY_HAMUUL_PATIENCE);
                    break;
                case EVENT_SANCTUARY_SUMMON_RHYOLITH:
                    player->CastSpell(player, SPELL_SANCTUARY_SUMMON_RHYOLITH, true);
                    if (!FindInvasionSummonOf(me, NPC_LORD_RHYOLITH_INVASION, playerGuid, 150.0f))
                        player->SummonCreature(NPC_LORD_RHYOLITH_INVASION, sanctuaryRhyolithPos, TEMPSUMMON_TIMED_DESPAWN, 60000ms);
                    if (Creature* rhyolith = FindInvasionSummonOf(me, NPC_LORD_RHYOLITH_INVASION, playerGuid, 150.0f))
                        rhyolith->SetReactState(REACT_PASSIVE);
                    break;
                case EVENT_SANCTUARY_MATOCLAW_THAT_THING:
                    NearbyTalk(NPC_MATOCLAW, SAY_MATOCLAW_THAT_THING);
                    break;
                case EVENT_SANCTUARY_HAMUUL_HOLD_THEM_BACK:
                    NearbyTalk(NPC_HAMUUL_INVASION, SAY_HAMUUL_HOLD_THEM_BACK);
                    break;
                case EVENT_SANCTUARY_RHYOLITH_BURN:
                    if (Creature* rhyolith = FindInvasionSummonOf(me, NPC_LORD_RHYOLITH_INVASION, playerGuid, 150.0f))
                        rhyolith->AI()->Talk(SAY_RHYOLITH_BURN);
                    break;
                case EVENT_SANCTUARY_MALFURION_HOLD_THE_LINE:
                    NearbyTalk(NPC_MALFURION_INVASION, SAY_MALFURION_HOLD_THE_LINE);
                    break;
                case EVENT_SANCTUARY_RHYOLITH_SUCCUMB:
                    if (Creature* rhyolith = FindInvasionSummonOf(me, NPC_LORD_RHYOLITH_INVASION, playerGuid, 150.0f))
                        rhyolith->AI()->Talk(SAY_RHYOLITH_SUCCUMB);
                    break;
                case EVENT_SANCTUARY_HAMUUL_STAND_STRONG:
                    NearbyTalk(NPC_HAMUUL_INVASION, SAY_HAMUUL_STAND_STRONG);
                    break;
                case EVENT_SANCTUARY_SUMMON_MALORNE:
                    waveStopped = true;
                    player->CastSpell(player, SPELL_SANCTUARY_SUMMON_MALORNE, true);
                    if (!FindInvasionSummonOf(me, NPC_MALORNE_INVASION, playerGuid, 150.0f))
                        player->SummonCreature(NPC_MALORNE_INVASION, sanctuaryMalornePos, TEMPSUMMON_TIMED_DESPAWN, 60000ms);
                    if (Creature* malorne = FindInvasionSummonOf(me, NPC_MALORNE_INVASION, playerGuid, 150.0f))
                    {
                        malorne->SetReactState(REACT_PASSIVE);
                        if (Creature* rhyolith = FindInvasionSummonOf(me, NPC_LORD_RHYOLITH_INVASION, playerGuid, 150.0f))
                            malorne->SetFacingToObject(rhyolith);
                    }
                    break;
                case EVENT_SANCTUARY_MALORNE_BEAM:
                    if (Creature* malorne = FindInvasionSummonOf(me, NPC_MALORNE_INVASION, playerGuid, 150.0f))
                        if (Creature* rhyolith = FindInvasionSummonOf(me, NPC_LORD_RHYOLITH_INVASION, playerGuid, 150.0f))
                            malorne->CastSpell(rhyolith, SPELL_SANCTUARY_MALORNE_BEAM, false);
                    break;
                case EVENT_SANCTUARY_FINISH:
                    player->KilledMonsterCredit(NPC_MALFURION_INVASION);
                    CleanUp(player);
                    return;
                default:
                    break;
            }
        }
    }

private:
    void NearbyTalk(uint32 entry, uint8 group)
    {
        if (Creature* speaker = me->FindNearestCreature(entry, 60.0f))
            speaker->AI()->Talk(group);
    }

    // Three Raging Invaders run at Hamuul, who holds the stairs ("the adds will never get past Hamuul").
    void SummonWave(Player* player)
    {
        Creature* hamuul = me->FindNearestCreature(NPC_HAMUUL_INVASION, 60.0f);
        for (Position const& pos : sanctuaryInvaderPos)
            if (Creature* invader = me->SummonCreature(NPC_RAGING_INVADER, pos, TEMPSUMMON_TIMED_DESPAWN_OUT_OF_COMBAT, 30000ms))
                invader->AI()->AttackStart(hamuul ? static_cast<Unit*>(hamuul) : player);
    }

    void Fail(Player* player)
    {
        if (player && player->GetQuestStatus(QUEST_THE_SANCTUARY_MUST_NOT_FALL) == QUEST_STATUS_INCOMPLETE)
        {
            player->CastSpell(player, SPELL_SANCTUARY_FAIL_QUEST, true);
            Talk(SAY_CONTROLLER_RETURN, player);
            player->FailQuest(QUEST_THE_SANCTUARY_MUST_NOT_FALL);
        }

        CleanUp(player);
    }

    void CleanUp(Player* player)
    {
        events.Reset();
        summons.DespawnAll();

        uint32 const playerSummons[] = { NPC_LORD_RHYOLITH_INVASION, NPC_MALORNE_INVASION, NPC_MALORNE_EVENT_CAMERA };
        for (uint32 entry : playerSummons)
            if (Creature* summon = FindInvasionSummonOf(me, entry, playerGuid, 150.0f))
                summon->DespawnOrUnsummon();

        if (player)
        {
            player->RemoveAurasDueToSpell(SPELL_SANCTUARY_SUMMON_CAMERA);
            player->RemoveAurasDueToSpell(SPELL_SANCTUARY_SUMMON_CONTROLLER);
        }

        playerGuid = ObjectGuid::Empty;
        me->DespawnOrUnsummon();
    }

    EventMap events;
    SummonList summons;
    ObjectGuid playerGuid;
    bool waveStopped = false;
};

void AddSC_mount_hyjal()
{
    new npc_garr();
    new npc_garr_firesworn();
    // new npc_lycanthoth();
    new npc_marion_wormswing();
    // new go_harpy_signal_fire();
    new npc_soft_target();
    new npc_angry_little_squirrel();
    new npc_wings_of_aviana();
    new npc_flamewaker_sentinel();
    new npc_flame_lieutenant();
    new npc_morthis_whisperwing();
    new npc_baron_geddon();
    new creature_script<npc_hyjal_aronus>("npc_hyjal_aronus");
    new creature_script<npc_hyjal_aronus_ride>("npc_hyjal_aronus_ride");

    new at_king_of_the_spider_hill();
    new spell_sethrias_roost_squad_aura();
    new spell_weakening();
    new spell_geddon_inferno();
    new aura_script<spell_twilight_firelance_equipped>("spell_twilight_firelance_equipped");
    new AreaTrigger_at_hyjal_alysra();
    new npc_hyjal_hamuul_invasion();
    new creature_script<npc_hyjal_malorne_event_controller>("npc_hyjal_malorne_event_controller");
    new creature_script<npc_hyjal_leyara_ritual>("npc_hyjal_leyara_ritual");
    new creature_script<npc_hyjal_ritual_of_flame_controller>("npc_hyjal_ritual_of_flame_controller");
    new aura_script<spell_hyjal_ritual_of_flame_power_bar>("spell_hyjal_ritual_of_flame_power_bar");
    new aura_script<spell_hyjal_protecting_druid>("spell_hyjal_protecting_druid");
}