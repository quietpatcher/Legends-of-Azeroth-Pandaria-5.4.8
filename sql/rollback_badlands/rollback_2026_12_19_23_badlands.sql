-- Rollback of 2026_12_19_23_world.sql (values read from world on dev before the update).
DELETE FROM `creature` WHERE `guid`='3130400';
DELETE FROM `creature_addon` WHERE `guid`='3130400';
DELETE FROM `spell_area` WHERE `spell`='102369' AND `area`='345' AND `quest_start`='27888' AND `aura_spell`='-87186' AND `racemask`='0' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='105362' AND `area`='345' AND `quest_start`='27794' AND `aura_spell`='-87186' AND `racemask`='0' AND `gender`='2';
