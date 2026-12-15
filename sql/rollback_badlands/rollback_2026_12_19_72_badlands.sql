-- Rollback of 2026_12_19_72_world.sql (values read from world on dev before the update).
DELETE FROM `spell_script_names` WHERE `spell_id`='87391' AND `ScriptName`='spell_badlands_companion_active_aura';
DELETE FROM `spell_script_names` WHERE `spell_id`='87592' AND `ScriptName`='spell_badlands_companion_active_aura';
