-- DB/Quests: remove the quest starters of 764, 765 and 3803 again (removed from the game in patch 4.0.3a).
-- Entities: creature_queststarter rows 2988->764 "The Venture Co.", 2988->765 "Supervisor Fizsprocket" (Morin Cloudstalker), 4217->3803 "Morrowgrain to Darnassus" (Mathrengyl Bearwalker).
-- These rows were added by 2026_12_04_00_world.sql, based on Wowhead MoP Classic pages that still list the old Classic data. Morin Cloudstalker offers the replacement quests 26179 and 26180 (same titles), so players saw both versions.
-- The creature_questender rows stay as they were before 2026_12_04_00, so a player who already accepted one of these quests can still turn it in.
-- Rollback:
--   INSERT INTO `creature_queststarter` (`id`,`quest`) VALUES (2988,764),(2988,765),(4217,3803);
-- Source: https://warcraft.wiki.gg/wiki/The_Venture_Co._(Classic) and https://warcraft.wiki.gg/wiki/Supervisor_Fizsprocket_(Classic) (removed in 4.0.3a);
--   https://warcraft.wiki.gg/wiki/Morrowgrain_to_Darnassus (removed in 4.0.3a); https://www.wowhead.com/quest=764 , quest=765 ("no longer available"), quest=3803 ("marked obsolete").
DELETE FROM `creature_queststarter` WHERE (`id`,`quest`) IN ((2988,764),(2988,765),(4217,3803));
