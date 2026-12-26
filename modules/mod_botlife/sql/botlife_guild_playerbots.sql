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
-- The guilds that bots founded. Only these are run as bot guilds, so that nobody gets the bots by taking a free name.
CREATE TABLE IF NOT EXISTS `botlife_guild` (
  `guildid` int unsigned NOT NULL,
  `name` varchar(24) NOT NULL,
  PRIMARY KEY (`guildid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
