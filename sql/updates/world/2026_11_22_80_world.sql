-- To-do 408: Ashenvale, "Freedom to Ruul" (6482): Ruul Snowhoof (12818) says nothing when the escort ends.
-- What a player sees today: the quest completes at the end of the escort, but Ruul does not speak his thank-you line.
-- Cause: the C++ script npc_ruul_snowhoof calls Talk(0) at waypoint 21, but creature_text has no row for 12818, so nothing is
--   said. The creature also keeps AIName SmartAI with 4 old SmartAI rows (spawn cast 20514, quest-accept event); the C++ ScriptName
--   wins over AIName, so those rows are dead data and are removed.
-- Change: add creature_text group 0 for Ruul (BroadcastText 8265), set AIName empty, delete the SmartAI rows of 12818.
--   Same state as the test server (checked read-only 22-11-2026).
-- Source: Wowhead MoP Classic quest 6482 / npc 12818 (End text); BroadcastText 8265 as in the existing text row on the test server;
--   bot escort run 12-11 (Ruul survives both ambushes, quest completes). The form change is NOT covered here (no source for it).
-- Not applied anywhere. Number 80 is provisional: check that 2026_11_22_80 is free on every mop/* branch before commit.
-- Rollback (state of the live server before this update):
--   DELETE FROM `creature_text` WHERE `CreatureID`=12818;
--   UPDATE `creature_template` SET `AIName`='SmartAI' WHERE `entry`=12818;
--   DELETE FROM `smart_scripts` WHERE `entryorguid`=12818 AND `source_type`=0;
--   INSERT INTO `smart_scripts` VALUES (12818,0,0,0,11,0,100,0,0,0,0,0,0,11,20514,2,0,0,0,0,1,0,0,0,0,0,0,0,0,'Ruul Snowhoof');
--   INSERT INTO `smart_scripts` VALUES (12818,0,1,2,19,0,100,0,6482,0,0,0,0,15,6482,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Ruul Snowhoof');
--   INSERT INTO `smart_scripts` VALUES (12818,0,2,3,61,0,100,0,0,0,0,0,0,28,20514,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Ruul Snowhoof');
--   INSERT INTO `smart_scripts` VALUES (12818,0,3,0,61,0,100,0,0,0,0,0,0,41,2000,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Ruul Snowhoof');

UPDATE `creature_template` SET `AIName`='' WHERE `entry`=12818;
DELETE FROM `smart_scripts` WHERE `entryorguid`=12818 AND `source_type`=0;
DELETE FROM `creature_text` WHERE `CreatureID`=12818;
INSERT INTO `creature_text` (`CreatureID`,`GroupID`,`ID`,`Text`,`Type`,`Language`,`Probability`,`Emote`,`Duration`,`Sound`,`SoundType`,`BroadcastTextId`,`TextRange`,`comment`) VALUES
(12818,0,0,'Thank you for freeing me.  Speak with my sister in Splintertree.  I... I must find a place to rest...',12,0,100,0,0,0,0,8265,0,'Ruul Snowhoof - escort complete');
