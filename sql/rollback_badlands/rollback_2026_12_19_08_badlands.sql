-- Rollback of 2026_12_19_08_world.sql (values read from world on dev before the update).
DELETE FROM `quest_poi` WHERE `QuestID`='27714' AND `Idx1`='1';
DELETE FROM `quest_poi` WHERE `QuestID`='27714' AND `Idx1`='2';
DELETE FROM `quest_poi` WHERE `QuestID`='27715' AND `Idx1`='0';
DELETE FROM `quest_poi` WHERE `QuestID`='27715' AND `Idx1`='2';
DELETE FROM `quest_poi` WHERE `QuestID`='27715' AND `Idx1`='3';
DELETE FROM `quest_poi` WHERE `QuestID`='27715' AND `Idx1`='4';
REPLACE INTO `quest_poi` (`QuestID`,`Idx1`,`ObjectiveIndex`,`QuestObjectiveId`,`MapID`,`WorldMapAreaId`,`Floor`,`Priority`,`Flags`,`VerifiedBuild`) VALUES ('27714','1','1','255438','0','17','0','1','1','0');
REPLACE INTO `quest_poi` (`QuestID`,`Idx1`,`ObjectiveIndex`,`QuestObjectiveId`,`MapID`,`WorldMapAreaId`,`Floor`,`Priority`,`Flags`,`VerifiedBuild`) VALUES ('27714','2','2','0','0','17','0','2','7','0');
REPLACE INTO `quest_poi` (`QuestID`,`Idx1`,`ObjectiveIndex`,`QuestObjectiveId`,`MapID`,`WorldMapAreaId`,`Floor`,`Priority`,`Flags`,`VerifiedBuild`) VALUES ('27715','0','0','255419','0','17','0','4','1','0');
REPLACE INTO `quest_poi` (`QuestID`,`Idx1`,`ObjectiveIndex`,`QuestObjectiveId`,`MapID`,`WorldMapAreaId`,`Floor`,`Priority`,`Flags`,`VerifiedBuild`) VALUES ('27715','2','2','255421','0','17','0','1','1','0');
REPLACE INTO `quest_poi` (`QuestID`,`Idx1`,`ObjectiveIndex`,`QuestObjectiveId`,`MapID`,`WorldMapAreaId`,`Floor`,`Priority`,`Flags`,`VerifiedBuild`) VALUES ('27715','3','3','255422','0','17','0','2','7','0');
REPLACE INTO `quest_poi` (`QuestID`,`Idx1`,`ObjectiveIndex`,`QuestObjectiveId`,`MapID`,`WorldMapAreaId`,`Floor`,`Priority`,`Flags`,`VerifiedBuild`) VALUES ('27715','4','0','255419','0','17','0','3','7','0');
