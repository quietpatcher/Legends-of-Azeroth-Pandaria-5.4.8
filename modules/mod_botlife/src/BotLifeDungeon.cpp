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
 * BotLife: dungeons and raids for random bot parties.
 * The world thread forms a party (tank leads, healer(s), dps) of bots that fit a dungeon's level range
 * and teleports it to the dungeon entrance. Inside, the leader walks from hostile spawn to hostile spawn
 * and engages; the engine does the fighting, members follow / assist / heal / loot. The world thread
 * resurrects the dead after combat, handles wipes, and brings everybody back when the dungeon is cleared
 * or the time is up (BotLifeParty.cpp: MaintainInstanceParty).
 */

#include "BotLife.h"
#include "BotLifeCompat.h"
#include <limits>
#include <cstring>

#include "Config.h"

#include "Creature.h"
#include "DatabaseEnv.h"
#include "DBCFileLoader.h"
#include "World.h"
#include "DBCStores.h"
#include "CellImpl.h"
#include "GameTime.h"
#include "InstanceScript.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "QuestDef.h"
#include "GossipDef.h"
#include "ScriptMgr.h"
#include "MoveSpline.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "GroupMgr.h"
#include "LFGMgr.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include "ServerFacade.h"
#include "Random.h"
#include "RandomPlayerbotMgr.h"
#include "PathGenerator.h"
#include "Timer.h"
#include "CreatureAI.h"
#include "SpellMgr.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <mutex>

#include <sstream>
#include <tuple>

namespace
{
    constexpr uint32 DUNGEON_TARGET_TIMEOUT = 120000;     // walking to one spawn
    constexpr uint32 DUNGEON_TARGET_WALLCLOCK = 180000;   // trash target still far away this long after the pick
    constexpr uint32 ESCORT_LIMIT = 25 * MINUTE * IN_MILLISECONDS;   // the lead stays with an event NPC this long
    constexpr uint32 DUNGEON_FINAL_FIRST = 480000;        // no further boss this long: the last boss goes first
    constexpr uint32 DUNGEON_ENGAGE_TIMEOUT = 20000;      // near a target without getting into combat

    bool IsInstanceCandidate(Player* bot)
    {
        if (!bot || !bot->IsInWorld() || !bot->GetSession() || bot->GetGroup())
            return false;
        if (!bot->IsAlive() || bot->IsInCombat() || bot->IsBeingTeleported() || bot->IsInFlight() || bot->InBattleground()
            || bot->GetVehicle() || bot->GetLevel() < 15)
            return false;
        Map* map = bot->GetMap();
        if (!map || map->Instanceable())
            return false;
        PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
        if (!botAI || botAI->IsRealPlayer() || botAI->HasRealPlayerMaster() || sBotLife->Info(bot).party)
            return false;
        return sRandomPlayerbotMgr->IsRandomBot(bot);
    }

    bool FactionFits(int32 faction, Player* bot)
    {
        if (faction < 0)
            return true;
        return (faction == 0) == (bot->GetTeam() == HORDE);
    }

    // The entrance of some dungeons asks for a finished quest (access_requirement: The Black Morass wants Return to Andormu, 10285).
    // Every member is checked on its own at the door, and one that is refused stays outside for the whole run.
    bool HasEntryQuest(BotLifeDungeon const& d, Player const* bot)
    {
        AccessRequirement const* ar = sObjectMgr->GetAccessRequirement(d.map, Difficulty(d.difficulty));
        uint32 const quest = !ar ? 0 : bot->GetTeam() == HORDE ? ar->quest_H : ar->quest_A;
        return !quest || bot->GetQuestRewardStatus(quest);
    }

    // a MoP boss that stays UNIT_FLAG_NON_ATTACKABLE until a set of gate creatures has been killed.
    // The gate mobs are passive/neutral, so after a bot disengages they evade and the normal target filter skips them,
    // ending the run with 0 bosses. The kill-gate re-engages the nearest living gate mob until the boss opens up.
    // doneFirst: encounters (boss ids of the instance script) that must be done before the gate is tried; the gate mobs stand
    // behind doors those encounters keep shut, and a gate mob that is given up behind a held door is not picked again
    struct BotLifeKillGate { uint32 bossEntry; std::set<uint32> gateEntries; std::vector<uint32> doneFirst; };
    static const std::unordered_map<uint32, BotLifeKillGate> s_killGates =
    {
        // Stormstout Brewery (961): Ook-Ook unseals after 40 hozen die (the 7 hozen entries the instance counts)
        { 961, { 56637, { 56862, 56863, 56924, 59605, 59684, 57097, 56927 }, {} } },
        // Deadmines (36): Foe Reaper 5000 comes on line after 4 Defias Watchers / Reapers died
        { 36, { 43778, { 47403, 47404 }, {} } },
        // Temple of the Jade Serpent (960): the Sha of Doubt stays sealed until Liu Flameheart is done, and the
        // instance script summons Liu only when 17 Minions of Doubt / Lesser Sha have died: the 17 spawns
        // of the courtyard. With Wise Mari dead no listed boss is attackable, so the courtyard counted as leftover trash:
        // the party killed what it happened to pull on the way, walked on to the sealed Sha of Doubt and fought his
        // figments until the run ended. The courtyard opens when Wise Mari and Lorewalker Stonestep are done.
        { 960, { 56439, { 57109, 58319 }, { 0, 1 } } },
    };

    // quest givers and enders inside the dungeons (map -> spawns); filled once by LoadDungeons
    struct DungeonQuestNpc { uint32 spawnId; uint32 entry; float x, y, z; uint32 area = 0; };   // area
    std::unordered_map<uint32, std::vector<DungeonQuestNpc>> s_dungeonQuestNpcs;
    // scripted gossip NPCs of each instance map (event starters: Brann in the Halls of Stone, ...)
    std::unordered_map<uint32, std::vector<DungeonQuestNpc>> s_eventNpcs;

    // a boss whose door the instance script keeps shut until an event NPC has run its event (Halls of Stone: Sjonnir waits for
    // Brann Bronzebeard's Tribunal of Ages, boss state 2). The bots used to walk (or hop) to the closed room first, stand there 5 minutes
    // (his pets even made him evade, CheckRequiredBosses), and only then went for Brann - too late for the 8 minute stall rule.
    struct BotLifeEventGatedBoss { uint32 mapId; uint32 bossEntry; uint32 npcEntry; uint32 encounterId; };
    static const BotLifeEventGatedBoss s_eventGatedBosses[] =
    {
        { 599, 27978, 28070, 2 },   // Halls of Stone: Sjonnir the Ironshaper <- Brann Bronzebeard (DATA_BRANN_EVENT)
    };

    // An NPC that opens a door on request once a boss is down (Dire Maul: Old Ironbark opens the Conservatory Door to Alzzin after
    // Zevrim Thornhoof). Left to TryEventGossip he would only be asked when nothing at all is left to fight.
    struct BotLifeDoorNpc { uint32 mapId; uint32 npcEntry; uint32 afterBossEntry; };
    static const BotLifeDoorNpc s_doorNpcs[] =
    {
        { 429, 11491, 11490 },
    };

    // A boss that only comes into play once a player has used an event object. data: the instance data that reads DONE after
    // that; after: an encounter that has to be done too (-1: none). Gate of the Setting Sun: Commander Ri'mok stays invisible until
    // the Signal Flame is lit, and Raigonn comes after him.
    struct BotLifeDataGatedBoss { uint32 mapId; uint32 bossEntry; uint32 data; int32 after; };
    static const BotLifeDataGatedBoss s_dataGatedBosses[] =
    {
        { 962, 56636, 6, -1 },   // Commander Ri'mok <- DATA_BRASIER_CLICKED
        { 962, 56877, 6, 2 },    // Raigonn <- DATA_BRASIER_CLICKED, DATA_RIMOK
    };

    // A place the lead has to go to by itself, because no target leads there: once encounter 'after' is done, until the instance
    // data reads DONE. trigger: the area trigger there that starts a scripted stretch; it is set off again after a wipe, and the
    // lead holds the point while the stretch runs. Without a trigger the lead uses the event object next to the point.
    // setDown: without a full path, and with no real player in the instance, the party is set down there (three times per run at most).
    // holdBoss: the boss that comes into play a few seconds after the data reads DONE; the lead waits for him (0: none).
    struct BotLifeAdvancePoint { uint32 mapId; uint32 after; uint32 data; float x, y, z; uint32 trigger; bool setDown; uint32 holdBoss; };
    static const BotLifeAdvancePoint s_advancePoints[] =
    {
        // Shado-Pan Monastery: DATA_GU_CLOUDSTRIKE, DATA_SNOWDRIFT_STATE; the gauntlet in front of Master Snowdrift
        { 959, 0, 4, 3659.0f, 3015.0f, 805.0f, 7088, false, 56541 },
        // Gate of the Setting Sun: DATA_GADOK, DATA_BRASIER_CLICKED; where the Signal Flame itself puts the party
        { 962, 1, 6, 1370.0f, 2283.6f, 402.328f, 0, true, 0 },
    };

    // An event object that lies behind another one: no walk to it before the other was used. Uldaman: the Altar of Archaedas is 25
    // yards under the Altar of The Keepers, which opens the way down; a lead that took the lower one first gave it up at the shut door.
    struct BotLifeObjectOrder { uint32 mapId; uint32 object; uint32 after; };
    static const BotLifeObjectOrder s_objectOrder[] =
    {
        { 70, 133234, 130511 },
    };

    // A ritual altar that summons a boss next to it, asleep at first (Uldaman: the Altar of Archaedas). The first click can come too
    // early to wake him, he only stands there after it: the lead stays, and clicks again while he sleeps.
    struct BotLifeAltarBoss { uint32 mapId; uint32 altar; uint32 boss; };
    static const BotLifeAltarBoss s_altarBosses[] =
    {
        { 70, 133234, 2748 },
    };
    static constexpr uint32 ALTAR_BOSS_WAIT = 15000;     // the wake-up takes four seconds
    static constexpr uint32 ALTAR_BOSS_CLICKS = 3;

    // Trash kills since the last boss after which the bosses go first: 40, fewer for a dungeon whose runs hit the time limit on
    // trash (Gnomeregan: cleared runs took 43 to 49 of the 50 minutes, the others ended one or two bosses short).
    struct BotLifeBossFirst { uint32 mapId; uint32 kills; };
    static const BotLifeBossFirst s_bossFirst[] =
    {
        { 90, 15 },
        { 959, 10 },   // Shado-Pan Monastery: the lead turned back to far trash with Master Snowdrift in reach
    };

    uint32 BossFirstKills(uint32 mapId)
    {
        if (BotLifeBossesByHop(mapId))
            return 0;
        if (uint32 const kills = BotLifeBossFirstKills(mapId))
            return kills;
        for (BotLifeBossFirst const& b : s_bossFirst)
            if (b.mapId == mapId)
                return b.kills;
        return 40;
    }

    // the bosses go before the trash: enough kills since the last boss, or a stretch of s_advancePoints that opened one is done
    bool BossesFirst(uint32 mapId, BotLifeInfo const& t)
    {
        if (t.dungeonKills >= t.dungeonBossKills + BossFirstKills(mapId))
            return true;
        for (std::size_t i = 0; i < std::size(s_advancePoints); ++i)
            if (s_advancePoints[i].mapId == mapId && s_advancePoints[i].holdBoss && t.gossipEmpty.count(0x60004000u | uint32(i)))
                return true;
        return false;
    }

    // the boss waits for an event NPC of this run that has not been talked to yet and whose event is not done
    bool BossWaitsForEvent(Player* bot, BotLifeInfo const& t, uint32 bossEntry)
    {
        for (BotLifeDataGatedBoss const& g : s_dataGatedBosses)
        {
            if (g.mapId != bot->GetMapId() || g.bossEntry != bossEntry)
                continue;
            InstanceScript* instance = bot->GetInstanceScript();
            return instance && (instance->GetData(g.data) != DONE || (g.after >= 0 && instance->GetBossState(g.after) != DONE));
        }
        for (BotLifeEventGatedBoss const& g : s_eventGatedBosses)
        {
            if (g.mapId != bot->GetMapId() || g.bossEntry != bossEntry)
                continue;
            InstanceScript* instance = bot->GetInstanceScript();
            if (!instance || instance->GetBossState(g.encounterId) == DONE)
                return false;
            auto en = s_eventNpcs.find(g.mapId);
            if (en == s_eventNpcs.end())
                return false;
            for (DungeonQuestNpc const& n : en->second)
                if (n.entry == g.npcEntry && !t.gossipUsed.count(n.spawnId))
                    return true;
            return false;
        }
        return false;
    }

    // 0: not an event NPC of the table, 1: its event is running / failed, 2: its event is done
    uint32 EventNpcState(Player* bot, uint32 npcEntry)
    {
        for (BotLifeEventGatedBoss const& g : s_eventGatedBosses)
            if (g.mapId == bot->GetMapId() && g.npcEntry == npcEntry)
            {
                InstanceScript* instance = bot->GetInstanceScript();
                return instance && instance->GetBossState(g.encounterId) == DONE ? 2 : 1;
            }
        return 0;
    }
    // scripted levers, summoning rituals (altars) and door objects of each dungeon map (not raids); filled once by LoadDungeons
    struct DungeonEventObject { uint32 guid; uint32 entry; uint32 type; uint32 spawnMask; float x, y, z; uint32 area; };
    std::unordered_map<uint32, std::vector<DungeonEventObject>> s_eventObjects;

    // dungeon finder id -> creature entry of its last encounter, and that entry's spawns (filled once by
    // LoadDungeons; read-only afterwards)
    std::unordered_map<uint32, uint32> s_finalBoss;
    std::unordered_map<uint32, std::vector<uint32>> s_finalBossSpawns;
    // kills of last encounters by instance - a summoned one (Vazruden) has no spawn to look at
    std::mutex s_finalKilledLock;
    std::set<std::pair<uint32, uint32>> s_finalKilled;   // instance id, creature entry

    // the wing a bot party keeps to: group id -> (area, dungeon finder id of a list wing), set when the party is formed
    struct GroupWing { uint32 area = 0; uint32 list = 0; };
    std::mutex s_groupWingLock;
    std::unordered_map<uint32, GroupWing> s_groupWing;
    // dungeon finder id -> spawn ids of its wing, for the wings from a boss list (filled once by LoadDungeons)
    std::unordered_map<uint32, std::unordered_set<uint32>> s_wingSpawns;
    // dungeon finder id -> its wing (filled once by LoadDungeons; read by the leads of dungeon finder groups)
    std::unordered_map<uint32, GroupWing> s_wingByDungeon;

    void BotLifeSetGroupWing(uint32 groupId, uint32 area, uint32 list)
    {
        std::lock_guard<std::mutex> lock(s_groupWingLock);
        if (s_groupWing.size() > 5000)
            s_groupWing.clear();
        if (area || list)
            s_groupWing[groupId] = { area, list };
        else
            s_groupWing.erase(groupId);
    }

    GroupWing BotLifeWingOf(Group const* group)
    {
        if (!group)
            return {};
        std::lock_guard<std::mutex> lock(s_groupWingLock);
        auto it = s_groupWing.find(group->GetLowGUID());
        return it != s_groupWing.end() ? it->second : GroupWing();
    }

    // a spawn of another wing: by area (an area of its own that is neither the wing nor its zone) or by boss list
    bool OutsideWing(uint32 wingArea, uint32 wingList, uint32 spawnId, uint32 area)
    {
        if (wingList)
        {
            auto it = s_wingSpawns.find(wingList);
            return it != s_wingSpawns.end() && !it->second.count(spawnId);
        }
        if (!wingArea || !area || area == wingArea)
            return false;
        AreaTableEntry const* wing = sAreaTableStore.LookupEntry(wingArea);
        return !wing || area != wing->ParentAreaID;
    }

    // the bosses of the wings that have no area of their own (dungeon finder id -> creature entries)
    std::unordered_map<uint32, std::vector<uint32>> const s_wingBossLists =
    {
        // Maraudon (Warcraft Wiki 'Maraudon', Wings): Foulspore Cavern = Orange Crystals (26), Wicked Grotto = Purple Crystals (272),
        // Earth Song Falls = Pristine Waters (273)
        { 26,  { 13282, 12258 } },                  // Noxxion, Razorlash
        { 272, { 13601, 12236, 12225 } },           // Tinkerer Gizlock, Lord Vyletongue, Celebras the Cursed
        { 273, { 12203, 13596, 12201 } },           // Landslide, Rotgrip, Princess Theradras
        // Blackrock Spire: Lower (32), Upper (330, a 5-player dungeon since 4.0.3a; Warcraft Wiki 'Upper Blackrock Spire (Classic)')
        { 32,  { 9196, 9236, 9237, 10596, 10584, 9736, 10220, 10268, 9568 } },   // Omokk, Vosh'gajin, Voone, Smolderweb, Urok, Zigris, Halycon, Gizrul, Wyrmthalak
        { 330, { 9816, 10264, 10899, 10429, 10339, 10430, 10363 } },             // Emberseer, Solakar, Goraluk, Rend, Gyth, The Beast, Drakkisath
        // Blackrock Depths - Upper City (276): ends at Emperor Dagran Thaurissan (Warcraft Wiki 'Blackrock Depths', Dungeon Finder tips),
        // on the way Ambassador Flamelash, The Seven and Magmus (YouTube 'Blackrock Depths - Upper City complete dungeon').
        // Detention Block (30): DungeonEncounter.dbc 227-235 of map 230, Gerstahn to Bael'Gar (entries: instance_encounters).
        // Neither DungeonEncounter.dbc nor LfgDungeons.dbc names the wing of an encounter; the split before General Angerforge
        // follows the Icy Veins 'Detention Block' / 'Upper City' guides. The run still ends at High Interrogator Gerstahn.
        { 30,  { 9018, 9025, 9319, 10096, 9024, 9017, 9041, 9056, 9016 } },   // Gerstahn, Roccor, Grebmar, Grimstone (Ring of Law), Loregrain, Incendius, Stilgiss, Fineous, Bael'Gar
        // Stratholme: Main Gate (40) and Service Entrance (274). The encounters 472-478 and 479-484 of instance_encounters, which end with the
        // last encounter of 40 and of 274; Postmaster Malown has no encounter and stands in the Main Gate part. Lord Aurius Rivendare is
        // spawned as 45412, his credit is 10440. The nearest-boss split gives the same two halves as the areas 5916 and 5917 of the spawns.
        { 40,  { 10516, 10558, 10808, 10997, 11032, 10811, 11143, 10813 } },   // The Unforgiven, Forresten, Timmy, Willey, Malor, Galford, Malown, Balnazzar
        { 274, { 10436, 10437, 10438, 10435, 10439, 45412, 10440 } },          // Anastari, Nerub'enkan, Maleki, Barthilas, Ramstein, Rivendare
        { 276, { 9156, 9034, 9035, 9036, 9037, 9038, 9039, 9040, 9938, 9019 } },
    };

    // Bosses of another map that stand in this one as scenery. The Blood Furnace (542): Magtheridon and his five Hellfire Channelers are
    // spawned in the pit below the dungeon; their encounter is in Magtheridon's Lair (544). By rank they counted as bosses of 542 and went
    // before Broggok, who cannot be attacked until his lever is used: the party was set down in the pit and wiped there.
    // The bosses of 542 in DungeonEncounter.dbc: The Maker, Broggok, Keli'dan the Breaker.
    bool IsSceneryBoss(uint32 map, uint32 entry)
    {
        // The Black Morass: Medivh is the one to protect
        return (map == 542 && (entry == 21174 || entry == 17256)) || (map == 269 && entry == 15608);
    }

    // what a leader did about the quests of the current run (map thread of the leader)
    struct DungeonQuestRun { std::set<uint32> visited; std::set<uint32> handInVisited; uint32 walkTo = 0; uint32 walkSince = 0; uint32 nextScan = 0; };

    bool IsKillGateEntry(uint32 map, uint32 entry)
    {
        auto it = s_killGates.find(map);
        return it != s_killGates.end() && it->second.gateEntries.count(entry) > 0;
    }

    // A fish: it can swim, and neither walk nor fly (creature_template_movement). It never comes to the party, the party has to go into
    // deep water for it. Being under water is no mark for it: the naga of Blackfathom Deeps and the bogstroks of the Slave Pens
    // stand on the bottom of the water the party goes through.
    bool IsFish(CreatureMovementData const& movement)
    {
        return movement.IsSwimAllowed() && !movement.IsGroundAllowed() && !movement.IsFlightAllowed();
    }

    // Thunderbrew Lager Keg (Blackrock Depths, Grim Guzzler): a SmartAI goober without a ScriptName; breaking the three of
    // them brings out Hurley Blackbreath. Only this entry: other SmartGameObjectAI goobers are not clicked.
    constexpr uint32 GO_THUNDERBREW_KEG = 164911;

    // Fire of Aku'mai (Blackfathom Deeps): the four fires open the way to the last boss. They are spawned in the state that a used
    // button has, their script only takes them out of use with GO_FLAG_NOT_SELECTABLE. So that flag tells whether one is still to be lit.
    bool IsFireOfAkuMai(uint32 entry)
    {
        return entry >= 21118 && entry <= 21121;
    }

    // gossip options a leader picks in one talk at most (menu plus the sub-menus it opens)
    constexpr uint8 MAX_GOSSIP_STEPS = 5;

    // the last boss of the map has no spawn of its own: an NPC summons it when a player comes near. Stormstout Brewery (961):
    // Yan-Zhu has no creature row; Uncle Gao (59074, -682 1192 167) starts the brewing when a player stands within 30 yd of him
    // above z 160 (boss_yanzhu_the_uncasked.cpp, npc_uncle_gao MoveInLineOfSight) and summons Yan-Zhu in the last stage. The runs ended at
    // Hoptallus ("no living boss within 300 yd"), because the party never went near Gao.
    constexpr uint32 SUMMONER_WAIT = 600000;   // stays next to the summoner while its encounter runs (ms)
    bool IsBossSummoner(uint32 map, uint32 entry)
    {
        return map == 961 && entry == 59074;
    }

    // a boss that gives up instead of dying stays in the world, alive and friendly, while the instance has its
    // encounter as done: Master Snowdrift and Taran Zhu of the Shado-Pan Monastery (959). To the leader such a boss was a
    // living boss that is no target, so it walked up to it as to a sealed one: after the Sha of Violence first back to
    // Snowdrift (the nearest one, the opposite way from Taran Zhu), and after Taran Zhu, with all four encounters done, to
    // Taran Zhu and then all the way back to Snowdrift through the hall of the Hatred before the run ended
    // (minutes of extra fights, or the run ran out of time). The boss id is the one of the instance script.
    struct BotLifeYieldingBoss
    {
        uint32 map;
        uint32 entry;
        uint32 bossId;
    };
    constexpr BotLifeYieldingBoss s_yieldingBosses[] =
    {
        { 959, 56541, 1 },   // Master Snowdrift, DATA_MASTER_SNOWDRIFT (shadopan_monastery.h)
        { 959, 56884, 3 },   // Taran Zhu, DATA_TARAN_ZHU
    };
    bool BossHasYielded(Map* map, uint32 entry, Creature const* c, Player const* bot)
    {
        for (BotLifeYieldingBoss const& y : s_yieldingBosses)
        {
            if (y.map != map->GetId() || y.entry != entry)
                continue;
            if (c && c->IsAlive() && c->IsHostileTo(bot))
                return false;
            InstanceMap* instanceMap = map->ToInstanceMap();
            InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
            return script && script->GetBossState(y.bossId) == DONE;
        }
        return false;
    }

    // Upper Blackrock Spire: area trigger 2026 starts the stadium event (six waves, then Gyth, then Warchief Rend on
    // foot; boss_rend_blackhand.cpp). Nothing is there to fight for long stretches and Gyth is in no spawn list, so the leader
    // gave Rend on the balcony up and walked on. It now stays in the arena until Gyth and Rend are dead.
    constexpr uint32 UBRS_MAP = 229;
    constexpr uint32 UBRS_STADIUM_TRIGGER = 2026;
    constexpr uint32 UBRS_DATA_GYTH = 11;          // DATA_GYTH (blackrock_spire.h)
    constexpr uint32 UBRS_NPC_GYTH = 10339;
    constexpr uint32 UBRS_NPC_REND = 10429;
    constexpr uint32 UBRS_REND_SPAWN = 322565;     // the Rend on the balcony
    constexpr uint32 UBRS_REND_WAIT = 420000;      // safety net (ms): the leader moves on after this whatever happened
    constexpr float UBRS_HOLD_X = 153.8f, UBRS_HOLD_Y = -419.8f, UBRS_HOLD_Z = 110.5f;   // centre of area trigger 2026
    constexpr float UBRS_ARENA_RANGE = 45.0f;      // Gyth is summoned about 62 yd away, behind the portcullis

    // Pyroguard Emberseer stays caged until somebody uses the Blackrock Altar (boss_pyroguard_emberseer.cpp). The altar
    // has no script, so it is no event object of the bots and no bot ever used it. The leader now does: click, stand still, kill the
    // Blackhand Incarcerators, wait in the room until Emberseer breaks free; again after a wipe, and give him up after a time limit.
    constexpr uint32 UBRS_DATA_EMBERSEER = 9;      // DATA_PYROGAURD_EMBERSEER (blackrock_spire.h)
    constexpr uint32 UBRS_DATA_HALL = 15;          // DATA_DRAGONSPIRE_ROOM: the rune doors to his room are open
    constexpr uint32 UBRS_GO_ALTAR = 175706;
    constexpr uint32 UBRS_NPC_INCARCERATOR = 10316;
    constexpr uint32 UBRS_EMBERSEER_SPAWN = 322540;
    constexpr float UBRS_ALTAR_X = 144.4f, UBRS_ALTAR_Y = -277.5f, UBRS_ALTAR_Z = 91.5f;   // in front of the altar
    constexpr uint32 UBRS_ALTAR_HOLD = 7000;       // stand still after the click: the script looks for the altar aura after 5 s
    constexpr uint32 UBRS_ALTAR_TIMEOUT = 180000;  // time spent in this step (out of combat) since arrival or event start
    constexpr uint32 UBRS_ALTAR_GATHER = 60000;    // wait for a bot that is not in the room
    constexpr uint32 UBRS_ALTAR_GATHER_PLAYER = 150000;   // wait for a real player: the doors close once the fight is on
    constexpr uint8 UBRS_ALTAR_MAX_CLICKS = 10;    // clicks without the event starting
    constexpr uint8 UBRS_ALTAR_MAX_STARTS = 3;     // events that ended in a wipe

    struct UbrsAltarState
    {
        uint32 active = 0;
        uint32 lastTick = 0;
        uint32 clickedAt = 0;
        uint32 gatherSince = 0;
        uint8 clicks = 0;
        uint8 starts = 0;
        bool running = false;
    };
    // per instance; an entry is only used by the map thread of that instance, the lock guards the table
    std::mutex s_ubrsAltarLock;
    std::unordered_map<uint32, std::shared_ptr<UbrsAltarState>> s_ubrsAltar;

    std::shared_ptr<UbrsAltarState> UbrsAltar(uint32 instanceId)
    {
        std::lock_guard<std::mutex> lock(s_ubrsAltarLock);
        if (s_ubrsAltar.size() > 2000)
            s_ubrsAltar.clear();
        std::shared_ptr<UbrsAltarState>& state = s_ubrsAltar[instanceId];
        if (!state)
            state = std::make_shared<UbrsAltarState>();
        return state;
    }

    bool InEmberseerRoom(Player const* player)
    {
        return player->GetPositionX() > 116.0f && player->GetPositionX() < 173.0f && std::fabs(player->GetPositionY() + 259.0f) < 40.0f
            && player->GetPositionZ() > 88.0f && player->GetPositionZ() < 105.0f;
    }
}

// the last encounter of this dungeon finder entry lies dead in the leader's instance (world thread, while
// the maps stand still): killed and waiting for a respawn, or its corpse still there
// Wailing Caverns: Mutanus the Devourer is in no spawn list, he only comes out of the awakening event, so the
// spawn bosses alone do not make a clear. TYPE_MUTANUS_THE_DEVOURER is 9 in wailing_caverns.h.
bool BotLifeNaralexOpen(Player* leader)
{
    if (!leader || !leader->IsInWorld() || leader->GetMapId() != 43)
        return false;
    InstanceScript* script = leader->GetInstanceScript();
    return script && script->GetData(9) != DONE;
}

bool BotLifeFinalBossDown(Player* leader, uint32 dungeonId)
{
    auto fb = s_finalBoss.find(dungeonId);
    if (fb == s_finalBoss.end() || !leader || !leader->IsInWorld())
        return false;
    {
        std::lock_guard<std::mutex> lock(s_finalKilledLock);
        if (s_finalKilled.count({ leader->GetInstanceId(), fb->second }))
            return true;
    }
    auto spawns = s_finalBossSpawns.find(fb->second);
    if (spawns == s_finalBossSpawns.end())
        return false;
    Map* map = leader->GetMap();
    for (uint32 spawnId : spawns->second)
    {
        if (map->GetCreatureRespawnTime(spawnId))
            return true;
        auto bounds = map->GetCreatureBySpawnIdStore().equal_range(spawnId);
        for (auto itr = bounds.first; itr != bounds.second; ++itr)
            if (itr->second->IsInWorld() && !itr->second->IsAlive())
                return true;
    }
    return false;
}

// The last boss is one that an altar summons (Archaedas), and he is not dead: with every spawned boss down the run is not done
bool BotLifeAltarBossLeft(Player* leader, uint32 dungeonId)
{
    auto const fb = s_finalBoss.find(dungeonId);
    return fb != s_finalBoss.end() && std::any_of(std::begin(s_altarBosses), std::end(s_altarBosses),
        [&](BotLifeAltarBoss const& a) { return a.boss == fb->second; }) && !BotLifeFinalBossDown(leader, dungeonId);
}

// the dungeon finder entry has a known last encounter (read-only after LoadDungeons)
bool BotLifeHasFinalBoss(uint32 dungeonId)
{
    return s_finalBoss.count(dungeonId) > 0;
}

// a last encounter died (map thread)
void BotLifeNoteFinalBossKill(Creature* killed)
{
    uint32 const entry = killed->GetEntry();
    bool last = false;
    for (auto const& fb : s_finalBoss)
        if (fb.second == entry)
        {
            last = true;
            break;
        }
    if (!last)
        return;
    std::lock_guard<std::mutex> lock(s_finalKilledLock);
    if (s_finalKilled.size() > 20000)
        s_finalKilled.clear();
    s_finalKilled.emplace(killed->GetInstanceId(), entry);
}

// An NPC that the instance script turns into another one for a party of the Alliance has the quests of both; the spawn only names the
// first. The Shattered Halls: Stone Guard Stok'ton (55136) comes in after Kargath as Advance Scout Chadwick (55138).
static bool TakesQuestOf(Player* member, uint32 entry)
{
    uint32 const other = entry == 55136 ? 55138 : 0;
    for (uint32 id : { entry, other })
        if (id)
            for (uint32 questId : sObjectMgr->GetCreatureQuestInvolvedRelations(id))
                if (member->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE)
                    return true;
    return false;
}

// a member of the leader's party has a completed quest that an NPC of this dungeon takes (world thread,
// while the maps stand still)
bool BotLifeDungeonHandInPending(Player* leader)
{
    if (!leader || !leader->IsInWorld())
        return false;
    auto it = s_dungeonQuestNpcs.find(leader->GetMapId());
    Group* group = leader->GetGroup();
    if (it == s_dungeonQuestNpcs.end() || !group)
        return false;
    GroupWing const wing = BotLifeWingOf(group);
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsInWorld() || member->GetMap() != leader->GetMap() || !member->IsAlive())
            continue;
        for (DungeonQuestNpc const& qn : it->second)
        {
            if (OutsideWing(wing.area, wing.list, qn.spawnId, qn.area))   // an NPC of another wing
                continue;
            if (TakesQuestOf(member, qn.entry))
                return true;
        }
    }
    return false;
}

// a dungeon finder group of a real player led by a bot: the wing of its dungeon finder entry (map thread of the lead)
void BotLifeSetLfgGroupWing(Group const* group, uint32 dungeonId)
{
    if (!group)
        return;
    auto it = s_wingByDungeon.find(dungeonId);
    GroupWing const wing = it != s_wingByDungeon.end() ? it->second : GroupWing();
    BotLifeSetGroupWing(group->GetLowGUID(), wing.area, wing.list);
}

// ---------------------------------------------------------------------------------------------
// caches

// the maps on which a boss that is only an encounter credit counts, and the spawns that belong to a game event
static std::map<uint32, std::set<uint32>> s_encounterBossMaps;
// place per (map, boss entry): the strict order in which the party takes the bosses of a dungeon
static std::map<std::pair<uint32, uint32>, uint32> s_bossOrder;
static std::set<uint32> s_eventSpawnIds;
// trash whose death starts a boss encounter takes the place of that boss in the order: map, spawn id -> boss entry of the
// encounter. Hellfire Ramparts: the two Hellfire Sentries below Vazruden the Herald bring Vazruden and Nazan down (npc_hellfire_sentry,
// JustDied -> SentryDownBy), the last encounter of the dungeon, while Omor the Unscarred (index 1) was still standing on his ledge.
struct BotLifeEncounterStarter { uint32 mapId; uint32 spawnId; uint32 bossEntry; };
static BotLifeEncounterStarter const s_encounterStarters[] =
{
    { 543, 53822, 17537 },
    { 543, 53823, 17537 },
    // Upper Blackrock Spire: the Chromatic Elite Guards 10-30 yd from General Drakkisath pull him into the fight. They wait like
    // Drakkisath himself until Rend and The Beast are dead or skipped: groups took them first and went home without both.
    { 229, 323163, 10363 },
    { 229, 323164, 10363 },
    { 229, 322589, 10363 },
};
// spawn ids of bosses that were seen hidden and pacified (they rise on a scripted trigger, e.g. the Avatar of Hakkar);
// once such a boss is visible and attackable somebody triggered it on purpose and it is taken before the encounter order. Map threads: locked.
static std::set<uint32> s_risenBosses;
static std::mutex s_risenBossesLock;

// Lower Blackrock Spire: Halycon's death summons Gizrul the Slavener (blackrock_spire.h, boss_halycon.cpp)
constexpr uint32 LBRS_DUNGEON = 32;           // LFGDungeons.dbc
constexpr uint32 LBRS_DATA_GIZRUL = 6;        // DATA_GIZRUL_THE_SLAVENER
constexpr uint32 LBRS_DATA_HALYCON = 7;       // DATA_HALYCON
constexpr uint32 LBRS_NPC_GIZRUL = 10268;
constexpr uint32 LBRS_GIZRUL_LIMIT = 2 * MINUTE * IN_MILLISECONDS;

// Mogu'shan Palace: the three lords are one encounter (DungeonEncounter.dbc "Trial of the King"). They give up
// instead of dying and the instance books the trial once, so only Kuai counts and Ming and Haiyan do not.
static bool BotLifeSharedEncounterBoss(uint32 entry)
{
    return entry == 61444 || entry == 61445;
}

void BotLifeListNavMeshTiles();   // BotLifeParty.cpp

void BotLifeMgr::LoadDungeons()
{
    BotLifeListNavMeshTiles();
    _dungeons.clear();
    _instanceSpawns.clear();
    _bossEntries.clear();
    _gateSpawns.clear();
    _sealedBossSpawns.clear();
    _instanceSpawnIds.clear();

    // dungeons under repair (LfgDungeons ids): picked first, whatever their record, so that every fix
    // gets runs to measure
    _dungeonFocus.clear();
    {
        std::stringstream ss(sConfigMgr->GetStringDefault("BotLife.DungeonFocus", ""));
        std::string id;
        while (std::getline(ss, id, ','))
        {
            id.erase(0, id.find_first_not_of(' '));
            id.erase(id.find_last_not_of(' ') + 1);
            if (!id.empty())
                _dungeonFocus.insert(uint32(std::atoi(id.c_str())));
        }
    }

    // dungeons where the last boss needs a manual gossip click bots cannot do (e.g. Wailing Caverns'
    // Naralex escort event that unlocks Mutanus the Devourer): without this, a bot party reforms here over and
    // over, gets stuck at n-2 bosses, and only frees the slot after the full dungeon timeout.
    _dungeonExcludeMaps.clear();
    {
        std::stringstream ss(sConfigMgr->GetStringDefault("BotLife.DungeonExcludeMaps", "43"));   // 43 = Wailing Caverns
        std::string id;
        while (std::getline(ss, id, ','))
        {
            id.erase(0, id.find_first_not_of(' '));
            id.erase(id.find_last_not_of(' ') + 1);
            if (!id.empty())
                _dungeonExcludeMaps.insert(uint32(std::atoi(id.c_str())));
        }
    }

    // bosses: encounter kill credit, boss scripts, world boss rank, dungeon boss flag
    // the encounter that completes each dungeon finder entry
    s_finalBoss.clear();
    s_finalBossSpawns.clear();
    if (QueryResult result = WorldDatabase.Query("SELECT lastEncounterDungeon, creditEntry FROM instance_encounters WHERE creditType = 0 AND lastEncounterDungeon > 0"))
        do { s_finalBoss[result->Fetch()[0].GetUInt32()] = result->Fetch()[1].GetUInt32(); } while (result->NextRow());
    // Stratholme - Service Entrance: the credit is Baron Rivendare (10440), who has no spawn any more. Lord Aurius Rivendare stands there, so
    // his death counts; every run ended "without the last boss".
    auto rivendare = s_finalBoss.find(274);
    if (rivendare != s_finalBoss.end() && rivendare->second == 10440)
        rivendare->second = 45412;
    // a boss only through instance_encounters counts on the maps of those encounters (DungeonEncounter.dbc):
    // High Inquisitor Fairbanks is credit of encounter 449 of the old Scarlet Monastery (map 189) and no boss on map 1004
    s_encounterBossMaps.clear();
    s_bossOrder.clear();
    // The order of the encounter journal is the fourth column of DungeonEncounter.dbc, which the core does not load. The encounter
    // index is only the bit in the saved mask: the Deadmines count it from the last boss to the first, so Admiral Ripsnarl went
    // before Glubtok and the party walked past him through the rest of the dungeon.
    std::unordered_map<uint32, uint32> encounterOrder;
    {
        DBCFileLoader dbc;
        if (dbc.Load((sWorld->GetDataPath() + "dbc/DungeonEncounter.dbc").c_str(), "niiiisxxx"))
            for (uint32 i = 0; i < dbc.GetNumRows(); ++i)
            {
                DBCFileLoader::Record record = dbc.getRecord(i);
                encounterOrder[record.getUInt(0)] = uint32(int32(record.getUInt(3)) + 0x40000000);   // negative values come first
            }
        else
            BL_LOG_INFO("playerbots", "BotLife: DungeonEncounter.dbc was not read, the bosses are taken by encounter index");
    }
    if (QueryResult result = WorldDatabase.Query("SELECT entry, creditEntry FROM instance_encounters WHERE creditType = 0"))
        do
        {
            uint32 const credit = result->Fetch()[1].GetUInt32();
            _bossEntries.insert(credit);
            DungeonEncounterEntry const* de = sDungeonEncounterStore.LookupEntry(result->Fetch()[0].GetUInt32());
            s_encounterBossMaps[credit].insert(de ? de->mapId : 0u);
            if (de)
            {
                auto place = encounterOrder.find(de->id);
                uint32 const order = place != encounterOrder.end() ? place->second : de->encounterIndex;
                auto ord = s_bossOrder.emplace(std::make_pair(de->mapId, credit), order);
                if (!ord.second && order < ord.first->second)
                    ord.first->second = order;
            }
        } while (result->NextRow());
    for (auto const& ctPair : *sObjectMgr->GetCreatureTemplates())
    {
        CreatureTemplate const& ct = ctPair.second;
        bool const ownBoss = ct.rank == CREATURE_ELITE_WORLDBOSS || sObjectMgr->GetScriptName(ct.ScriptID).rfind("boss_", 0) == 0;
        if (ownBoss || (ct.flags_extra & CREATURE_FLAG_EXTRA_DUNGEON_BOSS))
            _bossEntries.insert(ct.Entry);
        // a boss by itself counts on every map; the dungeon-boss flag does not say so: the core sets it on every
        // encounter credit (High Inquisitor Fairbanks)
        if (ownBoss)
            s_encounterBossMaps.erase(ct.Entry);
    }
    // Many encounters have no creature credit in instance_encounters (Temple of the Jade Serpent: only the Sha of Doubt), and their
    // bosses had no place in the order. An encounter carries the name of its boss; the lords of the Trial of the King are listed.
    {
        std::unordered_map<std::string, std::vector<uint32>> bossesByName;
        for (uint32 entry : _bossEntries)
            if (CreatureTemplate const* ct = sObjectMgr->GetCreatureTemplate(entry))
                bossesByName[ct->Name].push_back(entry);
        bossesByName["Trial of the King"] = { 61442, 61444, 61445 };   // Kuai the Brute, Ming the Cunning, Haiyan the Unstoppable
        for (uint32 i = 0; i < sDungeonEncounterStore.GetNumRows(); ++i)
        {
            DungeonEncounterEntry const* de = sDungeonEncounterStore.LookupEntry(i);
            if (!de || !de->encounterName)
                continue;
            auto place = encounterOrder.find(de->id);
            auto named = bossesByName.find(de->encounterName);
            if (place == encounterOrder.end() || named == bossesByName.end())
                continue;
            for (uint32 entry : named->second)
                s_bossOrder.emplace(std::make_pair(de->mapId, entry), place->second);   // a creature credit goes first
        }
    }
    // spawns of a game event (the Headless Horseman in Scarlet Monastery, Hallow's End) are no boss of the dungeon
    s_eventSpawnIds.clear();
    if (QueryResult result = WorldDatabase.Query("SELECT guid FROM game_event_creature"))
        do { s_eventSpawnIds.insert(result->Fetch()[0].GetUInt32()); } while (result->NextRow());

    std::set<uint32> maps;
    for (uint32 i = 0; i < sLFGDungeonStore.GetNumRows(); ++i)
    {
        LFGDungeonEntry const* dbc = sLFGDungeonStore.LookupEntry(i);
        if (!dbc || dbc->MapID <= 0 || dbc->scenario || (dbc->Flags & lfg::LFG_FLAG_SEASONAL))
            continue;
        bool raid = dbc->TypeID == lfg::LFG_TYPE_RAID;
        if (dbc->TypeID != lfg::LFG_TYPE_DUNGEON && !raid)
            continue;
        // the heroic version is a dungeon of its own in the rotation, for
        // the levels the dungeon finder gives it (the level cap of its expansion)
        bool const heroic = !raid && dbc->DifficultyID == DUNGEON_DIFFICULTY_HEROIC;
        if (!raid && dbc->DifficultyID != DUNGEON_DIFFICULTY_NORMAL && !heroic)
            continue;
        if (raid && dbc->DifficultyID != RAID_DIFFICULTY_10MAN_NORMAL && dbc->DifficultyID != RAID_DIFFICULTY_40MAN)
            continue;
        MapEntry const* mapEntry = sMapStore.LookupEntry(dbc->MapID);
        if (!mapEntry || !mapEntry->Instanceable())
            continue;
        if (_dungeonExcludeMaps.count(uint32(dbc->MapID)))
            continue;
        lfg::LFGDungeonData const* data = sLFGMgr->GetLFGDungeon(dbc->ID);
        if (!data || (data->x == 0.0f && data->y == 0.0f))
            continue;

        BotLifeDungeon d;
        d.id = dbc->ID;
        d.map = uint32(dbc->MapID);
        d.difficulty = uint8(dbc->DifficultyID);
        d.minLevel = uint8(dbc->recminlevel ? dbc->recminlevel : dbc->minlevel);
        d.maxLevel = uint8(dbc->recmaxlevel ? dbc->recmaxlevel : dbc->maxlevel);
        if (d.minLevel < dbc->minlevel)
            d.minLevel = uint8(dbc->minlevel);
        // bot parties run a dungeon a little above its recommendation - from its top up to the finder's
        // maximum; at the bottom of the range they wiped at every boss
        if (!raid && dbc->maxlevel > d.maxLevel)
        {
            d.minLevel = uint8(std::min<uint32>(uint32(d.maxLevel) + 1, dbc->maxlevel));
            d.maxLevel = uint8(dbc->maxlevel);
        }
        // the entrance can ask for a higher level than the dungeon finder; such a party is refused
        if (AccessRequirement const* ar = sObjectMgr->GetAccessRequirement(d.map, Difficulty(d.difficulty)))
            if (ar->levelMin > d.minLevel)
                d.minLevel = ar->levelMin;
        if (!d.minLevel || d.maxLevel < d.minLevel)
            continue;
        d.raid = raid;
        d.faction = dbc->faction;
        d.x = data->x;
        d.y = data->y;
        d.z = data->z;
        d.o = data->o;
        d.name = dbc->name ? dbc->name : "";
        if (heroic)
            d.name += " (heroic)";
        _dungeons.push_back(d);
        maps.insert(d.map);
    }

    uint32 spawnCount = 0;
    std::unordered_map<uint32, std::vector<DungeonQuestNpc>> listMapSpawns;   // every creature spawn of the instance maps
    if (!maps.empty())
    {
        std::ostringstream ids;
        for (uint32 m : maps)
            ids << (ids.tellp() ? "," : "") << m;
        s_dungeonQuestNpcs.clear();
        s_eventNpcs.clear();
        if (QueryResult result = WorldDatabase.Query(BL_SQL("SELECT guid, id, map, spawnMask, position_x, position_y, position_z, areaId FROM creature "
            "WHERE (phaseMask & 1) = 1 AND phaseGroup = 0 AND map IN ({})", ids.str())))
        {
            do
            {
                Field* f = result->Fetch();
                CreatureTemplate const* ct = sObjectMgr->GetCreatureTemplate(f[1].GetUInt32());
                if (!ct)
                    continue;
                uint32 const mapId = f[2].GetUInt32();
                listMapSpawns[mapId].push_back({ f[0].GetUInt32(), ct->Entry, f[4].GetFloat(), f[5].GetFloat(), f[6].GetFloat() });
                // a scripted gossip NPC without a service role - an event starter
                {
                    uint32 const roles = UNIT_NPC_FLAG_VENDOR | UNIT_NPC_FLAG_TRAINER | UNIT_NPC_FLAG_FLIGHTMASTER | UNIT_NPC_FLAG_INNKEEPER
                        | UNIT_NPC_FLAG_BANKER | UNIT_NPC_FLAG_AUCTIONEER | UNIT_NPC_FLAG_REPAIR | UNIT_NPC_FLAG_SPIRITHEALER | UNIT_NPC_FLAG_SPIRITGUIDE;
                    if ((ct->npcflag & UNIT_NPC_FLAG_GOSSIP) && !(ct->npcflag & roles) && ct->ScriptID)
                        s_eventNpcs[mapId].push_back({ f[0].GetUInt32(), ct->Entry, f[4].GetFloat(), f[5].GetFloat(), f[6].GetFloat(), f[7].GetUInt32() });
                }
                // an NPC that gives or takes quests
                {
                    auto starts = sObjectMgr->GetCreatureQuestRelations(ct->Entry);
                    auto ends = sObjectMgr->GetCreatureQuestInvolvedRelations(ct->Entry);
                    if (starts.begin() != starts.end() || ends.begin() != ends.end())
                        s_dungeonQuestNpcs[mapId].push_back({ f[0].GetUInt32(), ct->Entry, f[4].GetFloat(), f[5].GetFloat(), f[6].GetFloat(), f[7].GetUInt32() });
                }
                // spawns of a last encounter
                for (auto const& fb : s_finalBoss)
                    if (fb.second == ct->Entry)
                    {
                        s_finalBossSpawns[ct->Entry].push_back(f[0].GetUInt32());
                        break;
                    }
                if (IsSceneryBoss(mapId, ct->Entry))
                {
                    _instanceSpawnIds.insert(f[0].GetUInt32());   // known, so no unlisted target either
                    continue;
                }
                BotLifeInstanceSpawn s;
                s.spawnId = f[0].GetUInt32();
                s.entry = ct->Entry;
                s.spawnMask = f[3].GetUInt32();
                s.x = f[4].GetFloat();
                s.y = f[5].GetFloat();
                s.z = f[6].GetFloat();
                s.area = f[7].GetUInt32();
                s.boss = _bossEntries.count(ct->Entry) > 0;
                // only on the maps of its encounters, and never a spawn of a game event
                if (s.boss)
                {
                    auto em = s_encounterBossMaps.find(ct->Entry);
                    if (em != s_encounterBossMaps.end() && !em->second.count(mapId) && !em->second.count(0u))
                        s.boss = false;
                    if (s_eventSpawnIds.count(s.spawnId))
                        s.boss = false;
                }
                FactionTemplateEntry const* ft = sFactionTemplateStore.LookupEntry(ct->faction);
                // a hostile boss that only talks or gives a quest (Prince Tortheldrin, Lord Vyletongue, Princess Theradras) is fought
                // like any other. Left out of the list it was found only after all the trash, and the boss order never saw it.
                bool const gossipBoss = s.boss && ct->npcflag && !(ct->npcflag & ~uint32(UNIT_NPC_FLAG_GOSSIP | UNIT_NPC_FLAG_QUESTGIVER))
                    && ft && ft->IsHostileToPlayers();
                bool const pullTarget = (!ct->npcflag || gossipBoss)
                    && ct->type != CREATURE_TYPE_CRITTER && ct->type != CREATURE_TYPE_NON_COMBAT_PET && ct->type != CREATURE_TYPE_TOTEM
                    && !(ct->unit_flags & (UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_IMMUNE_TO_PC))
                    // triggers/bunnies (invisible, not meant to be fought) are no pull targets
                    && (!(ct->flags_extra & CREATURE_FLAG_EXTRA_TRIGGER) || s.boss)
                    // a boss neutral to all is fought as well (Kresh, Wailing Caverns)
                    && ft && (ft->IsHostileToPlayers() || (s.boss && ft->IsNeutralToAll()));
                // the mobs of a kill-gate are listed apart, the neutral ones too. Stormstout Brewery: 45 of
                // the 52 hozen that count for Ook-Ook are faction 190 and were in no list - the gate could reach 7 of 40.
                if (IsKillGateEntry(mapId, ct->Entry) && !(ct->unit_flags & (UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE)))
                    _gateSpawns[mapId].push_back(s);
                if (!pullTarget)
                {
                    // a boss that starts out sealed, friendly or talking: the leader walks up to it when
                    // nothing else is left (VisitSealedBoss), and fights it once it has opened up (PickUnlistedTarget)
                    if (s.boss || IsBossSummoner(mapId, ct->Entry))   // (gao)
                        _sealedBossSpawns[mapId].push_back(s);
                    continue;
                }
                _instanceSpawns[mapId].push_back(s);
                _instanceSpawnIds.insert(s.spawnId);
                ++spawnCount;
            } while (result->NextRow());
        }
        // scripted levers, altars and door objects of the dungeon maps, for the walk when nothing else is left
        s_eventObjects.clear();
        if (QueryResult result = WorldDatabase.Query(BL_SQL("SELECT guid, id, map, spawnMask, position_x, position_y, position_z, areaId, ScriptName FROM gameobject "
            "WHERE (phaseMask & 1) = 1 AND phaseGroup = 0 AND map IN ({})", ids.str())))
        {
            do
            {
                Field* f = result->Fetch();
                GameObjectTemplate const* gt = sObjectMgr->GetGameObjectTemplate(f[1].GetUInt32());
                if (!gt || (!gt->ScriptId && f[8].GetString().empty()))
                    continue;
                if (gt->type != GAMEOBJECT_TYPE_BUTTON && gt->type != GAMEOBJECT_TYPE_SUMMONING_RITUAL && gt->type != GAMEOBJECT_TYPE_DOOR)
                    continue;
                MapEntry const* mapEntry = sMapStore.LookupEntry(f[2].GetUInt32());
                if (!mapEntry || !mapEntry->IsNonRaidDungeon())
                    continue;
                s_eventObjects[f[2].GetUInt32()].push_back({ f[0].GetUInt32(), gt->entry, gt->type, f[3].GetUInt32(), f[4].GetFloat(), f[5].GetFloat(),
                    f[6].GetFloat(), f[7].GetUInt32() });
            } while (result->NextRow());
        }
    }

    // a map that the dungeon finder splits into wings: each wing keeps to its own part of the map (see the lists above)
    s_wingSpawns.clear();
    {
        std::map<std::pair<uint32, uint8>, std::vector<BotLifeDungeon*>> wings;   // (map, difficulty) -> entries
        for (BotLifeDungeon& d : _dungeons)
            wings[{ d.map, d.difficulty }].push_back(&d);
        for (auto& w : wings)
        {
            if (w.second.size() < 2)
                continue;
            uint32 const mapId = w.first.first;
            // (area) the area of the last encounter of every entry; all different and all a part of the zone, or none of them
            std::vector<uint32> wingAreas;
            std::set<uint32> areas;
            for (BotLifeDungeon* d : w.second)
            {
                uint32 area = 0;
                auto fb = s_finalBoss.find(d->id);
                if (fb != s_finalBoss.end())
                    for (auto const* list : { &_instanceSpawns, &_sealedBossSpawns })
                    {
                        auto it = list->find(mapId);
                        if (it != list->end())
                            for (BotLifeInstanceSpawn const& s : it->second)
                                if (s.entry == fb->second && s.area)
                                    area = s.area;
                    }
                AreaTableEntry const* at = area ? sAreaTableStore.LookupEntry(area) : nullptr;
                if (!at || !at->ParentAreaID || s_wingBossLists.count(d->id))   // the zone itself is no wing; a boss list goes before the areas
                    area = 0;
                wingAreas.push_back(area);
                areas.insert(area);
            }
            if (!areas.count(0) && areas.size() == w.second.size())
            {
                for (size_t i = 0; i < w.second.size(); ++i)
                {
                    w.second[i]->wingArea = wingAreas[i];
                    BL_LOG_INFO("server.loading", ">> BotLife: {} ({}) keeps to area {} of map {}", w.second[i]->name, w.second[i]->id, wingAreas[i], mapId);
                }
                continue;
            }
            // (list) every spawn belongs to the wing of the nearest boss spawn: the bosses of the lists and all other bosses of the map
            std::map<uint32, uint32> bossWing;   // creature entry -> dungeon finder id
            for (BotLifeDungeon* d : w.second)
            {
                auto bl = s_wingBossLists.find(d->id);
                if (bl != s_wingBossLists.end())
                    for (uint32 entry : bl->second)
                        bossWing[entry] = d->id;
            }
            if (bossWing.empty())
            {
                BL_LOG_INFO("server.loading", ">> BotLife: map {} has {} dungeon finder entries and no wings: whole map", mapId, uint32(w.second.size()));
                continue;
            }
            std::vector<std::pair<BotLifeInstanceSpawn const*, uint32>> anchors;   // boss spawn, its wing (0 = no list)
            for (auto const* list : { &_instanceSpawns, &_sealedBossSpawns })
            {
                auto it = list->find(mapId);
                if (it != list->end())
                    for (BotLifeInstanceSpawn const& s : it->second)
                    {
                        auto bw = bossWing.find(s.entry);
                        if (s.boss || bw != bossWing.end())
                            anchors.emplace_back(&s, bw != bossWing.end() ? bw->second : 0u);
                    }
            }
            auto spawnsIt = listMapSpawns.find(mapId);
            if (anchors.empty() || spawnsIt == listMapSpawns.end())
                continue;
            for (DungeonQuestNpc const& c : spawnsIt->second)
            {
                uint32 best = 0;
                float bestDist = 0.0f;
                for (auto const& a : anchors)
                {
                    float const dx = c.x - a.first->x, dy = c.y - a.first->y, dz = (c.z - a.first->z) * 3.0f;   // floors apart count more
                    float const dist = dx * dx + dy * dy + dz * dz;
                    if (!best || dist < bestDist)
                    {
                        best = a.second ? a.second : 0xFFFFFFFFu;
                        bestDist = dist;
                    }
                }
                if (best && best != 0xFFFFFFFFu)
                    s_wingSpawns[best].insert(c.spawnId);
            }
            // the scripted objects of the map by the same rule (key: guid | 0x80000000, as in gossipUsed)
            auto objectsIt = s_eventObjects.find(mapId);
            if (objectsIt != s_eventObjects.end())
                for (DungeonEventObject const& o : objectsIt->second)
                {
                    uint32 best = 0;
                    float bestDist = 0.0f;
                    for (auto const& a : anchors)
                    {
                        float const dx = o.x - a.first->x, dy = o.y - a.first->y, dz = (o.z - a.first->z) * 3.0f;
                        float const dist = dx * dx + dy * dy + dz * dz;
                        if (!best || dist < bestDist)
                        {
                            best = a.second ? a.second : 0xFFFFFFFFu;
                            bestDist = dist;
                        }
                    }
                    if (best && best != 0xFFFFFFFFu)
                        s_wingSpawns[best].insert(o.guid | 0x80000000u);
                }
            for (BotLifeDungeon* d : w.second)
                if (s_wingBossLists.count(d->id))
                {
                    d->wingList = true;
                    BL_LOG_INFO("server.loading", ">> BotLife: {} ({}) keeps to {} spawns of map {} (boss list)", d->name, d->id,
                        uint32(s_wingSpawns[d->id].size()), mapId);
                }
        }
    }
    // Blackrock Depths - Upper City starts where the Abandoned Mole Machine at the entrance brings a player ('Just past the
    // Grim Guzzler', Tunnel to Shadowforge City)
    if (SpellTargetPosition const* mole = sSpellMgr->GetSpellTargetPosition(93087, EFFECT_0))
        for (BotLifeDungeon& d : _dungeons)
            if (d.id == 276 && d.map == mole->target_mapId)
            {
                d.x = mole->target_X;
                d.y = mole->target_Y;
                d.z = mole->target_Z;
                d.o = mole->target_Orientation;
            }
    s_wingByDungeon.clear();
    for (BotLifeDungeon const& d : _dungeons)
        if (d.wingArea || d.wingList)
            s_wingByDungeon[d.id] = { d.wingArea, d.wingList ? d.id : 0u };

    // dungeons need something to fight
    _dungeons.erase(std::remove_if(_dungeons.begin(), _dungeons.end(), [this](BotLifeDungeon& d)
    {
        auto it = _instanceSpawns.find(d.map);
        if (it == _instanceSpawns.end())
            return true;
        uint32 bit = 1u << d.difficulty;
        uint32 count = 0;
        for (BotLifeInstanceSpawn const& s : it->second)
            if (s.spawnMask & bit)   // spawnMask 0 is never loaded by the core
            {
                ++count;
                if (s.boss && !BotLifeSharedEncounterBoss(s.entry) && !OutsideWing(d.wingArea, d.wingList ? d.id : 0, s.spawnId, s.area))
                    ++d.bosses;
            }
        // the bosses that start sealed (not attackable) count as well
        auto sealedIt = _sealedBossSpawns.find(d.map);
        if (sealedIt != _sealedBossSpawns.end())
            for (BotLifeInstanceSpawn const& s : sealedIt->second)
                if ((s.spawnMask & bit) && s.boss && !BotLifeSharedEncounterBoss(s.entry) && !OutsideWing(d.wingArea, d.wingList ? d.id : 0, s.spawnId, s.area))
                    ++d.bosses;
        // he is summoned when Halycon dies and has no spawn of his own
        if (d.id == LBRS_DUNGEON && !std::any_of(it->second.begin(), it->second.end(), [](BotLifeInstanceSpawn const& s) { return s.entry == LBRS_NPC_GIZRUL; }))
            ++d.bosses;
        // The Black Morass: its three bosses come out of the rifts
        if (d.map == 269)
            d.bosses += 3;
        return count < 10;
    }), _dungeons.end());

    // dungeons the bots keep wiping in and never clear: leave them to real players
    _dungeonRecord.clear();
    if (QueryResult result = PlayerbotsDatabase.Query("SELECT dungeon, CAST(SUM(bosses = 0 AND result <> 'cleared') AS UNSIGNED), CAST(SUM(bosses > 0 OR result = 'cleared') AS UNSIGNED) "
        "FROM botlife_dungeon_runs WHERE result <> 'marker' "
        // a 'reset' marker (after core/script fixes) gives every dungeon a clean record
        "AND ts > COALESCE((SELECT MAX(m.ts) FROM (SELECT ts FROM botlife_dungeon_runs WHERE result = 'marker' AND name LIKE '%reset%') m), 0) "
        "GROUP BY dungeon"))
        do
        {
            Field* f = result->Fetch();
            _dungeonRecord[f[0].GetUInt32()] = { uint32(f[1].GetUInt64()), uint32(f[2].GetUInt64()) };
        } while (result->NextRow());

    // dungeons the bots could not do (stalled or wiped without a kill, no boss in time), remembered across restarts.
    // the mark runs out (after the record: how long depends on whether the bots ever beat the dungeon)
    _badDungeons.clear();
    if (QueryResult result = PlayerbotsDatabase.Query("SELECT id, ts FROM botlife_bad_dungeon"))
        do
        {
            Field* f = result->Fetch();
            uint32 const until = BadDungeonUntil(f[0].GetUInt32(), f[1].GetUInt32());
            if (until > uint32(GameTime::GetGameTime()))
                _badDungeons[f[0].GetUInt32()] = until;
        } while (result->NextRow());

    _dungeonFocusMaps.clear();
    for (BotLifeDungeon const& d : _dungeons)
        if (_dungeonFocus.count(d.id))
            _dungeonFocusMaps.insert(d.map);

    uint32 raids = uint32(std::count_if(_dungeons.begin(), _dungeons.end(), [](BotLifeDungeon const& d) { return d.raid; }));
    BL_LOG_INFO("server.loading", ">> BotLife: {} dungeons + {} raids for bot parties, {} hostile instance spawns, {} out of rotation for now",
        uint32(_dungeons.size()) - raids, raids, spawnCount, uint32(_badDungeons.size()));
}

bool BotLifeMgr::IsBadDungeon(uint32 id) const
{
    auto it = _badDungeons.find(id);
    return it != _badDungeons.end() && it->second > uint32(GameTime::GetGameTime());
}

// a dungeon the bots have beaten before is tried again after a few hours, one they never got a boss in after a few days
uint32 BotLifeMgr::BadDungeonUntil(uint32 id, uint32 markedAt) const
{
    auto rec = _dungeonRecord.find(id);
    bool const proven = rec != _dungeonRecord.end() && rec->second.second > 0;
    return markedAt + (proven ? _badDungeonHours * HOUR : _badDungeonDays * DAY);
}

void BotLifeMgr::MarkBadDungeon(BotLifeDungeon const& d, char const* reason)
{
    if (IsBadDungeon(d.id))
        return;
    uint32 const marked = uint32(GameTime::GetGameTime());
    _badDungeons[d.id] = BadDungeonUntil(d.id, marked);
    std::string name = d.name;
    PlayerbotsDatabase.EscapeString(name);
    BotLifeExecute(BL_SQL("REPLACE INTO botlife_bad_dungeon (id, name, reason, ts) VALUES ({}, '{}', '{}', {})",
        d.id, name, reason, marked));
}

// ---------------------------------------------------------------------------------------------
// world thread: forming dungeon / raid parties

void BotLifeMgr::FormInstanceParties(uint32 now, bool raid)
{
    uint8 type = raid ? BOTLIFE_PARTY_RAID : BOTLIFE_PARTY_DUNGEON;
    uint32 active = 0;
    for (auto const& p : _parties)
        if (p.second.type == type)
            ++active;
    uint32 wanted = raid ? _raidParties : _dungeonParties;
    if (active >= wanted)
        return;

    // candidates by team and role
    struct Pool { std::vector<Player*> tanks, heals, dps; };
    Pool pools[2];
    for (auto const& pair : sRandomPlayerbotMgr->GetAllBots())
    {
        Player* bot = pair.second;
        if (IsBanker(bot->GetGUID()) || IsLfgBot(bot->GetGUID()) || IsWalker(bot) || !IsInstanceCandidate(bot))
            continue;
        Pool& pool = pools[bot->GetTeam() == HORDE ? 1 : 0];
        if (PlayerBotSpec::IsTank(bot, true))
            pool.tanks.push_back(bot);
        else if (PlayerBotSpec::IsHeal(bot, true))
            pool.heals.push_back(bot);
        else
            pool.dps.push_back(bot);
    }

    uint32 size = raid ? _raidSize : 5;
    uint32 needTanks = raid ? 2 : 1;
    uint32 needHeals = raid ? (size >= 20 ? 5 : 3) : 1;

    for (uint32 attempt = 0; attempt < 30 && active < wanted; ++attempt)
    {
        Pool& pool = pools[urand(0, 1)];
        if (pool.tanks.size() < needTanks || pool.heals.size() < needHeals || pool.dps.size() < size - needTanks - needHeals)
            continue;
        Player* leader = pool.tanks[urand(0, pool.tanks.size() - 1)];
        // a dungeon under repair first (BotLife.DungeonFocus), led by a tank of its level
        int32 focusIndex = -1;
        if (!_dungeonFocus.empty() && urand(1, 100) <= _dungeonFocusChance)
        {
            std::vector<uint32> wantedDungeons;
            for (uint32 i = 0; i < _dungeons.size(); ++i)
                if (_dungeons[i].raid == raid && _dungeonFocus.count(_dungeons[i].id) && HeroicAllowed(_dungeons[i]))
                    wantedDungeons.push_back(i);
            // try every focus dungeon in random order, not one random pick: with three dungeons under repair
            // and tanks of the right level for only one of them, two of three attempts silently fell back to a normal party
            for (size_t i = wantedDungeons.size(); i > 1; --i)
                std::swap(wantedDungeons[i - 1], wantedDungeons[urand(0, uint32(i - 1))]);
            for (uint32 const wantedIndex : wantedDungeons)
            {
                BotLifeDungeon const& fd = _dungeons[wantedIndex];
                std::vector<Player*> fitTanks;
                for (Player* tank : pool.tanks)
                    if (tank->GetLevel() >= fd.minLevel && tank->GetLevel() <= fd.maxLevel && FactionFits(fd.faction, tank)
                        && HasEntryQuest(fd, tank))
                        fitTanks.push_back(tank);
                if (!fitTanks.empty())
                {
                    leader = fitTanks[urand(0, fitTanks.size() - 1)];
                    focusIndex = int32(wantedIndex);
                    break;
                }
            }
            if (focusIndex < 0 && !wantedDungeons.empty())
                BL_LOG_INFO("playerbots", "BotLife: dungeon focus: no free tank of the right level and faction in pool {} ({} tanks, {} heals, {} dps)",
                    &pool == &pools[0] ? "Alliance" : "Horde", uint32(pool.tanks.size()), uint32(pool.heals.size()), uint32(pool.dps.size()));
            // no fitting tank online - bring one in from the offline pool for the next pass (at most one per minute)
            if (focusIndex < 0 && !wantedDungeons.empty())
            {
                static uint32 s_lastFocusLogin = 0;
                uint32 const nowSec = uint32(GameTime::GetGameTime());
                if (!s_lastFocusLogin || nowSec - s_lastFocusLogin >= 60)
                {
                    s_lastFocusLogin = nowSec;
                    BotLifeDungeon const& fd = _dungeons[wantedDungeons[0]];   // already in random order
                    std::string ids;
                    for (uint32 id : sPlayerbotAIConfig->randomBotAccounts)
                        ids += (ids.empty() ? "" : ",") + std::to_string(id);
                    // only one that finished the quest of the entrance, or a new tank would be brought in every minute
                    std::string entryQuest;
                    if (AccessRequirement const* ar = sObjectMgr->GetAccessRequirement(fd.map, Difficulty(fd.difficulty)))
                        if (ar->quest_A || ar->quest_H)
                            entryQuest = "AND guid IN (SELECT guid FROM character_queststatus_rewarded WHERE quest IN ("
                                + std::to_string(ar->quest_A) + "," + std::to_string(ar->quest_H) + ")) ";
                    // tank specs as in RoleOfSpec: 73 66 250 104 268
                    if (!ids.empty())
                        if (QueryResult result = CharacterDatabase.Query(BL_SQL("SELECT guid, race FROM characters WHERE account IN ({}) AND online = 0 "
                            "AND level BETWEEN {} AND {} AND CAST(SUBSTRING_INDEX(talentTree, ' ', 1) AS UNSIGNED) IN (73,66,250,104,268) {}"
                            "ORDER BY RAND() LIMIT 30", ids, fd.minLevel, fd.maxLevel, entryQuest)))
                            do
                            {
                                Field* f = result->Fetch();
                                ObjectGuid const guid = ObjectGuid::Create<HighGuid::Player>(f[0].GetUInt32());
                                uint32 const team = Player::TeamForRace(f[1].GetUInt8());
                                if (fd.faction >= 0 && (team != HORDE && team != ALLIANCE || (fd.faction == 0) != (team == HORDE)))
                                    continue;
                                if (IsBanker(guid) || IsLfgBot(guid))
                                    continue;
                                {
                                    sRandomPlayerbotMgr->AddPlayerBot(guid, 0);
                                    BL_LOG_INFO("playerbots", "BotLife: dungeon focus: logged in tank {} for dungeon {} (level {}-{})",
                                        guid.GetCounter(), fd.id, fd.minLevel, fd.maxLevel);
                                    break;
                                }
                            } while (result->NextRow());
                }
            }
        }
        // of a handful of tanks, the one whose guild has the most healers and damage dealers of
        // about its level waiting - so that the group really is a guild group and not two guild mates with strangers
        if (_guildGroups && focusIndex < 0)
        {
            uint32 bestScore = 0;
            for (uint32 sample = 0; sample < 8; ++sample)
            {
                Player* tank = pool.tanks[urand(0, pool.tanks.size() - 1)];
                uint32 const guildId = tank->GetGuildId();
                if (!guildId)
                    continue;
                auto mates = [&](std::vector<Player*> const& from, uint32 cap)
                {
                    uint32 n = 0;
                    for (Player* bot : from)
                    {
                        if (n >= cap)
                            break;
                        int32 const diff = int32(bot->GetLevel()) - int32(tank->GetLevel());
                        if (bot != tank && bot->GetGuildId() == guildId && diff >= -4 && diff <= 4)
                            ++n;
                    }
                    return n;
                };
                uint32 const score = mates(pool.heals, needHeals) + mates(pool.dps, size - needTanks - needHeals) + mates(pool.tanks, needTanks - 1);
                if (score > bestScore)
                {
                    bestScore = score;
                    leader = tank;
                }
            }
        }
        uint32 level = leader->GetLevel();

        // dungeons that fit the leader; raids: old content (the bots out-level it a bit) or current level
        std::vector<uint32> fits;
        for (uint32 i = 0; i < _dungeons.size(); ++i)
        {
            BotLifeDungeon const& d = _dungeons[i];
            if (d.raid != raid || !HeroicAllowed(d) || IsBadDungeon(d.id) || !FactionFits(d.faction, leader) || !HasEntryQuest(d, leader))
                continue;
            auto rec = _dungeonRecord.find(d.id);
            if (rec != _dungeonRecord.end() && rec->second.first >= 3 && !rec->second.second)
                continue;   // 3+ runs without a single boss, never a success
            // raids: only content the bots out-level (current raids are beyond bot tactics)
            // pre-MoP raids also at their own level cap (60/70/80/85), as a group of that level; MoP raids
            // still only out-levelled (never, at 90)
            uint32 raidMin = uint32(d.maxLevel) + (d.maxLevel < 90 ? 0 : 3);
            if (raid ? (level >= raidMin && level <= uint32(d.maxLevel) + 25) : (level >= d.minLevel && level <= d.maxLevel))
                fits.push_back(i);
        }
        if (focusIndex >= 0)
        {
            fits.clear();
            fits.push_back(uint32(focusIndex));
        }
        if (fits.empty())
            continue;
        uint32 index = fits[urand(0, fits.size() - 1)];
        BotLifeDungeon const& d = _dungeons[index];
        uint32 minL = d.minLevel, maxL = raid ? 255 : d.maxLevel;
        // a raid party of the size the raid was made for: MapDifficulty.dbc maxPlayers of its map and difficulty (5.4.8:
        // Molten Core, Blackwing Lair and Ahn'Qiraj Temple 40, the other raids of the rotation 10); BotLife.RaidSize only without a number
        uint32 partySize = size, partyTanks = needTanks, partyHeals = needHeals;
        if (raid)
        {
            MapDifficulty const* md = sDBCManager.GetMapDifficultyData(d.map, Difficulty(d.difficulty));
            partySize = md && md->maxPlayers ? std::min<uint32>(40, std::max<uint32>(6, md->maxPlayers)) : _raidSize;
            partyTanks = partySize >= 40 ? 4 : partySize >= 25 ? 3 : 2;
            partyHeals = partySize >= 40 ? 10 : partySize >= 25 ? 6 : partySize >= 20 ? 5 : 3;
        }

        auto pick = [&](std::vector<Player*>& from, uint32 count, std::vector<Player*>& out) -> bool
        {
            std::vector<Player*> chosen;
            std::vector<size_t> order(from.size());
            for (size_t i = 0; i < order.size(); ++i)
                order[i] = i;
            for (size_t i = order.size(); i > 1; --i)
                std::swap(order[i - 1], order[urand(0, uint32(i - 1))]);
            // guild mates of the leader first - players run dungeons and raids with their guild,
            // and a group of one guild is a guild group (guild experience, guild challenges, the Guild Run achievements)
            if (_guildGroups && leader->GetGuildId())
                std::stable_partition(order.begin(), order.end(), [&](size_t i) { return from[i]->GetGuildId() == leader->GetGuildId(); });
            for (size_t i : order)
            {
                Player* bot = from[i];
                if (bot == leader || std::find(out.begin(), out.end(), bot) != out.end())
                    continue;
                int32 diff = int32(bot->GetLevel()) - int32(level);
                if (bot->GetLevel() < minL || bot->GetLevel() > maxL || diff < -4 || diff > 4 || !HasEntryQuest(d, bot))
                    continue;
                chosen.push_back(bot);
                if (chosen.size() >= count)
                    break;
            }
            if (chosen.size() < count)
                return false;
            out.insert(out.end(), chosen.begin(), chosen.end());
            return true;
        };

        std::vector<Player*> members;
        if (!pick(pool.tanks, partyTanks - 1, members) || !pick(pool.heals, partyHeals, members)
            || !pick(pool.dps, partySize - partyTanks - partyHeals, members))
            continue;
        if (raid)
            BL_LOG_INFO("playerbots", "BotLife: raid party of {} ({} tanks, {} healers) for {} (map {}, difficulty {})", uint32(members.size()) + 1,
                partyTanks, partyHeals, d.name, d.map, uint32(d.difficulty));

        // remember where everybody was
        std::vector<Player*> all = members;
        all.push_back(leader);
        std::unordered_map<ObjectGuid, BotLifeLocation> origin;
        for (Player* p : all)
        {
            BotLifeLocation loc;
            loc.map = p->GetMapId();
            loc.x = p->GetPositionX();
            loc.y = p->GetPositionY();
            loc.z = p->GetPositionZ();
            loc.o = p->GetOrientation();
            origin[p->GetGUID()] = loc;
        }

        // Lower Blackrock Spire (dungeon finder id 32): cleared runs already take over 40 min, give it 60.
        uint32 minutes = raid ? _raidMinutes : d.id == 32 ? std::max<uint32>(_dungeonMinutes, 60) : _dungeonMinutes;
        if (!CreateParty(leader, members, type, minutes * MINUTE * IN_MILLISECONDS))
            continue;
        Group* group = leader->GetGroup();
        if (!group)
            continue;
        // the difficulty of the dungeon that was picked (CreateParty sets normal)
        // CreateParty sets it while the leader is alone in the group, and Group::AddMember copies the group
        // difficulty onto a member only from level 70 (LEVELREQUIREMENT_HEROIC). A bot that was in a heroic party keeps the
        // personal difficulty HEROIC (Group::SetDungeonDifficulty sets it on every member), and MapManager::CanPlayerEnter looks
        // at the PLAYER's difficulty: maps with a HEROIC access_requirement row (level 90: Scarlet Monastery 1004, Scarlet
        // Halls 1001, Scholomance) refuse such a bot silently - it stays outside for the whole run. Set it again for the whole
        // party, normal too.
        if (!raid)
        {
            group->SetDungeonDifficulty(Difficulty(d.difficulty));
            if (d.difficulty != DUNGEON_DIFFICULTY_NORMAL)
                Count(BLC_HEROIC_START);
        }
        BotLifeParty& party = _parties[group->GetLowGUID()];
        party.dungeon = int32(index);
        party.origin = std::move(origin);
        BotLifeSetGroupWing(group->GetLowGUID(), d.wingArea, d.wingList ? d.id : 0);

        // teleports deferred to each bot own map thread (QueueTeleport) to remove the cross-thread
        // TeleportTo race. The leader-refused-entry abort relied on TeleportTo's immediate bool, which a deferred
        // teleport cannot return; an unenterable dungeon is now pruned by the normal stall/disband + MarkBadDungeon path.
        // a bot keeps no lockout of the instance its party is about to enter. A bot that killed a boss of a raid
        // stays bound to that instance until the reset; a party of bots bound to different instances was refused at the door
        // The dungeon finder side does the same for heroics.
        uint32 released = 0;
        for (Player* p : all)
        {
            if (p->GetMapId() == d.map)
                continue;
            bool bound = false;
            for (uint8 difficulty = 0; difficulty < MAX_DIFFICULTY; ++difficulty)
                if (p->GetBoundInstance(d.map, Difficulty(difficulty)))
                {
                    p->UnbindInstance(d.map, Difficulty(difficulty));   // nothing happens when the bind sits under the other raid size
                    bound = true;
                }
            if (bound)
                ++released;
        }
        // the group itself can still be bound to the instance of an earlier run (its last boss dead): drop that too
        uint32 groupBinds = 0;
        for (uint8 difficulty = 0; difficulty < MAX_DIFFICULTY; ++difficulty)
            if (group->GetBoundInstance(Difficulty(difficulty), d.map))
            {
                group->UnbindInstance(d.map, difficulty);
                ++groupBinds;
            }
        if (released || groupBinds)
            BL_LOG_INFO("playerbots", "BotLife: {} of {} bots released their lockout of {} for the party of {} (group binds dropped: {})", released,
                all.size(), d.name, leader->GetName(), groupBinds);

        QueueTeleport(leader, d.map, d.x, d.y, d.z, d.o);
        for (Player* member : members)
            QueueTeleport(member, d.map, d.x + frand(-2.0f, 2.0f), d.y + frand(-2.0f, 2.0f), d.z, d.o);

        for (Player* p : all)
        {
            for (auto& v : { &pool.tanks, &pool.heals, &pool.dps })
                v->erase(std::remove(v->begin(), v->end(), p), v->end());
        }
        ++active;
        Count(raid ? BLC_RAID_START : BLC_DUNGEON_START);
        BL_LOG_INFO("playerbots", "BotLife: {} party led by {} (lvl {}) enters {} ({} map {}, lvl {}-{}, {} bosses)",
            raid ? "raid" : "dungeon", leader->GetName(), level, d.name, d.id, d.map, uint32(d.minLevel), uint32(d.maxLevel), d.bosses);
    }
}

// ---------------------------------------------------------------------------------------------
// map thread: the leader crawls through the instance

Creature* BotLifeMgr::SpawnCreature(Map* map, uint32 spawnId) const
{
    auto bounds = map->GetCreatureBySpawnIdStore().equal_range(spawnId);
    Creature* any = nullptr;
    for (auto it = bounds.first; it != bounds.second; ++it)
    {
        Creature* c = it->second;
        if (!c || !c->IsInWorld())
            continue;
        if (c->IsAlive())
            return c;
        any = c;
    }
    return any;
}

// during Hallow End the Headless Horseman is spawned in every Scarlet Monastery (map 1004) and walks
// through the normal runs: no target there, only the group of his own holiday dungeon fights him
static bool IsHorsemanOutsideHisDungeon(Player* bot, uint32 entry)
{
    if (entry != 23682 || bot->GetMapId() != 1004)
        return false;
    Group* group = bot->GetGroup();
    return !group || sLFGMgr->GetDungeon(group->GetGUID()) != 285;
}

bool BotLifeMgr::DungeonTargetValid(Player* bot, BotLifeInfo const& t, BotLifeInstanceSpawn const& s, uint32 diffBit, Creature*& creature) const
{
    creature = nullptr;
    if (IsHorsemanOutsideHisDungeon(bot, s.entry))
        return false;
    if (t.dungeonSkip.count(s.spawnId))
        return false;
    if (OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))   // another wing of the map
        return false;
    if (!(s.spawnMask & diffBit))   // spawnMask 0 is never loaded by the core
        return false;
    creature = SpawnCreature(bot->GetMap(), s.spawnId);
    // (fish) trash that only swims is no pull target until it fights: The Underbog has 55 Underbog Frenzies in its deep water. A boss
    // that only swims is one (Old Serra'kis, Rotgrip), and so is a mob that a kill-gate asks for.
    if (!s.boss && !IsKillGateEntry(bot->GetMapId(), s.entry) && (!creature || !creature->IsInCombat()))
    {
        CreatureTemplate const* ct = sObjectMgr->GetCreatureTemplate(s.entry);
        if (creature ? IsFish(creature->GetMovementTemplate()) : ct && IsFish(ct->Movement))
            return false;
    }
    if (!creature)
        return bot->GetMap()->GetCreatureRespawnTime(s.spawnId) == 0;   // grid not loaded yet: walk there - unless it was killed and its respawn timer runs
    if (!creature->IsAlive() || creature->IsInEvadeMode())
        return false;
    if (creature->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE))
        return false;
    // a boss that waits invisible and pacified for a scripted trigger (Sunken Temple: the Avatar of Hakkar rises when the
    // Shrine of the Soulflayer, go 208321, is used) is no pull target yet: the bots attacked the hidden boss for 3 minutes (leader combat
    // stop) before the event object search clicked the shrine. Without a target the event search (TryEventGossip) takes over at once.
    // Players are not touched: this only steers the bot dungeon walker.
    // Source: boss_avatar_of_hakkar.cpp (InitializeAI: SetVisible(false) + UNIT_FLAG_PACIFIED; go_shrine_of_soulflayer -> ACTION_HAKKAR_RISE);
    // Wowhead npc=8443 (the Avatar appears when the Shrine of the Soulflayer is activated).
    if (s.boss && creature->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_PACIFIED) && !creature->IsVisible())
    {
        std::lock_guard<std::mutex> lock(s_risenBossesLock);
        s_risenBosses.insert(s.spawnId);
        return false;
    }
    // trash far above the party (mis-levelled decoration/trigger spawns, e.g. Scarlet Halls "Books" lvl 86) is never a pull target
    if (!s.boss && creature->GetLevel() > bot->GetLevel() + 10)
        return false;
    // Trash that hovers high over the ground is no pull target either, until it comes down: a path to it ends below it, and the lead
    // stood there. Gate of the Setting Sun: the Krik'thik Bombardiers, 40 yards over the ground that they shell.
    if (!s.boss && creature->CanFly() && !creature->IsInWater())
    {
        float const ground = bot->GetMap()->GetHeight(creature->GetPhaseMask(), creature->GetPositionX(), creature->GetPositionY(),
            creature->GetPositionZ(), true, 100.0f);
        if (ground > INVALID_HEIGHT && creature->GetPositionZ() - ground > 15.0f)
            return false;
    }
    // far away spawns are out of sight: only the faction / flags matter here, not visibility
    return bot->IsValidAttackTarget(creature, nullptr, nullptr, true);
}

namespace
{
    struct ClosedDoorCheck
    {
        WorldObject const* obj;
        float range;
        bool operator()(GameObject* go) const
        {
            return go->GetGoType() == GAMEOBJECT_TYPE_DOOR && go->GetGoState() == GO_STATE_READY && obj->IsWithinDist(go, range, false);
        }
    };

    // Blackrock Depths, Tomb of the Seven (instance_blackrock_depths.cpp, boss_tomb_of_seven.cpp)
    constexpr uint32 BRD_MAP = 230;
    constexpr uint32 BRD_DATA_TOMB_OF_SEVEN = 4;       // TYPE_TOMB_OF_SEVEN (blackrock_depths.h)
    constexpr uint32 BRD_NPC_DOOMREL = 9039;
    constexpr uint32 BRD_GO_TOMB_ENTER = 170576;
    constexpr uint32 BRD_GO_TOMB_EXIT = 170577;

    // the two tomb doors have no DoorData and no lock flag: shut before the seven are dead, the bots may not pass or open them
    bool IsShutTombDoor(InstanceScript* instance, GameObject const* door)
    {
        return instance && door->GetMapId() == BRD_MAP && (door->GetEntry() == BRD_GO_TOMB_ENTER || door->GetEntry() == BRD_GO_TOMB_EXIT)
            && instance->GetData(BRD_DATA_TOMB_OF_SEVEN) != DONE;
    }

    // between the two doors of the tomb, a few yards clear of both (positions and orientations of gameobjects 170576, 170577)
    bool InTombOfSeven(WorldObject const* who)
    {
        float const x = who->GetPositionX(), y = who->GetPositionY(), z = who->GetPositionZ();
        float const pastEntrance = 0.719f * (x - 1230.33f) - 0.695f * (y + 205.21f);
        float const pastExit = 0.707f * (x - 1262.85f) - 0.707f * (y + 293.80f);
        float const dx = x - 1246.6f, dy = y + 249.5f;
        return who->GetMapId() == BRD_MAP && pastEntrance > 3.0f && pastExit < -2.0f && dx * dx + dy * dy < 65.0f * 65.0f
            && z > -90.0f && z < -70.0f;
    }

    // Blackrock Depths, the Lyceum: the two doors to the Iron Hall open when both Shadowforge Braziers burn. A brazier
    // is lit with a Shadowforge Torch, which every Shadowforge Flame Keeper drops and which is used up
    constexpr uint32 BRD_DATA_LYCEUM = 5;              // TYPE_LYCEUM (blackrock_depths.h)
    constexpr uint32 BRD_GO_GOLEM_DOOR_N = 170573;
    constexpr uint32 BRD_GO_GOLEM_DOOR_S = 170574;
    constexpr uint32 BRD_GO_BRAZIER_N = 174745;
    constexpr uint32 BRD_GO_BRAZIER_S = 174744;
    constexpr uint32 BRD_NPC_FLAME_KEEPER = 9956;
    constexpr uint32 BRD_ITEM_TORCH = 11885;
    constexpr uint32 BRD_LYCEUM_LIMIT = 10 * MINUTE * IN_MILLISECONDS;   // without a torch looted or a brazier lit
    constexpr uint32 BRD_TORCH_COLLECT_TIME = MINUTE * IN_MILLISECONDS;  // for a further torch after the last one looted
    constexpr float BRD_TORCH_COLLECT_RANGE = 100.0f;                    // lead to corpse, with a torch already in the group

    bool IsShutGolemDoor(InstanceScript* instance, GameObject const* door)
    {
        return instance && door->GetMapId() == BRD_MAP && (door->GetEntry() == BRD_GO_GOLEM_DOOR_N || door->GetEntry() == BRD_GO_GOLEM_DOOR_S)
            && instance->GetData(BRD_DATA_LYCEUM) != DONE;
    }

    // the braziers are only for BrdLyceumTick: the general event object search knows nothing about the torch
    bool IsBrdBrazier(uint32 entry)
    {
        return entry == BRD_GO_BRAZIER_N || entry == BRD_GO_BRAZIER_S;
    }

    // how far from its centre a route may cross the plane of a closed door and still count as crossing it: 6 yd.
    // The two golem doors (x 1370.65 and 1389.55, y -555.85) are 19 yd apart: a route through the middle (a tank
    // went through at x 1379, 8 yd from the south door, 10 yd from the north door) was found by neither
    float DoorSpan(GameObject const* door)
    {
        return door->GetMapId() == BRD_MAP && (door->GetEntry() == BRD_GO_GOLEM_DOOR_N || door->GetEntry() == BRD_GO_GOLEM_DOOR_S) ? 12.0f : 6.0f;
    }

    // the direction through a door and half its width, from the box of its model: many doors are wide along their own
    // x axis (Mogu'shan Palace, Stratholme portcullis), others along y, and quite a few are wider than 12 yards
    struct DoorShape { float nx, ny, half; };
    DoorShape GetDoorShape(GameObject const* door)
    {
        float angle = door->GetOrientation();
        float half = DoorSpan(door);
        if (GameObjectDisplayInfoEntry const* info = sGameObjectDisplayInfoStore.LookupEntry(door->GetGOInfo()->displayId))
        {
            float const x = std::max(-info->minX, info->maxX) * door->GetObjectScale();
            float const y = std::max(-info->minY, info->maxY) * door->GetObjectScale();
            if (x > y)
                angle += float(M_PI) / 2.0f;
            half = std::max(half, std::min(std::max(x, y), 15.0f));   // some event objects have a box of a whole room
        }
        return { std::cos(angle), std::sin(angle), half };
    }

    // The Blood Furnace (blood_furnace.h, boss_broggok.cpp)
    constexpr uint32 BF_MAP = 542;
    constexpr uint32 BF_DATA_BROGGOK = 5;              // TYPE_BROGGOK_EVENT
    constexpr uint32 BF_DATA_KELIDAN = 6;              // TYPE_KELIDAN_THE_BREAKER_EVENT
    constexpr uint32 BF_DATA_MAKER_REAR_DOOR = 9;      // DATA_DOOR3
    constexpr uint32 BF_GO_EXIT_DOOR = 181766;
    constexpr uint32 BF_GO_MAKER_REAR_DOOR = 181812;
    constexpr uint32 BF_GO_BROGGOK_REAR_DOOR = 181819;
    constexpr uint32 BF_GO_LEVER = 181982;
    constexpr uint32 BF_ROUTE_LIMIT = 10 * MINUTE * IN_MILLISECONDS;

    // the part between the entrance and the two doors 181812 (y 149.8) and 181766 (y -115.5); checked against the navmesh
    bool InFrontOfMakerRearDoor(WorldObject const* who)
    {
        float const x = who->GetPositionX(), y = who->GetPositionY(), z = who->GetPositionZ();
        return who->GetMapId() == BF_MAP && y > -115.5f
            && (x < 200.0f || (z > 0.0f && y < 149.8f && (x < 340.0f || (y > -20.0f && x < 395.0f))));
    }

    // the room with the lever and the four cells, clear of the front door (y 149.7) and the rear door (y 34.2)
    bool InBroggokRoom(WorldObject const* who)
    {
        float const x = who->GetPositionX(), y = who->GetPositionY(), z = who->GetPositionZ();
        return who->GetMapId() == BF_MAP && x > 400.0f && x < 512.0f && y > 36.0f && y < 146.0f && z > 0.0f && z < 30.0f;
    }

    // how far above or below its origin a route may cross a closed door. Three doors of the Blood Furnace hang from their origin:
    // the floor is 12 to 15 yards below it
    float DoorDepth(GameObject const* door)
    {
        uint32 const entry = door->GetEntry();
        return door->GetMapId() == BF_MAP && (entry == BF_GO_EXIT_DOOR || entry == BF_GO_MAKER_REAR_DOOR || entry == BF_GO_BROGGOK_REAR_DOOR)
            ? 17.0f : 8.0f;
    }

    // the hall north of the two doors (braziers, Flame Keepers)
    bool InLyceum(WorldObject const* who)
    {
        float const x = who->GetPositionX(), y = who->GetPositionY(), z = who->GetPositionZ();
        return who->GetMapId() == BRD_MAP && x > 1280.0f && x < 1490.0f && y > -555.0f && y < -330.0f && z > -100.0f && z < -80.0f;
    }

    // a scripted button or goober that is not used yet (Defias Cannon)
    struct DoorOpenerCheck
    {
        GameObject const* door;
        float range;
        bool operator()(GameObject* go) const
        {
            return (go->GetGoType() == GAMEOBJECT_TYPE_BUTTON || go->GetGoType() == GAMEOBJECT_TYPE_GOOBER) && go->GetScriptId()
                && go->GetGoState() == GO_STATE_READY && door->IsWithinDist(go, range, false);
        }
    };

    // doors opened by a SmartAI lever that the rule below does not see: the lever has no ScriptName, is itself of
    // the door type and stands far from its door, and the door has no lock flag. Blackrock Depths: The Shadowforge Lock (161460)
    // opens door 161516, 115 yards away (smart_scripts: action 9 on spawn 71555). The lever must be used, never only set open
    struct SmartLever
    {
        uint32 door;
        uint32 lever;
    };
    SmartLever const SmartLevers[] = { { 161516, 161460 } };

    bool IsSmartLever(uint32 entry)
    {
        for (SmartLever const& s : SmartLevers)
            if (s.lever == entry)
                return true;
        return false;
    }

    // the scripted object that opens a locked door, within 30 yards of it, or its SmartAI lever (nullptr: none)
    GameObject* DoorOpener(GameObject* door)
    {
        for (SmartLever const& s : SmartLevers)
            if (s.door == door->GetEntry())
            {
                GameObject* lever = door->FindNearestGameObject(s.lever, 150.0f);
                return lever && lever->GetGoState() == GO_STATE_READY ? lever : nullptr;
            }
        if (!door->HasFlag(GAMEOBJECT_FIELD_FLAGS, GO_FLAG_LOCKED))
            return nullptr;
        std::list<GameObject*> openers;
        DoorOpenerCheck check{ door, 30.0f };
        Trinity::GameObjectListSearcher<DoorOpenerCheck> searcher(door, openers, check);
        door->VisitNearbyGridObject(30.0f, searcher);
        return openers.empty() ? nullptr : openers.front();
    }

    // Doors that the script of a dungeon opens by hand (HandleGameObject, SetGoState) when a boss is dead or an event is done. They
    // are not in its DoorData, so the instance does not tell that they are held. Shut at spawn, and a player cannot click them
    // open: they count as held until the script has opened them. Cages and other scenery of the door type are left out; the prison
    // cells of the Blood Furnace are in, the mobs behind them are targets.
    struct ScriptDoor
    {
        uint32 map;
        uint32 entry;
    };
    ScriptDoor const ScriptDoors[] =
    {
        { 48, 21117 },   // Blackfathom Deeps
        { 209, 146084 },   // Zul'Farrak
        { 229, 175185 },   // Blackrock Spire
        { 230, 170575 },   // Blackrock Depths
        { 329, 175350 },   // Stratholme: the gate trap of the Main Gate, shut for 20 s
        { 329, 175351 },
        { 329, 175354 },   // the gate trap of the Service Entrance
        { 329, 175355 },
        { 329, 175373 },
        { 329, 175374 },
        { 329, 175379 },
        { 329, 175380 },
        { 329, 175381 },
        { 329, 175405 },
        { 329, 175796 },
        { 429, 176907 },   // Dire Maul
        { 542, 181766 },   // The Blood Furnace
        { 542, 181812 },
        { 542, 181813 },
        { 542, 181814 },
        { 542, 181815 },
        { 542, 181816 },
        { 542, 181817 },
        { 542, 181818 },
        { 542, 181819 },
        { 542, 181820 },
        { 542, 181821 },
        { 542, 181823 },
        { 545, 183049 },   // The Steamvault
        { 552, 184318 },   // The Arcatraz
        { 552, 184319 },
        { 568, 186305 },   // Zul'Aman
        { 568, 186728 },
        { 574, 186691 },   // Utgarde Keep
        { 574, 186692 },
        { 574, 186693 },
        { 574, 186694 },
        { 574, 186756 },
        { 575, 192173 },   // Utgarde Pinnacle
        { 575, 192174 },
        { 585, 187770 },   // Magisters' Terrace
        { 585, 187896 },
        { 585, 187979 },
        { 595, 191788 },   // The Culling of Stratholme
        { 601, 192395 },   // Azjol-Nerub
        { 602, 191325 },   // Halls of Lightning
        { 602, 191326 },
        { 604, 192569 },   // Gundrak
        { 604, 192632 },
        { 604, 193208 },
        { 604, 193209 },
        { 619, 192236 },   // Ahn'kahet
        { 644, 202314 },   // Halls of Origination
        { 658, 201885 },   // Pit of Saron
        { 668, 197341 },   // Halls of Reflection
        { 725, 207343 },   // The Stonecore
        { 939, 210084 },   // Well of Eternity
        { 939, 210130 },
        { 939, 210234 },
        { 940, 210048 },   // Hour of Twilight
        { 959, 212908 },   // Shado-Pan Monastery
        { 959, 213194 },
        { 960, 213544 },   // Temple of the Jade Serpent
        { 960, 213548 },
        { 960, 213550 },
        { 962, 212982 },   // Gate of the Setting Sun
        { 994, 213593 },   // Mogu'shan Palace
        { 994, 214654 },
        { 1011, 212921 },   // Siege of Niuzao Temple
    };

    bool IsShutScriptDoor(GameObject const* door)
    {
        if (door->GetGoState() == GO_STATE_READY)
            for (ScriptDoor const& s : ScriptDoors)
                if (s.entry == door->GetEntry() && s.map == door->GetMapId())
                    return true;
        return false;
    }

    // Blackrock Depths: most doors are shut from the start and open by an event, a lever, a click or a key.
    constexpr uint32 BRD_DATA_RING_OF_LAW = 1;         // TYPE_RING_OF_LAW (blackrock_depths.h)
    constexpr uint32 BRD_DATA_BAR = 3;                 // TYPE_BAR
    constexpr uint32 BRD_GO_BAR_DOOR = 170571;

    // Doors with nothing behind them that a run needs: the arena gates of the summoned mobs and of the boss, the Supply Room and
    // the prison cells. They stay shut, and a target behind one is no target.
    struct DeadEndDoor
    {
        uint32 entry;
        float x, y, range;   // a point behind the door and how far the place behind it reaches from there
    };
    DeadEndDoor const DeadEndDoors[] =
    {
        { 161522, 667.0f, -168.0f, 45.0f },   // ArenaGate02, the boss of the Ring of Law
        { 161525, 621.0f, -285.0f, 90.0f },   // ArenaGate01, the mobs of the Ring of Law
        { 170561, 407.0f,  -49.0f, 30.0f },   // Supply Room Door, nothing opens it
        { 170562, 275.3f,  -81.0f, 20.0f },   // Cell Doors, Prison Cell Key: Dughal Stormwing
        { 170563, 316.3f, -225.5f, 20.0f },   // Marshal Windsor
        { 170564, 372.2f, -178.3f, 20.0f },   // Commander Gor'shak
        { 170565, 418.0f, -210.3f, 20.0f },   // Kharan Mighthammer
        { 170566, 547.0f, -294.2f, 25.0f },   // Tobias Seecher
        { 170567, 563.9f, -235.4f, 20.0f },   // Crest Killer
        { 170568, 584.9f, -148.9f, 20.0f },   // Ograbisi and Jaz
        { 170569, 624.4f, -164.6f, 20.0f },   // Shill Dinger
    };

    DeadEndDoor const* FindDeadEndDoor(GameObject const* door)
    {
        if (door->GetMapId() == BRD_MAP)
            for (DeadEndDoor const& d : DeadEndDoors)
                if (d.entry == door->GetEntry())
                    return &d;
        return nullptr;
    }

    bool IsDeadEndDoor(GameObject const* door)
    {
        return FindDeadEndDoor(door) != nullptr;
    }

    // A lead that walked in to a quest NPC (Commander Gor'shak) must get out again: from behind the door it is no obstacle.
    bool IsBehindDeadEndDoor(WorldObject const* who, GameObject const* door)
    {
        DeadEndDoor const* d = FindDeadEndDoor(door);
        float const dz = who->GetPositionZ() - door->GetPositionZ();   // the stands of the arena lie 7 yards above the gates
        if (!d || who->GetExactDist2d(d->x, d->y) > d->range || dz < -10.0f || dz > 5.0f)
            return false;
        DoorShape const shape = GetDoorShape(door);
        float const inside = shape.nx * (d->x - door->GetPositionX()) + shape.ny * (d->y - door->GetPositionY());
        float const own = shape.nx * (who->GetPositionX() - door->GetPositionX()) + shape.ny * (who->GetPositionY() - door->GetPositionY());
        return inside * own > 0.0f;
    }

    // The two arena gates on the way through (161523 in, 161524 out) are shut while the Ring of Law runs: walking off resets it.
    // Before the event the way out does not hold the lead, or it would never enter the arena and start the event.
    bool IsShutArenaGate(InstanceScript* instance, GameObject const* door)
    {
        return instance && door->GetMapId() == BRD_MAP && (door->GetEntry() == 161523 || door->GetEntry() == 161524)
            && instance->GetData(BRD_DATA_RING_OF_LAW) == IN_PROGRESS;
    }

    // The back door of the Grim Guzzler is the only way on foot to the Upper City. Private Rocknot breaks it (BrdBarTick).
    bool IsShutBarDoor(InstanceScript* instance, GameObject const* door)
    {
        return instance && door->GetMapId() == BRD_MAP && door->GetEntry() == BRD_GO_BAR_DOOR && instance->GetData(BRD_DATA_BAR) != DONE;
    }

    // Never set open for a stuck lead, but no obstacle on a route either: the arena gates (see above) and the relic coffer doors
    // of the vault with its Secret Door and Dark Coffer (Relic Coffer Key, Dark Keeper Key)
    bool IsScriptOrKeyDoor(GameObject const* door)
    {
        uint32 const entry = door->GetEntry();
        return door->GetMapId() == BRD_MAP && (entry == 161523 || entry == 161524 || (entry >= 174553 && entry <= 174566));
    }

    // Stratholme (stratholme.h)
    constexpr uint32 STRATHOLME_MAP = 329;
    constexpr uint32 STRATHOLME_DATA_BARTHILAS_RUN = 8;            // TYPE_BARTHILAS_RUN
    constexpr uint32 STRATHOLME_NPC_BARTHILAS = 10435;
    constexpr uint32 STRATHOLME_GO_SERVICE_ENTRANCE = 175368;

    // on his way from the Service Entrance to the Gauntlet he does not fight back and is taken along to its far end
    bool BarthilasRuns(Player* bot, uint32 entry)
    {
        if (entry != STRATHOLME_NPC_BARTHILAS || bot->GetMapId() != STRATHOLME_MAP)
            return false;
        InstanceScript* instance = bot->GetInstanceScript();
        return instance && instance->GetData(STRATHOLME_DATA_BARTHILAS_RUN) == IN_PROGRESS;
    }

    // a closed door that stays shut for the bots: its encounter keeps it closed, or it is locked and a scripted
    // object next to it opens it (Iron Clad Door, Deadmines: the Defias Cannon blasts it). Other locked doors are still opened
    // by OpenDoorsNear as before.
    bool DoorHeld(InstanceScript* instance, GameObject* door)
    {
        return (instance && instance->IsHeldEncounterDoor(door->GetEntry())) || IsShutTombDoor(instance, door) || IsShutGolemDoor(instance, door)
            || IsShutArenaGate(instance, door) || IsShutBarDoor(instance, door) || IsDeadEndDoor(door)
            || IsShutScriptDoor(door) || DoorOpener(door);
    }

    // a closed door that any player opens with a click: selectable, not locked by a flag, and one case of its lock
    // (Lock.dbc) is the plain open action without a skill. Service Entrance Gate of Stratholme (175368): lock 1634 = quick open,
    // no key since 4.0. A door without a lock entry is left to its script.
    bool PlayerOpensDoor(GameObject* door)
    {
        if (door->HasFlag(GAMEOBJECT_FIELD_FLAGS, GO_FLAG_IN_USE | GO_FLAG_LOCKED | GO_FLAG_INTERACT_COND | GO_FLAG_NOT_SELECTABLE))
            return false;
        LockEntry const* lock = sLockStore.LookupEntry(door->GetGOInfo()->door.lockId);
        if (!lock)
            return false;
        for (uint32 i = 0; i < MAX_LOCK_CASE; ++i)
            if (lock->Type[i] == LOCK_KEY_SKILL && !lock->Skill[i] && (lock->Index[i] == LOCKTYPE_OPEN || lock->Index[i] == LOCKTYPE_QUICK_OPEN))
                return true;
        return false;
    }
}

// closed doors near a stuck leader: the bots cannot run the encounter scripts that open them
uint32 BotLifeMgr::OpenDoorsNear(Player* bot, float range)
{
    std::list<GameObject*> doors;
    ClosedDoorCheck check{ bot, range };
    Trinity::GameObjectListSearcher<ClosedDoorCheck> searcher(bot, doors, check);
    bot->VisitNearbyGridObject(range, searcher);
    uint32 opened = 0;
    InstanceScript* instance = bot->GetInstanceScript();
    for (GameObject* door : doors)
    {
        // the exit door of a boss that is still alive stays shut (Thalnos, Scarlet Monastery), a locked door too
        // a lever set open this way does not run its script and cannot be used any more
        if (IsSmartLever(door->GetEntry()) || IsScriptOrKeyDoor(door) || DoorHeld(instance, door))
            continue;
        door->SetGoState(GO_STATE_ACTIVE);
        ++opened;
        if (_debug)
            BL_LOG_INFO("playerbots", "BotLife {}: opened door {} ({}) on map {}", bot->GetName(), door->GetName(), door->GetEntry(), bot->GetMapId());
    }
    if (opened)
        Count(BLC_DOOR_OPEN, opened);
    return opened;
}

// one more target in a row that the lead could not reach from this spot
static void CountStuck(Player const* bot, BotLifeInfo& t)
{
    bool const same = t.stuckSkips && bot->GetExactDist2d(t.stuckX, t.stuckY) < 5.0f;
    t.stuckSkips = same ? std::min<uint32>(t.stuckSkips + 1, 200) : 1;
    t.stuckX = bot->GetPositionX();
    t.stuckY = bot->GetPositionY();
}

void BotLifeMgr::SkipDungeonTarget(Player* bot, BotLifeInfo& t, char const* reason)
{
    ++t.dungeonSkipWhy[reason];
    if (!std::strcmp(reason, "unreachable"))
        CountStuck(bot, t);
    bool boss = false;
    auto spawnsIt = _instanceSpawns.find(bot->GetMapId());
    if (spawnsIt != _instanceSpawns.end())
        for (BotLifeInstanceSpawn const& s : spawnsIt->second)
            if (s.spawnId == t.dungeonTarget)
            {
                boss = s.boss;
                break;
            }
    if (boss)
        ++t.dungeonSkipWhy["boss"];
    if (_debug || boss || t.dungeonSkipWhy[reason] <= 12)   // (a boss always; the first twelve per reason)
    {
        Creature* c = SpawnCreature(bot->GetMap(), t.dungeonTarget);
        BL_LOG_INFO("playerbots", "BotLife {}: dungeon map {} skips spawn {} ({} {}) at dist {:.0f}: {}", bot->GetName(), bot->GetMapId(),
            t.dungeonTarget, c ? c->GetEntry() : 0, c ? c->GetName() : std::string("not loaded"), c ? bot->GetExactDist(c) : -1.0f, reason);
    }
    if (t.dungeonGateTarget)
        t.dungeonGateSkip.insert(t.dungeonTarget);   // the gate re-engages what the normal flow skipped
    else
    {
        t.dungeonSkip.insert(t.dungeonTarget);
        // remember which skips are only "no path" (a wipe gives them back); any other reason makes the skip permanent
        if (std::strcmp(reason, "no path") == 0)
            t.dungeonNoPathSkip.insert(t.dungeonTarget);
        else
            t.dungeonNoPathSkip.erase(t.dungeonTarget);
    }
}

bool BotLifeMgr::IsBossSpawn(uint32 mapId, uint32 spawnId) const
{
    auto const it = _instanceSpawns.find(mapId);
    if (!spawnId || it == _instanceSpawns.end())
        return false;
    return std::any_of(it->second.begin(), it->second.end(), [spawnId](BotLifeInstanceSpawn const& s) { return s.boss && s.spawnId == spawnId; });
}

// Give up the current target, unless it is a boss
void BotLifeMgr::SkipDungeonTrash(Player* bot, BotLifeInfo& t, char const* reason)
{
    if (!t.dungeonTarget)
        return;
    auto const it = _instanceSpawns.find(bot->GetMapId());
    if (it != _instanceSpawns.end())
        for (BotLifeInstanceSpawn const& s : it->second)
            if (s.boss && s.spawnId == t.dungeonTarget)
                return;
    SkipDungeonTarget(bot, t, reason);
    t.dungeonTarget = 0;
}

// Is there a way on foot from here to the entrance of the instance? A piece of navmesh without a link to the rest has a polygon under
// the unit, so only the way out tells. A path over more polygons than the search holds is incomplete too: go on from its end, and call
// it cut off only when that brings nothing. No entrance known or no navmesh: true.
bool BotLifeMgr::WalksToEntrance(Player const* who)
{
    AreaTriggerStruct const* in = sObjectMgr->GetMapEntranceTrigger(who->GetMapId());
    if (!in)
        return true;
    G3D::Vector3 from(who->GetPositionX(), who->GetPositionY(), who->GetPositionZ());
    for (uint8 hop = 0; hop < 8; ++hop)
    {
        PathGenerator path(who);
        path.CalculatePath(from.x, from.y, from.z, in->target_X, in->target_Y, in->target_Z, false);
        if (path.GetPathType() & PATHFIND_NOPATH)
            return false;
        if (!(path.GetPathType() & PATHFIND_INCOMPLETE))
            return true;
        G3D::Vector3 const end = path.GetActualEndPosition();
        // at the closest point already: no way on, or a path to which the generator added the destination itself
        if ((end - from).length() < 5.0f
            || (!(path.GetPathType() & PATHFIND_FARFROMPOLY) && path.GetPath().size() == 2 && (end - path.GetEndPosition()).length() < 1.0f))
            return false;
        from = end;
    }
    return true;   // a long way, but it goes on
}

static bool OffNavMesh(Player const* bot);

// Does the navmesh lead from one point to the other, or to within `reach` yards of it? Goes on from the end of a partial path, as above.
// For a point where the lead stood, `reach` has to be small: the edge of a pool is within 12 yards of the shore above it.
static constexpr float SHORE_REACH = 2.0f;
static bool WayOnFoot(Player const* who, G3D::Vector3 from, G3D::Vector3 const& to, float reach = 12.0f)
{
    for (uint8 hop = 0; hop < 8; ++hop)
    {
        PathGenerator path(who);
        path.CalculatePath(from.x, from.y, from.z, to.x, to.y, to.z, false);
        if (path.GetPathType() & (PATHFIND_NOPATH | PATHFIND_NOT_USING_PATH))
            return false;
        if (!(path.GetPathType() & PATHFIND_INCOMPLETE))
            return true;
        // a path within one polygon to which the generator added the destination itself: this is the closest point
        G3D::Vector3 const end = path.GetActualEndPosition();
        if (!(path.GetPathType() & PATHFIND_FARFROMPOLY) && path.GetPath().size() == 2 && (end - path.GetEndPosition()).length() < 1.0f)
            return (from - to).length() < reach;
        if ((end - from).length() < 5.0f)
            return (end - to).length() < reach;
        from = end;
    }
    return false;
}

// The bottom of a pool is a piece of navmesh of its own, without a link to the shore (Blackfathom Deeps has three, and an island): a
// player swims up, the navmesh knows no way. A fight takes the lead down there, and then no target outside the pool has a path: it stood
// still for a minute per target, until the run ended. So remember where the lead last stood with a way to the rest of the dungeon, and
// bring it back there when it cannot take a first step towards its destination while there is a way from that point. The bots of the group
// that have no way out either come along. Where that point has no way to the destination either, the target is given up at once.
bool BotLifeMgr::LeadBackToShore(Player* bot, BotLifeInfo& t, uint32 now)
{
    static constexpr uint8 SHORE_RETURNS = 12;
    if (!bot->IsAlive() || bot->IsInCombat() || bot->IsBeingTeleported() || bot->GetTransport() || bot->GetVehicle() || bot->IsFalling())
        return false;
    G3D::Vector3 const here(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    G3D::Vector3 const shore(t.shoreX, t.shoreY, t.shoreZ);
    bool const known = t.shoreInstance && t.shoreInstance == bot->GetInstanceId();
    bool const noWay = t.hasDest && t.destMap == bot->GetMapId() && t.noWaySince && now - t.noWayAt < 5000;
    if (!noWay)
    {
        if (now >= t.shoreCheckAt && (!known || (here - shore).length() > 10.0f))
        {
            t.shoreCheckAt = now + 5000;
            // never a point under water: the bottom of a pool can reach itself on foot and nothing else
            if (!OffNavMesh(bot) && !bot->IsUnderWater() && ((known && WayOnFoot(bot, here, shore, SHORE_REACH)) || WalksToEntrance(bot)))
            {
                t.shoreInstance = bot->GetInstanceId();
                t.shoreX = here.x;
                t.shoreY = here.y;
                t.shoreZ = here.z;
            }
        }
        return false;
    }
    if (!known || now - t.noWaySince < 3000 || t.shoreReturns >= SHORE_RETURNS)
        return false;
    // a boss is not given up here, the lead sets the party down at him; that needs the clock of noWaySince
    bool const boss = IsBossSpawn(bot->GetMapId(), t.dungeonTarget);
    if (boss && now - t.noWaySince >= 10000)
        return false;
    if (WayOnFoot(bot, here, shore, SHORE_REACH))
    {
        // not cut off: the target is, and the lead stands at the closest point to it. It would stand there for another 40 seconds
        if (now - t.noWaySince < 10000)
            return false;
        t.noWaySince = 0;
        SkipDungeonTrash(bot, t, "unreachable");
        if (!t.dungeonTarget)
            t.hasDest = false;
        return false;
    }
    Group* group = bot->GetGroup();
    if (group)
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member->IsInWorld() && member->FindMap() == bot->FindMap() && member->IsInCombat())
                    return false;
    if (!WayOnFoot(bot, shore, G3D::Vector3(t.destX, t.destY, t.destZ)))
    {
        if (boss)
            return false;
        t.noWaySince = 0;
        SkipDungeonTrash(bot, t, "no path");
        if (!t.dungeonTarget)
            t.hasDest = false;
        return false;
    }
    t.noWaySince = 0;
    ++t.shoreReturns;
    BL_LOG_INFO("playerbots", "BotLife {}: map {} lead has no way on foot from {:.0f} {:.0f} {:.0f} to {:.0f} {:.0f} {:.0f}, brought back to {:.0f} {:.0f} {:.0f}",
        bot->GetName(), bot->GetMapId(), here.x, here.y, here.z, t.destX, t.destY, t.destZ, shore.x, shore.y, shore.z);
    // brought back on the way to the same trash before: the way there leads down again, another target
    if (t.dungeonTarget && t.dungeonTarget == t.shoreTarget)
        SkipDungeonTrash(bot, t, "cut off");
    t.shoreTarget = t.dungeonTarget;
    if (group)
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member != bot && member->GetSession() && member->GetSession()->IsBot() && member->IsInWorld() && member->IsAlive()
                    && member->FindMap() == bot->FindMap() && !member->IsBeingTeleported()
                    && !WayOnFoot(member, G3D::Vector3(member->GetPositionX(), member->GetPositionY(), member->GetPositionZ()), shore, SHORE_REACH))
                    QueueTeleport(member, bot->GetMapId(), shore.x, shore.y, shore.z + 0.5f, member->GetOrientation());
    t.hasDest = false;
    t.path.clear();
    t.pathIdx = 0;
    t.lastProgressCheck = 0;
    t.dungeonEngageSince = 0;
    bot->StopMoving();
    QueueTeleport(bot, bot->GetMapId(), shore.x, shore.y, shore.z + 0.5f, bot->GetOrientation());
    Count(BLC_UNSTUCK);
    return true;
}

BotLifeInstanceSpawn const* BotLifeMgr::PickKillGate(Player* bot, BotLifeInfo const& t, Map* map, std::vector<BotLifeInstanceSpawn> const& spawns, uint32 now, Creature*& creature)
{
    // per bot: the timestamp was shared by every bot on the thread
    thread_local std::unordered_map<ObjectGuid::LowType, uint32> s_killGateLog;
    uint32& t_lastKillGateLog = s_killGateLog[bot->GetGUID().GetCounter()];
    auto git = s_killGates.find(map->GetId());
    if (git == s_killGates.end())
        return nullptr;
    BotLifeKillGate const& gate = git->second;

    // the gate mobs are still shut in by the encounters before them
    if (!gate.doneFirst.empty())
    {
        InstanceScript* script = bot->GetInstanceScript();
        if (!script)
            return nullptr;
        for (uint32 bossId : gate.doneFirst)
            if (script->GetBossState(bossId) != DONE)
                return nullptr;
    }

    // is the sealed boss already open (attackable) or dead? then the gate is passed and the normal flow takes over
    bool bossFound = false;
    for (BotLifeInstanceSpawn const& s : spawns)
    {
        if (s.entry != gate.bossEntry)
            continue;
        if (Creature* boss = SpawnCreature(map, s.spawnId))
        {
            bossFound = true;
            if (!boss->IsAlive())
                return nullptr;                 // boss already killed
            if (!boss->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE))
            {
                if (now - t_lastKillGateLog > 30000 || _debug)
                {
                    t_lastKillGateLog = now;
                    BL_LOG_INFO("playerbots", "BotLife {}: kill-gate map {} boss {} is OPEN (attackable) - normal flow should engage it",
                        bot->GetName(), map->GetId(), gate.bossEntry);
                }
                return nullptr;                 // boss is open: let the normal target selection engage it
            }
        }
    }

    // the gate mobs have their own list (the neutral ones are in no other)
    auto gateSpawns = _gateSpawns.find(map->GetId());
    if (gateSpawns == _gateSpawns.end())
        return nullptr;
    uint32 diffBit = 1u << uint32(map->GetDifficulty());
    BotLifeInstanceSpawn const* best = nullptr;
    Creature* bestCreature = nullptr;
    float bestDist = 0.0f;
    uint32 alive = 0;
    for (BotLifeInstanceSpawn const& s : gateSpawns->second)
    {
        if (!gate.gateEntries.count(s.entry) || t.dungeonGateSkip.count(s.spawnId))
            continue;
        if (!(s.spawnMask & diffBit))   // spawnMask 0 is never loaded by the core
            continue;
        Creature* c = SpawnCreature(map, s.spawnId);
        if (!c)
            continue;                           // grid not loaded here; a nearer one will do
        if (!c->IsAlive())
            continue;
        if (c->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE))
            continue;                           // ignore evade and dungeonSkip on purpose: we re-engage gate mobs
        ++alive;
        float d = bot->GetExactDist(c);
        if (!best || d < bestDist)
        {
            best = &s;
            bestCreature = c;
            bestDist = d;
        }
    }
    if (!best)
    {
        if (now - t_lastKillGateLog > 30000 || _debug)
        {
            t_lastKillGateLog = now;
            BL_LOG_INFO("playerbots", "BotLife {}: kill-gate map {} returns none: bossFound={} (no living gate mob in range) - falling through to done",
                bot->GetName(), map->GetId(), bossFound);
        }
        return nullptr;                         // no gate mobs left but boss still sealed -> genuinely stuck
    }

    if (now - t_lastKillGateLog > 30000 || _debug)
    {
        t_lastKillGateLog = now;
        BL_LOG_INFO("playerbots", "BotLife {}: kill-gate map {} boss {} still sealed, {} gate mobs alive, engaging {}",
            bot->GetName(), map->GetId(), gate.bossEntry, alive, bestCreature->GetName());
    }
    creature = bestCreature;
    return best;
}

// an attacker a bot can fight: alive, attackable, no trigger (Summon Enabler Stalker and the
// like are listed as attackers but never die by a player's hand)
// Blackrock Depths: the navmesh of map 230 has walkable floor polys under the lava lake, so a path to a Fireguard Destroyer
// on a rock island (or a partial path towards Ambassador Flamelash) runs over the lake floor and counts as a normal path; the
// groups walked into the lava (hundreds of deaths a day). A path is sampled every 3 yards: one point in contact with
// magma or slime makes it unusable (a boss then takes the hop, other targets are skipped as no path).
bool PathThroughHarmfulLiquid(Player const* bot, PathGenerator const& path)
{
    Movement::PointsArray const& pts = path.GetPath();
    Map* map = bot->GetMap();
    float const h = bot->GetCollisionHeight();
    auto harmful = [&](float x, float y, float z)
    {
        return (map->GetLiquidStatus(bot->GetPhaseMask(), x, y, z, MAP_LIQUID_TYPE_MAGMA | MAP_LIQUID_TYPE_SLIME, nullptr, h)
            & MAP_LIQUID_STATUS_IN_CONTACT) != 0;
    };
    for (size_t i = 1; i < pts.size(); ++i)
    {
        G3D::Vector3 const& a = pts[i - 1];
        G3D::Vector3 const& b = pts[i];
        float const len = (b - a).length();
        int const steps = std::max(1, int(len / 3.0f));
        for (int k = 1; k <= steps; ++k)
        {
            G3D::Vector3 const q = a + (b - a) * (float(k) / steps);
            if (harmful(q.x, q.y, q.z))
                return true;
        }
    }
    return false;
}

// the way leads over shelled ground
static bool PathOverShelledGround(Player const* bot, PathGenerator const& path)
{
    Movement::PointsArray const& points = path.GetPath();
    for (size_t i = 1; i < points.size(); ++i)
    {
        G3D::Vector3 const step = points[i] - points[i - 1];
        uint32 const parts = uint32(step.length() / 5.0f) + 1;
        for (uint32 k = 0; k <= parts; ++k)
        {
            G3D::Vector3 const p = points[i - 1] + step * (float(k) / float(parts));
            if (BotLifeShelledGround(bot->GetMapId(), p.x, p.y, p.z))
                return true;
        }
    }
    return false;
}

// A path for the lead of a dungeon group. The smoothing of the path generator can step to and fro over one edge until its 200 points are used
// up; the core then reports "no path" although the way was found. Blackrock Depths, at 1128 -191 -65: every target further on failed that
// way and the lead stood there until the run ended. The corners of the same way are right, so they are taken instead. True: these are corners.
bool CalculateDungeonPath(PathGenerator& path, float x, float y, float z)
{
    path.CalculatePath(x, y, z, false);
    if (path.GetPathType() != PathType(PATHFIND_SHORTCUT | PATHFIND_NOPATH))
        return false;
    path.SetUseStraightPath(true);
    path.CalculatePath(x, y, z, false);
    path.SetUseStraightPath(false);
    // two points: the bot stands at the closest spot already, there is no way to walk
    if (!(path.GetPathType() & PATHFIND_NOPATH) && path.GetPath().size() > 2)
        return true;
    path.CalculatePath(x, y, z, false);
    return false;
}

// Where the walkable part of a partial path ends. The generator closes a path within one polygon with the destination itself, and it does
// the same when the destination lies straight above or below the last polygon: that last point is a jump of 40 yards through a wall or a
// floor, and the path read as one that arrives. The steps before it are 4 yards long.
static G3D::Vector3 PartialPathEnd(PathGenerator const& path)
{
    G3D::Vector3 const end = path.GetActualEndPosition();
    Movement::PointsArray const& points = path.GetPath();
    if (!(path.GetPathType() & PATHFIND_INCOMPLETE) || points.size() < 2)
        return end;
    G3D::Vector3 const& before = points[points.size() - 2];
    G3D::Vector3 const last = end - before;
    if (last.x * last.x + last.y * last.y > 6.0f * 6.0f || std::fabs(last.z) > 5.0f)
        return before;
    return end;
}

// Does a search from the end of a partial path go on towards x/y/z? A path over more polygons than one search holds is partial as well, and
// goes on from its end. When it does not, the target is on another floor and the end is only the spot straight above or below it.
// Blackrock Depths - Upper City: from the terrace of Ambassador Flamelash the way to the craftsmen's hall 10 yards below is 1,900 yards
// long. The leader walked to the ledge, the party got down there in the fight, and from the hall every other target read "no path".
static bool PartialPathGoesOn(Player* bot, G3D::Vector3 const& end, float x, float y, float z)
{
    PathGenerator on(bot);
    on.CalculatePath(end.x, end.y, end.z, x, y, z, false);
    if (on.GetPathType() & PATHFIND_NOPATH)
        return false;
    if (!(on.GetPathType() & PATHFIND_INCOMPLETE))
        return true;
    G3D::Vector3 const target(x, y, z);
    return (PartialPathEnd(on) - target).length() < (end - target).length() - 5.0f;
}

static bool IsFightableAttacker(Unit const* u)
{
    if (!u || !u->IsAlive() || u->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) || u->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || u->HasUnitFlag(UNIT_FLAG_IMMUNE_TO_PC))
        return false;
    if (Creature const* c = u->ToCreature())
        if (c->GetCreatureTemplate()->flags_extra & CREATURE_FLAG_EXTRA_TRIGGER)
            return false;
    return true;
}
static bool HasFightableAttacker(Player const* member)
{
    for (Unit* a : member->getAttackers())
        if (IsFightableAttacker(a))
            return true;
    return false;
}

// Every attacker of the party is more than 100 yards from the member that it attacks: a fight that nobody can have. Dire Maul: an imp that
// was left behind on another floor, 314 yards away, held its group in combat for three minutes.
static bool OnlyFarAttackers(Player const* bot)
{
    bool any = false;
    if (Group const* group = bot->GetGroup())
        for (GroupReference const* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member->IsInWorld() && member->IsAlive() && member->FindMap() == bot->FindMap())
                    for (Unit* a : member->getAttackers())
                    {
                        if (member->GetExactDist(a) <= 100.0f)
                            return false;
                        any = true;
                    }
    return any;
}

// Why nobody hits the attackers of a stuck fight: per member its target, and the sight and the way to the nearest attacker of the party
static void LogStuckFight(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;
    std::vector<Player*> members;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        if (Player* member = ref->GetSource())
            if (member->IsInWorld() && member->FindMap() == bot->FindMap())
                members.push_back(member);
    for (Player* member : members)
    {
        Unit* nearest = nullptr;
        for (Player* other : members)
            for (Unit* a : other->getAttackers())
                if (a->IsAlive() && (!nearest || member->GetExactDist(a) < member->GetExactDist(nearest)))
                    nearest = a;
        if (!nearest)
            return;
        PathGenerator path(member);
        path.CalculatePath(nearest->GetPositionX(), nearest->GetPositionY(), nearest->GetPositionZ(), false);
        BL_LOG_INFO("playerbots", "BotLife: stuck fight member {} at {:.1f} {:.1f} {:.1f}: alive {}, combat {}, victim {}, moving {}, motion {}, nearest attacker {} {:.1f} yd, los {}, valid target {}, path type {:#x}",
            member->GetName(), member->GetPositionX(), member->GetPositionY(), member->GetPositionZ(), member->IsAlive() ? 1 : 0,
            member->IsInCombat() ? 1 : 0, member->GetVictim() ? member->GetVictim()->GetName() : std::string("-"), member->isMoving() ? 1 : 0,
            uint32(member->GetMotionMaster()->GetCurrentMovementGeneratorType()), nearest->GetEntry(), member->GetExactDist(nearest),
            member->IsWithinLOSInMap(nearest) ? 1 : 0, member->IsValidAttackTarget(nearest) ? 1 : 0, uint32(path.GetPathType()));
    }
}

// an attacker the bot can fight and also sees (not hidden by the instance, not stealthed for it)
static bool HasVisibleFightableAttacker(Player const* bot)
{
    for (Unit* a : bot->getAttackers())
        if (IsFightableAttacker(a) && a->IsVisible() && bot->CanSeeOrDetect(a))
            return true;
    return false;
}
static bool EncounterInProgress(Player const* bot)
{
    if (InstanceMap* im = bot->GetMap()->ToInstanceMap())
        if (InstanceScript* script = im->GetInstanceScript())
            return script->IsEncounterInProgress();
    return false;
}

bool BotLifeMgr::EngineRunsBossFight(PlayerbotAI* botAI) const
{
    if (!EncounterInProgress(botAI->GetBot()))
        return false;
    // the names of its dungeon strategies (PlayerbotAI::ApplyInstanceStrategies), one per map
    for (std::string const& name : botAI->GetStrategies(BOT_STATE_COMBAT))
        for (char const* prefix : { "mop-", "cata-", "wotlk-", "tbc-" })
            if (!name.compare(0, strlen(prefix), prefix))
                return true;
    return false;
}

// a member of the bot's party within 40 yards on its map is attacked
// a path that runs through a closed door (dynamic object, e.g. the Foundry Door of Foe Reaper 5000): the spline movement of
// a bot has no collision, so it would walk through. Segments are tested at chest height against dynamic objects only.
// the first held door the path runs through: a segment that crosses the door plane next to the door, or a chest
// height ray that hits the door model (the ray alone missed the Foundry Door on the way down from the balcony)
// anyDoor - every closed door of the door type counts, not only a held one (a real player behind a gate
// that autocloses); then the instance script is not needed
// clickOnly (with anyDoor) - only the doors a player opens with a click, and that no encounter holds
// skipStartOpen - leave out the doors the client shows open in this state (template startOpen)
// openerOnly - only the doors a known opener can still open (SmartAI lever, scripted object of a locked door)
static GameObject* ClosedDoorOnPath(Player* bot, PathGenerator const& path, bool anyDoor = false, bool clickOnly = false,
    bool skipStartOpen = false, bool openerOnly = false)
{
    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance && !anyDoor)
        return nullptr;
    std::list<GameObject*> doors;
    ClosedDoorCheck check{ bot, 250.0f };
    Trinity::GameObjectListSearcher<ClosedDoorCheck> searcher(bot, doors, check);
    bot->VisitNearbyGridObject(250.0f, searcher);
    if (!anyDoor)
        doors.remove_if([instance](GameObject* door) { return !DoorHeld(instance, door); });
    else if (clickOnly)
        doors.remove_if([instance](GameObject* door) { return DoorHeld(instance, door) || !PlayerOpensDoor(door); });
    // a lever is no obstacle, and must not be set open as a click door
    doors.remove_if([skipStartOpen](GameObject* door)
        { return IsSmartLever(door->GetEntry()) || (skipStartOpen && door->GetGOInfo()->door.startOpen); });
    doors.remove_if([bot](GameObject* door) { return IsBehindDeadEndDoor(bot, door); });
    if (openerOnly)
        doors.remove_if([instance](GameObject* door) { return !DoorOpener(door) && !IsShutGolemDoor(instance, door); });
    if (doors.empty())
        return nullptr;
    Map* map = bot->GetMap();
    G3D::Vector3 const* prev = nullptr;
    for (G3D::Vector3 const& p : path.GetPath())
    {
        if (prev)
        {
            for (GameObject* door : doors)
            {
                DoorShape const shape = GetDoorShape(door);
                float const reach = shape.half;
                float const nx = shape.nx, ny = shape.ny;
                float const s0 = nx * (prev->x - door->GetPositionX()) + ny * (prev->y - door->GetPositionY());
                float const s1 = nx * (p.x - door->GetPositionX()) + ny * (p.y - door->GetPositionY());
                if (s0 * s1 > 0.0f || s0 == s1)
                    continue;
                float const f = s0 / (s0 - s1);
                float const cx = prev->x + (p.x - prev->x) * f, cy = prev->y + (p.y - prev->y) * f, cz = prev->z + (p.z - prev->z) * f;
                if (door->GetExactDist2d(cx, cy) < reach && std::fabs(cz - door->GetPositionZ()) < DoorDepth(door))
                    return door;
            }
            float rx, ry, rz;
            if (map->getObjectHitPos(1, prev->x, prev->y, prev->z + 1.5f, p.x, p.y, p.z + 1.5f, rx, ry, rz, 0.0f))
                for (GameObject* door : doors)
                    if (door->GetExactDist(rx, ry, rz) < GetDoorShape(door).half + 2.0f)
                        return door;
        }
        prev = &p;
    }
    return nullptr;
}

// The server does not collide with door objects and the mmap ignores them, so the lead walks through a closed door
// without opening it; the client of a real player in the group does collide and he is left behind it (Stratholme -
// Service Entrance: the lead went through the closed Service Entrance Gate to Magistrate Barthilas and held 25 yd past it for
// the player who stood at the gate, 15 minutes at a time). With a real player in the group in this map the lead opens the doors
// on its route that a player opens with a click, as a player in front would; the door stays open (the autoclose of 3 s would shut
// it again before the player, who follows up to 25 yd behind, is through). Other closed doors are handled as before.
// in Blackrock Depths a lead without a real player opens them too: a click is how the Shadowforge Gates, the East
// Garrison Door and the Lyceum open. The Service Entrance Gate of Stratholme as well, and its script hears the click: Magistrate
// Barthilas runs off and waits at the far end of the Gauntlet, where his place in the boss order (after Maleki the Pallid) is.
static bool OpenPlayerDoorOnPath(Player* bot, PathGenerator const& path)
{
    Group* group = bot->GetGroup();
    if (!group || !bot->GetMap()->IsDungeon())
        return false;
    bool realPlayer = false;
    for (GroupReference* ref = group->GetFirstMember(); ref && !realPlayer; ref = ref->next())
        if (Player* member = ref->GetSource())
            realPlayer = member != bot && member->GetSession() && !member->GetSession()->IsBot() && member->IsInWorld()
                && member->FindMap() == bot->GetMap();
    if (!realPlayer && bot->GetMapId() != BRD_MAP && bot->GetMapId() != STRATHOLME_MAP)
        return false;
    GameObject* door = ClosedDoorOnPath(bot, path, true, true);
    if (!door)
        return false;
    if (door->GetEntry() == STRATHOLME_GO_SERVICE_ENTRANCE)
        door->AI()->OnGossipHello(bot, true);
    door->SetGoState(GO_STATE_ACTIVE);
    BL_LOG_INFO("playerbots", "BotLife {}: map {} opened {} ({}, spawn {}) on its route, door {:.0f} yd away",
        bot->GetName(), bot->GetMapId(), door->GetName(), door->GetEntry(), door->GetDBTableGUIDLow(), bot->GetExactDist(door));
    return true;
}

// a closed door with a known opener between the lead and a real player on this path: the distance is not
// walkable for the player and the lead must not walk back through it. A door a player opens with a click is opened first.
// Other closed door objects (decoration, event doors) do not hold the lead
bool BotLifeMgr::ClosedDoorBetween(Player* bot, PathGenerator const& path)
{
    OpenPlayerDoorOnPath(bot, path);
    return ClosedDoorOnPath(bot, path, true, false, true, true) != nullptr;
}

// a real player of a dungeon finder group is cut off from the lead:
// no walkable path to it (mmap), more than 40 yd of path, or a closed door in between (Stratholme gates: autoclose after 3 s). Plain
// distance is not enough: after the dungeon finder teleport the player and the group stand in the same room behind a shut gate.
// Cached for 2 s per player (a path per tick is too much); logs when the state changes.
static bool LfgPlayerCutOff(Player* bot, Player* member, BotLifeInfo& t, uint32 now)
{
    if (t.lfgCutGuid == member->GetGUID() && t.lfgCutAt && now - t.lfgCutAt < 2000)
        return t.lfgCut;
    bool cut = false;
    char const* why = "";
    PathGenerator path(member);
    path.CalculatePath(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), false);
    if (path.GetPathType() & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE))
    {
        cut = true;
        why = "no walkable path";
    }
    else
    {
        float len = 0.0f;
        G3D::Vector3 const* prev = nullptr;
        for (G3D::Vector3 const& p : path.GetPath())
        {
            if (prev)
                len += (p - *prev).length();
            prev = &p;
        }
        if (len > 25.0f)
        {
            cut = true;
            why = "more than 25 yd of path";
        }
        else if (ClosedDoorOnPath(member, path, true))
        {
            cut = true;
            why = "a closed door in between";
        }
    }
    if (t.lfgCutGuid != member->GetGUID() || t.lfgCut != cut)
        BL_LOG_INFO("playerbots", "BotLife {}: arrival wait: the real player {} is {} ({})", bot->GetName(), member->GetName(),
            cut ? "cut off from the lead" : "on the same path as the lead", cut ? why : "path <= 25 yd, no closed door");
    t.lfgCutGuid = member->GetGUID();
    t.lfgCutAt = now;
    t.lfgCut = cut;
    return cut;
}

static bool GossipReached(Player* bot, WorldObject* target);

// a locked door is opened the way a player opens it: walk to the scripted object next to it and use it (Defias Cannon)
static bool UseDoorOpener(Player* bot, BotLifeInfo& t, GameObject* door, uint32 now)
{
    GameObject* opener = door ? DoorOpener(door) : nullptr;
    if (!opener)
        return false;
    // the key of TryEventGossip: an opener that was used, or given up on after 60 s of walking, is not tried again (the door
    // then counts as held for the 5 minutes of the wait)
    uint32 const key = uint32(opener->GetDBTableGUIDLow()) | 0x80000000u;
    if (t.gossipUsed.count(key))
        return false;
    if (!GossipReached(bot, opener))
    {
        if (sBotLife->GossipApproachTimedOut(bot, t, key, opener->GetName(), now, 60000))
            return false;
        if (!bot->isMoving() || now - t.lastMoveOrder > 2000)
        {
            bot->GetMotionMaster()->MovePoint(0, opener->GetPositionX(), opener->GetPositionY(), opener->GetPositionZ(), true);
            t.lastMoveOrder = now;
        }
        return true;
    }
    bot->StopMoving();
    t.gossipUsed.insert(key);
    t.gossipApproachKey = 0;
    opener->Use(bot);
    BL_LOG_INFO("playerbots", "BotLife {}: used {} ({}) to open {} ({}) in map {}", bot->GetName(), opener->GetName(), opener->GetEntry(),
        door->GetName(), door->GetEntry(), bot->GetMapId());
    return true;
}

// a closed smart lever door (BRD 161516) between the lead and the real player: the lead went through it (bots have
// no collision), the player cannot. It goes to the lever and uses it at once instead of holding for 15 minutes. The door is
// remembered, because on the way to the lever the path to the player no longer crosses it
bool BotLifeMgr::WalkBackToLever(Player* bot, BotLifeInfo& t, Player* realPlayer, uint32 now)
{
    if (t.leverBackInstance != bot->GetInstanceId())
        t.leverBackDoor = 0;
    if (!t.leverBackDoor)
    {
        if (!realPlayer || (t.leverBackCheckAt && now - t.leverBackCheckAt < 1500))
            return false;
        t.leverBackCheckAt = now;
        PathGenerator path(bot);
        path.CalculatePath(realPlayer->GetPositionX(), realPlayer->GetPositionY(), realPlayer->GetPositionZ(), false);
        if (path.GetPathType() & PATHFIND_NOPATH)
            return false;
        GameObject* between = ClosedDoorOnPath(bot, path, true, false, true, true);
        if (!between)
            return false;
        GameObject* lever = nullptr;
        for (SmartLever const& s : SmartLevers)
            if (s.door == between->GetEntry())
                lever = DoorOpener(between);
        // a lever that was used or given up on (UseDoorOpener) is left alone: the normal wait holds again
        if (!lever || t.gossipUsed.count(uint32(lever->GetDBTableGUIDLow()) | 0x80000000u))
            return false;
        t.leverBackDoor = between->GetEntry();
        t.leverBackInstance = bot->GetInstanceId();
        BL_LOG_INFO("playerbots", "BotLife {}: the real player {} is behind the closed door {} ({}), walks back to its lever",
            bot->GetName(), realPlayer->GetName(), between->GetName(), t.leverBackDoor);
    }
    GameObject* door = bot->FindNearestGameObject(t.leverBackDoor, 250.0f);
    if (!door || door->GetGoState() != GO_STATE_READY || !UseDoorOpener(bot, t, door, now))
    {
        t.leverBackDoor = 0;
        t.realPathAt = 0;   // the door state changed: measure the path to the player again
        return false;
    }
    return true;
}

namespace
{
    // an open door within range
    struct OpenDoorCheck
    {
        WorldObject const* obj;
        float range;
        bool operator()(GameObject* go) const
        {
            return go->GetGoType() == GAMEOBJECT_TYPE_DOOR && go->GetGoState() == GO_STATE_ACTIVE && obj->IsWithinDist(go, range, false);
        }
    };

    float PathLength(PathGenerator const& path)
    {
        float len = 0.0f;
        G3D::Vector3 const* prev = nullptr;
        for (G3D::Vector3 const& p : path.GetPath())
        {
            if (prev)
                len += (p - *prev).length();
            prev = &p;
        }
        return len;
    }
}

// the mmap path ignores doors, so the shortest path can run through a held door while a player simply walks
// another way (Temple of the Jade Serpent: from the pool of Wise Mari the path to Lorewalker Stonestep runs south through the
// courtyard and the door of Liu Flameheart; a player walks back north through the crossroads into the Scrollkeeper's
// Sanctum). An open door within 200 yards becomes a waypoint when neither the path to it nor the path from it to x/y/z runs
// through a held door; of the six nearest open doors the one with the shortest pair of paths is taken. A waypoint that was
// reached, or walked to for 60 seconds, is not taken again for this destination; with none left the leader waits as before.
// A search that found nothing is repeated after 30 seconds. True while the leader walks to the waypoint.
static bool WalkAroundHeldDoor(Player* bot, BotLifeInfo& t, GameObject* heldDoor, float x, float y, float z, uint32 now)
{
    uint32 const instanceId = bot->GetInstanceId();
    if (t.doorDetourInstance != instanceId || std::fabs(t.doorDetourTX - x) > 5.0f || std::fabs(t.doorDetourTY - y) > 5.0f)
    {
        t.doorDetourInstance = instanceId;
        t.doorDetourTX = x;
        t.doorDetourTY = y;
        t.doorDetourSpawn = 0;
        t.doorDetourSearchAt = 0;
        t.doorDetourTried.clear();
    }
    if (t.doorDetourSpawn)
    {
        bool const reached = bot->GetExactDist(t.doorDetourX, t.doorDetourY, t.doorDetourZ) < 4.0f;
        if (!reached && now - t.doorDetourSince < 60000)
        {
            if (!bot->isMoving() || now - t.lastMoveOrder > 2000)
            {
                bot->GetMotionMaster()->MovePoint(0, t.doorDetourX, t.doorDetourY, t.doorDetourZ, true);
                t.lastMoveOrder = now;
            }
            t.hasDest = false;
            return true;
        }
        BL_LOG_INFO("playerbots", "BotLife {}: map {} detour by door spawn {} {}, the route to {:.0f} {:.0f} {:.0f} still runs through door {} (spawn {})",
            bot->GetName(), bot->GetMapId(), t.doorDetourSpawn, reached ? "reached" : "not reached in 60 s", x, y, z, heldDoor->GetEntry(),
            heldDoor->GetDBTableGUIDLow());
        t.doorDetourTried.insert(t.doorDetourSpawn);
        t.doorDetourSpawn = 0;
        t.doorDetourSearchAt = 0;
    }
    if (t.doorDetourSearchAt && now - t.doorDetourSearchAt < 30000)
        return false;
    t.doorDetourSearchAt = now;

    std::list<GameObject*> open;
    OpenDoorCheck check{ bot, 200.0f };
    Trinity::GameObjectListSearcher<OpenDoorCheck> searcher(bot, open, check);
    bot->VisitNearbyGridObject(200.0f, searcher);
    std::vector<std::pair<float, GameObject*>> candidates;
    for (GameObject* go : open)
    {
        uint32 const spawn = uint32(go->GetDBTableGUIDLow());
        if (go != heldDoor && spawn && !t.doorDetourTried.count(spawn) && bot->GetExactDist(go) > 8.0f)
            candidates.emplace_back(bot->GetExactDist(go) + go->GetExactDist(x, y, z), go);
    }
    std::sort(candidates.begin(), candidates.end(), [](auto const& a, auto const& b) { return a.first < b.first; });
    if (candidates.size() > 6)
        candidates.resize(6);
    GameObject* best = nullptr;
    float bestLen = 0.0f;
    for (auto const& candidate : candidates)
    {
        GameObject* via = candidate.second;
        PathGenerator to(bot);
        to.CalculatePath(via->GetPositionX(), via->GetPositionY(), via->GetPositionZ(), false);
        if ((to.GetPathType() & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE)) || ClosedDoorOnPath(bot, to))
            continue;
        PathGenerator from(via);
        from.CalculatePath(x, y, z, false);
        if ((from.GetPathType() & PATHFIND_NOPATH) || ClosedDoorOnPath(bot, from))
            continue;
        float const len = PathLength(to) + PathLength(from);
        if (!best || len < bestLen)
        {
            best = via;
            bestLen = len;
        }
    }
    if (!best)
        return false;
    t.doorDetourSpawn = uint32(best->GetDBTableGUIDLow());
    t.doorDetourX = best->GetPositionX();
    t.doorDetourY = best->GetPositionY();
    t.doorDetourZ = best->GetPositionZ();
    t.doorDetourSince = now;
    BL_LOG_INFO("playerbots", "BotLife {}: map {} walks around door {} (spawn {}) by the open door {} ({}, spawn {}): {:.0f} yd of path to {:.0f} {:.0f} {:.0f}",
        bot->GetName(), bot->GetMapId(), heldDoor->GetEntry(), heldDoor->GetDBTableGUIDLow(), best->GetName(), best->GetEntry(),
        t.doorDetourSpawn, bestLen, x, y, z);
    bot->GetMotionMaster()->MovePoint(0, t.doorDetourX, t.doorDetourY, t.doorDetourZ, true);
    t.lastMoveOrder = now;
    t.hasDest = false;
    return true;
}

// A player who is not a bot is in the group of this bot.
static bool GroupHasPlayer(Player* bot)
{
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member->GetSession() && !member->GetSession()->IsBot())
                    return true;
    return false;
}

// the leader does not walk to x/y/z through a held door: it opens it the player's way, or - dropTarget, the target
// of the target choice - gives the target up without skipping it (the target choice leaves it out while the door is shut and
// takes the kill-gate, Deadmines: the Defias Watchers that wake the Foe Reaper), or waits. After 5 minutes a group of bots goes on
// through the door; with a real player in the group the target behind the door is given up instead.
static bool LeaderRouteBlocked(Player* bot, BotLifeInfo& t, float x, float y, float z, uint32 now, bool dropTarget = false)
{
    PathGenerator path(bot);
    path.CalculatePath(x, y, z, false);
    OpenPlayerDoorOnPath(bot, path);
    GameObject* door = ClosedDoorOnPath(bot, path);
    if (!door)
    {
        t.doorDetourSpawn = 0;   // the route is clear (from the waypoint, or the door opened)
        return false;
    }
    if (UseDoorOpener(bot, t, door, now))
        return true;
    if (!dropTarget && WalkAroundHeldDoor(bot, t, door, x, y, z, now))
        return true;
    {
        // rate limited to once per 30 seconds per leader
        static std::mutex s_blockLogLock;
        static std::map<ObjectGuid, uint32> s_blockLogAt;
        std::lock_guard<std::mutex> guard(s_blockLogLock);
        uint32& last = s_blockLogAt[bot->GetGUID()];
        if (!last || now - last >= 30000)
        {
            last = now;
            BL_LOG_INFO("playerbots", "BotLife {}: map {} route to {:.0f} {:.0f} {:.0f} blocked by door {} (spawn {}), door {:.0f} yd away, {}, waiting {} s",
                bot->GetName(), bot->GetMapId(), x, y, z, door->GetEntry(), door->GetDBTableGUIDLow(), bot->GetExactDist(door),
                dropTarget ? "target given up" : "leader waits", t.doorBlockedSince ? (now - t.doorBlockedSince) / 1000 : 0);
        }
    }
    if (dropTarget)
    {
        if (bot->isMoving())
            bot->StopMoving();
        if (t.dungeonGateTarget)
            t.dungeonGateSkip.insert(t.dungeonTarget);   // a gate mob behind the door is not picked again every tick
        t.dungeonTarget = 0;
        t.dungeonGateTarget = false;
        t.dungeonEngageSince = 0;
        t.hasDest = false;
        return true;
    }
    if (!t.doorBlockedSince)
        t.doorBlockedSince = now;
    if (now - t.doorBlockedSince >= 300000)
    {
        if (!GroupHasPlayer(bot))
        {
            BL_LOG_INFO("playerbots", "BotLife {}: map {} door {} (spawn {}) still shut after {} s, the bots go on through it",
                bot->GetName(), bot->GetMapId(), door->GetEntry(), door->GetDBTableGUIDLow(), (now - t.doorBlockedSince) / 1000);
            return false;
        }
        BL_LOG_INFO("playerbots", "BotLife {}: map {} door {} (spawn {}) still shut after {} s, a player is in the group: target behind it given up",
            bot->GetName(), bot->GetMapId(), door->GetEntry(), door->GetDBTableGUIDLow(), (now - t.doorBlockedSince) / 1000);
        if (t.dungeonTarget)   // the target choice leaves it out as long as the door is shut
        {
            t.dungeonTarget = 0;
            t.dungeonGateTarget = false;
            t.dungeonEngageSince = 0;
        }
        else if (t.dungeonSealedTarget)
        {
            t.dungeonSealedVisited.insert(t.dungeonSealedTarget);
            t.dungeonSealedTarget = 0;
        }
    }
    if (bot->isMoving())
        bot->StopMoving();
    t.hasDest = false;
    return true;
}

static bool PartyMemberAttacked(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        if (Player* member = ref->GetSource())
            if (member != bot && member->IsInWorld() && member->GetMap() == bot->GetMap() && member->IsAlive() && member->IsInCombat()
                && HasFightableAttacker(member) && bot->GetExactDist(member) < 40.0f)   // (attackerfilter)
                return true;
    return false;
}

// the area triggers with a script, per map (built once)
static std::vector<AreaTriggerEntry const*> const& ScriptedAreaTriggers(uint32 mapId)
{
    static std::map<uint32, std::vector<AreaTriggerEntry const*>> s_byMap;
    static bool s_built = false;
    if (!s_built)
    {
        s_built = true;
        for (uint32 i = 0; i < sAreaTriggerStore.GetNumRows(); ++i)
            if (AreaTriggerEntry const* at = sAreaTriggerStore.LookupEntry(i))
                if (sObjectMgr->GetAreaTriggerScriptId(at->ID))
                    s_byMap[at->ContinentID].push_back(at);
    }
    static std::vector<AreaTriggerEntry const*> const s_none;
    auto it = s_byMap.find(mapId);
    return it == s_byMap.end() ? s_none : it->second;
}

// Rend is still to be done: he is not pulled on his balcony, the way to him goes into the arena first
static bool UbrsStadiumPending(Player* bot, uint32 bossEntry)
{
    if (bot->GetMapId() != UBRS_MAP || bossEntry != UBRS_NPC_REND)
        return false;
    InstanceScript* script = bot->GetInstanceScript();
    return script && script->GetBossState(UBRS_DATA_GYTH) != DONE;
}

// no polygon where the unit stands: a path to its own position fails, and so does every other path from there.
// A map without navmesh data answers "not using path", which does not count.
static bool OffNavMesh(Player const* bot)
{
    if (bot->GetTransport() || bot->GetVehicle() || bot->IsBeingTeleported())
        return false;
    PathGenerator path(bot);
    path.SetUseStraightPath(true);
    path.CalculatePath(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), false);
    return (path.GetPathType() & PATHFIND_NOPATH) != 0;
}

// The lead stands far below the point where it was on the navmesh last, and only from up there it can walk to its target.
// Under Stratholme lies a second sheet of navmesh, 84 yards below the streets and without a way up: OffNavMesh() finds a polygon there, and
// the lead gave up one target after another from below. A drop that belongs to the way has its target below as well.
static bool FellBelowFloor(Player const* bot, BotLifeInfo const& t)
{
    if (!t.meshInstance || t.meshInstance != bot->GetInstanceId() || t.meshZ - bot->GetPositionZ() < 20.0f
        || bot->GetExactDist2d(t.meshX, t.meshY) > 60.0f || !t.hasDest || t.destMap != bot->GetMapId())
        return false;
    constexpr uint32 NO_WAY = PATHFIND_NOPATH | PATHFIND_INCOMPLETE;
    PathGenerator down(bot);
    down.CalculatePath(t.destX, t.destY, t.destZ, false);
    if (!(down.GetPathType() & NO_WAY))
        return false;
    PathGenerator back(bot);
    back.CalculatePath(t.meshX, t.meshY, t.meshZ, false);
    if (!(back.GetPathType() & NO_WAY))
        return false;
    PathGenerator up(bot);
    up.CalculatePath(t.meshX, t.meshY, t.meshZ, t.destX, t.destY, t.destZ, false);
    return !(up.GetPathType() & NO_WAY);
}

// The player keeps the lead from going on ("stay", passive): DungeonLeaderUpdate does not run, and its time limits must not run out
// meanwhile. They start again after the pause. Not in here: what counts its own ticks (at most two seconds each), what starts again by
// itself after a gap, and the waits for something that happens in the instance without the lead.
void BotLifeMgr::HoldDungeonClocks(Player* bot, BotLifeInfo& t, uint32 now)
{
    t.dungeonPausedAt = now;
    t.dungeonEngageSince = 0;
    t.lastProgressCheck = 0;   // also starts the clock of the best distance again
    for (uint32* since : { &t.dungeonTargetSince, &t.dungeonBossSince, &t.fightSince, &t.doorBlockedSince, &t.doorDetourSince, &t.altarRoundAt,
        &t.cutOffSince, &t.lfgLeadSince, &t.realWaitSince, &t.rezWaitSince, &t.partyWaitSince,
        &t.barProgressAt, &t.lyceumProgressAt, &t.bfSince, &t.gizrulSince })
        if (*since)
            *since = now;
    if (!t.escortNpc.IsEmpty())
        t.escortUntil = now + ESCORT_LIMIT;
    t.tombFarSince.clear();
    if (bot->GetMapId() == UBRS_MAP)
    {
        std::shared_ptr<UbrsAltarState> const altarState = UbrsAltar(bot->GetInstanceId());
        altarState->lastTick = 0;
        if (altarState->gatherSince)
            altarState->gatherSince = now;
    }
}

bool BotLifeMgr::DungeonLeaderUpdate(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    {
        GroupWing const wing = BotLifeWingOf(bot->GetGroup());
        t.dungeonWingArea = wing.area;
        t.dungeonWingList = wing.list;
    }
    // a client sends the scripted area triggers its player walks into; a bot has none, so do it here
    if (now >= t.areaTriggerCheck && bot->IsAlive() && bot->GetMap()->IsDungeon())
    {
        t.areaTriggerCheck = now + 1000;
        for (AreaTriggerEntry const* at : ScriptedAreaTriggers(bot->GetMapId()))
            if (!t.areaTriggersFired.count(at->ID) && bot->IsInAreaTrigger(at))
            {
                t.areaTriggersFired.insert(at->ID);
                BL_LOG_INFO("playerbots", "BotLife {}: sets off area trigger {} on map {}", bot->GetName(), at->ID, bot->GetMapId());
                bool const handled = sScriptMgr->OnAreaTrigger(bot, at, true);
                // the script answers true only when Rend is there to start the event
                if (handled && bot->GetMapId() == UBRS_MAP && at->ID == UBRS_STADIUM_TRIGGER)
                {
                    InstanceScript* script = bot->GetInstanceScript();
                    if (script && script->GetBossState(UBRS_DATA_GYTH) != DONE)
                    {
                        t.ubrsRendWaitUntil = now + UBRS_REND_WAIT;
                        t.dungeonTarget = 0;
                        t.dungeonEngageSince = 0;
                        t.hasDest = false;
                        bot->AttackStop();
                        BL_LOG_INFO("playerbots", "BotLife {}: map 229 holds in the arena until Gyth and Rend are dead", bot->GetName());
                    }
                }
            }
    }
    // Shado-Pan Monastery: the Residual / Vestige / Fragment of Hatred carry Apparitions (damage taken is set to 0
    // while it is up). A player clicks a Slain Shado-Pan Defender (spell click, Purification Ritual 111690) that takes it off all
    // Hatred within 50 yards; bots never did, so the party hit immortal adds for the rest of the run.
    // the ritual runs: no other order on any tick (a move or an attack order of the leader logic would cut the cast off)
    if (bot->GetMapId() == 959)
        if (Spell* cur = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL))
            if (cur->GetSpellInfo()->Id == 111690)
                return true;
    if (bot->GetMapId() == 959 && bot->IsAlive() && !bot->IsMounted() && now >= t.purifyCheck)
    {
        t.purifyCheck = now + 1500;
        std::list<Creature*> hatred;
        for (uint32 entry : { 58803u, 58807u, 58810u })
            bot->GetCreatureListWithEntryInGrid(hatred, entry, 45.0f);
        Creature* immortal = nullptr;   // the nearest one that still carries the Apparitions
        // in a fight only the Hatred that fights counts. A pack further on that stood within 45 yards sent
        // the leader on to its defender in the middle of the fight, and from there to the next: 130 yards from the party in
        // 27 s with twelve attackers on it and the healer out of range.
        bool const fighting = bot->IsInCombat();
        for (Creature* h : hatred)
            if (h->IsAlive() && h->HasAura(111698) && (!fighting || h->IsInCombat())
                && (!immortal || bot->GetExactDist(h) < bot->GetExactDist(immortal)))
                immortal = h;
        if (immortal)
        {
            // Purification Ritual is a 4 s cast with interrupt flags 63 (movement, pushback, auto attack, direct damage).
            // The old code clicked every 1.5 s while the bot kept fighting / moving and the adds kept hitting it, so every cast was
            // cut off before it finished (hundreds of clicks on one defender, none purified). No re-click while the cast runs (checked
            // above), stand still, and give each defender a cooldown and a maximum number of attempts per run.
            if (t.purifyInstance != bot->GetInstanceId())
            {
                t.purifyInstance = bot->GetInstanceId();
                t.purifyTries.clear();
            }
            constexpr uint32 PURIFY_MAX_TRIES = 6;       // per defender per run; the last ones go instant (see below)
            constexpr uint32 PURIFY_NORMAL_TRIES = 3;    // real casts before the instant fallback
            std::list<Creature*> defenders;
            bot->GetCreatureListWithEntryInGrid(defenders, 58794, 70.0f);
            Creature* best = nullptr;
            for (Creature* d : defenders)
            {
                if (!d->IsAlive() || !d->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_SPELLCLICK))
                    continue;
                // the ritual reaches 50 yards: a defender further than that from the Hatred in front of the
                // bot does nothing for it. The nearest defender used to be taken whatever it reached: on the way to Taran Zhu
                // the Hatred at the foot of his stairs sent the leader back to the defender of the pack before it (cleansed by
                // the ritual of a third one, its own click never finished), where that Hatred was out of sight again, so the
                // walk turned round once more - back and forth 110 yards from the boss until the visit timed out.
                if (d->GetExactDist(immortal) > 44.0f)
                    continue;
                auto it = t.purifyTries.find(d->GetSpawnId());
                if (it != t.purifyTries.end() && (it->second.first >= PURIFY_MAX_TRIES || now < it->second.second))
                    continue;
                if (!best || bot->GetExactDist(d) < bot->GetExactDist(best))
                    best = d;
            }
            if (best)
            {
                if (bot->GetExactDist(best) > 6.0f)
                    bot->GetMotionMaster()->MovePoint(0, best->GetPositionX(), best->GetPositionY(), best->GetPositionZ(), true);
                else
                {
                    std::pair<uint32, uint32>& tr = t.purifyTries[best->GetSpawnId()];
                    ++tr.first;
                    tr.second = now + 5500;     // cast time 4 s + margin; a finished cast removes the flag, so no retry happens
                    bot->AttackStop();
                    bot->StopMoving();
                    // a cast that was cut off while enemies hit the bot will be cut off again (damage interrupts
                    // it): the second try is the instant one then. Half of the rituals needed all three real casts, 16 s in
                    // which the party fought adds that take no damage.
                    bool instant = tr.first > PURIFY_NORMAL_TRIES || (tr.first > 1 && !bot->getAttackers().empty());
                    BL_LOG_INFO("playerbots", "BotLife {}: clicks Slain Shado-Pan Defender {} to purify the Hatred (try {}/{}{})", bot->GetName(),
                        best->GetSpawnId(), tr.first, PURIFY_MAX_TRIES, instant ? ", instant: the casts were interrupted" : "");
                    if (instant)
                        bot->CastSpell(best, 111690, true);   // triggered = no cast time, cannot be interrupted by the adds
                    else
                        best->HandleSpellClick(bot);
                    if (tr.first >= PURIFY_MAX_TRIES)
                        BL_LOG_INFO("playerbots", "BotLife {}: gives up on Slain Shado-Pan Defender {} after {} tries", bot->GetName(), best->GetSpawnId(), tr.first);
                }
                return true;
            }
        }
    }
    // a player of the group started an escort (Muyoh in Wailing Caverns, started by the real player of a
    // dungeon finder group): the leader takes it on as if it had started it, so it stays with the NPC and the group with it. Checked before the combat handling: a leader that fights
    // elsewhere when the player starts the escort goes to the NPC after that fight.
    if (t.escortNpc.IsEmpty() && bot->IsAlive() && bot->GetGroup() && bot->GetMap()->IsDungeon())
    {
        thread_local std::unordered_map<ObjectGuid::LowType, uint32> nextEscortScan;
        uint32& next = nextEscortScan[bot->GetGUID().GetCounter()];
        if (now >= next)
        {
            next = now + 2000;
            // search around the real players of the group: the leader may be far away on its own route when the player
            // starts the escort (Lord Serpentis)
            for (GroupReference* ref = bot->GetGroup()->GetFirstMember(); ref && t.escortNpc.IsEmpty(); ref = ref->next())
            {
                Player* member = ref->GetSource();
                if (!member || !member->GetSession() || member->GetSession()->IsBot() || !member->IsAlive() || member->FindMap() != bot->FindMap())
                    continue;
                std::list<Unit*> near;
                Trinity::AnyUnitInObjectRangeCheck check(member, 40.0f);
                Trinity::UnitListSearcher<Trinity::AnyUnitInObjectRangeCheck> searcher(member, near, check);
                member->VisitNearbyGridObject(40.0f, searcher);
                for (Unit* u : near)
                {
                    Creature* c = u->ToCreature();
                    if (!c || !c->IsAlive() || !c->AI() || !c->AI()->IsEscorted())
                        continue;
                    t.escortNpc = c->GetGUID();
                    t.escortUntil = now + ESCORT_LIMIT;
                    BL_LOG_INFO("playerbots", "BotLife: leader {} stays with {} ({}), escorted by {} of the group", bot->GetName(),
                        c->GetName(), c->GetEntry(), member->GetName());
                    break;
                }
            }
        }
    }
    // a boss that does not die by a player's hand never counted (Wise Mari ends herself, councils,
    // bosses that give up): what the instance itself books as done during this run counts as well
    if (InstanceMap* instanceMap = bot->GetMap()->ToInstanceMap())
        if (InstanceScript* script = instanceMap->GetInstanceScript())
        {
            uint32 done = 0;
            for (uint32 i = 0; i < 32; ++i)
                if (script->GetBossState(i) == DONE)
                    ++done;
            if (t.dungeonStateBase < 0)
                t.dungeonStateBase = int32(done);
            else if (done > uint32(t.dungeonStateBase) && done - uint32(t.dungeonStateBase) > t.dungeonBosses)
                t.dungeonBosses = done - uint32(t.dungeonStateBase);
        }
    // arrival hold. The lead of a dungeon finder group with a real player
    // does not pull the first pack or walk off until that player is in this map and within 25 yd (at most 90 s after arrival, then it
    // goes on anyway). "within reach" is within 25 yd AND on the same path (<= 40 yd of mmap path, no
    // closed door in between, LfgPlayerCutOff); the time-out is now 5 minutes (as PartyLeaderWait). Runs before the combat handling; a bot that is already fighting (or whose party is) just fights on, and the
    // combat branches below never pick a new target. After this the normal wait (PartyLeaderWait: 40/25 yd, 5 min) takes over. 25 yd is inside the 28 yd follow range of a client.
    if (!t.lfgArrivalDone && bot->IsAlive() && bot->GetGroup() && bot->GetGroup()->isLFGGroup() && !t.party && t.lfgLeadInstance
        && t.lfgLeadInstance == bot->GetInstanceId() && t.lfgLeadSince)
    {
        bool hasReal = false, realNear = false;
        for (GroupReference* ref = bot->GetGroup()->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || !member->GetSession() || member->GetSession()->IsBot() || !member->IsAlive())
                continue;
            hasReal = true;
            Map* memberMap = member->IsInWorld() ? member->FindMap() : nullptr;
            if (memberMap && memberMap == bot->GetMap() && bot->GetExactDist(member) <= 25.0f && !LfgPlayerCutOff(bot, member, t, now))
                realNear = true;
        }
        if (!hasReal || realNear || now - t.lfgLeadSince > 300000)
        {
            if (hasReal)
                BL_LOG_INFO("playerbots", "BotLife {}: arrival wait over ({}), the lead goes on", bot->GetName(),
                    realNear ? "the real player is within reach" : "5 min time-out");
            t.lfgArrivalDone = true;
        }
        else if (!bot->IsInCombat() && !PartyMemberAttacked(bot))
        {
            if (bot->isMoving())
                bot->StopMoving();
            t.dungeonEngageSince = 0;
            return true;
        }
    }
    if (bot->IsInCombat() || PartyMemberAttacked(bot))
    {
        // a new fight, or a bot that took over the lead: the clocks below start again (one broke off a boss fight on a
        // timer of 1694 seconds from its earlier turn as leader)
        if (!t.leadFightTick || now - t.leadFightTick > 5000)
        {
            t.leadCombat = { 0, 0 };
            t.noKill = { 0, 0 };
            t.fightSince = 0;
        }
        t.leadFightTick = now;
    }
    if (bot->IsInCombat())
    {
        // in combat for 3 minutes without a victim and without a kill: say who attacks, skip them, clear it
        auto& lc = t.leadCombat;   // (kills seen, since), per leader
        if (bot->GetVictim() || lc.first != t.dungeonKills || !lc.second)
        {
            lc.first = t.dungeonKills;
            lc.second = now;
        }
        // nothing fightable attacks the leader (triggers, hidden or stealthed units) and no boss
        // fight is running (a boss can be unselectable for a phase): stop after 15 s
        else if (now - lc.second > 180000 || (now - lc.second > 15000 && !HasVisibleFightableAttacker(bot) && !EncounterInProgress(bot)))
        {
            uint32 waited = uint32((now - lc.second) / 1000);
            lc.second = now;
            uint32 n = 0;
            for (Unit* attacker : bot->getAttackers())
            {
                ++n;
                BL_LOG_INFO("playerbots", "BotLife: leader combat attacker of {}: {} entry {} at {:.0f} {:.0f} {:.0f}, {:.0f} yd, alive {}, flags {:#x}, spawn {}",
                    bot->GetName(), attacker->GetName(), attacker->GetEntry(), attacker->GetPositionX(), attacker->GetPositionY(),
                    attacker->GetPositionZ(), bot->GetExactDist(attacker), attacker->IsAlive() ? 1 : 0, attacker->GetUInt32Value(UNIT_FIELD_FLAGS),
                    attacker->ToCreature() ? attacker->ToCreature()->GetSpawnId() : 0);
                // One that cannot be selected yet (a boss still caged: Pyroguard Emberseer) is no target now anyway, and a skip
                // would last for the rest of the run: the altar task that frees him stays off with it.
                if (Creature* ac = attacker->ToCreature())
                    if (!ac->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE))
                        t.dungeonSkip.insert(uint32(ac->GetSpawnId()));
            }
            BL_LOG_INFO("playerbots", "BotLife: leader {} in combat {} s without a victim or a kill ({} attackers) - combat stop", bot->GetName(), waited, n);
            QueueCombatStop(bot);
        }
        // a victim that cannot be hurt yet (Raigonn before Commander Ri'mok is dead): its health has not changed
        // at all for 120 s. The whole party leaves it alone for 5 minutes, then it is tried again. The
        // fields of the fruitless-fight rule are free here: that rule only runs for bots alone in the open world.
        Creature* foe = bot->GetVictim() ? bot->GetVictim()->ToCreature() : nullptr;
        if (!foe || foe->GetGUID() != t.fightVictim || !t.fightSince || foe->GetHealthPct() != t.fightVictimHp)
        {
            t.fightVictim = foe ? foe->GetGUID() : ObjectGuid::Empty;
            t.fightVictimHp = foe ? foe->GetHealthPct() : 0.0f;   // the same health gives the very same percentage
            t.fightSince = now;
        }
        else if (now - t.fightSince > 120000)
        {
            BL_LOG_INFO("playerbots", "BotLife: leader {} leaves {} ({}) alone in map {}: health {} of {} unchanged for 120 s, its victim {}, it cannot be hurt yet - again in 5 minutes",
                bot->GetName(), foe->GetName(), foe->GetEntry(), bot->GetMapId(), foe->GetHealth(), foe->GetMaxHealth(),
                foe->GetVictim() ? foe->GetVictim()->GetName() : std::string("-"));
            uint32 const until = now + 5 * MINUTE * IN_MILLISECONDS;
            if (Group* group = bot->GetGroup())
                for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                    if (Player* member = ref->GetSource())
                        if (member->GetMap() == bot->GetMap())
                        {
                            if (PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member))
                                Info(member).avoidCreature[foe->GetEntry()] = until;
                            member->AttackStop();
                            QueueCombatStop(member);
                        }
            t.avoidCreature[foe->GetEntry()] = until;
            bot->AttackStop();
            QueueCombatStop(bot);
            t.fightVictim = ObjectGuid::Empty;
            t.fightSince = 0;
            t.dungeonTarget = 0;
            t.hasDest = false;
        }
        // a boss phase in which the boss itself is unselectable and an add must be killed (Liu Flameheart at 30%: Yu'lon,
        // which only fights back once it has been hit, then cleanses Liu): the engine has no victim and nothing attacks the party, so the
        // 20 s lingering-combat clear of the party let Liu evade (and despawn Yu'lon) five times in a row. Take the add as unlisted target.
        if (!bot->GetVictim() && !HasVisibleFightableAttacker(bot) && EncounterInProgress(bot) && !EngineRunsBossFight(botAI))
        {
            uint32 const addDelta = t.dungeonLastTick ? std::min<uint32>(now - t.dungeonLastTick, 2000) : 0;
            if (Creature* add = PickUnlistedTarget(bot, t, now, addDelta))
            {
                if (EngageUnlistedTarget(botAI, t, add, now))
                    return true;
                t.dungeonDynSkip.insert(add->GetGUID());
                t.dungeonDynTarget.Clear();
            }
        }
        t.lastCombat = now;
        t.resting = false;
        t.dungeonEngageSince = 0;
        return false;
    }
    // the party fights while the leader is not hit - no looting, resting or walking on (to the next
    // pack): it stands by its party and the engine fights (a tank picks the mobs up)
    if (bot->IsAlive() && PartyMemberAttacked(bot))
    {
        if (EngineRunsBossFight(botAI))
        {
            t.noKill = { t.dungeonKills, now };
            t.stuckAttacker.Clear();
            t.lastCombat = now;
            t.resting = false;
            t.lootTarget.Clear();
            if (bot->IsSitState())
                bot->SetStandState(UNIT_STAND_STATE_STAND);
            return false;
        }
        // three minutes of "fighting" without a kill: the fight is stuck (unreachable mob,
        // a member chasing something it cannot hit) - stop it, skip that spawn and go on
        auto& nk = t.noKill;   // (kills seen, since), per leader
        if (nk.first != t.dungeonKills || !nk.second)
        {
            nk.first = t.dungeonKills;
            nk.second = now;
        }
        else if (now - nk.second > 180000 || (now - nk.second > 30000 && OnlyFarAttackers(bot)))
        {
            bool const farOnly = OnlyFarAttackers(bot);
            uint32 const quietFor = (now - nk.second) / IN_MILLISECONDS;
            nk.second = now;
            BL_LOG_INFO("playerbots", "BotLife: {} stuck fight in dungeon map {} at {:.0f} {:.0f} {:.0f}: party in combat {} s without a kill - combat stop, target spawn {}{}",
                bot->GetName(), bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), quietFor, t.dungeonTarget,
                farOnly ? " kept, the attackers are far away" : " skipped");
            if (Group* group = bot->GetGroup())
                for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                    if (Player* member = ref->GetSource())
                        if (member != bot && member->GetMap() == bot->GetMap())
                        {
                            // who holds this member in combat
                            for (Unit* attacker : member->getAttackers())
                                BL_LOG_INFO("playerbots", "BotLife: stuck fight attacker of {} ({:.0f} yd from the leader): {} entry {} at {:.0f} {:.0f} {:.0f}, {:.0f} yd from the member, alive {}, flags {:#x}, evading {}",
                                    member->GetName(), bot->GetExactDist(member), attacker->GetName(), attacker->GetEntry(),
                                    attacker->GetPositionX(), attacker->GetPositionY(), attacker->GetPositionZ(), member->GetExactDist(attacker),
                                    attacker->IsAlive() ? 1 : 0, attacker->GetUInt32Value(UNIT_FIELD_FLAGS),
                                    attacker->ToCreature() && attacker->ToCreature()->IsInEvadeMode() ? 1 : 0);
                            QueueCombatStop(member);
                        }
            LogStuckFight(bot);
            // (stuckattacker) do not stand still: the attacker that holds a member becomes the target of the whole group
            if (Group* grp = farOnly ? nullptr : bot->GetGroup())
            {
                ObjectGuid pick;
                for (GroupReference* ref = grp->GetFirstMember(); ref && pick.IsEmpty(); ref = ref->next())
                    if (Player* member = ref->GetSource())
                        if (member->GetMap() == bot->GetMap() && member->IsAlive())
                            for (Unit* attacker : member->getAttackers())
                                if (IsFightableAttacker(attacker) && attacker->ToCreature() && !attacker->ToCreature()->IsInEvadeMode())
                                {
                                    pick = attacker->GetGUID();
                                    break;
                                }
                if (!pick.IsEmpty())
                {
                    BL_LOG_INFO("playerbots", "BotLife: {} stuck fight: the group goes for the attacker {} itself for 90 s", bot->GetName(), pick.ToString());
                    for (GroupReference* ref = grp->GetFirstMember(); ref; ref = ref->next())
                        if (Player* member = ref->GetSource())
                            if (PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member))
                            {
                                Info(member).stuckAttacker = pick;
                                Info(member).stuckAttackerUntil = now + 90000;
                            }
                    t.stuckAttacker = pick;
                    t.stuckAttackerUntil = now + 90000;
                }
            }
            // a boss spawn is never skipped here: the route behind it stays shut (Foe Reaper 5000)
            bool stuckBoss = false;
            if (t.dungeonTarget)
            {
                auto spawnsIt2 = _instanceSpawns.find(bot->GetMapId());
                if (spawnsIt2 != _instanceSpawns.end())
                    for (BotLifeInstanceSpawn const& sp : spawnsIt2->second)
                        if (sp.spawnId == t.dungeonTarget)
                        {
                            stuckBoss = sp.boss;
                            break;
                        }
            }
            if (t.dungeonTarget && !stuckBoss && !farOnly)
                t.dungeonSkip.insert(t.dungeonTarget);
            t.dungeonTarget = 0;
            t.hasDest = false;
            return false;
        }
        t.lastCombat = now;
        t.resting = false;
        t.lootTarget.Clear();
        // (stuckattacker) a bot that has to fight the stuck attacker: first target, and walk until it can hit it
        if (!t.stuckAttacker.IsEmpty())
        {
            Creature* foe = now < t.stuckAttackerUntil ? ObjectAccessor::GetCreature(*bot, t.stuckAttacker) : nullptr;
            if (!foe || !foe->IsAlive() || foe->IsInEvadeMode())
                t.stuckAttacker.Clear();
            else
            {
                GuidVector first;
                first.push_back(foe->GetGUID());
                botAI->GetAiObjectContext()->GetValue<GuidVector>("prioritized targets")->Set(first);
                bool const ranged = PlayerBotSpec::IsRanged(bot, true);
                float const reach = ranged ? 20.0f : 4.0f;
                if (!PlayerBotSpec::IsHeal(bot, true) && !bot->HasUnitState(UNIT_STATE_CASTING)
                    && (bot->GetExactDist(foe) > reach || !bot->IsWithinLOSInMap(foe)) && (!bot->isMoving() || now - t.lastMoveOrder > 1500))
                {
                    bot->GetMotionMaster()->MoveChase(foe, ranged ? 15.0f : 0.0f);
                    t.lastMoveOrder = now;
                }
                return false;   // no StopMoving below: the walk has to go on
            }
        }
        if (bot->IsSitState())
            bot->SetStandState(UNIT_STAND_STATE_STAND);
        if (bot->isMoving() && bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
            bot->StopMoving();
        return false;
    }
    if (bot->HasUnitState(UNIT_STATE_CASTING))
        return false;

    // just clicked: no loot, rest, walk or cast until the script has looked for the altar aura (it falls off when
    // its bearer moves or casts)
    if (bot->GetMapId() == UBRS_MAP && bot->IsAlive())
    {
        std::shared_ptr<UbrsAltarState> const altarState = UbrsAltar(bot->GetInstanceId());
        InstanceScript* script = bot->GetInstanceScript();
        if (altarState->clickedAt && now - altarState->clickedAt < UBRS_ALTAR_HOLD && script
            && script->GetBossState(UBRS_DATA_EMBERSEER) == NOT_STARTED)
        {
            if (bot->isMoving())
                bot->StopMoving();
            return true;
        }
    }

    if (ShelledGroundTick(bot, t, now))
        return true;
    if (_loot && (!t.lootTarget.IsEmpty() || !t.lootQueue.empty()) && DoLoot(bot, t, now))
        return true;
    if (now >= t.nextBagCheck)
    {
        t.nextBagCheck = now + urand(45000, 75000);
        ManageBags(bot);
    }
    if (_rest && DoRest(bot, t, now))
        return true;

    // stay with an event NPC we started by gossip (escort: Muyoh in Wailing Caverns, ...); the
    // event's adds come to us, the engine fights them
    if (!t.escortNpc.IsEmpty())
    {
        Creature* npc = ObjectAccessor::GetCreature(*bot, t.escortNpc);
        // Brann's event is done (boss state DONE): he stays at his console for good - stop following him, Sjonnir's door is open.
        // He died before it was done: he may talk again after his respawn (the instance script resets the event), so the NPC counts as new.
        uint32 const eventState = npc ? EventNpcState(bot, npc->GetEntry()) : 0;
        if (npc && eventState == 1 && !npc->IsAlive() && npc->GetSpawnId())
        {
            t.gossipUsed.erase(uint32(npc->GetSpawnId()));
            t.eventFarVisited.erase(uint32(npc->GetSpawnId()));
            t.nextGossipTry = now + 30000;
        }
        if (!npc || !npc->IsAlive() || !npc->IsInWorld() || now > t.escortUntil || eventState == 2)
            t.escortNpc.Clear();
        else
        {
            // the adds of an event go for the NPC and not for the group, so nothing else makes the leader fight them
            // (Muyoh in Wailing Caverns: Mutanus and his ectoplasms)
            Creature* foe = nullptr;
            for (Unit* attacker : npc->getAttackers())
                if (IsFightableAttacker(attacker) && attacker->ToCreature() && !attacker->ToCreature()->IsInEvadeMode()
                    && bot->IsValidAttackTarget(attacker) && (!foe || bot->GetExactDist(attacker) < bot->GetExactDist(foe)))
                    foe = attacker->ToCreature();
            if (foe && EngageUnlistedTarget(botAI, t, foe, now))
                return true;
            // a follow already running on this NPC is left alone (re-issuing it restarts the spline)
            Unit* followed = bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE ? sServerFacade->GetChaseTarget(bot) : nullptr;
            bool const followingNpc = bot->isMoving() && followed && followed->GetGUID() == npc->GetGUID();
            if (!followingNpc && bot->GetExactDist(npc) > 6.0f && (!bot->isMoving() || now - t.lastMoveOrder > 2000))
            {
                bot->GetMotionMaster()->MoveFollow(npc, 3.0f, float(M_PI));
                t.lastMoveOrder = now;
            }
            return true;
        }
    }
    // stadium event running: no other target until it is over or the time limit has passed. Only the deadline
    // is kept between updates, the creatures are looked up again every time. Fighting is handled above as usual.
    if (t.ubrsRendWaitUntil && bot->IsAlive())
    {
        InstanceScript* script = bot->GetMapId() == UBRS_MAP ? bot->GetInstanceScript() : nullptr;
        Creature* gyth = nullptr;
        Creature* rend = nullptr;   // the summoned one: the Rend on the balcony has a spawn id and is no target
        if (script)
        {
            std::list<Creature*> found;
            bot->GetCreatureListWithEntryInGrid(found, UBRS_NPC_GYTH, 200.0f);
            bot->GetCreatureListWithEntryInGrid(found, UBRS_NPC_REND, 200.0f);
            for (Creature* c : found)
                if (c->IsAlive() && !c->GetSpawnId())
                    (c->GetEntry() == UBRS_NPC_GYTH ? gyth : rend) = c;
        }
        bool const over = !script || (script->GetBossState(UBRS_DATA_GYTH) == DONE && !rend);
        if (over || now >= t.ubrsRendWaitUntil)
        {
            BL_LOG_INFO("playerbots", "BotLife {}: map {} stadium wait over ({})", bot->GetName(), bot->GetMapId(),
                over ? "Gyth and Rend are down" : "time limit");
            if (!over)
                t.dungeonSkip.insert(UBRS_REND_SPAWN);   // or the leader walks back and waits again
            t.ubrsRendWaitUntil = 0;
            t.hasDest = false;
        }
        else
        {
            t.dungeonEngageSince = 0;
            t.lastProgressCheck = 0;   // standing here is no stalled walk
            if (PartyLeaderWait(bot, t, now))
                return true;
            Creature* foe = rend;
            if (!foe && gyth && (gyth->IsInCombat() || gyth->GetExactDist(UBRS_HOLD_X, UBRS_HOLD_Y, UBRS_HOLD_Z) < UBRS_ARENA_RANGE))
                foe = gyth;
            if (foe && bot->IsValidAttackTarget(foe) && EngageUnlistedTarget(botAI, t, foe, now))
                return true;
            if (bot->GetExactDist(UBRS_HOLD_X, UBRS_HOLD_Y, UBRS_HOLD_Z) > 8.0f)
            {
                if (!t.hasDest || t.destMap != UBRS_MAP || std::fabs(t.destX - UBRS_HOLD_X) > 5.0f || std::fabs(t.destY - UBRS_HOLD_Y) > 5.0f)
                    SetDest(t, UBRS_MAP, UBRS_HOLD_X, UBRS_HOLD_Y, UBRS_HOLD_Z, 6.0f);
                Travel(bot, t, now);
            }
            else if (bot->isMoving())
                bot->StopMoving();
            return true;
        }
    }
    // Emberseer is still to be done and his room can be reached: nothing else comes first, the way on goes through
    // him. Fighting is handled above as usual.
    if (bot->GetMapId() == UBRS_MAP && bot->IsAlive() && !t.dungeonSkip.count(UBRS_EMBERSEER_SPAWN)
        && !OutsideWing(t.dungeonWingArea, t.dungeonWingList, UBRS_EMBERSEER_SPAWN, 0))
    {
        InstanceScript* script = bot->GetInstanceScript();
        uint32 const state = script ? uint32(script->GetBossState(UBRS_DATA_EMBERSEER)) : uint32(DONE);
        Creature* boss = state != DONE ? SpawnCreature(bot->GetMap(), UBRS_EMBERSEER_SPAWN) : nullptr;
        if (state != DONE && (!boss || boss->IsAlive()) && (state == IN_PROGRESS || script->GetBossState(UBRS_DATA_HALL) == DONE))
        {
            std::shared_ptr<UbrsAltarState> const altarState = UbrsAltar(bot->GetInstanceId());
            UbrsAltarState& st = *altarState;
            if (st.lastTick)
                st.active += std::min<uint32>(now - st.lastTick, 2000);
            st.lastTick = now;
            if (state == IN_PROGRESS && !st.running)
            {
                st.running = true;
                ++st.starts;
                st.active = 0;
                st.clickedAt = 0;
                BL_LOG_INFO("playerbots", "BotLife {}: map 229 Emberseer event running (start {})", bot->GetName(), st.starts);
            }
            else if (state != IN_PROGRESS && st.running)
            {
                st.running = false;
                st.clicks = 0;
                st.active = 0;
                st.gatherSince = 0;
                BL_LOG_INFO("playerbots", "BotLife {}: map 229 Emberseer event was reset (wipe)", bot->GetName());
            }

            // Waiting for a real player who is behind is no altar time (PartyLeaderWait has its own time-out): the holds on
            // the walk used up the three minutes and the lead gave Emberseer up 66 yd from him, without a click.
            if (!st.running && PartyLeaderWait(bot, t, now))
            {
                st.lastTick = 0;
                t.dungeonTarget = 0;
                t.dungeonEngageSince = 0;
                t.lastProgressCheck = 0;
                return true;
            }

            char const* giveUp = nullptr;
            if (st.active > UBRS_ALTAR_TIMEOUT)
                giveUp = "altar event time limit";
            else if (!st.running && st.starts >= UBRS_ALTAR_MAX_STARTS)
                giveUp = "altar event failed too often";
            else if (!st.running && st.clicks >= UBRS_ALTAR_MAX_CLICKS && now - st.clickedAt >= UBRS_ALTAR_HOLD)
                giveUp = "altar click does not start the event";

            if (giveUp)
            {
                t.dungeonTarget = UBRS_EMBERSEER_SPAWN;
                t.dungeonGateTarget = false;
                SkipDungeonTarget(bot, t, giveUp);
                t.dungeonTarget = 0;
                t.dungeonSealedTarget = 0;
                t.dungeonSealedVisited.insert(UBRS_EMBERSEER_SPAWN);
                t.hasDest = false;
            }
            else
            {
                t.dungeonTarget = 0;
                t.dungeonEngageSince = 0;
                t.lastProgressCheck = 0;   // standing here is no stalled walk

                auto walkToAltar = [&](float arrive)
                {
                    if (bot->GetExactDist(UBRS_ALTAR_X, UBRS_ALTAR_Y, UBRS_ALTAR_Z) <= arrive)
                    {
                        if (bot->isMoving())
                            bot->StopMoving();
                        return false;
                    }
                    if (!t.hasDest || t.destMap != UBRS_MAP || std::fabs(t.destX - UBRS_ALTAR_X) > 2.0f || std::fabs(t.destY - UBRS_ALTAR_Y) > 2.0f)
                    {
                        if (LeaderRouteBlocked(bot, t, UBRS_ALTAR_X, UBRS_ALTAR_Y, UBRS_ALTAR_Z, now, true))
                            return true;
                        SetDest(t, UBRS_MAP, UBRS_ALTAR_X, UBRS_ALTAR_Y, UBRS_ALTAR_Z, 3.0f);
                    }
                    Travel(bot, t, now);
                    if (!t.hasDest && bot->GetExactDist(UBRS_ALTAR_X, UBRS_ALTAR_Y, UBRS_ALTAR_Z) > arrive)
                        OpenDoorsNear(bot, 45.0f);
                    return true;
                };

                if (st.running)
                {
                    if (boss && !boss->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NOT_SELECTABLE) && bot->IsValidAttackTarget(boss)
                        && EngageUnlistedTarget(botAI, t, boss, now))
                        return true;
                    std::list<Creature*> incarcerators;
                    bot->GetCreatureListWithEntryInGrid(incarcerators, UBRS_NPC_INCARCERATOR, 45.0f);
                    Creature* foe = nullptr;
                    for (Creature* c : incarcerators)
                        if (c->IsAlive() && bot->IsValidAttackTarget(c) && (!foe || bot->GetExactDist(c) < bot->GetExactDist(foe)))
                            foe = c;
                    if (foe && EngageUnlistedTarget(botAI, t, foe, now))
                        return true;
                    walkToAltar(8.0f);
                    return true;
                }

                if (walkToAltar(5.0f))
                    return true;

                // the whole group in the room first: the doors close when the Incarcerators are engaged
                bool botOut = false, playerOut = false;
                if (Group* group = bot->GetGroup())
                    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                        if (Player* member = ref->GetSource())
                        {
                            bool const real = member->GetSession() && !member->GetSession()->IsBot();
                            if (member->IsInWorld() && member->FindMap() == bot->FindMap() && member->IsAlive() && InEmberseerRoom(member))
                                continue;
                            (real ? playerOut : botOut) = true;
                        }
                if (!st.gatherSince)
                {
                    st.gatherSince = now;
                    st.active = 0;
                }
                if ((playerOut && now - st.gatherSince < UBRS_ALTAR_GATHER_PLAYER) || (botOut && now - st.gatherSince < UBRS_ALTAR_GATHER))
                {
                    st.lastTick = 0;   // the gather wait has its own limit
                    return true;
                }

                if (st.clickedAt && now - st.clickedAt < UBRS_ALTAR_HOLD)
                    return true;
                if (GameObject* altar = bot->FindNearestGameObject(UBRS_GO_ALTAR, 20.0f))
                {
                    bot->AttackStop();
                    bot->StopMoving();
                    bot->GetMotionMaster()->Clear();
                    bot->RemoveAurasByType(SPELL_AURA_MOUNTED);
                    if (bot->IsSitState())
                        bot->SetStandState(UNIT_STAND_STATE_STAND);
                    altar->Use(bot);
                    st.clickedAt = now;
                    ++st.clicks;
                    BL_LOG_INFO("playerbots", "BotLife {}: map 229 used the Blackrock Altar (click {})", bot->GetName(), st.clicks);
                }
                return true;
            }
        }
    }
    // the running event of the seven comes before a walk to a quest NPC
    if (bot->GetMapId() == BRD_MAP)
        if (InstanceScript* script = bot->GetInstanceScript())
            if (script->GetData(BRD_DATA_TOMB_OF_SEVEN) == IN_PROGRESS && BrdTombTick(botAI, t, now, false))
                return true;
    // the quests of the dungeon - taken from the NPCs at the entrance, handed in at the end
    if (bot->IsAlive() && !bot->IsInCombat())
    {
        auto npcsIt = s_dungeonQuestNpcs.find(bot->GetMapId());
        if (npcsIt != s_dungeonQuestNpcs.end())
        {
            // (a map is updated by any worker thread: one shared table, under a lock)
            static std::mutex s_questRunsLock;
            static std::map<std::pair<uint64, uint32>, DungeonQuestRun> s_questRuns;
            std::lock_guard<std::mutex> questRunsGuard(s_questRunsLock);
            if (s_questRuns.size() > 2000)
                s_questRuns.clear();
            DungeonQuestRun& run = s_questRuns[{ bot->GetGUID().GetCounter(), bot->GetInstanceId() }];
            Map* qmap = bot->GetMap();
            std::vector<Player*> members;
            if (Group* group = bot->GetGroup())
                for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                    if (Player* member = ref->GetSource())
                        if (member->GetMap() == qmap && member->IsAlive() && !member->IsInCombat() && GET_PLAYERBOT_AI(member))
                            members.push_back(member);
            // what this NPC has for the party: hand-ins or quests to take (1)
            auto worth = [&](uint32 entry) -> uint32
            {
                uint32 best = 0;
                for (Player* m : members)
                {
                    if (TakesQuestOf(m, entry))
                        return 2;
                    if (ActiveQuestCount(m) >= MAX_QUEST_LOG_SIZE - 1)
                        continue;
                    for (uint32 questId : sObjectMgr->GetCreatureQuestRelations(entry))
                    {
                        Quest const* q = sObjectMgr->GetQuestTemplate(questId);
                        if (q && m->GetQuestStatus(questId) == QUEST_STATUS_NONE && (q->GetQuestLevel() <= 0 || q->GetQuestLevel() <= int32(m->GetLevel()) + 3)
                            && m->CanTakeQuest(q, false) && m->CanAddQuest(q, false))
                            best = 1;
                    }
                }
                return best;
            };
            // at it: every member near hands in and takes
            auto talk = [&](Creature* npc)
            {
                uint32 taken = 0, handed = 0;
                for (Player* m : members)
                {
                    if (m->GetExactDist(npc) > 40.0f)
                        continue;
                    for (uint32 questId : sObjectMgr->GetCreatureQuestInvolvedRelations(npc->GetEntry()))
                        if (m->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE && TurnIn(m, npc, questId))
                            ++handed;
                    for (uint32 questId : sObjectMgr->GetCreatureQuestRelations(npc->GetEntry()))
                    {
                        Quest const* q = sObjectMgr->GetQuestTemplate(questId);
                        if (!q || ActiveQuestCount(m) >= MAX_QUEST_LOG_SIZE - 1 || m->GetQuestStatus(questId) != QUEST_STATUS_NONE
                            || (q->GetQuestLevel() > 0 && q->GetQuestLevel() > int32(m->GetLevel()) + 3)
                            || !m->CanTakeQuest(q, false) || !m->CanAddQuest(q, false))
                            continue;
                        m->AddQuestAndCheckCompletion(q, npc);
                        if (m->GetQuestStatus(questId) != QUEST_STATUS_NONE)
                            ++taken;
                    }
                }
                BL_LOG_INFO("playerbots", "BotLife {}: dungeon quests at {} ({}) in map {}: {} taken, {} handed in", bot->GetName(), npc->GetName(),
                    npc->GetEntry(), qmap->GetId(), taken, handed);
            };
            bool const start = t.dungeonKills == 0;
            if (run.walkTo)
            {
                if (t.dungeonPausedAt > run.walkSince)   // the player kept the lead from going on: the walk starts again
                    run.walkSince = t.dungeonPausedAt;
                Creature* npc = SpawnCreature(qmap, run.walkTo);
                if (!npc && now - run.walkSince < 15000)
                    return true;   // (part 2: set down at its spawn point - its grid is loading)
                bool const reached = npc && (bot->GetExactDist(npc) <= INTERACTION_DISTANCE
                    || (bot->GetExactDist2d(npc) <= INTERACTION_DISTANCE && std::fabs(bot->GetPositionZ() - npc->GetPositionZ()) < 12.0f));
                if (!npc || !npc->IsAlive() || reached || now - run.walkSince > 30000)
                {
                    if (npc && npc->IsAlive() && reached)
                        talk(npc);
                    (t.dungeonDone ? run.handInVisited : run.visited).insert(run.walkTo);   // (part 3)
                    run.walkTo = 0;
                    if (bot->isMoving())
                        bot->StopMoving();
                }
                else
                {
                    if (!bot->isMoving() || now - t.lastMoveOrder > 2500)
                    {
                        // Archmage Angela Dosantos stands past the Service Entrance Gate
                        PathGenerator walk(bot);
                        walk.CalculatePath(npc->GetPositionX(), npc->GetPositionY(), npc->GetPositionZ(), false);
                        OpenPlayerDoorOnPath(bot, walk);
                        bot->GetMotionMaster()->MovePoint(0, npc->GetPositionX(), npc->GetPositionY(), npc->GetPositionZ(), true);
                        t.lastMoveOrder = now;
                    }
                    return true;
                }
            }
            else if (now >= run.nextScan)
            {
                run.nextScan = now + 5000;
                Creature* pick = nullptr;
                float pickDist = 0.0f;
                std::set<uint32> const& seen = t.dungeonDone ? run.handInVisited : run.visited;   // (part 3)
                for (DungeonQuestNpc const& qn : npcsIt->second)
                {
                    if (seen.count(qn.spawnId) || OutsideWing(t.dungeonWingArea, t.dungeonWingList, qn.spawnId, qn.area))
                        continue;
                    Creature* npc = SpawnCreature(qmap, qn.spawnId);
                    if (!npc || !npc->IsAlive() || npc->IsHostileTo(bot) || npc->IsInCombat())
                        continue;
                    float const d = bot->GetExactDist(npc);
                    uint32 const w = (d <= (start ? 70.0f : 30.0f) || t.dungeonDone) ? worth(npc->GetEntry()) : 0;
                    // at the end only for hand-ins
                    if (!w || (t.dungeonDone && w < 2 && d > 30.0f))
                        continue;
                    if (!pick || d < pickDist)
                    {
                        pick = npc;
                        pickDist = d;
                    }
                }
                if (pick)
                {
                    if (pickDist > 60.0f && t.dungeonDone && !RealPlayerNear(bot, 100000.0f))
                    {
                        // the end of the run, nobody watching: the party is set down next to the NPC
                        for (Player* m : members)
                            QueueTeleport(m, qmap->GetId(), pick->GetPositionX() + frand(-2.0f, 2.0f), pick->GetPositionY() + frand(-2.0f, 2.0f),
                                pick->GetPositionZ() + 0.5f, pick->GetOrientation());
                        BL_LOG_INFO("playerbots", "BotLife {}: sets the party down at quest NPC {} ({}) in map {} to hand in", bot->GetName(),
                            pick->GetName(), pick->GetEntry(), qmap->GetId());
                    }
                    else if (pickDist > 60.0f && t.dungeonDone)
                    {
                        run.handInVisited.insert(pick->GetSpawnId());   // too far with a real player around: left to the player
                        pick = nullptr;
                    }
                    if (pick)
                    {
                        run.walkTo = pick->GetSpawnId();
                        run.walkSince = now;
                        return true;
                    }
                }
                // (part 2) the end of the run: a quest NPC whose grid is no longer loaded counts by its spawn point
                if (!pick && t.dungeonDone && !RealPlayerNear(bot, 100000.0f))
                {
                    DungeonQuestNpc const* far = nullptr;
                    float farDist = 0.0f;
                    for (DungeonQuestNpc const& qn : npcsIt->second)
                    {
                        if (run.handInVisited.count(qn.spawnId) || SpawnCreature(qmap, qn.spawnId) || worth(qn.entry) < 2)
                            continue;
                        float const d = bot->GetExactDist(qn.x, qn.y, qn.z);
                        if (!far || d < farDist)
                        {
                            far = &qn;
                            farDist = d;
                        }
                    }
                    if (far)
                    {
                        for (Player* m : members)
                            QueueTeleport(m, qmap->GetId(), far->x + frand(-2.0f, 2.0f), far->y + frand(-2.0f, 2.0f), far->z + 0.5f, bot->GetOrientation());
                        BL_LOG_INFO("playerbots", "BotLife {}: sets the party down at the spawn of quest NPC {} (not loaded) in map {} to hand in",
                            bot->GetName(), far->entry, qmap->GetId());
                        run.walkTo = far->spawnId;
                        run.walkSince = now;
                        return true;
                    }
                }
            }
        }
    }
    if (t.dungeonDone)
        return false;

    // a lead that ended up beside the navmesh (a jump or a fall) gets "no path" for every target and skipped
    // whole bosses that way. After 3 s it goes back to where it last stood on the mesh (or to a member that stands on it):
    // on foot when that is close, level and in sight, else with the same queued teleport the unstuck code uses. Only the
    // lead bot moves, so this also applies with a real player in the group. At most MESH_RECOVERIES times per run.
    static constexpr uint8 MESH_RECOVERIES = 6;
    if (bot->IsAlive() && !bot->GetTransport() && !bot->GetVehicle() && !bot->IsBeingTeleported()
        && (t.offMeshSince || now >= t.meshCheckAt))
    {
        t.meshCheckAt = now + 1000;
        bool const fell = FellBelowFloor(bot, t);
        if (!fell && !OffNavMesh(bot))
        {
            t.offMeshSince = 0;
            t.meshWalked = false;
            // a bot does not fall: after a set-back it stands 0.5 yd above the stored point. Storing that position again
            // raised the point with every set-back, so a new point needs a step aside or downwards
            // without a target it is not known yet whether a drop of 20 yards belongs to the way: keep the point above till then
            bool const dropped = t.meshInstance == bot->GetInstanceId() && !t.hasDest && t.meshZ - bot->GetPositionZ() >= 20.0f
                && bot->GetExactDist2d(t.meshX, t.meshY) <= 60.0f;
            if (!dropped && (t.meshInstance != bot->GetInstanceId() || bot->GetExactDist2d(t.meshX, t.meshY) > 2.0f
                || bot->GetPositionZ() < t.meshZ))
            {
                t.meshInstance = bot->GetInstanceId();
                t.meshX = bot->GetPositionX();
                t.meshY = bot->GetPositionY();
                t.meshZ = bot->GetPositionZ();
            }
        }
        else
        {
            bool found = t.meshInstance && t.meshInstance == bot->GetInstanceId();
            float x = t.meshX, y = t.meshY, z = t.meshZ;
            if (!found)
                if (Group* group = bot->GetGroup())
                    for (GroupReference* ref = group->GetFirstMember(); ref && !found; ref = ref->next())
                        if (Player* member = ref->GetSource())
                            if (member != bot && member->IsAlive() && member->IsInWorld() && member->FindMap() == bot->FindMap()
                                && !OffNavMesh(member))
                            {
                                x = member->GetPositionX();
                                y = member->GetPositionY();
                                z = member->GetPositionZ();
                                found = true;
                            }
            if (found && t.meshRecoveries < MESH_RECOVERIES)
            {
                if (!t.offMeshSince)
                    t.offMeshSince = now;
                else if (now - t.offMeshSince >= 3000)
                {
                    t.offMeshSince = now;
                    bool const walk = !t.meshWalked && std::fabs(z - bot->GetPositionZ()) <= 3.0f
                        && bot->GetExactDist2d(x, y) <= 20.0f && bot->IsWithinLOS(x, y, z + 2.0f);
                    BL_LOG_INFO("playerbots", "BotLife {}: map {} lead is {} at {:.0f} {:.0f} {:.0f}, {} to {:.0f} {:.0f} {:.0f}",
                        bot->GetName(), bot->GetMapId(), fell ? "below the floor" : "off the navmesh", bot->GetPositionX(), bot->GetPositionY(),
                        bot->GetPositionZ(), walk ? "walks back" : "is set back", x, y, z);
                    if (walk)
                    {
                        t.meshWalked = true;
                        bot->GetMotionMaster()->MovePoint(0, x, y, z, false);
                    }
                    else
                    {
                        t.meshWalked = false;
                        ++t.meshRecoveries;
                        // set back twice on the way to the same trash: the way there leaves the navmesh, another target
                        if (t.dungeonTarget && t.dungeonTarget == t.meshTarget)
                            SkipDungeonTrash(bot, t, "off mesh");
                        t.meshTarget = t.dungeonTarget;
                        bot->StopMoving();
                        QueueTeleport(bot, bot->GetMapId(), x, y, z + 0.5f, bot->GetOrientation());
                        Count(BLC_UNSTUCK);
                    }
                    t.hasDest = false;
                    t.path.clear();
                }
                t.dungeonEngageSince = 0;
                t.lastProgressCheck = 0;
                return true;
            }
            // The set-backs are used up: the point it goes back to is no good (a loose piece of navmesh beside a drop). Not on without a
            // navmesh, that ended in falls through the world: to a member with a way to the entrance, a real player first, else to the
            // entrance itself. At most three times per run and not out of a fight of the group.
            if (t.meshRecoveries >= MESH_RECOVERIES && t.meshRescues < 3)
            {
                Player* anchor = nullptr;
                bool fights = bot->IsInCombat();
                if (Group* group = bot->GetGroup())
                    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                    {
                        Player* member = ref->GetSource();
                        if (!member || member == bot || !member->IsInWorld() || member->FindMap() != bot->FindMap() || !member->IsAlive())
                            continue;
                        fights = fights || member->IsInCombat();
                        bool const real = member->GetSession() && !member->GetSession()->IsBot();
                        if ((!anchor || real) && !member->IsFlying() && !member->IsFalling() && !OffNavMesh(member) && WalksToEntrance(member))
                            anchor = member;
                    }
                AreaTriggerStruct const* in = sObjectMgr->GetMapEntranceTrigger(bot->GetMapId());
                if (!fights && (anchor || (in && in->target_mapId == bot->GetMapId())))
                {
                    ++t.meshRescues;
                    BL_LOG_INFO("playerbots", "BotLife {}: map {} lead is still off the navmesh at {:.0f} {:.0f} {:.0f} after {} set-backs, brought to {}",
                        bot->GetName(), bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), uint32(t.meshRecoveries),
                        anchor ? anchor->GetName() : std::string("the entrance"));
                    SkipDungeonTrash(bot, t, "off mesh");
                    t.meshRecoveries = 0;
                    t.meshInstance = 0;   // the stored point is the bad one
                    t.meshTarget = 0;
                    t.offMeshSince = 0;
                    t.hasDest = false;
                    t.path.clear();
                    bot->StopMoving();
                    if (anchor)
                        QueueTeleport(bot, bot->GetMapId(), anchor->GetPositionX(), anchor->GetPositionY(), anchor->GetPositionZ() + 0.5f, anchor->GetOrientation());
                    else
                        QueueTeleport(bot, bot->GetMapId(), in->target_X, in->target_Y, in->target_Z + 0.5f, in->target_Orientation);
                    Count(BLC_UNSTUCK);
                    return true;
                }
            }
            t.offMeshSince = 0;   // nowhere to go back to: carry on, bosses are still not skipped for "no path"
        }
    }

    if (LeadBackToShore(bot, t, now))
        return true;

    // wait for the group: members far behind, resting, looting, or dead (the world thread resurrects them);
    // waiting does not count against the target / pull timeouts
    bool wait = PartyLeaderWait(bot, t, now);
    if (!wait)
        if (Group* group = bot->GetGroup())
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* member = ref->GetSource())
                    // also for a real player who lies dead on this map and has not released: the healer's own
                    // resurrection needs the group to stay; a player who released is not waited for here
                    if (member != bot && !member->IsAlive() && now - t.lastCombat < 60000 && member->GetSession()
                        && (member->GetSession()->IsBot()
                            || (member->FindMap() == bot->FindMap() && member->getDeathState() == DeathState::CORPSE
                                && !member->HasAuraType(SPELL_AURA_GHOST))))
                    {
                        if (bot->isMoving())
                            bot->StopMoving();
                        wait = true;
                        break;
                    }
    uint32 tickDelta = t.dungeonLastTick ? std::min<uint32>(now - t.dungeonLastTick, 2000) : 0;
    t.dungeonLastTick = now;
    if (wait)
    {
        t.dungeonEngageSince = 0;
        // the stall clock of the walk (Travel: no new best distance for 4 minutes) kept running while the lead stood still
        // for its group, so the first step after a long wait gave the target up as "unreachable". The clock starts again after the wait.
        t.lastProgressCheck = 0;
        // nor against the progress limit: after a long hold for a real player every far trash target was
        // given up as "no progress" the moment the lead went on
        // adding the tick is not enough for a real player: fights and loot that end in such a wait are only
        // checked after it, and the target was dropped the moment the lead went on. The clock starts again; the walking
        // limit (dungeonTargetActive) is not reset and still gives up a target that cannot be reached.
        if (t.dungeonTargetSince)
            t.dungeonTargetSince = (t.realWaitSince || t.realWalkBack) ? now : t.dungeonTargetSince + tickDelta;
        return true;
    }
    t.dungeonTargetActive += tickDelta;
    if (t.dungeonBosses != t.dungeonBossSeen)   // time of the last boss kill
    {
        t.dungeonBossSeen = t.dungeonBosses;
        t.dungeonBossSince = now;
        t.dungeonBossKills = t.dungeonKills;
        // the hops count per boss: Commander Ri'mok took what was left of them, and Raigonn behind him was given up without one
        t.dungeonDynPicks.erase(0xFFFFFFFFu);
    }

    Map* map = bot->GetMap();
    auto spawnsIt = _instanceSpawns.find(map->GetId());
    if (spawnsIt == _instanceSpawns.end())
    {
        t.dungeonDone = true;
        return false;
    }
    uint32 diffBit = 1u << uint32(map->GetDifficulty());

    // a boss on a part of the map the navmesh does not connect (Lord Serpentis and Verdan on their ledge
    // in Wailing Caverns, Lord Godfrey in Shadowfang Keep). With no real player in the instance the party is set down
    // about 15 yards from the boss, on its own part of the map, at most BotLifeBossHopLimit times per boss (the count is kept in
    // dungeonDynPicks under a key no creature has).
    auto hopToBoss = [&](Creature* boss) -> bool
    {
        static constexpr uint32 BOSS_HOP_KEY = 0xFFFFFFFFu;
        if (!boss || !boss->IsAlive() || !bot->IsValidAttackTarget(boss) || RealPlayerNear(bot, 100000.0f))
            return false;
        uint32& hops = t.dungeonDynPicks[BOSS_HOP_KEY];
        if (hops >= BotLifeBossHopLimit(map->GetId()))
            return false;
        ++hops;
        float x = boss->GetPositionX(), y = boss->GetPositionY(), z = boss->GetPositionZ();
        PathGenerator path(boss);
        path.CalculatePath(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), false);
        Movement::PointsArray const& points = path.GetPath();
        if ((path.GetPathType() & (PATHFIND_NORMAL | PATHFIND_INCOMPLETE)) && !(path.GetPathType() & PATHFIND_NOT_USING_PATH))
        {
            // 15 yards along the boss's path towards the party
            float walked = 0.0f;
            for (size_t i = 1; i < points.size(); ++i)
            {
                float const seg = (points[i] - points[i - 1]).length();
                if (seg > 0.0f && walked + seg >= 15.0f)
                {
                    G3D::Vector3 const p = points[i - 1] + (points[i] - points[i - 1]) * ((15.0f - walked) / seg);
                    x = p.x;
                    y = p.y;
                    z = p.z;
                    break;
                }
                walked += seg;
                x = points[i].x;
                y = points[i].y;
                z = points[i].z;
            }
        }
        else
        {
            // no path from the boss either: 5 yards from it towards the party, on the ground there
            float const angle = boss->GetAngle(bot);
            x = boss->GetPositionX() + std::cos(angle) * 5.0f;
            y = boss->GetPositionY() + std::sin(angle) * 5.0f;
            float const ground = map->GetHeight(boss->GetPhaseMask(), x, y, boss->GetPositionZ() + 3.0f, true, 10.0f);
            z = ground > INVALID_HEIGHT ? ground : boss->GetPositionZ();
        }
        // on shelled ground the lead would walk off again at once, and the hop is lost
        if (BotLifeShelledGround(map->GetId(), x, y, z))
            BotLifeBossSetDown(boss->GetEntry(), x, y, z);
        float const o = std::atan2(boss->GetPositionY() - y, boss->GetPositionX() - x);
        BL_LOG_INFO("playerbots", "BotLife {}: map {} sets the party down at boss {} ({}): no path from {:.0f} {:.0f} {:.0f}, now at {:.0f} {:.0f} {:.0f} ({:.0f} yd from it)",
            bot->GetName(), map->GetId(), boss->GetName(), boss->GetEntry(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
            x, y, z, boss->GetExactDist(x, y, z));
        if (Group* group = bot->GetGroup())
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* member = ref->GetSource())
                    if (member->GetMap() == map && member->IsAlive())
                        QueueTeleport(member, map->GetId(), x + frand(-2.0f, 2.0f), y + frand(-2.0f, 2.0f), z + 0.5f, o);
        t.hasDest = false;
        t.path.clear();
        Count(BLC_UNSTUCK);
        return true;
    };

    // a boss whose grid is not loaded (far away): the party is set down at its spawn point, same rules
    auto hopToSpawn = [&](BotLifeInstanceSpawn const& s) -> bool
    {
        if (RealPlayerNear(bot, 100000.0f))
            return false;
        uint32& hops = t.dungeonDynPicks[0xFFFFFFFFu];
        if (hops >= BotLifeBossHopLimit(map->GetId()))
            return false;
        ++hops;
        float x = s.x, y = s.y, z = s.z;
        float o = std::atan2(s.y - bot->GetPositionY(), s.x - bot->GetPositionX());
        if (BotLifeShelledGround(map->GetId(), x, y, z) && BotLifeBossSetDown(s.entry, x, y, z))
            o = std::atan2(s.y - y, s.x - x);
        BL_LOG_INFO("playerbots", "BotLife {}: map {} sets the party down at the spawn of boss {} (not loaded): no path from {:.0f} {:.0f} {:.0f}",
            bot->GetName(), map->GetId(), s.entry, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        if (Group* group = bot->GetGroup())
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* member = ref->GetSource())
                    if (member->GetMap() == map && member->IsAlive())
                        QueueTeleport(member, map->GetId(), x + frand(-2.0f, 2.0f), y + frand(-2.0f, 2.0f), z + 0.5f, o);
        t.hasDest = false;
        t.path.clear();
        Count(BLC_UNSTUCK);
        return true;
    };

    // inside the tomb the event comes first: the targets behind the shut exit would only leave the lead waiting
    if (BrdTombTick(botAI, t, now, false))
        return true;
    // a door NPC whose boss is down: ask him before the next pull
    if (DoorNpcTick(botAI, t, now))
        return true;
    // the objects that open the way to the next boss
    if (BossObjectTick(botAI, t, now))
        return true;
    // an altar was clicked: wait for its boss
    if (AltarBossTick(t, bot, now))
        return true;
    // a scripted stretch on the way to the next boss comes before the trash elsewhere
    if (AdvanceTick(botAI, t, now))
        return true;
    // he comes running when Halycon is dead and is gone after five minutes
    if (LbrsGizrulTick(botAI, t, now))
        return true;
    // in the Grim Guzzler its back door comes first
    if (BrdBarTick(botAI, t, now, false))
        return true;
    // while the portal of Medivh opens, the rifts come before the wildlife of the swamp
    if (BlackMorassTick(botAI, t, now, tickDelta))
        return true;
    // in the Lyceum the braziers come first: the targets behind the two doors would only leave the lead waiting
    if (BrdLyceumTick(botAI, t, now, false))
        return true;

    // keep the current target while it is valid
    BotLifeInstanceSpawn const* current = nullptr;
    Creature* creature = nullptr;
    if (t.dungeonTarget && t.dungeonGateTarget)
    {
        // a kill-gate mob stays the target until it is dead (evading or skipped earlier does not matter)
        auto gateSpawns = _gateSpawns.find(map->GetId());
        if (gateSpawns != _gateSpawns.end())
            for (BotLifeInstanceSpawn const& s : gateSpawns->second)
                if (s.spawnId == t.dungeonTarget)
                {
                    current = &s;
                    break;
                }
        creature = current ? SpawnCreature(map, current->spawnId) : nullptr;
        if (!creature || !creature->IsAlive() || t.dungeonGateSkip.count(t.dungeonTarget)
            || creature->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE))
            current = nullptr;
        else if (t.dungeonTargetActive > DUNGEON_TARGET_TIMEOUT)
        {
            SkipDungeonTarget(bot, t, "gate target timeout");
            current = nullptr;
        }
        if (!current)
            creature = nullptr;
    }
    else if (t.dungeonTarget)
    {
        for (BotLifeInstanceSpawn const& s : spawnsIt->second)
            if (s.spawnId == t.dungeonTarget)
            {
                current = &s;
                break;
            }
        if (!current || !DungeonTargetValid(bot, t, *current, diffBit, creature))
            current = nullptr;
        else if (t.dungeonTargetActive > DUNGEON_TARGET_TIMEOUT)
        {
            // a boss the party does not get to on foot in time: the hop of an unreachable boss first
            if (current->boss && (creature ? hopToBoss(creature) : hopToSpawn(*current)))
                t.dungeonTargetActive = 0;
            else
            {
                SkipDungeonTarget(bot, t, "target timeout");
                current = nullptr;
            }
        }
        // the 120 s above do not count fights, so a far target on a ledge was followed for 4-7 minutes (Wicked
        // Grotto). Trash only: nobody fighting, still out of reach and no 10 yd closer for that long means it is given up. Fights
        // and loot on the way used to count from the pick: the target was dropped the moment a boss fight ended.
        else if (!current->boss)
        {
            float const left = bot->GetExactDist(creature ? creature->GetPositionX() : current->x,
                creature ? creature->GetPositionY() : current->y, creature ? creature->GetPositionZ() : current->z);
            if (left < t.dungeonTargetBest - 10.0f)
            {
                t.dungeonTargetBest = left;
                t.dungeonTargetSince = now;
            }
            else if (now - t.dungeonTargetSince > DUNGEON_TARGET_WALLCLOCK && left > 60.0f && !bot->IsInCombat()
                && (!creature || !creature->IsInCombat()))
            {
                SkipDungeonTarget(bot, t, "no progress");
                current = nullptr;
            }
        }
    }

    if (!current)
    {
        t.dungeonTarget = 0;
        t.dungeonGateTarget = false;
        t.dungeonEngageSince = 0;
        bool hasBoss = false, bossLeft = false;
        std::vector<std::tuple<float, BotLifeInstanceSpawn const*, Creature*>> candidates;
        for (BotLifeInstanceSpawn const& s : spawnsIt->second)
        {
            if (s.boss && (s.spawnMask & diffBit) && !OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))   // spawnMask 0 is never loaded by the core
                hasBoss = true;
            Creature* c = nullptr;
            if (!DungeonTargetValid(bot, t, s, diffBit, c))
                continue;
            if (s.boss)
                bossLeft = true;
            if (BarthilasRuns(bot, s.entry))   // still counts as a boss left
                continue;
            if (s.boss && BossWaitsForEvent(bot, t, s.entry))   // the event NPC first (TryEventGossip), then the boss
                continue;
            if (c && IsAvoidedTarget(bot, c))   // left alone for now, still counts as a boss left
                continue;
            // a patrol that walked more than 60 yd from its home is no pull target (the leader chased it out of the instance)
            if (!s.boss && c && !c->IsInCombat() && c->GetExactDist(c->GetHomePosition()) > 60.0f)
                continue;
            float x = c ? c->GetPositionX() : s.x, y = c ? c->GetPositionY() : s.y, z = c ? c->GetPositionZ() : s.z;
            float dx = bot->GetPositionX() - x, dy = bot->GetPositionY() - y, dz = (bot->GetPositionZ() - z) * 3.0f;
            candidates.emplace_back(dx * dx + dy * dy + dz * dz, &s, c);
        }
        std::sort(candidates.begin(), candidates.end(), [](auto const& a, auto const& b) { return std::get<0>(a) < std::get<0>(b); });
        // a boss is only taken when no boss with a lower encounter index is still to be fought (TJS: Liu Flameheart
        // before Wise Mari / Lorewalker, Deadmines). A boss without an index, or one that is skipped / dead / not attackable,
        // is no longer in the list, so it never blocks the run.
        {
            auto orderOf = [&](BotLifeInstanceSpawn const* s, Creature const* c) -> uint32
            {
                if (!s->boss)
                {
                    // trash that starts an encounter waits for the bosses before that encounter
                    for (BotLifeEncounterStarter const& st : s_encounterStarters)
                        if (st.mapId == map->GetId() && st.spawnId == s->spawnId)
                        {
                            auto o = s_bossOrder.find(std::make_pair(st.mapId, st.bossEntry));
                            return o != s_bossOrder.end() ? o->second : 0xFFFFFFFFu;
                        }
                    return 0xFFFFFFFFu;
                }
                // a boss that rose after a trigger (a player used the Shrine of the Soulflayer: Avatar of Hakkar, encounter index 7)
                // is not held back by the bosses with a lower index: the bots stood 4 minutes at the wardens (index 1-6) while the Avatar was up
                {
                    std::lock_guard<std::mutex> lock(s_risenBossesLock);
                    bool const risen = s_risenBosses.count(s->spawnId) != 0;
                    // a boss that is not there yet holds no other boss back: its grid is loaded and it has not spawned, or it
                    // comes by an event (the Avatar of Hakkar, 8443, waits hidden for the shrine, also before its grid is loaded)
                    if (!c && (risen || s->entry == 8443 || map->IsGridLoaded(s->x, s->y)))
                        return 0xFFFFFFFFu;
                    if (risen)
                        return 0;
                }
                auto o = s_bossOrder.find(std::make_pair(map->GetId(), s->entry));
                return o != s_bossOrder.end() ? o->second : 0xFFFFFFFFu;
            };
            uint32 firstBoss = 0xFFFFFFFFu;
            for (auto const& cand : candidates)   // a boss that gave up and did not die holds back no other
                if (!std::get<1>(cand)->boss || !BossHasYielded(map, std::get<1>(cand)->entry, std::get<2>(cand), bot))
                    firstBoss = std::min(firstBoss, orderOf(std::get<1>(cand), std::get<2>(cand)));
            if (firstBoss != 0xFFFFFFFFu)
                candidates.erase(std::remove_if(candidates.begin(), candidates.end(), [&](auto const& cand)
                    { uint32 const o = orderOf(std::get<1>(cand), std::get<2>(cand)); return o != 0xFFFFFFFFu && o > firstBoss; }), candidates.end());
        }
        // a run that already skipped many empty spawns (End Time: 70-100 'nothing at spawn') takes the creatures
        // that really exist first - a spawn of another timeline is not worth the walk
        if (t.dungeonSkip.size() >= 12)
            std::stable_partition(candidates.begin(), candidates.end(), [](auto const& a) { return std::get<2>(a) != nullptr; });
        // a boss is down and no other one for 8 minutes: the last boss of the dungeon goes before all trash, the
        // party walked past him to far targets and the run ended partial. Only if he is still a candidate (boss order).
        BotLifeInstanceSpawn const* finalFirst = nullptr;
        if (t.dungeonBosses && now - t.dungeonBossSince > DUNGEON_FINAL_FIRST)
        {
            auto fb = s_finalBoss.find(t.dungeonLfgId);
            if (fb != s_finalBoss.end())
                for (auto it = candidates.begin(); it != candidates.end(); ++it)
                    if (std::get<1>(*it)->boss && std::get<1>(*it)->entry == fb->second)
                    {
                        finalFirst = std::get<1>(*it);
                        std::rotate(candidates.begin(), it, it + 1);
                        break;
                    }
        }
        // BossFirstKills: 40 kills since the last boss, or since the start - nearest-first kept picking trash all over the map: Dire
        // Maul ended "stuck with no boss" after 18 minutes, Gnomeregan with 1 of 4 bosses after 138 more kills in 25 minutes. The
        // bosses still in the list are tried ahead of the trash, as extra entries: one without a usable path is passed over without
        // skip or hop and keeps its normal turn.
        size_t bossEarly = 0;
        // three targets in a row given up on one spot: the lead is cut off there, every other one would cost it another minute. The
        // bosses go first then, and without a path the party is set down at one (as at every boss where that is the rule)
        // With no hop left it is the other way round: a boss would only be given up from here, so the trash goes first.
        bool const canHop = t.dungeonDynPicks[0xFFFFFFFFu] < BotLifeBossHopLimit(map->GetId()) && !RealPlayerNear(bot, 100000.0f);
        bool const stuckHere = t.stuckSkips && bot->GetExactDist2d(t.stuckX, t.stuckY) < 5.0f;
        bool const cutOff = stuckHere && canHop && t.stuckSkips >= 3;
        bool const hopEarly = cutOff || (t.dungeonBosses && BotLifeBossesByHop(bot->GetMapId()));
        if (stuckHere && !canHop)
            std::stable_partition(candidates.begin(), candidates.end(), [](auto const& a) { return !std::get<1>(a)->boss; });
        else if (cutOff || BossesFirst(bot->GetMapId(), t))
        {
            auto bosses = candidates;
            bosses.erase(std::remove_if(bosses.begin(), bosses.end(), [&](auto const& a)
                { return !std::get<1>(a)->boss || (!canHop && t.bossLater.count(std::get<1>(a)->spawnId)); }), bosses.end());
            bossEarly = bosses.size();
            candidates.insert(candidates.begin(), bosses.begin(), bosses.end());
        }
        size_t candIndex = 0;
        // nearest one the navmesh can actually reach (floors above / below are close but far away on foot)
        uint32 tried = 0;
        uint32 doorBlocked = 0;
        uint32 doorUntested = 0;
        for (auto const& cand : candidates)
        {
            BotLifeInstanceSpawn const* s = std::get<1>(cand);
            Creature* c = std::get<2>(cand);
            bool const early = candIndex++ < bossEarly;
            float x = c ? c->GetPositionX() : s->x, y = c ? c->GetPositionY() : s->y, z = c ? c->GetPositionZ() : s->z;
            if (s->boss && UbrsStadiumPending(bot, s->entry))
            {
                x = UBRS_HOLD_X;
                y = UBRS_HOLD_Y;
                z = UBRS_HOLD_Z;
            }
            // Shado-Pan Monastery: sixteen Shado-Pan Ambushers wait on the roofs round the first courtyard, 30
            // yards up (z 797), until they jump down on the party. No path leads up there, but a partial path that ends below
            // one of them counts as closer, so the leader took them as targets, stood below one until the walk was given up and
            // went on to the next; engaging one from below took it straight up through the air onto the roof, and from there it
            // came down on the other side of the wall, in the court of Taran Zhu and the hall of the Hatred, with Master
            // Snowdrift and the Sha of Violence still to do; hardly any of those runs was completed. An Ambusher
            // that is still up there is no target; once it has come down it is one again.
            if (bot->GetMapId() == 959 && s->entry == 59752 && z > bot->GetPositionZ() + 15.0f)
                continue;
            // A creature that stands in lava or slime is no pull target: the path ends in the liquid and the party burns there.
            // Blackrock Depths: the twelve Fireguard Destroyers in the lava lake (x 1000-1160, y -240 to -360) were taken one after the other.
            // A boss is still fought.
            if (!s->boss && (bot->GetMap()->GetLiquidStatus(bot->GetPhaseMask(), x, y, z, MAP_LIQUID_TYPE_MAGMA | MAP_LIQUID_TYPE_SLIME,
                nullptr, bot->GetCollisionHeight()) & MAP_LIQUID_STATUS_IN_CONTACT))
            {
                t.dungeonTarget = s->spawnId;
                SkipDungeonTarget(bot, t, "in lava or slime");
                t.dungeonTarget = 0;
                continue;
            }
            // 12, not 6: Wicked Grotto has 8 Vile Larvae on a cut-off island next to each other (324816-324823); the 7th was taken
            // untested, the party walked 8 minutes round the island to it (target timeout) and the run ended partial before Lord Vyletongue
            if (++tried > 12)
            {
                // once a door has held a target back, the pick that is not tested any more must not lie behind it
                // either (Deadmines: the first six were behind the Foundry Door, the seventh was taken untested and the
                // leader stood in front of the door until it timed out - the kill-gate never came)
                if (doorBlocked)
                {
                    if (++doorUntested > 40)
                        break;   // that many behind the door: the kill-gate or the wait below
                    PathGenerator untested(bot);
                    untested.CalculatePath(x, y, z, false);
                    if (GameObject* door = ClosedDoorOnPath(bot, untested))
                    {
                        if (IsDeadEndDoor(door))
                        {
                            t.dungeonTarget = s->spawnId;
                            SkipDungeonTarget(bot, t, "behind a locked door");
                            t.dungeonTarget = 0;
                            continue;
                        }
                        ++doorBlocked;
                        continue;
                    }
                }
                current = s;   // stop testing paths, the stuck detection handles the rest
                creature = c;
                break;
            }
            PathGenerator path(bot);
            CalculateDungeonPath(path, x, y, z);
            G3D::Vector3 const end = !s->boss && bot->GetMapId() == BRD_MAP ? PartialPathEnd(path) : path.GetActualEndPosition();
            float ex = end.x - x, ey = end.y - y, ez = end.z - z;
            // a boss far away up a long ramp (Lord Serpentis): the search stops short of it - a partial
            // path that brings the party at least 25 yards closer is taken, the search from there goes on (a real dead
            // end is found by the stuck detection)
            // (part 2: any target, not only a boss)
            bool const closer = (path.GetPathType() & PATHFIND_INCOMPLETE)
                && std::sqrt(ex * ex + ey * ey + ez * ez) + 25.0f < bot->GetExactDist(x, y, z);
            // a partial path that ends within 8 yards of the target is good enough (a mesh seam between the
            // entrance hall and the garden of Scarlet Monastery: the mobs there were skipped as 'no path' while groups loot them)
            bool const nearEnd = (path.GetPathType() & PATHFIND_INCOMPLETE) && ex * ex + ey * ey + ez * ez < 8.0f * 8.0f;
            bool usable = ((path.GetPathType() & PATHFIND_NORMAL) && ex * ex + ey * ey + ez * ez < 12.0f * 12.0f) || closer || nearEnd;
            if (usable && closer && !nearEnd && !s->boss && bot->GetMapId() == BRD_MAP && !PartialPathGoesOn(bot, end, x, y, z))
                usable = false;
            if (usable && PathThroughHarmfulLiquid(bot, path))
            {
                BL_LOG_INFO("playerbots", "BotLife {}: map {} path to spawn {} ({}) runs through lava or slime",
                    bot->GetName(), bot->GetMapId(), s->spawnId, c ? c->GetName() : std::string("not loaded"));
                usable = false;
            }
            // several members died on the shelled ground of the way already: not through it again
            if (usable && s->boss && t.shelledDeaths >= 5 && !GroupHasPlayer(bot) && t.dungeonDynPicks[0xFFFFFFFFu] < BotLifeBossHopLimit(map->GetId())
                && PathOverShelledGround(bot, path))
                usable = false;
            if (usable)
            {
                OpenPlayerDoorOnPath(bot, path);
                // behind a closed door: open what the bots may open, otherwise take the next candidate
                if (GameObject* door = ClosedDoorOnPath(bot, path))
                {
                    if (IsDeadEndDoor(door))   // no wait for a door that nobody opens
                    {
                        if (early)
                            --tried;   // skipped at the normal turn
                        else
                        {
                            t.dungeonTarget = s->spawnId;
                            SkipDungeonTarget(bot, t, "behind a locked door");
                            t.dungeonTarget = 0;
                        }
                        continue;
                    }
                    if (UseDoorOpener(bot, t, door, now) || OpenDoorsNear(bot, 45.0f))
                        return true;
                    if (early)
                        --tried;   // counted at the normal turn
                    else
                        ++doorBlocked;
                    continue;
                }
                if (early)
                    BL_LOG_INFO("playerbots", "BotLife {}: map {} boss spawn {} ({}) goes before the trash, {} kills since the last boss",
                        bot->GetName(), bot->GetMapId(), s->spawnId, s->entry, t.dungeonKills - t.dungeonBossKills);
                current = s;
                creature = c;
                break;
            }
            if (early && hopEarly && (c ? hopToBoss(c) : hopToSpawn(*s)))
            {
                t.stuckSkips = 0;
                current = s;
                creature = c;
                break;
            }
            if (early)
            {
                --tried;   // the extra entry does not count, the normal turn decides about doors, hop and skip
                continue;
            }
            if (OpenDoorsNear(bot, 45.0f))
                return true;   // path may be free now: choose again next update
            if (s->boss && (c ? hopToBoss(c) : hopToSpawn(*s)))
            {
                current = s;
                creature = c;
                break;
            }
            {
                // diagnostics: the first three no path skips of a run (the counter is cleared with the run)
                auto const noPathIt = t.dungeonSkipWhy.find("no path");
                if (noPathIt == t.dungeonSkipWhy.end() || noPathIt->second < 3)
                    BL_LOG_INFO("playerbots", "BotLife {}: map {} no path to spawn {} at {:.0f} {:.0f} {:.0f}: path type 0x{:x}, bot at {:.0f} {:.0f} {:.0f}, end {:.0f} {:.0f} {:.0f} ({:.0f} yd from the spawn)",
                        bot->GetName(), bot->GetMapId(), s->spawnId, x, y, z, uint32(path.GetPathType()),
                        bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), end.x, end.y, end.z, std::sqrt(ex * ex + ey * ey + ez * ez));
            }
            if (s == finalFirst)
                continue;   // tried early only: no skip, the normal order stays open
            if (OffNavMesh(bot))
            {
                // the lead is the problem, not the target: with no start polygon every spawn reads "no path".
                // Give the recovery above a new set of attempts when it had used them up.
                t.meshRecoveries = 0;
                return true;
            }
            t.dungeonTarget = s->spawnId;
            SkipDungeonTarget(bot, t, "no path");
            t.dungeonTarget = 0;
        }
        // every target lies behind a closed door that stays shut: the kill-gate, the unlisted targets, an event or a
        // sealed boss come first (a player kills what opens the door, Deadmines: the Defias Watchers and the Foe Reaper), then
        // the leader waits (5 minutes at most) instead of leaving the dungeon
        // everything left lies behind the shut exit of the tomb: go in and start the event
        if (!current && doorBlocked && (BrdTombTick(botAI, t, now, true) || BrdBarTick(botAI, t, now, true) || BrdLyceumTick(botAI, t, now, true)))
            return true;
        bool doorWait = false;
        if (!current && doorBlocked)
        {
            if (!t.doorBlockedSince)
                t.doorBlockedSince = now;
            if (now - t.doorBlockedSince < 300000)
            {
                thread_local std::unordered_map<ObjectGuid::LowType, uint32> s_doorWaitLog;   // once per 30 s per bot
                uint32& lastDoorLog = s_doorWaitLog[bot->GetGUID().GetCounter()];
                if (now - lastDoorLog > 30000)
                {
                    lastDoorLog = now;
                    BL_LOG_INFO("playerbots", "BotLife: {} dungeon map {}: {} targets lie behind a closed door, kill-gate or wait", bot->GetName(), bot->GetMapId(), doorBlocked);
                }
                doorWait = true;
            }
        }
        else if (current)
            t.doorBlockedSince = 0;
        // all bosses down: the run is done, the leftover trash can stay
        if (current && hasBoss && !bossLeft && t.dungeonBosses)
            current = nullptr;
        // the four Fanglords are dead: not cleared before Mutanus. Muyoh (Disciple of Naralex) at the start
        // gets the gossip and is escorted to Naralex, Mutanus comes during the awakening (Wowhead npc=3654)
        if (!current && WalkToNaralexDisciple(botAI, t, now))
            return true;
        if (!current && BfBroggokTick(botAI, t, now))
            return true;
        // MoP kill-gate - clear the gate mobs so the sealed boss (Ook-Ook and the like) becomes attackable.
        // (before the targets outside the spawn list, or the party spends its time on summoned hoplings.)
        // A target that was not tested, while others lie behind a closed door, may be a long way round: in the Deadmines the
        // leader left the Foundry behind and walked six minutes over the back exit to the harbor. The gate goes first then.
        bool gatePicked = false;
        if (!current || (doorBlocked && tried > 12 && !current->boss))
            if (BotLifeInstanceSpawn const* gate = PickKillGate(bot, t, map, spawnsIt->second, now, creature))
            {
                current = gate;
                gatePicked = true;
                // doorBlockedSince is not reset here: the wait must be able to expire when the gate cannot be reached
                Count(BLC_KILL_GATE);
            }
        // what an encounter summoned, or a boss that opened up during the run, is in no spawn list
        if (!current)
            if (Creature* unlisted = PickUnlistedTarget(bot, t, now, tickDelta))
            {
                if (!EngageUnlistedTarget(botAI, t, unlisted, now))
                {
                    t.dungeonDynSkip.insert(unlisted->GetGUID());
                    t.dungeonDynTarget.Clear();
                }
                t.state = BotLifeState::GO_GRIND;
                return true;
            }
        // nothing to fight - maybe an event has to be started by talking to an NPC first
        // also while targets wait behind a held door: the lever or panel that opens it may be on this side
        if (!current && TryEventGossip(botAI, t, now))
            return true;
        // a boss that is still sealed - walk up to it, many encounters begin when a player comes near
        if (!current && VisitSealedBoss(bot, t, map, diffBit, now, tickDelta))
            return true;
        if (!current && doorWait)   // nothing else to do: the door opens when its boss is down (the boss wakes up in 15 s)
            return true;
        // BotLife: a mandatory boss that is still alive (sealed until an event runs: the Avatar of Hakkar waits for
        // the Shrine of the Soulflayer, the Shade of Eranikus for the Avatar) is no cleared dungeon. Look again (sealed visits
        // and event objects) up to three rounds of 30 s, then the old rule applies so a boss nobody can reach never hangs the run.
        if (!current && hasBoss)
        {
            bool aliveBoss = false;
            for (BotLifeInstanceSpawn const& s : spawnsIt->second)
            {
                if (!s.boss || (!(s.spawnMask & diffBit)) || t.dungeonSkip.count(s.spawnId)
                    || OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))
                    continue;
                Creature* c = SpawnCreature(map, s.spawnId);
                if (c && c->IsAlive() && !c->IsInEvadeMode() && !BossHasYielded(map, s.entry, c, bot))
                {
                    aliveBoss = true;
                    break;
                }
            }
            // a boss that an altar summons has no spawn: while that altar was not used he is still to come. Uldaman ended without
            // Archaedas, with all the other bosses dead and the walk to the first altar given up
            bool altarLeft = false;
            auto const objectsIt = s_eventObjects.find(map->GetId());
            if (objectsIt != s_eventObjects.end() && t.gossipUsed.size() < 5)
                for (BotLifeAltarBoss const& a : s_altarBosses)
                    for (DungeonEventObject const& o : objectsIt->second)
                        if (a.mapId == map->GetId() && a.altar == o.entry && (o.spawnMask & diffBit) && !t.gossipUsed.count(o.guid | 0x80000000u))
                            altarLeft = true;
            aliveBoss = aliveBoss || altarLeft;
            uint32& rounds = t.gossipEmpty[0x3FFFFFF0u + (t.dungeonBosses & 0xF)];   // rounds per boss count
            // a round for the altar lasts at least 30 seconds, a walk to it longer; also the last one, then the run may end
            if (altarLeft && t.altarRoundAt && now - t.altarRoundAt < 30000)
                return true;
            if (aliveBoss && rounds < 3)
            {
                ++rounds;
                t.altarRoundAt = now;
                BL_LOG_INFO("playerbots", "BotLife {}: map {} bosses still alive after the sweep, round {} of 3: sealed boss and event objects again",
                    bot->GetName(), map->GetId(), rounds);
                t.dungeonSealedVisited.clear();
                t.dungeonSealedTarget = 0;
                for (auto it = t.gossipEmpty.begin(); it != t.gossipEmpty.end();)   // event objects given up earlier: again
                    it = (((it->first & 0xE0000000u) == 0x20000000u && it->first < 0x3FFFFFF0u)
                        || (altarLeft && (it->first & 0xC0000000u) == 0xC0000000u)) ? t.gossipEmpty.erase(it) : std::next(it);
                t.nextGossipTry = 0;
                if (altarLeft)
                    return true;   // straight to it
                t.dungeonSealedWait = now + 30000;
                return true;
            }
        }
        // the look for an event NPC above may still be on its pause (60 s after it found nothing): once more before the
        // run ends, the last boss may only have just opened the event (Wailing Caverns: Serpentis, then the Disciple)
        if (!current && !doorWait)
        {
            t.nextGossipTry = 0;
            if (TryEventGossip(botAI, t, now))
                return true;
        }
        // a living boss that was skipped (no path, time-out, stuck) gets one more try per run before the run
        // ends, with or without a real player in the group
        if (!current)
        {
            bool again = false;
            for (BotLifeInstanceSpawn const& s : spawnsIt->second)
            {
                if (!s.boss || (!(s.spawnMask & diffBit)) || !t.dungeonSkip.count(s.spawnId) || t.dungeonBossRetried.count(s.spawnId)
                    || OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))
                    continue;
                Creature* c = SpawnCreature(map, s.spawnId);
                if (!c || !c->IsAlive() || BossHasYielded(map, s.entry, c, bot))
                    continue;
                t.dungeonBossRetried.insert(s.spawnId);
                t.dungeonSkip.erase(s.spawnId);
                t.dungeonNoPathSkip.erase(s.spawnId);
                again = true;
                BL_LOG_INFO("playerbots", "BotLife {}: map {} skipped boss {} ({}, spawn {}) is still alive: one more try before the run ends",
                    bot->GetName(), map->GetId(), c->GetName(), s.entry, s.spawnId);
            }
            if (again)
            {
                t.dungeonSealedVisited.clear();
                t.dungeonSealedTarget = 0;
                t.dungeonSealedWait = 0;
                return true;
            }
        }
        // Scarlet Monastery: after a wipe the cathedral boss was still running home and the run ended "incomplete".
        // A boss in evade mode is no finished run: wait up to 60 s for its reset and pull again.
        if (!current && map->GetId() == 1004)
            for (BotLifeInstanceSpawn const& s : spawnsIt->second)
            {
                if (!s.boss || !(s.spawnMask & diffBit) || t.dungeonSkip.count(s.spawnId)
                    || OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))
                    continue;
                Creature* c = SpawnCreature(map, s.spawnId);
                if (!c || !c->IsAlive() || !c->IsInEvadeMode())
                    continue;
                if (!t.evadeWaitSince || now - t.evadeWaitSince > 600000)
                    t.evadeWaitSince = now;
                if (now - t.evadeWaitSince < 60000)
                    return true;
            }
        if (!current)
        {
            t.dungeonDone = true;   // nothing left: the world thread brings us home
            // always say why bosses are left over (scripted encounters: Stormstout Brewery ended 0/2)
            if (_debug || hasBoss)
                for (BotLifeInstanceSpawn const& s : spawnsIt->second)
                {
                    if (!s.boss || (!(s.spawnMask & diffBit)))
                        continue;
                    Creature* c = SpawnCreature(map, s.spawnId);
                    BL_LOG_INFO("playerbots", "BotLife {}: map {} boss spawn {} entry {} left: {}", bot->GetName(), map->GetId(), s.spawnId, s.entry,
                        !c ? "not loaded" : !c->IsAlive() ? "dead" : BossHasYielded(map, s.entry, c, bot) ? "yielded"
                        : t.dungeonSkip.count(s.spawnId) ? "skipped"
                        : c->IsInEvadeMode() ? "evading" : c->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE) ? "not attackable"
                        : !bot->IsValidAttackTarget(c, nullptr, nullptr, true) ? "no valid target" : "?");
                }
            if (_debug)
                BL_LOG_INFO("playerbots", "BotLife {}: dungeon map {} cleared ({} kills, {} bosses)", bot->GetName(), map->GetId(),
                    t.dungeonKills, t.dungeonBosses);
            return false;
        }
        t.dungeonTarget = current->spawnId;
        t.dungeonGateTarget = gatePicked;
        t.dungeonTargetSince = now;
        t.dungeonTargetBest = std::numeric_limits<float>::max();
        t.dungeonTargetActive = 0;
        t.state = BotLifeState::GO_GRIND;
    }

    float tx = creature ? creature->GetPositionX() : current->x;
    float ty = creature ? creature->GetPositionY() : current->y;
    float tz = creature ? creature->GetPositionZ() : current->z;
    float dist = bot->GetExactDist(tx, ty, tz);

    // the leader can see Rend from the floor and gave him up there (engage timeout), or never came within area
    // trigger 2026: walk to its centre instead. The area trigger check above starts the event and the stadium wait takes over.
    if (current->boss && UbrsStadiumPending(bot, current->entry))
    {
        if (bot->GetExactDist(UBRS_HOLD_X, UBRS_HOLD_Y, UBRS_HOLD_Z) > 8.0f)
        {
            t.dungeonEngageSince = 0;
            if (!t.hasDest || t.destMap != UBRS_MAP || std::fabs(t.destX - UBRS_HOLD_X) > 5.0f || std::fabs(t.destY - UBRS_HOLD_Y) > 5.0f)
            {
                if (LeaderRouteBlocked(bot, t, UBRS_HOLD_X, UBRS_HOLD_Y, UBRS_HOLD_Z, now, true))
                    return true;
                SetDest(t, UBRS_MAP, UBRS_HOLD_X, UBRS_HOLD_Y, UBRS_HOLD_Z, 6.0f);
            }
            Travel(bot, t, now);
            if (!t.hasDest)
                OpenDoorsNear(bot, 45.0f);
            return true;
        }
        // there and no wait running: the trigger was used up without starting it - set it off again
        t.areaTriggersFired.erase(UBRS_STADIUM_TRIGGER);
        if (!t.dungeonEngageSince)
            t.dungeonEngageSince = now;
        else if (now - t.dungeonEngageSince > DUNGEON_ENGAGE_TIMEOUT)
        {
            SkipDungeonTarget(bot, t, "stadium event did not start");
            t.dungeonTarget = 0;
        }
        return true;
    }

    // close by, the line of sight can be blocked by a step or a railing: pull anyway (the chase finds a path)
    if (creature && (dist < 12.0f || (dist < 30.0f && bot->IsWithinLOSInMap(creature))))
    {
        // pull
        if (!t.dungeonEngageSince)
            t.dungeonEngageSince = now;
        else if (now - t.dungeonEngageSince > DUNGEON_ENGAGE_TIMEOUT)
        {
            SkipDungeonTarget(bot, t, "engage timeout");
            t.dungeonTarget = 0;
            return true;
        }
        botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Set(creature);
        bot->SetSelection(creature->GetGUID());
        bool ranged = PlayerBotSpec::IsRanged(bot);   // see EngageQuestCreature
        if (bot->GetVictim() != creature)
            bot->Attack(creature, !ranged);
        if (!bot->isMoving() || now - t.lastMoveOrder > 2000)
        {
            bot->GetMotionMaster()->MoveChase(creature, ranged ? 25.0f : 0.0f);
            t.lastMoveOrder = now;
        }
        return true;
    }

    if (!creature && dist < 12.0f)
    {
        // arrived at a spawn point but nothing is there (other difficulty, despawned, scripted)
        SkipDungeonTarget(bot, t, "nothing at spawn");
        t.dungeonTarget = 0;
        return true;
    }

    // ClosedDoorOnPath sees the doors within 250 yd: on a longer walk look again every 100 yd. Stratholme: a Thuzadin Acolyte 400 yd away
    // was taken, its ziggurat door (Nerub'enkan) stayed out of sight, the bots walked through it and waited 5 minutes behind it.
    bool const newDest = !t.hasDest || t.destMap != map->GetId() || std::fabs(t.destX - tx) > 5.0f || std::fabs(t.destY - ty) > 5.0f;
    if (newDest || bot->GetExactDist2d(t.doorCheckX, t.doorCheckY) > 100.0f)
    {
        t.doorCheckX = bot->GetPositionX();
        t.doorCheckY = bot->GetPositionY();
        if (LeaderRouteBlocked(bot, t, tx, ty, tz, now, true))
        {
            t.hasDest = false;   // look again on the next update: on the way to the lever of the door too
            return true;
        }
        if (newDest)
            SetDest(t, map->GetId(), tx, ty, tz, 8.0f);
    }
    Travel(bot, t, now);
    // no first step towards a boss for eight seconds: set down at once. One that walks about gave the lead a new destination, and
    // the clock of the walk a new start, every few seconds (Commander Ri'mok: three minutes)
    if (t.hasDest && current->boss && creature && t.noWaySince && now - t.noWaySince > 8000 && now - t.noWayAt < 5000 && hopToBoss(creature))
    {
        t.noWaySince = 0;
        return true;
    }
    if (!t.hasDest)
    {
        // stuck: a closed door, or this one is not reachable
        if (OpenDoorsNear(bot, 45.0f))
            return true;
        if (current->boss && hopToBoss(creature))
            return true;
        // no hop left: put off once, the trash on the way goes first; the second time he is given up
        if (current->boss && t.bossLater.insert(current->spawnId).second)
        {
            BL_LOG_INFO("playerbots", "BotLife {}: map {} puts boss spawn {} ({}) off, not reachable from {:.0f} {:.0f} {:.0f}", bot->GetName(),
                bot->GetMapId(), current->spawnId, current->entry, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
            CountStuck(bot, t);
            t.dungeonTarget = 0;
            return true;
        }
        SkipDungeonTarget(bot, t, "unreachable");
        t.dungeonTarget = 0;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// targets that are not in the spawn list. The leader only walked from listed spawn to listed spawn, so
// whatever an encounter summons (Yan-Zhu, the adds that open a gate) and every boss that is not hostile and attackable
// in its template (sealed until an event, friendly until talked to) did not exist for it.
namespace
{
    struct UnlistedTargetCheck
    {
        Player* bot;
        BotLifeInfo const& t;
        BotLifeMgr const* mgr;
        std::unordered_set<uint32> const& listed;
        float range;
        float bossRange;

        bool operator()(Creature* c) const
        {
            if (!c->IsAlive() || c->IsInEvadeMode() || (c->GetSpawnId() && listed.count(uint32(c->GetSpawnId()))))
                return false;
            // a boss that was given up from far away is taken again once the leader stands next to it, three picks
            // at most. Shado-Pan Monastery: Taran Zhu (hostile from the start, in no spawn list because of his quest flag) was
            // picked through the walls at 166 yards a few minutes into the run and given up; the skip lasted the whole run, so
            // the party that later stood 10 yards from him as the last boss found nothing to fight and went home.
            if (t.dungeonDynSkip.count(c->GetGUID()))
            {
                if (!mgr->IsBossEntry(c->GetEntry()) || !bot->IsWithinDistInMap(c, 40.0f))
                    return false;
                auto picks = t.dungeonDynPicks.find(c->GetEntry());
                if (picks != t.dungeonDynPicks.end() && picks->second >= 3)
                    return false;
            }
            if (IsHorsemanOutsideHisDungeon(bot, c->GetEntry()))   // (horseman)
                return false;
            // an add on a scripted flight path (Gu Cloudstrike's Azure Serpent over the abyss east of his platform) is
            // no target yet: chasing it walked the party off the platform into the hall of Hatred, past Snowdrift and Sha
            if (c->IsFlying() && c->movespline && !c->movespline->Finalized())
                return false;
            if (c->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_IMMUNE_TO_PC))
                return false;
            if (c->IsTrigger() || c->IsPet() || c->IsTotem() || c->GetCharmerOrOwnerPlayerOrPlayerItself())
                return false;
            uint32 const type = c->GetCreatureTemplate()->type;
            if (type == CREATURE_TYPE_CRITTER || type == CREATURE_TYPE_NON_COMBAT_PET || type == CREATURE_TYPE_TOTEM)
                return false;
            bool const boss = mgr->IsBossEntry(c->GetEntry());
            if (!boss && c->GetLevel() > bot->GetLevel() + 10)
                return false;
            // an encounter can summon without end (the hoplings and boppers of Stormstout Brewery kept a
            // party busy for the whole run): five of one entry is enough, a boss always counts
            if (!boss)
            {
                auto picks = t.dungeonDynPicks.find(c->GetEntry());
                if (picks != t.dungeonDynPicks.end() && picks->second >= 5)
                    return false;
            }
            // a summoned boss (Majordomo Executus with his Flamewakers, Ragnaros) stands far from the
            // last listed spawn: a boss counts within 400 yards, the rest within the usual range
            if (!bot->IsWithinDistInMap(c, boss ? bossRange : range) || !c->IsHostileTo(bot))
                return false;
            return bot->IsValidAttackTarget(c, nullptr, nullptr, true);
        }
    };

    constexpr uint32 DUNGEON_UNLISTED_TIMEOUT = 60000;    // on one unlisted target without getting into combat
    constexpr uint32 DUNGEON_SEALED_TIMEOUT = 120000;     // walking up to one sealed boss
    constexpr uint32 DUNGEON_SEALED_WAIT = 15000;         // standing next to it
}

Creature* BotLifeMgr::PickUnlistedTarget(Player* bot, BotLifeInfo& t, uint32 now, uint32 tickDelta)
{
    static thread_local uint32 t_lastUnlistedLog = 0;
    UnlistedTargetCheck check{ bot, t, this, _instanceSpawnIds, 80.0f, 400.0f };
    Creature* target = nullptr;
    if (!t.dungeonDynTarget.IsEmpty())
    {
        target = ObjectAccessor::GetCreature(*bot, t.dungeonDynTarget);
        // a boss picked at the edge of the range stays the target while the way to him leads away first: Baelog in Uldaman was lost and
        // picked again ten times, and the walk to the altar in between never got its time
        UnlistedTargetCheck keep = check;
        keep.bossRange = 600.0f;
        if (target && !keep(target))
            target = nullptr;
        if (target)
        {
            t.dungeonDynActive += tickDelta;
            // three times the timeout for the walk to a boss up to 400 yards away
            if (t.dungeonDynActive > (IsBossEntry(target->GetEntry()) ? 3 * DUNGEON_UNLISTED_TIMEOUT : DUNGEON_UNLISTED_TIMEOUT))
            {
                BL_LOG_INFO("playerbots", "BotLife {}: map {} gives up on unlisted target {} ({}) at dist {:.0f}", bot->GetName(), bot->GetMapId(),
                    target->GetName(), target->GetEntry(), bot->GetExactDist(target));
                t.dungeonDynSkip.insert(t.dungeonDynTarget);
                target = nullptr;
            }
        }
        if (!target)
            t.dungeonDynTarget.Clear();
    }
    if (!target && t.dungeonDynSkip.size() < 8)
    {
        std::list<Creature*> found;
        Trinity::CreatureListSearcher<UnlistedTargetCheck> searcher(bot, found, check);
        CellCoord pair(Trinity::ComputeCellCoord(bot->GetPositionX(), bot->GetPositionY()));
        Cell cell(pair);
        cell.SetNoCreate();
        TypeContainerVisitor<Trinity::CreatureListSearcher<UnlistedTargetCheck>, GridTypeMapContainer> visitor(searcher);
        cell.Visit(pair, visitor, *bot->GetMap(), *bot, 400.0f);   // the check keeps non-bosses to check.range
        for (Creature* c : found)
            if (!target || bot->GetExactDist(c) < bot->GetExactDist(target))
                target = c;
        if (target)
        {
            t.dungeonDynTarget = target->GetGUID();
            t.dungeonDynActive = 0;
            ++t.dungeonDynPicks[target->GetEntry()];
            t.dungeonDynSkip.erase(target->GetGUID());   // a boss taken again from close by gets a full new try
            if (IsBossEntry(target->GetEntry()) || now - t_lastUnlistedLog > 20000 || _debug)
            {
                t_lastUnlistedLog = now;
                BL_LOG_INFO("playerbots", "BotLife {}: map {} unlisted target {} ({}{}) at dist {:.0f}, {} in reach", bot->GetName(), bot->GetMapId(),
                    target->GetName(), target->GetEntry(), target->GetSpawnId() ? "" : ", summoned", bot->GetExactDist(target), uint32(found.size()));
            }
        }
    }
    return target;
}

// walks to a creature and pulls it; false when it cannot be reached
// A scenario played by the lead of a dungeon finder test group. A Brewing Storm (map 1005): three chapters that Brewmaster Blanche
// starts from her gossip (actions 1001-1003), each one ends by the instance script (chapter data 0, 1, 2 == DONE). Chapter 1: the
// storm sets kegs on fire - put them out (spell click) and fight the sauroks; chapter 2: follow Blanche on the road; chapter 3:
// defend the refuge and kill Borokhula (the Boomer Brew Strike button when the script hands it out). True while the lead is busy.
bool BotLifeMgr::ScenarioLeadTick(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != 1005)
        return false;
    InstanceScript* script = bot->GetInstanceScript();
    if (!script)
        return false;
    enum { NPC_BLANCHE = 58740, NPC_KEG = 58916, NPC_BOROKHULA = 58739, SPELL_KEG_ON_FIRE = 111995, SPELL_BREW_STRIKE_BUTTON = 115101 };
    static uint32 const hostiles[] = { 58738, 58737, 71353, 58739 };
    uint32 const chapter = script->GetData(0) != DONE ? 1 : script->GetData(1) != DONE ? 2 : script->GetData(2) != DONE ? 3 : 4;
    auto note = [&](std::string const& text)
    {
        if (now - t.lastMoveOrder < 15000 && text == t.scenarioNote)
            return;
        t.scenarioNote = text;
        BL_LOG_INFO("playerbots", "SCENARIO {} (map 1005, chapter {}): {}", bot->GetName(), chapter, text);
    };
    if (!t.lfgTestAt)
    {
        t.lfgTestAt = now + 15000;   // the others come in
        note("lead in");
        return true;
    }
    if (chapter == 4)
    {
        if (t.lfgTestAt != UINT32_MAX)
        {
            t.lfgTestAt = UINT32_MAX;
            note("all chapters done");
        }
        return false;
    }
    if (now < t.lfgTestAt)
        return true;
    // chapter 1 only ends when the lightning keeps hitting kegs that do not burn (each hit fills the
    // brew bar) and the saurok waves keep coming until then - so a burning keg goes before the fight, for the member nearest to it
    if (chapter == 1 && bot->IsInCombat() && bot->GetHealthPct() > 35.0f)
    {
        enum { SPELL_EXTINGUISHING = 111961 };
        Creature* keg = nullptr;
        float kegDist = 60.0f;
        std::list<Creature*> kegs;
        bot->GetCreatureListWithEntryInGrid(kegs, NPC_KEG, 60.0f);
        for (Creature* k : kegs)
            if (k->IsAlive() && k->HasAura(SPELL_KEG_ON_FIRE) && bot->GetExactDist(k) < kegDist)
            {
                kegDist = bot->GetExactDist(k);
                keg = k;
            }
        bool mine = keg != nullptr;
        if (keg)
            if (Group* group = bot->GetGroup())
                for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                    if (Player* member = ref->GetSource())
                    {
                        if (member == bot || !member->IsAlive() || member->GetMapId() != bot->GetMapId() || member->GetHealthPct() <= 35.0f)
                            continue;
                        float const d = member->GetExactDist(keg);
                        if (d < kegDist - 0.5f || (d <= kegDist + 0.5f && member->GetGUID().GetCounter() < bot->GetGUID().GetCounter()))
                            mine = false;
                    }
        if (mine)
        {
            if (kegDist > 4.0f)
            {
                if (!t.hasDest || t.destMap != bot->GetMapId() || std::fabs(t.destX - keg->GetPositionX()) > 5.0f || std::fabs(t.destY - keg->GetPositionY()) > 5.0f)
                    SetDest(t, bot->GetMapId(), keg->GetPositionX(), keg->GetPositionY(), keg->GetPositionZ(), 3.0f);
                Travel(bot, t, now);
                note("leaves the fight for a burning keg");
                return true;
            }
            bot->StopMoving();
            bot->CastSpell(keg, SPELL_EXTINGUISHING, true);
            note("puts out a keg (in combat)");
            t.lfgTestAt = now + 1500;
            return true;
        }
    }
    if (bot->IsInCombat())
    {
        t.lastCombat = now;
        return false;   // the engine fights
    }
    if (bot->HasUnitState(UNIT_STATE_CASTING))
        return true;
    auto travelTo = [&](WorldObject* target, float arrive)
    {
        if (!t.hasDest || t.destMap != bot->GetMapId() || std::fabs(t.destX - target->GetPositionX()) > 5.0f || std::fabs(t.destY - target->GetPositionY()) > 5.0f)
            SetDest(t, bot->GetMapId(), target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(), arrive);
        Travel(bot, t, now);
    };
    // a saurok (or Borokhula) in reach: fight
    Creature* hostile = nullptr;
    float bestDist = 35.0f;
    for (uint32 entry : hostiles)
        if (Creature* c = bot->FindNearestCreature(entry, 35.0f, true))
            if (bot->IsValidAttackTarget(c) && bot->GetExactDist(c) < bestDist)
            {
                bestDist = bot->GetExactDist(c);
                hostile = c;
            }
    if (hostile)
    {
        if (hostile->GetEntry() == NPC_BOROKHULA && bot->HasSpell(SPELL_BREW_STRIKE_BUTTON) && now - t.vehicleCastAt > 6000)
        {
            bot->CastSpell(hostile, SPELL_BREW_STRIKE_BUTTON, false);
            t.vehicleCastAt = now;
            note("Boomer Brew Strike on Borokhula");
        }
        note("engages " + hostile->GetName());
        return EngageUnlistedTarget(botAI, t, hostile, now);
    }
    // chapter 1: a burning keg - put it out
    if (chapter == 1)
    {
        Creature* keg = nullptr;
        float kegDist = 60.0f;
        std::list<Creature*> kegs;
        bot->GetCreatureListWithEntryInGrid(kegs, NPC_KEG, 60.0f);
        for (Creature* k : kegs)
            if (k->IsAlive() && k->HasAura(SPELL_KEG_ON_FIRE) && bot->GetExactDist(k) < kegDist)
            {
                kegDist = bot->GetExactDist(k);
                keg = k;
            }
        if (keg)
        {
            if (kegDist > 4.0f)
            {
                travelTo(keg, 3.0f);
                note("walks to a burning keg");
                return true;
            }
            bot->StopMoving();
            keg->HandleSpellClick(bot);
            note("puts out a keg");
            t.lfgTestAt = now + 2500;
            return true;
        }
    }
    Creature* blanche = bot->FindNearestCreature(NPC_BLANCHE, 400.0f, true);
    if (!blanche)
    {
        note("no Blanche within 400 yd");
        t.lfgTestAt = now + 10000;
        return true;
    }
    // Blanche offers the next chapter
    if (blanche->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_GOSSIP))
    {
        if (bot->GetExactDist(blanche) > 6.0f)
        {
            travelTo(blanche, 4.0f);
            note("walks to Blanche for chapter " + std::to_string(chapter));
            return true;
        }
        bot->StopMoving();
        bool const took = sScriptMgr->OnGossipSelect(bot, blanche, 1, 1000 + chapter);
        note(std::string("starts chapter ") + std::to_string(chapter) + (took ? " (script took it)" : " (no script answer)"));
        t.lfgTestAt = now + 5000;
        return true;
    }
    // the chapter runs: stay with Blanche (chapter 2 is her road)
    if (bot->GetExactDist(blanche) > (chapter == 2 ? 8.0f : 20.0f))
    {
        travelTo(blanche, chapter == 2 ? 5.0f : 12.0f);
        note("follows Blanche");
        return true;
    }
    note("waits with Blanche");
    return true;
}

// a chase that never lands a hit (a civilian boss does not aggro by proximity, Prince Tortheldrin)
// left the leader next to it until the unlisted timeout. Watch how long each leader has been engaging a target out of combat.
namespace
{
    struct EngageWatch
    {
        ObjectGuid target;
        uint32 since = 0;
        uint32 last = 0;
        uint32 logAt = 0;
        uint32 pullAt = 0;
        uint32 moveAt = 0;
    };

    constexpr uint32 ENGAGE_STALL = 5000;     // chasing this long without combat: fall back
    constexpr uint32 ENGAGE_FORGET = 10000;   // not engaged for this long: start over
    // one damaging opener per class, the first one the bot knows and can cast is used
    constexpr uint32 ENGAGE_PULL_SPELLS[] = { 57755, 31935, 20271, 45477, 8921, 3044, 121733, 117952, 116, 585, 403, 686 };

    std::mutex s_engageWatchLock;   // maps are updated on several threads
    std::map<ObjectGuid, EngageWatch> s_engageWatch;
}

bool BotLifeMgr::EngageUnlistedTarget(PlayerbotAI* botAI, BotLifeInfo& t, Creature* creature, uint32 now)
{
    Player* bot = botAI->GetBot();
    float const dist = bot->GetExactDist(creature);
    if (dist < 12.0f || (dist < 30.0f && bot->IsWithinLOSInMap(creature)))
    {
        botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Set(creature);
        bot->SetSelection(creature->GetGUID());
        bool ranged = PlayerBotSpec::IsRanged(bot);

        EngageWatch watch;
        {
            std::lock_guard<std::mutex> guard(s_engageWatchLock);
            watch = s_engageWatch[bot->GetGUID()];
        }
        if (watch.target != creature->GetGUID() || now - watch.last > ENGAGE_FORGET || creature->IsInCombat())
        {
            watch = EngageWatch();
            watch.target = creature->GetGUID();
            watch.since = now;
        }
        watch.last = now;
        auto store = [&]()
        {
            std::lock_guard<std::mutex> guard(s_engageWatchLock);
            s_engageWatch[bot->GetGUID()] = watch;
        };

        if (now - watch.since >= ENGAGE_STALL)
        {
            bool const melee = bot->IsWithinMeleeRange(creature);
            if (!watch.logAt || now - watch.logAt >= 10000)
            {
                watch.logAt = now;
                BL_LOG_INFO("playerbots", "BotLife {}: map {} no combat with {} ({}) after {} s: pos {:.1f} {:.1f} {:.1f}, target pos {:.1f} {:.1f} {:.1f}, "
                    "dist {:.1f}, los {}, melee range {}, moving {}, motion {}, victim {}, in combat {}, mounted {}",
                    bot->GetName(), bot->GetMapId(), creature->GetName(), creature->GetEntry(), (now - watch.since) / 1000,
                    bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                    creature->GetPositionX(), creature->GetPositionY(), creature->GetPositionZ(), dist,
                    bot->IsWithinLOSInMap(creature), melee, bot->isMoving(), uint32(bot->GetMotionMaster()->GetCurrentMovementGeneratorType()),
                    bot->GetVictim() == creature, bot->IsInCombat(), bot->IsMounted());
                if (melee && !ranged)
                    bot->AttackStop();   // in melee range without a swing: attack anew below
            }
            if (bot->IsMounted())
                bot->RemoveAurasByType(SPELL_AURA_MOUNTED);   // a mounted player cannot attack
            bot->SetFacingToObject(creature);

            // ranged pull, then leave the bot alone so a cast time can finish
            if (watch.pullAt && now - watch.pullAt < 3000)
            {
                store();
                return true;
            }
            for (uint32 spellId : ENGAGE_PULL_SPELLS)
                if (botAI->CanCastSpell(spellId, creature) && botAI->CastSpell(spellId, creature))
                {
                    watch.pullAt = now;
                    t.lastMoveOrder = now;
                    store();
                    return true;
                }

            if (!melee)
            {
                // walk right up to it instead of chasing
                if (!watch.moveAt || !bot->isMoving() || now - watch.moveAt > 2000)
                {
                    bot->GetMotionMaster()->MovePoint(0, creature->GetPositionX(), creature->GetPositionY(), creature->GetPositionZ(), true);
                    watch.moveAt = now;
                    t.lastMoveOrder = now;
                }
                if (bot->GetVictim() != creature)
                    bot->Attack(creature, !ranged);
                store();
                return true;
            }
        }
        store();

        if (bot->GetVictim() != creature)
            bot->Attack(creature, !ranged);
        if (!bot->isMoving() || now - t.lastMoveOrder > 2000)
        {
            bot->GetMotionMaster()->MoveChase(creature, ranged ? 25.0f : 0.0f);
            t.lastMoveOrder = now;
        }
        return true;
    }
    float const tx = creature->GetPositionX(), ty = creature->GetPositionY(), tz = creature->GetPositionZ();
    if (!t.hasDest || t.destMap != bot->GetMapId() || std::fabs(t.destX - tx) > 5.0f || std::fabs(t.destY - ty) > 5.0f)
    {
        if (LeaderRouteBlocked(bot, t, tx, ty, tz, now))
            return true;
        SetDest(t, bot->GetMapId(), tx, ty, tz, 8.0f);
    }
    Travel(bot, t, now);
    if (!t.hasDest && bot->GetExactDist(creature) > 12.0f)
        return OpenDoorsNear(bot, 45.0f) > 0;   // a closed door, or not reachable
    return true;
}

// A boss that is alive but no target (sealed, friendly, waiting for its event): walk up to it and stand there for a
// moment. True while the leader is busy with that.
bool BotLifeMgr::VisitSealedBoss(Player* bot, BotLifeInfo& t, Map* map, uint32 diffBit, uint32 now, uint32 tickDelta)
{
    if (now < t.dungeonSealedWait)
        return true;
    // a boss down since the last visits can have opened a sealed one (Sunken Temple: the Shade of
    // Eranikus wakes when a player walks up after Hakkar, Jammal'an and the wardens): visit again
    if (t.dungeonBosses != t.dungeonSealedBosses)
    {
        t.dungeonSealedBosses = t.dungeonBosses;
        t.dungeonSealedVisited.clear();
    }
    if (t.dungeonSealedVisited.size() >= 4)
        return false;

    BotLifeInstanceSpawn const* best = nullptr;
    Creature* bestCreature = nullptr;
    float bestDist = 0.0f;
    auto consider = [&](std::unordered_map<uint32, std::vector<BotLifeInstanceSpawn>> const& lists)
    {
        auto it = lists.find(map->GetId());
        if (it == lists.end())
            return;
        for (BotLifeInstanceSpawn const& s : it->second)
        {
            if (!(s.boss || IsBossSummoner(map->GetId(), s.entry)) || (!(s.spawnMask & diffBit)) || t.dungeonSealedVisited.count(s.spawnId)
                || BossWaitsForEvent(bot, t, s.entry)   // the event object first, standing next to this boss starts nothing
                || OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))
                continue;
            if (t.dungeonSealedTarget && t.dungeonSealedTarget != s.spawnId)
                continue;   // finish the one we are on our way to
            Creature* c = SpawnCreature(map, s.spawnId);
            if (c && !c->IsAlive())
                continue;
            if (BossHasYielded(map, s.entry, c, bot))   // defeated, it only did not die
                continue;
            float const x = c ? c->GetPositionX() : s.x, y = c ? c->GetPositionY() : s.y, z = c ? c->GetPositionZ() : s.z;
            float const d = bot->GetExactDist(x, y, z);
            if (!best || d < bestDist)
            {
                best = &s;
                bestCreature = c;
                bestDist = d;
            }
        }
    };
    consider(_instanceSpawns);
    consider(_sealedBossSpawns);
    if (!best)
    {
        if (!t.dungeonSealedTarget)
            return false;
        t.dungeonSealedTarget = 0;   // the one we were walking to died or is gone: look again next update
        return true;
    }

    auto describe = [&](char const* what)
    {
        BL_LOG_INFO("playerbots", "BotLife {}: map {} sealed boss {} ({}, spawn {}) {}: dist {:.0f}, flags 0x{:X}, faction {}, {}", bot->GetName(),
            map->GetId(), bestCreature ? bestCreature->GetName() : std::string("not loaded"), best->entry, best->spawnId, what, bestDist,
            bestCreature ? bestCreature->GetUInt32Value(UNIT_FIELD_FLAGS) : 0, bestCreature ? bestCreature->GetFaction() : 0,
            !bestCreature ? "?" : bestCreature->IsHostileTo(bot) ? "hostile" : "not hostile");
    };

    if (t.dungeonSealedTarget != best->spawnId)
    {
        t.dungeonSealedTarget = best->spawnId;
        t.dungeonSealedActive = 0;
        t.dungeonSealedRefDist = bestDist;
    }
    // the time-out is for a walk that makes no progress: closing in by 10 yd, or being set back by 40 yd
    // (resurrected at the entrance after a wipe on the way, Stormstout: Gao 151 yd away) starts it over. Before, the time
    // spent before the wipe counted and the party gave up the instant it came back.
    if (bestDist < t.dungeonSealedRefDist - 10.0f || bestDist > t.dungeonSealedRefDist + 40.0f)
    {
        t.dungeonSealedRefDist = bestDist;
        t.dungeonSealedActive = 0;
    }
    t.dungeonSealedActive += tickDelta;
    float const tx = bestCreature ? bestCreature->GetPositionX() : best->x, ty = bestCreature ? bestCreature->GetPositionY() : best->y,
        tz = bestCreature ? bestCreature->GetPositionZ() : best->z;
    // Captain Cookie (Deadmines) sits not-selectable and only wakes for someone within 5 yd (his
    // MoveInLineOfSight): a boss in that state is walked up to closely, the rest keep the wide reach
    bool const wakesClose = bestCreature && bestCreature->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NOT_SELECTABLE) && bestCreature->IsHostileTo(bot);
    float const reachDist = wakesClose ? 4.0f : 10.0f;
    if (bestDist < reachDist)
    {
        // a boss that is not sealed at all - hostile and attackable, it only does not pull on sight (Taran Zhu
        // of the Shado-Pan Monastery: his script uses the line of sight for his intro alone, and his quest flag keeps him out
        // of the spawn list) - is pulled by the leader as a player would. The party stood 10 yards from him for 15 seconds
        // and went home without the last boss. Bounded by the time-out of the visit.
        if (bestCreature && bestCreature->IsAlive() && bestCreature->IsHostileTo(bot))
        {
            bool const flagged = bestCreature->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_IMMUNE_TO_PC);
            bool const valid = !flagged && bot->IsValidAttackTarget(bestCreature, nullptr, nullptr, true);
            static thread_local uint32 t_lastOpenLog = 0;
            if (now - t_lastOpenLog > 20000 || _debug)
            {
                t_lastOpenLog = now;
                BL_LOG_INFO("playerbots", "BotLife {}: map {} sealed boss {} ({}) is hostile at dist {:.0f}: flags 0x{:X}, valid target {}, evading {}, busy {} s - {}",
                    bot->GetName(), map->GetId(), bestCreature->GetName(), best->entry, bestDist, bestCreature->GetUInt32Value(UNIT_FIELD_FLAGS),
                    valid ? 1 : 0, bestCreature->IsInEvadeMode() ? 1 : 0, t.dungeonSealedActive / 1000, valid ? "the leader pulls it" : "no target");
            }
            if (valid && !bestCreature->IsInEvadeMode() && t.dungeonSealedActive <= DUNGEON_SEALED_TIMEOUT)
                if (PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot))
                {
                    t.dungeonDynSkip.erase(bestCreature->GetGUID());
                    EngageUnlistedTarget(botAI, t, bestCreature, now);
                    return true;
                }
        }
        describe("reached");
        t.dungeonSealedVisited.insert(best->spawnId);
        t.dungeonSealedTarget = 0;
        // next to a boss summoner the party waits for the whole encounter (adds and the boss come to it), not 15 s
        t.dungeonSealedWait = now + (IsBossSummoner(map->GetId(), best->entry) ? SUMMONER_WAIT : DUNGEON_SEALED_WAIT);
        if (bot->isMoving())
            bot->StopMoving();
        return true;
    }
    if (t.dungeonSealedActive > DUNGEON_SEALED_TIMEOUT)
    {
        describe("not reached in time");
        if (t.doorBlockedSince)
            BL_LOG_INFO("playerbots", "BotLife {}: map {} sealed boss {} given up while the route was blocked by a door: waiting {} s, leader at {:.0f} {:.0f} {:.0f}, {:.0f} yd from the boss",
                bot->GetName(), map->GetId(), best->entry, (now - t.doorBlockedSince) / 1000, bot->GetPositionX(), bot->GetPositionY(),
                bot->GetPositionZ(), bestDist);
        t.dungeonSealedVisited.insert(best->spawnId);
        t.dungeonSealedTarget = 0;
        return true;
    }
    // Stormstout Brewery: Hoptallus sits on a platform behind his keg (z 165, x -741..-717, y 1237..1263) that the navmesh
    // holds as a 10-polygon island - the ramp up to it has no polygons - and a party that fought him there (he only jumps down for a
    // player east of x -705) had no way out: the walk to Uncle Gao ended at the island edge (-721 1238), "unreachable", the run
    // ended without Yan-Zhu. With no real player in the instance the party is set down on the floor of the room at the carrot
    // door side, which is joined to Gao (path of 79 polygons), at most three times per run.
    if (map->GetId() == 961 && IsBossSummoner(961, best->entry) && !RealPlayerNear(bot, 100000.0f)
        && bot->GetPositionX() > -750.0f && bot->GetPositionX() < -714.0f && bot->GetPositionY() > 1236.0f && bot->GetPositionY() < 1266.0f
        && bot->GetPositionZ() > 161.5f && bot->GetPositionZ() < 168.5f)
    {
        PathGenerator islandPath(bot);
        islandPath.CalculatePath(tx, ty, tz, false);
        uint32& islandHops = t.dungeonDynPicks[0xFFFFFFFEu];
        if ((islandPath.GetPathType() & PATHFIND_INCOMPLETE) && islandHops < 3)
        {
            ++islandHops;
            float const fx = -698.0f, fy = 1252.0f, fz = 163.0f;
            BL_LOG_INFO("playerbots", "BotLife {}: map 961 sets the party down on the floor of the Hoptallus room: the platform at {:.0f} {:.0f} {:.0f} has no path to {} ({})",
                bot->GetName(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), best->entry, islandHops);
            if (Group* group = bot->GetGroup())
                for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                    if (Player* member = ref->GetSource())
                        if (member->GetMap() == map && member->IsAlive())
                            QueueTeleport(member, map->GetId(), fx + frand(-2.0f, 2.0f), fy + frand(-2.0f, 2.0f), fz + 0.5f, 0.0f);
            t.hasDest = false;
            t.path.clear();
            Count(BLC_UNSTUCK);
            return true;
        }
    }
    if (!t.hasDest || t.destMap != map->GetId() || std::fabs(t.destX - tx) > 5.0f || std::fabs(t.destY - ty) > 5.0f)
    {
        if (LeaderRouteBlocked(bot, t, tx, ty, tz, now))
            return true;
        SetDest(t, map->GetId(), tx, ty, tz, wakesClose ? 2.0f : 6.0f);
    }
    Travel(bot, t, now);
    if (!t.hasDest && bot->GetExactDist(tx, ty, tz) > reachDist && !OpenDoorsNear(bot, 45.0f))
    {
        describe("unreachable");
        t.dungeonSealedVisited.insert(best->spawnId);
        t.dungeonSealedTarget = 0;
    }
    t.state = BotLifeState::GO_GRIND;
    return true;
}

// world thread: what a run that was not a clear looked like at its end - the encounter states of the instance and the
// bosses still standing around the leader
// The bosses of a run, read from the instance: a corpse, a running respawn timer or a booked encounter. The counter of the leader misses
// a kill while the leader is a ghost outside (seen in Sunken Temple).
BotLifeBossCount BotLifeMgr::CountBosses(BotLifeDungeon const& d, Player* leader) const
{
    // bosses without a spawn of their own (Helix comes on the back of the Oaf, Vazruden on his dragon) or that yield (the Trial of
    // the King): the state of their encounter counts
    // encounters that are friendly to one side, which has no fight with them (Uldaman: the Lost Dwarves)
    static constexpr struct { uint32 map, entry, friendlyTo; } oneSided[] =
    {
        { 70, 6906, ALLIANCE },     // Baelog
    };
    static constexpr struct { uint32 map, entry, bossId; char const* name; } byState[] =
    {
        { 36, 47296, 1, "Helix Gearbreaker" },        // DATA_HELIX (deadmines.h)
        { 543, 17537, 2, "Vazruden" },                // DATA_VAZRUDEN (hellfire_ramparts.h)
        { 994, 61442, 0, "Trial of the King" },       // DATA_TRIAL_OF_THE_KING (mogu_shan_palace.h)
    };
    BotLifeBossCount count;
    if (!leader)
        return count;
    Player* inside = leader->IsInWorld() && leader->GetMapId() == d.map ? leader : nullptr;
    if (Group* group = leader->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref && !inside; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member->IsInWorld() && !member->IsBeingTeleported() && member->GetMapId() == d.map)
                    inside = member;
    if (!inside)
        return count;
    count.known = true;
    Map* map = inside->GetMap();
    InstanceMap* instanceMap = map->ToInstanceMap();
    InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
    auto add = [&](bool down, std::string const& name)
    {
        ++count.total;
        if (down)
            ++count.down;
        else
            count.alive += (count.alive.empty() ? "" : ", ") + name;
    };
    std::set<uint32> stated;
    for (auto const& b : byState)
        if (b.map == d.map && script)
        {
            stated.insert(b.entry);
            add(script->GetBossState(b.bossId) == DONE, b.name);
        }
    std::map<uint32, bool> entries;   // a boss with several spawn points is one boss
    for (auto const* list : { &_instanceSpawns, &_sealedBossSpawns })
    {
        auto it = list->find(d.map);
        if (it == list->end())
            continue;
        for (BotLifeInstanceSpawn const& s : it->second)
        {
            if (!s.boss || !(s.spawnMask & (1u << d.difficulty)) || stated.count(s.entry) || BotLifeSharedEncounterBoss(s.entry)
                || OutsideWing(d.wingArea, d.wingList ? d.id : 0, s.spawnId, s.area))
                continue;
            if (std::any_of(std::begin(oneSided), std::end(oneSided),
                [&](auto const& o) { return o.map == d.map && o.entry == s.entry && o.friendlyTo == inside->GetTeam(); }))
                continue;
            CreatureTemplate const* ct = sObjectMgr->GetCreatureTemplate(s.entry);
            if (!ct || ct->rank == CREATURE_ELITE_RARE || ct->rank == CREATURE_ELITE_RAREELITE)
                continue;
            Creature* c = SpawnCreature(map, s.spawnId);
            bool const down = c ? !c->IsAlive() || BossHasYielded(map, s.entry, c, inside) : map->GetCreatureRespawnTime(s.spawnId) != 0;
            if (!down && !c && map->IsGridLoaded(s.x, s.y))
                continue;   // did not spawn this time
            entries[s.entry] = entries[s.entry] || down;
        }
    }
    for (auto const& e : entries)
        add(e.second, sObjectMgr->GetCreatureTemplate(e.first)->Name);
    // The Black Morass: the bosses come out of the rifts in this order and leave no spawn and no state behind, the kills of the leader tell
    if (d.map == 269)
    {
        static constexpr char const* riftBosses[] = { "Chrono Lord Deja", "Temporus", "Aeonus" };
        uint32 const killed = sBotLife->Info(leader).dungeonBosses;
        for (uint32 i = 0; i < 3; ++i)
            add(i < killed, riftBosses[i]);
    }
    // counts once he is dead or stands there; when he did not come, or left again, nobody misses him
    if (d.id == LBRS_DUNGEON && script && !entries.count(LBRS_NPC_GIZRUL) && script->GetBossState(LBRS_DATA_HALYCON) == DONE)
    {
        if (script->GetBossState(LBRS_DATA_GIZRUL) == DONE)
            add(true, "Gizrul the Slavener");
        else if (inside->FindNearestCreature(LBRS_NPC_GIZRUL, 400.0f))
            add(false, "Gizrul the Slavener");
    }
    return count;
}

void BotLifeMgr::LogRunEnd(BotLifeDungeon const& d, BotLifeParty const& party, Player* leader, char const* result)
{
    if (!leader || !leader->IsInWorld() || !strcmp(result, "cleared"))
        return;
    std::ostringstream line;
    if (PlayerbotAI* leaderAI = GET_PLAYERBOT_AI(leader))
    {
        BotLifeInfo const& t = Info(leader);
        line << ", skipped " << t.dungeonSkip.size() << " gate " << t.dungeonGateSkip.size() << " unlisted " << t.dungeonDynSkip.size()
            << ", sealed visits " << t.dungeonSealedVisited.size() << ", events " << t.gossipUsed.size();
        if (!t.dungeonSkipWhy.empty())
        {
            line << " (skip reasons";
            for (auto const& why : t.dungeonSkipWhy)
                line << ' ' << why.first << ' ' << why.second;
            line << ')';
        }
    }
    if (leader->GetMapId() != d.map)
        line << ", leader not inside";
    else
    {
        Map* map = leader->GetMap();
        if (InstanceMap* instanceMap = map->ToInstanceMap())
            if (InstanceScript* script = instanceMap->GetInstanceScript())
            {
                uint32 last = 0;
                for (uint32 i = 0; i < 32; ++i)
                    if (script->GetBossState(i) != TO_BE_DECIDED)
                        last = i + 1;
                line << ", states";
                for (uint32 i = 0; i < last; ++i)
                    line << ' ' << uint32(script->GetBossState(i));
            }
        std::list<Creature*> bosses;
        auto bossCheck = [&](Creature* c) { return c->IsAlive() && IsBossEntry(c->GetEntry()) && leader->IsWithinDistInMap(c, 300.0f); };
        Trinity::CreatureListSearcher<decltype(bossCheck)> searcher(leader, bosses, bossCheck);
        CellCoord pair(Trinity::ComputeCellCoord(leader->GetPositionX(), leader->GetPositionY()));
        Cell cell(pair);
        cell.SetNoCreate();
        TypeContainerVisitor<Trinity::CreatureListSearcher<decltype(bossCheck)>, GridTypeMapContainer> visitor(searcher);
        cell.Visit(pair, visitor, *map, *leader, 300.0f);
        uint32 shown = 0;
        for (Creature* c : bosses)
        {
            if (++shown > 6)
                break;
            line << " | " << c->GetEntry() << ' ' << c->GetName() << " dist " << uint32(leader->GetExactDist(c)) << " flags 0x" << std::hex
                << c->GetUInt32Value(UNIT_FIELD_FLAGS) << std::dec << " faction " << c->GetFaction()
                << (c->IsHostileTo(leader) ? " hostile" : " not-hostile") << (c->IsInEvadeMode() ? " evading" : "")
                << (c->IsInCombat() ? " in-combat" : "") << (c->GetSpawnId() ? "" : " summoned");
        }
        if (bosses.empty())
            line << " | no living boss within 300 yd";
    }
    BL_LOG_INFO("playerbots", "BotLife: run end {} ({}), {} wipes, leader {} at {:.0f} {:.0f} {:.0f}{}", d.name, result, party.wipes, leader->GetName(),
        leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ(), line.str());
}

// ---------------------------------------------------------------------------------------------
// dungeon events that start by talking to an NPC (bots never did). A friendly creature with a C++
// script and a gossip menu (no vendor / trainer / travel roles) within 100 yards: walk there, open the gossip like a
// player, take the first option, then stay with that NPC for the event. At most two per run.
namespace
{
    // key of an event NPC in gossipUsed / gossipEmpty: its spawn id, or for a summoned one (Majordomo
    // Executus after his defeat) its guid counter, marked
    uint32 EventNpcKey(Creature const* c)
    {
        return c->GetSpawnId() ? uint32(c->GetSpawnId()) : (uint32(c->GetGUID().GetCounter()) | 0x20000000u);
    }

    struct EventNpcCheck
    {
        Player* bot;
        BotLifeInfo const& t;
        bool operator()(Creature* c) const
        {
            uint32 const roles = UNIT_NPC_FLAG_VENDOR | UNIT_NPC_FLAG_TRAINER | UNIT_NPC_FLAG_FLIGHTMASTER | UNIT_NPC_FLAG_INNKEEPER
                | UNIT_NPC_FLAG_BANKER | UNIT_NPC_FLAG_AUCTIONEER | UNIT_NPC_FLAG_REPAIR | UNIT_NPC_FLAG_SPIRITHEALER | UNIT_NPC_FLAG_SPIRITGUIDE;
            // a summoned event NPC has no spawn and is in no list (Majordomo stands 150-210 yd from the
            // last boss at the Ragnaros room): within 400 yards it counts, a spawned one within 100 as before
            uint32 const key = EventNpcKey(c);
            return c->IsAlive() && !c->IsInCombat() && c->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_GOSSIP) && !c->HasFlag(UNIT_FIELD_NPC_FLAGS, roles)
                && c->GetScriptId() && !(bot->GetMapId() == BRD_MAP && c->GetEntry() == BRD_NPC_DOOMREL)   // BrdTombTick
                && !bot->IsHostileTo(c) && !t.gossipUsed.count(key) && bot->IsWithinDistInMap(c, c->GetSpawnId() ? 100.0f : 400.0f)
                && !(t.gossipEmpty.count(key) && t.gossipEmpty.at(key) == t.dungeonBosses);
        }
    };
}

// next to it, or at its foot - an NPC on a rock the navmesh does not cover (the Disciple of Naralex)
// is reached at x/y ten yards lower
static bool GossipReached(Player* bot, WorldObject* target)
{
    return bot->GetExactDist(target) <= INTERACTION_DISTANCE - 1.0f
        || (bot->GetExactDist2d(target) <= INTERACTION_DISTANCE && std::fabs(bot->GetPositionZ() - target->GetPositionZ()) < 12.0f);
}

// 30 seconds at most on the way to an event NPC / object, then the leader gives it up
bool BotLifeMgr::GossipApproachTimedOut(Player* bot, BotLifeInfo& t, uint32 key, std::string const& name, uint32 now, uint32 limitMs)
{
    if (t.gossipApproachKey != key)
    {
        t.gossipApproachKey = key;
        t.gossipApproachSince = now;
        t.gossipApproachTick = now;
        return false;
    }
    // the walk was interrupted for more than 10 s (combat, another target): the limit starts
    // again - the bot that came back to the Altar of Archaedas minutes later gave it up 8 yards from it
    if (now - t.gossipApproachTick > 10000)
        t.gossipApproachSince = now;
    t.gossipApproachTick = now;
    if (now - t.gossipApproachSince < limitMs)
        return false;
    BL_LOG_INFO("playerbots", "BotLife {}: map {} gives up walking to event {} at {:.0f} {:.0f} {:.0f}", bot->GetName(), bot->GetMapId(), name,
        bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    t.gossipApproachKey = 0;
    t.nextGossipTry = now + 5000;
    // BotLife (event-object retry): a scripted object (key bit 31) that could not be reached in time is not used up - the
    // Shrine of the Soulflayer (Sunken Temple) gave up once while the lead waited for the player, was never tried again and
    // the Avatar of Hakkar stayed sealed. Three tries per object, with a pause between them; then it counts as given up.
    if ((key & 0xC0000000u) == 0x80000000u)
    {
        uint32 const tryKey = (key & 0x1FFFFFFFu) | 0x20000000u;
        uint32& tries = t.gossipEmpty[tryKey];
        if (++tries < 3)
        {
            t.nextGossipTry = now + 20000;
            if (bot->isMoving())
                bot->StopMoving();
            return true;
        }
    }
    t.gossipUsed.insert(key);
    if (bot->isMoving())
        bot->StopMoving();
    return true;
}

static constexpr uint32 SHELTER_TRIPS = 4;   // per run, those with a dead member apart

// The lead on shelled ground does not wait or rest there: with a member dead, hurt or far behind it goes to the shelter, where the
// party gathers. True while it walks there. Gate of the Setting Sun: nearly all deaths were bombs on one
// ramp, most of them of members that had just got up.
bool BotLifeMgr::ShelledGroundTick(Player* bot, BotLifeInfo& t, uint32 now)
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    if (!bot->IsAlive() || bot->IsBeingTeleported() || !BotLifeShelledGround(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ())
        || !BotLifeShelter(bot, x, y, z) || GroupHasPlayer(bot))
        return false;
    bool unfit = bot->GetHealthPct() < 60.0f, dead = false;
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member != bot)
                {
                    dead = dead || !member->IsAlive();
                    unfit = unfit || member->FindMap() != bot->FindMap() || !member->IsAlive() || member->GetHealthPct() < 60.0f
                        || bot->GetExactDist(member) > 50.0f;
                }
    if (!unfit)
        return false;
    // a new trip: the last one ended, or it takes too long. Without a dead member only so many per run, or the lead goes to and fro
    if (!t.shelterTick || now - t.shelterTick > 10000 || now - t.shelterSince > 30000)
    {
        if (!dead && t.shelterTrips >= SHELTER_TRIPS)
            return false;
        if (!dead)
            ++t.shelterTrips;
        t.shelterSince = now;
        BL_LOG_INFO("playerbots", "BotLife {}: map {} leaves the shelled ground at {:.0f} {:.0f} {:.0f} for {:.0f} {:.0f} {:.0f}, member dead {}, trip {} of {}",
            bot->GetName(), bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), x, y, z, dead ? 1 : 0, t.shelterTrips, SHELTER_TRIPS);
    }
    t.shelterTick = now;
    t.resting = false;
    t.lootTarget.Clear();
    t.dungeonTarget = 0;
    t.dungeonGateTarget = false;
    t.dungeonEngageSince = 0;
    t.hasDest = false;
    if (bot->IsSitState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);
    if (!bot->isMoving() || now - t.lastMoveOrder > 2500)
    {
        bot->GetMotionMaster()->MovePoint(0, x, y, z, true);
        t.lastMoveOrder = now;
    }
    return true;
}

// Once the boss of BotLifeBossObjectList is down the lead uses his objects, the nearest first; true while it is busy with them
bool BotLifeMgr::BossObjectTick(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsAlive() || bot->IsInCombat())
        return false;
    for (BotLifeBossObjects const& b : BotLifeBossObjectList())
    {
        if (b.mapId != bot->GetMapId())
            continue;
        auto const spawnsIt = _instanceSpawns.find(b.mapId);
        auto const objectsIt = s_eventObjects.find(b.mapId);
        if (spawnsIt == _instanceSpawns.end() || objectsIt == s_eventObjects.end())
            continue;
        Map* map = bot->GetMap();
        bool bossDown = false;
        for (BotLifeInstanceSpawn const& s : spawnsIt->second)
            if (s.entry == b.bossEntry)
            {
                Creature* boss = SpawnCreature(map, s.spawnId);
                bossDown = boss ? !boss->IsAlive() : map->GetCreatureRespawnTime(s.spawnId) != 0;
                break;
            }
        if (!bossDown)
            continue;
        DungeonEventObject const* next = nullptr;
        for (DungeonEventObject const& o : objectsIt->second)
        {
            uint32 const nearKey = o.guid | 0x80000000u, farKey = o.guid | 0xC0000000u;
            if (o.entry < b.firstObject || o.entry > b.lastObject || !(o.spawnMask & (1u << uint32(map->GetDifficulty())))
                || t.gossipEmpty.count(nearKey) || t.gossipUsed.count(nearKey) || t.gossipUsed.count(farKey))
                continue;
            if (!next || bot->GetExactDist(o.x, o.y, o.z) < bot->GetExactDist(next->x, next->y, next->z))
                next = &o;
        }
        if (!next)
            continue;
        uint32 const farKey = next->guid | 0xC0000000u;
        if (GameObject* go = bot->FindNearestGameObject(next->entry, 60.0f))
            if (go->HasFlag(GAMEOBJECT_FIELD_FLAGS, GO_FLAG_NOT_SELECTABLE))
            {
                t.gossipUsed.insert(farKey);   // used already, by a player of the group
                return true;
            }
        t.dungeonTarget = 0;
        t.dungeonGateTarget = false;
        t.dungeonEngageSince = 0;
        t.hasDest = false;
        // the rest of the way and the click are those of every event object, with a time limit of their own
        if (bot->GetExactDist(next->x, next->y, next->z) < 20.0f && std::fabs(bot->GetPositionZ() - next->z) < 6.0f)
        {
            uint32& spent = t.gossipEmpty[0x68000000u | next->entry];   // a minute next to it, then it is given up
            spent += t.bossObjectTick ? std::min<uint32>(now - t.bossObjectTick, 2000) : 0;
            t.bossObjectTick = now;
            if (spent > 60000)
            {
                t.gossipUsed.insert(farKey);
                BL_LOG_INFO("playerbots", "BotLife {}: map {} gives up event object {}", bot->GetName(), bot->GetMapId(), next->entry);
                return true;
            }
            t.nextGossipTry = std::min(t.nextGossipTry, now + 5000);
            TryEventGossip(botAI, t, now);
            return true;
        }
        if (GossipApproachTimedOut(bot, t, farKey, std::to_string(next->entry), now, 90000))
            return true;
        if (!bot->isMoving() || now - t.lastMoveOrder > 2500)
        {
            bot->GetMotionMaster()->MovePoint(0, next->x, next->y, next->z, true);
            t.lastMoveOrder = now;
        }
        return true;
    }
    return false;
}

// the lead walks to the NPC of s_doorNpcs and asks him to open his door; true while it does so
bool BotLifeMgr::DoorNpcTick(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsAlive() || bot->IsInCombat())
        return false;
    for (BotLifeDoorNpc const& d : s_doorNpcs)
    {
        if (d.mapId != bot->GetMapId())
            continue;
        auto npcsIt = s_eventNpcs.find(d.mapId);
        auto spawnsIt = _instanceSpawns.find(d.mapId);
        if (npcsIt == s_eventNpcs.end() || spawnsIt == _instanceSpawns.end())
            continue;
        Map* map = bot->GetMap();
        bool bossDown = false;
        for (BotLifeInstanceSpawn const& s : spawnsIt->second)
            if (s.entry == d.afterBossEntry)
            {
                Creature* boss = SpawnCreature(map, s.spawnId);
                bossDown = boss ? !boss->IsAlive() : map->GetCreatureRespawnTime(s.spawnId) != 0;
                break;
            }
        if (!bossDown)
            continue;
        for (DungeonQuestNpc const& n : npcsIt->second)
        {
            uint32 const key = n.spawnId | 0x40000000u;   // the walk to a far event NPC, as TryEventGossip keys it
            if (n.entry != d.npcEntry || t.gossipUsed.count(n.spawnId) || t.gossipUsed.count(key))
                continue;
            Creature* npc = SpawnCreature(map, n.spawnId);
            if (npc && (!npc->IsAlive() || !npc->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_GOSSIP)))
                continue;   // already asked (by a player of the group): he has nothing to say any more
            if (npc && GossipReached(bot, npc))
            {
                bot->StopMoving();
                t.nextGossipTry = 0;
                if (!TryEventGossip(botAI, t, now, npc))
                    return false;
                t.escortNpc.Clear();   // he opens the door on his own, nobody has to stay with him
                return true;
            }
            if (now < t.doorNpcCheck)
                return false;
            float const x = npc ? npc->GetPositionX() : n.x, y = npc ? npc->GetPositionY() : n.y, z = npc ? npc->GetPositionZ() : n.z;
            PathGenerator path(bot);
            path.CalculatePath(x, y, z, false);
            if ((path.GetPathType() & PATHFIND_NOPATH) || ClosedDoorOnPath(bot, path))
            {
                t.doorNpcCheck = now + 5000;
                return false;
            }
            if (GossipApproachTimedOut(bot, t, key, std::to_string(n.entry), now, 150000))
                return true;
            if (!bot->isMoving() || now - t.lastMoveOrder > 2500)
            {
                bot->GetMotionMaster()->MovePoint(0, x, y, z, true);
                t.lastMoveOrder = now;
            }
            t.dungeonTarget = 0;
            t.dungeonGateTarget = false;
            t.dungeonEngageSince = 0;
            t.hasDest = false;
            return true;
        }
    }
    return false;
}

// true while the lead stands at an altar of s_altarBosses that it clicked, until the boss is awake (then the fight takes over)
bool BotLifeMgr::AltarBossTick(BotLifeInfo& t, Player* bot, uint32 now)
{
    if (!t.altarBossAt)
        return false;
    if (!bot->IsAlive() || bot->IsInCombat())
        return false;   // looked at again after the fight: won, or lost and the boss sleeps again
    if (now - t.altarBossAt < ALTAR_BOSS_WAIT)
    {
        if (bot->isMoving())
            bot->StopMoving();
        return true;
    }
    t.altarBossAt = 0;
    for (BotLifeAltarBoss const& a : s_altarBosses)
    {
        if (a.mapId != bot->GetMapId())
            continue;
        // every click also brings another sleeping one, which stays asleep when the fight is won
        if (Creature* dead = bot->FindNearestCreature(a.boss, 60.0f, false))
        {
            // the kill hook only hears of a last blow by a player, not by a pet, and he has no spawn to look at afterwards
            BL_LOG_INFO("playerbots", "BotLife {}: map {} boss {} lies dead after click {} on the altar, last encounter down {}", bot->GetName(),
                bot->GetMapId(), a.boss, t.altarBossClicks, BotLifeFinalBossDown(bot, t.dungeonLfgId) ? 1 : 0);
            BotLifeNoteFinalBossKill(dead);
            return false;
        }
        Creature* boss = bot->FindNearestCreature(a.boss, 60.0f, true);
        GameObject* altar = bot->FindNearestGameObject(a.altar, 15.0f);
        bool const asleep = boss && boss->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NOT_SELECTABLE);
        BL_LOG_INFO("playerbots", "BotLife {}: map {} boss {} after click {} on the altar: {}", bot->GetName(), bot->GetMapId(), a.boss, t.altarBossClicks,
            !boss ? "not there" : asleep ? "asleep" : "awake");
        if (!altar && t.altarBossVisits < ALTAR_BOSS_CLICKS)
            t.gossipUsed.erase(t.altarBossKey);   // back from the entrance after a wipe: the altar has to be clicked again
        if (!asleep || !altar || t.altarBossClicks >= ALTAR_BOSS_CLICKS)
            return false;
        altar->Use(bot);
        bot->InterruptNonMeleeSpells(true);
        t.altarBossAt = now;
        ++t.altarBossClicks;
        return true;
    }
    return false;
}

// walks the lead to a point of s_advancePoints; true while it walks there or holds the point for the stretch that runs
bool BotLifeMgr::AdvanceTick(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsAlive() || bot->IsInCombat())
        return false;
    for (std::size_t i = 0; i < std::size(s_advancePoints); ++i)
    {
        BotLifeAdvancePoint const& p = s_advancePoints[i];
        if (p.mapId != bot->GetMapId())
            continue;
        InstanceScript* instance = bot->GetInstanceScript();
        uint32 const key = 0x60000000u | uint32(i);
        // the stretch is done, but its boss still talks and cannot be attacked: the lead turned back to the trash far behind it
        if (p.holdBoss && instance && instance->GetBossState(p.after) == DONE && instance->GetData(p.data) == DONE
            && bot->GetExactDist(p.x, p.y, p.z) < 60.0f)
        {
            uint32 const doneSince = t.gossipEmpty.try_emplace(key | 0x4000u, now).first->second;   // BossesFirst reads it too
            Creature* boss = bot->FindNearestCreature(p.holdBoss, 150.0f, true);
            if (boss && boss->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE) && now - doneSince < 60000)
            {
                t.dungeonTarget = 0;
                t.dungeonGateTarget = false;
                t.dungeonEngageSince = 0;
                t.hasDest = false;
                return true;
            }
        }
        if (!instance || t.gossipUsed.count(key) || t.gossipUsed.count(key | 0x1000u) || instance->GetBossState(p.after) != DONE || instance->GetData(p.data) == DONE)
            continue;
        // next to an event object 25 yards will do, the lead walks on to the object: two leads stood 13 yards off until they gave up
        bool const there = bot->GetExactDist(p.x, p.y, p.z) < (p.trigger ? 10.0f : 25.0f);
        if (there && !p.trigger)
        {
            // the event object is next to it and comes first: the lead kept chasing bombardiers in the air that it cannot reach
            // a time of its own, the walk to the object uses the one of GossipApproachTimedOut: two minutes at the object, without
            // the fights and the way back after a wipe; then the point is given up
            uint32& spent = t.gossipEmpty[key | 0x2000u];
            uint32& lastTick = t.gossipEmpty[key | 0x8000u];
            spent += lastTick ? std::min<uint32>(now - lastTick, 5000) : 0;
            lastTick = now;
            if (spent > 120000)
            {
                t.gossipUsed.insert(key | 0x1000u);
                BL_LOG_INFO("playerbots", "BotLife {}: map {} gives up the event object at {:.0f} {:.0f} {:.0f}", bot->GetName(), bot->GetMapId(), p.x, p.y, p.z);
                continue;
            }
            t.dungeonTarget = 0;
            t.hasDest = false;
            t.nextGossipTry = std::min(t.nextGossipTry, now + 5000);
            TryEventGossip(botAI, t, now);
            return true;
        }
        if (there && instance->GetData(p.data) != IN_PROGRESS)
            t.areaTriggersFired.erase(p.trigger);   // used up without a running stretch (a wipe ended it): set it off again
        if (!there)
        {
            PathGenerator path(bot);
            path.CalculatePath(p.x, p.y, p.z, false);
            if (p.setDown && path.GetPathType() != PATHFIND_NORMAL && !RealPlayerNear(bot, 100000.0f))
            {
                // three times at most, a minute apart: a wipe before the object was used brings the party back to the entrance
                uint32 const lastKey = key | 0x80000000u;
                auto const last = t.gossipEmpty.find(lastKey);
                if (last != t.gossipEmpty.end() && now - last->second < 60000)
                    continue;
                if (t.gossipEmpty[key] >= 3)
                {
                    t.gossipUsed.insert(key);
                    continue;
                }
                ++t.gossipEmpty[key];
                t.gossipEmpty[lastKey] = now;
                t.gossipEmpty.erase(key | 0x2000u);   // a new visit has its own time for the object
                BL_LOG_INFO("playerbots", "BotLife {}: map {} sets the party down at {:.0f} {:.0f} {:.0f}: no path from {:.0f} {:.0f} {:.0f}", bot->GetName(),
                    bot->GetMapId(), p.x, p.y, p.z, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
                if (Group* group = bot->GetGroup())
                    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                        if (Player* member = ref->GetSource())
                            if (member->GetMap() == bot->GetMap() && member->IsAlive())
                                QueueTeleport(member, p.mapId, p.x + frand(-2.0f, 2.0f), p.y + frand(-2.0f, 2.0f), p.z + 0.5f, bot->GetOrientation());
                t.dungeonTarget = 0;
                t.hasDest = false;
                t.path.clear();
                Count(BLC_UNSTUCK);
                return true;
            }
            if (path.GetPathType() & PATHFIND_NOPATH)
                continue;
        }
        // two minutes for the walk, five at the point; a fight on the way starts the time again
        if (GossipApproachTimedOut(bot, t, there ? key : key | 0x1000u, there ? "point" : "point (walk)", now, there ? 300000 : 120000))
            return true;
        if (!there && (!bot->isMoving() || now - t.lastMoveOrder > 2500))
        {
            bot->GetMotionMaster()->MovePoint(0, p.x, p.y, p.z, true);
            t.lastMoveOrder = now;
        }
        t.dungeonTarget = 0;
        t.dungeonGateTarget = false;
        t.dungeonEngageSince = 0;
        t.hasDest = false;
        return true;
    }
    return false;
}

// Doom'rel starts the event and both doors of the tomb shut: a member still outside would be locked out, so the lead
// walks to him and talks only when every member is inside, alive and out of combat. The instance state decides, not gossipUsed,
// so after a wipe (the instance resets the event) he is asked again.
bool BotLifeMgr::BrdTombTick(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now, bool nothingReachable)
{
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != BRD_MAP || !bot->IsAlive() || bot->IsInCombat())
        return false;
    bool const inside = InTombOfSeven(bot);
    if (!inside && !nothingReachable)
        return false;
    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance || instance->GetData(BRD_DATA_TOMB_OF_SEVEN) == DONE)
        return false;
    if (instance->GetData(BRD_DATA_TOMB_OF_SEVEN) == IN_PROGRESS)
    {
        // The seven come one by one, 30 s apart, and the event starts over when the one that is up has nobody to fight for 15 s.
        // Between two of them the lead stays where it is; it lets go after two minutes without a fight, in case nobody comes.
        if (!inside)
            return false;
        if (!t.tombHoldTick || now - t.tombHoldTick > 5000)
        {
            t.tombHoldSince = now;
            BL_LOG_INFO("playerbots", "BotLife {}: map {} stays in the tomb for the next of the seven", bot->GetName(), bot->GetMapId());
        }
        t.tombHoldTick = now;
        if (now - t.tombHoldSince > 2 * MINUTE * IN_MILLISECONDS)
            return false;
        if (bot->isMoving())
            bot->StopMoving();
        t.dungeonTarget = 0;
        t.dungeonGateTarget = false;
        t.dungeonEngageSince = 0;
        t.doorBlockedSince = 0;
        t.hasDest = false;
        return true;
    }
    auto spawnsIt = _instanceSpawns.find(BRD_MAP);
    if (!inside && spawnsIt != _instanceSpawns.end())
        for (BotLifeInstanceSpawn const& s : spawnsIt->second)
            if (s.entry == BRD_NPC_DOOMREL && OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))
                return false;   // the Detention Block wing has no business here
    Creature* doomrel = bot->FindNearestCreature(BRD_NPC_DOOMREL, 250.0f);
    if (!doomrel || doomrel->IsInCombat() || bot->IsHostileTo(doomrel) || !doomrel->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_GOSSIP))
        return false;
    if (!GossipReached(bot, doomrel))
    {
        if (!inside)
        {
            PathGenerator path(bot);
            path.CalculatePath(doomrel->GetPositionX(), doomrel->GetPositionY(), doomrel->GetPositionZ(), false);
            if ((path.GetPathType() & PATHFIND_NOPATH) || ClosedDoorOnPath(bot, path))
                return false;
        }
        if (!bot->isMoving() || now - t.lastMoveOrder > 2500)
        {
            bot->GetMotionMaster()->MovePoint(0, doomrel->GetPositionX(), doomrel->GetPositionY(), doomrel->GetPositionZ(), true);
            t.lastMoveOrder = now;
        }
    }
    else
    {
        if (bot->isMoving())
            bot->StopMoving();
        // a finder bot left behind elsewhere in the dungeon is fetched by nobody (the party summon is for bot
        // parties, LfgBringInBots for bots outside the dungeon) and the lead would wait for ever: after 30 s it is set next to
        // the lead. The first times are forgotten after a minute away from here (PartyLeaderWait holds for 25 s at a time).
        if (now - t.tombCheckAt > 60000)
            t.tombFarSince.clear();
        t.tombCheckAt = now;
        uint32 waiting = 0;
        if (Group* group = bot->GetGroup())
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* member = ref->GetSource())
                {
                    bool const away = member->FindMap() != bot->FindMap() || !InTombOfSeven(member);
                    if (away || !member->IsAlive() || member->IsInCombat())
                        ++waiting;
                    // only living bots on this map and out of combat are moved, never a real player
                    if (!away || !inside || !group->isLFGGroup() || member->FindMap() != bot->FindMap() || !member->IsAlive()
                        || member->IsInCombat() || member->IsBeingTeleported() || !member->GetSession() || !member->GetSession()->IsBot())
                    {
                        t.tombFarSince.erase(member->GetGUID());
                        continue;
                    }
                    auto const since = t.tombFarSince.emplace(member->GetGUID(), now).first;
                    if (now - since->second < 30000)
                        continue;
                    t.tombFarSince.erase(since);
                    BL_LOG_INFO("playerbots", "BotLife {}: map {} brings straggler {} to the tomb ({:.0f} yd away)",
                        bot->GetName(), bot->GetMapId(), member->GetName(), bot->GetExactDist(member));
                    QueueTeleport(member, bot->GetMapId(), bot->GetPositionX() + frand(-2.0f, 2.0f), bot->GetPositionY() + frand(-2.0f, 2.0f),
                        bot->GetPositionZ() + 0.5f, bot->GetOrientation());
                    Count(BLC_PARTY_SUMMON);
                }
        if (!waiting)
        {
            uint32 const key = EventNpcKey(doomrel);
            t.gossipUsed.erase(key);
            if (TryEventGossip(botAI, t, now, doomrel))
            {
                t.gossipUsed.erase(key);
                t.escortNpc.Clear();   // he is an enemy now, not somebody to follow
                t.nextGossipTry = now + 10000;
            }
        }
        else
        {
            // once per 30 s per lead: kept with the bot, a thread_local table gave one line per map update thread
            if (!t.tombWaitLogAt || now - t.tombWaitLogAt >= 30000)
            {
                t.tombWaitLogAt = now;
                BL_LOG_INFO("playerbots", "BotLife {}: map {} waits at Doom'rel, {} group members not inside and ready",
                    bot->GetName(), bot->GetMapId(), waiting);
            }
        }
    }
    t.dungeonTarget = 0;
    t.dungeonGateTarget = false;
    t.dungeonEngageSince = 0;
    t.doorBlockedSince = 0;
    t.hasDest = false;
    return true;
}

// The Black Morass: everything that comes out of a rift is summoned and in no spawn list, and the lead looked for such a
// creature only when no listed target was left. The map lists 163 animals of the swamp, so it hunted crocolisks while the shield
// of Medivh ran out. While the event runs it goes for the nearest rift guard or boss, then for what attacks Medivh, and otherwise
// stands by him. Before the event it goes straight to him, which starts it. After it nothing changes. True while the event keeps the lead busy.
bool BotLifeMgr::BlackMorassTick(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now, uint32 tickDelta)
{
    static constexpr uint32 BM_MAP = 269;
    static constexpr uint32 BM_DATA_EVENT = 1;                 // TYPE_MEDIVH (the_black_morass.h)
    static constexpr uint32 BM_DATA_MEDIVH = 10;               // DATA_MEDIVH
    static constexpr uint32 BM_TARGET_LIMIT = 3 * MINUTE * IN_MILLISECONDS;
    static constexpr uint32 BM_RIFT_GUARDS[] = { 21104, 17839, 17879, 17880, 17881 };      // Rift Keeper, Rift Lord, the three bosses
    static constexpr uint32 BM_ATTACKERS[] = { 17835, 21818, 17892, 18994, 18995 };        // the Infinite mobs
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != BM_MAP || !bot->IsAlive() || bot->IsInCombat())
        return false;
    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance || (instance->GetData(BM_DATA_EVENT) != IN_PROGRESS && instance->GetData(BM_DATA_EVENT) != NOT_STARTED))
        return false;
    Creature* medivh = bot->GetMap()->GetCreature(instance->GetGuidData(BM_DATA_MEDIVH));
    if (!medivh || !medivh->IsAlive())
        return false;
    // The event starts when a player comes within 10 yards of Medivh. Going from animal to animal the lead got there after 9 to 17
    // minutes, or not at all in 18 (three of six test runs). What attacks on the way is fought as usual.
    if (instance->GetData(BM_DATA_EVENT) == NOT_STARTED)
    {
        t.state = BotLifeState::GO_GRIND;
        t.dungeonTarget = 0;
        t.dungeonGateTarget = false;
        t.dungeonEngageSince = 0;
        float const mx = medivh->GetPositionX(), my = medivh->GetPositionY();
        if (!t.hasDest || t.destMap != BM_MAP || std::fabs(t.destX - mx) > 5.0f || std::fabs(t.destY - my) > 5.0f)
            SetDest(t, BM_MAP, mx, my, medivh->GetPositionZ(), 5.0f);
        Travel(bot, t, now);
        return t.hasDest;   // given up as unreachable: the targets of the swamp, and a new try after the next one
    }

    auto usable = [&](Creature* c)
    {
        return c->IsAlive() && !c->IsInEvadeMode() && !t.dungeonDynSkip.count(c->GetGUID()) && bot->IsValidAttackTarget(c);
    };
    auto nearest = [&](WorldObject const* from, uint32 const* first, uint32 const* last, float range)
    {
        Creature* best = nullptr;
        for (uint32 const* entry = first; entry != last; ++entry)
        {
            std::list<Creature*> found;
            from->GetCreatureListWithEntryInGrid(found, *entry, range);
            for (Creature* c : found)
                if (usable(c) && (!best || bot->GetExactDist(c) < bot->GetExactDist(best)))
                    best = c;
        }
        return best;
    };
    // the target it is on its way to stays the target, or it would turn round for every new one
    Creature* target = t.dungeonDynTarget.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*bot, t.dungeonDynTarget);
    if (target && !usable(target))
        target = nullptr;
    if (target)
    {
        t.dungeonDynActive += tickDelta;
        if (t.dungeonDynActive > BM_TARGET_LIMIT)
        {
            BL_LOG_INFO("playerbots", "BotLife {}: map {} gives up on {} ({}) at dist {:.0f}", bot->GetName(), bot->GetMapId(),
                target->GetName(), target->GetEntry(), bot->GetExactDist(target));
            t.dungeonDynSkip.insert(target->GetGUID());
            target = nullptr;
        }
    }
    if (!target)
    {
        t.dungeonDynTarget.Clear();
        target = nearest(medivh, std::begin(BM_RIFT_GUARDS), std::end(BM_RIFT_GUARDS), 250.0f);
        if (!target)
            target = nearest(medivh, std::begin(BM_ATTACKERS), std::end(BM_ATTACKERS), 60.0f);
        if (target)
        {
            t.dungeonDynTarget = target->GetGUID();
            t.dungeonDynActive = 0;
            BL_LOG_INFO("playerbots", "BotLife {}: map {} rift target {} ({}) at dist {:.0f}", bot->GetName(), bot->GetMapId(),
                target->GetName(), target->GetEntry(), bot->GetExactDist(target));
        }
    }
    t.state = BotLifeState::GO_GRIND;
    t.dungeonTarget = 0;
    t.dungeonGateTarget = false;
    t.dungeonEngageSince = 0;
    if (target)
    {
        if (!EngageUnlistedTarget(botAI, t, target, now))
        {
            t.dungeonDynSkip.insert(target->GetGUID());
            t.dungeonDynTarget.Clear();
        }
        return true;
    }
    if (bot->GetExactDist(medivh) <= 15.0f)
    {
        t.hasDest = false;
        return true;
    }
    float const x = medivh->GetPositionX(), y = medivh->GetPositionY(), z = medivh->GetPositionZ();
    if (!t.hasDest || t.destMap != BM_MAP || std::fabs(t.destX - x) > 5.0f || std::fabs(t.destY - y) > 5.0f)
        SetDest(t, BM_MAP, x, y, z, 10.0f);
    Travel(bot, t, now);
    return true;
}

// The Blood Furnace after The Maker. Broggok cannot be attacked until the lever in his room has let the prisoners out,
// and Keli'dan is sealed as well, so no target was left: the lead went for the nearest sealed boss, Keli'dan, and from the entrance
// the short way to him runs through the exit door 181766, which only his death opens. The way in is the rear door of The Maker.
// The lever shuts the front door of the room, so it is used only when every member is inside, alive and out of combat. The
// instance state decides, not gossipUsed: after a wipe the script resets the event and the lever is used again.
bool BotLifeMgr::BfBroggokTick(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != BF_MAP || !bot->IsAlive() || bot->IsInCombat())
        return false;
    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance || instance->GetData(BF_DATA_KELIDAN) == DONE)
        return false;
    bool const leverWaits = instance->GetData(BF_DATA_BROGGOK) == NOT_STARTED;
    bool const front = InFrontOfMakerRearDoor(bot);
    if (!front && !leverWaits)
        return false;
    if (front)
    {
        GameObject* rear = bot->GetMap()->GetGameObject(instance->GetGuidData(BF_DATA_MAKER_REAR_DOOR));
        if (!rear || rear->GetGoState() == GO_STATE_READY)
            return false;   // The Maker first
    }
    if (!t.bfTickAt || now - t.bfTickAt > 60000)
        t.bfSince = now;
    t.bfTickAt = now;
    if (now - t.bfSince > BF_ROUTE_LIMIT)
        return false;

    auto walk = [&](float x, float y, float z, float reach, char const* what)
    {
        if (!t.hasDest || t.destMap != BF_MAP || std::fabs(t.destX - x) > 1.0f || std::fabs(t.destY - y) > 1.0f)
        {
            BL_LOG_INFO("playerbots", "BotLife {}: map {} walks to {} ({:.0f} yd away)", bot->GetName(), bot->GetMapId(), what,
                bot->GetExactDist(x, y, z));
            SetDest(t, BF_MAP, x, y, z, reach);
        }
        Travel(bot, t, now);
    };
    auto busy = [&]()
    {
        t.state = BotLifeState::GO_GRIND;
        t.dungeonTarget = 0;
        t.dungeonGateTarget = false;
        t.dungeonEngageSince = 0;
        t.dungeonSealedTarget = 0;
        t.doorBlockedSince = 0;
        return true;
    };

    if (front)
    {
        walk(327.0f, 160.0f, 10.0f, 3.0f, "the rear door of The Maker, the way to Broggok");
        return busy();
    }
    GameObject* lever = InBroggokRoom(bot) ? bot->FindNearestGameObject(BF_GO_LEVER, 150.0f) : nullptr;
    if (!lever || bot->GetExactDist(lever) > INTERACTION_DISTANCE)
    {
        walk(456.6f, 56.5f, 9.6f, 2.0f, "the lever of Broggok");
        return busy();
    }

    if (bot->isMoving())
        bot->StopMoving();
    t.hasDest = false;
    if (now - t.tombCheckAt > 60000)
        t.tombFarSince.clear();
    t.tombCheckAt = now;
    uint32 waiting = 0;
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
            {
                bool const away = member->FindMap() != bot->FindMap() || !InBroggokRoom(member);
                if (away || !member->IsAlive() || member->IsInCombat())
                    ++waiting;
                // as in the tomb of Blackrock Depths: only a living finder bot on this map and out of combat is brought, never a player
                if (!away || !group->isLFGGroup() || member->FindMap() != bot->FindMap() || !member->IsAlive() || member->IsInCombat()
                    || member->IsBeingTeleported() || !member->GetSession() || !member->GetSession()->IsBot())
                {
                    t.tombFarSince.erase(member->GetGUID());
                    continue;
                }
                auto const since = t.tombFarSince.emplace(member->GetGUID(), now).first;
                if (now - since->second < 30000)
                    continue;
                t.tombFarSince.erase(since);
                BL_LOG_INFO("playerbots", "BotLife {}: map {} brings straggler {} to the lever of Broggok ({:.0f} yd away)",
                    bot->GetName(), bot->GetMapId(), member->GetName(), bot->GetExactDist(member));
                QueueTeleport(member, bot->GetMapId(), bot->GetPositionX() + frand(-2.0f, 2.0f), bot->GetPositionY() + frand(0.0f, 3.0f),
                    bot->GetPositionZ() + 0.5f, bot->GetOrientation());
                Count(BLC_PARTY_SUMMON);
            }
    if (!waiting)
    {
        lever->Use(bot);
        BL_LOG_INFO("playerbots", "BotLife {}: map {} uses the lever of Broggok, event state {}", bot->GetName(), bot->GetMapId(),
            instance->GetData(BF_DATA_BROGGOK));
    }
    else if (!t.tombWaitLogAt || now - t.tombWaitLogAt >= 30000)
    {
        t.tombWaitLogAt = now;
        BL_LOG_INFO("playerbots", "BotLife {}: map {} waits at the lever of Broggok, {} group members not inside and ready",
            bot->GetName(), bot->GetMapId(), waiting);
    }
    return busy();
}

// Gizrul the Slavener is in no spawn list: the lead would only have looked for him once every listed target was down.
// For two minutes after Halycon's death he goes first when he is there. No Gizrul: nothing to wait for. True while the lead goes for him.
bool BotLifeMgr::LbrsGizrulTick(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    if (t.dungeonWingList != LBRS_DUNGEON || !bot->IsAlive() || bot->IsInCombat())
        return false;
    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance || instance->GetBossState(LBRS_DATA_HALYCON) != DONE || instance->GetBossState(LBRS_DATA_GIZRUL) == DONE)
        return false;
    if (t.gizrulInstance != bot->GetInstanceId())
    {
        t.gizrulInstance = bot->GetInstanceId();
        t.gizrulSince = now;
    }
    if (now - t.gizrulSince > LBRS_GIZRUL_LIMIT)
        return false;
    Creature* gizrul = bot->FindNearestCreature(LBRS_NPC_GIZRUL, 200.0f);
    if (!gizrul || gizrul->GetSpawnId() || gizrul->IsInEvadeMode() || t.dungeonDynSkip.count(gizrul->GetGUID())
        || !bot->IsValidAttackTarget(gizrul, nullptr, nullptr, true))
        return false;
    t.dungeonTarget = 0;
    t.dungeonGateTarget = false;
    if (!EngageUnlistedTarget(botAI, t, gizrul, now))
    {
        t.dungeonDynSkip.insert(gizrul->GetGUID());
        return false;
    }
    t.state = BotLifeState::GO_GRIND;
    return true;
}

// The back door of the Grim Guzzler is broken by Private Rocknot once he has had three rounds of Dark Iron Ale (quest
// 4295, npc_rocknot). The bots do as a party does: buy the mugs from Plugger Spazzring and hand them in. A group of bots starts the
// Upper City behind that door, a dungeon finder group at the entrance comes through here. When it cannot be done (Plugger or Rocknot
// dead, no money, five minutes without a round) the door is set open, as with the Grim Guzzler Key in Plugger's pocket.
// True while the lead is busy with it.
bool BotLifeMgr::BrdBarTick(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now, bool nothingReachable)
{
    constexpr uint32 NPC_ROCKNOT = 9503, NPC_PLUGGER = 9499, ITEM_ALE_MUG = 11325, QUEST_ROCKNOTS_ALE = 4295;
    constexpr uint32 BAR_LIMIT = 5 * MINUTE * IN_MILLISECONDS;
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != BRD_MAP || !bot->IsAlive() || bot->IsInCombat())
        return false;
    float const px = bot->GetPositionX(), py = bot->GetPositionY(), pz = bot->GetPositionZ();
    bool const inside = px > 815.0f && px < 920.0f && py > -227.0f && py < -130.0f && pz > -56.0f && pz < -38.0f;
    if (!inside && !nothingReachable)
        return false;
    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance || instance->GetData(BRD_DATA_BAR) == DONE)
        return false;
    GameObject* door = bot->FindNearestGameObject(BRD_GO_BAR_DOOR, 250.0f);
    if (!door || door->GetGoState() != GO_STATE_READY)
        return false;
    auto spawnsIt = _instanceSpawns.find(BRD_MAP);
    if (spawnsIt != _instanceSpawns.end())
        for (BotLifeInstanceSpawn const& s : spawnsIt->second)
            if (s.entry == BRD_NPC_DOOMREL && OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))
                return false;   // the Detention Block wing does not go to the Upper City

    Creature* rocknot = bot->FindNearestCreature(NPC_ROCKNOT, 250.0f);
    Creature* plugger = bot->FindNearestCreature(NPC_PLUGGER, 250.0f);
    if (!inside)
    {
        if (!rocknot)
            return false;
        PathGenerator path(bot);
        path.CalculatePath(rocknot->GetPositionX(), rocknot->GetPositionY(), rocknot->GetPositionZ(), false);
        if ((path.GetPathType() & PATHFIND_NOPATH) || ClosedDoorOnPath(bot, path))
            return false;
    }

    // the time starts again after a minute away from this
    if (!t.barProgressAt || now - t.barTickAt > 60000)
        t.barProgressAt = now;
    t.barTickAt = now;

    auto walk = [](Player* who, WorldObject const* to)
    {
        if (!who->isMoving())
            who->GetMotionMaster()->MovePoint(0, to->GetPositionX(), to->GetPositionY(), to->GetPositionZ(), true);
    };
    auto busy = [&]()
    {
        t.dungeonTarget = 0;
        t.dungeonGateTarget = false;
        t.dungeonEngageSince = 0;
        t.doorBlockedSince = 0;
        t.hasDest = false;
        return true;
    };
    auto giveUp = [&](char const* why)
    {
        if (!inside)
            return false;
        door->SetGoState(GO_STATE_ACTIVE);
        BL_LOG_INFO("playerbots", "BotLife {}: map {} sets the back door of the Grim Guzzler open: {}", bot->GetName(), bot->GetMapId(), why);
        return busy();
    };

    if (now - t.barProgressAt > BAR_LIMIT)
        return giveUp("five minutes without a round of ale");
    if (!inside)
    {
        walk(bot, rocknot);
        return busy();
    }
    if (instance->GetData(BRD_DATA_BAR) == SPECIAL)   // third round: he is on his way to the keg and the door
        return busy();
    Quest const* quest = sObjectMgr->GetQuestTemplate(QUEST_ROCKNOTS_ALE);
    if (!quest || !rocknot || bot->IsHostileTo(rocknot))
        return giveUp("Private Rocknot is not there");
    uint32 mugs = 0;
    for (QuestObjective const& objective : quest->GetObjectives())
        if (objective.Type == QUEST_OBJECTIVE_ITEM && uint32(objective.ObjectID) == ITEM_ALE_MUG)
            mugs = uint32(objective.Amount);
    if (!mugs)
        return giveUp("his quest asks for no ale");

    // a round he does not take (quest not open to this bot) must never lead to buying another one
    auto refused = [&](Player* who)
    {
        return who->HasItemCount(ITEM_ALE_MUG, mugs) && (!who->CanRewardQuest(quest, false) || !who->CanRewardQuest(quest, 0, false));
    };
    bool roundRefused = refused(bot);

    // the living bots of the group that are here
    std::vector<Player*> bots;
    bots.push_back(bot);
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member != bot && member->GetSession() && member->GetSession()->IsBot() && member->IsInWorld()
                    && member->FindMap() == bot->FindMap() && !member->IsBeingTeleported())
                {
                    roundRefused = roundRefused || refused(member);
                    if (member->IsAlive() && !member->IsInCombat())
                        bots.push_back(member);
                }

    for (Player* holder : bots)
    {
        if (!holder->HasItemCount(ITEM_ALE_MUG, mugs) || refused(holder))
            continue;
        if (!GossipReached(holder, rocknot))
        {
            walk(holder, rocknot);
            if (holder != bot && !GossipReached(bot, rocknot))
                walk(bot, rocknot);
            return busy();
        }
        holder->StopMoving();
        holder->RewardQuest(quest, 0, rocknot, false);
        t.barProgressAt = now;
        BL_LOG_INFO("playerbots", "BotLife {}: map {} {} gives Private Rocknot a round of ale (bar state {})", bot->GetName(), bot->GetMapId(),
            holder->GetName(), instance->GetData(BRD_DATA_BAR));
        if (instance->GetData(BRD_DATA_BAR) == NOT_STARTED)
            return giveUp("Private Rocknot does not count the round of ale");
        return busy();
    }
    if (roundRefused)
        return giveUp("Private Rocknot takes the ale from none of the bots that carry it");

    if (!plugger || bot->IsHostileTo(plugger))
        return giveUp("Plugger Spazzring sells no ale");
    int32 slot = -1;
    if (VendorItemData const* items = plugger->GetVendorItems())
        for (uint32 i = 0; i < items->GetItemCount(); ++i)
            if (VendorItem const* item = items->GetItem(i))
                if (item->item == ITEM_ALE_MUG && item->Type == ITEM_VENDOR_TYPE_ITEM && !item->ExtendedCost)
                {
                    slot = int32(i);
                    break;
                }
    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(ITEM_ALE_MUG);
    if (slot < 0 || !proto)
        return giveUp("Plugger Spazzring sells no ale");
    for (Player* buyer : bots)
    {
        ItemPosCountVec dest;
        if (!buyer->HasEnoughMoney(uint64(proto->BuyPrice) * mugs)
            || buyer->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, ITEM_ALE_MUG, mugs) != EQUIP_ERR_OK)
            continue;
        if (!GossipReached(buyer, plugger))
        {
            walk(buyer, plugger);
            if (buyer != bot && !GossipReached(bot, plugger))
                walk(bot, plugger);
            return busy();
        }
        buyer->StopMoving();
        buyer->BuyItemFromVendorSlot(plugger->GetGUID(), uint32(slot), ITEM_ALE_MUG, uint8(mugs), NULL_BAG, NULL_SLOT);
        if (buyer->HasItemCount(ITEM_ALE_MUG, mugs))
            return busy();
        return giveUp("the ale could not be bought");
    }
    return giveUp("no bot has the money or the bag space for ale");
}

// the lead clears the way to the Iron Hall as a party does: Flame Keepers down, a bot loots a torch, lights a
// brazier with it, until both burn. True while the leader is busy with that. A real player with a torch may light one too.
bool BotLifeMgr::BrdLyceumTick(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now, bool nothingReachable)
{
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != BRD_MAP || !bot->IsAlive() || bot->IsInCombat())
        return false;
    bool const inside = InLyceum(bot);
    if (!inside && !nothingReachable)
    {
        return false;
    }
    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance || instance->GetData(BRD_DATA_LYCEUM) == DONE)
    {
        return false;
    }
    // a lit brazier stays in its active state; the doors open when both burn
    uint32 lit = 0;
    GameObject* brazier = nullptr;
    for (auto const& b : { std::make_pair(BRD_GO_BRAZIER_N, 1u), std::make_pair(BRD_GO_BRAZIER_S, 2u) })
    {
        GameObject* go = bot->FindNearestGameObject(b.first, 250.0f);
        if (go && go->GetGoState() == GO_STATE_ACTIVE)
        {
            lit |= b.second;
            continue;
        }
        if (go && (!brazier || bot->GetExactDist(go) < bot->GetExactDist(brazier)))
            brazier = go;
    }
    if (!brazier)
    {
        return false;
    }
    if (!inside)
    {
        PathGenerator path(bot);
        path.CalculatePath(brazier->GetPositionX(), brazier->GetPositionY(), brazier->GetPositionZ(), false);
        if ((path.GetPathType() & PATHFIND_NOPATH) || ClosedDoorOnPath(bot, path))
        {
            return false;
        }
    }

    // the time starts again after a minute away from this
    if (!t.lyceumProgressAt || now - t.lyceumTickAt > 60000)
        t.lyceumProgressAt = now;
    t.lyceumTickAt = now;
    if (now - t.lyceumProgressAt > BRD_LYCEUM_LIMIT)
    {
        return false;
    }

    // the living bots of the group that are here; a real player loots and lights for himself
    std::vector<Player*> bots;
    bots.push_back(bot);
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                if (member != bot && member->GetSession() && member->GetSession()->IsBot() && member->IsInWorld()
                    && member->FindMap() == bot->FindMap() && member->IsAlive() && !member->IsInCombat() && !member->IsBeingTeleported())
                    bots.push_back(member);

    auto walk = [](Player* who, WorldObject const* to)
    {
        if (!who->isMoving())
            who->GetMotionMaster()->MovePoint(0, to->GetPositionX(), to->GetPositionY(), to->GetPositionZ(), true);
    };
    auto busy = [&]()
    {
        t.dungeonTarget = 0;
        t.dungeonGateTarget = false;
        t.dungeonEngageSince = 0;
        t.doorBlockedSince = 0;
        t.hasDest = false;
        return true;
    };

    std::list<Creature*> keepers;
    bot->GetCreatureListWithEntryInGrid(keepers, BRD_NPC_FLAME_KEEPER, 200.0f);

    // the torches the bots carry against the braziers that still need one. Another torch is taken from a corpse first: the
    // corpses are gone by the time the group is back from the first brazier. With a torch in hand only a near corpse counts
    // and only for a short time, a torch lasts 300 s
    uint32 const unlit = (lit & 1 ? 0 : 1) + (lit & 2 ? 0 : 1);
    uint32 torches = 0;
    for (Player* holder : bots)
        torches += holder->GetItemCount(BRD_ITEM_TORCH);
    bool const collect = torches < unlit && (!torches || now - t.lyceumProgressAt < BRD_TORCH_COLLECT_TIME);

    // a torch in a corpse that one of the bots may loot
    for (Creature* c : keepers)
    {
        if (!collect)
            break;
        if (c->IsAlive() || !c->HasFlag(OBJECT_FIELD_DYNAMIC_FLAGS, UNIT_DYNFLAG_LOOTABLE))
            continue;
        if (torches && bot->GetExactDist(c) > BRD_TORCH_COLLECT_RANGE)
            continue;
        bool torch = false;
        for (LootItem const& item : c->loot.items)
            torch = torch || (item.itemid == BRD_ITEM_TORCH && !item.is_looted);
        if (!torch)
            continue;
        for (Player* looter : bots)
        {
            if (!looter->IsAllowedToLoot(c))
                continue;
            if (looter->GetExactDist(c) > INTERACTION_DISTANCE - 1.5f)
            {
                if (bot->GetExactDist(c) > INTERACTION_DISTANCE)
                    walk(bot, c);
                walk(looter, c);
            }
            else
            {
                looter->StopMoving();
                uint32 const had = looter->GetItemCount(BRD_ITEM_TORCH);
                LootCorpse(looter, c, false);
                if (looter->GetItemCount(BRD_ITEM_TORCH) > had)
                    t.lyceumProgressAt = now;
            }
            return busy();
        }
    }

    // a torch in the group: to the brazier with it
    for (Player* holder : bots)
    {
        if (!holder->HasItemCount(BRD_ITEM_TORCH, 1))
            continue;
        if (!GossipReached(bot, brazier))
        {
            walk(bot, brazier);
        }
        else
        {
            bot->StopMoving();
            if (!GossipReached(holder, brazier))
            {
                walk(holder, brazier);
            }
            else
            {
                brazier->Use(holder);
                holder->DestroyItemCount(BRD_ITEM_TORCH, 1, true);
                t.lyceumProgressAt = now;
                BL_LOG_INFO("playerbots", "BotLife {}: map {} {} lights {} ({}) with a Shadowforge Torch", bot->GetName(), bot->GetMapId(),
                    holder->GetName(), brazier->GetName(), brazier->GetEntry());
            }
        }
        return busy();
    }

    // no torch to be had: the nearest living Flame Keeper
    Creature* keeper = nullptr;
    for (Creature* c : keepers)
    {
        if (!c->IsAlive() || c->IsInEvadeMode() || (keeper && bot->GetExactDist(c) >= bot->GetExactDist(keeper)))
            continue;
        PathGenerator path(bot);
        path.CalculatePath(c->GetPositionX(), c->GetPositionY(), c->GetPositionZ(), false);
        if ((path.GetPathType() & PATHFIND_NOPATH) || ClosedDoorOnPath(bot, path))
            continue;
        keeper = c;
    }
    if (keeper)
    {
        busy();
        EngageUnlistedTarget(botAI, t, keeper, now);
        t.state = BotLifeState::GO_GRIND;
        return true;
    }

    // nothing the bots can do (a player holds the loot or the torch): wait at the braziers, not on to the doors
    if (!GossipReached(bot, brazier))
        walk(bot, brazier);
    t.dungeonTarget = 0;
    t.dungeonGateTarget = false;
    t.dungeonEngageSince = 0;
    t.doorBlockedSince = 0;
    return true;
}

// Muyoh has nothing to say before the four Fanglords (wailing_caverns.h, data 1-4) are dead
static bool WcFanglordsDead(Player* bot)
{
    InstanceScript* script = bot->GetInstanceScript();
    if (!script)
        return false;
    for (uint32 type = 1; type <= 4; ++type)
        if (script->GetData(type) != DONE)
            return false;
    return true;
}

// walks the lead to Muyoh without the 30 s limit of an ordinary event NPC (the way from the last Fanglord is
// long) and starts his event as a player does. An escort that is already running is taken over.
bool BotLifeMgr::WalkToNaralexDisciple(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    static constexpr uint32 NPC_DISCIPLE_OF_NARALEX = 3678;
    Player* bot = botAI->GetBot();
    if (!BotLifeNaralexOpen(bot))
        return false;
    if (!WcFanglordsDead(bot))
        return false;
    auto npcs = s_eventNpcs.find(bot->GetMapId());
    if (npcs == s_eventNpcs.end())
        return false;
    for (DungeonQuestNpc const& s : npcs->second)
    {
        if (s.entry != NPC_DISCIPLE_OF_NARALEX)
            continue;
        Creature* muyoh = SpawnCreature(bot->GetMap(), s.spawnId);
        if (muyoh && !muyoh->IsAlive())
            return false;
        float const x = muyoh ? muyoh->GetPositionX() : s.x;
        float const y = muyoh ? muyoh->GetPositionY() : s.y;
        float const z = muyoh ? muyoh->GetPositionZ() : s.z;
        t.state = BotLifeState::GO_GRIND;
        t.dungeonEngageSince = 0;
        if (muyoh && muyoh->AI() && muyoh->AI()->IsEscorted())
        {
            t.escortNpc = muyoh->GetGUID();
            t.escortUntil = now + ESCORT_LIMIT;
            return true;
        }
        if (muyoh && GossipReached(bot, muyoh))
        {
            t.hasDest = false;
            t.nextGossipTry = 0;
            TryEventGossip(botAI, t, now, muyoh);
            return true;
        }
        if (!t.hasDest || t.destMap != bot->GetMapId() || std::fabs(t.destX - x) > 5.0f || std::fabs(t.destY - y) > 5.0f)
        {
            BL_LOG_INFO("playerbots", "BotLife {}: map 43 Fanglords are dead, walks to Muyoh ({:.0f} yd) for Mutanus", bot->GetName(),
                bot->GetExactDist(x, y, z));
            SetDest(t, bot->GetMapId(), x, y, z, 2.0f);
        }
        Travel(bot, t, now);
        return true;
    }
    return false;
}

// an object of s_objectOrder whose first object is in this instance and has not been used by the lead yet
static bool WaitsForObject(BotLifeInfo const& t, uint32 mapId, uint32 diffBit, uint32 entry, std::vector<DungeonEventObject> const& objects)
{
    for (BotLifeObjectOrder const& order : s_objectOrder)
        if (order.mapId == mapId && order.object == entry)
            for (DungeonEventObject const& o : objects)
                if (o.entry == order.after && (o.spawnMask & diffBit) && !t.gossipUsed.count(o.guid | 0x80000000u)
                    && !OutsideWing(t.dungeonWingArea, t.dungeonWingList, o.guid | 0x80000000u, o.area))
                    return true;
    return false;
}

bool BotLifeMgr::TryEventGossip(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now, Creature* forced)
{
    Player* bot = botAI->GetBot();
    if (now < t.nextGossipTry)
        return false;
    // The walks below ignore doors. Nothing behind a held door is picked with a real player in the group, or while a group of
    // bots still waits for the door (after the five minutes it goes on through it, as LeaderRouteBlocked does)
    bool const keepDoors = GroupHasPlayer(bot) || (t.doorBlockedSince && now - t.doorBlockedSince < 300000);
    auto behindDoor = [&](float x, float y, float z)
    {
        if (!keepDoors || bot->GetExactDist(x, y, z) < INTERACTION_DISTANCE)
            return false;
        PathGenerator path(bot);
        path.CalculatePath(x, y, z, false);
        return ClosedDoorOnPath(bot, path) != nullptr;
    };
    // five event NPCs / buttons per run; the door objects (sixteen staff fragments in End Time) apart
    bool const clicksDone = t.gossipUsed.size() >= 5;
    uint32 const usedForGood = 0xFFFFFFFFu;

    std::list<Creature*> npcs;
    EventNpcCheck check{ bot, t };
    Trinity::CreatureListSearcher<EventNpcCheck> searcher(bot, npcs, check);
    CellCoord pair(Trinity::ComputeCellCoord(bot->GetPositionX(), bot->GetPositionY()));
    Cell cell(pair);
    cell.SetNoCreate();
    TypeContainerVisitor<Trinity::CreatureListSearcher<EventNpcCheck>, GridTypeMapContainer> visitor(searcher);
    cell.Visit(pair, visitor, *bot->GetMap(), *bot, 400.0f);   // the check keeps spawned ones to 100 yd
    Creature* npc = nullptr;
    for (Creature* c : npcs)
        if (!clicksDone && (!npc || bot->GetExactDist(c) < bot->GetExactDist(npc))
            && !behindDoor(c->GetPositionX(), c->GetPositionY(), c->GetPositionZ()))
            npc = c;
    if (forced)   // the caller chose the NPC and stands next to it
        npc = forced;
    if (!npc)
    {
        // no NPC: a scripted lever / button / goober nearby (Broggok's cells, Sunken Temple statues, ...)
        {
            GameObject* best = nullptr;
            std::list<GameObject*> gos;
            // a clickable scripted object of the door type (Signal Flame, Gate of the Setting Sun; Iron Gate,
            // Scholomance): in a dungeon that is not a raid, whatever its open state, within 150 yards
            bool const doorsToo = bot->GetMap()->IsNonRaidDungeon();
            auto clickableDoor = [&](GameObject* go)
            {
                if (!doorsToo || go->GetGoType() != GAMEOBJECT_TYPE_DOOR || !go->GetScriptId())
                    return false;
                if (go->HasFlag(GAMEOBJECT_FIELD_FLAGS, GO_FLAG_NOT_SELECTABLE | GO_FLAG_INTERACT_COND | GO_FLAG_LOCKED | GO_FLAG_IN_USE))
                    return false;
                uint32 const key = uint32(go->GetDBTableGUIDLow()) | 0x80000000u;
                auto empty = t.gossipEmpty.find(key);   // changed nothing before: again after the next boss
                if (empty != t.gossipEmpty.end() && empty->second == usedForGood)
                    return false;                       // used
                return empty == t.gossipEmpty.end() || empty->second != t.dungeonBosses;
            };
            auto goCheck = [&](GameObject* go)
            {
                if (!go->isSpawned() || IsBrdBrazier(go->GetEntry()) || t.gossipUsed.count(uint32(go->GetDBTableGUIDLow()) | 0x80000000u))
                    return false;
                if (clickableDoor(go))
                    return bot->IsWithinDistInMap(go, 150.0f);
                // the kegs: three of them, not one of the five (as the door objects)
                if (go->GetEntry() == GO_THUNDERBREW_KEG)
                    return go->GetGoType() == GAMEOBJECT_TYPE_GOOBER && go->GetGoState() == GO_STATE_READY
                        && !t.gossipEmpty.count(uint32(go->GetDBTableGUIDLow()) | 0x80000000u)
                        && bot->IsWithinDistInMap(go, 60.0f) && std::fabs(bot->GetPositionZ() - go->GetPositionZ()) < 12.0f;
                // the four fires: all of them are needed, so not from the five either
                if (IsFireOfAkuMai(go->GetEntry()))
                    return go->GetGoType() == GAMEOBJECT_TYPE_BUTTON && !go->HasFlag(GAMEOBJECT_FIELD_FLAGS, GO_FLAG_NOT_SELECTABLE)
                        && !t.gossipEmpty.count(uint32(go->GetDBTableGUIDLow()) | 0x80000000u)
                        && bot->IsWithinDistInMap(go, 60.0f) && std::fabs(bot->GetPositionZ() - go->GetPositionZ()) < 12.0f;
                if (clicksDone)
                    return false;
                // an altar (summoning ritual) with a script too: Altar of the Keepers / of Archaedas in Uldaman
                // on the bot's own floor only (as GossipReached): the Altar of Archaedas lies 25 yards
                // straight under the Altar of The Keepers, the walk there is the rest of the dungeon, not a MovePoint
                return (go->GetGoType() == GAMEOBJECT_TYPE_BUTTON || go->GetGoType() == GAMEOBJECT_TYPE_GOOBER
                        || go->GetGoType() == GAMEOBJECT_TYPE_SUMMONING_RITUAL)
                    && go->GetGoState() == GO_STATE_READY && go->GetScriptId()
                    && bot->IsWithinDistInMap(go, 60.0f)
                    && std::fabs(bot->GetPositionZ() - go->GetPositionZ()) < 12.0f;
            };
            Trinity::GameObjectListSearcher<decltype(goCheck)> goSearcher(bot, gos, goCheck);
            TypeContainerVisitor<Trinity::GameObjectListSearcher<decltype(goCheck)>, GridTypeMapContainer> goVisitor(goSearcher);
            cell.Visit(pair, goVisitor, *bot->GetMap(), *bot, doorsToo ? 150.0f : 60.0f);
            for (GameObject* go : gos)
                if ((!best || bot->GetExactDist(go) < bot->GetExactDist(best))
                    && !behindDoor(go->GetPositionX(), go->GetPositionY(), go->GetPositionZ()))
                    best = go;
            if (best)
            {
                uint32 const key = uint32(best->GetDBTableGUIDLow()) | 0x80000000u;
                if (!GossipReached(bot, best))
                {
                    if (GossipApproachTimedOut(bot, t, key, best->GetName(), now))
                        return true;
                    if (!bot->isMoving() || now - t.lastMoveOrder > 2500)
                    {
                        bot->GetMotionMaster()->MovePoint(0, best->GetPositionX(), best->GetPositionY(), best->GetPositionZ(), true);
                        t.lastMoveOrder = now;
                    }
                    return true;
                }
                bot->StopMoving();
                // a door object that does not change on the click is not used up: it waits for the next boss
                bool const door = best->GetGoType() == GAMEOBJECT_TYPE_DOOR;
                bool const keg = best->GetEntry() == GO_THUNDERBREW_KEG || IsFireOfAkuMai(best->GetEntry());   // not one of the five
                GOState const stateBefore = best->GetGoState();
                uint32 const flagsBefore = best->GetUInt32Value(GAMEOBJECT_FIELD_FLAGS);
                if (keg)
                    t.gossipEmpty[key] = usedForGood;
                else if (!door)
                    t.gossipUsed.insert(uint32(best->GetDBTableGUIDLow()) | 0x80000000u);
                best->Use(bot);
                // the click on a ritual makes the lead channel its visual, ten minutes long at the altars of Uldaman, and a lead that
                // casts does nothing else: the script has already answered the click
                if (best->GetGoType() == GAMEOBJECT_TYPE_SUMMONING_RITUAL)
                {
                    bot->InterruptNonMeleeSpells(true);
                    for (BotLifeAltarBoss const& a : s_altarBosses)
                        if (a.mapId == bot->GetMapId() && a.altar == best->GetEntry())
                        {
                            t.altarBossAt = now;
                            t.altarBossClicks = 1;
                            t.altarBossKey = key;
                            ++t.altarBossVisits;
                        }
                }
                if (door)
                {
                    if (best->GetGoState() == stateBefore && best->GetUInt32Value(GAMEOBJECT_FIELD_FLAGS) == flagsBefore)
                    {
                        t.gossipEmpty[key] = t.dungeonBosses;
                        BL_LOG_INFO("playerbots", "BotLife {}: door object {} ({}) in map {} did not change, again after the next boss",
                            bot->GetName(), best->GetName(), best->GetEntry(), bot->GetMapId());
                        t.nextGossipTry = now + 5000;
                        return true;
                    }
                    t.gossipEmpty[key] = usedForGood;   // not one of the five
                }
                Count(BLC_EVENT_GOSSIP);
                BL_LOG_INFO("playerbots", "BotLife {}: used event object {} ({}) in map {}", bot->GetName(), best->GetName(), best->GetEntry(),
                    bot->GetMapId());
                t.nextGossipTry = now + 5000;
                return true;
            }
        }
        // an event NPC farther away in this instance - walk there, the search within 100 yd takes over
        auto en = s_eventNpcs.find(bot->GetMapId());
        if (en != s_eventNpcs.end())
        {
            DungeonQuestNpc const* farNpc = nullptr;
            float bestFar = 0.0f;
            for (DungeonQuestNpc const& s : en->second)
            {
                auto const empty = t.gossipEmpty.find(s.spawnId);   // had nothing to say: again after the next boss
                if (t.gossipUsed.count(s.spawnId) || t.eventFarVisited.count(s.spawnId)
                    || (empty != t.gossipEmpty.end() && empty->second == t.dungeonBosses)
                    || OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))
                    continue;
                // no walk to Muyoh while a Fanglord lives: it came before the second try for a skipped one
                if (bot->GetMapId() == 43 && s.entry == 3678 && !WcFanglordsDead(bot))
                    continue;
                float const d = bot->GetExactDist(s.x, s.y, s.z);
                if (d <= 100.0f)
                {
                    t.eventFarVisited.insert(s.spawnId);   // reached: the search above takes it when it talks
                    continue;
                }
                if ((!farNpc || d < bestFar) && !behindDoor(s.x, s.y, s.z))
                {
                    farNpc = &s;
                    bestFar = d;
                }
            }
            if (farNpc)
            {
                uint32 const key = farNpc->spawnId | 0x40000000u;
                if (t.gossipApproachKey != key)
                    BL_LOG_INFO("playerbots", "BotLife {}: map {} walks to event NPC {} ({:.0f} yd away)", bot->GetName(), bot->GetMapId(),
                        farNpc->entry, bestFar);
                // An interrupted walk (waiting for the real player) starts its limit again, and a walk that failed does not use
                // the NPC up: the Disciple of Naralex was marked used before Serpentis was dead and never got the gossip.
                if (GossipApproachTimedOut(bot, t, key, std::to_string(farNpc->entry), now, 150000))
                {
                    uint32& tries = t.gossipEmpty[farNpc->spawnId | 0x10000000u];
                    if (++tries >= 3)   // three walks, then again after the next boss
                    {
                        tries = 0;
                        t.gossipEmpty[farNpc->spawnId] = t.dungeonBosses;
                    }
                    return true;
                }
                if (!bot->isMoving() || now - t.lastMoveOrder > 2500)
                {
                    bot->GetMotionMaster()->MovePoint(0, farNpc->x, farNpc->y, farNpc->z, true);
                    t.lastMoveOrder = now;
                }
                return true;
            }
        }
        // a scripted lever, altar or door object farther away in this instance (Uldaman: Keystone, the altars; Blackrock
        // Depths: the Shadowforge Braziers): walk there, the search nearby takes over within 50 yards
        auto eo = s_eventObjects.find(bot->GetMapId());
        if (eo != s_eventObjects.end())
        {
            uint32 const diffBit = 1u << uint32(bot->GetMap()->GetDifficulty());
            DungeonEventObject const* farGo = nullptr;
            float bestFar = 0.0f;
            for (DungeonEventObject const& o : eo->second)
            {
                // key: as the search nearby keeps it (used, or a door object that did not change); farKey: reached on an earlier walk
                uint32 const key = o.guid | 0x80000000u, farKey = o.guid | 0xC0000000u;
                auto const used = t.gossipEmpty.find(key);
                auto const seen = t.gossipEmpty.find(farKey);
                if (!(o.spawnMask & diffBit) || IsBrdBrazier(o.entry) || t.gossipUsed.count(key)
                    || (clicksDone && o.type != GAMEOBJECT_TYPE_DOOR && !IsFireOfAkuMai(o.entry))
                    || (used != t.gossipEmpty.end() && (used->second == usedForGood || used->second == t.dungeonBosses))
                    || (seen != t.gossipEmpty.end() && seen->second == t.dungeonBosses)
                    || OutsideWing(t.dungeonWingArea, t.dungeonWingList, key, o.area)
                    || WaitsForObject(t, bot->GetMapId(), diffBit, o.entry, eo->second))
                    continue;
                // a door that its encounter keeps shut cannot be opened by clicking it: the instance script opens it once the bosses
                // behind it are done (Temple of the Jade Serpent: the door of Liu Flameheart until both wing bosses are dead)
                if (o.type == GAMEOBJECT_TYPE_DOOR && bot->GetInstanceScript() && bot->GetInstanceScript()->IsHeldEncounterDoor(o.entry))
                    continue;
                float const d = bot->GetExactDist(o.x, o.y, o.z);
                if (d <= 50.0f)
                {
                    // reached on this floor only; on another floor it is no walk target either
                    if (std::fabs(bot->GetPositionZ() - o.z) < 12.0f)
                    {
                        t.gossipEmpty[farKey] = t.dungeonBosses;   // reached: the search nearby uses it if it can; again after the next boss
                        continue;
                    }
                    // on another floor it stays a walk target, else the bot flips between two targets
                }
                if ((!farGo || d < bestFar || t.gossipApproachKey == farKey) && !behindDoor(o.x, o.y, o.z))
                {
                    farGo = &o;
                    bestFar = d;
                    if (t.gossipApproachKey == farKey)
                        break;   // on its way there: two objects at about the same distance took turns
                }
            }
            if (farGo)
            {
                uint32 const key = farGo->guid | 0xC0000000u;
                if (t.gossipApproachKey != key)
                {
                    t.gossipApproachKey = key;
                    t.gossipApproachSince = now;
                    t.gossipApproachTick = now;
                    BL_LOG_INFO("playerbots", "BotLife {}: map {} walks to event object {} ({:.0f} yd away)", bot->GetName(), bot->GetMapId(),
                        farGo->entry, bestFar);
                }
                else if (now - t.gossipApproachTick > 10000)
                    t.gossipApproachSince = now;   // a fight on the way: the time starts again, as in GossipApproachTimedOut
                else if (now - t.gossipApproachSince > 150000)
                {
                    BL_LOG_INFO("playerbots", "BotLife {}: map {} gives up walking to event object {}", bot->GetName(), bot->GetMapId(), farGo->entry);
                    t.gossipEmpty[key] = t.dungeonBosses;   // again after the next boss
                    t.gossipApproachKey = 0;
                    return true;
                }
                t.gossipApproachTick = now;
                if (!bot->isMoving() || now - t.lastMoveOrder > 2500)
                {
                    bot->GetMotionMaster()->MovePoint(0, farGo->x, farGo->y, farGo->z, true);
                    t.lastMoveOrder = now;
                }
                return true;
            }
        }
        t.nextGossipTry = now + 60000;
        return false;
    }

    if (!GossipReached(bot, npc))
    {
        // a summoned one can be 400 yards away - five times the usual 30 seconds for the walk
        if (GossipApproachTimedOut(bot, t, EventNpcKey(npc), npc->GetName(), now, npc->GetSpawnId() ? 30000 : 150000))
            return true;
        if (!bot->isMoving() || now - t.lastMoveOrder > 2500)
        {
            bot->GetMotionMaster()->MovePoint(0, npc->GetPositionX(), npc->GetPositionY(), npc->GetPositionZ(), true);
            t.lastMoveOrder = now;
        }
        return true;
    }

    bot->StopMoving();
    uint32 const npcKey = EventNpcKey(npc);
    t.gossipUsed.insert(npcKey);
    bot->PlayerTalkClass->ClearMenus();
    if (!sScriptMgr->OnGossipHello(bot, npc) && !npc->AI()->OnGossipHello(bot))   // as NPCHandler.cpp does it for a player
        bot->PrepareGossipMenu(npc, npc->GetGossipMenuId(), false);
    GossipMenu& menu = bot->PlayerTalkClass->GetGossipMenu();
    if (menu.GetMenuItems().empty())
    {
        bot->PlayerTalkClass->ClearMenus();
        // again after the next boss (the Disciple of Naralex talks once the four fanglords are dead)
        t.gossipUsed.erase(npcKey);
        t.gossipEmpty[npcKey] = t.dungeonBosses;
        t.eventFarVisited.erase(npcKey);   // walk up to it again when the next boss is dead
        return true;   // nothing to choose (the fanglords may still be alive): try another NPC later
    }
    // as the gossip handler does it for a player (MiscHandler.cpp): the CreatureScript, then the AI
    // (Lord Victor Nefarius and Vaelastrasz start their encounter in the AI), then the DB option. A DB option that opens a
    // sub-menu is followed, first option each time, at most MAX_GOSSIP_STEPS (Nefarius: 21330 -> 21331 -> 21332 "Please do.";
    // Vaelastrasz: 6021 -> 21334 "Vaelastrasz, no!!!"). A script that answers with a new menu of its own is followed too
    // (Doom'rel of The Seven, boss_tomb_of_seven.cpp: challenge, then "Continue..." starts the event).
    for (uint8 step = 0; step < MAX_GOSSIP_STEPS; ++step)
    {
        GossipMenu& current = bot->PlayerTalkClass->GetGossipMenu();
        if (current.GetMenuItems().empty())
            break;
        uint32 const item = current.GetMenuItems().begin()->first;
        uint32 const sender = current.GetMenuItemSender(item);
        uint32 const action = current.GetMenuItemAction(item);
        uint32 const menuId = current.GetMenuId();
        GossipMenuItem const* picked = current.GetItem(item);
        std::string const text = picked ? picked->Message : std::string();   // a copy: the script may clear the menu
        if (sScriptMgr->OnGossipSelect(bot, npc, sender, action) || npc->AI()->OnGossipSelect(bot, menuId, item))
        {
            // closed, or the same menu left standing (CLOSE_GOSSIP_MENU keeps the items): done
            GossipMenu& next = bot->PlayerTalkClass->GetGossipMenu();
            if (next.GetMenuItems().empty())
                break;
            auto const first = next.GetMenuItems().begin();
            if (next.GetMenuId() == menuId && first->second.Sender == sender && first->second.OptionType == action
                && first->second.Message == text)
                break;
            continue;
        }
        bot->OnGossipSelect(npc, item, menuId);   // the DB option: closes the menu or prepares the sub-menu
        if (bot->PlayerTalkClass->GetGossipMenu().GetMenuId() == menuId)
            break;   // no sub-menu came up
    }
    bot->PlayerTalkClass->ClearMenus();
    t.escortNpc = npc->GetGUID();
    t.escortUntil = now + ESCORT_LIMIT;
    Count(BLC_EVENT_GOSSIP);
    BL_LOG_INFO("playerbots", "BotLife {}: started the event of {} ({}) in map {}", bot->GetName(), npc->GetName(), npc->GetEntry(),
        bot->GetMapId());
    return true;
}
