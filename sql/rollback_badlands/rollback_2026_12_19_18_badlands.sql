-- Rollback of 2026_12_19_18_world.sql (values read from world on dev before the update).
DELETE FROM `gameobject_loot_template` WHERE `entry`='206499' AND `item`='62547' AND `lootmode`='';
REPLACE INTO `gameobject_loot_template` (`entry`,`item`,`ChanceOrQuestChance`,`lootmode`,`groupid`,`mincountOrRef`,`maxcount`) VALUES ('206499','62547',-100,'','0','1','1');
DELETE FROM `smart_scripts` WHERE `entryorguid`='2718' AND `source_type`='0' AND `id`='2' AND `link`='0';
