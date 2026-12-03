-- Quest 13947 "Blastranaar!" (Horde, Ashenvale): path 3443302 of Furious Wind Rider 34433 no longer flies through the tree crowns
--   at the lake turn (follow-up of 2026_11_30_31_world.sql, to-do 468).
-- Rollback: rollback_2026_11_30_96_world.sql (restores the 51 points of 2026_11_30_31_world.sql).
-- Entities: waypoints entry 3443302 (53 points, was 51). Old points 16-30 are replaced by new points 16-32; points 1-15 and
--   old 31-51 (now 33-53) keep their position.
-- Cause: client measurement on 30-11-2026 (player path, no GM): the screen goes dark on fixed places of every lap, longest
--   6-8 s between map 38.1/52.2 and 36.9/52.1. There the path ran at z 136-142 through the leaves of two giant trees
--   (KalidarTree02 at 2696,-480, crown z 102-224, and KalidarTree07 at 2654,-410): 0.4 yd from the leaf faces, camera inside.
-- Source:
--   Track (x/y): unchanged source, the two retail videos of 2026_11_30_31_world.sql (YouTube d9ZUrwW-Opk and 6wBmQ8-Qi9g).
--     The new points stay within 7.3 yd of that track, inside its measuring error of 5-10 yd.
--   Height: derived, no sniff (the height of 2026_11_30_31 was derived as well). Chosen from the 5.4.8 client data: render
--     triangles of the KalidarTree models and their doodad placement in the Kalimdor ADT tiles, the collision models and
--     the terrain height. The path now passes under the leaf mass at z 119-132, at least 9.5 yd from every tree, building
--     and log (was 0.4 yd) and 15.8-24 yd above the ground or the water (100.4).
--   Throwers 34492 are not moved: all eight stay 21-36 yd (3D) from the path; spell 65489 has 100 yd range.
-- Not touched: lap length (814 yd, was 813), speed, paths 3443301 and 3443303, the lap counter (it counts on path end, not
--   on a point id), spawns, scripts.
DELETE FROM `waypoints` WHERE `entry`=3443302;
INSERT INTO `waypoints` (`entry`,`pointid`,`position_x`,`position_y`,`position_z`,`orientation`,`delay`,`point_comment`) VALUES
(3443302,1,2814,-268,138,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,2,2802.8,-279.3,142,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,3,2793.5,-292.1,137,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,4,2789.1,-307.4,132,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,5,2784.2,-322.6,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,6,2776.8,-336.7,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,7,2767.7,-349.8,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,8,2758.1,-362.5,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,9,2748.6,-375.2,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,10,2738.6,-387.6,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,11,2729.1,-400.4,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,12,2721.9,-414.6,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,13,2718.6,-430,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,14,2723.6,-445.1,131,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,15,2729.8,-459.7,132,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,16,2728.4,-469.6,131.5,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,17,2726.8,-480,129.9,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,18,2722.7,-491.8,126.5,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,19,2716.6,-505,122,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,20,2709,-516.8,119.5,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,21,2696.2,-519.8,119,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,22,2682,-513.7,120,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,23,2669.6,-501.6,121.5,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,24,2660.1,-487.2,122.8,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,25,2655.3,-472.8,124.1,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,26,2655.2,-459.5,124.6,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,27,2661.7,-449.6,124.4,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,28,2668,-436.7,123.9,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,29,2676.1,-423.4,122.9,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,30,2684.8,-411.5,123.1,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,31,2696,-402.8,123.5,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,32,2707.3,-394.3,126,0,0,'Blastranaar loop (video track, height lowered below the tree crowns)'),
(3443302,33,2719.7,-385.8,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,34,2731.2,-374.8,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,35,2741.6,-362.7,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,36,2751.3,-350.1,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,37,2760.2,-336.9,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,38,2770.1,-324.4,130,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,39,2780.6,-312.4,130,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,40,2790.9,-300.3,130,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,41,2805,-293.5,131,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,42,2820.8,-291.4,133,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,43,2836.7,-290.6,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,44,2852.6,-290.3,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,45,2868.3,-287.5,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,46,2881.7,-279.2,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,47,2889.7,-265.7,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,48,2889,-250,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,49,2879,-237.9,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,50,2864.1,-232.8,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,51,2848.6,-235.6,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,52,2835.9,-245,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,53,2825.8,-257.3,136,0,0,'Blastranaar loop (north-east turn, derived)');
