-- Rollback of 2026_12_19_05_world.sql (values read from world on dev before the update).
DELETE FROM `creature_template_addon` WHERE `entry`='2726';
REPLACE INTO `creature_template_addon` (`entry`,`path_id`,`mount`,`MountCreatureID`,`StandState`,`AnimTier`,`VisFlags`,`SheathState`,`PvPFlags`,`emote`,`aiAnimKit`,`movementAnimKit`,`meleeAnimKit`,`visibilityDistanceType`,`auras`) VALUES ('2726','0','0','0','0','3','0','1','0','0','0','0','0','3',NULL);
