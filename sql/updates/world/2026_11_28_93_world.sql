-- Rollback:
--   DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=39199;
--   UPDATE `creature_template` SET `AIName`='' WHERE `entry`=39199;
--   DELETE FROM `creature` WHERE `guid`=570485;
--   INSERT INTO `creature` VALUES (570485,39199,648,4720,4924,1,16384,0,0,29977,0,1781.03,1983.23,173.117,0,300,0,0,0,198,0,0,0,0,0,0,0,'',0,0);
-- Source: quest 25110 reward spell 73604 (5.4.8 SpellEffect.dbc: effect 160 force-casts 73603, effect 28 summon of entry 39199 with
--   SummonProperties 2989, category ALLY; effect 160 also applies 73607 -> 73631). Assistant Greely 39199 is therefore a personal summon
--   made when 25110 is rewarded, not a static spawn: Wowhead lists no location for npc 39199; Cataclysm Preservation sniff DB has the
--   template + quest relations but no spawn row for 39199; the only static Greely in the Gallywix Labor Mine is 38124 (phase id 183 = our mask 16384).
--   The imported spawn guid 570485 (39199 on top of 38124, same spot, mask 16384) makes the click resolve to 39199 (no 25109 end).
--   Legion 7.3.5 world dump: 39199 has SmartAI (say on init, drink 73605 on reset, say on 25122/25123/25125) and no spawn.
-- Change: remove spawn 570485; give template 39199 SmartAI with the sniffed behaviour (creature_text groups 0-3 already exist).
DELETE FROM `creature_addon` WHERE `guid`=570485;
DELETE FROM `creature` WHERE `guid`=570485 AND `id`=39199;
UPDATE `creature_template` SET `AIName`='SmartAI' WHERE `entry`=39199;
DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=39199;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(39199,0,0,0,37,0,100,0,0,0,0,0,0,1,0,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Assistant Greely - On AI Init - Say Line 0'),
(39199,0,1,0,25,0,100,0,0,0,0,0,0,11,73605,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Assistant Greely - On Reset - Cast Kaja''Cola Zero-One'),
(39199,0,2,0,19,0,100,0,25122,0,0,0,0,1,1,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Assistant Greely - On Quest 25122 Accepted - Say Line 1'),
(39199,0,3,0,20,0,100,0,25123,0,0,0,0,1,2,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Assistant Greely - On Quest 25123 Rewarded - Say Line 2'),
(39199,0,4,0,19,0,100,0,25125,0,0,0,0,1,3,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Assistant Greely - On Quest 25125 Accepted - Say Line 3');
