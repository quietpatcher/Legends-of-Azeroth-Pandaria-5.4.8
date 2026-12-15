-- Rollback of 2026_12_19_01_world.sql (values read from world on dev before the update).
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`='23' AND `SourceGroup`='48067' AND `SourceEntry`='65898' AND `SourceId`='0' AND `ElseGroup`='0' AND `ConditionTypeOrReference`='8' AND `ConditionTarget`='0' AND `ConditionValue1`='27776' AND `ConditionValue2`='0' AND `ConditionValue3`='0';
DELETE FROM `creature_loot_template` WHERE `entry`='46693' AND `item`='62396' AND `lootmode`='';
REPLACE INTO `creature_loot_template` (`entry`,`item`,`ChanceOrQuestChance`,`lootmode`,`groupid`,`mincountOrRef`,`maxcount`) VALUES ('46693','62396',-78.53520202636719,'','0','1','1');
DELETE FROM `quest_request_items` WHERE `ID`='27774';
