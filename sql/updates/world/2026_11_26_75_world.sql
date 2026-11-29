-- Rollback: rollback_2026_11_26_75_world.sql (Sully 55408 row 7 back to running list 5540803 directly; Sully rows 8-10, Amber 55405 rows 3-8 and list 5540805 removed).
-- SI:7 Take No Prisoners (29727): make the start of stage A and the clean-up of a failed scene reliable.
-- Problem (dev player-path runs 26-11): in one of two runs no stage-A guards appeared (Sully stood idle after "Shoot all the guards"), and the failed scene left a Sully behind
--     that spoke the stage lines a second time in the next run. The only trigger for stage A was one Data 4/1 sent by Amber to the closest creature 55408 (target 19);
--     if that single message is lost or reaches another Sully nothing else starts the stage, and nothing removes a Sully whose Amber is gone (logout, vehicle exit, reload).
-- (1) Stage A start. Data 4/1 now only adds 1 to Sully's counter 4; Sully's counter row (event 77, once) starts the stage-A list 5540803. A timer on Sully himself (13 s after he
--     is summoned, the scene sends Data 4/1 10 s after his summon) adds the same 1 if Data 4/1 never arrived. Whichever comes first starts the stage once; the late one
--     only raises the counter to 2 and starts nothing. Order and timing of a normal scene are unchanged (retail: Sully shows up, Amber gives the order, the guards appear).
-- (2) Clean-up at a new scene. 20 s after Amber's vehicle is summoned (after her rifle teleport to the perch, before Sully is summoned) she sends Data 9 to every
--     Sully, stage guard, barrel, wandering guard, charge guard and Vanguard orc within 400 yd (the same Data 9 the 15-min failsafe uses). These are plain event rows chained
--     with link events, NOT a timed action list: starting a timed action list replaces the one that is running, and Amber's scene list 5540500 is still running at 20 s. A Sully left over from a
--     scene that ended without clean-up is removed before the new one exists, so no scene can count the kills of another or say its lines twice.
-- (3) Self clean-up of Sully. 15.5 min after he is summoned (the Amber failsafe fires at 15 min) Sully sends Data 9 to his own guards, barrels and orcs and despawns himself
--     (list 5540805, no credit), so a scene whose Amber vanished does not leave anything standing.
-- Limits: Data 9 is handled by the SmartAI rows of the receiver, so a creature whose script was loaded before these rows existed keeps its old rows (Data 9 itself exists on all of them since
--     the first version of the scene); a worldserver restart removes anything left. Two players in the scene at the same time were never supported (Data and failsafe use ranges around the perch).
-- Source: dev player-path runs 26-11 (run 1 without guards, run 2 with doubled Sully lines); SmartScript.cpp SMART_EVENT_COUNTER_SET (fires when the counter has the value),
--     SMART_EVENT_UPDATE with SMART_EVENT_FLAG_NOT_REPEATABLE (same timer type as the Amber failsafe row 2), SMART_ACTION_SET_COUNTER (adds the value, reset 0).
DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=55408 AND `id` IN (8, 9, 10);
DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=55405 AND `id` IN (3, 4, 5, 6, 7, 8);
DELETE FROM `smart_scripts` WHERE `source_type`=9 AND `entryorguid`=5540805;
UPDATE `smart_scripts` SET `action_type`=63, `action_param1`=4, `action_param2`=1, `action_param3`=0, `comment`='Sully - On Data 4/1 (Amber ready on the perch) - Add 1 to counter 4 (starts stage A once)'
  WHERE `source_type`=0 AND `entryorguid`=55408 AND `id`=7;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(55408,0,8,0,77,0,100,1,4,1,0,0,0,80,5540803,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Sully - Counter 4 = 1 (Data 4/1 or fallback timer) - Stage A: summon the guards'),
(55408,0,9,0,60,0,100,1,13000,13000,0,0,0,63,4,1,0,0,0,0,1,0,0,0,0,0,0,0,0,'Sully - 13 s after summon (fallback if Data 4/1 never came) - Add 1 to counter 4'),
(55408,0,10,0,60,0,100,1,930000,930000,0,0,0,80,5540805,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Sully - 15.5 min after summon (failsafe, no credit) - Clean up the scene and despawn'),
(55405,0,3,4,60,0,100,1,20000,20000,0,0,0,45,9,1,0,0,0,0,9,55408,0,400,0,0,0,0,0,'Amber (vehicle) - 20 s after summon (on the perch, before Sully) - Despawn leftover Sully'),
(55405,0,4,5,61,0,100,0,0,0,0,0,0,45,9,1,0,0,0,0,9,55411,0,400,0,0,0,0,0,'Amber (vehicle) - linked - Despawn leftover idle guards'),
(55405,0,5,6,61,0,100,0,0,0,0,0,0,45,9,1,0,0,0,0,9,55484,0,400,0,0,0,0,0,'Amber (vehicle) - linked - Despawn leftover wander guards'),
(55405,0,6,7,61,0,100,0,0,0,0,0,0,45,9,1,0,0,0,0,9,55473,0,400,0,0,0,0,0,'Amber (vehicle) - linked - Despawn leftover charge guards'),
(55405,0,7,8,61,0,100,0,0,0,0,0,0,45,9,1,0,0,0,0,9,55410,0,400,0,0,0,0,0,'Amber (vehicle) - linked - Despawn leftover barrels'),
(55405,0,8,0,61,0,100,0,0,0,0,0,0,45,9,1,0,0,0,0,9,55498,0,400,0,0,0,0,0,'Amber (vehicle) - linked - Despawn leftover Vanguard'),
(5540805,9,0,0,0,0,100,0,0,0,0,0,0,45,9,1,0,0,0,0,9,55411,0,400,0,0,0,0,0,'Sully failsafe - Despawn idle guards'),
(5540805,9,1,0,0,0,100,0,0,0,0,0,0,45,9,1,0,0,0,0,9,55484,0,400,0,0,0,0,0,'Sully failsafe - Despawn wander guards'),
(5540805,9,2,0,0,0,100,0,0,0,0,0,0,45,9,1,0,0,0,0,9,55473,0,400,0,0,0,0,0,'Sully failsafe - Despawn charge guards'),
(5540805,9,3,0,0,0,100,0,0,0,0,0,0,45,9,1,0,0,0,0,9,55410,0,400,0,0,0,0,0,'Sully failsafe - Despawn barrels'),
(5540805,9,4,0,0,0,100,0,0,0,0,0,0,45,9,1,0,0,0,0,9,55498,0,400,0,0,0,0,0,'Sully failsafe - Despawn Vanguard'),
(5540805,9,5,0,0,0,100,0,1000,1000,0,0,0,41,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Sully failsafe - Despawn Sully');
