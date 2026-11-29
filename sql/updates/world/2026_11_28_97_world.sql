-- Rollback:
--   DELETE FROM `spell_script_names` WHERE `spell_id`=73631 AND `ScriptName`='spell_kcgyi_assistant_greely';
-- Source: spell 73631 "Kaja'Cola Gives You IDEAS! (TM): Dummy To Assistant Greely" (5.4.8 SpellEffect.dbc: dummy effect, area entry 12 yd), triggered
--   every second by aura 73607 of the reward of quest 25110. The dummy has a spell script (zone_lost_isles.cpp, same script name and logic as the
--   Legion 7.3.5 core): a player who has quest 25110 rewarded and no Assistant Greely 39199 at his side gets her summoned again (73603).
-- Needs the core build that contains the script; without it the server logs an unknown script name at startup.
DELETE FROM `spell_script_names` WHERE `spell_id`=73631;
INSERT INTO `spell_script_names` (`spell_id`,`ScriptName`) VALUES
(73631,'spell_kcgyi_assistant_greely');
