-- Western Plaguelands, Andorhal: the scene of The Reckoning 27144 without the camp's own Lady Sylvanas and Koltira beside its
-- actors, Thassarian's camp where each stage of the battle has it, and Lurid's corpse only once the Alliance is gone.
-- Rollback:
--   DELETE FROM `creature` WHERE `guid` IN (3126402,3126403,3126404);
--   UPDATE `creature` SET `phaseId`=0 WHERE `guid` IN (311562,212083,212699,212700,212701,212037);
--   DELETE FROM `phase_area` WHERE `AreaId`=28 AND `PhaseId` IN (171,172,179,180,181);
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=26 AND `SourceEntry`=28 AND `SourceGroup` IN (171,172,179,180,181);
-- Source:
--   Phase.dbc (5.4.8): 259 "Andorhal 01 - Horde/Alliance vs. Scourge", 260 "Andorhal 02 - Horde/Alliance Prep", 261 "Andorhal 03
--     - Horde vs. Alliance", 268 "Andorhal 04H - Val'kyr Attack (H)", 272 "Andorhal 04A - Val'kyr Attack (A)", 269 "Andorhal 05 -
--     Andorhal Event"; spell 84252 "The Reckoning: Force Phase" (aura 261, phase 269) is the scene's own phase, which the camp's
--     Sylvanas 44451 and Koltira 44452 are not part of: the scene summons its own 45111 and 45112 on their spots.
--   Quest texts (5.4.8): The Reckoning 27144 reward "I wouldn't plan on seeing Koltira anytime soon. Now that I have him...";
--     Ace in the Hole 27089 "take a group of them into Alliance-held western Andorhal and hunt down this death knight", its log
--     "Investigate Lurid's body", its reward "This is the body of Lurid ... With Thassarian nowhere to be found, it would seem
--     that the Alliance forces have withdrawn"; Andorhal, Once and For All 27090 "Thassarian's departure from Andorhal"; Alas,
--     Andorhal 27206 (from Thassarian) "Me? I'm going west, into Tirisfal."
--   quest_poi (5.4.8), turn-in points: the Alliance's first battle at Thassarian's sniffed camp (27159 at 1357 -1338, 27162 at
--     1350 -1356; Thassarian 212699 stands at 1347 -1349), its second battle 27197-27205 all at 1382..1393 -1306..-1313, 40 yd
--     north-east: a second camp. Wowhead (MoP Classic) map pins as read by the 1LineAtaTime fork (DeltaTho, a0df4e3b): Thassarian
--     39.8 69.4, Lurid 39.8 69.4 / 40.0 69.6, Lang Loosegrip 40.0 69.2 next to their first-camp pins; Wowhead comments quoted
--     there: Thassarian 44453 "after completing all quests ... as alliance ... Thassarian is gone, only the corpse(!) of his
--     minion Lurid remains", Lurid 45129 "after the final quests (27206/27090) ... Lurid's corpse ... will be found near the Inn".
--   ref_cpp (TDB 4.3.4) has every Andorhal spawn in the sniffer's default phase and no phase_area row for the zone, so it
--     decides none of this.
-- Ours (not decided by a source): the second camp's exact spots (the pins' cells, 6 x 9 yd; z from the fork's terrain reading)
--   and the generic "Quest Zone-Specific" phase ids 171, 172, 179, 180, 181 (Phase.dbc, unused in this zone), the same ids the
--   fork uses and the ones the comments of spell_wpl_reckoning_force_phase name. Only these named NPCs get a phase id; the
--   armies, the val'kyr layer, the inn's townsfolk, their bodies and the Deathguards keep their phasemask (phase_definitions of
--   zone 28, entries 1-3) untouched. A spawn is seen when both its phasemask and its phase id match, and every player mask in
--   the zone holds bit 1, so the two systems do not meet.
--   181 Lady Sylvanas 311562: always, except during the scene (aura 84252)
--   171 Koltira at the camp 212083: until The Reckoning is complete, except during the scene; still there while a quest he ends
--       is in the log
--   172 the first Alliance camp (Thassarian 212699, Lurid 212700, Lang Loosegrip 212701): until any second-battle quest is taken
--   179 the second Alliance camp (3126402-3126404): Alliance from the first second-battle quest until Alas, Andorhal is handed
--       in; Horde from the first second-battle quest until Ace in the Hole is taken
--   180 Lurid's corpse 212037: Horde from Ace in the Hole taken, Alliance from Alas, Andorhal handed in
-- Quest states (condition 47): 74 = taken at any time (in the log, complete or rewarded), 66 = complete or rewarded,
-- 64 = rewarded, 10 = in the log. Condition 47 has no race shortcut, so both factions' quests can share an ElseGroup.
DELETE FROM `creature` WHERE `guid` IN (3126402,3126403,3126404);
INSERT INTO `creature` (`guid`,`id`,`map`,`zoneId`,`areaId`,`spawnMask`,`phaseMask`,`phaseId`,`phaseGroup`,`modelid`,`equipment_id`,`position_x`,`position_y`,`position_z`,`orientation`,`spawntimesecs`,`spawntimesecs_max`,`wander_distance`,`currentwaypoint`,`curhealth`,`curmana`,`MovementType`,`npcflag`,`npcflag2`,`unit_flags`,`unit_flags2`,`dynamicflags`,`ScriptName`,`walk_mode`,`VerifiedBuild`) VALUES
(3126402,44453,0,28,193,1,1,179,0,33911,0,1374.40,-1294.72,57.47,4.11898,60,0,0,0,542430,0,0,0,0,0,0,0,'',0,0), -- Thassarian, second camp
(3126403,44471,0,28,193,1,1,179,0,5231,0,1373.11,-1292.26,57.65,4.20624,300,0,0,0,3048,0,0,0,0,0,0,0,'',0,0), -- Lurid, second camp
(3126404,44467,0,28,193,1,1,179,0,33918,0,1385.20,-1303.27,57.50,2.61799,300,0,0,0,2452,1283,0,0,0,0,0,0,'',0,0); -- Lang Loosegrip, second camp

UPDATE `creature` SET `phaseId`=181 WHERE `guid`=311562 AND `id`=44451;
UPDATE `creature` SET `phaseId`=171 WHERE `guid`=212083 AND `id`=44452;
UPDATE `creature` SET `phaseId`=172 WHERE (`guid`,`id`) IN ((212699,44453),(212700,44471),(212701,44467));
UPDATE `creature` SET `phaseId`=180 WHERE `guid`=212037 AND `id`=45129;

DELETE FROM `phase_area` WHERE `AreaId`=28 AND `PhaseId` IN (171,172,179,180,181);
INSERT INTO `phase_area` (`AreaId`,`PhaseId`,`Comment`) VALUES
(28,171,'Western Plaguelands - Koltira at the Forsaken camp in Andorhal until The Reckoning'),
(28,172,'Western Plaguelands - Thassarian''s first camp in Andorhal until the second battle'),
(28,179,'Western Plaguelands - Thassarian''s second camp in Andorhal during the second battle'),
(28,180,'Western Plaguelands - Lurid''s corpse from Ace in the Hole or Alas, Andorhal'),
(28,181,'Western Plaguelands - Lady Sylvanas in Andorhal outside The Reckoning scene');

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=26 AND `SourceEntry`=28 AND `SourceGroup` IN (171,172,179,180,181);
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(26,181,28,0,0,1,0,84252,0,0,1,0,0,'','Lady Sylvanas - not in The Reckoning scene'),
(26,171,28,0,0,47,0,27144,66,0,1,0,0,'','Koltira (camp) - The Reckoning not complete or rewarded'),
(26,171,28,0,0,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,171,28,0,1,47,0,26920,10,0,0,0,0,'','Koltira (camp) - The Battle for Andorhal 26920 in the log'),
(26,171,28,0,1,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,171,28,0,2,47,0,26921,10,0,0,0,0,'','Koltira (camp) - Scourge First... Alliance Later in the log'),
(26,171,28,0,2,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,171,28,0,3,47,0,26924,10,0,0,0,0,'','Koltira (camp) - Scholomancer (H) in the log'),
(26,171,28,0,3,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,171,28,0,4,47,0,26925,10,0,0,0,0,'','Koltira (camp) - Araj the Summoner (H) in the log'),
(26,171,28,0,4,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,171,28,0,5,47,0,27083,10,0,0,0,0,'','Koltira (camp) - The Battle Resumes! (H) in the log'),
(26,171,28,0,5,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,171,28,0,6,47,0,27084,10,0,0,0,0,'','Koltira (camp) - The Farmers'' Militia in the log'),
(26,171,28,0,6,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,171,28,0,7,47,0,27086,10,0,0,0,0,'','Koltira (camp) - Ashes to Ashes (H) in the log'),
(26,171,28,0,7,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,171,28,0,8,47,0,27117,10,0,0,0,0,'','Koltira (camp) - Brute Strength (H) in the log'),
(26,171,28,0,8,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,171,28,0,9,47,0,28508,10,0,0,0,0,'','Koltira (camp) - The Battle for Andorhal 28508 in the log'),
(26,171,28,0,9,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,171,28,0,10,47,0,28575,10,0,0,0,0,'','Koltira (camp) - Warchief''s Command: Western Plaguelands! in the log'),
(26,171,28,0,10,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,171,28,0,11,47,0,28750,10,0,0,0,0,'','Koltira (camp) - The Battle for Andorhal 28750 in the log'),
(26,171,28,0,11,1,0,84252,0,0,1,0,0,'','Koltira (camp) - not in The Reckoning scene'),
(26,172,28,0,0,47,0,27083,74,0,1,0,0,'','Alliance camp 1 - The Battle Resumes! (H) not taken'),
(26,172,28,0,0,47,0,27084,74,0,1,0,0,'','Alliance camp 1 - The Farmers'' Militia not taken'),
(26,172,28,0,0,47,0,27085,74,0,1,0,0,'','Alliance camp 1 - Supporting the Troops (H) not taken'),
(26,172,28,0,0,47,0,27086,74,0,1,0,0,'','Alliance camp 1 - Ashes to Ashes (H) not taken'),
(26,172,28,0,0,47,0,27087,74,0,1,0,0,'','Alliance camp 1 - Lindsay Ravensun, Revealed not taken'),
(26,172,28,0,0,47,0,27089,74,0,1,0,0,'','Alliance camp 1 - Ace in the Hole not taken'),
(26,172,28,0,0,47,0,27090,74,0,1,0,0,'','Alliance camp 1 - Andorhal, Once and For All not taken'),
(26,172,28,0,0,47,0,27144,74,0,1,0,0,'','Alliance camp 1 - The Reckoning not taken'),
(26,172,28,0,0,47,0,27197,74,0,1,0,0,'','Alliance camp 1 - The Battle Resumes! (A) not taken'),
(26,172,28,0,0,47,0,27198,74,0,1,0,0,'','Alliance camp 1 - Supporting the Troops (A) not taken'),
(26,172,28,0,0,47,0,27199,74,0,1,0,0,'','Alliance camp 1 - Ashes to Ashes (A) not taken'),
(26,172,28,0,0,47,0,27201,74,0,1,0,0,'','Alliance camp 1 - Val''kyr Incursion not taken'),
(26,172,28,0,0,47,0,27202,74,0,1,0,0,'','Alliance camp 1 - Brother Against Brother not taken'),
(26,172,28,0,0,47,0,27204,74,0,1,0,0,'','Alliance camp 1 - Aradne not taken'),
(26,172,28,0,0,47,0,27205,74,0,1,0,0,'','Alliance camp 1 - The Depravity of the Forsaken not taken'),
(26,172,28,0,0,47,0,27206,74,0,1,0,0,'','Alliance camp 1 - Alas, Andorhal not taken'),
(26,179,28,0,0,47,0,27197,74,0,0,0,0,'','Alliance camp 2 - The Battle Resumes! (A) taken'),
(26,179,28,0,0,47,0,27206,64,0,1,0,0,'','Alliance camp 2 - Alas, Andorhal not rewarded'),
(26,179,28,0,1,47,0,27198,74,0,0,0,0,'','Alliance camp 2 - Supporting the Troops (A) taken'),
(26,179,28,0,1,47,0,27206,64,0,1,0,0,'','Alliance camp 2 - Alas, Andorhal not rewarded'),
(26,179,28,0,2,47,0,27199,74,0,0,0,0,'','Alliance camp 2 - Ashes to Ashes (A) taken'),
(26,179,28,0,2,47,0,27206,64,0,1,0,0,'','Alliance camp 2 - Alas, Andorhal not rewarded'),
(26,179,28,0,3,47,0,27201,74,0,0,0,0,'','Alliance camp 2 - Val''kyr Incursion taken'),
(26,179,28,0,3,47,0,27206,64,0,1,0,0,'','Alliance camp 2 - Alas, Andorhal not rewarded'),
(26,179,28,0,4,47,0,27202,74,0,0,0,0,'','Alliance camp 2 - Brother Against Brother taken'),
(26,179,28,0,4,47,0,27206,64,0,1,0,0,'','Alliance camp 2 - Alas, Andorhal not rewarded'),
(26,179,28,0,5,47,0,27204,74,0,0,0,0,'','Alliance camp 2 - Aradne taken'),
(26,179,28,0,5,47,0,27206,64,0,1,0,0,'','Alliance camp 2 - Alas, Andorhal not rewarded'),
(26,179,28,0,6,47,0,27205,74,0,0,0,0,'','Alliance camp 2 - The Depravity of the Forsaken taken'),
(26,179,28,0,6,47,0,27206,64,0,1,0,0,'','Alliance camp 2 - Alas, Andorhal not rewarded'),
(26,179,28,0,7,47,0,27206,10,0,0,0,0,'','Alliance camp 2 - Alas, Andorhal in the log'),
(26,179,28,0,8,47,0,27083,74,0,0,0,0,'','Alliance camp 2 - The Battle Resumes! (H) taken'),
(26,179,28,0,8,47,0,27089,74,0,1,0,0,'','Alliance camp 2 - Ace in the Hole not taken'),
(26,179,28,0,8,47,0,27090,74,0,1,0,0,'','Alliance camp 2 - Andorhal, Once and For All not taken'),
(26,179,28,0,8,47,0,27144,74,0,1,0,0,'','Alliance camp 2 - The Reckoning not taken'),
(26,179,28,0,9,47,0,27084,74,0,0,0,0,'','Alliance camp 2 - The Farmers'' Militia taken'),
(26,179,28,0,9,47,0,27089,74,0,1,0,0,'','Alliance camp 2 - Ace in the Hole not taken'),
(26,179,28,0,9,47,0,27090,74,0,1,0,0,'','Alliance camp 2 - Andorhal, Once and For All not taken'),
(26,179,28,0,9,47,0,27144,74,0,1,0,0,'','Alliance camp 2 - The Reckoning not taken'),
(26,179,28,0,10,47,0,27085,74,0,0,0,0,'','Alliance camp 2 - Supporting the Troops (H) taken'),
(26,179,28,0,10,47,0,27089,74,0,1,0,0,'','Alliance camp 2 - Ace in the Hole not taken'),
(26,179,28,0,10,47,0,27090,74,0,1,0,0,'','Alliance camp 2 - Andorhal, Once and For All not taken'),
(26,179,28,0,10,47,0,27144,74,0,1,0,0,'','Alliance camp 2 - The Reckoning not taken'),
(26,179,28,0,11,47,0,27086,74,0,0,0,0,'','Alliance camp 2 - Ashes to Ashes (H) taken'),
(26,179,28,0,11,47,0,27089,74,0,1,0,0,'','Alliance camp 2 - Ace in the Hole not taken'),
(26,179,28,0,11,47,0,27090,74,0,1,0,0,'','Alliance camp 2 - Andorhal, Once and For All not taken'),
(26,179,28,0,11,47,0,27144,74,0,1,0,0,'','Alliance camp 2 - The Reckoning not taken'),
(26,179,28,0,12,47,0,27087,74,0,0,0,0,'','Alliance camp 2 - Lindsay Ravensun, Revealed taken'),
(26,179,28,0,12,47,0,27089,74,0,1,0,0,'','Alliance camp 2 - Ace in the Hole not taken'),
(26,179,28,0,12,47,0,27090,74,0,1,0,0,'','Alliance camp 2 - Andorhal, Once and For All not taken'),
(26,179,28,0,12,47,0,27144,74,0,1,0,0,'','Alliance camp 2 - The Reckoning not taken'),
(26,180,28,0,0,47,0,27089,74,0,0,0,0,'','Lurid''s corpse - Ace in the Hole taken'),
(26,180,28,0,1,47,0,27090,74,0,0,0,0,'','Lurid''s corpse - Andorhal, Once and For All taken'),
(26,180,28,0,2,47,0,27144,74,0,0,0,0,'','Lurid''s corpse - The Reckoning taken'),
(26,180,28,0,3,47,0,27206,64,0,0,0,0,'','Lurid''s corpse - Alas, Andorhal rewarded');
