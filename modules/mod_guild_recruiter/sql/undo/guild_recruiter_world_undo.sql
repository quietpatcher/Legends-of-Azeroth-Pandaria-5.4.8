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

-- World database. Removes everything guild_recruiter_world.sql added. Run it with the world server off.
-- It does not bring back what stood under these ids before you loaded that file: for that you need your backup.
DELETE FROM `creature` WHERE id IN (990014,990015);
DELETE FROM `creature_queststarter` WHERE id IN (990014,990015);
DELETE FROM `creature_questender` WHERE id IN (990014,990015);
DELETE FROM `creature_template_model` WHERE CreatureID IN (990014,990015);
DELETE FROM `creature_template` WHERE entry IN (990014,990015);
DELETE FROM `conditions` WHERE SourceTypeOrReferenceId=19 AND SourceEntry IN (99104,99105);
DELETE FROM `quest_offer_reward` WHERE ID IN (99104,99105);
DELETE FROM `quest_template_addon` WHERE ID IN (99104,99105);
DELETE FROM `quest_template` WHERE ID IN (99104,99105);
DELETE FROM `npc_text` WHERE ID BETWEEN 9900101 AND 9900117;
DELETE FROM `broadcast_text` WHERE ID BETWEEN 2000990101 AND 2000990117;
