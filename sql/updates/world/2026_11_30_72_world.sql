-- Rollback: DELETE FROM `creature_addon` WHERE `guid` IN (5320600,5320601); DELETE FROM `creature` WHERE `guid` BETWEEN 5320600 AND 5320622;
-- Source: Cataclysm 4.3.4 sniff world (Cataclysm Preservation), PhaseId 431 spawns in Mount Hyjal (ref guids in the row comments): quest 29197 Caught Unawares,
-- "Kill elementals near Elderlimb / Thisalee / Tholo and Anren". Elderlimb 52906 and Thisalee Crow 52907 stand in the field in phase 431 (Elderlimb below Ashen Lake,
-- Thisalee on the north-east shore of Ashen Lake; Wowhead quest 29197 comments give the same places: 34.10,57.33 and 24.44,55.73). Each place has a
-- Generic Bunny - PRK (Large AOI) 44775 with the area aura of that druid: 97890 Protecting Elderlimb (radius 60 yd) and 98613 Protecting Thisalee (radius 50 yd);
-- 5.4.8 Spell.dbc: effect APPLY_AREA_AURA_FRIEND, description "Protecting <druid> from marauding fire elementals". Tholo/Anren already have it through the
-- Druid Combat Circle 52556 template aura 98614. The 19 Raging Invaders 52557 are the phase-431 spawns near Elderlimb (11) and near Tholo and Anren (8).
-- All rows use phaseId 431 (phase_area row 616/431 comes with 2026_11_30_74).
DELETE FROM `creature_addon` WHERE `guid` IN (5320600,5320601);
DELETE FROM `creature` WHERE `guid` BETWEEN 5320600 AND 5320622;
INSERT INTO `creature` (`guid`,`id`,`map`,`zoneId`,`areaId`,`spawnMask`,`phaseMask`,`phaseId`,`phaseGroup`,`position_x`,`position_y`,`position_z`,`orientation`,`spawntimesecs`,`wander_distance`,`MovementType`) VALUES
(5320600,44775,1,616,5050,1,1,431,0,4565.28,-2370.9,1134.7,0,300,0,0) /* ref 387626 */,
(5320601,44775,1,616,5018,1,1,431,0,4617.12,-1967.65,1193.27,0,300,0,0) /* ref 387595 */,
(5320602,52906,1,616,5050,1,1,431,0,4566.56,-2370.68,1134.61,4.41568,300,0,0) /* ref 387679 */,
(5320603,52907,1,616,5018,1,1,431,0,4617.36,-1967.67,1193.3,5.37087,300,0,0) /* ref 387616 */,
(5320604,52557,1,616,5050,1,1,431,0,4555.06,-2377.7,1135.48,0.547907,300,0,0) /* ref 387660 */,
(5320605,52557,1,616,5050,1,1,431,0,4555.86,-2378.86,1135.51,0.652731,300,0,0) /* ref 387661 */,
(5320606,52557,1,616,4861,1,1,431,0,4593.91,-2694.1,1138.75,1.30725,300,0,0) /* ref 387669 */,
(5320607,52557,1,616,4861,1,1,431,0,4592.9,-2697.45,1139.7,0.0256546,300,0,0) /* ref 387670 */,
(5320608,52557,1,616,4861,1,1,431,0,4580.3,-2721.58,1155.44,0.942478,300,0,0) /* ref 387671 */,
(5320609,52557,1,616,4861,1,1,431,0,4616.75,-2725.18,1151.7,2.09439,300,0,0) /* ref 387672 */,
(5320610,52557,1,616,4861,1,1,431,0,4617.22,-2662.99,1136.48,4.20624,300,0,0) /* ref 387673 */,
(5320611,52557,1,616,4861,1,1,431,0,4594.15,-2660.77,1132.94,4.74729,300,0,0) /* ref 387674 */,
(5320612,52557,1,616,4861,1,1,431,0,4555.36,-2683.42,1128.63,5.86431,300,0,0) /* ref 387675 */,
(5320613,52557,1,616,4861,1,1,431,0,4596.16,-2728.38,1149.7,1.50098,300,0,0) /* ref 387676 */,
(5320614,52557,1,616,5050,1,1,431,0,4565.52,-2384.14,1134.93,1.49363,300,0,0) /* ref 387678 */,
(5320615,52557,1,616,5050,1,1,431,0,4561.29,-2383.09,1135.36,1.1693,300,0,0) /* ref 387680 */,
(5320616,52557,1,616,5050,1,1,431,0,4575.52,-2415.43,1133.47,1.81514,300,0,0) /* ref 387681 */,
(5320617,52557,1,616,5050,1,1,431,0,4558.02,-2417.19,1133.12,1.41372,300,0,0) /* ref 387682 */,
(5320618,52557,1,616,5050,1,1,431,0,4553.42,-2416.26,1133.18,1.309,300,0,0) /* ref 387683 */,
(5320619,52557,1,616,5050,1,1,431,0,4542.46,-2412.21,1132.93,1.0472,300,0,0) /* ref 387684 */,
(5320620,52557,1,616,5050,1,1,431,0,4569.01,-2417.43,1133.54,1.65806,300,0,0) /* ref 387685 */,
(5320621,52557,1,616,5050,1,1,431,0,4585.45,-2408.86,1133.51,2.09439,300,0,0) /* ref 387686 */,
(5320622,52557,1,616,5050,1,1,431,0,4533.38,-2399.82,1132.62,0.698132,300,0,0) /* ref 387687 */;
INSERT INTO `creature_addon` (`guid`,`path_id`,`mount`,`StandState`,`AnimTier`,`VisFlags`,`SheathState`,`PvPFlags`,`emote`,`auras`) VALUES
(5320600,0,0,0,3,0,1,0,0,'97890'),
(5320601,0,0,0,3,0,1,0,0,'98613');
