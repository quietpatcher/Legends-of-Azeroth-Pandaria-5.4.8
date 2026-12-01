-- Quest 13947 "Blastranaar!" (Horde, Ashenvale): path 3443302 of Furious Wind Rider 34433 becomes one closed loop.
-- Rollback: rollback_2026_11_30_31_world.sql (restores the 69 old points and the old script comment).
-- Entities: waypoints entry 3443302 (51 points, was 69), smart_scripts 3443401 id 2 (comment only).
-- Cause: the old path flew one straight line over the road and the same line back. Four of the eight Astranaar Throwers
--   (34492) stand 48 to 100 yd beside that line, so a player could not hit all of them (player report 26-11).
-- Source per section:
--   Points 1-35 (bridge, south-west over the town, turn over the lake at the south shore, back north-east on the west side):
--     measured from two retail videos (YouTube d9ZUrwW-Opk and 6wBmQ8-Qi9g). The minimap is north-up and shows the quest
--     area of objective 1 (quest_poi_points 13947 blob 0); the offset of that area to the player arrow gives the position
--     every 0.5 s. Both videos give the same track within about 5 yd; estimated error 5-10 yd.
--   Points 36-51 (north-east turn back to the bridge): derived, no sniff. Not visible in the videos (both players finish the
--     quest before that point). Shape follows the hand-made loop of a 4.3.4 project (DarkSiteOlympus), whose other points
--     match the video track within 10 yd, and the arc of the approach seen in the videos.
--   Height: derived, no sniff. 130 over the town (ground 107, as tested before), 135-142 over the lake turn and above the
--     buildings at the south-west end and at the bridge (roof effects at z 127-134 there), 135 on the north-east turn.
--   Thrower positions are not changed. All eight are now 22 to 42 yd (3D) from the path; spell 65489 has 100 yd range.
-- Not touched: paths 3443301 and 3443303, speed, the lap counter, spawns.
DELETE FROM `waypoints` WHERE `entry`=3443302;
INSERT INTO `waypoints` (`entry`,`pointid`,`position_x`,`position_y`,`position_z`,`orientation`,`delay`,`point_comment`) VALUES
(3443302,1,2814.0,-268.0,138,0,0,'Blastranaar loop (track measured from retail video)'),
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
(3443302,13,2718.6,-430.0,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,14,2723.6,-445.1,131,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,15,2729.8,-459.7,132,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,16,2733.9,-475.1,134,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,17,2731.9,-490.7,135,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,18,2723.7,-504.2,137,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,19,2711.5,-514.3,139,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,20,2696.0,-516.9,140,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,21,2680.8,-512.5,141,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,22,2669.1,-502.0,142,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,23,2662.7,-487.5,141,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,24,2658.5,-472.1,140,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,25,2658.5,-456.2,140,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,26,2665.0,-441.8,138,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,27,2673.2,-428.1,136,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,28,2682.5,-415.3,134,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,29,2693.5,-403.8,132,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,30,2706.3,-394.3,131,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,31,2719.7,-385.8,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,32,2731.2,-374.8,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,33,2741.6,-362.7,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,34,2751.3,-350.1,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,35,2760.2,-336.9,130,0,0,'Blastranaar loop (track measured from retail video)'),
(3443302,36,2770.1,-324.4,130,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,37,2780.6,-312.4,130,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,38,2790.9,-300.3,130,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,39,2805.0,-293.5,131,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,40,2820.8,-291.4,133,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,41,2836.7,-290.6,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,42,2852.6,-290.3,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,43,2868.3,-287.5,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,44,2881.7,-279.2,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,45,2889.7,-265.7,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,46,2889.0,-250.0,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,47,2879.0,-237.9,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,48,2864.1,-232.8,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,49,2848.6,-235.6,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,50,2835.9,-245.0,135,0,0,'Blastranaar loop (north-east turn, derived)'),
(3443302,51,2825.8,-257.3,136,0,0,'Blastranaar loop (north-east turn, derived)');
UPDATE `smart_scripts` SET `comment`='Start laps - start path 3443302 (closed loop over Astranaar and the lake, repeat, passive)' WHERE `entryorguid`=3443401 AND `source_type`=9 AND `id`=2;
