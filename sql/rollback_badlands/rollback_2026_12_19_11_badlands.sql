-- Rollback of 2026_12_19_11_world.sql (values read from world on dev before the update).
REPLACE INTO `gameobject_queststarter` (`id`,`quest`) VALUES ('206335','27883');
REPLACE INTO `gameobject_queststarter` (`id`,`quest`) VALUES ('206336','27884');
DELETE FROM `quest_offer_reward` WHERE `ID`='27885';
DELETE FROM `quest_offer_reward` WHERE `ID`='27886';
DELETE FROM `quest_offer_reward` WHERE `ID`='27887';
