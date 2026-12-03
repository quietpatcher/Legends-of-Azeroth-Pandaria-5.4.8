-- Mount Hyjal, Firelands invasion chain 29195 > 29196 > 29197 > 29198: one phase per quest step (426, 433, 431, 432, 425).
-- Rollback:
-- DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=26 AND `SourceEntry`=616 AND `SourceGroup` IN (433,431,432,425);
-- DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=26 AND `SourceEntry`=616 AND `SourceGroup`=426 AND `ConditionTypeOrReference`=47;
-- DELETE FROM `phase_area` WHERE `AreaId`=616 AND `PhaseId` IN (433,431,432,425);
-- DELETE FROM `creature_addon` WHERE `guid` IN (5320623,5320624,5320625);
-- DELETE FROM `creature` WHERE `guid` BETWEEN 5320623 AND 5320628;
-- UPDATE `creature` SET `phaseId`=0, `phaseGroup`=609 WHERE `guid` IN (293589,293590,293591,293592,293595,293646,293654,293670,293673,293713,293715,293716,293738,295373,295456,295493,295494,295563,295671,295750,295764,295768,298266,298267,298269,298270,298274,298275,298278,298279,298280,298282,298283,298286,298264,293578,293579,293580,293628,293629,293630,293631,293632,293684,293686,293687,293688,293689,293691,293692,298355,293599,293605,293607,293608,293611,293612,293616,293617,293618,293619,293639,293677,293682,293683,293719,293720,293752,293771,295066,295067,295068,295069,297320,297321,298070,298071,298147,298174,298176,298207,298221,298321,298375,298579,298619,298632,298692,298719,304256,356238);
-- UPDATE `gameobject` SET `phaseId`=0, `phaseGroup`=609 WHERE `guid` IN (180060,180219);
-- Source: Cataclysm 4.3.4 sniff world (Cataclysm Preservation): every spawn of the invasion carries one PhaseId; the content of each phase matches one quest step.
--   426: Nordune Ridge with Hamuul 52838 (starts 29195), Malfurion, Charred Invaders 52853, troopers, ritualists, controller 52967 and the portal 208900; Hamuul in Nordrassil.
--   433: the Ridge without invaders, with Leyara 52863 (kill credit of 29195), Hamuul in Bear Form and Malfurion (ends 29195).
--   431: Hamuul and Malfurion (starts 29196) on the Ridge; Elderlimb, Thisalee, Tholo and Anren in the field with Raging Invaders (29197).
--   432: Hamuul (ends 29197, starts 29198) and Malfurion (Nature Channeling, ends 29198) at the Sanctuary, the field druids back, 26 Raging Invaders.
--   425: the daily hub (vendors 53840-53844, Ystelle, Spirit of Malorne, Fire Portal 208901) after 29198 (retail reward spell 81040 "Update Zone Auras and Phase Shift").
-- 5.4.8 Phase.dbc has 425/426/431/432/433 and PhaseXPhaseGroup 609 = {425,426,431,432,433}. The sniff carries no rule for the switch itself, so the
-- borders are derived from the quest roles above: 426 while 29195 is not taken or in progress, 433 while it is complete, 431 from its reward until 29197
-- is complete, 432 until 29198 is rewarded, 425 after that.
-- Every phase keeps the existing gate (level 85 and 25372 Aessina's Miracle rewarded); phase 194 and its conditions are not touched.
-- Spawns that stand in several phases in the sniff (Matoclaw, Mylune, vendors Inoho and Nenduil, Defenders, later 4.2 content) keep phaseGroup 609.
-- Elderlimb 293688 at the Sanctuary goes to 432 (in 425 the sniff hides him behind aura 89303 Generic Quest Invisibility 28; in 431 he stands in the field).
-- New spawns from the sniff (ref guid in the row comment): Hamuul and Malfurion for 432, 433 and 431. phase_area has no reload: needs a worldserver restart.

DELETE FROM `phase_area` WHERE `AreaId`=616 AND `PhaseId` IN (433,431,432,425);
INSERT INTO `phase_area` (`AreaId`,`PhaseId`,`Comment`) VALUES
(616,433,'Mount Hyjal - Firelands Invasion: A Ritual of Flame complete'),
(616,431,'Mount Hyjal - Firelands Invasion: To the Sanctuary! / Caught Unawares'),
(616,432,'Mount Hyjal - Firelands Invasion: The Sanctuary Must Not Fall'),
(616,425,'Mount Hyjal - Firelands Invasion: Sanctuary of Malorne hub');

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=26 AND `SourceEntry`=616 AND `SourceGroup` IN (433,431,432,425);
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=26 AND `SourceEntry`=616 AND `SourceGroup`=426 AND `ConditionTypeOrReference`=47;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(26,426,616,0,0,47,0,29195,41,0,0,0,0,'','Malorne: phase 426 while A Ritual of Flame is not taken, in progress or failed'),
(26,433,616,0,0,27,0,85,3,0,0,0,0,'','Malorne: phase 433 at level 85 or higher'),
(26,433,616,0,0,8,0,25372,0,0,0,0,0,'','Malorne: phase 433 once Aessina''s Miracle is rewarded'),
(26,433,616,0,0,47,0,29195,2,0,0,0,0,'','Malorne: phase 433 while A Ritual of Flame is complete'),
(26,431,616,0,0,27,0,85,3,0,0,0,0,'','Malorne: phase 431 at level 85 or higher'),
(26,431,616,0,0,8,0,25372,0,0,0,0,0,'','Malorne: phase 431 once Aessina''s Miracle is rewarded'),
(26,431,616,0,0,8,0,29195,0,0,0,0,0,'','Malorne: phase 431 once A Ritual of Flame is rewarded'),
(26,431,616,0,0,47,0,29197,41,0,0,0,0,'','Malorne: phase 431 while Caught Unawares is not taken, in progress or failed'),
(26,432,616,0,0,27,0,85,3,0,0,0,0,'','Malorne: phase 432 at level 85 or higher'),
(26,432,616,0,0,8,0,25372,0,0,0,0,0,'','Malorne: phase 432 once Aessina''s Miracle is rewarded'),
(26,432,616,0,0,47,0,29197,66,0,0,0,0,'','Malorne: phase 432 once Caught Unawares is complete or rewarded'),
(26,432,616,0,0,8,0,29198,0,0,1,0,0,'','Malorne: phase 432 while The Sanctuary Must Not Fall is not rewarded'),
(26,425,616,0,0,27,0,85,3,0,0,0,0,'','Malorne: phase 425 at level 85 or higher'),
(26,425,616,0,0,8,0,25372,0,0,0,0,0,'','Malorne: phase 425 once Aessina''s Miracle is rewarded'),
(26,425,616,0,0,8,0,29198,0,0,0,0,0,'','Malorne: phase 425 once The Sanctuary Must Not Fall is rewarded');

-- 426: the ritual on Nordune Ridge and Hamuul in Nordrassil (34 spawns) and the Portal to the Firelands
UPDATE `creature` SET `phaseId`=426, `phaseGroup`=0 WHERE `guid` IN (293589,293590,293591,293592,293595,293646,293654,293670,293673,293713,293715,293716,293738,295373,295456,295493,295494,295563,295671,295750,295764,295768,298266,298267,298269,298270,298274,298275,298278,298279,298280,298282,298283,298286);
UPDATE `gameobject` SET `phaseId`=426, `phaseGroup`=0 WHERE `guid`=180060;
-- 433: Leyara
UPDATE `creature` SET `phaseId`=433, `phaseGroup`=0 WHERE `guid`=298264;
-- 431: Druid Combat Circle, Tholo and Anren in the field
UPDATE `creature` SET `phaseId`=431, `phaseGroup`=0 WHERE `guid` IN (293578,293579,293580);
-- 432: the Sanctuary under attack
UPDATE `creature` SET `phaseId`=432, `phaseGroup`=0 WHERE `guid` IN (293628,293629,293630,293631,293632,293684,293686,293687,293688,293689,293691,293692,298355);
-- 425: the hub after the chain, with Hamuul 293611 and Malfurion 293612
UPDATE `creature` SET `phaseId`=425, `phaseGroup`=0 WHERE `guid` IN (293599,293605,293607,293608,293611,293612,293616,293617,293618,293619,293639,293677,293682,293683,293719,293720,293752,293771,295066,295067,295068,295069,297320,297321,298070,298071,298147,298174,298176,298207,298221,298321,298375,298579,298619,298632,298692,298719,304256,356238);
UPDATE `gameobject` SET `phaseId`=425, `phaseGroup`=0 WHERE `guid`=180219;

DELETE FROM `creature_addon` WHERE `guid` IN (5320623,5320624,5320625);
DELETE FROM `creature` WHERE `guid` BETWEEN 5320623 AND 5320628;
INSERT INTO `creature` (`guid`,`id`,`map`,`zoneId`,`areaId`,`spawnMask`,`phaseMask`,`phaseId`,`phaseGroup`,`position_x`,`position_y`,`position_z`,`orientation`,`spawntimesecs`,`wander_distance`,`MovementType`) VALUES
(5320623,52838,1,616,5019,1,1,432,0,4424.08,-2082.46,1210.75,5.61996,300,0,0) /* ref 387717, Hamuul at the Sanctuary */,
(5320624,52845,1,616,5019,1,1,432,0,4414.71,-2074.57,1210.4,2.44346,300,0,0) /* ref 387715, Malfurion at the Sanctuary */,
(5320625,52838,1,616,5781,1,1,433,0,4624.74,-2092.74,1238.44,6.12365,300,0,0) /* ref 387563, Hamuul on the Ridge */,
(5320626,52845,1,616,5781,1,1,433,0,4625.96,-2090.82,1238.27,1.10775,300,0,0) /* ref 387567, Malfurion on the Ridge */,
(5320627,52838,1,616,5781,1,1,431,0,4630.11,-2086.83,1237.66,3.47321,300,0,0) /* ref 387596, Hamuul on the Ridge */,
(5320628,52845,1,616,5781,1,1,431,0,4632.05,-2091.02,1237.46,3.49066,300,0,0) /* ref 387592, Malfurion on the Ridge */;
INSERT INTO `creature_addon` (`guid`,`path_id`,`mount`,`StandState`,`AnimTier`,`VisFlags`,`SheathState`,`PvPFlags`,`emote`,`auras`) VALUES
(5320623,0,0,0,0,0,1,0,0,'100913'),
(5320624,0,0,0,0,0,1,0,0,'13236'),
(5320625,0,0,0,0,0,1,0,0,'100913');
