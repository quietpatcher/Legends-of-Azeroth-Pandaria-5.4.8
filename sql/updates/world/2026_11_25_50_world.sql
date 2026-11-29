-- Timeless Isle: graveyard 4635 (Firewalker's Path Upper) had no Spirit Healer. Every other registered Timeless Isle graveyard
-- (4558, 4559, 4622, 4623, 4629-4634) has a Spirit Healer 72676 within 0-19 yd; 4635 had none within 160 yd, so a ghost released
-- there could not resurrect at a spirit healer. One spawn of the same template at the graveyard point, same values as the siblings.
-- Source: WorldSafeLocs.dbc build 18414 (id 4635: map 870, -448.03 -5550.97 91.51, facing 110.4 deg); game_graveyard_zone 4635 ->
--   zone 6757; Wowhead MoP Classic npc 72676 map data (two pins at map 61.0/42.5 = exactly the 4635 point, 14 pins on Timeless Isle).
-- Rollback: DELETE FROM `creature` WHERE `guid` = 5310650;

DELETE FROM `creature` WHERE `guid` = 5310650;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `MovementType`) VALUES
(5310650, 72676, 870, 6757, 0, 1, 1, 0, 0, -448.03, -5550.97, 91.51, 1.927, 120, 0, 0);
