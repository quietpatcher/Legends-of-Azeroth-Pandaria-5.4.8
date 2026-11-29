-- Rollback: rollback_2026_11_24_31_world.sql (deletes the Sully vehicle rows 55286 ids 19-21 and the Data-based credit lists, restores the closest-player 30 yd credit lists 5534900, 5535000, 5535100 of 2026_11_24_30_world.sql).
-- To-do 130: Fire From the Sully scene (quest 29725, Sully vehicle 55286): shrine scouting credits 55349/55350/55351 never reached the rider.
-- Cause: the credit lists of the shrine triggers (5534900, 5535000, 5535100) picked the player with SMART_TARGET_CLOSEST_PLAYER 30 yd around the trigger,
-- but the rider's own position stays near the camp while the vehicle is driven (found with 100 yd / 8 yd probes: found at 100 yd, not at 30 yd, with the vehicle
-- 19.6 yd from the trigger). Fix: the trigger lists send Data 20/21/22 to the Sully vehicle, and the vehicle gives the credit to its charmer
-- (SMART_TARGET_OWNER_OR_SUMMONER, the same target the failsafe teleport 5528601 already uses successfully).
-- Source: Spell.dbc 103531/103532/103533 (Southeastern/Southwestern/Northern Credit), quest_objective 264487-264489 (objects 55349-55351); core SmartScript target 21/23 code.
-- Requires 2026_11_24_30_world.sql (shrine trigger lists).
DELETE FROM `smart_scripts` WHERE `source_type`=9 AND `entryorguid` IN (5534900,5535000,5535100) AND `id`=0;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(5534900,9,0,0,0,0,100,0,0,0,0,0,0,45,20,1,0,0,0,0,19,55286,250,0,0,0,0,0,0,'Sully SE Credit timed - Data 20/1 to the Sully vehicle (it gives credit 55349)'),
(5535000,9,0,0,0,0,100,0,0,0,0,0,0,45,21,1,0,0,0,0,19,55286,250,0,0,0,0,0,0,'Sully SW Credit timed - Data 21/1 to the Sully vehicle (it gives credit 55350)'),
(5535100,9,0,0,0,0,100,0,0,0,0,0,0,45,22,1,0,0,0,0,19,55286,250,0,0,0,0,0,0,'Sully N Credit timed - Data 22/1 to the Sully vehicle (it gives credit 55351)');
DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=55286 AND `id` IN (19,20,21);
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(55286,0,19,0,38,0,100,0,20,1,0,0,0,33,55349,0,0,0,0,0,23,0,0,0,0,0,0,0,0,'Sully (vehicle) - On Data 20/1 (SE shrine) - Credit 55349 to the rider'),
(55286,0,20,0,38,0,100,0,21,1,0,0,0,33,55350,0,0,0,0,0,23,0,0,0,0,0,0,0,0,'Sully (vehicle) - On Data 21/1 (SW shrine) - Credit 55350 to the rider'),
(55286,0,21,0,38,0,100,0,22,1,0,0,0,33,55351,0,0,0,0,0,23,0,0,0,0,0,0,0,0,'Sully (vehicle) - On Data 22/1 (N shrine) - Credit 55351 to the rider');
