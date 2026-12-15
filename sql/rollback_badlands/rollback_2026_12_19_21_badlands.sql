-- Rollback of 2026_12_19_21_world.sql (values read from world on dev before the update).
DELETE FROM `creature` WHERE `guid`='3130203';
DELETE FROM `creature_addon` WHERE `guid`='3130203';
DELETE FROM `spell_area` WHERE `spell`='87428' AND `area`='5592' AND `quest_start`='27930' AND `aura_spell`='0' AND `racemask`='0' AND `gender`='2';
