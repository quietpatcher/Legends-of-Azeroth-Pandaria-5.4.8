-- Kalimdor master pet tamer dailies: "Defeat <tamer>" objective of 31906 Kela Grimtotem, 31907 Zoltan and 31908 Elena Flutterfly.
-- 31906 and 31907 had no objective row at all, 31908 had the row with objectId 0, so none of the three could ever be completed.
-- Rollback: rollback_2026_11_29_55_world.sql
--   DELETE FROM `quest_objective` WHERE (`questId`=31906 AND `id`=269192) OR (`questId`=31907 AND `id`=269193); UPDATE `quest_objective` SET `objectId`=0 WHERE `questId`=31908 AND `id`=269194;
-- Source: objective ids, index and description ("Defeat Kela Grimtotem", "Defeat Zoltan", "Defeat Elena Flutterfly") from the 5.4.8-based reference
--   database (objectId 0 there); objectId = the tamer the objective names, as in the LegionCore 7.3.5 world quest objectives (type 11 with the tamer entry)
--   and as the sibling dailies 31871 (66352) and 31905 (66436) already have here. Quest titles are the tamer names; each tamer starts and ends its daily.
DELETE FROM `quest_objective` WHERE (`questId`=31906 AND `id`=269192) OR (`questId`=31907 AND `id`=269193);
INSERT INTO `quest_objective` (`questId`,`id`,`index`,`type`,`objectId`,`amount`,`flags`,`description`) VALUES
(31906,269192,1,11,66452,1,0,'Defeat Kela Grimtotem'),
(31907,269193,0,11,66442,1,0,'Defeat Zoltan');
UPDATE `quest_objective` SET `objectId`=66412 WHERE `questId`=31908 AND `id`=269194 AND `type`=11;
