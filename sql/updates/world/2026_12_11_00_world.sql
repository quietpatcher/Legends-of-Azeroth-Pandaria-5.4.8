-- DB/LFG: Stormstout Brewery specific queue (465 normal, 469 heroic) gives the Dungeon Finder completion reward (to-do 525).
-- Entities: lfg_dungeon_rewards rows for dungeon ids 465 and 469; quests 31618/31619 (Daily Dungeon Random 1st/Nth) and 31614/31615 (Daily Heroic Random 1st/Nth), the same reward quests the random queues 463 and 462 use.
-- Note: a reward for a specific queue is not blizzlike (retail gives it for random queues only); done on explicit owner decision, together with a core change that honours an own lfg_dungeon_rewards row for a non-random dungeon.
-- Rollback:
--   DELETE FROM `lfg_dungeon_rewards` WHERE `dungeonId` IN (465,469);
--   UPDATE `quest_template_addon` SET `SpecialFlags`=1 WHERE `ID` IN (31618,31619);
-- Fix: the Daily Dungeon Random quests 31618/31619 lacked the Dungeon Finder special flag (bit 8) that the Daily Heroic Random quests 31614/31615 have (SpecialFlags 9), so the first-completion reward quest could not be rewarded and only the later quest 31619 was given, without a reward window (client run 12-12-2026).
-- Source: owner decision 11-12-2026 (to-do 525); reward quest ids copied from existing rows 462 and 463 in lfg_dungeon_rewards.
DELETE FROM `lfg_dungeon_rewards` WHERE `dungeonId` IN (465,469);
INSERT INTO `lfg_dungeon_rewards` (`dungeonId`,`maxLevel`,`firstQuestId`,`otherQuestId`) VALUES
(465,90,31618,31619),
(469,90,31614,31615);
UPDATE `quest_template_addon` SET `SpecialFlags`=9 WHERE `ID` IN (31618,31619);
