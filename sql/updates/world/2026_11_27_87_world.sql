-- Rollback: rollback_2026_11_27_87_world.sql (spiders back to phase 4, removes the condition, the script and the starter row)
-- Quest 32236 "Bug Off!" (Bixy Buzzsaw 67554, Krasarang Wilds): the 20 Agitated Shale Spiders (67759) sit in phase 4 while Bixy and the
-- sprayer quest run in phase 1, the sprayer spell 135224 has no target restriction and nothing handles the spray (kill credit for the
-- Depleted Bug-Bot X90 67641 and the Shale Shards 68653 spawned by Adverse Reaction 135227 -> Summon Shale Shards 135226).
-- Quest 32684 "You Want Fish?" (ends at Ben of the Booming Voice 70398) has no starter; it starts at Sungshin Ironpaw 64231.
-- Fix: spiders back to phase 1; spell 135224 may only target 67759; spider SmartAI on spell hit gives credit 67641 to the caster and
-- casts 135227 three times (three Shale Shards per spray, 12 shards = four sprays); starter relation 64231 -> 32684.
-- Source: SkyFire 5.4.8 world database creature rows 67759 (phaseId 0, same positions) and creature_queststarter 64231 -> 32684; LegionCore 7.3.5 world dump:
-- spawns of 67759 in phase 1 and implicit-target condition (type 13) on spell 135224 for creature 67759; 5.4.8 SpellEffect.dbc:
-- 135224 = dummy, 135227 = trigger missile 135226, 135226 = summon 68653; Wowhead quest 32684 (Start: Sungshin Ironpaw); video walkthrough
-- of the 5.1 quest (three spiderlings spawn per spray, kill them). Spray-to-credit step (67641) is derived from the objective list.

UPDATE `creature` SET `phaseMask` = 1 WHERE `id` = 67759 AND `guid` BETWEEN 580464 AND 580483;

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 13 AND `SourceEntry` = 135224;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`, `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`, `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(13, 1, 135224, 0, 0, 31, 0, 3, 67759, 0, 0, 0, 0, '', 'Handy-Dandy Bug Off Sprayer targets Agitated Shale Spider');

UPDATE `creature_template` SET `AIName` = 'SmartAI' WHERE `entry` = 67759;
DELETE FROM `smart_scripts` WHERE `entryorguid` = 67759 AND `source_type` = 0;
INSERT INTO `smart_scripts` (`entryorguid`, `source_type`, `id`, `link`, `event_type`, `event_phase_mask`, `event_chance`, `event_flags`, `event_param1`, `event_param2`, `event_param3`, `event_param4`, `event_param5`, `action_type`, `action_param1`, `action_param2`, `action_param3`, `action_param4`, `action_param5`, `action_param6`, `target_type`, `target_param1`, `target_param2`, `target_param3`, `target_param4`, `target_x`, `target_y`, `target_z`, `target_o`, `comment`) VALUES
(67759, 0, 0, 1, 8, 0, 100, 0, 135224, 0, 0, 0, 0, 33, 67641, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 'Agitated Shale Spider - On Spellhit (Handy-Dandy Bug Off Sprayer) - Quest Credit (Depleted Bug-Bot X90)'),
(67759, 0, 1, 2, 61, 0, 100, 0, 0, 0, 0, 0, 0, 11, 135227, 2, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Agitated Shale Spider - Linked - Cast Adverse Reaction'),
(67759, 0, 2, 3, 61, 0, 100, 0, 0, 0, 0, 0, 0, 11, 135227, 2, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Agitated Shale Spider - Linked - Cast Adverse Reaction'),
(67759, 0, 3, 0, 61, 0, 100, 0, 0, 0, 0, 0, 0, 11, 135227, 2, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Agitated Shale Spider - Linked - Cast Adverse Reaction');

INSERT IGNORE INTO `creature_queststarter` (`id`, `quest`) VALUES (64231, 32684);
