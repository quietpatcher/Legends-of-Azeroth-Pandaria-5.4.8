-- This file is part of the guild recruiters, a module for the Legends of Azeroth Pandaria Project.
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

-- Characters database.
-- Which guilds the guild recruiters offer. Can be run again: existing rows stay. ".reload config" makes the server read the
-- tables again. No guild is on offer until you add it, see the example below.

-- The kinds of guild. A kind is an answer in the talk only when it is enabled here and an open guild of the player's
-- faction has it. Enable a kind only when the guilds really do it.
CREATE TABLE IF NOT EXISTS `guild_recruiter_kind` (
  `kind` varchar(16) NOT NULL COMMENT 'casual, dungeons, pve (all-round), pvp or raiding',
  `enabled` tinyint unsigned NOT NULL DEFAULT '0',
  PRIMARY KEY (`kind`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT IGNORE INTO `guild_recruiter_kind` (`kind`, `enabled`) VALUES
('casual', 1),
('dungeons', 0),
('pve', 0),
('pvp', 0),
('raiding', 0);

-- The guilds, by id. To take a guild off the list, set open = 0 or delete its row. createdate is guild.createdate: the id of
-- a disbanded guild can be given to a new one, and a row whose createdate is not that of the guild is ignored.
CREATE TABLE IF NOT EXISTS `guild_recruiter_guild` (
  `guildid` int unsigned NOT NULL,
  `createdate` int unsigned NOT NULL DEFAULT '0',
  `kind` varchar(16) NOT NULL,
  `description` varchar(160) NOT NULL DEFAULT '' COMMENT 'one sentence about what the guild does',
  `minlevel` tinyint unsigned NOT NULL DEFAULT '1',
  `open` tinyint unsigned NOT NULL DEFAULT '0',
  PRIMARY KEY (`guildid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Example. Put in the name of your guild and one sentence about it:
-- INSERT INTO `guild_recruiter_guild` (`guildid`, `createdate`, `kind`, `description`, `minlevel`, `open`)
-- SELECT `guildid`, `createdate`, 'casual', 'We explore old zones together on Sundays.', 1, 1 FROM `guild` WHERE `name` = 'Example Guild';

-- Who joined a guild through a recruiter and when (unix time). A character can do that once in 24 hours and all characters
-- of an account together twice, because the daily limits of the guild bank start again for every new member. When the
-- character is deleted only guid becomes 0; the row counts for the account until it is old, and then the server removes it.
CREATE TABLE IF NOT EXISTS `guild_recruiter_join` (
  `id` int unsigned NOT NULL AUTO_INCREMENT,
  `guid` int unsigned NOT NULL COMMENT '0 = the character is gone',
  `account` int unsigned NOT NULL,
  `jointime` int unsigned NOT NULL,
  PRIMARY KEY (`id`),
  KEY `guid` (`guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
