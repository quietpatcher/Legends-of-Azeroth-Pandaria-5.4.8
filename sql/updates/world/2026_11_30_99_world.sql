-- Dominance Offensive (Krasarang Wilds): Sezik Steampot (67536) is the end NPC of the Horde dailies 32197 Mystery Meatloaf
-- and 32199 Krasarang Steampot (both start at Duke 67562) but has no spawn, no quest-giver flag and no questender row (to-do 449).
-- Change: spawn guid 5310601 at -1925.07 1726.51 1.76147 (map 870), npcflag |= 2, questender 32197 and 32199.
-- Source: Wowhead MoP Classic npc 67536: map pin 26,58 in Krasarang Wilds (WorldMapArea 6134); quests 32197 and 32199
--         "Start: Duke, End: Sezik Steampot", Horde; Wowhead pin for Duke 67562 is 13.6,55.8 (world spawn 580406 gives 13.8,55.8).
--         Position check: WorldMapArea.dbc (build 18414, row 6134) bounds Y 2948..-1740, X -110..-3235 turn
--         (-1925.07, 1726.51) into 26.06, 58.08 = the Wowhead pin. Wowpedia "Krasarang Steampot": Duke -> Sezik Steampot.
--         Orientation 5.0162 from the retail-sniff creature table (ref_sf guid 8183093), not on Wowhead.
-- Note: Wowhead MoP Classic is 5.5.x data (indication); 5.4.8 start/end NPCs of these quests are the same on Wowpedia.
--       Phase mask 5 (1+4) is a technical choice: Duke and the hub NPCs are mask 4, the player sees phase 4 with aura 59074.
-- Rollback (also as rollback_2026_11_30_99_world.sql; values before this update: no spawn, npcflag 0, no questender rows):
--   DELETE FROM `creature_questender` WHERE `id` = 67536 AND `quest` IN (32197, 32199);
--   DELETE FROM `creature` WHERE `guid` = 5310601;
--   UPDATE `creature_template` SET `npcflag` = `npcflag` & ~2 WHERE `entry` = 67536;

UPDATE `creature_template` SET `npcflag` = `npcflag` | 2 WHERE `entry` = 67536;

DELETE FROM `creature` WHERE `guid` = 5310601;
INSERT INTO `creature` (`guid`, `id`, `map`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `MovementType`) VALUES
(5310601, 67536, 870, 1, 5, 0, 0, -1925.07, 1726.51, 1.76147, 5.0162, 120, 0, 0);

DELETE FROM `creature_questender` WHERE `id` = 67536 AND `quest` IN (32197, 32199);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES (67536, 32197), (67536, 32199);
