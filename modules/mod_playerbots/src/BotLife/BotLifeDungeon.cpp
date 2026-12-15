/*
 * Bot life: dungeons and raids for random bot parties.
 * The world thread forms a party (tank leads, healer(s), dps) of bots that fit a dungeon's level range
 * and teleports it to the dungeon entrance. Inside, the leader walks from hostile spawn to hostile spawn
 * and engages; the engine does the fighting, members follow / assist / heal / loot. The world thread
 * resurrects the dead after combat, handles wipes, and brings everybody back when the dungeon is cleared
 * or the time is up (BotLifeParty.cpp: MaintainInstanceParty).
 */

#include "BotLife.h"
#include <cstring>

#include "Config.h"

#include "Creature.h"
#include "DatabaseEnv.h"
#include "DBCStores.h"
#include "CellImpl.h"
#include "GameTime.h"
#include "InstanceScript.h"
#include "GameObject.h"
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
#include <set>
#include <mutex>
#include <sstream>
#include <tuple>

namespace
{
    constexpr uint32 DUNGEON_TARGET_TIMEOUT = 120000;     // walking to one spawn
    constexpr uint32 DUNGEON_TARGET_WALLCLOCK = 180000;   // (progress-limit) trash target still far away this long after the pick
    constexpr uint32 DUNGEON_FINAL_FIRST = 480000;        // (final-first) no further boss this long: the last boss goes first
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
        if (!botAI || botAI->IsRealPlayer() || botAI->HasRealPlayerMaster() || botAI->life.party)
            return false;
        return sRandomPlayerbotMgr->IsRandomBot(bot);
    }

    bool FactionFits(int32 faction, Player* bot)
    {
        if (faction < 0)
            return true;
        return (faction == 0) == (bot->GetTeam() == HORDE);
    }

    // a MoP boss that stays UNIT_FLAG_NON_ATTACKABLE until a set of gate creatures has been killed.
    // The gate mobs are passive/neutral, so after a bot disengages they evade and the normal target filter skips them,
    // ending the run with 0 bosses. The kill-gate re-engages the nearest living gate mob until the boss opens up.
    // doneFirst: encounters (boss ids of the instance script) that must be done before the gate is tried; the gate mobs stand
    // behind doors those encounters keep shut, and a gate mob that is given up behind a held door is not picked again
    struct BotLifeKillGate { uint32 bossEntry; std::set<uint32> gateEntries; std::vector<uint32> doneFirst; };
    static const std::unordered_map<uint32, BotLifeKillGate> s_killGates =
    {
        // Stormstout Brewery (961): Ook-Ook (56637) unseals after 40 hozen die (the 7 hozen entries the instance counts)
        { 961, { 56637, { 56862, 56863, 56924, 59605, 59684, 57097, 56927 }, {} } },
        // Deadmines (36): Foe Reaper 5000 (43778) comes on line after 4 Defias Watchers / Reapers died
        { 36, { 43778, { 47403, 47404 }, {} } },
        // Temple of the Jade Serpent (960): the Sha of Doubt (56439) stays sealed until Liu Flameheart is done, and the
        // instance script summons Liu only when 17 Minions of Doubt (57109) / Lesser Sha (58319) have died: the 17 spawns
        // of the courtyard. With Wise Mari dead no listed boss is attackable, so the courtyard counted as leftover trash:
        // the party killed what it happened to pull on the way, walked on to the sealed Sha of Doubt and fought his
        // figments until the run ended. The courtyard opens when Wise Mari (0) and Lorewalker Stonestep (1) are done.
        { 960, { 56439, { 57109, 58319 }, { 0, 1 } } },
    };

    // quest givers and enders inside the dungeons (map -> spawns); filled once by LoadDungeons
    struct DungeonQuestNpc { uint32 spawnId; uint32 entry; float x, y, z; uint32 area = 0; };   // (wing-area) area
    std::unordered_map<uint32, std::vector<DungeonQuestNpc>> s_dungeonQuestNpcs;
    // scripted gossip NPCs of each instance map (event starters: Brann in the Halls of Stone, ...)
    std::unordered_map<uint32, std::vector<DungeonQuestNpc>> s_eventNpcs;

    // 437/hos-brann: a boss whose door the instance script keeps shut until an event NPC has run its event (Halls of Stone: Sjonnir waits for
    // Brann Bronzebeard's Tribunal of Ages, boss state 2). The bots used to walk (or hop) to the closed room first, stand there 5 minutes
    // (his pets even made him evade, CheckRequiredBosses), and only then went for Brann - too late for the 8 minute stall rule.
    struct BotLifeEventGatedBoss { uint32 mapId; uint32 bossEntry; uint32 npcEntry; uint32 encounterId; };
    static const BotLifeEventGatedBoss s_eventGatedBosses[] =
    {
        { 599, 27978, 28070, 2 },   // Halls of Stone: Sjonnir the Ironshaper <- Brann Bronzebeard (DATA_BRANN_EVENT)
    };

    // the boss waits for an event NPC of this run that has not been talked to yet and whose event is not done
    bool BossWaitsForEvent(Player* bot, BotLifeInfo const& t, uint32 bossEntry)
    {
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
    // (event-objects) scripted levers, summoning rituals (altars) and door objects of each dungeon map (not raids); filled once by LoadDungeons
    struct DungeonEventObject { uint32 guid; uint32 entry; uint32 type; uint32 spawnMask; float x, y, z; uint32 area; };
    std::unordered_map<uint32, std::vector<DungeonEventObject>> s_eventObjects;

    // dungeon finder id -> creature entry of its last encounter, and that entry's spawns (filled once by
    // LoadDungeons; read-only afterwards)
    std::unordered_map<uint32, uint32> s_finalBoss;
    std::unordered_map<uint32, std::vector<uint32>> s_finalBossSpawns;
    // kills of last encounters by instance - a summoned one (Vazruden) has no spawn to look at
    std::mutex s_finalKilledLock;
    std::set<std::pair<uint32, uint32>> s_finalKilled;   // instance id, creature entry

    // (wing-area) the wing a bot party keeps to: group id -> (area, dungeon finder id of a list wing), set when the party is formed
    struct GroupWing { uint32 area = 0; uint32 list = 0; };
    std::mutex s_groupWingLock;
    std::unordered_map<uint32, GroupWing> s_groupWing;
    // (wing-area) dungeon finder id -> spawn ids of its wing, for the wings from a boss list (filled once by LoadDungeons)
    std::unordered_map<uint32, std::unordered_set<uint32>> s_wingSpawns;
    // (wing-area) dungeon finder id -> its wing (filled once by LoadDungeons; read by the leads of dungeon finder groups)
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

    // (wing-area) a spawn of another wing: by area (an area of its own that is neither the wing nor its zone) or by boss list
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

    // (wing-area) the bosses of the wings that have no area of their own (dungeon finder id -> creature entries)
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
        { 276, { 9156, 9034, 9035, 9036, 9037, 9038, 9039, 9040, 9938, 9019 } },
    };

    // what a leader did about the quests of the current run (map thread of the leader)
    struct DungeonQuestRun { std::set<uint32> visited; std::set<uint32> handInVisited; uint32 walkTo = 0; uint32 walkSince = 0; uint32 nextScan = 0; };

    bool IsKillGateEntry(uint32 map, uint32 entry)
    {
        auto it = s_killGates.find(map);
        return it != s_killGates.end() && it->second.gateEntries.count(entry) > 0;
    }

    // Thunderbrew Lager Keg (Blackrock Depths, Grim Guzzler): a SmartAI goober without a ScriptName; breaking the three of
    // them brings out Hurley Blackbreath. Only this entry: other SmartGameObjectAI goobers are not clicked.
    constexpr uint32 GO_THUNDERBREW_KEG = 164911;

    // gossip options a leader picks in one talk at most (menu plus the sub-menus it opens)
    constexpr uint8 MAX_GOSSIP_STEPS = 5;

    // (456-gao) the last boss of the map has no spawn of its own: an NPC summons it when a player comes near. Stormstout Brewery (961):
    // Yan-Zhu (59479) has no creature row; Uncle Gao (59074, -682 1192 167) starts the brewing when a player stands within 30 yd of him
    // above z 160 (boss_yanzhu_the_uncasked.cpp, npc_uncle_gao MoveInLineOfSight) and summons Yan-Zhu in the last stage. The runs ended at
    // Hoptallus ("no living boss within 300 yd"), because the party never went near Gao.
    constexpr uint32 SUMMONER_WAIT = 600000;   // stays next to the summoner while its encounter runs (ms)
    bool IsBossSummoner(uint32 map, uint32 entry)
    {
        return map == 961 && entry == 59074;
    }

    // (ubrs-rend-wait) Upper Blackrock Spire: area trigger 2026 starts the stadium event (six waves, then Gyth, then Warchief Rend on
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
}

// the last encounter of this dungeon finder entry lies dead in the leader's instance (world thread, while
// the maps stand still): killed and waiting for a respawn, or its corpse still there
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

// (final-clear) the dungeon finder entry has a known last encounter (read-only after LoadDungeons)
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
    GroupWing const wing = BotLifeWingOf(group);   // (wing-area)
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsInWorld() || member->GetMap() != leader->GetMap() || !member->IsAlive())
            continue;
        for (DungeonQuestNpc const& qn : it->second)
        {
            if (OutsideWing(wing.area, wing.list, qn.spawnId, qn.area))   // (wing-area) an NPC of another wing
                continue;
            for (uint32 questId : sObjectMgr->GetCreatureQuestInvolvedRelations(qn.entry))
                if (member->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE)
                    return true;
        }
    }
    return false;
}

// (wing-area) a dungeon finder group of a real player led by a bot: the wing of its dungeon finder entry (map thread of the lead)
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

// (real-bosses) the maps on which a boss that is only an encounter credit counts, and the spawns that belong to a game event
static std::map<uint32, std::set<uint32>> s_encounterBossMaps;
// (boss-order) DungeonEncounter.dbc encounterIndex per (map, boss entry): the strict order in which the party takes the bosses of a dungeon
static std::map<std::pair<uint32, uint32>, uint32> s_bossOrder;
static std::set<uint32> s_eventSpawnIds;
// (starter-order) trash whose death starts a boss encounter takes the place of that boss in the order: map, spawn id -> boss entry of the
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
// (p301f-hakkar-order) spawn ids of bosses that were seen hidden and pacified (they rise on a scripted trigger, e.g. the Avatar of Hakkar);
// once such a boss is visible and attackable somebody triggered it on purpose and it is taken before the encounter order. Map threads: locked.
static std::set<uint32> s_risenBosses;
static std::mutex s_risenBossesLock;

void BotLifeMgr::LoadDungeons()
{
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
    // (real-bosses) a boss only through instance_encounters counts on the maps of those encounters (DungeonEncounter.dbc):
    // High Inquisitor Fairbanks is credit of encounter 449 of the old Scarlet Monastery (map 189) and no boss on map 1004
    s_encounterBossMaps.clear();
    s_bossOrder.clear();
    if (QueryResult result = WorldDatabase.Query("SELECT entry, creditEntry FROM instance_encounters WHERE creditType = 0"))
        do
        {
            uint32 const credit = result->Fetch()[1].GetUInt32();
            _bossEntries.insert(credit);
            DungeonEncounterEntry const* de = sDungeonEncounterStore.LookupEntry(result->Fetch()[0].GetUInt32());
            s_encounterBossMaps[credit].insert(de ? de->mapId : 0u);
            if (de)
            {
                auto ord = s_bossOrder.emplace(std::make_pair(de->mapId, credit), de->encounterIndex);
                if (!ord.second && de->encounterIndex < ord.first->second)
                    ord.first->second = de->encounterIndex;
            }
        } while (result->NextRow());
    for (auto const& ctPair : *sObjectMgr->GetCreatureTemplates())
    {
        CreatureTemplate const& ct = ctPair.second;
        bool const ownBoss = ct.rank == CREATURE_ELITE_WORLDBOSS || sObjectMgr->GetScriptName(ct.ScriptID).rfind("boss_", 0) == 0;
        if (ownBoss || (ct.flags_extra & CREATURE_FLAG_EXTRA_DUNGEON_BOSS))
            _bossEntries.insert(ct.Entry);
        // (real-bosses) a boss by itself counts on every map; the dungeon-boss flag does not say so: the core sets it on every
        // encounter credit (High Inquisitor Fairbanks)
        if (ownBoss)
            s_encounterBossMaps.erase(ct.Entry);
    }
    // (real-bosses) spawns of a game event (the Headless Horseman in Scarlet Monastery, Hallow's End) are no boss of the dungeon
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
        // nobody runs heroics: the heroic version is a dungeon of its own in the rotation, for
        // the levels the dungeon finder gives it (the level cap of its expansion)
        bool const heroic = !raid && dbc->DifficultyID == DUNGEON_DIFFICULTY_HEROIC;
        if (!raid && dbc->DifficultyID != DUNGEON_DIFFICULTY_NORMAL && !(heroic && _heroicDungeons))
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
    std::unordered_map<uint32, std::vector<DungeonQuestNpc>> listMapSpawns;   // (wing-area) every creature spawn of the instance maps
    if (!maps.empty())
    {
        std::ostringstream ids;
        for (uint32 m : maps)
            ids << (ids.tellp() ? "," : "") << m;
        s_dungeonQuestNpcs.clear();
        s_eventNpcs.clear();
        if (QueryResult result = WorldDatabase.PQuery("SELECT guid, id, map, spawnMask, position_x, position_y, position_z, areaId FROM creature "
            "WHERE (phaseMask & 1) = 1 AND phaseGroup = 0 AND map IN ({})", ids.str()))
        {
            do
            {
                Field* f = result->Fetch();
                CreatureTemplate const* ct = sObjectMgr->GetCreatureTemplate(f[1].GetUInt32());
                if (!ct)
                    continue;
                uint32 const mapId = f[2].GetUInt32();
                listMapSpawns[mapId].push_back({ f[0].GetUInt32(), ct->Entry, f[4].GetFloat(), f[5].GetFloat(), f[6].GetFloat() });   // (wing-area)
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
                BotLifeInstanceSpawn s;
                s.spawnId = f[0].GetUInt32();
                s.entry = ct->Entry;
                s.spawnMask = f[3].GetUInt32();
                s.x = f[4].GetFloat();
                s.y = f[5].GetFloat();
                s.z = f[6].GetFloat();
                s.area = f[7].GetUInt32();   // (wing-area)
                s.boss = _bossEntries.count(ct->Entry) > 0;
                // (real-bosses) only on the maps of its encounters, and never a spawn of a game event
                if (s.boss)
                {
                    auto em = s_encounterBossMaps.find(ct->Entry);
                    if (em != s_encounterBossMaps.end() && !em->second.count(mapId) && !em->second.count(0u))
                        s.boss = false;
                    if (s_eventSpawnIds.count(s.spawnId))
                        s.boss = false;
                }
                FactionTemplateEntry const* ft = sFactionTemplateStore.LookupEntry(ct->faction);
                // (gossip-boss) a hostile boss whose only npc flag is gossip (Prince Tortheldrin) is fought like any other
                bool const gossipBoss = s.boss && ct->npcflag == UNIT_NPC_FLAG_GOSSIP && ft && ft->IsHostileToPlayers();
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
                    if (s.boss || IsBossSummoner(mapId, ct->Entry))   // (456-gao)
                        _sealedBossSpawns[mapId].push_back(s);
                    continue;
                }
                _instanceSpawns[mapId].push_back(s);
                _instanceSpawnIds.insert(s.spawnId);
                ++spawnCount;
            } while (result->NextRow());
        }
        // (event-objects) scripted levers, altars and door objects of the dungeon maps, for the walk when nothing else is left
        s_eventObjects.clear();
        if (QueryResult result = WorldDatabase.PQuery("SELECT guid, id, map, spawnMask, position_x, position_y, position_z, areaId, ScriptName FROM gameobject "
            "WHERE (phaseMask & 1) = 1 AND phaseGroup = 0 AND map IN ({})", ids.str()))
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

    // (wing-area) a map that the dungeon finder splits into wings: each wing keeps to its own part of the map (see the lists above)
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
                if (!at || !at->ParentAreaID)   // the zone itself is no wing
                    area = 0;
                wingAreas.push_back(area);
                areas.insert(area);
            }
            if (!areas.count(0) && areas.size() == w.second.size())
            {
                for (size_t i = 0; i < w.second.size(); ++i)
                {
                    w.second[i]->wingArea = wingAreas[i];
                    TC_LOG_INFO("server.loading", ">> BotLife: {} ({}) keeps to area {} of map {}", w.second[i]->name, w.second[i]->id, wingAreas[i], mapId);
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
                TC_LOG_INFO("server.loading", ">> BotLife: map {} has {} dungeon finder entries and no wings: whole map", mapId, uint32(w.second.size()));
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
            // (event-objects) the scripted objects of the map by the same rule (key: guid | 0x80000000, as in gossipUsed)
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
                    TC_LOG_INFO("server.loading", ">> BotLife: {} ({}) keeps to {} spawns of map {} (boss list)", d->name, d->id,
                        uint32(s_wingSpawns[d->id].size()), mapId);
                }
        }
    }
    // (wing-area) Blackrock Depths - Upper City starts where the Abandoned Mole Machine at the entrance brings a player ('Just past the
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
                if (s.boss && !OutsideWing(d.wingArea, d.wingList ? d.id : 0, s.spawnId, s.area))   // (wing-area)
                    ++d.bosses;
            }
        // (final-clear) the bosses that start sealed (not attackable) count as well
        auto sealedIt = _sealedBossSpawns.find(d.map);
        if (sealedIt != _sealedBossSpawns.end())
            for (BotLifeInstanceSpawn const& s : sealedIt->second)
                if ((s.spawnMask & bit) && s.boss && !OutsideWing(d.wingArea, d.wingList ? d.id : 0, s.spawnId, s.area))
                    ++d.bosses;
        return count < 10;
    }), _dungeons.end());

    // dungeons the bots keep wiping in and never clear: leave them to real players
    _dungeonRecord.clear();
    if (QueryResult result = PlayerbotsDatabase.Query("SELECT dungeon, CAST(SUM(bosses = 0 AND result <> 'cleared') AS UNSIGNED), CAST(SUM(bosses > 0 OR result = 'cleared') AS UNSIGNED) "
        "FROM tt_botlife_dungeon_runs WHERE result <> 'marker' "
        // a 'reset' marker (after core/script fixes) gives every dungeon a clean record
        "AND ts > COALESCE((SELECT MAX(m.ts) FROM (SELECT ts FROM tt_botlife_dungeon_runs WHERE result = 'marker' AND name LIKE '%reset%') m), 0) "
        "GROUP BY dungeon"))
        do
        {
            Field* f = result->Fetch();
            _dungeonRecord[f[0].GetUInt32()] = { uint32(f[1].GetUInt64()), uint32(f[2].GetUInt64()) };
        } while (result->NextRow());

    // dungeons the bots could not do (stalled or wiped without a kill, no boss in time), remembered across restarts.
    // the mark runs out (after the record: how long depends on whether the bots ever beat the dungeon)
    _badDungeons.clear();
    if (QueryResult result = PlayerbotsDatabase.Query("SELECT id, ts FROM tt_botlife_bad_dungeon"))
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
    TC_LOG_INFO("server.loading", ">> BotLife: {} dungeons + {} raids for bot parties, {} hostile instance spawns, {} out of rotation for now",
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
    PlayerbotsDatabase.PExecute("REPLACE INTO tt_botlife_bad_dungeon (id, name, reason, ts) VALUES ({}, '{}', '{}', {})",
        d.id, name, reason, marked);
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
                if (_dungeons[i].raid == raid && _dungeonFocus.count(_dungeons[i].id))
                    wantedDungeons.push_back(i);
            // (344-focusall) try every focus dungeon in random order, not one random pick: with three dungeons under repair
            // and tanks of the right level for only one of them, two of three attempts silently fell back to a normal party
            for (size_t i = wantedDungeons.size(); i > 1; --i)
                std::swap(wantedDungeons[i - 1], wantedDungeons[urand(0, uint32(i - 1))]);
            for (uint32 const wantedIndex : wantedDungeons)
            {
                BotLifeDungeon const& fd = _dungeons[wantedIndex];
                std::vector<Player*> fitTanks;
                for (Player* tank : pool.tanks)
                    if (tank->GetLevel() >= fd.minLevel && tank->GetLevel() <= fd.maxLevel && FactionFits(fd.faction, tank))
                        fitTanks.push_back(tank);
                if (!fitTanks.empty())
                {
                    leader = fitTanks[urand(0, fitTanks.size() - 1)];
                    focusIndex = int32(wantedIndex);
                    break;
                }
            }
            if (focusIndex < 0 && !wantedDungeons.empty())
                TC_LOG_INFO("playerbots", "BotLife: dungeon focus: no free tank of the right level and faction in pool {} ({} tanks, {} heals, {} dps)",
                    &pool == &pools[0] ? "Alliance" : "Horde", uint32(pool.tanks.size()), uint32(pool.heals.size()), uint32(pool.dps.size()));
            // 439b: no fitting tank online - bring one in from the offline pool for the next pass (at most one per minute)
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
                    // tank specs as in RoleOfSpec (BotLife.cpp): 73 66 250 104 268
                    if (!ids.empty())
                        if (QueryResult result = CharacterDatabase.PQuery("SELECT guid, race FROM characters WHERE account IN ({}) AND online = 0 "
                            "AND level BETWEEN {} AND {} AND CAST(SUBSTRING_INDEX(talentTree, ' ', 1) AS UNSIGNED) IN (73,66,250,104,268) "
                            "ORDER BY RAND() LIMIT 30", ids, fd.minLevel, fd.maxLevel))
                            do
                            {
                                Field* f = result->Fetch();
                                ObjectGuid const guid = ObjectGuid::Create<HighGuid::Player>(f[0].GetUInt32());
                                uint32 const team = Player::TeamForRace(f[1].GetUInt8());
                                if (fd.faction >= 0 && (team != HORDE && team != ALLIANCE || (fd.faction == 0) != (team == HORDE)))
                                    continue;
                                if (IsBanker(guid) || IsLfgBot(guid))
                                    continue;
                                if (sRandomPlayerbotMgr->TTLoginBot(guid.GetCounter()))
                                {
                                    TC_LOG_INFO("playerbots", "BotLife: dungeon focus: logged in tank {} for dungeon {} (level {}-{})",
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
            if (d.raid != raid || IsBadDungeon(d.id) || !FactionFits(d.faction, leader))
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
        // (raid-size) a raid party of the size the raid was made for: MapDifficulty.dbc maxPlayers of its map and difficulty (5.4.8:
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
                if (bot->GetLevel() < minL || bot->GetLevel() > maxL || diff < -4 || diff > 4)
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
            || !pick(pool.dps, partySize - partyTanks - partyHeals, members))   // (raid-size)
            continue;
        if (raid)
            TC_LOG_INFO("playerbots", "BotLife: raid party of {} ({} tanks, {} healers) for {} (map {}, difficulty {})", uint32(members.size()) + 1,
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

        uint32 minutes = raid ? _raidMinutes : _dungeonMinutes;
        if (!CreateParty(leader, members, type, minutes * MINUTE * IN_MILLISECONDS))
            continue;
        Group* group = leader->GetGroup();
        if (!group)
            continue;
        // the difficulty of the dungeon that was picked (CreateParty sets normal)
        // (344-difficulty) CreateParty sets it while the leader is alone in the group, and Group::AddMember copies the group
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
        BotLifeSetGroupWing(group->GetLowGUID(), d.wingArea, d.wingList ? d.id : 0);   // (wing-area)

        // teleports deferred to each bot own map thread (QueueTeleport) to remove the cross-thread
        // TeleportTo race. The leader-refused-entry abort relied on TeleportTo's immediate bool, which a deferred
        // teleport cannot return; an unenterable dungeon is now pruned by the normal stall/disband + MarkBadDungeon path.
        // (bot-raid-unbind) a bot keeps no lockout of the instance its party is about to enter. A bot that killed a boss of a raid
        // stays bound to that instance until the reset; a party of bots bound to different instances was refused at the door
        // (measured 12-10 in Ahn'Qiraj Ruins: six of ten members bound to five different instances, nobody got in, four
        // "wipes" in eighty seconds and the party gave up). The dungeon finder side does the same for heroics (lfg-bot-unbind).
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
        // (group-unbind) the group itself can still be bound to the instance of an earlier run (its last boss dead): drop that too
        uint32 groupBinds = 0;
        for (uint8 difficulty = 0; difficulty < MAX_DIFFICULTY; ++difficulty)
            if (group->GetBoundInstance(Difficulty(difficulty), d.map))
            {
                group->UnbindInstance(d.map, difficulty);
                ++groupBinds;
            }
        if (released || groupBinds)
            TC_LOG_INFO("playerbots", "BotLife: {} of {} bots released their lockout of {} for the party of {} (group binds dropped: {})", released,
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
        TC_LOG_INFO("playerbots", "BotLife: {} party led by {} (lvl {}) enters {} ({} map {}, lvl {}-{}, {} bosses)",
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

// (344-horseman) during Hallow End the Headless Horseman (23682) is spawned in every Scarlet Monastery (map 1004) and walks
// through the normal runs: no target there, only the group of his own holiday dungeon (285) fights him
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
    if (OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))   // (wing-area) another wing of the map
        return false;
    if (!(s.spawnMask & diffBit))   // spawnMask 0 is never loaded by the core
        return false;
    creature = SpawnCreature(bot->GetMap(), s.spawnId);
    if (!creature)
        return bot->GetMap()->GetCreatureRespawnTime(s.spawnId) == 0;   // grid not loaded yet: walk there - unless it was killed and its respawn timer runs
    if (!creature->IsAlive() || creature->IsInEvadeMode())
        return false;
    if (creature->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE))
        return false;
    // (p301f-hakkar) a boss that waits invisible and pacified for a scripted trigger (Sunken Temple: the Avatar of Hakkar rises when the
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

    // (door-held) a scripted button or goober that is not used yet (Defias Cannon)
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

    // (door-held) the scripted object that opens a locked door, within 30 yards of it (nullptr: none)
    GameObject* DoorOpener(GameObject* door)
    {
        if (!door->HasFlag(GAMEOBJECT_FIELD_FLAGS, GO_FLAG_LOCKED))
            return nullptr;
        std::list<GameObject*> openers;
        DoorOpenerCheck check{ door, 30.0f };
        Trinity::GameObjectListSearcher<DoorOpenerCheck> searcher(door, openers, check);
        door->VisitNearbyGridObject(30.0f, searcher);
        return openers.empty() ? nullptr : openers.front();
    }

    // (door-held) a closed door that stays shut for the bots: its encounter keeps it closed, or it is locked and a scripted
    // object next to it opens it (Iron Clad Door, Deadmines: the Defias Cannon blasts it). Other locked doors are still opened
    // by OpenDoorsNear as before.
    bool DoorHeld(InstanceScript* instance, GameObject* door)
    {
        return (instance && instance->IsHeldEncounterDoor(door->GetEntry())) || DoorOpener(door);
    }

    // (door-click) a closed door that any player opens with a click: selectable, not locked by a flag, and one case of its lock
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
        // (held-door) the exit door of a boss that is still alive stays shut (Thalnos, Scarlet Monastery), a locked door too
        if (DoorHeld(instance, door))
            continue;
        door->SetGoState(GO_STATE_ACTIVE);
        ++opened;
        if (_debug)
            TC_LOG_INFO("playerbots", "BotLife {}: opened door {} ({}) on map {}", bot->GetName(), door->GetName(), door->GetEntry(), bot->GetMapId());
    }
    if (opened)
        Count(BLC_DOOR_OPEN, opened);
    return opened;
}

void BotLifeMgr::SkipDungeonTarget(Player* bot, BotLifeInfo& t, char const* reason)
{
    ++t.dungeonSkipWhy[reason];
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
    if (_debug || boss || t.dungeonSkipWhy[reason] <= 12)
    {
        Creature* c = SpawnCreature(bot->GetMap(), t.dungeonTarget);
        TC_LOG_INFO("playerbots", "BotLife {}: dungeon map {} skips spawn {} ({} {}) at dist {:.0f}: {}", bot->GetName(), bot->GetMapId(),
            t.dungeonTarget, c ? c->GetEntry() : 0, c ? c->GetName() : std::string("not loaded"), c ? bot->GetExactDist(c) : -1.0f, reason);
    }
    if (t.dungeonGateTarget)
        t.dungeonGateSkip.insert(t.dungeonTarget);   // the gate re-engages what the normal flow skipped
    else
    {
        t.dungeonSkip.insert(t.dungeonTarget);
        // (344-nopath) remember which skips are only "no path" (a wipe gives them back); any other reason makes the skip permanent
        if (std::strcmp(reason, "no path") == 0)
            t.dungeonNoPathSkip.insert(t.dungeonTarget);
        else
            t.dungeonNoPathSkip.erase(t.dungeonTarget);
    }
}

BotLifeInstanceSpawn const* BotLifeMgr::PickKillGate(Player* bot, BotLifeInfo const& t, Map* map, std::vector<BotLifeInstanceSpawn> const& spawns, uint32 now, Creature*& creature)
{
    // (fix304) per bot: the timestamp was shared by every bot on the thread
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
                    TC_LOG_INFO("playerbots", "BotLife {}: kill-gate map {} boss {} is OPEN (attackable) - normal flow should engage it",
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
            TC_LOG_INFO("playerbots", "BotLife {}: kill-gate map {} returns none: bossFound={} (no living gate mob in range) - falling through to done",
                bot->GetName(), map->GetId(), bossFound);
        }
        return nullptr;                         // no gate mobs left but boss still sealed -> genuinely stuck
    }

    if (now - t_lastKillGateLog > 30000 || _debug)
    {
        t_lastKillGateLog = now;
        TC_LOG_INFO("playerbots", "BotLife {}: kill-gate map {} boss {} still sealed, {} gate mobs alive, engaging {}",
            bot->GetName(), map->GetId(), gate.bossEntry, alive, bestCreature->GetName());
    }
    creature = bestCreature;
    return best;
}

// an attacker a bot can fight: alive, attackable, no trigger (Summon Enabler Stalker and the
// like are listed as attackers but never die by a player's hand)
// (217) Blackrock Depths: the navmesh of map 230 has walkable floor polys under the lava lake, so a path to a Fireguard Destroyer
// on a rock island (or a partial path towards Ambassador Flamelash) runs over the lake floor and counts as a normal path; the
// groups walked into the lava (573 + 187 deaths on dev 25/26-10). A path is sampled every 3 yards: one point in contact with
// magma or slime makes it unusable (a boss then takes the hop, other targets are skipped as no path).
static bool PathThroughHarmfulLiquid(Player const* bot, PathGenerator const& path)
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
// (leadcombat-unfightable) an attacker the bot can fight and also sees (not hidden by the instance, not stealthed for it)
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

// a member of the bot's party within 40 yards on its map is attacked
// (door-block) a path that runs through a closed door (dynamic object, e.g. the Foundry Door of Foe Reaper 5000): the spline movement of
// a bot has no collision, so it would walk through. Segments are tested at chest height against dynamic objects only.
// (door-held) the first held door the path runs through: a segment that crosses the door plane next to the door, or a chest
// height ray that hits the door model (the ray alone missed the Foundry Door on the way down from the balcony)
// run3: anyDoor - every closed door of the door type counts, not only a held one (a real player behind a gate
// that autocloses); then the instance script is not needed
// (door-click) clickOnly (with anyDoor) - only the doors a player opens with a click, and that no encounter holds
static GameObject* ClosedDoorOnPath(Player* bot, PathGenerator const& path, bool anyDoor = false, bool clickOnly = false)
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
                float const nx = std::cos(door->GetOrientation()), ny = std::sin(door->GetOrientation());
                float const s0 = nx * (prev->x - door->GetPositionX()) + ny * (prev->y - door->GetPositionY());
                float const s1 = nx * (p.x - door->GetPositionX()) + ny * (p.y - door->GetPositionY());
                if (s0 * s1 > 0.0f || s0 == s1)
                    continue;
                float const f = s0 / (s0 - s1);
                float const cx = prev->x + (p.x - prev->x) * f, cy = prev->y + (p.y - prev->y) * f, cz = prev->z + (p.z - prev->z) * f;
                if (door->GetExactDist2d(cx, cy) < 6.0f && std::fabs(cz - door->GetPositionZ()) < 8.0f)
                    return door;
            }
            float rx, ry, rz;
            if (map->getObjectHitPos(1, prev->x, prev->y, prev->z + 1.5f, p.x, p.y, p.z + 1.5f, rx, ry, rz, 0.0f))
                for (GameObject* door : doors)
                    if (door->GetExactDist(rx, ry, rz) < 8.0f)
                        return door;
        }
        prev = &p;
    }
    return nullptr;
}

// (door-click) The server does not collide with door objects and the mmap ignores them, so the lead walks through a closed door
// without opening it; the client of a real player in the group does collide and he is left behind it (dev 19-11, Stratholme -
// Service Entrance: the lead went through the closed Service Entrance Gate to Magistrate Barthilas and held 25 yd past it for
// the player who stood at the gate, 15 minutes at a time). With a real player in the group in this map the lead opens the doors
// on its route that a player opens with a click, as a player in front would; the door stays open (the autoclose of 3 s would shut
// it again before the player, who follows up to 25 yd behind, is through). Other closed doors are handled as before.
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
    if (!realPlayer)
        return false;
    GameObject* door = ClosedDoorOnPath(bot, path, true, true);
    if (!door)
        return false;
    door->SetGoState(GO_STATE_ACTIVE);
    TC_LOG_INFO("playerbots", "BotLife {}: map {} opened {} ({}, spawn {}) on its route for the real player of the group, door {:.0f} yd away",
        bot->GetName(), bot->GetMapId(), door->GetName(), door->GetEntry(), door->GetDBTableGUIDLow(), bot->GetExactDist(door));
    return true;
}

// ev_strat_service_alliance_run3.txt, point 1: a real player of a dungeon finder group is cut off from the lead:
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
        TC_LOG_INFO("playerbots", "BotLife {}: arrival wait: the real player {} is {} ({})", bot->GetName(), member->GetName(),
            cut ? "cut off from the lead" : "on the same path as the lead", cut ? why : "path <= 25 yd, no closed door");
    t.lfgCutGuid = member->GetGUID();
    t.lfgCutAt = now;
    t.lfgCut = cut;
    return cut;
}

static bool GossipReached(Player* bot, WorldObject* target);

// (door-held) a locked door is opened the way a player opens it: walk to the scripted object next to it and use it (Defias Cannon)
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
    TC_LOG_INFO("playerbots", "BotLife {}: used {} ({}) to open {} ({}) in map {}", bot->GetName(), opener->GetName(), opener->GetEntry(),
        door->GetName(), door->GetEntry(), bot->GetMapId());
    return true;
}

namespace
{
    // (door-detour) an open door within range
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

// (door-detour) the mmap path ignores doors, so the shortest path can run through a held door while a player simply walks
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
        TC_LOG_INFO("playerbots", "BotLife {}: map {} detour by door spawn {} {}, the route to {:.0f} {:.0f} {:.0f} still runs through door {} (spawn {})",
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
    TC_LOG_INFO("playerbots", "BotLife {}: map {} walks around door {} (spawn {}) by the open door {} ({}, spawn {}): {:.0f} yd of path to {:.0f} {:.0f} {:.0f}",
        bot->GetName(), bot->GetMapId(), heldDoor->GetEntry(), heldDoor->GetDBTableGUIDLow(), best->GetName(), best->GetEntry(),
        t.doorDetourSpawn, bestLen, x, y, z);
    bot->GetMotionMaster()->MovePoint(0, t.doorDetourX, t.doorDetourY, t.doorDetourZ, true);
    t.lastMoveOrder = now;
    t.hasDest = false;
    return true;
}

// (door-held) the leader does not walk to x/y/z through a held door: it opens it the player's way, or - dropTarget, the target
// of the target choice - gives the target up without skipping it (the target choice leaves it out while the door is shut and
// takes the kill-gate, Deadmines: the Defias Watchers that wake the Foe Reaper), or waits (5 minutes at most)
static bool LeaderRouteBlocked(Player* bot, BotLifeInfo& t, float x, float y, float z, uint32 now, bool dropTarget = false)
{
    PathGenerator path(bot);
    path.CalculatePath(x, y, z, false);
    OpenPlayerDoorOnPath(bot, path);   // (door-click)
    GameObject* door = ClosedDoorOnPath(bot, path);
    if (!door)
    {
        t.doorDetourSpawn = 0;   // (door-detour) the route is clear (from the waypoint, or the door opened)
        return false;
    }
    if (UseDoorOpener(bot, t, door, now))
        return true;
    if (!dropTarget && WalkAroundHeldDoor(bot, t, door, x, y, z, now))   // (door-detour)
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
            TC_LOG_INFO("playerbots", "BotLife {}: map {} route to {:.0f} {:.0f} {:.0f} blocked by door {} (spawn {}), door {:.0f} yd away, {}, waiting {} s",
                bot->GetName(), bot->GetMapId(), x, y, z, door->GetEntry(), door->GetDBTableGUIDLow(), bot->GetExactDist(door),
                dropTarget ? "target given up" : "leader waits", t.doorBlockedSince ? (now - t.doorBlockedSince) / 1000 : 0);
        }
    }
    if (dropTarget)
    {
        if (bot->isMoving())
            bot->StopMoving();
        if (t.dungeonGateTarget)
            t.dungeonGateSkip.insert(t.dungeonTarget);   // (fix304) a gate mob behind the door is not picked again every tick
        t.dungeonTarget = 0;
        t.dungeonGateTarget = false;
        t.dungeonEngageSince = 0;
        t.hasDest = false;
        return true;
    }
    if (!t.doorBlockedSince)
        t.doorBlockedSince = now;
    if (now - t.doorBlockedSince >= 300000)
        return false;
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

// (bot-areatrigger) the area triggers with a script, per map (built once)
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

// (ubrs-rend-arena) Rend is still to be done: he is not pulled on his balcony, the way to him goes into the arena first
static bool UbrsStadiumPending(Player* bot, uint32 bossEntry)
{
    if (bot->GetMapId() != UBRS_MAP || bossEntry != UBRS_NPC_REND)
        return false;
    InstanceScript* script = bot->GetInstanceScript();
    return script && script->GetBossState(UBRS_DATA_GYTH) != DONE;
}

bool BotLifeMgr::DungeonLeaderUpdate(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    {
        GroupWing const wing = BotLifeWingOf(bot->GetGroup());   // (wing-area)
        t.dungeonWingArea = wing.area;
        t.dungeonWingList = wing.list;
    }
    // (bot-areatrigger) a client sends the scripted area triggers its player walks into; a bot has none, so do it here
    if (now >= t.areaTriggerCheck && bot->IsAlive() && bot->GetMap()->IsDungeon())
    {
        t.areaTriggerCheck = now + 1000;
        for (AreaTriggerEntry const* at : ScriptedAreaTriggers(bot->GetMapId()))
            if (!t.areaTriggersFired.count(at->ID) && bot->IsInAreaTrigger(at))
            {
                t.areaTriggersFired.insert(at->ID);
                TC_LOG_INFO("playerbots", "BotLife {}: sets off area trigger {} on map {}", bot->GetName(), at->ID, bot->GetMapId());
                bool const handled = sScriptMgr->OnAreaTrigger(bot, at, true);
                // (ubrs-rend-wait) the script answers true only when Rend is there to start the event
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
                        TC_LOG_INFO("playerbots", "BotLife {}: map 229 holds in the arena until Gyth and Rend are dead", bot->GetName());
                    }
                }
            }
    }
    // (spm-purify) Shado-Pan Monastery: the Residual / Vestige / Fragment of Hatred carry Apparitions (damage taken is set to 0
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
        bool immortal = false;
        for (Creature* h : hatred)
            if (h->IsAlive() && h->HasAura(111698)) { immortal = true; break; }
        if (immortal)
        {
            // Purification Ritual (111690) is a 4 s cast with interrupt flags 63 (movement, pushback, auto attack, direct damage).
            // The old code clicked every 1.5 s while the bot kept fighting / moving and the adds kept hitting it, so every cast was
            // cut off before it finished (982 clicks on one defender, 0 purified, dev 3-11). No re-click while the cast runs (checked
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
                    bool instant = tr.first > PURIFY_NORMAL_TRIES;
                    TC_LOG_INFO("playerbots", "BotLife {}: clicks Slain Shado-Pan Defender {} to purify the Hatred (try {}/{}{})", bot->GetName(),
                        best->GetSpawnId(), tr.first, PURIFY_MAX_TRIES, instant ? ", instant: the casts were interrupted" : "");
                    if (instant)
                        bot->CastSpell(best, 111690, true);   // triggered = no cast time, cannot be interrupted by the adds
                    else
                        best->HandleSpellClick(bot);
                    if (tr.first >= PURIFY_MAX_TRIES)
                        TC_LOG_INFO("playerbots", "BotLife {}: gives up on Slain Shado-Pan Defender {} after {} tries", bot->GetName(), best->GetSpawnId(), tr.first);
                }
                return true;
            }
        }
    }
    // (escort-of-player) a player of the group started an escort (Muyoh in Wailing Caverns, started by the real player of a
    // dungeon finder group): the leader takes it on as if it had started it, so it stays with the NPC and the group with it (382). Checked before the combat handling: a leader that fights
    // elsewhere when the player starts the escort goes to the NPC after that fight.
    if (t.escortNpc.IsEmpty() && bot->IsAlive() && bot->GetGroup() && bot->GetMap()->IsDungeon())
    {
        thread_local std::unordered_map<ObjectGuid::LowType, uint32> nextEscortScan;
        uint32& next = nextEscortScan[bot->GetGUID().GetCounter()];
        if (now >= next)
        {
            next = now + 2000;
            // search around the real players of the group: the leader may be far away on its own route when the player
            // starts the escort (Richaranor at Lord Serpentis, 24-10 13:38)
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
                    t.escortUntil = now + 25 * MINUTE * IN_MILLISECONDS;
                    TC_LOG_INFO("playerbots", "BotLife: leader {} stays with {} ({}), escorted by {} of the group", bot->GetName(),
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
    // ev_strat_service_alliance_run2.txt, point 1: arrival hold. The lead of a dungeon finder group with a real player
    // does not pull the first pack or walk off until that player is in this map and within 25 yd (at most 90 s after arrival, then it
    // goes on anyway). run3 point 1: "within reach" is within 25 yd AND on the same path (<= 40 yd of mmap path, no
    // closed door in between, LfgPlayerCutOff); the time-out is now 5 minutes (as PartyLeaderWait). Runs before the combat handling; a bot that is already fighting (or whose party is) just fights on, and the
    // combat branches below never pick a new target. After this the normal wait (PartyLeaderWait: 40/25 yd, 5 min) takes over. 04-11: within reach = 25 yd, inside the 28 yd follow range of a client.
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
                TC_LOG_INFO("playerbots", "BotLife {}: arrival wait over ({}), the lead goes on", bot->GetName(),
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
    if (bot->IsInCombat())
    {
        // in combat for 3 minutes without a victim and without a kill: say who attacks, skip them, clear it
        auto& lc = t.leadCombat;   // (kills seen, since), per leader
        if (bot->GetVictim() || lc.first != t.dungeonKills || !lc.second)
        {
            lc.first = t.dungeonKills;
            lc.second = now;
        }
        // (leadcombat-unfightable) nothing fightable attacks the leader (triggers, hidden or stealthed units) and no boss
        // fight is running (a boss can be unselectable for a phase): stop after 15 s
        else if (now - lc.second > 180000 || (now - lc.second > 15000 && !HasVisibleFightableAttacker(bot) && !EncounterInProgress(bot)))
        {
            uint32 waited = uint32((now - lc.second) / 1000);
            lc.second = now;
            uint32 n = 0;
            for (Unit* attacker : bot->getAttackers())
            {
                ++n;
                TC_LOG_INFO("playerbots", "BotLife: leader combat attacker of {}: {} entry {} at {:.0f} {:.0f} {:.0f}, {:.0f} yd, alive {}, flags {:#x}, spawn {}",
                    bot->GetName(), attacker->GetName(), attacker->GetEntry(), attacker->GetPositionX(), attacker->GetPositionY(),
                    attacker->GetPositionZ(), bot->GetExactDist(attacker), attacker->IsAlive() ? 1 : 0, attacker->GetUInt32Value(UNIT_FIELD_FLAGS),
                    attacker->ToCreature() ? attacker->ToCreature()->GetSpawnId() : 0);
                if (Creature* ac = attacker->ToCreature())
                    t.dungeonSkip.insert(uint32(ac->GetSpawnId()));
            }
            TC_LOG_INFO("playerbots", "BotLife: leader {} in combat {} s without a victim or a kill ({} attackers) - combat stop", bot->GetName(), waited, n);
            QueueCombatStop(bot);
        }
        // (unhurt-foe) a victim that cannot be hurt yet (Raigonn before Commander Ri'mok is dead): its health has not changed
        // at all for 120 s (unhurt-foe-health). The whole party leaves it alone for 5 minutes, then it is tried again. The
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
            TC_LOG_INFO("playerbots", "BotLife: leader {} leaves {} ({}) alone in map {}: health {} of {} unchanged for 120 s, its victim {}, it cannot be hurt yet - again in 5 minutes",
                bot->GetName(), foe->GetName(), foe->GetEntry(), bot->GetMapId(), foe->GetHealth(), foe->GetMaxHealth(),
                foe->GetVictim() ? foe->GetVictim()->GetName() : std::string("-"));
            uint32 const until = now + 5 * MINUTE * IN_MILLISECONDS;
            if (Group* group = bot->GetGroup())
                for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                    if (Player* member = ref->GetSource())
                        if (member->GetMap() == bot->GetMap())
                        {
                            if (PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member))
                                memberAI->life.avoidCreature[foe->GetEntry()] = until;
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
        // (466-phase-add) a boss phase in which the boss itself is unselectable and an add must be killed (Liu Flameheart at 30%: Yu'lon,
        // which only fights back once it has been hit, then cleanses Liu): the engine has no victim and nothing attacks the party, so the
        // 20 s lingering-combat clear of the party let Liu evade (and despawn Yu'lon) five times in a row. Take the add as unlisted target.
        if (!bot->GetVictim() && !HasVisibleFightableAttacker(bot) && EncounterInProgress(bot))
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
        // three minutes of "fighting" without a kill: the fight is stuck (unreachable mob,
        // a member chasing something it cannot hit) - stop it, skip that spawn and go on
        auto& nk = t.noKill;   // (kills seen, since), per leader
        if (nk.first != t.dungeonKills || !nk.second)
        {
            nk.first = t.dungeonKills;
            nk.second = now;
        }
        else if (now - nk.second > 180000)
        {
            nk.second = now;
            TC_LOG_INFO("playerbots", "BotLife: {} stuck fight in dungeon map {} at {:.0f} {:.0f} {:.0f}: party in combat 3 min without a kill - combat stop, target spawn {} skipped",
                bot->GetName(), bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), t.dungeonTarget);
            if (Group* group = bot->GetGroup())
                for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                    if (Player* member = ref->GetSource())
                        if (member != bot && member->GetMap() == bot->GetMap())
                        {
                            // who holds this member in combat
                            for (Unit* attacker : member->getAttackers())
                                TC_LOG_INFO("playerbots", "BotLife: stuck fight attacker of {} ({:.0f} yd from the leader): {} entry {} at {:.0f} {:.0f} {:.0f}, {:.0f} yd from the member, alive {}, flags {:#x}, evading {}",
                                    member->GetName(), bot->GetExactDist(member), attacker->GetName(), attacker->GetEntry(),
                                    attacker->GetPositionX(), attacker->GetPositionY(), attacker->GetPositionZ(), member->GetExactDist(attacker),
                                    attacker->IsAlive() ? 1 : 0, attacker->GetUInt32Value(UNIT_FIELD_FLAGS),
                                    attacker->ToCreature() && attacker->ToCreature()->IsInEvadeMode() ? 1 : 0);
                            QueueCombatStop(member);
                        }
            // (stuckattacker) do not stand still: the attacker that holds a member becomes the target of the whole group
            if (Group* grp = bot->GetGroup())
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
                    TC_LOG_INFO("playerbots", "BotLife: {} stuck fight: the group goes for the attacker {} itself for 90 s", bot->GetName(), pick.ToString());
                    for (GroupReference* ref = grp->GetFirstMember(); ref; ref = ref->next())
                        if (Player* member = ref->GetSource())
                            if (PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member))
                            {
                                memberAI->life.stuckAttacker = pick;
                                memberAI->life.stuckAttackerUntil = now + 90000;
                            }
                    t.stuckAttacker = pick;
                    t.stuckAttackerUntil = now + 90000;
                }
            }
            // (stuck-boss) a boss spawn is never skipped here: the route behind it stays shut (Foe Reaper 5000)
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
            if (t.dungeonTarget && !stuckBoss)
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
        // 437/hos-brann: Brann's event is done (boss state DONE): he stays at his console for good - stop following him, Sjonnir's door is open.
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
            // (301-movement) a follow already running on this NPC is left alone (re-issuing it restarts the spline)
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
    // (ubrs-rend-wait) stadium event running: no other target until it is over or the time limit has passed. Only the deadline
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
            TC_LOG_INFO("playerbots", "BotLife {}: map {} stadium wait over ({})", bot->GetName(), bot->GetMapId(),
                over ? "Gyth and Rend are down" : "time limit");
            if (!over)
                t.dungeonSkip.insert(UBRS_REND_SPAWN);   // (ubrs-rend-arena) or the leader walks back and waits again
            t.ubrsRendWaitUntil = 0;
            t.hasDest = false;
        }
        else
        {
            t.dungeonEngageSince = 0;
            t.lastProgressCheck = 0;   // (wait-stall) standing here is no stalled walk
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
            // what this NPC has for the party: hand-ins (2) or quests to take (1)
            auto worth = [&](uint32 entry) -> uint32
            {
                uint32 best = 0;
                for (Player* m : members)
                {
                    for (uint32 questId : sObjectMgr->GetCreatureQuestInvolvedRelations(entry))
                        if (m->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE)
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
                TC_LOG_INFO("playerbots", "BotLife {}: dungeon quests at {} ({}) in map {}: {} taken, {} handed in", bot->GetName(), npc->GetName(),
                    npc->GetEntry(), qmap->GetId(), taken, handed);
            };
            bool const start = t.dungeonKills == 0;
            if (run.walkTo)
            {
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
                        // (door-click) Archmage Angela Dosantos stands past the Service Entrance Gate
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
                    if (seen.count(qn.spawnId) || OutsideWing(t.dungeonWingArea, t.dungeonWingList, qn.spawnId, qn.area))   // (wing-area)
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
                        TC_LOG_INFO("playerbots", "BotLife {}: sets the party down at quest NPC {} ({}) in map {} to hand in", bot->GetName(),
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
                        TC_LOG_INFO("playerbots", "BotLife {}: sets the party down at the spawn of quest NPC {} (not loaded) in map {} to hand in",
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

    // wait for the group: members far behind, resting, looting, or dead (the world thread resurrects them);
    // waiting does not count against the target / pull timeouts
    bool wait = PartyLeaderWait(bot, t, now);
    if (!wait)
        if (Group* group = bot->GetGroup())
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* member = ref->GetSource())
                    // (lfg-rez-wait) also for a real player who lies dead on this map and has not released: the healer's own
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
        // (wait-stall) the stall clock of the walk (Travel: no new best distance for 4 minutes) kept running while the lead stood still
        // for its group, so the first step after a long wait gave the target up as "unreachable". The clock starts again after the wait.
        t.lastProgressCheck = 0;
        return true;
    }
    t.dungeonTargetActive += tickDelta;
    if (t.dungeonBosses != t.dungeonBossSeen)   // (final-first) time of the last boss kill
    {
        t.dungeonBossSeen = t.dungeonBosses;
        t.dungeonBossSince = now;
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
    // about 15 yards from the boss, on its own part of the map, at most twice per run (the count is kept in
    // dungeonDynPicks under a key no creature has).
    auto hopToBoss = [&](Creature* boss) -> bool
    {
        static constexpr uint32 BOSS_HOP_KEY = 0xFFFFFFFFu;
        if (!boss || !boss->IsAlive() || !bot->IsValidAttackTarget(boss) || RealPlayerNear(bot, 100000.0f))
            return false;
        uint32& hops = t.dungeonDynPicks[BOSS_HOP_KEY];
        if (hops >= 2)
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
        float const o = std::atan2(boss->GetPositionY() - y, boss->GetPositionX() - x);
        TC_LOG_INFO("playerbots", "BotLife {}: map {} sets the party down at boss {} ({}): no path from {:.0f} {:.0f} {:.0f}, now at {:.0f} {:.0f} {:.0f} ({:.0f} yd from it)",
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
        if (hops >= 2)
            return false;
        ++hops;
        float const o = std::atan2(s.y - bot->GetPositionY(), s.x - bot->GetPositionX());
        TC_LOG_INFO("playerbots", "BotLife {}: map {} sets the party down at the spawn of boss {} (not loaded): no path from {:.0f} {:.0f} {:.0f}",
            bot->GetName(), map->GetId(), s.entry, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        if (Group* group = bot->GetGroup())
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* member = ref->GetSource())
                    if (member->GetMap() == map && member->IsAlive())
                        QueueTeleport(member, map->GetId(), s.x + frand(-2.0f, 2.0f), s.y + frand(-2.0f, 2.0f), s.z + 0.5f, o);
        t.hasDest = false;
        t.path.clear();
        Count(BLC_UNSTUCK);
        return true;
    };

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
            // (timeout-hop) a boss the party does not get to on foot in time: the hop of an unreachable boss first
            if (current->boss && (creature ? hopToBoss(creature) : hopToSpawn(*current)))
                t.dungeonTargetActive = 0;
            else
            {
                SkipDungeonTarget(bot, t, "target timeout");
                current = nullptr;
            }
        }
        // (progress-limit) the 120 s above do not count fights, so a far target on a ledge was followed for 4-7 minutes (Wicked
        // Grotto). Trash only: still out of reach and nobody fighting long after the pick means it is given up.
        else if (!current->boss && now - t.dungeonTargetSince > DUNGEON_TARGET_WALLCLOCK && !bot->IsInCombat()
            && (!creature || !creature->IsInCombat())
            && bot->GetExactDist(creature ? creature->GetPositionX() : current->x, creature ? creature->GetPositionY() : current->y,
                creature ? creature->GetPositionZ() : current->z) > 60.0f)
        {
            SkipDungeonTarget(bot, t, "no progress");
            current = nullptr;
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
            if (s.boss && BossWaitsForEvent(bot, t, s.entry))   // 437/hos-brann: the event NPC first (TryEventGossip), then the boss
                continue;
            if (c && IsAvoidedTarget(bot, c))   // (unhurt-foe) left alone for now, still counts as a boss left
                continue;
            // (fix304) a patrol that walked more than 60 yd from its home is no pull target (the leader chased it out of the instance)
            if (!s.boss && c && !c->IsInCombat() && c->GetExactDist(c->GetHomePosition()) > 60.0f)
                continue;
            float x = c ? c->GetPositionX() : s.x, y = c ? c->GetPositionY() : s.y, z = c ? c->GetPositionZ() : s.z;
            float dx = bot->GetPositionX() - x, dy = bot->GetPositionY() - y, dz = (bot->GetPositionZ() - z) * 3.0f;
            candidates.emplace_back(dx * dx + dy * dy + dz * dz, &s, c);
        }
        std::sort(candidates.begin(), candidates.end(), [](auto const& a, auto const& b) { return std::get<0>(a) < std::get<0>(b); });
        // (boss-order) a boss is only taken when no boss with a lower encounter index is still to be fought (TJS: Liu Flameheart
        // before Wise Mari / Lorewalker, Deadmines). A boss without an index, or one that is skipped / dead / not attackable,
        // is no longer in the list, so it never blocks the run.
        {
            auto orderOf = [&](BotLifeInstanceSpawn const* s) -> uint32
            {
                if (!s->boss)
                {
                    // (starter-order) trash that starts an encounter waits for the bosses before that encounter
                    for (BotLifeEncounterStarter const& st : s_encounterStarters)
                        if (st.mapId == map->GetId() && st.spawnId == s->spawnId)
                        {
                            auto o = s_bossOrder.find(std::make_pair(st.mapId, st.bossEntry));
                            return o != s_bossOrder.end() ? o->second : 0xFFFFFFFFu;
                        }
                    return 0xFFFFFFFFu;
                }
                // (p301f-hakkar-order) a boss that rose after a trigger (a player used the Shrine of the Soulflayer: Avatar of Hakkar, encounter index 7)
                // is not held back by the bosses with a lower index: the bots stood 4 minutes at the wardens (index 1-6) while the Avatar was up
                {
                    std::lock_guard<std::mutex> lock(s_risenBossesLock);
                    if (s_risenBosses.count(s->spawnId))
                        return 0;
                }
                auto o = s_bossOrder.find(std::make_pair(map->GetId(), s->entry));
                return o != s_bossOrder.end() ? o->second : 0xFFFFFFFFu;
            };
            uint32 firstBoss = 0xFFFFFFFFu;
            for (auto const& cand : candidates)
                firstBoss = std::min(firstBoss, orderOf(std::get<1>(cand)));
            if (firstBoss != 0xFFFFFFFFu)
                candidates.erase(std::remove_if(candidates.begin(), candidates.end(), [&](auto const& cand)
                    { uint32 const o = orderOf(std::get<1>(cand)); return o != 0xFFFFFFFFu && o > firstBoss; }), candidates.end());
        }
        // a run that already skipped many empty spawns (End Time: 70-100 'nothing at spawn') takes the creatures
        // that really exist first - a spawn of another timeline is not worth the walk
        if (t.dungeonSkip.size() >= 12)
            std::stable_partition(candidates.begin(), candidates.end(), [](auto const& a) { return std::get<2>(a) != nullptr; });
        // (final-first) a boss is down and no other one for 8 minutes: the last boss of the dungeon goes before all trash, the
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
        // nearest one the navmesh can actually reach (floors above / below are close but far away on foot)
        uint32 tried = 0;
        uint32 doorBlocked = 0;   // (door-block)
        uint32 doorUntested = 0;  // (door-held)
        for (auto const& cand : candidates)
        {
            BotLifeInstanceSpawn const* s = std::get<1>(cand);
            Creature* c = std::get<2>(cand);
            float x = c ? c->GetPositionX() : s->x, y = c ? c->GetPositionY() : s->y, z = c ? c->GetPositionZ() : s->z;
            if (s->boss && UbrsStadiumPending(bot, s->entry))   // (ubrs-rend-arena)
            {
                x = UBRS_HOLD_X;
                y = UBRS_HOLD_Y;
                z = UBRS_HOLD_Z;
            }
            // A creature that stands in lava or slime is no pull target: the path ends in the liquid and the party burns there.
            // Blackrock Depths: the twelve Fireguard Destroyers in the lava lake (x 1000-1160, y -240 to -360) were taken one after the other, about
            // 4,000 bot deaths a day by lava on the live server (22-24 Oct). A boss is still fought.
            if (!s->boss && (bot->GetMap()->GetLiquidStatus(bot->GetPhaseMask(), x, y, z, MAP_LIQUID_TYPE_MAGMA | MAP_LIQUID_TYPE_SLIME,
                nullptr, bot->GetCollisionHeight()) & MAP_LIQUID_STATUS_IN_CONTACT))
            {
                t.dungeonTarget = s->spawnId;
                SkipDungeonTarget(bot, t, "in lava or slime");
                t.dungeonTarget = 0;
                continue;
            }
            // (grotto-cap) 12, not 6: Wicked Grotto has 8 Vile Larvae on a cut-off island next to each other (324816-324823); the 7th was taken
            // untested, the party walked 8 minutes round the island to it (target timeout) and the run ended partial before Lord Vyletongue (19-11)
            if (++tried > 12)
            {
                // (door-held) once a door has held a target back, the pick that is not tested any more must not lie behind it
                // either (24-10, Deadmines: the first six were behind the Foundry Door, the seventh was taken untested and the
                // leader stood in front of the door until it timed out - the kill-gate never came)
                if (doorBlocked)
                {
                    if (++doorUntested > 40)
                        break;   // that many behind the door: the kill-gate or the wait below
                    PathGenerator untested(bot);
                    untested.CalculatePath(x, y, z, false);
                    if (ClosedDoorOnPath(bot, untested))
                    {
                        ++doorBlocked;
                        continue;
                    }
                }
                current = s;   // stop testing paths, the stuck detection handles the rest
                creature = c;
                break;
            }
            PathGenerator path(bot);
            path.CalculatePath(x, y, z, false);
            G3D::Vector3 const& end = path.GetActualEndPosition();
            float ex = end.x - x, ey = end.y - y, ez = end.z - z;
            // a boss far away up a long ramp (Lord Serpentis): the search stops short of it - a partial
            // path that brings the party at least 25 yards closer is taken, the search from there goes on (a real dead
            // end is found by the stuck detection)
            // (part 2: any target, not only a boss)
            bool const closer = (path.GetPathType() & PATHFIND_INCOMPLETE)
                && std::sqrt(ex * ex + ey * ey + ez * ez) + 25.0f < bot->GetExactDist(x, y, z);
            // (incomplete-near) a partial path that ends within 8 yards of the target is good enough (a mesh seam between the
            // entrance hall and the garden of Scarlet Monastery: the mobs there were skipped as 'no path' while groups loot them)
            bool const nearEnd = (path.GetPathType() & PATHFIND_INCOMPLETE) && ex * ex + ey * ey + ez * ez < 8.0f * 8.0f;
            bool usable = ((path.GetPathType() & PATHFIND_NORMAL) && ex * ex + ey * ey + ez * ez < 12.0f * 12.0f) || closer || nearEnd;
            if (usable && PathThroughHarmfulLiquid(bot, path))
            {
                TC_LOG_INFO("playerbots", "BotLife {}: map {} path to spawn {} ({}) runs through lava or slime",
                    bot->GetName(), bot->GetMapId(), s->spawnId, c ? c->GetName() : std::string("not loaded"));
                usable = false;
            }
            if (usable)
            {
                OpenPlayerDoorOnPath(bot, path);   // (door-click)
                // (door-block) behind a closed door: open what the bots may open, otherwise take the next candidate
                if (GameObject* door = ClosedDoorOnPath(bot, path))
                {
                    if (UseDoorOpener(bot, t, door, now) || OpenDoorsNear(bot, 45.0f))
                        return true;
                    ++doorBlocked;
                    continue;
                }
                current = s;
                creature = c;
                break;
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
                // (344-nopath) diagnostics: the first three no path skips of a run (the counter is cleared with the run)
                auto const noPathIt = t.dungeonSkipWhy.find("no path");
                if (noPathIt == t.dungeonSkipWhy.end() || noPathIt->second < 3)
                    TC_LOG_INFO("playerbots", "BotLife {}: map {} no path to spawn {} at {:.0f} {:.0f} {:.0f}: path type 0x{:x}, bot at {:.0f} {:.0f} {:.0f}, end {:.0f} {:.0f} {:.0f} ({:.0f} yd from the spawn)",
                        bot->GetName(), bot->GetMapId(), s->spawnId, x, y, z, uint32(path.GetPathType()),
                        bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), end.x, end.y, end.z, std::sqrt(ex * ex + ey * ey + ez * ez));
            }
            if (s == finalFirst)
                continue;   // (final-first) tried early only: no skip, the normal order stays open
            t.dungeonTarget = s->spawnId;
            SkipDungeonTarget(bot, t, "no path");
            t.dungeonTarget = 0;
        }
        // (door-block) every target lies behind a closed door that stays shut: the kill-gate, the unlisted targets, an event or a
        // sealed boss come first (a player kills what opens the door, Deadmines: the Defias Watchers and the Foe Reaper), then
        // the leader waits (5 minutes at most) instead of leaving the dungeon
        bool doorWait = false;
        if (!current && doorBlocked)
        {
            if (!t.doorBlockedSince)
                t.doorBlockedSince = now;
            if (now - t.doorBlockedSince < 300000)
            {
                thread_local std::unordered_map<ObjectGuid::LowType, uint32> s_doorWaitLog;   // (fix304) once per 30 s per bot
                uint32& lastDoorLog = s_doorWaitLog[bot->GetGUID().GetCounter()];
                if (now - lastDoorLog > 30000)
                {
                    lastDoorLog = now;
                    TC_LOG_INFO("playerbots", "BotLife: {} dungeon map {}: {} targets lie behind a closed door, kill-gate or wait", bot->GetName(), bot->GetMapId(), doorBlocked);
                }
                doorWait = true;
            }
        }
        else if (current)
            t.doorBlockedSince = 0;
        // all bosses down: the run is done, the leftover trash can stay
        if (current && hasBoss && !bossLeft && t.dungeonBosses)
            current = nullptr;
        // MoP kill-gate - clear the gate mobs so the sealed boss (Ook-Ook e.d.) becomes attackable.
        // (1-10: before the targets outside the spawn list - the first run found 43 hozen and then spent its thirty
        // minutes on summoned hoplings.)
        bool gatePicked = false;
        if (!current)
            if (BotLifeInstanceSpawn const* gate = PickKillGate(bot, t, map, spawnsIt->second, now, creature))
            {
                current = gate;
                gatePicked = true;
                // (fix304) doorBlockedSince is not reset here: the wait must be able to expire when the gate cannot be reached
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
        // (door-held) not while targets wait behind a held door: the walk to an event object would run through that door
        if (!current && !doorWait && TryEventGossip(botAI, t, now))
            return true;
        // a boss that is still sealed - walk up to it, many encounters begin when a player comes near
        if (!current && VisitSealedBoss(bot, t, map, diffBit, now, tickDelta))
            return true;
        if (!current && doorWait)   // (door-held) nothing else to do: the door opens when its boss is down (the boss wakes up in 15 s)
            return true;
        // BotLife (boss-left): a mandatory boss that is still alive (sealed until an event runs: the Avatar of Hakkar waits for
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
                if (c && c->IsAlive() && !c->IsInEvadeMode())
                {
                    aliveBoss = true;
                    break;
                }
            }
            uint32& rounds = t.gossipEmpty[0x3FFFFFF0u + (t.dungeonBosses & 0xF)];   // rounds per boss count
            if (aliveBoss && rounds < 3)
            {
                ++rounds;
                TC_LOG_INFO("playerbots", "BotLife {}: map {} bosses still alive after the sweep, round {} of 3: sealed boss and event objects again",
                    bot->GetName(), map->GetId(), rounds);
                t.dungeonSealedVisited.clear();
                t.dungeonSealedTarget = 0;
                for (auto it = t.gossipEmpty.begin(); it != t.gossipEmpty.end();)   // event objects given up earlier: again
                    it = ((it->first & 0xE0000000u) == 0x20000000u && it->first < 0x3FFFFFF0u) ? t.gossipEmpty.erase(it) : std::next(it);
                t.nextGossipTry = 0;
                t.dungeonSealedWait = now + 30000;
                return true;
            }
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
                    TC_LOG_INFO("playerbots", "BotLife {}: map {} boss spawn {} entry {} left: {}", bot->GetName(), map->GetId(), s.spawnId, s.entry,
                        !c ? "not loaded" : !c->IsAlive() ? "dead" : t.dungeonSkip.count(s.spawnId) ? "skipped"
                        : c->IsInEvadeMode() ? "evading" : c->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE) ? "not attackable"
                        : !bot->IsValidAttackTarget(c, nullptr, nullptr, true) ? "no valid target" : "?");
                }
            if (_debug)
                TC_LOG_INFO("playerbots", "BotLife {}: dungeon map {} cleared ({} kills, {} bosses)", bot->GetName(), map->GetId(),
                    t.dungeonKills, t.dungeonBosses);
            return false;
        }
        t.dungeonTarget = current->spawnId;
        t.dungeonGateTarget = gatePicked;
        t.dungeonTargetSince = now;
        t.dungeonTargetActive = 0;
        t.state = BotLifeState::GO_GRIND;
    }

    float tx = creature ? creature->GetPositionX() : current->x;
    float ty = creature ? creature->GetPositionY() : current->y;
    float tz = creature ? creature->GetPositionZ() : current->z;
    float dist = bot->GetExactDist(tx, ty, tz);

    // (ubrs-rend-arena) the leader can see Rend from the floor and gave him up there (engage timeout), or never came within area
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

    if (!t.hasDest || t.destMap != map->GetId() || std::fabs(t.destX - tx) > 5.0f || std::fabs(t.destY - ty) > 5.0f)
    {
        if (LeaderRouteBlocked(bot, t, tx, ty, tz, now, true))   // (door-held)
            return true;
        SetDest(t, map->GetId(), tx, ty, tz, 8.0f);
    }
    Travel(bot, t, now);
    if (!t.hasDest)
    {
        // stuck: a closed door, or this one is not reachable
        if (OpenDoorsNear(bot, 45.0f))
            return true;
        if (current->boss && hopToBoss(creature))
            return true;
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

        bool operator()(Creature* c) const
        {
            if (!c->IsAlive() || c->IsInEvadeMode() || (c->GetSpawnId() && listed.count(uint32(c->GetSpawnId()))))
                return false;
            // (dynskip-near) a boss that was given up from far away is taken again once the leader stands next to it, three picks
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
            if (IsHorsemanOutsideHisDungeon(bot, c->GetEntry()))   // (344-horseman)
                return false;
            // (spm-flight) an add on a scripted flight path (Gu Cloudstrike's Azure Serpent over the abyss east of his platform) is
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
            // 328c-5-bossrange: a summoned boss (Majordomo Executus with his Flamewakers, Ragnaros) stands far from the
            // last listed spawn: a boss counts within 400 yards, the rest within the usual range
            if (!bot->IsWithinDistInMap(c, boss ? 400.0f : range) || !c->IsHostileTo(bot))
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
    UnlistedTargetCheck check{ bot, t, this, _instanceSpawnIds, 80.0f };
    Creature* target = nullptr;
    if (!t.dungeonDynTarget.IsEmpty())
    {
        target = ObjectAccessor::GetCreature(*bot, t.dungeonDynTarget);
        if (target && !check(target))
            target = nullptr;
        if (target)
        {
            t.dungeonDynActive += tickDelta;
            // 328c-5-bosswalk: three times the timeout for the walk to a boss up to 400 yards away
            if (t.dungeonDynActive > (IsBossEntry(target->GetEntry()) ? 3 * DUNGEON_UNLISTED_TIMEOUT : DUNGEON_UNLISTED_TIMEOUT))
            {
                TC_LOG_INFO("playerbots", "BotLife {}: map {} gives up on unlisted target {} ({}) at dist {:.0f}", bot->GetName(), bot->GetMapId(),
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
        cell.Visit(pair, visitor, *bot->GetMap(), *bot, 400.0f);   // 328c-5-visit: the check keeps non-bosses to check.range
        for (Creature* c : found)
            if (!target || bot->GetExactDist(c) < bot->GetExactDist(target))
                target = c;
        if (target)
        {
            t.dungeonDynTarget = target->GetGUID();
            t.dungeonDynActive = 0;
            ++t.dungeonDynPicks[target->GetEntry()];
            t.dungeonDynSkip.erase(target->GetGUID());   // (dynskip-near) a boss taken again from close by gets a full new try
            if (IsBossEntry(target->GetEntry()) || now - t_lastUnlistedLog > 20000 || _debug)
            {
                t_lastUnlistedLog = now;
                TC_LOG_INFO("playerbots", "BotLife {}: map {} unlisted target {} ({}{}) at dist {:.0f}, {} in reach", bot->GetName(), bot->GetMapId(),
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
        TC_LOG_INFO("playerbots", "SCENARIO {} (map 1005, chapter {}): {}", bot->GetName(), chapter, text);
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
    // scenariokegs: chapter 1 only ends when the lightning keeps hitting kegs that do not burn (each hit fills the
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

bool BotLifeMgr::EngageUnlistedTarget(PlayerbotAI* botAI, BotLifeInfo& t, Creature* creature, uint32 now)
{
    Player* bot = botAI->GetBot();
    float const dist = bot->GetExactDist(creature);
    if (dist < 12.0f || (dist < 30.0f && bot->IsWithinLOSInMap(creature)))
    {
        botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Set(creature);
        bot->SetSelection(creature->GetGUID());
        bool ranged = PlayerBotSpec::IsRanged(bot);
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
        if (LeaderRouteBlocked(bot, t, tx, ty, tz, now))   // (door-held)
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
                || OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))   // (wing-area)
                continue;
            if (t.dungeonSealedTarget && t.dungeonSealedTarget != s.spawnId)
                continue;   // finish the one we are on our way to
            Creature* c = SpawnCreature(map, s.spawnId);
            if (c && !c->IsAlive())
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
        TC_LOG_INFO("playerbots", "BotLife {}: map {} sealed boss {} ({}, spawn {}) {}: dist {:.0f}, flags 0x{:X}, faction {}, {}", bot->GetName(),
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
    // (456-gao-reach) the time-out is for a walk that makes no progress: closing in by 10 yd, or being set back by 40 yd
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
        describe("reached");
        t.dungeonSealedVisited.insert(best->spawnId);
        t.dungeonSealedTarget = 0;
        // (456-gao) next to a boss summoner the party waits for the whole encounter (adds and the boss come to it), not 15 s
        t.dungeonSealedWait = now + (IsBossSummoner(map->GetId(), best->entry) ? SUMMONER_WAIT : DUNGEON_SEALED_WAIT);
        if (bot->isMoving())
            bot->StopMoving();
        return true;
    }
    if (t.dungeonSealedActive > DUNGEON_SEALED_TIMEOUT)
    {
        describe("not reached in time");
        if (t.doorBlockedSince)
            TC_LOG_INFO("playerbots", "BotLife {}: map {} sealed boss {} given up while the route was blocked by a door: waiting {} s, leader at {:.0f} {:.0f} {:.0f}, {:.0f} yd from the boss",
                bot->GetName(), map->GetId(), best->entry, (now - t.doorBlockedSince) / 1000, bot->GetPositionX(), bot->GetPositionY(),
                bot->GetPositionZ(), bestDist);
        t.dungeonSealedVisited.insert(best->spawnId);
        t.dungeonSealedTarget = 0;
        return true;
    }
    // (yanzhu-keg) Stormstout Brewery: Hoptallus sits on a platform behind his keg (z 165, x -741..-717, y 1237..1263) that the navmesh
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
            TC_LOG_INFO("playerbots", "BotLife {}: map 961 sets the party down on the floor of the Hoptallus room: the platform at {:.0f} {:.0f} {:.0f} has no path to {} ({})",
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
        if (LeaderRouteBlocked(bot, t, tx, ty, tz, now))   // (door-held)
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
void BotLifeMgr::LogRunEnd(BotLifeDungeon const& d, BotLifeParty const& party, Player* leader, char const* result)
{
    if (!leader || !leader->IsInWorld() || !strcmp(result, "cleared"))
        return;
    std::ostringstream line;
    if (PlayerbotAI* leaderAI = GET_PLAYERBOT_AI(leader))
    {
        BotLifeInfo const& t = leaderAI->life;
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
    TC_LOG_INFO("playerbots", "BotLife: run end {} ({}), {} wipes, leader {} at {:.0f} {:.0f} {:.0f}{}", d.name, result, party.wipes, leader->GetName(),
        leader->GetPositionX(), leader->GetPositionY(), leader->GetPositionZ(), line.str());
}

// ---------------------------------------------------------------------------------------------
// dungeon events that start by talking to an NPC (bots never did). A friendly creature with a C++
// script and a gossip menu (no vendor / trainer / travel roles) within 100 yards: walk there, open the gossip like a
// player, take the first option, then stay with that NPC for the event. At most two per run.
namespace
{
    // 328c-1-key: key of an event NPC in gossipUsed / gossipEmpty: its spawn id, or for a summoned one (Majordomo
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
            // 328c-2-range: a summoned event NPC has no spawn and is in no list (Majordomo stands 150-210 yd from the
            // last boss at the Ragnaros room): within 400 yards it counts, a spawned one within 100 as before
            uint32 const key = EventNpcKey(c);
            return c->IsAlive() && !c->IsInCombat() && c->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_GOSSIP) && !c->HasFlag(UNIT_FIELD_NPC_FLAGS, roles)
                && c->GetScriptId() && !bot->IsHostileTo(c) && !t.gossipUsed.count(key) && bot->IsWithinDistInMap(c, c->GetSpawnId() ? 100.0f : 400.0f)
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
bool BotLifeMgr::GossipApproachTimedOut(Player* bot, BotLifeInfo& t, uint32 key, std::string const& name, uint32 now, uint32 limitMs)   // 328c-3-limit: 
{
    if (t.gossipApproachKey != key)
    {
        t.gossipApproachKey = key;
        t.gossipApproachSince = now;
        t.gossipApproachTick = now;
        return false;
    }
    // uldaman-altar 3: the walk was interrupted for more than 10 s (combat, another target): the limit starts
    // again - the bot that came back to the Altar of Archaedas minutes later gave it up 8 yards from it
    if (now - t.gossipApproachTick > 10000)
        t.gossipApproachSince = now;
    t.gossipApproachTick = now;
    if (now - t.gossipApproachSince < limitMs)   // 328c-3-wait: 
        return false;
    TC_LOG_INFO("playerbots", "BotLife {}: map {} gives up walking to event {} at {:.0f} {:.0f} {:.0f}", bot->GetName(), bot->GetMapId(), name,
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

bool BotLifeMgr::TryEventGossip(PlayerbotAI* botAI, BotLifeInfo& t, uint32 now)
{
    Player* bot = botAI->GetBot();
    if (now < t.nextGossipTry)
        return false;
    // (door-objects-unlimited) five event NPCs / buttons per run; the door objects (sixteen staff fragments in End Time) apart
    bool const clicksDone = t.gossipUsed.size() >= 5;
    uint32 const usedForGood = 0xFFFFFFFFu;

    std::list<Creature*> npcs;
    EventNpcCheck check{ bot, t };
    Trinity::CreatureListSearcher<EventNpcCheck> searcher(bot, npcs, check);
    CellCoord pair(Trinity::ComputeCellCoord(bot->GetPositionX(), bot->GetPositionY()));
    Cell cell(pair);
    cell.SetNoCreate();
    TypeContainerVisitor<Trinity::CreatureListSearcher<EventNpcCheck>, GridTypeMapContainer> visitor(searcher);
    cell.Visit(pair, visitor, *bot->GetMap(), *bot, 400.0f);   // 328c-2-visit: the check keeps spawned ones to 100 yd
    Creature* npc = nullptr;
    for (Creature* c : npcs)
        if (!clicksDone && (!npc || bot->GetExactDist(c) < bot->GetExactDist(npc)))
            npc = c;
    if (!npc)
    {
        // no NPC: a scripted lever / button / goober nearby (Broggok's cells, Sunken Temple statues, ...)
        {
            GameObject* best = nullptr;
            std::list<GameObject*> gos;
            // (bot-door-objects) a clickable scripted object of the door type (Signal Flame, Gate of the Setting Sun; Iron Gate,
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
                    return false;                       // (door-objects-unlimited) used
                return empty == t.gossipEmpty.end() || empty->second != t.dungeonBosses;
            };
            auto goCheck = [&](GameObject* go)
            {
                if (!go->isSpawned() || t.gossipUsed.count(uint32(go->GetDBTableGUIDLow()) | 0x80000000u))
                    return false;
                if (clickableDoor(go))
                    return bot->IsWithinDistInMap(go, 150.0f);
                // the kegs: three of them, not one of the five (as the door objects)
                if (go->GetEntry() == GO_THUNDERBREW_KEG)
                    return go->GetGoType() == GAMEOBJECT_TYPE_GOOBER && go->GetGoState() == GO_STATE_READY
                        && !t.gossipEmpty.count(uint32(go->GetDBTableGUIDLow()) | 0x80000000u)
                        && bot->IsWithinDistInMap(go, 60.0f) && std::fabs(bot->GetPositionZ() - go->GetPositionZ()) < 12.0f;
                if (clicksDone)
                    return false;   // (door-objects-unlimited)
                // (event-objects) an altar (summoning ritual) with a script too: Altar of the Keepers / of Archaedas in Uldaman
                // uldaman-altar 1: on the bot's own floor only (as GossipReached): the Altar of Archaedas lies 25 yards
                // straight under the Altar of The Keepers, the walk there is the rest of the dungeon, not a MovePoint
                return (go->GetGoType() == GAMEOBJECT_TYPE_BUTTON || go->GetGoType() == GAMEOBJECT_TYPE_GOOBER
                        || go->GetGoType() == GAMEOBJECT_TYPE_SUMMONING_RITUAL)
                    && go->GetGoState() == GO_STATE_READY && go->GetScriptId()
                    && bot->IsWithinDistInMap(go, 60.0f)
                    && std::fabs(bot->GetPositionZ() - go->GetPositionZ()) < 12.0f;
            };
            Trinity::GameObjectListSearcher<decltype(goCheck)> goSearcher(bot, gos, goCheck);
            TypeContainerVisitor<Trinity::GameObjectListSearcher<decltype(goCheck)>, GridTypeMapContainer> goVisitor(goSearcher);
            cell.Visit(pair, goVisitor, *bot->GetMap(), *bot, doorsToo ? 150.0f : 60.0f);   // (bot-door-objects)
            for (GameObject* go : gos)
                if (!best || bot->GetExactDist(go) < bot->GetExactDist(best))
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
                // (bot-door-objects) a door object that does not change on the click is not used up: it waits for the next boss
                bool const door = best->GetGoType() == GAMEOBJECT_TYPE_DOOR;
                bool const keg = best->GetEntry() == GO_THUNDERBREW_KEG;
                GOState const stateBefore = best->GetGoState();
                uint32 const flagsBefore = best->GetUInt32Value(GAMEOBJECT_FIELD_FLAGS);
                if (keg)
                    t.gossipEmpty[key] = usedForGood;
                else if (!door)
                    t.gossipUsed.insert(uint32(best->GetDBTableGUIDLow()) | 0x80000000u);
                best->Use(bot);
                if (door)
                {
                    if (best->GetGoState() == stateBefore && best->GetUInt32Value(GAMEOBJECT_FIELD_FLAGS) == flagsBefore)
                    {
                        t.gossipEmpty[key] = t.dungeonBosses;
                        TC_LOG_INFO("playerbots", "BotLife {}: door object {} ({}) in map {} did not change, again after the next boss",
                            bot->GetName(), best->GetName(), best->GetEntry(), bot->GetMapId());
                        t.nextGossipTry = now + 5000;
                        return true;
                    }
                    t.gossipEmpty[key] = usedForGood;   // (door-objects-unlimited) not one of the five
                }
                Count(BLC_EVENT_GOSSIP);
                TC_LOG_INFO("playerbots", "BotLife {}: used event object {} ({}) in map {}", bot->GetName(), best->GetName(), best->GetEntry(),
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
                if (t.gossipUsed.count(s.spawnId) || t.eventFarVisited.count(s.spawnId)
                    || OutsideWing(t.dungeonWingArea, t.dungeonWingList, s.spawnId, s.area))   // (wing-area)
                    continue;
                float const d = bot->GetExactDist(s.x, s.y, s.z);
                if (d <= 100.0f)
                {
                    t.eventFarVisited.insert(s.spawnId);   // reached: the search above takes it when it talks
                    continue;
                }
                if (!farNpc || d < bestFar)
                {
                    farNpc = &s;
                    bestFar = d;
                }
            }
            if (farNpc)
            {
                uint32 const key = farNpc->spawnId | 0x40000000u;
                if (t.gossipApproachKey != key)
                {
                    t.gossipApproachKey = key;
                    t.gossipApproachSince = now;
                    TC_LOG_INFO("playerbots", "BotLife {}: map {} walks to event NPC {} ({:.0f} yd away)", bot->GetName(), bot->GetMapId(),
                        farNpc->entry, bestFar);
                }
                else if (now - t.gossipApproachSince > 150000)
                {
                    TC_LOG_INFO("playerbots", "BotLife {}: map {} gives up walking to event NPC {}", bot->GetName(), bot->GetMapId(), farNpc->entry);
                    t.gossipUsed.insert(farNpc->spawnId);
                    t.gossipApproachKey = 0;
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
        // (event-objects) a scripted lever, altar or door object farther away in this instance (Uldaman: Keystone, the altars; Blackrock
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
                if (!(o.spawnMask & diffBit) || t.gossipUsed.count(key) || (clicksDone && o.type != GAMEOBJECT_TYPE_DOOR)
                    || (used != t.gossipEmpty.end() && (used->second == usedForGood || used->second == t.dungeonBosses))
                    || (seen != t.gossipEmpty.end() && seen->second == t.dungeonBosses)
                    || OutsideWing(t.dungeonWingArea, t.dungeonWingList, key, o.area))
                    continue;
                // a door that its encounter keeps shut cannot be opened by clicking it: the instance script opens it once the bosses
                // behind it are done (Temple of the Jade Serpent: the door of Liu Flameheart until both wing bosses are dead)
                if (o.type == GAMEOBJECT_TYPE_DOOR && bot->GetInstanceScript() && bot->GetInstanceScript()->IsHeldEncounterDoor(o.entry))
                    continue;
                float const d = bot->GetExactDist(o.x, o.y, o.z);
                if (d <= 50.0f)
                {
                    // uldaman-altar 2: reached on this floor only; on another floor it is no walk target either
                    if (std::fabs(bot->GetPositionZ() - o.z) < 12.0f)
                    {
                        t.gossipEmpty[farKey] = t.dungeonBosses;   // reached: the search nearby uses it if it can; again after the next boss
                        continue;
                    }
                    // uldaman-altar 3: on another floor it stays a walk target, else the bot flips between two targets
                }
                if (!farGo || d < bestFar)
                {
                    farGo = &o;
                    bestFar = d;
                }
            }
            if (farGo)
            {
                uint32 const key = farGo->guid | 0xC0000000u;
                if (t.gossipApproachKey != key)
                {
                    t.gossipApproachKey = key;
                    t.gossipApproachSince = now;
                    TC_LOG_INFO("playerbots", "BotLife {}: map {} walks to event object {} ({:.0f} yd away)", bot->GetName(), bot->GetMapId(),
                        farGo->entry, bestFar);
                }
                else if (now - t.gossipApproachSince > 150000)
                {
                    TC_LOG_INFO("playerbots", "BotLife {}: map {} gives up walking to event object {}", bot->GetName(), bot->GetMapId(), farGo->entry);
                    t.gossipEmpty[key] = t.dungeonBosses;   // again after the next boss
                    t.gossipApproachKey = 0;
                    return true;
                }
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
        // 328c-3-walk: a summoned one can be 400 yards away - five times the usual 30 seconds for the walk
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
    uint32 const npcKey = EventNpcKey(npc);   // 328c-4-chain: 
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
        return true;   // nothing to choose (the fanglords may still be alive): try another NPC later
    }
    // 328c-4-chain: as the gossip handler does it for a player (MiscHandler.cpp): the CreatureScript, then the AI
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
    t.escortUntil = now + 25 * MINUTE * IN_MILLISECONDS;
    Count(BLC_EVENT_GOSSIP);
    TC_LOG_INFO("playerbots", "BotLife {}: started the event of {} ({}) in map {}", bot->GetName(), npc->GetName(), npc->GetEntry(),
        bot->GetMapId());
    return true;
}
