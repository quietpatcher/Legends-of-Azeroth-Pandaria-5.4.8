-- The Sanctuary Must Not Fall (29198): scripted event (controller 53257 per player), texts in the retail order, Matoclaw per phase.
-- Rollback: UPDATE `creature_template` SET `ScriptName`='' WHERE `entry` IN (52838,53257); UPDATE `creature_template` SET `AIName`='SmartAI' WHERE `entry`=52845; DELETE FROM `smart_scripts` WHERE `entryorguid`=52845 AND `source_type`=0 AND `id`=0; INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES (52845,0,0,0,60,0,100,0,1000,1000,10000,10000,0,33,52845,0,0,0,0,0,17,0,10,0,0,0,0,0,0,'Malfurion Stormrage - On Update - Quest Credit ''The Sanctuary Must Not Fall'' (players within 10 yd)'); DELETE FROM `creature_text` WHERE `CreatureID`=53257; DELETE FROM `creature_text` WHERE `CreatureID`=52669 AND `GroupID` IN (1,2); DELETE FROM `creature_text` WHERE `CreatureID`=52838 AND `GroupID`=4; UPDATE `creature_text` SET `Type`=12 WHERE `CreatureID`=52838 AND `GroupID` IN (2,3); DELETE FROM `creature_text` WHERE `CreatureID`=52845 AND `GroupID`=4; INSERT INTO `creature_text` (`CreatureID`,`GroupID`,`ID`,`Text`,`Type`,`Language`,`Probability`,`Emote`,`Duration`,`Sound`,`SoundType`,`BroadcastTextId`,`TextRange`,`comment`) VALUES (52845,4,0,'Have patience, Matoclaw.  The ritual is nearly complete.',12,0,100,0,0,0,0,51773,0,'Malfurion Stormrage - The Sanctuary Must Not Fall'); DELETE FROM `creature` WHERE `guid` BETWEEN 5320629 AND 5320631; UPDATE `creature` SET `phaseId`=0, `phaseGroup`=609 WHERE `guid`=293584;
-- Source: retail recording of the quest (chat log and screen, 69 s from accept to credit). Order and speakers:
--   on accept the screen line "Stay by Malfurion's side while he summons Malorne!" (broadcast_text 51732); Matoclaw 51769, Matoclaw 51770 "With your help, we can
--   repel them!", Malfurion 51771, Malfurion 51772, Hamuul says 51773 "Have patience, Matoclaw." (not Malfurion), Matoclaw yells 51774 "Elune's light... what is
--   that thing?", Hamuul yells 51775, Lord Rhyolith yells 51776, Malfurion says 51777, Lord Rhyolith yells 51778, Hamuul yells 51779; then Malorne appears and
--   turns a green beam on Lord Rhyolith; "Protect Malfurion: 1/1" about 62 s after accept.
-- 5.4.8 broadcast_text 51769-51779, 51732, 52973 ("Return to Malfurion to protect the Sanctuary of Malorne.", the text of spell 101264 Fail Quest).
-- Spell.dbc: 98644 Summon Controller (53257 at Malfurion, 80 s), 98645 Summon Rhyolith, 97976 Summon Malorne, 101284 Malorne Beam.
-- Matoclaw: the 4.3.4 sniff has her at 4424.42 -2082.76 in phase 425, 426 and 431 and next to Malfurion (4411.36 -2076.39) in 432, where Hamuul takes her usual
-- place. Spawn 293584 becomes the phase 426 one; 431, 432 and 425 get their own spawn (ref guid in the row comment).
-- The interim credit row of 2026_11_30_75 is removed: the credit now comes at the end of the event.

UPDATE `creature_template` SET `ScriptName`='npc_hyjal_hamuul_invasion' WHERE `entry`=52838;
UPDATE `creature_template` SET `ScriptName`='npc_hyjal_malorne_event_controller' WHERE `entry`=53257;
DELETE FROM `smart_scripts` WHERE `entryorguid`=52845 AND `source_type`=0 AND `id`=0;
UPDATE `creature_template` SET `AIName`='' WHERE `entry`=52845;

DELETE FROM `creature_text` WHERE `CreatureID`=53257;
DELETE FROM `creature_text` WHERE `CreatureID`=52669 AND `GroupID` IN (1,2);
DELETE FROM `creature_text` WHERE `CreatureID`=52838 AND `GroupID`=4;
DELETE FROM `creature_text` WHERE `CreatureID`=52845 AND `GroupID`=4;
UPDATE `creature_text` SET `Type`=14 WHERE `CreatureID`=52838 AND `GroupID` IN (2,3);
INSERT INTO `creature_text` (`CreatureID`,`GroupID`,`ID`,`Text`,`Type`,`Language`,`Probability`,`Emote`,`Duration`,`Sound`,`SoundType`,`BroadcastTextId`,`TextRange`,`comment`) VALUES
(53257,0,0,'Stay by Malfurion''s side while he summons Malorne!',42,0,100,0,0,0,0,51732,0,'Malorne Event Controller - The Sanctuary Must Not Fall - to the player on accept'),
(53257,1,0,'Return to Malfurion to protect the Sanctuary of Malorne.',42,0,100,0,0,0,0,52973,0,'Malorne Event Controller - The Sanctuary Must Not Fall - to the player on fail'),
(52669,1,0,'With your help, we can repel them!',12,0,100,0,0,0,0,51770,0,'Matoclaw - The Sanctuary Must Not Fall'),
(52669,2,0,'Elune''s light... what is that thing?',14,0,100,0,0,0,0,51774,0,'Matoclaw - The Sanctuary Must Not Fall'),
(52838,4,0,'Have patience, Matoclaw.  The ritual is nearly complete.',12,0,100,0,0,0,0,51773,0,'Arch Druid Hamuul Runetotem - The Sanctuary Must Not Fall');

UPDATE `creature` SET `phaseId`=426, `phaseGroup`=0 WHERE `guid`=293584;
DELETE FROM `creature` WHERE `guid` BETWEEN 5320629 AND 5320631;
INSERT INTO `creature` (`guid`,`id`,`map`,`zoneId`,`areaId`,`spawnMask`,`phaseMask`,`phaseId`,`phaseGroup`,`position_x`,`position_y`,`position_z`,`orientation`,`spawntimesecs`,`wander_distance`,`MovementType`) VALUES
(5320629,52669,1,616,5019,1,1,431,0,4424.42,-2082.76,1210.75,5.60251,300,0,0) /* ref 387608 */,
(5320630,52669,1,616,5019,1,1,432,0,4411.36,-2076.39,1210.4,0.349066,300,0,0) /* ref 387719 */,
(5320631,52669,1,616,5019,1,1,425,0,4424.42,-2082.76,1210.75,5.60251,300,0,0) /* ref 387829 */;
