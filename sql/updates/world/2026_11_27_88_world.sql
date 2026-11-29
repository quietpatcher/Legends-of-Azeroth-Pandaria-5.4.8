-- Rollback: rollback_2026_11_27_88_world.sql (removes exactly the rows it adds)
-- Golden Lotus dailies 30285 and 30245: missing spawns of quest objects that the database has too few of.
-- 1) Gameobject 213640 (Wu Kao Scouting Report, quest 30285 needs 3, the database had 3 spawns that are all contested in Mistfall Village):
--    7 further spawns, exact coordinates from the Legion 7.3.5 world dump (same object, map 870, area 6031, respawn 120 s as the existing spawns;
--    two of the 9 dump spawns already exist at the same coordinates, those are not repeated). Wowhead mop-classic lists 16 map pins for the object.
-- 2) Creature 58930 Shado-Pan Scout (quest 30245 needs 3, the database has 2 spawns, each despawns after its credit gossip): 1 further spawn at the
--    Legion 7.3.5 dump coordinates (the other dump spawn already exists); respawn 60 s as the existing spawns of this entry. Wowhead lists 7 pins.
-- Not touched: Shao-Tien Pillager 63948, Stonebound Quilen 63950, Subjugators 63947/64201/64192 have no exact coordinate source (only Wowhead pins, +/-20 yd).

DELETE FROM `gameobject` WHERE `guid` IN (4500100,4500101,4500102,4500103,4500104,4500105,4500106);
DELETE FROM `creature` WHERE `guid` IN (5320100);
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `position_x`, `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`, `animprogress`, `state`) VALUES
(4500100, 213640, 870, 5840, 6031, 1, 1, 0, 0, 734.599, 1619.5, 377.791, 2.71774, 0, 0, 0.977628, 0.210344, 120, 255, 1),
(4500101, 213640, 870, 5840, 6031, 1, 1, 0, 0, 702.307, 1661.11, 379.895, 4.87666, 0, 0, 0.646710, -0.762736, 120, 255, 1),
(4500102, 213640, 870, 5840, 6031, 1, 1, 0, 0, 668.288, 1656.13, 378.553, 4.84235, 0, 0, 0.659699, -0.751530, 120, 255, 1),
(4500103, 213640, 870, 5840, 6031, 1, 1, 0, 0, 669.554, 1659.26, 401.393, 1.47994, 0, 0, 0.674266, 0.738489, 120, 255, 1),
(4500104, 213640, 870, 5840, 6031, 1, 1, 0, 0, 751.587, 1483.82, 387.482, 2.16585, 0, 0, 0.883333, 0.468747, 120, 255, 1),
(4500105, 213640, 870, 5840, 6031, 1, 1, 0, 0, 763.821, 1558.17, 375.553, 5.98321, 0, 0, 0.149426, -0.988773, 120, 255, 1),
(4500106, 213640, 870, 5840, 6031, 1, 1, 0, 0, 774.002, 1555.7, 374.385, 0.43948, 0, 0, 0.217976, 0.975954, 120, 255, 1);

INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `MovementType`) VALUES
(5320100, 58930, 870, 5840, 6538, 1, 1, 0, 0, 1208.51, 2189.03, 331.991, 3.35545, 60, 0, 0);
