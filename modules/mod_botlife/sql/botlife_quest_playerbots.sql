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

-- Playerbots database: what the quest engine cannot read from the world database, and its own records. Rerunnable.

CREATE TABLE IF NOT EXISTS `botlife_quest_hint` (
  `quest` int unsigned NOT NULL,
  `creature` int unsigned NOT NULL,
  `visit` float NOT NULL DEFAULT '10',
  `comment` varchar(160) NOT NULL DEFAULT '',
  `follow` tinyint unsigned NOT NULL DEFAULT '0',
  PRIMARY KEY (`quest`,`creature`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT IGNORE INTO `botlife_quest_hint` VALUES (648,7784,8,'escort OOX-17/TN (C++ npc_OOX17)',1),(836,7806,8,'escort OOX-09/HL (C++ npc_00x09hl)',1),(863,3439,8,'escort Wizzlecrank Shredder (C++ npc_wizzlecrank_shredder)',1),(6482,12818,8,'escort Ruul Snowhoof (C++ npc_ruul_snowhoof)',1),(6544,12858,8,'escort Torek (C++ npc_torek)',1),(9212,16295,8,'escort Ranger Lilatha (C++ npc_ranger_lilatha)',1),(10887,22377,8,'escort Akuno (C++ npc_akuno)',1),(11241,23784,8,'escort Apothecary Hanes (C++ npc_apothecary_hanes)',1),(11570,25208,8,'escort Lurgglbr (C++ npc_lurgglbr)',1),(11673,25589,8,'escort Bonker Togglevolt (C++ npc_bonker_togglevolt)',1),(12027,26588,8,'escort Emily (C++ npc_emily)',1),(12570,28217,8,'escort Injured Rainspeaker Oracle (C++)',1),(12688,28787,8,'escort Engineer Helice (C++ npc_engineer_helice)',1),(12832,29434,8,'escort Injured Goblin Miner (C++ npc_injured_goblin)',1),(26290,42662,10,'Secrets of the Tower: the queue trigger at the Shadowy Figure starts the talk (LoS 10 yd), credit to players within 15 yd',0);
CREATE TABLE IF NOT EXISTS `botlife_credit_hint` (
  `credit` int unsigned NOT NULL,
  `creature` int unsigned NOT NULL,
  `spell` int unsigned NOT NULL,
  `visit` float NOT NULL DEFAULT '0',
  `comment` varchar(160) NOT NULL DEFAULT '',
  PRIMARY KEY (`credit`,`creature`,`spell`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT IGNORE INTO `botlife_credit_hint` VALUES (16483,16483,28880,0,'Rescue the Survivors! - Gift of the Naaru (warrior)'),(16483,16483,59542,0,'Rescue the Survivors! - Gift of the Naaru (paladin)'),(16483,16483,59543,0,'Rescue the Survivors! - Gift of the Naaru (hunter)'),(16483,16483,59544,0,'Rescue the Survivors! - Gift of the Naaru (priest)'),(16483,16483,59545,0,'Rescue the Survivors! - Gift of the Naaru (death knight)'),(16483,16483,59547,0,'Rescue the Survivors! - Gift of the Naaru (shaman)'),(16483,16483,59548,0,'Rescue the Survivors! - Gift of the Naaru (mage)'),(16483,16483,121093,0,'Rescue the Survivors! - Gift of the Naaru (monk)'),(23616,23616,42222,0,'Kyle s Gone Missing: npc_kyle_frenzied gives the credit when Tender Strider Meat (33009, from plainstriders) hits Kyle'),(37114,48526,0,5,'Necessary Roughness - the sharks line up once the bot rides the Buccaneer'),(37203,48526,0,5,'Fourth and Goal - the parked Bilgewater Buccaneer: its click seats the bot for the kick'),(39098,39097,0,15,'A Daughter\'s Embrace - the scene plays when the player and Lilian Voss come to High Priest Benedictus Voss'),(45617,45525,0,20,'Rise, Godfrey - the scene plays at the Sylvanas the quest was taken from; stand by for the credit'),(48271,48526,0,5,'Necessary Roughness - the parked Bilgewater Buccaneer: its click seats the bot'),(59591,53566,0,0,'Lesson of the Burning Scroll: spell click on Master Shang Xi gives the flame and its credit');
CREATE TABLE IF NOT EXISTS `botlife_spell_hint` (
  `spell` int unsigned NOT NULL,
  `casts` int unsigned NOT NULL,
  `comment` varchar(160) NOT NULL DEFAULT '',
  PRIMARY KEY (`spell`,`casts`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT IGNORE INTO `botlife_spell_hint` VALUES (51769,51771,'Emblazon Runeblade (quest 12619): spell_quest.cpp casts the create-item spell when the aura ends');

CREATE TABLE IF NOT EXISTS `botlife_quest_record` (
  `quest` int unsigned NOT NULL,
  `fails` int unsigned NOT NULL DEFAULT '0',
  `wins` int unsigned NOT NULL DEFAULT '0',
  `ts` int unsigned NOT NULL DEFAULT '0',
  PRIMARY KEY (`quest`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
CREATE TABLE IF NOT EXISTS `botlife_quest_fail` (
  `quest` int unsigned NOT NULL,
  `reason` varchar(40) NOT NULL,
  `n` int unsigned NOT NULL DEFAULT '0',
  `sample` varchar(120) NOT NULL DEFAULT '',
  `ts` int unsigned NOT NULL DEFAULT '0',
  PRIMARY KEY (`quest`,`reason`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
