-- This file is part of BotLife, a module for the Legends of Azeroth Pandaria Project.
--
-- This program is free software; you can redistribute it and/or modify it
-- under the terms of the GNU General Public License as published by the
-- Free Software Foundation; either version 2 of the License, or (at your
-- option) any later version.
--
-- This program is distributed in the hope that it will be useful, but WITHOUT
-- ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
-- FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
-- more details.
--
-- You should have received a copy of the GNU General Public License along
-- with this program. If not, see <http://www.gnu.org/licenses/>.

-- Playerbots database. Rerunnable.
-- BotLife dungeon groups: the log of the runs and the dungeons that are left alone for a while
CREATE TABLE IF NOT EXISTS `botlife_dungeon_runs` (
  `id` int unsigned NOT NULL AUTO_INCREMENT,
  `ts` int unsigned NOT NULL,
  `dungeon` int unsigned NOT NULL,
  `name` varchar(100) NOT NULL,
  `raid` tinyint NOT NULL,
  `leader_level` tinyint unsigned NOT NULL,
  `result` varchar(16) NOT NULL,
  `kills` int unsigned NOT NULL,
  `bosses` int unsigned NOT NULL,
  `bosses_total` int unsigned NOT NULL,
  `wipes` int unsigned NOT NULL,
  `minutes` int unsigned NOT NULL,
  PRIMARY KEY (`id`),
  KEY `dungeon` (`dungeon`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS `botlife_bad_dungeon` (
  `id` int unsigned NOT NULL,
  `name` varchar(100) NOT NULL DEFAULT '',
  `reason` varchar(32) NOT NULL DEFAULT '',
  `ts` int unsigned NOT NULL DEFAULT '0',
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- runs that ended with bosses still alive, also the ones booked as cleared
CREATE TABLE IF NOT EXISTS `botlife_dungeon_missed` (
  `id` int unsigned NOT NULL AUTO_INCREMENT,
  `ts` int unsigned NOT NULL,
  `dungeon` int unsigned NOT NULL,
  `name` varchar(100) NOT NULL DEFAULT '',
  `leader` varchar(12) NOT NULL DEFAULT '',
  `result` varchar(20) NOT NULL DEFAULT '',
  `bosses` smallint unsigned NOT NULL DEFAULT 0,
  `bosses_total` smallint unsigned NOT NULL DEFAULT 0,
  `alive` varchar(1000) NOT NULL DEFAULT '',
  PRIMARY KEY (`id`),
  KEY `idx_dungeon` (`dungeon`, `ts`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
