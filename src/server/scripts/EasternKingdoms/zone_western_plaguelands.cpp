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

/* ScriptData
SDName: Western_Plaguelands
SD%Complete:
SDComment:
SDCategory: Western Plaguelands
EndScriptData */

/* ContentData
EndContentData */

#include "ScriptMgr.h"
#include "ScriptedCreature.h"
#include "ScriptedEscortAI.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellScript.h"
#include "SpellAuraEffects.h"
#include "TemporarySummon.h"

enum eQuests
{
    QUEST_SCHOLOMANCER_A = 27162,
    QUEST_SCHOLOMANCER_H = 26924,
};

enum eCreatures
{
    NPC_THASSARIAN           = 44453,
    NPC_KOLTIRA_DEATHVIEWER  = 44452,
    NPC_DARK_MASTER_GANDLING = 44323,

    FACTION_ANDORHAL_HELPER  = 1727, // friendly to Alliance and Horde players, hostile to monsters (Gandling = faction 21)
};

enum eSpells
{
    SPELL_SHADOWBOLT      = 79932,
    SPELL_SHADOW_ERUPTION = 79932, // real id is 86845 (shadow pools), untested, left as it was
    SPELL_SHADOW_PRISON   = 86780, // 15 s stun, nothing else (SpellEffect: Apply Aura Stun)
};

enum eEvents
{
    EVENT_SHADOW_BOLT = 1,
    EVENT_SHADOW_ERUPTION,
};

enum eTalks
{
    // Darkmaster Gandling, creature_text 44323
    SAY_INTRO,      // Prepare to die, $r!
    SAY_SPECIAL_1,  // Your life is forfeit.
    SAY_SPECIAL_2,  // Enough of this. The Cult of the Damned doesn't need Andorhal...

    // Thassarian 44453 and Koltira Deathweaver 44452 share the first groups
    SAY_HELPER_QUEST_ACCEPT = 0, // 45516
    SAY_HELPER_BATTLE_CRY   = 1, // 45042 / 45043
    SAY_HELPER_WHISPER      = 10, // Thassarian 45056
    SAY_KOLTIRA_WHISPER     = 5,  // Koltira 45056

    // dialogue after Gandling left, see broadcast_text 45045-45055
    SAY_THASSARIAN_1       = 2, // 45045
    SAY_KOLTIRA_1          = 2, // 45046
    SAY_THASSARIAN_LAUGH   = 3, // 45047
    SAY_THASSARIAN_2       = 4, // 45048
    SAY_KOLTIRA_2          = 3, // 45049
    SAY_THASSARIAN_3       = 5, // 45050
    SAY_THASSARIAN_4       = 6, // 45051
    SAY_THASSARIAN_5       = 7, // 45052
    SAY_KOLTIRA_3          = 4, // 45053
    SAY_THASSARIAN_LAUGH_2 = 8, // 45054
    SAY_THASSARIAN_6       = 9, // 45055
};

enum eActions
{
    ACTION_HELP_AGAINST_GANDLING = 1, // battle cry, attack Gandling
    ACTION_GANDLING_LEFT         = 2, // both helpers: stop fighting and go home; Thassarian also runs the dialogue with Koltira and whispers the players
};

// Dark Master Gandling 44323
struct npc_dark_master_gandling_quest : public ScriptedAI
{
    npc_dark_master_gandling_quest(Creature* creature) : ScriptedAI(creature), eventDone(false) { }

    EventMap events;
    bool eventDone;

    void Reset() override
    {
        SetCombatMovement(false);
        events.Reset();
        eventDone = false;
        me->RemoveFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_NPC | UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_PACIFIED);
    }

    // The outro ends combat on its own; an evade in the middle would Reset() him and open him up for another "kill"
    void EnterEvadeMode(EvadeReason why) override
    {
        if (eventDone)
            return;

        ScriptedAI::EnterEvadeMode(why);
    }

    void JustEngagedWith(Unit* who) override
    {
        Talk(SAY_INTRO);
        events.ScheduleEvent(EVENT_SHADOW_BOLT, urand(1.5 * IN_MILLISECONDS, 3 * IN_MILLISECONDS));
        events.ScheduleEvent(EVENT_SHADOW_ERUPTION, 12 * IN_MILLISECONDS);
    }

    void DamageTaken(Unit* attacker, uint32& damage) override
    {
        if (eventDone)
        {
            // Thassarian and Koltira hit him for real, but nobody finishes him: he leaves on his own
            if (damage >= me->GetHealth())
                damage = me->GetHealth() - 1;
            return;
        }

        // "At low health, Gandling traps the hero within a shadow prison" (threshold itself is not documented)
        if (!me->HealthBelowPctDamaged(15, damage))
            return;

        damage = 0;
        eventDone = true;
        events.Reset();
        me->InterruptNonMeleeSpells(true);
        me->SetReactState(REACT_PASSIVE);
        me->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_PACIFIED);
        Talk(SAY_SPECIAL_1);

        Unit* victim = attacker ? attacker->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        if (!victim)
            victim = attacker;
        if (victim)
            DoCast(victim, SPELL_SHADOW_PRISON);

        // Thassarian and Koltira stand in the square (sniff: 1291,-1531 and 1289,-1536) and now join in
        me->m_Events.Schedule(2500, [this]() { CallHelper(NPC_THASSARIAN); });
        me->m_Events.Schedule(3500, [this]() { CallHelper(NPC_KOLTIRA_DEATHVIEWER); });

        // "Koltira Deathweaver and Thassarian arrive and break the hero out of the prison"
        me->m_Events.Schedule(6000, [this]()
        {
            me->InterruptNonMeleeSpells(true);
            std::list<Player*> players;
            GetPlayerListInGrid(players, me, 100.0f);
            for (Player* player : players)
                player->RemoveAurasDueToSpell(SPELL_SHADOW_PRISON);
        });

        me->m_Events.Schedule(10000, [this]()
        {
            Talk(SAY_SPECIAL_2);
            HandleCompleteQuest();
        });

        // "Darkmaster Gandling teleports away from the battlefield" (no teleport visual known, he just leaves)
        me->m_Events.Schedule(14000, [this]()
        {
            if (Creature* thassarian = me->FindNearestCreature(NPC_THASSARIAN, 40.0f))
                thassarian->AI()->DoAction(ACTION_GANDLING_LEFT);
            if (Creature* koltira = me->FindNearestCreature(NPC_KOLTIRA_DEATHVIEWER, 40.0f))
                koltira->AI()->DoAction(ACTION_GANDLING_LEFT);
            me->CombatStop(true);
            me->DespawnOrUnsummon();
        });
    }

    void UpdateAI(uint32 diff) override
    {
        if (eventDone)
            return;

        if (!UpdateVictim())
            return;

        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;

        events.Update(diff);

        while (uint32 eventId = events.ExecuteEvent())
        {
            switch (eventId)
            {
                case EVENT_SHADOW_BOLT:
                    if (Unit* target = me->GetVictim())
                        DoCast(target, SPELL_SHADOWBOLT);

                    events.ScheduleEvent(EVENT_SHADOW_BOLT, urand(3.1 * IN_MILLISECONDS, 3.5 * IN_MILLISECONDS));
                    break;
                case EVENT_SHADOW_ERUPTION:
                    if (Unit* target = me->GetVictim())
                        DoCast(target, SPELL_SHADOW_ERUPTION);

                    events.ScheduleEvent(EVENT_SHADOW_ERUPTION, 14 * IN_MILLISECONDS);
                    break;
            }
        }
    }

    private:
        void CallHelper(uint32 entry)
        {
            if (Creature* helper = me->FindNearestCreature(entry, 40.0f))
                helper->AI()->DoAction(ACTION_HELP_AGAINST_GANDLING);
        }

        // Both factions share the objective (quest_objective: 44323 for 27162 and 26924)
        void HandleCompleteQuest()
        {
            std::list<Player*> players;
            GetPlayerListInGrid(players, me, 100.0f);
            for (Player* player : players)
                if (player->GetQuestStatus(QUEST_SCHOLOMANCER_A) == QUEST_STATUS_INCOMPLETE || player->GetQuestStatus(QUEST_SCHOLOMANCER_H) == QUEST_STATUS_INCOMPLETE)
                    player->KilledMonsterCredit(me->GetEntry());
        }
};

// Thassarian 44453 and Koltira Deathweaver 44452: quest givers in the camps, helpers in the square next to Gandling
class npc_scholomancer_helper : public CreatureScript
{
    public:
        npc_scholomancer_helper(char const* name) : CreatureScript(name) { }

        bool OnQuestAccept(Player* /*player*/, Creature* creature, Quest const* quest) override
        {
            if (quest->GetQuestId() == QUEST_SCHOLOMANCER_A || quest->GetQuestId() == QUEST_SCHOLOMANCER_H)
                creature->AI()->Talk(SAY_HELPER_QUEST_ACCEPT);

            return true;
        }

        struct npc_scholomancer_helperAI : public ScriptedAI
        {
            npc_scholomancer_helperAI(Creature* creature) : ScriptedAI(creature) { }

            void Reset() override
            {
                // They only fight when Gandling's script calls them, not whatever walks past the square
                me->SetReactState(REACT_PASSIVE);

                // The helpers in the square (spawns next to Gandling) must be friendly to Alliance and Horde players and
                // unattackable for them; the questgivers in the camps (190+ yards away) keep their own faction.
                // Faction 1727 (friendly to players of both factions, hostile to monsters) instead of 35: with 35 Gandling
                // (faction 21) is neutral to them and Unit::IsValidAttackTarget refuses the creature-vs-creature attack,
                // so the helpers could not fight him. IMMUNE_TO_NPC (template flags) is removed for the same reason
                // (ThreatReference::FlagsAllowFighting checks it in both directions).
                if (me->GetHomePosition().GetExactDist2d(1288.65f, -1536.47f) < 40.0f)
                {
                    me->SetFaction(FACTION_ANDORHAL_HELPER);
                    me->RemoveFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_NPC);
                    me->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_NON_ATTACKABLE);
                }
            }

            void DoAction(int32 action) override
            {
                switch (action)
                {
                    case ACTION_HELP_AGAINST_GANDLING:
                        if (Creature* gandling = me->FindNearestCreature(NPC_DARK_MASTER_GANDLING, 40.0f))
                        {
                            Talk(SAY_HELPER_BATTLE_CRY);
                            me->GetThreatManager().AddThreat(gandling, 1.0f, nullptr, true, true);
                            AttackStart(gandling);
                        }
                        break;
                    case ACTION_GANDLING_LEFT:
                        // Gandling is gone: end the fight (nobody else may stay on the threat list) and walk back to the spawn
                        me->CombatStop(true);
                        me->GetThreatManager().ClearAllThreat();
                        me->AttackStop();
                        me->GetMotionMaster()->MoveTargetedHome();
                        // Unit::Attack removed IMMUNE_TO_PC when the helper engaged Gandling; put it back so players cannot
                        // attack the helpers in the square afterwards (440)
                        if (me->GetHomePosition().GetExactDist2d(1288.65f, -1536.47f) < 40.0f)
                            me->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_NON_ATTACKABLE);
                        if (me->GetEntry() == NPC_THASSARIAN)
                            StartDialogue();
                        break;
                }
            }

            void UpdateAI(uint32 /*diff*/) override
            {
                if (!UpdateVictim())
                    return;

                DoMeleeAttackIfReady();
            }

            private:
                // Order and lines: Wowpedia "Scholomancer (Alliance)" / WoWWiki "Scholomancer (Horde)"; the pauses are a guess
                void StartDialogue()
                {
                    uint32 delay = 3000;
                    ScheduleTalk(delay, NPC_THASSARIAN, SAY_THASSARIAN_1);            delay += 6000;
                    ScheduleTalk(delay, NPC_KOLTIRA_DEATHVIEWER, SAY_KOLTIRA_1);      delay += 6000;
                    ScheduleTalk(delay, NPC_THASSARIAN, SAY_THASSARIAN_LAUGH);        delay += 3000;
                    ScheduleTalk(delay, NPC_THASSARIAN, SAY_THASSARIAN_2);            delay += 5000;
                    ScheduleTalk(delay, NPC_KOLTIRA_DEATHVIEWER, SAY_KOLTIRA_2);      delay += 7000;
                    ScheduleTalk(delay, NPC_THASSARIAN, SAY_THASSARIAN_3);            delay += 5000;
                    ScheduleTalk(delay, NPC_THASSARIAN, SAY_THASSARIAN_4);            delay += 7000;
                    ScheduleTalk(delay, NPC_THASSARIAN, SAY_THASSARIAN_5);            delay += 7000;
                    ScheduleTalk(delay, NPC_KOLTIRA_DEATHVIEWER, SAY_KOLTIRA_3);      delay += 5000;
                    ScheduleTalk(delay, NPC_THASSARIAN, SAY_THASSARIAN_LAUGH_2);      delay += 3000;
                    ScheduleTalk(delay, NPC_THASSARIAN, SAY_THASSARIAN_6);            delay += 5000;

                    // Thassarian whispers the Alliance players, Koltira the Horde players
                    me->m_Events.Schedule(delay, [this]()
                    {
                        Creature* koltira = me->FindNearestCreature(NPC_KOLTIRA_DEATHVIEWER, 40.0f);
                        std::list<Player*> players;
                        GetPlayerListInGrid(players, me, 100.0f);
                        for (Player* player : players)
                        {
                            if (player->GetQuestStatus(QUEST_SCHOLOMANCER_A) == QUEST_STATUS_COMPLETE)
                                Talk(SAY_HELPER_WHISPER, player);
                            else if (koltira && player->GetQuestStatus(QUEST_SCHOLOMANCER_H) == QUEST_STATUS_COMPLETE)
                                koltira->AI()->Talk(SAY_KOLTIRA_WHISPER, player);
                        }
                    });
                }

                void ScheduleTalk(uint32 delay, uint32 entry, uint8 group)
                {
                    me->m_Events.Schedule(delay, [this, entry, group]()
                    {
                        if (entry == NPC_THASSARIAN)
                            Talk(group);
                        else if (Creature* other = me->FindNearestCreature(entry, 40.0f))
                            other->AI()->Talk(group);
                    });
                }
        };

        CreatureAI* GetAI(Creature* creature) const override
        {
            return new npc_scholomancer_helperAI(creature);
        }
};

/*######
## The Reckoning (27144)
######*/

enum TheReckoning
{
    QUEST_THE_RECKONING                         = 27144,

    NPC_RECKONING_SYLVANAS                      = 45111,
    NPC_RECKONING_KOLTIRA                       = 45112,
    NPC_RECKONING_PORTAL                        = 45114,
    NPC_RECKONING_CAMERA                        = 45113,
    NPC_RECKONING_DOPPELGANGER                  = 45127,

    SPELL_RECKONING_FORCE_PHASE                 = 84252,
    SPELL_RECKONING_SUMMON_SYLVANAS             = 84208,
    SPELL_RECKONING_SUMMON_KOLTIRA              = 84209,
    SPELL_RECKONING_SUMMON_PORTAL               = 84218,
    SPELL_RECKONING_CANCEL_PHASE_AND_TELEPORT   = 84257,
    SPELL_RECKONING_SUMMON_CAMERA               = 84211,
    SPELL_RECKONING_SUMMON_DOPPELGANGER         = 84258,
    SPELL_RECKONING_MIRROR_IMAGE                = 84259,
    SPELL_RECKONING_CHAIN                       = 84239,
    SPELL_RECKONING_CHANNEL_SYLVANAS            = 84214,
    SPELL_RECKONING_CHANNEL_KOLTIRA             = 84219,
    SPELL_RECKONING_CHANNEL_PORTAL              = 84221,

    // Reckoning Event Camera 45113 (Vehicle 1079). The seats' CameraModes 42/43 (flags 0x144) take the passenger, the player, as
    // the first camera target and the player's channel object as the second (base 1; flag 0x40, and no 0x20 hop to the vehicle).
    // The player aims the view with The Reckoning: Channel Target Sylvanas/Koltira/Portal (infinite dummy channels, castable while
    // on a vehicle). Without a channel both offsets are taken from the player, and the view tilts up into the hall's ceiling:
    // 63 degrees for mode 42, 45 for mode 43. The camera keeps its sniffed facing (84211's spell_target_position, east).
    // Seat 0 (VehicleSeat 8465, attachment 13 + (8.5, 1, 1.2), mode 42, FOV 140): 1.9 yd behind Sylvanas and 1.6 yd up; the eye
    // 1 yd further back from the channel target, looking 2 yd above it. Seats 1 and 2 (8466/8467, attachments 14/15 + (-1, 2, 3)
    // and (0, 4, 4), mode 43, FOV 70): 5-6 yd above the floor north of the camera, looking 3 yd beyond the target and 3 yd up.
    // The client divides a CameraMode's FOV by sqrt(aspect^2 + 1) for the vertical one: at 16:9 mode 42 shows about +-34 degrees
    // vertically and +-51 horizontally, mode 43 only +-17 and +-29, so seats 1 and 2 only frame targets 8 yd or more away
    RECKONING_SEAT_WIDE                         = 0,
    RECKONING_SEAT_CLOSE                        = 1,
    RECKONING_SEAT_HIGH                         = 2,

    // Lady Sylvanas Windrunner 45111
    TALK_RECKONING_SUMMONS                      = 0,    // Koltira!  Your queen summons you!
    TALK_RECKONING_INSOLENCE                    = 1,    // Enough of this insolence...
    TALK_RECKONING_NO_THANKS                    = 2,    // No thanks to you...
    TALK_RECKONING_SECRET                       = 3,    // I know your secret, Koltira...
    TALK_RECKONING_WEAK                         = 4,    // Arthas clearly failed...
    TALK_RECKONING_BENEATH                      = 5,    // Fortunately, I have agents... Beneath the Undercity you go.
    TALK_RECKONING_QUIET                        = 6,    // Shh... quiet, death knight...
    TALK_RECKONING_THANK_ME                     = 7,    // You can thank me later.

    // Koltira Deathweaver 45112
    TALK_RECKONING_DELIVER                      = 0,    // Your highness.  I deliver to you... Andorhal.
    TALK_RECKONING_VICTORIOUS                   = 1,    // I... your majesty, we were victorious!
    TALK_RECKONING_STAMMER                      = 2,    // Y... your majesty...
    TALK_RECKONING_NO                           = 3,    // No!

    EVENT_RECKONING_START                       = 1,    // 1-14: the scene, in order
    EVENT_RECKONING_CHECK_PLAYER                = 20,

    POINT_RECKONING_BEFORE_QUEEN                = 1,
    POINT_RECKONING_INTO_PORTAL                 = 2
};

// Where Koltira kneels before his queen. Ours: 1.6 yd north-west of the doppelganger (84258) and 5 yd from Sylvanas (84208), inside
// the ring of seasonal candles around the double (1.55 yd from the nearest). From seat 0 aimed at him his head is on the axis, with
// Sylvanas and the double 10 degrees to the side; from seat 0 aimed at Sylvanas it is 13 degrees right and 8 down.
Position const ReckoningKoltiraStop = { 1541.50f, -1687.30f, 57.42f };

// The scene's actors are the player's personal summons (SummonProperties 492), so they are found from the player's side
static Creature* FindReckoningActorOf(Player* player, uint32 entry, float range = 100.0f)
{
    std::list<Creature*> creatures;
    player->GetCreatureListWithEntryInGrid(creatures, entry, range);
    for (Creature* creature : creatures)
        if (creature->IsAlive() && creature->IsSummon() && creature->ToTempSummon()->GetSummonerGUID() == player->GetGUID())
            return creature;
    return nullptr;
}

static uint32 ReckoningChannelSpellFor(uint32 targetEntry)
{
    switch (targetEntry)
    {
        case NPC_RECKONING_KOLTIRA:
            return SPELL_RECKONING_CHANNEL_KOLTIRA;
        case NPC_RECKONING_PORTAL:
            return SPELL_RECKONING_CHANNEL_PORTAL;
        default:
            return SPELL_RECKONING_CHANNEL_SYLVANAS;
    }
}

// Aims the seated player's view at one of the player's actors: the player channels on it (see the seat comment above). Only
// after boarding, since entering a vehicle interrupts the passenger's spells. Kept if the player already channels on that actor.
static void AimReckoningCamera(Player* player, uint32 targetEntry)
{
    Creature* target = FindReckoningActorOf(player, targetEntry);
    if (!target || !player->GetVehicle())
        return;

    uint32 const spellId = ReckoningChannelSpellFor(targetEntry);
    if (Spell const* channel = player->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        if (channel->GetSpellInfo()->Id == spellId && player->GetGuidValue(UNIT_FIELD_CHANNEL_OBJECT) == target->GetGUID())
            return;

    player->InterruptSpell(CURRENT_CHANNELED_SPELL);
    player->CastSpell(player, spellId, true);
}

// Stops the aiming channel, on every way out of the scene
static void StopReckoningAim(Player* player)
{
    if (Spell const* channel = player->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
    {
        uint32 const id = channel->GetSpellInfo()->Id;
        if (id == SPELL_RECKONING_CHANNEL_SYLVANAS || id == SPELL_RECKONING_CHANNEL_KOLTIRA || id == SPELL_RECKONING_CHANNEL_PORTAL)
            player->InterruptSpell(CURRENT_CHANNELED_SPELL);
    }
}

// 44451 - Lady Sylvanas Windrunner (the Forsaken camp in Andorhal)
// Starts The Reckoning on accepting it, and again from her menu if the scene was cut short (logout, death, leaving)
struct npc_wpl_sylvanas_andorhal : public ScriptedAI
{
    npc_wpl_sylvanas_andorhal(Creature* creature) : ScriptedAI(creature) { }

    void OnQuestAccept(Player* player, Quest const* quest) override
    {
        if (quest->GetQuestId() == QUEST_THE_RECKONING)
            StartReckoning(player);
    }

    bool OnGossipHello(Player* player) override
    {
        if (player->GetQuestStatus(QUEST_THE_RECKONING) == QUEST_STATUS_INCOMPLETE)
            StartReckoning(player);
        return false;
    }

    // The Reckoning: Force Phase puts the player into phase 269 "Andorhal 05 - Andorhal Event", where the scene's Sylvanas and Koltira
    // are summoned at their spell_target_position spots; Sylvanas runs the scene. The player watches it through the Reckoning Event
    // Camera, and a doppelganger with the player's looks stands before Sylvanas in the player's place (Mirror Image Aura: display
    // and weapons, its target set by a condition)
    static void StartReckoning(Player* player)
    {
        if (player->HasAura(SPELL_RECKONING_FORCE_PHASE) || FindReckoningActorOf(player, NPC_RECKONING_SYLVANAS)
            || FindReckoningActorOf(player, NPC_RECKONING_CAMERA))
            return;

        player->CastSpell(player, SPELL_RECKONING_FORCE_PHASE, true);
        player->CastSpell(player, SPELL_RECKONING_SUMMON_SYLVANAS, true);
        player->CastSpell(player, SPELL_RECKONING_SUMMON_KOLTIRA, true);
        player->CastSpell(player, SPELL_RECKONING_SUMMON_DOPPELGANGER, true);
        player->CastSpell(player, SPELL_RECKONING_MIRROR_IMAGE, true);

        // The camera's summon (SummonProperties 161, a vehicle) seats its summoner with Ride Vehicle 46598, in seat 0: the first seat
        // that can be entered. A player already on a vehicle watches in person, as before.
        if (!player->GetVehicle())
        {
            player->CastSpell(player, SPELL_RECKONING_SUMMON_CAMERA, true);
            // First shot, once seated: Sylvanas from seat 0
            if (Creature* camera = FindReckoningActorOf(player, NPC_RECKONING_CAMERA))
                if (player->GetVehicleBase() == camera)
                    AimReckoningCamera(player, NPC_RECKONING_SYLVANAS);
        }
    }
};

// 45111 - Lady Sylvanas Windrunner (The Reckoning)
// Calls Koltira down, condemns him, sends him through a portal to the Undercity, credits the player and ends the phase. Every way
// out (the player logs out, dies, walks away, gets out of the camera or abandons the quest) ends the scene once; only the full scene
// credits. She also moves the player between the camera's seats.
struct npc_wpl_reckoning_sylvanas : public ScriptedAI
{
    npc_wpl_reckoning_sylvanas(Creature* creature) : ScriptedAI(creature), _finished(false), _seated(false), _boardTries(0),
        _shotSeat(RECKONING_SEAT_WIDE), _shotEntry(NPC_RECKONING_SYLVANAS) { }

    void IsSummonedBy(Unit* summoner) override
    {
        _playerGUID = summoner->GetGUID();
        me->SetReactState(REACT_PASSIVE);
        me->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC);
        _events.ScheduleEvent(EVENT_RECKONING_START, 2s);
        _events.ScheduleEvent(EVENT_RECKONING_CHECK_PLAYER, 1s);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 diff) override
    {
        _events.Update(diff);

        while (uint32 eventId = _events.ExecuteEvent())
        {
            Player* player = ObjectAccessor::GetPlayer(*me, _playerGUID);
            if (eventId == EVENT_RECKONING_CHECK_PLAYER)
            {
                if (!player || !player->IsAlive() || !player->IsWithinDistInMap(me, 60.0f) || !player->HasAura(SPELL_RECKONING_FORCE_PHASE)
                    || player->GetQuestStatus(QUEST_THE_RECKONING) != QUEST_STATUS_INCOMPLETE)
                {
                    End(player, false);
                    return;
                }

                // Getting out of the camera ends the scene like walking away. Not seated after a second (Ride Vehicle failed): seat
                // 0 is named once; without a camera the player watches in person.
                Creature* camera = FindReckoningActorOf(player, NPC_RECKONING_CAMERA);
                if (camera && player->GetVehicleBase() == camera)
                {
                    _seated = true;
                    if (player->GetTransSeat() != _shotSeat)
                        SetCameraSeat(player, _shotSeat);
                    // The channel that aims the view is gone or never took (seated by the retry below): aim again
                    AimReckoningCamera(player, _shotEntry);
                }
                else if (_seated)
                {
                    End(player, false);
                    return;
                }
                else if (camera && !player->GetVehicle() && ++_boardTries == 1)
                    player->EnterVehicle(camera, RECKONING_SEAT_WIDE);

                _events.ScheduleEvent(EVENT_RECKONING_CHECK_PLAYER, 1s);
                continue;
            }

            if (!player)
                continue;

            Creature* koltira = FindReckoningActorOf(player, NPC_RECKONING_KOLTIRA);
            switch (eventId)
            {
                case EVENT_RECKONING_START:
                    Talk(TALK_RECKONING_SUMMONS, player);
                    if (koltira)
                    {
                        koltira->SetWalk(true);
                        koltira->GetMotionMaster()->MovePoint(POINT_RECKONING_BEFORE_QUEEN, ReckoningKoltiraStop);
                    }
                    _events.ScheduleEvent(EVENT_RECKONING_START + 1, 9s);
                    break;
                case EVENT_RECKONING_START + 1:
                    SetShot(player, RECKONING_SEAT_WIDE, NPC_RECKONING_KOLTIRA);
                    if (koltira)
                    {
                        koltira->SetFacingToObject(me);
                        koltira->HandleEmoteCommand(EMOTE_ONESHOT_KNEEL);
                        koltira->AI()->Talk(TALK_RECKONING_DELIVER, player);
                    }
                    _events.ScheduleEvent(EVENT_RECKONING_START + 2, 5s);
                    break;
                case EVENT_RECKONING_START + 2:
                    Talk(TALK_RECKONING_INSOLENCE, player);
                    _events.ScheduleEvent(EVENT_RECKONING_START + 3, 7s);
                    break;
                case EVENT_RECKONING_START + 3:
                    if (koltira)
                        koltira->AI()->Talk(TALK_RECKONING_VICTORIOUS, player);
                    _events.ScheduleEvent(EVENT_RECKONING_START + 4, 5s);
                    break;
                case EVENT_RECKONING_START + 4:
                    Talk(TALK_RECKONING_NO_THANKS, player);
                    _events.ScheduleEvent(EVENT_RECKONING_START + 5, 7s);
                    break;
                case EVENT_RECKONING_START + 5:
                    SetShot(player, RECKONING_SEAT_HIGH, NPC_RECKONING_SYLVANAS);
                    Talk(TALK_RECKONING_SECRET, player);
                    _events.ScheduleEvent(EVENT_RECKONING_START + 6, 7s);
                    break;
                case EVENT_RECKONING_START + 6:
                    if (koltira)
                        koltira->AI()->Talk(TALK_RECKONING_STAMMER, player);
                    _events.ScheduleEvent(EVENT_RECKONING_START + 7, 4s);
                    break;
                case EVENT_RECKONING_START + 7:
                    Talk(TALK_RECKONING_WEAK, player);
                    _events.ScheduleEvent(EVENT_RECKONING_START + 8, 6s);
                    break;
                case EVENT_RECKONING_START + 8:
                    Talk(TALK_RECKONING_BENEATH, player);
                    player->CastSpell(player, SPELL_RECKONING_SUMMON_PORTAL, true);
                    SetShot(player, RECKONING_SEAT_CLOSE, NPC_RECKONING_PORTAL);
                    _events.ScheduleEvent(EVENT_RECKONING_START + 9, 6s);
                    break;
                case EVENT_RECKONING_START + 9:
                    if (koltira)
                        koltira->AI()->Talk(TALK_RECKONING_NO, player);
                    _events.ScheduleEvent(EVENT_RECKONING_START + 10, 3s);
                    break;
                case EVENT_RECKONING_START + 10:
                    Talk(TALK_RECKONING_QUIET, player);
                    if (koltira)
                        if (Creature* portal = FindReckoningActorOf(player, NPC_RECKONING_PORTAL))
                        {
                            // The Reckoning: Chain 01 (channelled, 15 s; its target, Koltira, set by a condition) drags him in
                            portal->CastSpell(koltira, SPELL_RECKONING_CHAIN, true);
                            koltira->SetWalk(true);
                            koltira->GetMotionMaster()->MovePoint(POINT_RECKONING_INTO_PORTAL, portal->GetPosition());
                        }
                    _events.ScheduleEvent(EVENT_RECKONING_START + 11, 5s);
                    break;
                case EVENT_RECKONING_START + 11:
                    // Back behind Sylvanas before Koltira and the portal go, so the channel never loses its target
                    SetShot(player, RECKONING_SEAT_WIDE, NPC_RECKONING_SYLVANAS);
                    if (koltira)
                        koltira->DespawnOrUnsummon();
                    if (Creature* portal = FindReckoningActorOf(player, NPC_RECKONING_PORTAL))
                        portal->DespawnOrUnsummon(2 * IN_MILLISECONDS);
                    _events.ScheduleEvent(EVENT_RECKONING_START + 12, 2s);
                    break;
                case EVENT_RECKONING_START + 12:
                    me->SetFacingToObject(player);
                    Talk(TALK_RECKONING_THANK_ME, player);
                    _events.ScheduleEvent(EVENT_RECKONING_START + 13, 4s);
                    break;
                case EVENT_RECKONING_START + 13:
                    End(player, true);
                    return;
                default:
                    break;
            }
        }
    }

private:
    // One shot of the scene (ours: which seat shows which actor when). Seat 0 on Sylvanas while Koltira comes down, on him from his
    // kneel through their exchange, on her again at the end; seat 2 on Sylvanas (8 yd) for the accusation; seat 1 on the portal
    // (11 yd) while he is dragged in. Seats 1 and 2 never aim at Koltira: he stands too close to them for their narrow view.
    void SetShot(Player* player, int8 seatId, uint32 targetEntry)
    {
        _shotSeat = seatId;
        _shotEntry = targetEntry;
        SetCameraSeat(player, seatId);
        AimReckoningCamera(player, targetEntry);
    }

    // Moves the player to another seat of the camera, whose CameraMode the client then uses. Unit::ChangeSeat takes the passenger off
    // and seats them again within the call (Unit::SetVehicle stays set), so the check above never sees an empty seat.
    static void SetCameraSeat(Player* player, int8 seatId)
    {
        Creature* camera = FindReckoningActorOf(player, NPC_RECKONING_CAMERA);
        if (!camera || player->GetVehicleBase() != camera || player->GetTransSeat() == seatId)
            return;

        player->ChangeSeat(seatId);
        // Vehicle::RemovePassenger's Parachute for a rider in flight form; nobody got out
        player->RemoveAurasDueToSpell(VEHICLE_SPELL_PARACHUTE);
    }

    // Out of the camera, then Cancel Phase and Teleport once getting off is over, as npc_hillsbrad_scene_camera::Finish: a teleport
    // sent in the same tick as the exit leaves the client's view stuck in the camera. Until then the player hovers (gravity off, no
    // root: a root's stop spline replaces the exit's). Gravity comes back after the teleport, and once more a little later because
    // the client's own movement packets overwrite the server's flags. A player who left the camera with its Leave Vehicle button is
    // not held (hover false) but still gets the delay: the check that notices it can run in the same tick as the exit packet.
    static void SetDownFromCamera(Player* player, bool hover)
    {
        player->m_Events.AddLambdaEventAtOffset([player, hover]()
        {
            if (!player->IsInWorld())
                return;

            if (player->IsAlive() && !player->GetVehicle())
            {
                player->CastSpell(player, SPELL_RECKONING_CANCEL_PHASE_AND_TELEPORT, true);
                if (!player->IsBeingTeleported())
                    if (SpellTargetPosition const* dest = sSpellMgr->GetSpellTargetPosition(SPELL_RECKONING_CANCEL_PHASE_AND_TELEPORT, EFFECT_1))
                        if (dest->target_mapId == player->GetMapId())
                            player->NearTeleportTo(dest->target_X, dest->target_Y, dest->target_Z, dest->target_Orientation);
            }
            player->RemoveAurasDueToSpell(SPELL_RECKONING_FORCE_PHASE);

            if (!hover)
                return;

            for (uint32 delay : { 100, 1500 })
                player->m_Events.AddLambdaEventAtOffset([player]()
                {
                    if (!player->IsInWorld() || player->GetVehicle() || player->IsInFlight() || player->HasAuraType(SPELL_AURA_FLY)
                        || player->HasAuraType(SPELL_AURA_MOD_INCREASE_MOUNTED_FLIGHT_SPEED))
                        return;

                    if (!player->SetDisableGravity(false))
                    {
                        TC_LOG_DEBUG("scripts", "npc_wpl_reckoning_sylvanas: %s had no MOVEMENTFLAG_DISABLE_GRAVITY left on the server, sending the gravity enable anyway",
                            player->GetName().c_str());
                        player->SetDisableGravity(false, true);
                    }
                }, delay);
        }, 300);
    }

    void End(Player* player, bool credit)
    {
        if (_finished)
            return;
        _finished = true;
        _events.Reset();

        if (player)
        {
            StopReckoningAim(player);
            if (credit && player->GetQuestStatus(QUEST_THE_RECKONING) == QUEST_STATUS_INCOMPLETE)
                player->KilledMonsterCredit(NPC_RECKONING_SYLVANAS);

            for (uint32 entry : { NPC_RECKONING_KOLTIRA, NPC_RECKONING_PORTAL, NPC_RECKONING_DOPPELGANGER })
                if (Creature* actor = FindReckoningActorOf(player, entry))
                    actor->DespawnOrUnsummon();

            // The camera is the player's minion: getting out also unsummons it (Unit::_ExitVehicle)
            Creature* camera = FindReckoningActorOf(player, NPC_RECKONING_CAMERA);
            bool const seated = camera && player->GetVehicleBase() == camera;
            if (seated)
            {
                player->ExitVehicle();
                player->SetDisableGravity(true);
            }
            if (camera)
                camera->DespawnOrUnsummon(500);

            // Seated now, or got out by themselves (the camera already gone with the exit)
            if (seated || _seated)
                SetDownFromCamera(player, seated);
            // Cancel Phase and Teleport: removes the Force Phase and sets the player down by the camp (spell_target_position)
            else if (player->HasAura(SPELL_RECKONING_FORCE_PHASE))
            {
                if (player->IsAlive() && player->IsInWorld())
                    player->CastSpell(player, SPELL_RECKONING_CANCEL_PHASE_AND_TELEPORT, true);
                player->RemoveAurasDueToSpell(SPELL_RECKONING_FORCE_PHASE);
            }
        }

        me->DespawnOrUnsummon(credit ? 1 * IN_MILLISECONDS : 0);
    }

    EventMap _events;
    ObjectGuid _playerGUID;
    bool _finished;
    bool _seated;
    uint8 _boardTries;
    int8 _shotSeat;
    uint32 _shotEntry;
};

// 45112 - Koltira Deathweaver, 45114 - Portal to Undercity, 45127 - Your Doppelganger, 45113 - Reckoning Event Camera (The Reckoning)
// Actors only: they never fight; Sylvanas moves and voices Koltira and moves the player between the camera's seats
struct npc_wpl_reckoning_actor : public ScriptedAI
{
    npc_wpl_reckoning_actor(Creature* creature) : ScriptedAI(creature) { }

    void IsSummonedBy(Unit* summoner) override
    {
        _playerGUID = summoner->GetGUID();
        me->SetReactState(REACT_PASSIVE);
        me->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC);
        if (me->GetEntry() == NPC_RECKONING_CAMERA)
            me->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NOT_SELECTABLE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    // Nobody to play to: the player is gone or the scene ended without despawning this actor
    void UpdateAI(uint32 diff) override
    {
        if (_checkTimer > diff)
        {
            _checkTimer -= diff;
            return;
        }
        _checkTimer = 2 * IN_MILLISECONDS;

        Player* player = ObjectAccessor::GetPlayer(*me, _playerGUID);
        if (!player || !player->HasAura(SPELL_RECKONING_FORCE_PHASE) || !FindReckoningActorOf(player, NPC_RECKONING_SYLVANAS))
            me->DespawnOrUnsummon();
    }

private:
    ObjectGuid _playerGUID;
    uint32 _checkTimer = 2 * IN_MILLISECONDS;
};

// 84259 - Mirror Image Aura (The Reckoning)
// The player's own doppelganger takes the player's looks (effect 0, CLONE_CASTER) and weapons: effects 1 and 2 are script effects
// whose values are Copy Weapon 41055 and Copy Off-hand Weapon 45206, which the player casts on the double (spell_gen_clone_weapon
// then puts the copy auras on it). The condition only names the entry; group members see each other's doppelgangers (both stand on
// 84258's spot), so the target is the caster's own.
class spell_wpl_reckoning_mirror_image : public SpellScript
{
    PrepareSpellScript(spell_wpl_reckoning_mirror_image);

    void SelectOwnDouble(WorldObject*& target)
    {
        if (Player* player = GetCaster()->ToPlayer())
            if (Creature* own = FindReckoningActorOf(player, NPC_RECKONING_DOPPELGANGER, 40.0f))
                target = own;
    }

    void HandleCopyWeapon(SpellEffIndex effIndex)
    {
        PreventHitDefaultEffect(effIndex);
        if (Unit* target = GetHitUnit())
            GetCaster()->CastSpell(target, uint32(GetEffectValue()), true);
    }

    void Register() override
    {
        OnObjectTargetSelect += SpellObjectTargetSelectFn(spell_wpl_reckoning_mirror_image::SelectOwnDouble, EFFECT_0, TARGET_UNIT_NEARBY_ENTRY);
        OnObjectTargetSelect += SpellObjectTargetSelectFn(spell_wpl_reckoning_mirror_image::SelectOwnDouble, EFFECT_1, TARGET_UNIT_NEARBY_ENTRY);
        OnObjectTargetSelect += SpellObjectTargetSelectFn(spell_wpl_reckoning_mirror_image::SelectOwnDouble, EFFECT_2, TARGET_UNIT_NEARBY_ENTRY);
        OnEffectHitTarget += SpellEffectFn(spell_wpl_reckoning_mirror_image::HandleCopyWeapon, EFFECT_1, SPELL_EFFECT_SCRIPT_EFFECT);
        OnEffectHitTarget += SpellEffectFn(spell_wpl_reckoning_mirror_image::HandleCopyWeapon, EFFECT_2, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

// 84239 - The Reckoning: Chain 01
// Cast by the scene's portal: the Koltira of the same player's scene, not a group member's standing on the same spot
class spell_wpl_reckoning_chain : public SpellScript
{
    PrepareSpellScript(spell_wpl_reckoning_chain);

    void SelectOwnKoltira(WorldObject*& target)
    {
        TempSummon* portal = GetCaster()->ToTempSummon();
        Player* player = portal ? ObjectAccessor::GetPlayer(*portal, portal->GetSummonerGUID()) : nullptr;
        if (Creature* own = player ? FindReckoningActorOf(player, NPC_RECKONING_KOLTIRA) : nullptr)
            target = own;
    }

    void Register() override
    {
        OnObjectTargetSelect += SpellObjectTargetSelectFn(spell_wpl_reckoning_chain::SelectOwnKoltira, EFFECT_0, TARGET_UNIT_NEARBY_ENTRY);
    }
};

// 84214 - The Reckoning: Channel Target Sylvanas, 84219 - Channel Target Koltira, 84221 - Channel Target Portal
// The seated player's channel that aims the camera view. The conditions only name the entry; group members see each other's
// personal actors, which stand on the same spots, so the target is the caster's own.
class spell_wpl_reckoning_channel_target : public SpellScript
{
    PrepareSpellScript(spell_wpl_reckoning_channel_target);

    void SelectOwnActor(WorldObject*& target)
    {
        Player* player = GetCaster()->ToPlayer();
        if (!player)
            return;

        uint32 entry = NPC_RECKONING_SYLVANAS;
        if (GetSpellInfo()->Id == SPELL_RECKONING_CHANNEL_KOLTIRA)
            entry = NPC_RECKONING_KOLTIRA;
        else if (GetSpellInfo()->Id == SPELL_RECKONING_CHANNEL_PORTAL)
            entry = NPC_RECKONING_PORTAL;

        if (Creature* own = FindReckoningActorOf(player, entry))
            target = own;
    }

    void Register() override
    {
        OnObjectTargetSelect += SpellObjectTargetSelectFn(spell_wpl_reckoning_channel_target::SelectOwnActor, EFFECT_0, TARGET_UNIT_NEARBY_ENTRY);
    }
};

// 84252 - The Reckoning: Force Phase
// Kept only while the scene's Sylvanas is there: after a logout or a crash the player is not left alone in phase 269 (the aura is
// saved), and taking her menu starts the scene again
class spell_wpl_reckoning_force_phase : public AuraScript
{
    PrepareAuraScript(spell_wpl_reckoning_force_phase);

    void CalcPeriodic(AuraEffect const* /*aurEff*/, bool& isPeriodic, int32& amplitude)
    {
        isPeriodic = true;
        amplitude = 3 * IN_MILLISECONDS;
    }

    void OnPeriodic(AuraEffect const* /*aurEff*/)
    {
        PreventDefaultAction();
        Player* player = GetTarget()->ToPlayer();
        if (player && player->IsInWorld() && !FindReckoningActorOf(player, NPC_RECKONING_SYLVANAS))
            Remove();
    }

    // Nor does its application: without this the camp's Sylvanas (181) and Koltira (171) would stand beside the scene's own when
    // the scene is started again from her menu, where no quest update follows the cast
    void AfterApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Player* player = GetTarget()->ToPlayer();
        if (player && player->IsInWorld())
            player->UpdateAreaAndZonePhase();
    }

    // The phase aura's own removal does not re-run phase_area, whose Sylvanas (181) and Koltira (171) rows need this aura gone; only
    // Cancel Phase and Teleport does, and a death or a relog ends the scene without it
    void AfterRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Player* player = GetTarget()->ToPlayer();
        if (player && player->IsInWorld() && !player->GetSession()->PlayerLogout())
            player->UpdateAreaAndZonePhase();
    }

    void Register() override
    {
        DoEffectCalcPeriodic += AuraEffectCalcPeriodicFn(spell_wpl_reckoning_force_phase::CalcPeriodic, EFFECT_0, SPELL_AURA_PHASE);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_wpl_reckoning_force_phase::OnPeriodic, EFFECT_0, SPELL_AURA_PHASE);
        AfterEffectApply += AuraEffectApplyFn(spell_wpl_reckoning_force_phase::AfterApply, EFFECT_0, SPELL_AURA_PHASE, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_wpl_reckoning_force_phase::AfterRemove, EFFECT_0, SPELL_AURA_PHASE, AURA_EFFECT_HANDLE_REAL);
    }
};

/*######
## The Enthralled Val'kyr: When Death is Not Enough (26937), Combat Training (26938), Ace in the Hole (27089)
######*/

enum EnthralledValkyr
{
    QUEST_WHEN_DEATH_IS_NOT_ENOUGH              = 26937,
    QUEST_COMBAT_TRAINING_HORDE                 = 26938,
    QUEST_ACE_IN_THE_HOLE                       = 27089,

    NPC_ENTHRALLED_VALKYR_GUARDIAN              = 44491,
    NPC_ENTHRALLED_VALKYR_PET                   = 45080,
    NPC_ALLIANCE_LABORER                        = 45047,
    NPC_FRIGHTENED_PROVINCIAL_MINUTEMAN         = 45101,
    NPC_FORSAKEN_TROOPER_FELSTONE               = 45085,
    NPC_FT_FELSTONE_01                          = 45048,
    NPC_FT_FELSTONE_02                          = 45049,
    NPC_FT_FELSTONE_03                          = 45050,
    NPC_FT_ANDORHAL_01                          = 45058,
    NPC_FT_ANDORHAL_02                          = 45059,
    NPC_FT_ANDORHAL_03                          = 45060,
    NPC_FT_ANDORHAL_04                          = 45061,
    NPC_FELSTONE_CHARM_CREDIT                   = 45090,
    NPC_ANDORHAL_CHARM_CREDIT                   = 45103,

    SPELL_BOND_OF_THE_VALKYR_WPL                = 84204,
    SPELL_SUMMON_ENTHRALLED_VALKYR_GUARDIAN     = 84016,
    SPELL_SUMMON_ENTHRALLED_VALKYR_PET          = 84149,
    SPELL_SUMMON_ENTHRALLED_VALKYR_ANDORHAL     = 84198,
    SPELL_RAISE_FORSAKEN_FELSTONE               = 84143,
    SPELL_RAISE_FORSAKEN_ANDORHAL               = 84197,
    SPELL_NOTIFY_VALKYR_FELSTONE                = 84145,
    SPELL_NOTIFY_VALKYR_ANDORHAL                = 84195,
    SPELL_GENERIC_QUEST_INVISIBILITY_4          = 82343,

    DATA_TROOPER_RAISER                         = 1,
    DATA_TROOPER_MOBILIZE                       = 2,
    DATA_TROOPER_OWNER                          = 3,

    EVENT_TROOPER_STAND                         = 1,
    EVENT_TROOPER_SALUTE                        = 2,
    EVENT_TROOPER_LEAVE                         = 3,
    EVENT_TROOPER_CHECK_OWNER                   = 4,
    EVENT_TROOPER_EXPIRE                        = 5,
    EVENT_TROOPER_DISMISS                       = 6
};

// The val'kyr a quest of this chain needs: the guardian while When Death is Not Enough is in the log, the pet (with Call to Arms on
// its bar) during Combat Training and Ace in the Hole
static bool IsValkyrQuestInLog(Player* player, uint32 questId)
{
    QuestStatus status = player->GetQuestStatus(questId);
    return status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_COMPLETE;
}

static uint32 GetWantedValkyrEntry(Player* player)
{
    if (IsValkyrQuestInLog(player, QUEST_COMBAT_TRAINING_HORDE) || IsValkyrQuestInLog(player, QUEST_ACE_IN_THE_HOLE))
        return NPC_ENTHRALLED_VALKYR_PET;
    if (IsValkyrQuestInLog(player, QUEST_WHEN_DEATH_IS_NOT_ENOUGH))
        return NPC_ENTHRALLED_VALKYR_GUARDIAN;
    return 0;
}

// Whether the player stands where the spell may be cast (its SpellCastingRequirements area group, as Spell::CheckCast checks it)
static bool IsInSpellArea(Player* player, uint32 spellId)
{
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    if (!spellInfo)
        return false;

    uint32 zone, area;
    player->GetZoneAndAreaId(zone, area);
    return spellInfo->CheckLocation(player->GetMapId(), zone, area, player) == SPELL_CAST_OK;
}

// Where the quest needs its val'kyr, from the area groups of the 5.4.8 summon spells: 84016 and 84149 (When Death is Not Enough,
// Combat Training) only in AreaGroup 2726, Charred Outpost and Felstone Field; 84198, the summon for Andorhal, only in AreaGroup
// 2705, Andorhal, where Ace in the Hole is played. Bond of the Val'kyr covers the whole zone (spell_area 28), so outside these
// areas she is not called (a cast there only fails with "You are in the wrong zone").
static bool IsInValkyrArea(Player* player, uint32 entry)
{
    if (entry == NPC_ENTHRALLED_VALKYR_GUARDIAN)
        return IsInSpellArea(player, SPELL_SUMMON_ENTHRALLED_VALKYR_GUARDIAN);

    return (IsValkyrQuestInLog(player, QUEST_COMBAT_TRAINING_HORDE) && IsInSpellArea(player, SPELL_SUMMON_ENTHRALLED_VALKYR_PET))
        || (IsValkyrQuestInLog(player, QUEST_ACE_IN_THE_HOLE) && IsInSpellArea(player, SPELL_SUMMON_ENTHRALLED_VALKYR_ANDORHAL));
}

// Calls the val'kyr with her summon spell where it can be cast. In Andorhal it cannot: 84149 is limited to Felstone, and 84198
// summons another entry (44492) as a plain guardian (SummonProperties 2341: ally, no slot), which gives no pet bar, while Ace in the
// Hole needs Call to Arms ("use your Call to Arms ability"). There the pet is summoned as 84149's effect does it
// (Spell::EffectSummonType -> SummonGuardian): same entry, SummonProperties 3032 (pet category, slot 6, so a pet bar and one
// val'kyr only), same duration, created by 84149.
static void SummonValkyr(Player* player, uint32 entry)
{
    uint32 spellId = entry == NPC_ENTHRALLED_VALKYR_PET ? SPELL_SUMMON_ENTHRALLED_VALKYR_PET : SPELL_SUMMON_ENTHRALLED_VALKYR_GUARDIAN;
    if (IsInSpellArea(player, spellId))
    {
        player->CastSpell(player, spellId, true);
        return;
    }

    if (entry != NPC_ENTHRALLED_VALKYR_PET)
        return;

    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    SummonPropertiesEntry const* properties = spellInfo ? sSummonPropertiesStore.LookupEntry(spellInfo->Effects[EFFECT_0].MiscValueB) : nullptr;
    if (!properties)
        return;

    Position pos = player->GetNearPosition(player->GetObjectSize(), 0.0f);
    TempSummon* summon = player->GetMap()->SummonCreature(entry, pos, properties, Milliseconds(spellInfo->GetDuration()), player, spellInfo->Id);
    if (summon && summon->HasUnitTypeMask(UNIT_MASK_MINION))
        static_cast<Minion*>(summon)->SetFollowAngle(player->GetAngle(summon));
}

// The player's living val'kyr of the given entry, wherever she is on the map (a hearth or a spirit healer leaves her behind)
static Creature* FindValkyrOf(Player* player, uint32 entry)
{
    std::list<Creature*> valkyrs;
    player->GetAllMinionsByEntry(valkyrs, entry);
    for (Creature* valkyr : valkyrs)
        if (valkyr->IsAlive() && !valkyr->IsDestroyedObject())
            return valkyr;
    return nullptr;
}

// 84204 - Bond of the Val'kyr
// Given by spell_area in Western Plaguelands while one of the three quests is in the log. Summons the val'kyr that quest needs where
// it needs her (IsInValkyrArea), swaps her for the other one when the chain moves on and brings her back after a login, a death or a
// teleport. Once called she follows her master out of that area too. One left behind is brought back to him while he is in her area,
// and dismissed (and only called again there) while he is not. Both summons use summon slot 6, so a new one replaces the old one.
class spell_wpl_bond_of_the_valkyr : public AuraScript
{
    PrepareAuraScript(spell_wpl_bond_of_the_valkyr);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_SUMMON_ENTHRALLED_VALKYR_GUARDIAN, SPELL_SUMMON_ENTHRALLED_VALKYR_PET,
            SPELL_SUMMON_ENTHRALLED_VALKYR_ANDORHAL });
    }

    void CalcPeriodic(AuraEffect const* /*aurEff*/, bool& isPeriodic, int32& amplitude)
    {
        isPeriodic = true;
        amplitude = 5 * IN_MILLISECONDS;
    }

    void OnApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Player* player = GetTarget()->ToPlayer())
            if (player->IsInWorld())
                Check(player, true);
    }

    void OnPeriodic(AuraEffect const* /*aurEff*/)
    {
        PreventDefaultAction();
        if (Player* player = GetTarget()->ToPlayer())
            Check(player, false);
    }

    void OnRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAllMinionsByEntry(NPC_ENTHRALLED_VALKYR_GUARDIAN);
        GetTarget()->RemoveAllMinionsByEntry(NPC_ENTHRALLED_VALKYR_PET);
    }

    // On apply the pet is called even if a hunter or warlock has his own pet out. In Andorhal the direct summon then replaces his
    // pet (Unit::SetMinion); in Felstone the cast fails instead (SPELL_FAILED_ALREADY_HAVE_SUMMON) and she is not called while his
    // pet is out. On the later checks she is only called when he has no pet, so the two are not swapped every few seconds.
    static void Check(Player* player, bool force)
    {
        if (!player->IsInWorld() || !player->IsAlive() || player->IsInFlight() || player->GetVehicle())
            return;

        uint32 wanted = GetWantedValkyrEntry(player);
        uint32 other = wanted == NPC_ENTHRALLED_VALKYR_PET ? NPC_ENTHRALLED_VALKYR_GUARDIAN : NPC_ENTHRALLED_VALKYR_PET;
        player->RemoveAllMinionsByEntry(other);
        if (!wanted)
        {
            player->RemoveAllMinionsByEntry(NPC_ENTHRALLED_VALKYR_PET);
            return;
        }

        Creature* valkyr = FindValkyrOf(player, wanted);
        if (valkyr && valkyr->IsWithinDistInMap(player, 60.0f))
            return;

        if (!IsInValkyrArea(player, wanted))
        {
            if (valkyr)
                valkyr->DespawnOrUnsummon();
            return;
        }

        // One left far behind is brought to him rather than replaced: UnSummon only queues her removal, so a new one summoned in the
        // same tick would not become his pet (Unit::SetMinion keeps the old one of the same entry) and he would lose its pet GUID
        if (valkyr)
        {
            Position pos = player->GetNearPosition(player->GetObjectSize(), 0.0f);
            valkyr->NearTeleportTo(pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ(), player->GetOrientation());
            return;
        }

        if (wanted == NPC_ENTHRALLED_VALKYR_PET && !force && player->GetPetGUID())
            return;

        SummonValkyr(player, wanted);
    }

    void Register() override
    {
        DoEffectCalcPeriodic += AuraEffectCalcPeriodicFn(spell_wpl_bond_of_the_valkyr::CalcPeriodic, EFFECT_0, SPELL_AURA_DUMMY);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_wpl_bond_of_the_valkyr::OnPeriodic, EFFECT_0, SPELL_AURA_DUMMY);
        OnEffectApply += AuraEffectApplyFn(spell_wpl_bond_of_the_valkyr::OnApply, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
        OnEffectRemove += AuraEffectRemoveFn(spell_wpl_bond_of_the_valkyr::OnRemove, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 44491, 45080 - Enthralled Val'kyr
// Follows the player and never fights; she only raises the dead (Notify Val'kyr) and, as the pet, casts Call to Arms
struct npc_wpl_enthralled_valkyr : public ScriptedAI
{
    npc_wpl_enthralled_valkyr(Creature* creature) : ScriptedAI(creature) { }

    void InitializeAI() override
    {
        ScriptedAI::InitializeAI();
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void UpdateAI(uint32 /*diff*/) override { }
};

// 84145, 84195 - Notify Val'kyr
// Cast by an Alliance Laborer (Felstone Field) or a Frightened Provincial Minuteman (Andorhal) on its killer as it dies (SmartAI).
// If the killer is on the matching quest and his val'kyr is near, she raises the body (Raise Forsaken, whose triggered Kill Credit
// goes to her master) and a Forsaken Trooper rises where it fell, in the model that matches the body (as the Forsaken Trooper Master
// Script does in Silverpine).
class spell_wpl_notify_valkyr : public SpellScript
{
    PrepareSpellScript(spell_wpl_notify_valkyr);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_RAISE_FORSAKEN_FELSTONE, SPELL_RAISE_FORSAKEN_ANDORHAL });
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        Creature* body = GetCaster()->ToCreature();
        if (!body)
            return;

        // A trooper the player mobilized kills for him; otherwise whoever tapped the body
        Unit* killer = GetHitUnit();
        Player* player = killer ? killer->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        if (!player && killer && killer->GetTypeId() == TYPEID_UNIT && killer->IsAIEnabled)
            player = ObjectAccessor::GetPlayer(*body, killer->GetAI()->GetGUID(DATA_TROOPER_OWNER));
        if (!player)
            player = body->GetLootRecipient();
        if (!player)
            return;

        bool felstone = GetSpellInfo()->Id == SPELL_NOTIFY_VALKYR_FELSTONE;
        uint32 questId = felstone ? QUEST_WHEN_DEATH_IS_NOT_ENOUGH : QUEST_ACE_IN_THE_HOLE;
        if (player->GetQuestStatus(questId) != QUEST_STATUS_INCOMPLETE)
            return;

        Creature* valkyr = FindValkyrOf(player, felstone ? NPC_ENTHRALLED_VALKYR_GUARDIAN : NPC_ENTHRALLED_VALKYR_PET);
        if (!valkyr || !valkyr->IsWithinDistInMap(body, 60.0f))
            return;

        valkyr->CastSpell(body, felstone ? SPELL_RAISE_FORSAKEN_FELSTONE : SPELL_RAISE_FORSAKEN_ANDORHAL, true);

        static uint32 const FelstoneTroopers[] = { NPC_FT_FELSTONE_01, NPC_FT_FELSTONE_02, NPC_FT_FELSTONE_03 };
        static uint32 const AndorhalTroopers[] = { NPC_FT_ANDORHAL_01, NPC_FT_ANDORHAL_02, NPC_FT_ANDORHAL_03, NPC_FT_ANDORHAL_04 };
        uint32 trooperEntry = felstone ? FelstoneTroopers[urand(0, 2)] : AndorhalTroopers[urand(0, 3)];
        if (CreatureTemplate const* bodyTemplate = body->GetCreatureTemplate())
        {
            uint32 count = felstone ? 3 : 4;
            for (uint32 i = 0; i < count; ++i)
                if (CreatureModel const* model = bodyTemplate->GetModelByIdx(i))
                    if (model->CreatureDisplayID == body->GetNativeDisplayId())
                        trooperEntry = felstone ? FelstoneTroopers[i] : AndorhalTroopers[i];
        }

        if (TempSummon* trooper = body->SummonCreature(trooperEntry, body->GetPosition(), TEMPSUMMON_TIMED_DESPAWN, 10min))
            if (trooper->IsAIEnabled)
                trooper->AI()->SetGUID(player->GetGUID(), DATA_TROOPER_RAISER);

        // Long enough to loot; the trooper has risen beside it
        body->DespawnOrUnsummon(60 * IN_MILLISECONDS);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_wpl_notify_valkyr::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

// 84155 - Call to Arms
// The val'kyr pet's only ability: a Forsaken Trooper the player targets joins him (see npc_wpl_forsaken_trooper)
class spell_wpl_call_to_arms : public SpellScript
{
    PrepareSpellScript(spell_wpl_call_to_arms);

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        Creature* trooper = GetHitCreature();
        Player* player = GetCaster()->GetCharmerOrOwnerPlayerOrPlayerItself();
        if (trooper && player && trooper->IsAlive() && trooper->IsAIEnabled)
            trooper->AI()->SetGUID(player->GetGUID(), DATA_TROOPER_MOBILIZE);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_wpl_call_to_arms::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 45085 - Forsaken Trooper (Felstone Field, seen with Detect: Quest Invis Zone 4)
// 45048-45050 - Forsaken Trooper (risen on Felstone Field), 45058-45061 - Forsaken Trooper (risen in Andorhal)
// A trooper the val'kyr raised gets up and salutes its master. On Felstone it then leaves; the Felstone troopers the player
// mobilizes in Combat Training are the ones already roaming the farm. In Andorhal the risen trooper waits for its master's Call to
// Arms and disappears after two minutes without it. A mobilized trooper gives the quest credit, follows its master and fights with
// him until the quest leaves his log, he goes away, or ten minutes pass.
struct npc_wpl_forsaken_trooper : public ScriptedAI
{
    npc_wpl_forsaken_trooper(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        if (!_ownerGUID)
            _events.Reset();
    }

    void IsSummonedBy(Unit* /*summoner*/) override
    {
        me->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC);
        me->SetReactState(REACT_PASSIVE);
        me->SetStandState(UNIT_STAND_STATE_DEAD);
        _events.ScheduleEvent(EVENT_TROOPER_STAND, 2s);
        if (!IsFelstoneRisen())
            _events.ScheduleEvent(EVENT_TROOPER_EXPIRE, 2min);
    }

    void SetGUID(ObjectGuid guid, int32 id) override
    {
        if (id == DATA_TROOPER_RAISER)
            _raiserGUID = guid;
        else if (id == DATA_TROOPER_MOBILIZE)
            if (Player* player = ObjectAccessor::GetPlayer(*me, guid))
                Mobilize(player);
    }

    ObjectGuid GetGUID(int32 id) const override
    {
        return id == DATA_TROOPER_OWNER ? _ownerGUID : ObjectGuid::Empty;
    }

    // A static Felstone trooper keeps its AI and its flags through the respawn: it comes back unclaimed
    void JustDied(Unit* /*killer*/) override
    {
        me->RemoveFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_PVP_ATTACKABLE);
        DropOwner();
        _raiserGUID.Clear();
        _events.Reset();
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Player* owner = GetOwner();
        if (!owner)
        {
            ScriptedAI::EnterEvadeMode(why);
            return;
        }

        // _EnterEvadeMode reloads the creature addon, which puts the Felstone trooper's 82343 back on (creature_template_addon)
        _EnterEvadeMode(why);
        KeepVisible();
        me->GetMotionMaster()->MoveFollow(owner, 2.0f + frand(0.0f, 2.0f), frand(float(M_PI) * 0.5f, float(M_PI) * 1.5f));
    }

    void UpdateAI(uint32 diff) override
    {
        _events.Update(diff);

        while (uint32 eventId = _events.ExecuteEvent())
        {
            switch (eventId)
            {
                case EVENT_TROOPER_STAND:
                    me->SetStandState(UNIT_STAND_STATE_STAND);
                    if (Player* raiser = ObjectAccessor::GetPlayer(*me, _raiserGUID))
                        me->SetFacingToObject(raiser);
                    _events.ScheduleEvent(EVENT_TROOPER_SALUTE, 1500ms);
                    break;
                case EVENT_TROOPER_SALUTE:
                    me->HandleEmoteCommand(EMOTE_ONESHOT_SALUTE);
                    if (IsFelstoneRisen())
                        _events.ScheduleEvent(EVENT_TROOPER_LEAVE, 3s);
                    else
                        me->SetReactState(REACT_DEFENSIVE);
                    break;
                case EVENT_TROOPER_LEAVE:
                {
                    Position pos = me->GetPosition();
                    me->MovePosition(pos, 15.0f, frand(0.0f, 2.0f * float(M_PI)));
                    me->GetMotionMaster()->MovePoint(0, pos);
                    me->DespawnOrUnsummon(8 * IN_MILLISECONDS);
                    break;
                }
                case EVENT_TROOPER_EXPIRE:
                    if (!_ownerGUID)
                        me->DespawnOrUnsummon();
                    break;
                case EVENT_TROOPER_DISMISS:
                    Release();
                    return;
                case EVENT_TROOPER_CHECK_OWNER:
                {
                    Player* owner = GetOwner();
                    if (!owner || !owner->IsAlive() || !owner->IsWithinDistInMap(me, 80.0f) || !IsInLog(owner))
                    {
                        Release();
                        return;
                    }

                    // The leash is measured from home: keep it at the master, or a trooper mobilized far from the fight
                    // gives up the chase (Creature::CanCreatureAttack)
                    me->SetHomePosition(owner->GetPosition());
                    KeepVisible();
                    CopyOwnerPvPFlags(owner);

                    if (!me->GetVictim() && owner->IsInCombat())
                        if (Unit* victim = SelectOwnerTarget(owner))
                            AttackStart(victim);

                    _events.ScheduleEvent(EVENT_TROOPER_CHECK_OWNER, 2s);
                    break;
                }
                default:
                    break;
            }
        }

        if (!UpdateVictim())
            return;

        DoMeleeAttackIfReady();
    }

private:
    bool IsFelstoneRisen() const
    {
        return me->GetEntry() == NPC_FT_FELSTONE_01 || me->GetEntry() == NPC_FT_FELSTONE_02 || me->GetEntry() == NPC_FT_FELSTONE_03;
    }

    bool IsFelstone() const { return me->GetEntry() == NPC_FORSAKEN_TROOPER_FELSTONE; }

    uint32 GetQuestId() const { return IsFelstone() ? QUEST_COMBAT_TRAINING_HORDE : QUEST_ACE_IN_THE_HOLE; }

    bool IsInLog(Player* player) const
    {
        QuestStatus status = player->GetQuestStatus(GetQuestId());
        return status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_COMPLETE;
    }

    Player* GetOwner() const { return _ownerGUID ? ObjectAccessor::GetPlayer(*me, _ownerGUID) : nullptr; }

    // A unit with an invisibility only sees and attacks units that detect it (WorldObject::CanDetectInvisibilityOf checks both
    // ways), and nothing on the farm detects 82343 (type 12) but the questing player: a Felstone trooper that keeps it can
    // neither attack nor be attacked. Mobilize takes it off; every evade puts it back (CreatureAI::_EnterEvadeMode ->
    // Creature::LoadCreaturesAddon), so a trooper that fought a laborer on the way never hit the Behemoth.
    void KeepVisible()
    {
        if (IsFelstone() && me->HasAura(SPELL_GENERIC_QUEST_INVISIBILITY_4))
            me->RemoveAurasDueToSpell(SPELL_GENERIC_QUEST_INVISIBILITY_4);
    }

    // Every candidate is one of the master's fights, so units immune to NPCs count too: the mounted Force-Commanders 44450 (Ashes
    // to Ashes 27086) carry IMMUNE_TO_NPC so that the battle's Deathguards leave them alone ("They do not fight"), and Wowhead
    // has the troopers fighting them ("After the Force-Commander mobs ... heal or bandage your troops", 27089, 2010-12-01). The
    // flag does not stop the trooper: a mobilized trooper is PVP_ATTACKABLE, so Unit::IsValidAttackTarget skips the target's
    // IMMUNE_TO_NPC, and it is player-controlled, so ThreatReference::FlagsAllowFighting and the commander's own
    // Creature::CanStartAttack treat it like a pet. The trooper is defensive and never picks a fight on its own.
    bool CanFight(Unit* target) const
    {
        return target && target->IsAlive() && me->IsWithinDistInMap(target, 50.0f) && me->IsValidAttackTarget(target);
    }

    // What the master fights: his melee target, else his selected target if he is fighting it (a caster's spells set no melee
    // victim), else whatever attacks him (as npc_wpl_provincial_minuteman)
    Unit* SelectOwnerTarget(Player* owner) const
    {
        Unit* victim = owner->GetVictim();
        if (CanFight(victim))
            return victim;

        Unit* selected = owner->GetSelectedUnit();
        if (selected && owner->IsInCombatWith(selected) && CanFight(selected))
            return selected;

        for (Unit* attacker : owner->getAttackers())
            if (CanFight(attacker))
                return attacker;

        return nullptr;
    }

    void Mobilize(Player* player)
    {
        if (_ownerGUID || IsFelstoneRisen() || me->IsInCombat())
            return;

        // A risen Andorhal trooper answers only the player whose val'kyr raised it, once it is on its feet
        if (!IsFelstone() && (player->GetGUID() != _raiserGUID || me->GetStandState() != UNIT_STAND_STATE_STAND))
            return;

        // Combat Training: only the pet of a player who has the quest can call the Felstone troopers

        if (player->GetQuestStatus(GetQuestId()) != QUEST_STATUS_INCOMPLETE)
            return;

        _ownerGUID = player->GetGUID();
        // It fights for its master like his pet: owned by him, so the 85% sparring limit of the battle's soldiers (Unit::DealDamage)
        // does not stop it, and controlled by a player, so its damage counts towards the half of a target's health that players
        // must deal for the kill credit (Unit::DealDamage -> Creature::LowerPlayerDamageReq). It is not added to his controlled
        // units (no Minion), so nothing of the player's pet handling touches it.
        me->SetOwnerGUID(_ownerGUID);
        me->m_ControlledByPlayer = true;
        _unownedPvPFlags = me->GetByteValue(UNIT_FIELD_BYTES_2, 1);
        CopyOwnerPvPFlags(player);
        player->KilledMonsterCredit(IsFelstone() ? NPC_FELSTONE_CHARM_CREDIT : NPC_ANDORHAL_CHARM_CREDIT);

        // Its respawn gives 82343 back
        KeepVisible();
        me->RemoveFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC);
        // Two NPCs fight only when one is hostile to the other (Unit::IsValidAttackTarget), and the Opengut Behemoth in Felstone's
        // barn (45098, faction 974) is hostile only to players: neither it nor the Undercity troopers (68) would ever attack. Like
        // the player's own units, a mobilized trooper is PvP-attackable, so it can attack whatever its master fights.
        me->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_PVP_ATTACKABLE);
        me->SetReactState(REACT_DEFENSIVE);
        me->SetHomePosition(me->GetPosition());
        me->HandleEmoteCommand(EMOTE_ONESHOT_SALUTE);
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MoveFollow(player, 2.0f + frand(0.0f, 2.0f), frand(float(M_PI) * 0.5f, float(M_PI) * 1.5f));

        _events.CancelEvent(EVENT_TROOPER_EXPIRE);
        _events.ScheduleEvent(EVENT_TROOPER_CHECK_OWNER, 2s);
        _events.ScheduleEvent(EVENT_TROOPER_DISMISS, 10min);
    }

    // A static Felstone trooper goes away and comes back at its spawn after its respawn time, as one that was never called
    void Release()
    {
        me->RemoveFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_PVP_ATTACKABLE);
        DropOwner();
        _events.Reset();
        me->DespawnOrUnsummon();
    }

    // A static Felstone trooper respawns as the same creature, so it must come back unowned
    void DropOwner()
    {
        if (_ownerGUID)
            me->SetByteValue(UNIT_FIELD_BYTES_2, 1, _unownedPvPFlags);
        _ownerGUID.Clear();
        me->SetOwnerGUID(ObjectGuid::Empty);
        me->m_ControlledByPlayer = false;
    }

    // With a player owner, Unit::IsValidAttackTarget treats the trooper as that player's unit and reads the PvP flags from the
    // trooper itself. A Minion gets its owner's in Unit::SetMinion and Player::UpdatePvPState keeps them in step; the trooper is
    // no Minion, so it takes them here and on every owner check: attackable by Alliance players exactly when its master is.
    void CopyOwnerPvPFlags(Player* owner)
    {
        if (me->GetByteValue(UNIT_FIELD_BYTES_2, 1) != owner->GetByteValue(UNIT_FIELD_BYTES_2, 1))
            me->SetByteValue(UNIT_FIELD_BYTES_2, 1, owner->GetByteValue(UNIT_FIELD_BYTES_2, 1));
    }

    EventMap _events;
    ObjectGuid _raiserGUID;
    ObjectGuid _ownerGUID;
    uint8 _unownedPvPFlags = 0;
};

// 6235 - by Lurid's body, at the Alliance camp in western Andorhal (unused areatrigger, radius 25, around Lurid 45129, the ender)
// Ace in the Hole: "Then take a group of them into Alliance-held western Andorhal and hunt down this death knight, Thassarian."
// The hunt ends at Lurid's body (Wowhead comments: "Once you get to the end you will see the mob on the ground dead"); Thassarian
// is gone, so reaching the body gives the "Hunt Thassarian" credit (44453).
class at_wpl_lurids_body : public AreaTriggerScript
{
public:
    at_wpl_lurids_body() : AreaTriggerScript("at_wpl_lurids_body") { }

    bool OnTrigger(Player* player, AreaTriggerEntry const* /*trigger*/) override
    {
        if (player->IsAlive() && player->GetQuestStatus(QUEST_ACE_IN_THE_HOLE) == QUEST_STATUS_INCOMPLETE)
            player->KilledMonsterCredit(NPC_THASSARIAN);
        return true;
    }
};

void AddSC_western_plaguelands()
{
    new creature_script<npc_dark_master_gandling_quest>("npc_dark_master_gandling_quest");
    new npc_scholomancer_helper("npc_thassarian_quest");
    new npc_scholomancer_helper("npc_koltira_quest");
    new aura_script<spell_wpl_bond_of_the_valkyr>("spell_wpl_bond_of_the_valkyr");
    new creature_script<npc_wpl_enthralled_valkyr>("npc_wpl_enthralled_valkyr");
    new spell_script<spell_wpl_notify_valkyr>("spell_wpl_notify_valkyr");
    new spell_script<spell_wpl_call_to_arms>("spell_wpl_call_to_arms");
    new creature_script<npc_wpl_forsaken_trooper>("npc_wpl_forsaken_trooper");
    new at_wpl_lurids_body();
    new creature_script<npc_wpl_sylvanas_andorhal>("npc_wpl_sylvanas_andorhal");
    new creature_script<npc_wpl_reckoning_sylvanas>("npc_wpl_reckoning_sylvanas");
    new creature_script<npc_wpl_reckoning_actor>("npc_wpl_reckoning_actor");
    new spell_script<spell_wpl_reckoning_mirror_image>("spell_wpl_reckoning_mirror_image");
    new spell_script<spell_wpl_reckoning_chain>("spell_wpl_reckoning_chain");
    new spell_script<spell_wpl_reckoning_channel_target>("spell_wpl_reckoning_channel_target");
    new aura_script<spell_wpl_reckoning_force_phase>("spell_wpl_reckoning_force_phase");
}
