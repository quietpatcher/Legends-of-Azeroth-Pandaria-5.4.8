-- Rollback of bundle sync198 (database only): values and rows as on prod before the bundle (16-12-2026). Then a worldserver restart.
-- Magtheridon 92038, Caylee Dak, Vindicator Kaan
UPDATE `creature` SET `MovementType`=1,`wander_distance`=5 WHERE `guid`=92038 AND `id`=21174;
UPDATE `creature` SET `position_x`=-1658.85,`position_y`=5725.71,`position_z`=130.598,`orientation`=3.25265 WHERE `guid`=126499 AND `id`=24727;
UPDATE `creature` SET `position_x`=-1804.42,`position_y`=5608.02,`position_z`=130.812,`orientation`=1.26175 WHERE `guid`=126634 AND `id`=23271;
-- Tekla escort (quest 25189)
DELETE FROM `smart_scripts` WHERE `entryorguid` IN (-253749,-253489) AND `source_type`=0;
DELETE FROM `waypoints` WHERE `entry` IN (393250,393251);
DELETE FROM `creature_text` WHERE `CreatureID` IN (39325,39326);
DELETE FROM `quest_objective` WHERE `questId`=25189 AND `id`=289861;
UPDATE `creature_template` SET `AIName`='',`ScriptName`='npc_watershed_patrol' WHERE `entry`=39325;
UPDATE `creature_addon` SET `auras`='49414' WHERE `guid`=253749;
UPDATE `quest_offer_reward` SET `Emote1`=0 WHERE `ID`=25189;
-- Goblin Escape Pods
UPDATE `creature_template` SET `AIName`='' WHERE `entry`=36600;
DELETE FROM `smart_scripts` WHERE `entryorguid`=36600 AND `source_type`=0;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceEntry`=195188 AND `SourceId`=1;
DELETE FROM `creature_text` WHERE `CreatureID`=34748 AND `GroupID`=7;
DELETE FROM `spell_area` WHERE `spell`=67433 AND `area`=4720;
DELETE FROM `smart_scripts` WHERE `entryorguid`=195188 AND `source_type`=1;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(195188,1,0,1,70,0,100,0,2,0,0,0,0,33,34748,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Goblin Escape Pod'),
(195188,1,1,0,61,0,100,0,0,0,0,0,0,12,35649,1,30000,0,0,0,1,0,0,0,0,0,0,0,0,'Goblin Escape Pod');
DELETE FROM `updates` WHERE `name` IN ('2026_11_15_04_world.sql','2026_11_15_20_world.sql','2026_12_23_00_world.sql','2026_12_23_01_world.sql');
