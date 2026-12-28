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
 * BotLife on a core with printf-style logging: the BotLife sources write their log and SQL texts as fmt format strings.
 * These shims format with fmt and hand the finished text to the core, so the sources stay the same on both cores.
 */

#ifndef _BOTLIFE_COMPAT_H
#define _BOTLIFE_COMPAT_H

#include <fmt/format.h>
#include <vector>

#include "Define.h"
#include "Log.h"

#define BL_LOG_INFO(filter__, ...)  TC_LOG_INFO(filter__, "%s", fmt::format(__VA_ARGS__).c_str())
#define BL_LOG_WARN(filter__, ...)  TC_LOG_WARN(filter__, "%s", fmt::format(__VA_ARGS__).c_str())
#define BL_LOG_ERROR(filter__, ...) TC_LOG_ERROR(filter__, "%s", fmt::format(__VA_ARGS__).c_str())
#define BL_LOG_DEBUG(filter__, ...) TC_LOG_DEBUG(filter__, "%s", fmt::format(__VA_ARGS__).c_str())

// a finished SQL text for Query() / Execute()
#define BL_SQL(...) fmt::format(__VA_ARGS__).c_str()

// A write to the playerbots database that is not waited for. The core repeats a transaction after a deadlock, but drops a single
// statement, so it goes as a transaction of one.
void BotLifeExecute(char const* sql);

class Player;
class PlayerbotAI;

// what differs per game version, so that the decisions of BotLife need no quest or map numbers for it (BotLifeGameData.cpp)

// still in the starting zone of its race or class, which the core does not let it leave before the last quest is done
bool BotLifeLockedInStartZone(Player* bot);

// Dungeon ground that is shelled for as long as the run lasts, whether anybody fights there or not: no place to rest, to wait or to get up
bool BotLifeShelledGround(uint32 mapId, float x, float y, float z);
// the place next to that ground where a party gathers instead; false: none known
bool BotLifeShelter(Player* who, float& x, float& y, float& z);

// a dungeon in which no boss after the first can be reached on foot: the bosses come before the trash, and the party is set down at them
bool BotLifeBossesByHop(uint32 mapId);

// where the party is set down at a boss when the place 15 yards from him on the way to the party is shelled ground; false: none known
bool BotLifeBossSetDown(uint32 entry, float& x, float& y, float& z);

// how often the party may be set down at a boss it has no path to; the count starts again with every boss that dies
uint32 BotLifeBossHopLimit(uint32 mapId);

// trash kills since the last boss after which the bosses go first; 0: no number of its own
uint32 BotLifeBossFirstKills(uint32 mapId);

// event objects that open the way to the next boss once the boss is down: they come before the trash elsewhere
struct BotLifeBossObjects { uint32 mapId; uint32 bossEntry; uint32 firstObject, lastObject; };
std::vector<BotLifeBossObjects> const& BotLifeBossObjectList();

// an order of the player waits for the engine of this bot; false: the playerbots module of this game version cannot tell
bool BotLifeOrderWaits(PlayerbotAI* botAI);
// the same for a whispered order only: what is said in a channel reaches every bot
bool BotLifeWhisperWaits(PlayerbotAI* botAI);

// the bot has the mana (or other power) the spell costs
bool BotLifeHasPowerFor(Player* bot, uint32 spellId);

#endif
