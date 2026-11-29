-- Rollback: rollback_2026_11_24_34_world.sql (Grookin Whomper 55411 flags_extra back to 0 and the stage-A summon positions of list 5540803 back to the state after 2026_11_24_30_world.sql).
-- SI:7 Take No Prisoners (29727), stage A: only one of the four idle guards (Grookin Whomper 55411) could be shot from the Sniper Shot vehicle.
-- (1) The guards were aggressive SmartAI creatures with nothing to attack: they kept entering and leaving combat (server log EVADEDIAG left-combat, 413 lines in six
--     runs; a guard in evade mode cannot be selected or hit). Retail guards of this scene stand idle until shot, so 55411 gets CREATURE_FLAG_EXTRA_CIVILIAN (2: never starts an attack,
--     still attackable and killable). With the flag the evade lines stopped completely (0 lines, 0 aggro/evade events in a 4-minute scene).
-- (2) The summon spots of guards 1, 2 and 4 lay 54, 62 and 80 yd from the perch (Amber 1270,-480,345.5, Sniper Shot range 100 yd); on the player path only the guard at about 40 yd got a nameplate and could be
--     targeted. They now stand 27-39 yd from the perch in front of the camera (z from the mmaps navmesh of map 870). Order, timing and the counter 1 = 4 trigger are unchanged.
-- Source: dev player-path runs 25-11 (Labmage, no GM, client 3): old positions + evading guards = 1 targetable guard in 5 scenes; civilian flag + old positions = 1 guard visible; civilian flag + new positions = 3 guards
--     targeted one after the other. Positions are DERIVED (no sniff, as in 2026_11_05_09).
UPDATE `creature_template` SET `flags_extra` = `flags_extra` | 2 WHERE `entry` = 55411;
UPDATE `smart_scripts` SET `target_x`=1292, `target_y`=-460, `target_z`=345.6 WHERE `source_type`=9 AND `entryorguid`=5540803 AND `id`=0;
UPDATE `smart_scripts` SET `target_x`=1279, `target_y`=-446, `target_z`=344.3 WHERE `source_type`=9 AND `entryorguid`=5540803 AND `id`=1;
UPDATE `smart_scripts` SET `target_x`=1283, `target_y`=-457, `target_z`=344.8 WHERE `source_type`=9 AND `entryorguid`=5540803 AND `id`=2;
UPDATE `smart_scripts` SET `target_x`=1290, `target_y`=-447, `target_z`=345.3 WHERE `source_type`=9 AND `entryorguid`=5540803 AND `id`=3;
