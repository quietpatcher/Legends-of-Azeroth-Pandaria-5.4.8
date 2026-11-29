-- Rollback: rollback_2026_11_24_35_world.sql (stage counting death rows of 55411, 55410, 55484 and 55498 back to target 19 closest creature 55408 within 400 yd; Sully counter rows 0-2 back to repeatable; stage-B and stage-C summon spots back to the old spots; 55498 civilian flag off; final-list credit/teleport range back to 60 yd).
-- SI:7 Take No Prisoners (29727): after the four stage-A guards were shot the counter of Sully (55408) never reached 4, so stage B did not start.
-- Every guard, bomb barrel, wandering guard and Vanguard orc reported its death to Sully with Data 1/1, 2/1 or 3/1 aimed at the closest creature 55408
-- (target 19). On dev only one of four deliveries arrived (probe rows: the death event fired four times, Sully's Data row once). Sully summoned all of them
-- himself, so the death rows now aim at the owner or summoner of the dying creature (target 23), the same Sully that counts. No scene can feed another Sully
-- any more and no search by distance is involved. Counter rows, thresholds and the stage lists are unchanged.
-- (2) Sully's counter rows 0-2 (SMART_EVENT_COUNTER_SET) fire on EVERY counter change while their counter still has the value: after counter 1 = 4 each later Data 2/1 (barrel or
--     stage-B guard died) ran stage B again (second set of barrels and a second "planted some explosive barrels" line seen in the client), and each Data 3/1 would rerun stage C.
--     They now have SMART_EVENT_FLAG_NOT_REPEATABLE (1), so every stage starts once per Sully.
-- (3) The stage-B summon spots (3 bomb barrels 55410, 2 wandering guards 55484 in list 5540800) lay 49-75 yd from the perch; on the player path Tab (about 40 yd) and /target
--     found no barrel or guard and nothing could be shot. They now stand 23-39 yd from the perch in front of the camera, like the stage-A guards of 2026_11_24_34 (z from the
--     same navmesh area, 344-345.6). Order, timing and the counter 2 = 5 trigger are unchanged.
-- (4) The three Hellscream's Vanguard orcs (55498, list 5540801 ids 5-7) stood 82-96 yd from the perch, again out of reach of Tab; on the player path nothing could be
--     targeted at stage C. They now stand 26-35 yd from the perch in front of the camera and, like the stage-A guards, get CREATURE_FLAG_EXTRA_CIVILIAN (2) so they do not attack Sully or Amber.
-- (5) The final list 5540802 gave the credit (row 6) and the teleport (row 7) to the closest player within 60 yd of Sully, but Sully ends 90 yd from the perch, so nobody was found. Range 120 yd.
-- Source: dev player-path run 25-11 (guard death event 4 of 4, delivery 1 of 4, target 19); SmartScript.cpp SMART_TARGET_OWNER_OR_SUMMONER (target 23) uses the summoner
--     that Sully's SummonCreature action sets on every creature of the stage lists.
UPDATE `smart_scripts` SET `target_type`=23, `target_param1`=0, `target_param2`=0, `target_param3`=0 WHERE `source_type`=0 AND `entryorguid` IN (55411, 55410, 55484, 55498) AND `id`=0 AND `event_type`=6;
UPDATE `smart_scripts` SET `event_flags`=`event_flags` | 1 WHERE `source_type`=0 AND `entryorguid`=55408 AND `id` IN (0, 1, 2) AND `event_type`=77;
UPDATE `smart_scripts` SET `target_x`=1286, `target_y`=-452, `target_z`=344.9 WHERE `source_type`=9 AND `entryorguid`=5540800 AND `id`=4;
UPDATE `smart_scripts` SET `target_x`=1281, `target_y`=-443, `target_z`=344.2 WHERE `source_type`=9 AND `entryorguid`=5540800 AND `id`=5;
UPDATE `smart_scripts` SET `target_x`=1290, `target_y`=-452, `target_z`=345.2 WHERE `source_type`=9 AND `entryorguid`=5540800 AND `id`=6;
UPDATE `smart_scripts` SET `target_x`=1288, `target_y`=-465, `target_z`=345.5 WHERE `source_type`=9 AND `entryorguid`=5540800 AND `id`=7;
UPDATE `smart_scripts` SET `target_x`=1281, `target_y`=-450, `target_z`=344.5 WHERE `source_type`=9 AND `entryorguid`=5540800 AND `id`=8;
UPDATE `smart_scripts` SET `target_x`=1292, `target_y`=-460, `target_z`=345.6 WHERE `source_type`=9 AND `entryorguid`=5540801 AND `id`=5;
UPDATE `smart_scripts` SET `target_x`=1279, `target_y`=-446, `target_z`=344.3 WHERE `source_type`=9 AND `entryorguid`=5540801 AND `id`=6;
UPDATE `smart_scripts` SET `target_x`=1283, `target_y`=-457, `target_z`=344.8 WHERE `source_type`=9 AND `entryorguid`=5540801 AND `id`=7;
UPDATE `creature_template` SET `flags_extra` = `flags_extra` | 2 WHERE `entry` = 55498;
UPDATE `smart_scripts` SET `target_param1`=120 WHERE `source_type`=9 AND `entryorguid`=5540802 AND `id` IN (6, 7) AND `target_type`=21;
