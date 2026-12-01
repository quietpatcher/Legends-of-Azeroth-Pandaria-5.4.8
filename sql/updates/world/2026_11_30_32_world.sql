-- Quest 13947 "Blastranaar!": OPTIONAL, only together with 2026_11_30_31 (loop path). Lap speed over Astranaar 22 -> 10 yd/s.
-- Rollback: rollback_2026_11_30_32_world.sql (rate back to 314).
-- Entities: smart_scripts 3443401 (source_type 9) id 0 and 1 (action 209 set speed rate, param2 in percent).
-- Source: the same two retail videos (d9ZUrwW-Opk, 6wBmQ8-Qi9g): 548 yd of the loop in 53.5 s = 10.2 yd/s in both
--   (position from the minimap, see 2026_11_30_31). The approach from Hellscream's Watch is faster in the videos (about
--   20-24 yd/s) and is not changed here. Rate 146 = 10.2 / 7.0; one lap of 815 yd then takes about 80 s.
UPDATE `smart_scripts` SET `action_param2`=146, `comment`='Start laps - run speed rate 1.46 (about 10 yd/s, measured from retail video) over Astranaar' WHERE `entryorguid`=3443401 AND `source_type`=9 AND `id`=0 AND `action_type`=209;
UPDATE `smart_scripts` SET `action_param2`=146, `comment`='Start laps - flight speed rate 1.46 (about 10 yd/s, measured from retail video) over Astranaar' WHERE `entryorguid`=3443401 AND `source_type`=9 AND `id`=1 AND `action_type`=209;
