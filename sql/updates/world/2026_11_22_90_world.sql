-- To-do 405 (SmartAI check on mobs, lint 22-11): three creature types whose retail combat abilities are missing in our world DB.
-- Lint (dev world, read-only, 22-11 16:00): spawned creatures without C++ script and without any cast in our smart_scripts while
-- ref_cpp / ref_sf / ref_alex cast something: 363 entries, of which 43 pass the mob filter (npcflag 0, attackable, no trigger).
-- 40 of those 43 were already triaged (internal notes) or are quest scenes /
-- friendly NPCs / covered by a C++ spell script; see state/sqlfix_405/triage_20261122.md. These three are the ones left to port:
--   40417 Charscale Invoker (Ruby Sanctum, map 724, 9 spawns): no AI at all. Scorch + Flame Wave.
--   40419 Charscale Assaulter (Ruby Sanctum, map 724, 11 spawns): no AI at all. Cleave + Shockwave.
--   27405 Onslaught Footman (Dragonblight, 9 spawns): our summon/say/attack scene rows stay as they are; the combat buff is appended.
-- Source: Wowhead MoP Classic abilities tab (22-11): 40417 = 75412 Scorch, 75413 Flame Wave, 75416 Rally;
--   40419 = 15284 Cleave, 75416 Rally, 75417 Shockwave; 27405 = 50713 Unrelenting Onslaught.
--   Timers from ref_cpp (Cataclysm Preservation, sniff based). ref_cpp uses 75419 (Scorch) and 75418 (Shockwave), which are NOT in the
--   5.4.8 Spell.dbc; the 5.4.8 ids from Wowhead (75412, 75417) are used instead. Rally 75416 is left out: no reference gives a timer.
-- Checks: every spell exists in the 5.4.8 Spell.dbc with real effects (75412 school damage, 75413 damage+knockback+slow, 15284 weapon
--   damage, 75417 cone damage+stun, 50713 aura 13 damage done); no C++ script for 40417/40419/27405 in src (grep); 40417/40419 had
--   no smart_scripts rows; 27405 keeps ids 0-4 byte for byte.
-- NOT applied anywhere, not seen in game (dev was in the sync123b bundle window).
-- Rollback:
--   DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid` IN (40417,40419);
--   DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=27405 AND `id`=5;
--   UPDATE `creature_template` SET `AIName`='' WHERE `entry` IN (40417,40419);

UPDATE `creature_template` SET `AIName`='SmartAI' WHERE `entry` IN (40417,40419) AND `ScriptName`='';

DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid` IN (40417,40419);
DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=27405 AND `id`=5;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(40417,0,0,0,0,0,100,0,6000,6000,8000,8000,0,11,75412,0,0,0,0,0,2,0,0,0,0,0,0,0,0,'Charscale Invoker - In Combat - Cast ''Scorch'''),
(40417,0,1,0,0,0,100,0,10000,10000,20000,20000,0,11,75413,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Charscale Invoker - In Combat - Cast ''Flame Wave'''),
(40419,0,0,0,0,0,100,0,6000,6000,7000,7000,0,11,15284,0,0,0,0,0,2,0,0,0,0,0,0,0,0,'Charscale Assaulter - In Combat - Cast ''Cleave'''),
(40419,0,1,0,0,0,100,0,14000,14000,14000,14000,0,11,75417,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Charscale Assaulter - In Combat - Cast ''Shockwave'''),
(27405,0,5,0,0,0,100,0,2000,2000,28000,28000,0,11,50713,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Onslaught Footman - In Combat - Cast ''Unrelenting Onslaught''');

-- Part 2: two scripts that miss one row of the reference (lint 'fewer casts', 55 of 76 never reviewed; these two checked by hand).
--   25464 Bloodspore Moth (Sholazar Basin, 29 spawns): Pollen 45610 in combat (Wowhead MoP Classic lists only Pollen; timer from
--     ref_cpp row 5). Our Wing Buffet row 0 stays. The ref_cpp quest rows (store/send target to Bloodspore Firestarter/Harvester) are
--     not ported.
--   39317 Northwatch Scout (Southern Barrens, 31 spawns): re-apply its Stealth look (58506, aura 312) after an evade, as ref_cpp row 2;
--     our respawn row 0 already adds the same aura (Wowhead MoP Classic: Shoot, Stealth, Fan of Knives, all present).
-- Rollback (part 2):
--   DELETE FROM `smart_scripts` WHERE `source_type`=0 AND ((`entryorguid`=25464 AND `id`=1) OR (`entryorguid`=39317 AND `id`=3));
DELETE FROM `smart_scripts` WHERE `source_type`=0 AND ((`entryorguid`=25464 AND `id`=1) OR (`entryorguid`=39317 AND `id`=3));
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(25464,0,1,0,0,0,100,0,10000,15000,20000,30000,0,11,45610,0,0,0,0,0,2,0,0,0,0,0,0,0,0,'Bloodspore Moth - In Combat - Cast ''Pollen'''),
(39317,0,3,0,7,0,100,0,0,0,0,0,0,75,58506,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Northwatch Scout - On Evade - Add Aura ''Stealth''');
