-- Quests 31088 Crime and Punishment / 31090 Better With Age (Kor'ik 65365): follow 31087 Extending Our Coverage
-- and are both required for 31089 By the Sea, Nevermore (ExclusiveGroup -31088).
-- Quests 31680 / 31681 / 31682 are the Zer'ik versions of the same step, given by Zer'ik (65975) in Amberglow Hollow
-- after Kor'ik is exposed and killed in 31441 Corruption Runs Deep. 31680 / 31681 are both required (-31680).
-- Kor'ik stops offering 31088 / 31090 once 31441 is rewarded; a player who already did 31089 does not get the Zer'ik pair.
--   Source: warcraft.wiki.gg/wiki/Extending_Our_Coverage (Progression: "Crime and Punishment & Better With Age"),
--   warcraft.wiki.gg/wiki/Zer%27ik and /wiki/Corruption_Runs_Deep, wowhead.com/mop-classic/npc=65975 (starts 31680,
--   31681, 31682; ends 31680, 31681; map 48.0, 49.8), wowhead.com/mop-classic/quest=31088, 31089 (Start: Kor'ik).
--   The z coordinate and facing are taken from the Kor'ik spawn 531804, not from a source.

-- Rollback:
--   UPDATE `quest_template_addon` SET `PrevQuestID`=0, `ExclusiveGroup`=31088 WHERE `ID` IN (31088,31090);
--   UPDATE `quest_template_addon` SET `ExclusiveGroup`=31680 WHERE `ID` IN (31680,31681);
--   DELETE FROM `creature_queststarter` WHERE `quest` IN (31680,31681,31682);
--   INSERT INTO `creature_queststarter` (`id`,`quest`) VALUES (65365,31680),(65365,31681),(65365,31682);
--   DELETE FROM `creature_questender` WHERE `quest` IN (31680,31681);
--   INSERT INTO `creature_questender` (`id`,`quest`) VALUES (65365,31680),(65365,31681);
--   UPDATE `creature_template` SET `npcflag`=0 WHERE `entry`=65975;
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=19 AND `SourceEntry` IN (31088,31090,31680,31681);
--   DELETE FROM `creature` WHERE `guid`=99902125;
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceEntry`=60038 AND `SourceId`=0;
--   DELETE FROM `smart_scripts` WHERE `entryorguid`=60038 AND `source_type`=0;
--   INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_chance`,`action_type`,`action_param1`,`target_type`,`target_param1`,`comment`) VALUES
--   (60038,0,1,0,1,100,33,60038,21,15,'Credit Kill');

UPDATE `quest_template_addon` SET `PrevQuestID`=31087, `ExclusiveGroup`=-31088 WHERE `ID` IN (31088,31090);
UPDATE `quest_template_addon` SET `ExclusiveGroup`=-31680 WHERE `ID` IN (31680,31681);
DELETE FROM `creature_queststarter` WHERE `quest` IN (31680,31681,31682);
INSERT INTO `creature_queststarter` (`id`,`quest`) VALUES (65975,31680),(65975,31681),(65975,31682);
DELETE FROM `creature_questender` WHERE `quest` IN (31680,31681);
INSERT INTO `creature_questender` (`id`,`quest`) VALUES (65975,31680),(65975,31681);
UPDATE `creature_template` SET `npcflag`=2 WHERE `entry`=65975;
DELETE FROM `creature` WHERE `guid`=99902125;
INSERT INTO `creature` (`guid`,`id`,`map`,`zoneId`,`areaId`,`spawnMask`,`phaseMask`,`position_x`,`position_y`,`position_z`,`orientation`,`spawntimesecs`,`curhealth`) VALUES
(99902125,65975,870,6138,6432,1,1,-346.2,3550.64,40.9952,2.52015,300,393941);
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=19 AND `SourceEntry` IN (31088,31090,31680,31681);
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionValue1`,`NegativeCondition`,`Comment`) VALUES
(19,0,31088,0,0,8,31441,1,'Crime and Punishment (Kor''ik) - not after Corruption Runs Deep'),
(19,0,31090,0,0,8,31441,1,'Better With Age (Kor''ik) - not after Corruption Runs Deep'),
(19,0,31680,0,0,8,31441,0,'Crime and Punishment (Zer''ik) - Corruption Runs Deep rewarded'),
(19,0,31680,0,0,8,31089,1,'Crime and Punishment (Zer''ik) - step not already done with Kor''ik'),
(19,0,31681,0,0,8,31441,0,'Better With Age (Zer''ik) - Corruption Runs Deep rewarded'),
(19,0,31681,0,0,8,31089,1,'Better With Age (Zer''ik) - step not already done with Kor''ik');

-- Quests 30650 / 30655 Pandaren Prisoners: one prisoner (60038) gave all 8 credits, its out of combat update
-- repeated forever. Now: player within 15 yards with the quest active, one credit, prisoner despawns.
--   Source: wowhead.com/mop-classic/quest=30650 and warcraft.wiki.gg/wiki/Pandaren_Prisoners ("Free 8 Pandaren Prisoners").
DELETE FROM `smart_scripts` WHERE `entryorguid`=60038 AND `source_type`=0;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_chance`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`target_type`,`comment`) VALUES
(60038,0,0,1,10,100,1,15,60000,60000,1,33,60038,7,'Pandaren Prisoner - OOC LoS player - Kill credit'),
(60038,0,1,0,61,100,0,0,0,0,0,41,2000,1,'Pandaren Prisoner - Linked - Despawn');
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceEntry`=60038 AND `SourceId`=0;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionValue1`,`Comment`) VALUES
(22,1,60038,0,0,9,30650,'Pandaren Prisoner - quest 30650 active'),
(22,1,60038,0,1,9,30655,'Pandaren Prisoner - quest 30655 active');
