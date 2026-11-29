-- Rollback: rollback_2026_11_27_84_world.sql (DELETE FROM `spell_script_names` WHERE `spell_id`=68211 AND `ScriptName`='spell_lost_isles_weed_whacker';)
-- Source: quest 14236 Weed Whacker, item 49108 (spell 68211, dummy effect 0). 5.4.8 Spell.dbc/SpellEffect.dbc: 68212 sets vehicle 493, links 68824 and
-- ticks 68213 (200 damage, knock back, 7 yd) every 500 ms; quest objective 253935 counts kill credit 35897 (plants 35896/35995, KillCredit1).
-- Retail toggles the aura from a script on 68211; this row binds the spell script added in zone_lost_isles.cpp.
DELETE FROM `spell_script_names` WHERE `spell_id`=68211 AND `ScriptName`='spell_lost_isles_weed_whacker';
INSERT INTO `spell_script_names` (`spell_id`,`ScriptName`) VALUES (68211,'spell_lost_isles_weed_whacker');
