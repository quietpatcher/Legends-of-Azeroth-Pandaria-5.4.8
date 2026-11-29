-- Rollback: rollback_2026_11_24_33_world.sql (SW shrine trigger distance event of Sully row 55286 id 13 back to 55 yd and target search back to 40 yd, the state after 2026_11_24_32_world.sql).
-- SI:7 Fire From the Sky (29725): Southwestern shrine credit, second step (follows 2026_11_24_32_world.sql).
-- The shrine trigger 55350 stands at (740,-1705,69) on a plateau; the closest ground the Sully vehicle can drive to is (729.6,-1758.7,54),
-- 56.6 yd away in 3D. Step 32 raised the distance event of the vehicle row 13 to 55 yd, but the row then hands Data 1/1 to the trigger with
-- target type 19 (closest creature 55350) limited to 40 yd, so the trigger was still not found. Both ranges are raised: event 65 yd, target search 70 yd
-- (scene trigger range only, vehicle row 13).
-- Source: dev player-path run 25-11 (client vehicle drive to the ground south of the plateau; temporary say probes on the vehicle showed the
-- distance event firing at 60 yd while the credit stayed away; target_param2 of row 13 read from smart_scripts).
UPDATE `smart_scripts` SET `event_param3`=65, `target_param2`=70 WHERE `source_type`=0 AND `entryorguid`=55286 AND `id`=13 AND `event_type`=75 AND `event_param2`=55350;
