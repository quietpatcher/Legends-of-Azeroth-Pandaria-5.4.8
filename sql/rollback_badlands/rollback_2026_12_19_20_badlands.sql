-- Rollback of 2026_12_19_20_world.sql (values read from world on dev before the update).
DELETE FROM `creature` WHERE `guid`='3130200';
DELETE FROM `creature` WHERE `guid`='3130201';
DELETE FROM `creature` WHERE `guid`='3130202';
DELETE FROM `creature_template_addon` WHERE `entry`='46654';
REPLACE INTO `creature_template_addon` (`entry`,`path_id`,`mount`,`MountCreatureID`,`StandState`,`AnimTier`,`VisFlags`,`SheathState`,`PvPFlags`,`emote`,`aiAnimKit`,`movementAnimKit`,`meleeAnimKit`,`visibilityDistanceType`,`auras`) VALUES ('46654','0','0','0','0','0','1','1','0','0','0','0','0','0',NULL);
DELETE FROM `spell_area` WHERE `spell`='87006' AND `area`='339' AND `quest_start`='27764' AND `aura_spell`='0' AND `racemask`='0' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='87006' AND `area`='5519' AND `quest_start`='27764' AND `aura_spell`='0' AND `racemask`='0' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='87006' AND `area`='5519' AND `quest_start`='27765' AND `aura_spell`='0' AND `racemask`='18875469' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='87006' AND `area`='5519' AND `quest_start`='27765' AND `aura_spell`='0' AND `racemask`='33555378' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='87006' AND `area`='5519' AND `quest_start`='27766' AND `aura_spell`='0' AND `racemask`='18875469' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='87006' AND `area`='5519' AND `quest_start`='27766' AND `aura_spell`='0' AND `racemask`='33555378' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='87424' AND `area`='5592' AND `quest_start`='27832' AND `aura_spell`='0' AND `racemask`='0' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='87424' AND `area`='5592' AND `quest_start`='27897' AND `aura_spell`='0' AND `racemask`='0' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='87468' AND `area`='5564' AND `quest_start`='27826' AND `aura_spell`='0' AND `racemask`='0' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='87690' AND `area`='5565' AND `quest_start`='27889' AND `aura_spell`='0' AND `racemask`='0' AND `gender`='2';
