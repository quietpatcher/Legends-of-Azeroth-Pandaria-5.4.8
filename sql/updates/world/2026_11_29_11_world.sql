-- Rollback:
--   DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=39594;
--   UPDATE `creature_template` SET `AIName`='' WHERE `entry`=39594;
-- Source: Thrall 39594 at the Gallywix Docks (quest 25251 Final Confrontation). His template lists the spells 74019, 74023, 74020 and
--   74021 (sniffed, build 15595); the Legion 7.3.5 world dump casts them in combat on these timers. He had no script and used none of them.
-- Change: SmartAI with the four combat casts. His lines after the fight (creature_text groups 0-3) are spoken from the script of
--   Trade Prince Gallywix 39582.
UPDATE `creature_template` SET `AIName`='SmartAI' WHERE `entry`=39594;
DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=39594;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(39594,0,0,0,0,0,100,0,5000,5000,20000,20000,0,11,74019,0,0,0,0,0,2,0,0,0,0,0,0,0,0,'Thrall - In Combat - Cast 74019'),
(39594,0,1,0,0,0,100,0,10000,10000,20000,20000,0,11,74023,0,0,0,0,0,2,0,0,0,0,0,0,0,0,'Thrall - In Combat - Cast 74023'),
(39594,0,2,0,0,0,100,0,15000,15000,20000,20000,0,11,74020,0,0,0,0,0,2,0,0,0,0,0,0,0,0,'Thrall - In Combat - Cast 74020'),
(39594,0,3,0,0,0,100,0,17000,17000,20000,20000,0,11,74021,0,0,0,0,0,2,0,0,0,0,0,0,0,0,'Thrall - In Combat - Cast 74021');
