-- Rollback: DELETE FROM `smart_scripts` WHERE `entryorguid`=52845 AND `source_type`=0 AND `id`=0; UPDATE `creature_template` SET `AIName`='' WHERE `entry`=52845;
-- Source: quest 29198 The Sanctuary Must Not Fall (objective 0: kill credit 52845 "Protect Malfurion"). Cataclysm 4.3 quest text "Stand by Malfurion as he resurrects Malorne";
-- LegionCore 7.3.5 world data (reference only, not a 5.4.8 sniff) gives Malfurion Stormrage 52845 one SmartAI row: every 10 s, kill credit 52845 to every player within 10 yd.
-- Without it the objective can never be completed (no script, no spell and no C++ script grants credit 52845). Interim step: the scripted scene replaces this row.
UPDATE `creature_template` SET `AIName`='SmartAI' WHERE `entry`=52845;
DELETE FROM `smart_scripts` WHERE `entryorguid`=52845 AND `source_type`=0 AND `id`=0;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(52845,0,0,0,60,0,100,0,1000,1000,10000,10000,0,33,52845,0,0,0,0,0,17,0,10,0,0,0,0,0,0,'Malfurion Stormrage - On Update - Quest Credit ''The Sanctuary Must Not Fall'' (players within 10 yd)');
