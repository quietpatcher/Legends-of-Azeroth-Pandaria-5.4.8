-- Jade Forest, terrain swap 1076 "Jade Forest Horde Starting Terrain" (Hellscream's Fist hull).
-- The swap is a default swap of map 870 and had no condition, so every player, Alliance included, saw
-- the intact gunship for good.
-- Now: Horde only, until The Final Blow! (31769) is rewarded. The swap is re-evaluated on quest turn-in.
--
-- Source: 5.4.8 client data (map 1076 holds Nd_Hordegunship.wmo, map 870 holds the Nd_Hgunship_* wreck);
-- Wowhead MoP Classic quest 31769 (reward spell Airship Crash 2); Wowpedia "Hellscream's Fist".
--
-- Rollback:
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=29 AND `SourceGroup`=0 AND `SourceEntry`=1076;

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=29 AND `SourceGroup`=0 AND `SourceEntry`=1076;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(29,0,1076,0,0,6,0,67,0,0,0,0,0,'','Terrain swap 1076 (Jade Forest gunship): player is Horde'),
(29,0,1076,0,0,8,0,31769,0,0,1,0,0,'','Terrain swap 1076 (Jade Forest gunship): The Final Blow! not rewarded');
