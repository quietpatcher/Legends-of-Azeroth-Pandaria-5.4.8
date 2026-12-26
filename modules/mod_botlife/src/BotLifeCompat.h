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

#include "Log.h"

#define BL_LOG_INFO(filter__, ...)  TC_LOG_INFO(filter__, "%s", fmt::format(__VA_ARGS__).c_str())
#define BL_LOG_WARN(filter__, ...)  TC_LOG_WARN(filter__, "%s", fmt::format(__VA_ARGS__).c_str())
#define BL_LOG_ERROR(filter__, ...) TC_LOG_ERROR(filter__, "%s", fmt::format(__VA_ARGS__).c_str())
#define BL_LOG_DEBUG(filter__, ...) TC_LOG_DEBUG(filter__, "%s", fmt::format(__VA_ARGS__).c_str())

// a finished SQL text for Query() / Execute()
#define BL_SQL(...) fmt::format(__VA_ARGS__).c_str()

#endif
