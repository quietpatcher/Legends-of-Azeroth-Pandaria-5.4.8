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

-- World database: area triggers that give the explore credit of a quest. Rerunnable.

CREATE TABLE IF NOT EXISTS `botlife_quest_triggers` (
  `quest` int unsigned NOT NULL,
  `areatrigger` int unsigned NOT NULL,
  `comment` varchar(160) NOT NULL DEFAULT '',
  PRIMARY KEY (`quest`,`areatrigger`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT IGNORE INTO `botlife_quest_triggers` VALUES (29423,7835,'The Passion of Shen-zin Su: temple entrance (AreaTrigger_at_temple_entrance gives credit 61128)'),(29547,7045,'The King\'s Command: Stormwind Keep trigger (SAI casts 130805 = intro movie + credit 55567)');
