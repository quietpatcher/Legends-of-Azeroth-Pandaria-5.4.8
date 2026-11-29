-- Quest givers without a spawn: Ben of the Booming Voice 70398, Stone Cold Trixxy 66466 and Bixy Buzzsaw 67554 get their spawn.
-- What a player sees today: the three NPCs do not exist in the world, so their quests cannot be taken or handed in
-- (70398: 32684 ender, 32685 starter and ender; 66466: 31897 and 31909; 67554: 32236 Bug Off!).
-- 1) 70398 Ben of the Booming Voice, Valley of the Four Winds (map 870).
-- 2) 66466 Stone Cold Trixxy, Winterspring (map 1), pet battle master.
-- 3) 67554 Bixy Buzzsaw, Krasarang Wilds (map 870), Horde. The variants 67553 and 67533 (quests 32237, 32238) have no coordinate source and are not added.
-- Source: Wowhead (mop-classic NPC and quest pages: the NPC starts and ends the quest, zone) and the LegionCore 7.3.5 world database
-- (exact coordinates, standard phase, no phase condition; creature guids 207286, 262527, 372228). Orientation converted to 0..2pi.
-- Rollback: DELETE FROM `creature` WHERE `guid` IN (5320010, 5320011, 5320012);

DELETE FROM `creature` WHERE `guid` IN (5320010, 5320011, 5320012);
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `MovementType`) VALUES
(5320010, 70398, 870, 5805, 5980, 1, 1, 0, 0, -131.745, 366.674, 147.478, 4.7943, 300, 0, 0),
(5320011, 66466, 1, 618, 2247, 1, 1, 0, 0, 6146.71, -5025.78, 789.858, 5.1364, 300, 0, 0),
(5320012, 67554, 870, 6134, 6371, 1, 1, 0, 0, -1998.51, 1764.24, 2.59905, 3.2572, 300, 0, 0);
