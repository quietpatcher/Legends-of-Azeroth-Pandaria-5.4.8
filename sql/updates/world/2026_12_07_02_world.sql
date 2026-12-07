-- DB/Quests: quest 29437 "The Fallen Guardian": Alysra yells and turns hostile 3.5 s later, warns before Living Flame, and every player in range gets the kill credit. Corrects the first version of her script (update 2026_12_06_93).
-- Rollback:
--   DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=54314 AND `id` IN (2,3,4,7,9,19,20);
--   DELETE FROM `creature_text` WHERE `CreatureID`=54314 AND `GroupID`=1;
--   INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
--   (54314,0,2,3,61,0,100,0,0,0,0,0,2,14,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - Linked To Id 1 - Set Hostile Faction'),
--   (54314,0,3,4,61,0,100,0,0,0,0,0,1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - Linked To Id 2 - Yell Line 0'),
--   (54314,0,4,0,61,0,100,0,0,0,0,0,49,0,0,0,0,0,0,7,0,0,0,0,0,0,0,'Alysra - Linked To Id 3 - Attack Invoker'),
--   (54314,0,7,0,0,0,100,0,2000,2000,8000,8000,11,101325,0,0,0,0,0,2,0,0,0,0,0,0,0,'Alysra - In Combat - Cast Living Firebolt'),
--   (54314,0,9,0,0,0,100,0,10000,10000,20000,20000,11,101321,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - In Combat - Cast Living Flame');
-- Source: Legion 7.3.5 core world data (SmartAI of Alysra 54314, comparison material): on gossip select she says her line with a 3500 ms wait, closes the gossip and only
--   when that text is over sets faction 14 and starts the attack; Living Firebolt every 5 s, Living Flame every 15 s followed by creature text group 1 "Alysra takes a deep
--   breath. Get behind cover!" (type 41, broadcast text 52980); on respawn she gets her normal faction back. Warcraft Wiki / Wowpedia quest page: "Alysra will turn hostile while
--   saying" the line, her notable ability is Living Flame with the get-behind-cover prompt, and "You can get credit for the quest by merely watching someone else complete it".
--   Open-source issue tracker entry for the quest (TrinityCore 14526) lists the same lines and sounds. Video of the fight (YouTube binha9fJ314) shows the yell before the
--   selection ring turns red and repeated deep-breath prompts, it ends at her death.
-- Not sourced: the 40 yard credit radius, the Chaotic Growth timer (spell is in her client template, absent from the Legion script and the wiki), the scene timings and positions
--   after her death (see update 2026_12_06_93; no source has them), the attack target after the delay (closest player within 50 yards, the plain invoker is not available after a text-over event).
DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=54314 AND `id` IN (2,3,4,7,9,19,20);
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(54314,0,2,0,61,0,100,0,0,0,0,0,1,0,3500,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - Linked To Id 1 - Yell Line 0 (wait 3.5 s)'),
(54314,0,3,4,52,0,100,0,0,54314,0,0,2,14,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - On Text 0 Over - Set Hostile Faction'),
(54314,0,4,0,61,0,100,0,0,0,0,0,49,0,0,0,0,0,0,21,50,0,0,0,0,0,0,'Alysra - Linked To Id 3 - Attack Closest Player'),
(54314,0,7,0,0,0,100,0,5000,5000,5000,5000,11,101325,0,0,0,0,0,2,0,0,0,0,0,0,0,'Alysra - In Combat - Cast Living Firebolt'),
(54314,0,9,19,0,0,100,0,15000,15000,15000,15000,11,101321,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - In Combat - Cast Living Flame'),
(54314,0,19,0,61,0,100,0,0,0,0,0,1,1,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - Linked To Id 9 - Say Deep Breath Warning'),
(54314,0,20,0,6,0,100,0,0,0,0,0,33,54314,0,0,0,0,0,17,0,40,0,0,0,0,0,'Alysra - On Death - Kill Credit To Players In Range');

DELETE FROM `creature_text` WHERE `CreatureID`=54314 AND `GroupID`=1;
INSERT INTO `creature_text` (`CreatureID`,`GroupID`,`ID`,`Text`,`Type`,`Language`,`Probability`,`Emote`,`Duration`,`Sound`,`SoundType`,`BroadcastTextId`,`TextRange`,`comment`) VALUES
(54314,1,0,'Alysra takes a deep breath. Get behind cover!',41,0,100,0,0,0,0,52980,0,'Alysra - Living Flame warning');
