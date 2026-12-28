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
 * BotLife: the numbers of this game version (5.4.8) that the decisions of BotLife ask for, see BotLifeCompat.h.
 */

#include "BotLifeCompat.h"
#include "DatabaseEnv.h"
#include "InstanceScript.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

// the same conditions as in Player::TeleportTo
bool BotLifeLockedInStartZone(Player* bot)
{
    auto const done = [bot](uint32 quest) { return bot->IsQuestRewarded(quest) || bot->GetQuestStatus(quest) == QUEST_STATUS_COMPLETE; };
    if (bot->GetClass() == CLASS_DEATH_KNIGHT)
        return bot->GetMapId() == 609 && bot->GetLevel() < 80 && !bot->HasSpell(50977);
    if (bot->GetLevel() >= 30)
        return false;
    switch (bot->GetMapId())
    {
        case 648: return bot->GetRace() == RACE_GOBLIN && !done(25266);
        case 654: return bot->GetRace() == RACE_WORGEN && !bot->IsQuestRewarded(26706);
        case 860: return !done(31450);
        default:  return false;
    }
}

namespace
{
    constexpr uint32 MAP_BLACKFATHOM_DEEPS = 48;
    constexpr uint32 MAP_DIRE_MAUL = 429;
    constexpr uint32 MAP_GATE_OF_THE_SETTING_SUN = 962;
    constexpr uint32 ENCOUNTER_RIMOK = 2;   // DATA_RIMOK (gate_of_the_setting_sun.h)
    constexpr uint32 NPC_COMMANDER_RIMOK = 56636;
}

// Gate of the Setting Sun: the Krik'thik Bombardiers over the ramp between the Signal Flame and Commander Ri'mok bomb it without end and
// are not in combat with anybody. The bombs (5 yards) fall from x 1267 to 1333, y 2289 to 2317. The ground far below is not shelled.
bool BotLifeShelledGround(uint32 mapId, float x, float y, float z)
{
    return mapId == MAP_GATE_OF_THE_SETTING_SUN && x > 1262.0f && x < 1339.0f && y > 2280.0f && y < 2325.0f && z > 375.0f && z < 405.0f;
}

// Back to the Signal Flame. Commander Ri'mok walks about x 1264, y 2304, right at the lower end of the ramp: only once he is dead does
// a party past x 1300 go on to the west instead, past the last bomb.
bool BotLifeShelter(Player* who, float& x, float& y, float& z)
{
    if (who->GetMapId() != MAP_GATE_OF_THE_SETTING_SUN)
        return false;
    InstanceScript* instance = who->GetInstanceScript();
    if (who->GetPositionX() < 1300.0f && instance && instance->GetBossState(ENCOUNTER_RIMOK) == DONE)
    {
        x = 1251.0f;
        y = 2302.0f;
        z = 381.5f;
        return true;
    }
    x = 1370.0f;
    y = 2283.6f;
    z = 402.328f;
    return true;
}

// Commander Ri'mok, seen from the ramp: 15 yards towards the party is under the bombs. West of him no bomb falls.
bool BotLifeBossSetDown(uint32 entry, float& x, float& y, float& z)
{
    if (entry != NPC_COMMANDER_RIMOK)
        return false;
    x = 1251.0f;
    y = 2305.0f;
    z = 381.7f;
    return true;
}

// Gate of the Setting Sun: a player rides the lift, slides down the ropes and is thrown by the cannons
bool BotLifeBossesByHop(uint32 mapId)
{
    return mapId == MAP_GATE_OF_THE_SETTING_SUN;
}

// Per boss: twice, more often where most bosses can need it. Blackfathom Deeps: the pools and the moat round Twilight Lord Kelris, two hops were used
// up before him. Dire Maul, Warpwood Quarter: Zevrim Thornhoof and Alzzin the Wildshaper took both in most runs, one is left for the others.
uint32 BotLifeBossHopLimit(uint32 mapId)
{
    switch (mapId)
    {
        case MAP_BLACKFATHOM_DEEPS:
        case MAP_GATE_OF_THE_SETTING_SUN: return 5;
        case MAP_DIRE_MAUL:               return 3;
        default:                          return 2;
    }
}

// Blackfathom Deeps: three of seven runs ran out of time with four or five of six bosses down, also with 15 kills here.
// Dire Maul, Warpwood Quarter: the way to the first boss takes eight minutes, two of nine runs were cut off next to him.
uint32 BotLifeBossFirstKills(uint32 mapId)
{
    switch (mapId)
    {
        case MAP_BLACKFATHOM_DEEPS: return 5;
        case MAP_DIRE_MAUL:         return 15;
        default:                    return 0;
    }
}

// Blackfathom Deeps: the four Fires of Aku'mai after Twilight Lord Kelris; leads walked 400 yards back to far trash and ran out of time.
std::vector<BotLifeBossObjects> const& BotLifeBossObjectList()
{
    static std::vector<BotLifeBossObjects> const list =
    {
        { MAP_BLACKFATHOM_DEEPS, 4832, 21118, 21121 },
    };
    return list;
}

bool BotLifeOrderWaits(PlayerbotAI* botAI)
{
    return botAI && botAI->HasWaitingChatCommand();
}

bool BotLifeWhisperWaits(PlayerbotAI* botAI)
{
    return botAI && botAI->HasWaitingChatCommand(true);
}

bool BotLifeHasPowerFor(Player* bot, uint32 spellId)
{
    SpellInfo const* spell = sSpellMgr->GetSpellInfo(spellId);
    return spell && int32(bot->GetPower(POWER_MANA)) >= spell->CalcPowerCost(bot, spell->GetSchoolMask());
}

void BotLifeExecute(char const* sql)
{
    auto trans = PlayerbotsDatabase.BeginTransaction();
    trans->Append(sql);
    PlayerbotsDatabase.CommitTransaction(trans);
}
