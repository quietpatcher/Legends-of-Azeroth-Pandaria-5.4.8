-- 24901 Town-In-A-Box: Under Attack: Oomlot Warrior 38531 runners only move while a player is within update range, so the field of fire of the B.C. Eliminator 38526 stays empty.
-- Rollback: DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND ((`entryorguid` = 38526 AND `id` BETWEEN 1 AND 5) OR (`entryorguid` = 38531 AND `id` IN (1, 2)));
-- Source: ref_cpp (4.3.4 sniff TDB) and ref_alex agree: 38531 has 238 waypoint paths, all walking, no SAI; the engine repeats a path (last point -> first point), so the runners loop hill -> town -> hill.
--   Retail shows a continuous pack in the field of fire (two videos, Wowhead comments). Our runners (phase 4096, 333 spawns on map 648) freeze when no player is within the update range,
--   the hilltop pack is 120+ yd from the cannons. The activation itself is our own construction (no sniff for it).
-- Core note: SMART_ACTION_SET_ACTIVE (48) only acts on the script owner and ignores the target list, so the cannon cannot set the runners active directly.
--   The cannon sends data (45) to the runners, each runner sets itself active on that data.
-- Flow on the cannon 38526: id 1 passenger boarded -> data 1/1 to every 38531 within 450 yd + event phase 2 (id 2); id 3 repeats every 20 s in phase 2 (covers respawned runners);
--   id 4 passenger removed -> data 1/0 (runners inactive again; nearby players still wake them) + event phase 1 (id 5).
-- Flow on the runner 38531: id 1 data 1/1 -> set active on; id 2 data 1/0 -> set active off.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 38531 AND `source_type` = 0 AND `id` IN (1, 2);
DELETE FROM `smart_scripts` WHERE `entryorguid` = 38526 AND `source_type` = 0 AND `id` BETWEEN 1 AND 5;
INSERT INTO `smart_scripts` (`entryorguid`, `source_type`, `id`, `link`, `event_type`, `event_phase_mask`, `event_chance`, `event_flags`, `event_param1`, `event_param2`, `event_param3`, `event_param4`, `event_param5`, `action_type`, `action_param1`, `action_param2`, `action_param3`, `action_param4`, `action_param5`, `action_param6`, `target_type`, `target_param1`, `target_param2`, `target_param3`, `target_param4`, `target_x`, `target_y`, `target_z`, `target_o`, `comment`) VALUES
(38526, 0, 1, 2, 27, 0, 100, 0, 0, 0, 0, 0, 0, 45, 1, 1, 0, 0, 0, 0, 9, 38531, 0, 450, 0, 0, 0, 0, 0, 'B.C. Eliminator - On Passenger Boarded - Set Data 1 1 (Oomlot Warrior within 450 yd)'),
(38526, 0, 2, 0, 61, 0, 100, 0, 0, 0, 0, 0, 0, 22, 2, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'B.C. Eliminator - On Link - Set Event Phase 2'),
(38526, 0, 3, 0, 1, 2, 100, 0, 20000, 20000, 20000, 20000, 0, 45, 1, 1, 0, 0, 0, 0, 9, 38531, 0, 450, 0, 0, 0, 0, 0, 'B.C. Eliminator - Update (Phase 2) - Set Data 1 1 (Oomlot Warrior within 450 yd)'),
(38526, 0, 4, 5, 28, 0, 100, 0, 0, 0, 0, 0, 0, 45, 1, 0, 0, 0, 0, 0, 9, 38531, 0, 450, 0, 0, 0, 0, 0, 'B.C. Eliminator - On Passenger Removed - Set Data 1 0 (Oomlot Warrior within 450 yd)'),
(38526, 0, 5, 0, 61, 0, 100, 0, 0, 0, 0, 0, 0, 22, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'B.C. Eliminator - On Link - Set Event Phase 1'),
(38531, 0, 1, 0, 38, 0, 100, 0, 1, 1, 0, 0, 0, 48, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Oomlot Warrior - On Data Set 1 1 - Set Active On'),
(38531, 0, 2, 0, 38, 0, 100, 0, 1, 0, 0, 0, 0, 48, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Oomlot Warrior - On Data Set 1 0 - Set Active Off');
