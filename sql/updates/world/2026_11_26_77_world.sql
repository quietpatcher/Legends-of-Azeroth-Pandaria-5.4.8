-- Zino "The Shredder" Quickchop (67534, Krasarang Wilds, Landfall): hostile (faction 14) and invisible in the Trixel hub phase.
-- Fix: friendly faction 83 + unit_flags 33536 (as the quest NPCs around him), spawn 520234 moved into hub phase 4 (same phase as
-- Boss-Lady Trixel spawn 580407), and the missing starter relation of quest 32139 (follow-up of 32138, PrevQuestID 32138).
-- Source: ref_sf creature_template 67534 (faction 83, npcflag 2, unit_flags 33536) and creature_queststarter 67534 -> 32139;
-- Trixel 67535 in ref_sf has the same faction/flags; hub phase 4 from the live Trixel spawn.
-- Rollback: rollback_2026_11_26_77_world.sql

UPDATE `creature_template` SET `faction` = 83, `unit_flags` = 33536 WHERE `entry` = 67534;
UPDATE `creature` SET `phaseMask` = 4 WHERE `guid` = 520234 AND `id` = 67534;
DELETE FROM `creature_queststarter` WHERE `id` = 67534 AND `quest` = 32139;
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES (67534, 32139);
