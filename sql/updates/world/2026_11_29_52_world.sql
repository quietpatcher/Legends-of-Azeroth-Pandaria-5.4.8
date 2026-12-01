-- Pet tamers: spawns of the 34 pet tamers of Kalimdor, the Eastern Kingdoms, Outland, Northrend and the Cataclysm zones that had no spawn
-- (among them the five targets of Battle Pet Tamers: Kalimdor 31889/31891: Traitor Gluk 66352, Grazzle the Great 66436, Kela Grimtotem 66452,
-- Zoltan 66442, Elena Flutterfly 66412).
-- Rollback: rollback_2026_11_29_52_world.sql
--   DELETE FROM `creature` WHERE `guid` BETWEEN 5321100 AND 5321133 AND `id` IN (<the 34 entries below>);
-- Source: position and orientation from the LegionCore 7.3.5 world table creature (the tamers did not move after 5.4); every position checked
--   against the map coordinates on the Wowhead MoP Classic NPC page (zone and x,y in the row comment; difference 0.4 percent of the zone at most).
--   Lindsay 65651: of the two reference rows only the one that matches Wowhead (Redridge 33.2 52.4). Respawn time 300 s as in the reference.
DELETE FROM `creature` WHERE `guid` IN (5321100,5321101,5321102,5321103,5321104,5321105,5321106,5321107,5321108,5321109,5321110,5321111,5321112,5321113,5321114,5321115,5321116,5321117,5321118,5321119,5321120,5321121,5321122,5321123,5321124,5321125,5321126,5321127,5321128,5321129,5321130,5321131,5321132,5321133);
DELETE FROM `creature` WHERE `id` IN (63194,65651,65655,65656,66135,66136,66137,66372,66422,66352,66436,66452,66442,66412,66478,66512,66515,66518,66520,66522,66550,66551,66552,66553,66557,66635,66636,66638,66639,66675,66815,66819,66822,66824);
INSERT INTO `creature` (`guid`,`id`,`map`,`spawnMask`,`phaseMask`,`position_x`,`position_y`,`position_z`,`orientation`,`spawntimesecs`,`wander_distance`,`curhealth`,`MovementType`) VALUES
(5321100,63194,0,1,1,-12117.3,-136.142,33.0353,5.40234,300,0,1,0) /* Steven Lisbane, Northern Stranglethorn 46.0 40.4 */,
(5321101,65651,0,1,1,-9414.85,-2334.31,59.5487,2.26135,300,0,1,0) /* Lindsay, Redridge Mountains 33.2 52.4 */,
(5321102,65655,0,1,1,-10519.8,296.626,31.1947,3.12963,300,0,1,0) /* Eric Davidson, Duskwood 19.8 44.8 */,
(5321103,65656,0,1,1,-14447.2,78.634,4.688,1.11407,300,0,1,0) /* Bill Buckler, The Cape of Stranglethorn 51.4 73.4 */,
(5321104,66135,1,1,1,-219.654,-3164.36,181.916,0.0218911,300,0,1,0) /* Dagra the Fierce, Northern Barrens 58.6 53.0 */,
(5321105,66136,1,1,1,3537.19,535.209,5.76344,0.95915,300,0,1,0) /* Analynn, Ashenvale 20.2 29.4 */,
(5321106,66137,1,1,1,588.434,382.476,57.0431,5.21453,300,0,1,0) /* Zonya the Sadist, Stonetalon Mountains 59.6 71.4 */,
(5321107,66372,1,1,1,-912.208,1670.01,59.8661,3.71572,300,0,1,0) /* Merda Stronghoof, Desolace 57.2 45.8 */,
(5321108,66422,1,1,1,-3702.15,-1577.02,92.0013,3.53059,300,0,1,0) /* Cassandra Kaboom, Southern Barrens 39.6 79.2 */,
(5321109,66352,1,1,1,-4667.31,1278.99,96.1784,1.95205,300,0,1,0) /* Traitor Gluk, Feralas 59.6 49.6 */,
(5321110,66436,1,1,1,-4653.2,-3802.44,43.9977,6.14834,300,0,1,0) /* Grazzle the Great, Dustwallow Marsh 53.8 74.8 */,
(5321111,66452,1,1,1,-4932.56,-1836.5,80.0285,5.47878,300,0,1,0) /* Kela Grimtotem, Thousand Needles 31.8 32.8 */,
(5321112,66442,1,1,1,4950.3,-625.407,293.178,4.15807,300,0,1,0) /* Zoltan, Felwood 40.0 56.4 */,
(5321113,66412,1,1,1,7566.09,-2443.6,453.372,2.87434,300,0,1,0) /* Elena Flutterfly, Moonglade 46.0 60.4 */,
(5321114,66478,0,1,1,65.2901,-3999.55,134.486,2.25373,300,0,1,0) /* David Kosse, The Hinterlands 62.8 54.4 */,
(5321115,66512,0,1,1,2295.85,-4987.56,73.8045,5.45027,300,0,1,0) /* Deiza Plaguehorn, Eastern Plaguelands 67.0 52.4 */,
(5321116,66515,0,1,1,-6516.21,-1109.95,311.317,4.62621,300,0,1,0) /* Kortas Darkhammer, Searing Gorge 35.2 27.4 */,
(5321117,66518,0,1,1,-10229.8,-4008.17,23.4344,0.906535,300,0,1,0) /* Everessa, Swamp of Sorrows 76.6 41.4 */,
(5321118,66520,0,1,1,-7982.59,-1269.54,133.295,3.16004,300,0,1,0) /* Durin Darkhammer, Burning Steppes 25.4 47.4 */,
(5321119,66522,0,1,1,-11141.0,-1835.42,72.2917,4.6392,300,0,1,0) /* Lydia Accoste, Deadwind Pass 40.2 76.4 */,
(5321120,66550,530,1,1,-208.04,2211.44,70.1056,3.41943,300,0,1,0) /* Nicki Tinytech, Hellfire Peninsula 64.4 49.2 */,
(5321121,66551,530,1,1,241.979,8608.06,22.1028,1.56558,300,0,1,0) /* Ras''an, Zangarmarsh 17.2 50.4 */,
(5321122,66552,530,1,1,-1779.22,6927.36,-36.5174,5.59812,300,0,1,0) /* Narrok, Nagrand 61.0 49.4 */,
(5321123,66553,530,1,1,-2088.04,5376.66,-29.5639,5.10019,300,0,1,0) /* Morulu The Elder, Shattrath City 58.4 69.8 */,
(5321124,66557,530,1,1,-3480.07,2541.76,60.9673,2.29082,300,0,1,0) /* Bloodknight Antari, Shadowmoon Valley 30.4 41.8 */,
(5321125,66635,571,1,1,1748.81,-3131.9,157.198,6.20844,300,0,1,0) /* Beegle Blastfuse, Howling Fjord 28.6 33.8 */,
(5321126,66636,571,1,1,5436.19,82.0522,147.914,3.78176,300,0,1,0) /* Nearly Headless Jacob, Crystalsong Forest 50.0 58.4 */,
(5321127,66638,571,1,1,2693.18,316.81,90.4017,6.21751,300,0,1,0) /* Okrut Dragonwaste, Dragonblight 59.0 77.0 */,
(5321128,66639,571,1,1,5444.98,-1263.55,248.751,1.59836,300,0,1,0) /* Gutretch, Zul''Drak 13.2 66.8 */,
(5321129,66675,571,1,1,8609.03,590.555,549.926,2.36301,300,0,1,0) /* Major Payne, Icecrown 77.4 19.6 */,
(5321130,66815,646,1,1,856.13,508.818,-62.5991,4.73275,300,0,1,0) /* Bordin Steadyfist, Deepholm 49.8 57.0 */,
(5321131,66819,1,1,1,5270.01,-3534.81,1595.5,3.09719,300,0,1,0) /* Brok, Mount Hyjal 61.4 32.4 */,
(5321132,66822,0,1,1,-4151.55,-5421.13,17.5735,2.36486,300,0,1,0) /* Goz Banefury, Twilight Highlands 56.4 56.8 */,
(5321133,66824,1,1,1,-9763.45,-1061.34,107.053,5.99491,300,0,1,0) /* Obalis, Uldum 56.4 41.8 */;
