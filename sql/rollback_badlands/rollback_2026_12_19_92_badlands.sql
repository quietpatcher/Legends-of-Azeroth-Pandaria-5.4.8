-- Rollback of 2026_12_19_92_world.sql (values read from world on dev before the update).
DELETE FROM `creature_loot_template` WHERE `entry`='2739' AND `item`='62650' AND `lootmode`='';
DELETE FROM `creature_loot_template` WHERE `entry`='2740' AND `item`='62650' AND `lootmode`='';
DELETE FROM `creature_loot_template` WHERE `entry`='2742' AND `item`='62650' AND `lootmode`='';
DELETE FROM `creature_loot_template` WHERE `entry`='2743' AND `item`='62650' AND `lootmode`='';
REPLACE INTO `creature_loot_template` (`entry`,`item`,`ChanceOrQuestChance`,`lootmode`,`groupid`,`mincountOrRef`,`maxcount`) VALUES ('2739','62650',-26.212499618530273,'','0','1','1');
REPLACE INTO `creature_loot_template` (`entry`,`item`,`ChanceOrQuestChance`,`lootmode`,`groupid`,`mincountOrRef`,`maxcount`) VALUES ('2740','62650',-25.710399627685547,'','0','1','1');
REPLACE INTO `creature_loot_template` (`entry`,`item`,`ChanceOrQuestChance`,`lootmode`,`groupid`,`mincountOrRef`,`maxcount`) VALUES ('2742','62650',-45.18259811401367,'','0','1','1');
REPLACE INTO `creature_loot_template` (`entry`,`item`,`ChanceOrQuestChance`,`lootmode`,`groupid`,`mincountOrRef`,`maxcount`) VALUES ('2743','62650',-56.17020034790039,'','0','1','1');
