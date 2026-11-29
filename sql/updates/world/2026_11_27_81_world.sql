-- Bixy Buzzsaw (67554, Krasarang Wilds) and Ben of the Booming Voice (70398, Valley of the Four Winds): quest givers with
-- faction 14 (hostile). Bixy attacked a Horde player on sight, so quest 32236 cannot be offered.
-- Fix: Bixy gets faction 1801 (Horde-friendly, the faction of the Horde NPCs around her), Ben gets faction 35 (friendly to all).
-- Source: Legion 7.3.5 world dump creature_template 67554 (faction 1801, npcflag 2) and 70398 (faction 35, npcflag 211);
-- faction 1801 on Horde NPCs (Kor'kron Defender 19362, Grunt Umgor 25080) in ref_sf and dev.
-- Rollback: rollback_2026_11_27_81_world.sql

UPDATE `creature_template` SET `faction` = 1801 WHERE `entry` = 67554;
UPDATE `creature_template` SET `faction` = 35 WHERE `entry` = 70398;
