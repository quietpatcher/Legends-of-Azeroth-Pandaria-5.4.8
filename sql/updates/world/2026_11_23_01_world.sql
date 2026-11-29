-- Wu Kao Scouting Report (item 86099, quest 30285): add the quest drop on Shao-Tien Subjugator (63947).
-- Source: Wowhead MoP Classic item 86099 "Dropped by": 63947 = 166 of 3321 kills (5.0%); 63948 and 64201 already carry -5 here.
-- 63947 has lootid 0 and no loot rows, so it gets its own loot table with only this quest item.
-- Rollback:
--   DELETE FROM `creature_loot_template` WHERE `entry` = 63947 AND `item` = 86099;
--   UPDATE `creature_template` SET `lootid` = 0 WHERE `entry` = 63947 AND `lootid` = 63947;
UPDATE `creature_template` SET `lootid` = 63947 WHERE `entry` = 63947 AND `lootid` = 0;
DELETE FROM `creature_loot_template` WHERE `entry` = 63947 AND `item` = 86099;
INSERT INTO `creature_loot_template` (`entry`,`item`,`ChanceOrQuestChance`,`lootmode`,`groupid`,`mincountOrRef`,`maxcount`) VALUES
(63947,86099,-5,1,0,1,1);
