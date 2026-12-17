-- Two Shattrath City NPCs move to the spot where players meet them: Caylee Dak (24727) and Vindicator Kaan (23271).
-- What a player sees today: they stand about 57 and 82 yards away from that spot.
-- Source: Wowhead mop-classic npc=24727 and npc=23271 map coordinates (converted with WorldMapArea.dbc, 5.4.8 client data:
--   old spots are 6 to 7 percent of the zone map off, new spots 0.4 percent or less); Cataclysm Preservation sniff database.
-- Rollback: UPDATE creature back to -1658.85,5725.71,130.598,3.25265 (guid 126499) and -1804.42,5608.02,130.812,1.26175 (guid 126634).

UPDATE `creature` SET `position_x`=-1715.53,`position_y`=5727.81,`position_z`=130.735,`orientation`=4.0682 WHERE `guid`=126499 AND `id`=24727;  -- Caylee Dak
UPDATE `creature` SET `position_x`=-1752.74,`position_y`=5671.48,`position_z`=129.142,`orientation`=2.7181 WHERE `guid`=126634 AND `id`=23271;  -- Vindicator Kaan
