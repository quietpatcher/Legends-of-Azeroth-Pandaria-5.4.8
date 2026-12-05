-- DB/Quests: three missing creature_queststarter rows.
-- Rollback:
--   DELETE FROM `creature_queststarter` WHERE (`id`,`quest`) IN ((2988,764),(2988,765),(4217,3803));
-- Source: Wowhead quest pages 764, 765, 3803 (start NPC per quest, 5.4.8 quest data).
-- Quests 764 "The Venture Co." and 765 "Supervisor Fizsprocket" start at Morin Cloudstalker (2988); quest 3803 "Morrowgrain to Darnassus"
--   at Mathrengyl Bearwalker (4217). Both NPCs carry npcflag questgiver (2) and have a spawn; the matching creature_questender rows already exist.
DELETE FROM `creature_queststarter` WHERE (`id`,`quest`) IN ((2988,764),(2988,765),(4217,3803));
INSERT INTO `creature_queststarter` (`id`,`quest`) VALUES (2988,764),(2988,765),(4217,3803);
