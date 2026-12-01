-- Rollback: rollback_2026_11_30_02_world.sql (the row is removed again; there was none before).
-- Entity: spell 85609 Gidwin's Hearthstone (item 61379, quest 27527 Journey's End, Eastern Plaguelands).
-- The spell teleports to a database destination and had no spell_target_position row: the cast ended, nothing happened and the item was used up.
-- Source: Wowhead, spell 85609: "Teleport instantly to Light's Hope Chapel. Can only be used once." (item 61379, quest 27527).
--   The exact point is the one of the 1LineAtaTime fork (commit 0e82f7fb); it lies inside the chapel, on the floor height of the
--   chapel spawns around it (z about 90.8). The orientation 1.45 comes from the same commit and has no source.
DELETE FROM `spell_target_position` WHERE `id`=85609;
INSERT INTO `spell_target_position` (`id`,`effIndex`,`target_map`,`target_position_x`,`target_position_y`,`target_position_z`,`target_orientation`) VALUES
(85609,0,0,2294.56,-5334.66,90.7523,1.45);
