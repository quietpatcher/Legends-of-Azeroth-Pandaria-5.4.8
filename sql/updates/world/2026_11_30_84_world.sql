-- #484 (Refs #479, #506, #1024, #1029): 26706 "Endgame" built on the moving Orc Gunship transport 203428 (taxi path 2338).
-- NEEDS the build that carries transport_gilneas_orc_gunship, spell_gilneas_summon_hippogryph and the reworked
-- npc_tobias_mistmantle_endgame / npc_hippogryph / npc_lorna_crowley_endgame / go_gilneas_gunship_rope / npc_wyvern_endgame
-- (zone_gilneas.cpp). Without that build the hippogryph has no gate (Tobias) and the deck crew only stands on the ship.
--
-- Cause: the fork re-based the gunship crew to static map-654 spawns at the ship's Headlands stop (phase 1 in the alex
-- data, phase 4194304 since 2026_11_04_78) and #506 put a static stand-in ship (gameobject 800100) under them, which
-- crashed the 5.4.8 client (2026_11_04_99 removed it). On retail the crew are passengers of the moving transport
-- (transport map 749) and the player boards it by spellclick on a hippogryph (81877), not by gossip.
--
-- Source: ref_cpp (Cataclysm Preservation, sniff-based TDB434.22011): npc_spellclick_spells 43747 -> 81877 (cast_flags 1),
--   creature/gameobject rows of transport map 749 (Lorna 43566, Korm Bonegrind 43567, 22 Gunship Grunts 42141, 5 Worgen
--   Warriors 43651, 4 Gilnean Sharpshooters 43703, Admiral Stormblood 43764, Navigator 43767, 3 roosting Wyverns 43791,
--   16 Gilneas Vehicle Ropes 43793, rope 204428 at 8.13 5.36 84.71, 3 Incendiary Explosives 204458 at 53.6 0 10.4).
--   The second top-deck rope (8.44 -3.80 84.71) is the alex/ShatterCore rope 166909 converted to transport offsets (it
--   sits on the second rope vehicle 43793 at 8.90 -3.74 84.80). Not spawned: the 47 "Generic Trigger LAB (Gigantic AOI)"
--   43718 and the Generic Trigger LAB 40350 of the sniff (no script uses them; purpose unknown).
--   5.4.8 client data: 81877 "Summon Hippogryph" = SUMMON 43751 with SummonProperties 1201 (vehicle, the caster rides it),
--   TaxiPathNode 2338 node 2 = the 180 s stop off the Headlands at -1465.76 3251.48 93.84 (the frame of the old static
--   rows: Lorna 223334 at -1469.53 3257.18 178.64 = offset 6.84 0.08 84.80 of ref_cpp 258692).
--   Warcraft Wiki "Endgame (quest)" Notes (Tobias' signal, the hippogryph drops the player on top of the airship, the
--   escape on wyverns roosting on the lower deck).
-- Phase: the passengers get phaseMask 4194305 (1 | 4194304): the 26706 player is in phase 4194304 (phase_definitions
--   4714/13, after 24681) and the transport itself has no phase rule.
--
-- Rollback: run rollback_2026_11_30_84_world.sql (shipped with the bundle). It holds the full pre-image of the rows this
-- update removes (96 static map-654 crew and trigger rows, the 12 old map-749 rows, creature_addon 223342, ropes 166908/166909):
--   UPDATE `creature_template` SET `npcflag` = `npcflag` & ~16777216, `ScriptName` = 'npc_hippogryph_endgame' WHERE `entry` = 43747;
--   UPDATE `gameobject_template` SET `ScriptName` = '' WHERE `entry` = 203428;
--   DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` = 43747;
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 18 AND `SourceGroup` = 43747;
--   DELETE FROM `spell_script_names` WHERE `spell_id` = 81877 AND `ScriptName` = 'spell_gilneas_summon_hippogryph';
--   DELETE FROM `creature` WHERE `guid` BETWEEN 5300001 AND 5300054;
--   DELETE FROM `gameobject` WHERE `guid` BETWEEN 4400001 AND 4400005;
--   followed by the INSERTs of the removed creature, creature_addon and gameobject rows from the rollback file.
-- Re-runnable.

-- Boarding: spellclick 81877 on the Keel Harbor hippogryphs (quest 26706 taken), gated by Tobias in spell_gilneas_summon_hippogryph.
UPDATE `creature_template` SET `npcflag` = `npcflag` | 16777216, `ScriptName` = '' WHERE `entry` = 43747; -- UNIT_NPC_FLAG_SPELLCLICK (the core does not add it from npc_spellclick_spells)
DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` = 43747;
INSERT INTO `npc_spellclick_spells` (`npc_entry`, `spell_id`, `cast_flags`, `user_type`) VALUES
(43747, 81877, 1, 0);
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 18 AND `SourceGroup` = 43747;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`, `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`, `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(18, 43747, 81877, 0, 0, 9, 0, 26706, 0, 0, 0, 0, 0, '', 'Hippogryph 43747 - spellclick 81877 Summon Hippogryph only with quest 26706 Endgame taken');
DELETE FROM `spell_script_names` WHERE `spell_id` = 81877 AND `ScriptName` = 'spell_gilneas_summon_hippogryph';
INSERT INTO `spell_script_names` (`spell_id`, `ScriptName`) VALUES
(81877, 'spell_gilneas_summon_hippogryph');

-- The ship's clock drives the event (transport script).
UPDATE `gameobject_template` SET `ScriptName` = 'transport_gilneas_orc_gunship' WHERE `entry` = 203428;

-- The static map-654 copies of the crew at the Headlands stop (alex data re-based from transport map 749, phase 4194304
-- since 2026_11_04_78; the 43718/40350 triggers of that set were still phase 1) and the two static ropes.
DELETE FROM `creature_addon` WHERE `guid` = 223342;
DELETE FROM `creature` WHERE `guid` IN (
220382,                                                                                             -- 40350 Generic Trigger LAB
223311, 223312, 223313, 223314, 223315, 223316, 223317, 223318, 223319, 223320, 223321,             -- 42141 Gunship Grunt
223322, 223323, 223324, 223325, 223326, 223327, 223328, 223329, 223330, 223331, 223332,
223334,                                                                                             -- 43566 Lorna Crowley
223342,                                                                                             -- 43567 Korm Bonegrind
223333, 223337, 223338, 223339, 223340,                                                             -- 43651 Worgen Warrior
223307, 223308, 223335, 223336,                                                                     -- 43703 Gilnean Sharpshooter
220383, 220384, 220385, 220386, 220387, 220388, 220389, 220390, 220391, 220392,                     -- 43718 Generic Trigger LAB (Gigantic AOI)
220408, 220409, 220410, 220411, 220412, 220413, 220414, 220415, 220416, 220417,
220422, 220423, 220424, 220425, 220426, 220427, 220428, 220429, 220430, 220431, 220432,
220433, 220434, 220435, 220436, 220437, 220438, 220439, 220440, 220441, 220442, 220443,
223309,                                                                                             -- 43764 Admiral Stormblood
223310,                                                                                             -- 43767 Navigator
220393, 220394, 220395,                                                                             -- 43791 Wyvern
220396, 220397, 220398, 220399, 220400, 220401, 220402, 220418, 220604, 222952, 223170,             -- 43793 Gilneas Vehicle Rope
223303, 223304, 223305, 223306);
DELETE FROM `gameobject` WHERE `guid` IN (166908, 166909);                                           -- 204428 Rope (static top deck)

-- The crew as passengers of transport map 749 (ref_cpp offsets); replaces the 12 alex rows (9 grunts, Lorna, Admiral,
-- Navigator in phase 1).
DELETE FROM `creature` WHERE `guid` IN (149469, 149470, 149471, 149472, 149473, 149474, 149475, 149476, 149477, 149478, 149479, 149480);
DELETE FROM `creature` WHERE `guid` BETWEEN 5300001 AND 5300054;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES
(5300001, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -43.2458, 8.1309, 12.2285, 0.597418, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300002, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -30.0718, -20.7083, 34.0901, 3.57384, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300003, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -7.6189, -26.0322, 89.9306, 0.503947, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300004, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -10.39, 12.4585, 33.8621, 3.88466, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300005, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -11.8093, -14.1356, 33.8611, 0.180482, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300006, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -3.78363, 22.0899, 34.2548, 3.45953, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300007, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 4.89111, 8.63013, 84.7526, 6.21621, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300008, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 1.87967, -8.91275, 84.8609, 2.09219, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300009, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 2.82568, 26.6196, 89.8984, 0.470957, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300010, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 13.6684, -25.6453, 89.8475, 6.09906, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300011, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -18.8669, -2.3274, 7.24483, 3.93926, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300012, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 11.2385, 22.8182, 89.8668, 4.58499, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300013, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 0.0876619, 25.1656, 89.9055, 0.635857, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300014, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -12.0208, 16.4446, 9.54852, 1.52117, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300015, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -12.9629, -16.5975, 9.62842, 1.96946, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300016, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 22.7257, 22.3442, 35.6572, 5.50545, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300017, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -0.00196791, 17.5992, 9.09476, 3.61181, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300018, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 22.5006, -19.6946, 35.4987, 1.56784, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300019, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 30.6456, -30.7163, 89.8455, 4.57276, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300020, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 14.7849, -20.9814, 9.62959, 4.68228, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300021, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 38.0818, 5.20727, 10.325, 6.00381, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300022, 42141, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 37.8743, -5.01428, 10.3297, 6.25187, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gunship Grunt
(5300023, 43566, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 6.83652, 0.0783011, 84.797, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Lorna Crowley
(5300024, 43567, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -34.2644, -12.9396, 11.5904, 1.04464, 120, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Korm Bonegrind
(5300025, 43651, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 4.02112, -4.07849, 84.797, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Worgen Warrior
(5300026, 43651, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -12.8653, -26.705, 90.0293, 0.0523599, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Worgen Warrior
(5300027, 43651, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -2.6075, 26.4231, 89.998, 0.0523599, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Worgen Warrior
(5300028, 43651, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 4.24837, 4.02432, 84.797, 0.0523599, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Worgen Warrior
(5300029, 43651, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 29.7026, -32.698, 89.8496, 2.60054, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Worgen Warrior
(5300030, 43703, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -0.132851, 4.12238, 84.797, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilnean Sharpshooter
(5300031, 43703, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -0.689404, -4.44034, 84.797, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilnean Sharpshooter
(5300032, 43703, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 9.85322, -26.5856, 89.9511, 1.53589, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilnean Sharpshooter
(5300033, 43703, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 11.1976, 24.1545, 89.9475, 4.79965, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilnean Sharpshooter
(5300034, 43764, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 53.9098, 0.689094, 30.1788, 3.35103, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Admiral Stormblood
(5300035, 43767, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 53.5231, -2.70909, 30.1788, 2.75762, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Navigator
(5300036, 43791, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, -10.8385, 30.3973, 9.94064, 4.74729, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Wyvern (roosting)
(5300037, 43791, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 2.47307, -29.1092, 9.41898, 1.53589, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Wyvern (roosting)
(5300038, 43791, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 15.7277, 30.4131, 10.1018, 4.59022, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Wyvern (roosting)
(5300039, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 8.87614, 15.2847, 34.7403, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300040, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 9.19614, 4.57085, 84.797, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300041, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 8.89693, -3.74087, 84.7971, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300042, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 10.1232, -17.2963, 34.832, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300043, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 12.1346, -18.4421, 34.9734, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300044, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 8.26363, -12.914, 34.6532, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300045, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 12.5116, -16.0412, 34.8859, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300046, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 8.1235, -18.5195, 34.8576, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300047, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 9.69996, 13.1631, 34.6637, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300048, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 14.8887, 15.6942, 35.0107, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300049, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 10.6076, 16.8592, 34.8339, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300050, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 7.40019, -16.0225, 34.7559, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300051, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 11.5394, -13.8989, 34.7518, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300052, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 11.5973, 14.3798, 34.7737, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300053, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 27.3954, -0.928323, 32.2376, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0), -- Gilneas Vehicle Rope
(5300054, 43793, 749, 0, 0, 1, 4194305, 0, 0, 0, 0, 13.3195, 12.6543, 34.779, 0, 300, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, '', 0, 0); -- Gilneas Vehicle Rope

-- The ropes on the top deck (ref_cpp 236712 and the second rope of the alex/ShatterCore deck as offsets) and the
-- Incendiary Explosives in the furnace room (ref_cpp 236713-236715).
DELETE FROM `gameobject` WHERE `guid` BETWEEN 4400001 AND 4400005;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `position_x`, `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`, `animprogress`, `state`, `ScriptName`, `VerifiedBuild`) VALUES
(4400001, 204428, 749, 0, 0, 1, 4194305, 0, 0, 8.12995, 5.35667, 84.7137, 0, 0, 0, 0, 1, 300, 255, 1, '', 0),   -- Rope (ref_cpp 236712)
(4400002, 204428, 749, 0, 0, 1, 4194305, 0, 0, 8.44, -3.80, 84.7137, 0, 0, 0, 0, 1, 300, 255, 1, '', 0),       -- Rope (alex 166909 as offsets)
(4400003, 204458, 749, 0, 0, 1, 4194305, 0, 0, 53.6417, -0.00663333, 10.4467, 0, 0, 0, 0, 1, 300, 255, 1, '', 0), -- Incendiary Explosives
(4400004, 204458, 749, 0, 0, 1, 4194305, 0, 0, 53.6808, -2.18513, 10.4548, 0, 0, 0, 0, 1, 300, 255, 1, '', 0),   -- Incendiary Explosives
(4400005, 204458, 749, 0, 0, 1, 4194305, 0, 0, 53.1084, 2.12947, 10.4369, 0, 0, 0, 0, 1, 300, 255, 1, '', 0);    -- Incendiary Explosives
