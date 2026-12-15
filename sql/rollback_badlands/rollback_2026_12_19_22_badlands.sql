-- Rollback of 2026_12_19_22_world.sql (values read from world on dev before the update).
DELETE FROM `creature_addon` WHERE `guid`='312984';
DELETE FROM `spell_area` WHERE `spell`='87007' AND `area`='339' AND `quest_start`='27770' AND `aura_spell`='0' AND `racemask`='0' AND `gender`='2';
DELETE FROM `spell_area` WHERE `spell`='87007' AND `area`='5519' AND `quest_start`='27770' AND `aura_spell`='0' AND `racemask`='0' AND `gender`='2';
