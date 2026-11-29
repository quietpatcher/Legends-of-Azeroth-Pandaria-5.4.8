-- To-do 449: quests that players can accept but not hand in (starter row exists, no questender row).
-- Adds the missing turn-in rows where a source names the ender and that NPC is spawned in the world.
-- 7675 Icy Blue Mechanostrider Replacement -> Milli Featherwhistle (7955)
-- 7678 Palomino Exchange                   -> Katie Hunter (384)
-- Source: 7675 Wowhead Classic quest page (Start/End: Milli Featherwhistle, npc 7955);
--         7678 reference cores ref_cpp and ref_sf creature_questender (id 384) plus the existing starter row.
-- Rollback (also in rollback_2026_11_23_49_world.sql):
--   DELETE FROM `creature_questender` WHERE (`id`, `quest`) IN ((7955, 7675), (384, 7678));
INSERT IGNORE INTO `creature_questender` (`id`, `quest`) VALUES
(7955, 7675),
(384, 7678);
