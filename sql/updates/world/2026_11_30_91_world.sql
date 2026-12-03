-- Wandering Isle: Fe-Feng Firethief (55633) uses its fireworks in combat (to-do 504).
-- What a player sees today: the Firethief only hits in melee.
-- Cause: entry 55633 has no AIName, no smart script and no script name.
-- Checked: Spell.dbc / SpellEffect.dbc 127940 "Shoot" (2.5 s cast, 20 yd, school damage on the target) and 109104
--   "Shoot ALL the fireworks!" (2 s aura on the caster that triggers 109103 on its target) exist in 5.4.8.
-- Change: ScriptName npc_fe_feng_firethief.
-- Source: 5.4.8 client data (Spell.dbc, SpellEffect.dbc); LegionCore 7.3.5 world database (GPL2), smart_scripts 55633
--   (127940 every 3 s, 109104 every 10 s).
-- Rollback (the value before this update):
--   UPDATE `creature_template` SET `ScriptName`='' WHERE `entry`=55633;

UPDATE `creature_template` SET `ScriptName`='npc_fe_feng_firethief' WHERE `entry`=55633;
