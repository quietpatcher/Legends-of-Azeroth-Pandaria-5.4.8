-- Rollback:
--   DELETE FROM `spell_script_names` WHERE `spell_id`=74916 AND `ScriptName`='spell_lost_isles_final_confrontation_complete';
-- Source: spell 74916 "Final Confrontation: Quest Complete", the reward spell of quest 25251 (5.4.8 SpellEffect.dbc: effect 164 removes
--   aura 73989 "The Ultimate Footbomb Uniform" from the goblin, effect 77 script effect on the goblin). The ride itself is the copy of
--   73989 on the vehicle 39598, so the script effect is what takes the goblin out of the uniform and removes it.
-- Needs the core build that contains the script; without it the server logs an unknown script name at startup.
DELETE FROM `spell_script_names` WHERE `spell_id`=74916;
INSERT INTO `spell_script_names` (`spell_id`,`ScriptName`) VALUES
(74916,'spell_lost_isles_final_confrontation_complete');
