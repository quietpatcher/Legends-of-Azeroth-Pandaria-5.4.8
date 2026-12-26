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

-- Characters database: the bug reports, the answers, and the bug list the realm keeps itself.
-- Rerunnable; existing rows stay. Apply it before the first start with modules/mod_botlife_report.

CREATE TABLE IF NOT EXISTS `todo_issues` (
  `id` int unsigned NOT NULL,
  `pct` tinyint unsigned NOT NULL DEFAULT '0',
  `quest` int unsigned NOT NULL DEFAULT '0',
  `map` int NOT NULL DEFAULT '-1',
  `x` float NOT NULL DEFAULT '0',
  `y` float NOT NULL DEFAULT '0',
  `z` float NOT NULL DEFAULT '0',
  `author` varchar(32) NOT NULL DEFAULT '',
  `area` varchar(48) NOT NULL DEFAULT '',
  `title` varchar(160) NOT NULL DEFAULT '',
  `status` varchar(220) NOT NULL DEFAULT '',
  `account` int unsigned NOT NULL DEFAULT '0',
  `ask_account` int unsigned NOT NULL DEFAULT '0',
  `question` varchar(220) NOT NULL DEFAULT '',
  PRIMARY KEY (`id`),
  KEY `idx_account` (`account`),
  KEY `idx_ask_account` (`ask_account`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS `todo_notes` (
  `id` int unsigned NOT NULL,
  `issue` int unsigned NOT NULL,
  `author` varchar(32) NOT NULL DEFAULT '',
  `text` varchar(220) NOT NULL DEFAULT '',
  PRIMARY KEY (`id`),
  KEY `idx_issue` (`issue`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS `todo_replies` (
  `id` int unsigned NOT NULL AUTO_INCREMENT,
  `issue` int unsigned NOT NULL,
  `account` int unsigned NOT NULL DEFAULT '0',
  `name` varchar(16) NOT NULL DEFAULT '',
  `text` varchar(1000) NOT NULL DEFAULT '',
  `created` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `processed` tinyint unsigned NOT NULL DEFAULT '0',
  PRIMARY KEY (`id`),
  KEY `idx_processed` (`processed`),
  KEY `idx_account_created` (`account`,`created`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS `todo_reports` (
  `id` int unsigned NOT NULL AUTO_INCREMENT,
  `account` int unsigned NOT NULL DEFAULT '0',
  `name` varchar(16) NOT NULL DEFAULT '',
  `map` int NOT NULL DEFAULT '-1',
  `x` float NOT NULL DEFAULT '0',
  `y` float NOT NULL DEFAULT '0',
  `z` float NOT NULL DEFAULT '0',
  `zone` int unsigned NOT NULL DEFAULT '0',
  `area` int unsigned NOT NULL DEFAULT '0',
  `target_entry` int unsigned NOT NULL DEFAULT '0',
  `target_spawn` int unsigned NOT NULL DEFAULT '0',
  `target_name` varchar(64) NOT NULL DEFAULT '',
  `quest` int unsigned NOT NULL DEFAULT '0',
  `category` varchar(20) NOT NULL DEFAULT '',
  `text` varchar(1000) NOT NULL DEFAULT '',
  `phase` varchar(255) NOT NULL DEFAULT '',
  `created` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `processed` tinyint unsigned NOT NULL DEFAULT '0',
  `todo_id` int unsigned NOT NULL DEFAULT '0',
  PRIMARY KEY (`id`),
  KEY `idx_processed` (`processed`),
  KEY `idx_account_created` (`account`,`created`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
