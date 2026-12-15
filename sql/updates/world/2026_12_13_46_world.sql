-- Quest 13947 "Blastranaar!" (Ashenvale): Astranaar Thrower 34492 (8 spawns).
-- Cause 1 (throwers jump): spell 28888 has a knockback effect. 34492 is a glaive thrower (type Mechanical), a siege
--   engine that should stay where it stands. Spell::EffectKnockBack skips targets with UNIT_STATE_ROOT, so the thrower is
--   rooted on reset. Sentinels 34494 keep the knockback.
-- Cause 2 (3 laps for 10): a killed thrower returns after corpse decay (60 s, config) + spawntimesecs (60) = 120 s, one
--   lap over the village is about 80 s, so the second lap finds no thrower alive.
--   New: corpse 20 s + spawntimesecs 30 = 50 s, all 8 are back when the rider passes again.
-- Source: warcraft.wiki.gg/wiki/Astranaar_Thrower and wowhead.com/mop-classic/npc=34492 (glaive thrower, Mechanical);
--   core code for root and respawn. The 50 s respawn time is derived from the lap time, no sniff.
-- Rollback:
--   DELETE FROM `smart_scripts` WHERE `entryorguid`=34492 AND `source_type`=0 AND `id` IN (5,6);
--   UPDATE `creature` SET `spawntimesecs`=60 WHERE `id`=34492 AND `map`=1;

DELETE FROM `smart_scripts` WHERE `entryorguid`=34492 AND `source_type`=0 AND `id` IN (5,6);
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(34492,0,5,0,25,0,100,0,0,0,0,0,0,103,1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Astranaar Thrower - On Reset - Set Root (the bomb must not knock the glaive thrower back)'),
(34492,0,6,0,25,0,100,0,0,0,0,0,0,116,20,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Astranaar Thrower - On Reset - Set Corpse Delay 20 s (respawn about 50 s after death)');

UPDATE `creature` SET `spawntimesecs`=30 WHERE `id`=34492 AND `map`=1;
