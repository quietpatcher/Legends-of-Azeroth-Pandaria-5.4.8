-- Domination Point Lumber (GO 216177, Krasarang Wilds, quest 32139 "Stacked!"): using the planks casts spell 133818, whose only
-- effect is a dummy, so nothing gave kill credit for "Stack 'Em High! Quest Credit (Bunny)" 67909 (objective 269536) and the
-- quest stayed at 0/9 after using a plank.
-- Fix: SmartGameObjectAI on the GO with on-state-change (event 70, state 2) kill credit for the invoker.
-- Source: Legion 7.3.5 world dump: gameobject_template 216177 (AIName SmartGameObjectAI, Data10 133818) and smart_scripts
-- 216177/1/0 (event 70 param1 2 -> action 33 credit 67909, target 7); same pattern as other goober quest GOs on dev.
-- Rollback: rollback_sync144db.sql (section 2026_11_27_89)

UPDATE `gameobject_template` SET `AIName` = 'SmartGameObjectAI' WHERE `entry` = 216177 AND `AIName` = '';
DELETE FROM `smart_scripts` WHERE `entryorguid` = 216177 AND `source_type` = 1;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(216177,1,0,0,70,0,100,0,2,0,0,0,0,33,67909,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Domination Point Lumber - On GO State Change - Kill Credit');
