-- Rollback: rollback_2026_11_27_85_world.sql (removes the rows below and resets the two template rows)
-- Jade Forest, Alliance: quest 29894 Spirits of the Water can never be completed on the current database.
-- What a player sees today: the quest asks "Speak to Elder Lusshan" (credit 56398) and "Witness the waterspeaking ceremony"
--   (credit 54894), but Lusshan has no option to click, no ceremony happens and neither credit is ever given.
-- Cause: the credit creatures 56398 (Elder Lusshan, ceremony variant) and 54894 (Rassharom) have no spawn, no gossip, no AI,
--   no texts; the C++ script on Elder Lusshan 54960 only handles quest 29883.
-- Change: 56398 gets the ceremony gossip option (client text, broadcast 55031) shown only while quest 29894 is in the log,
--   and a smart script: option click -> clear npc flags, credit 56398, ritual aura 106001, say groups 1-5 ("Thank you. Let us
--   begin." ... "Aid your children in this time of need!"), cast 105961, summon Rassharom 54894 at the pool; Rassharom
--   -> credit 54894 for the nearest player, visual 105997, four vision lines (raid boss emote), tell Lusshan, despawn;
--   Lusshan says the closing line (group 6), gets the gossip flag back and loses the ritual aura. Spawn of 56398 at the pool.
-- Source: LegionCore 7.3.5 world dump (smart_scripts 56398/54894 incl. event chain and timings, creature_text groups and
--   broadcast ids, gossip menu 13250 option 0 text and its condition "quest 29894 taken", creature spawn 56398 map 870
--   -205.746 -2637.09 -0.293688 o 3.6067, summon position -222.81 -2645 -0.1 o 0.5); broadcast_text 55031-55035, 55045-55049,
--   58129 (5.4.8 client text); spells 105961, 105997, 106001 exist in the 5.4.8 Spell.dbc; Warcraft Wiki "Spirits of the
--   Water" (ceremony sequence and lines). Differences to the source: Lusshan is told by the summoner target (target 23) instead
--   of a 15-yard creature search (the pool spawn is 18.8 yards from the summon position), and the gossip flag is restored to
--   the template value 1. Not covered (no source): phasing of the pool spawn (stands there for everyone), gossip greeting text.

UPDATE `creature_template` SET `AIName`='SmartAI', `gossip_menu_id`=13250, `npcflag`=1 WHERE `entry`=56398;
UPDATE `creature_template` SET `AIName`='SmartAI' WHERE `entry`=54894;

DELETE FROM `creature_template_addon` WHERE `entry` IN (56398, 54894);
INSERT INTO `creature_template_addon` (`entry`, `path_id`, `mount`, `MountCreatureID`, `StandState`, `AnimTier`, `VisFlags`, `SheathState`, `PvPFlags`, `emote`, `aiAnimKit`, `movementAnimKit`, `meleeAnimKit`, `visibilityDistanceType`, `auras`) VALUES
(56398, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, ''),
(54894, 0, 0, 0, 0, 2, 0, 1, 1, 0, 0, 0, 0, 0, '');

DELETE FROM `creature` WHERE `guid`=5310710;
INSERT INTO `creature` (`guid`, `id`, `map`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `MovementType`) VALUES
(5310710, 56398, 870, 1, 1, 0, 0, -205.746, -2637.09, -0.293688, 3.6067, 300, 0, 0);

DELETE FROM `gossip_menu_option` WHERE `MenuID`=13250;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`, `OptionType`, `OptionNpcflag`, `ActionMenuID`, `ActionPoiID`, `BoxCoded`, `BoxMoney`, `BoxText`, `BoxBroadcastTextID`, `VerifiedBuild`) VALUES
(13250, 0, 0, 'I have brought the items for the ceremony.', 55031, 1, 1, 0, 0, 0, 0, NULL, 0, 18414);

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=15 AND `SourceGroup`=13250;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`, `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`, `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(15, 13250, 0, 0, 0, 9, 0, 29894, 0, 0, 0, 0, 0, '', 'Elder Lusshan 56398 ceremony option only while Spirits of the Water (29894) is in the log');

DELETE FROM `creature_text` WHERE `CreatureID` IN (56398, 54894);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`, `Duration`, `Sound`, `SoundType`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(56398, 1, 0, 'Thank you. Let us begin.', 12, 0, 100, 0, 0, 0, 0, 58129, 0, 'Elder Lusshan 56398 to player'),
(56398, 2, 0, 'Ancient spirits of water.', 12, 0, 100, 0, 0, 0, 0, 55045, 0, 'Elder Lusshan 56398'),
(56398, 3, 0, 'Hear my echo through the silent deeps.', 12, 0, 100, 0, 0, 0, 0, 55046, 0, 'Elder Lusshan 56398'),
(56398, 4, 0, 'Awaken from the great waters beyond.', 12, 0, 100, 0, 0, 0, 0, 55047, 0, 'Elder Lusshan 56398'),
(56398, 5, 0, 'Aid your children in this time of need!', 12, 0, 100, 0, 0, 0, 0, 55048, 0, 'Elder Lusshan 56398'),
(56398, 6, 0, 'A great darkness? Could he mean that we must trust these strangers... these... Alliance... after all?', 12, 0, 100, 0, 0, 0, 0, 55049, 0, 'Elder Lusshan 56398'),
(54894, 1, 0, 'Brother, I see great darkness looming before you.', 41, 0, 100, 0, 0, 0, 0, 55032, 0, 'Rassharom 54894'),
(54894, 2, 0, 'Everywhere I look, the rivers have dried.', 41, 0, 100, 0, 0, 0, 0, 55033, 0, 'Rassharom 54894'),
(54894, 3, 0, 'But there is yet one path, one river, that may carry you through these difficult times.', 41, 0, 100, 0, 0, 0, 0, 55034, 0, 'Rassharom 54894'),
(54894, 4, 0, 'Powerful strangers come from across the sea. Seek their strength. Add it to our own.', 41, 0, 100, 0, 0, 0, 0, 55035, 0, 'Rassharom 54894');

DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid` IN (56398, 54894);
INSERT INTO `smart_scripts` (`entryorguid`, `source_type`, `id`, `link`, `event_type`, `event_phase_mask`, `event_chance`, `event_flags`, `event_param1`, `event_param2`, `event_param3`, `event_param4`, `event_param5`, `action_type`, `action_param1`, `action_param2`, `action_param3`, `action_param4`, `action_param5`, `action_param6`, `target_type`, `target_param1`, `target_param2`, `target_param3`, `target_param4`, `target_x`, `target_y`, `target_z`, `target_o`, `comment`) VALUES
(56398, 0, 0, 1, 62, 0, 100, 0, 13250, 0, 0, 0, 0, 81, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - On gossip select - Clear npc flags'),
(56398, 0, 1, 2, 61, 0, 100, 0, 0, 0, 0, 0, 0, 33, 56398, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - Link - Quest credit 56398 to invoker'),
(56398, 0, 2, 3, 61, 0, 100, 0, 0, 0, 0, 0, 0, 11, 106001, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - Link - Cast ritual aura'),
(56398, 0, 3, 0, 61, 0, 100, 0, 0, 0, 0, 0, 0, 1, 1, 5000, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - Link - Say group 1'),
(56398, 0, 4, 0, 52, 0, 100, 0, 1, 56398, 0, 0, 0, 1, 2, 5000, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - After text 1 - Say group 2'),
(56398, 0, 5, 0, 52, 0, 100, 0, 2, 56398, 0, 0, 0, 1, 3, 5000, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - After text 2 - Say group 3'),
(56398, 0, 6, 0, 52, 0, 100, 0, 3, 56398, 0, 0, 0, 1, 4, 5000, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - After text 3 - Say group 4'),
(56398, 0, 7, 8, 52, 0, 100, 0, 4, 56398, 0, 0, 0, 1, 5, 15000, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - After text 4 - Say group 5'),
(56398, 0, 8, 0, 61, 0, 100, 0, 0, 0, 0, 0, 0, 11, 105961, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - Link - Cast spell 105961'),
(56398, 0, 9, 0, 52, 0, 100, 0, 5, 56398, 0, 0, 0, 12, 54894, 8, 0, 0, 0, 0, 8, 0, 0, 0, 0, -222.81, -2645, -0.1, 0.5, 'Elder Lusshan 56398 - After text 5 - Summon Rassharom 54894'),
(56398, 0, 10, 0, 38, 0, 100, 0, 0, 1, 0, 0, 0, 1, 6, 5000, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - On data 0 = 1 - Say group 6'),
(56398, 0, 11, 0, 62, 0, 100, 0, 13250, 0, 0, 0, 0, 72, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - On gossip select - Close gossip'),
(56398, 0, 12, 13, 38, 0, 100, 0, 0, 1, 0, 0, 0, 81, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - On data 0 = 1 - Restore npc flags'),
(56398, 0, 13, 0, 61, 0, 100, 0, 0, 0, 0, 0, 0, 28, 106001, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Elder Lusshan 56398 - Link - Remove ritual aura'),
(54894, 0, 0, 1, 54, 0, 100, 0, 0, 0, 0, 0, 0, 33, 54894, 0, 0, 0, 0, 0, 18, 20, 0, 0, 0, 0, 0, 0, 0, 'Rassharom 54894 - On summon - Quest credit 54894 to players within 20 yards'),
(54894, 0, 1, 2, 61, 0, 100, 0, 0, 0, 0, 0, 0, 11, 105997, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Rassharom 54894 - Link - Cast visual'),
(54894, 0, 2, 0, 61, 0, 100, 0, 0, 0, 0, 0, 0, 1, 1, 5000, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Rassharom 54894 - Link - Say group 1'),
(54894, 0, 3, 0, 52, 0, 100, 0, 1, 54894, 0, 0, 0, 1, 2, 5000, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Rassharom 54894 - After text 1 - Say group 2'),
(54894, 0, 4, 0, 52, 0, 100, 0, 2, 54894, 0, 0, 0, 1, 3, 5000, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Rassharom 54894 - After text 2 - Say group 3'),
(54894, 0, 5, 0, 52, 0, 100, 0, 3, 54894, 0, 0, 0, 1, 4, 5000, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Rassharom 54894 - After text 3 - Say group 4'),
(54894, 0, 6, 7, 52, 0, 100, 0, 4, 54894, 0, 0, 0, 45, 0, 1, 0, 0, 0, 0, 23, 0, 0, 0, 0, 0, 0, 0, 0, 'Rassharom 54894 - After text 4 - Set data 0 = 1 on summoner'),
(54894, 0, 7, 0, 61, 0, 100, 0, 0, 0, 0, 0, 0, 41, 5000, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 'Rassharom 54894 - Link - Despawn');
