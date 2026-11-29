-- Rollback: rollback_2026_11_24_32_world.sql (SW shrine trigger distance event of Sully row 55286 id 13 back to 35 yd).
-- SI:7 Fire From the Sky (29725): Southwestern shrine credit range.
-- The shrine trigger 55350 stands at (740,-1705,69) on a plateau that the Sully vehicle cannot reach on foot; the closest walkable
-- ground is about 48 yd away, so the 35 yd range of the vehicle row never fires. Range raised to 55 yd (scene trigger range only).
-- Source: dev player-path run 24-11 (navmesh component check + client run to the ground south of the plateau).
UPDATE `smart_scripts` SET `event_param3`=55 WHERE `source_type`=0 AND `entryorguid`=55286 AND `id`=13 AND `event_type`=75 AND `event_param2`=55350;
