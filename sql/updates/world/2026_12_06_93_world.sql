-- DB/Quests: quest 29437 "The Fallen Guardian": Alysra turns hostile on the gossip accusation, and the end scene (Druids of the Flame, Leyara, Alysrazor) plays after her death instead of standing in the world permanently.
-- Rollback:
--   DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid` IN (54314,54315,54316,54382);
--   DELETE FROM `creature_text` WHERE `CreatureID` IN (54314,54316,54315,54382);
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=15 AND `SourceGroup`=12990 AND `SourceEntry`=0;
--   UPDATE `creature_template` SET `AIName`='' WHERE `entry` IN (54314,54315,54316,54382);
--   DELETE FROM `creature` WHERE `guid` IN (298623,298624,298625,298626,298627,298628,298629,298630,298631,298650);
--   INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES (298623,54316,1,616,5625,1,1,0,0,25204,0,5658.78,-3030.39,1559.51,2.07694,300,0,3,0,77490,8908,1,0,0,0,0,0,'',0,0);
--   INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES (298624,54316,1,616,5625,1,1,0,0,25204,0,5631.98,-3026,1560.79,0.802851,300,0,3,0,77490,8908,1,0,0,0,0,0,'',0,0);
--   INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES (298625,54316,1,616,5625,1,1,0,0,25204,0,5629.43,-3004.09,1565.92,5.70723,300,0,3,0,77490,8908,1,0,0,0,0,0,'',0,0);
--   INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES (298626,54315,1,616,5625,1,1,0,0,27824,0,5658.46,-3002.82,1569.95,3.68265,300,0,3,0,3874500,445400,1,0,0,0,0,0,'',0,0);
--   INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES (298627,54316,1,616,5625,1,1,0,0,25204,0,5658.98,-2989.67,1560.78,4.15388,300,0,3,0,77490,8908,1,0,0,0,0,0,'',0,0);
--   INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES (298628,54316,1,616,5625,1,1,0,0,25204,0,5644.28,-3031.78,1559.51,1.5708,300,0,3,0,77490,8908,1,0,0,0,0,0,'',0,0);
--   INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES (298629,54316,1,616,5625,1,1,0,0,25204,0,5627.1,-3019.95,1560.79,0.244346,300,0,3,0,77490,8908,1,0,0,0,0,0,'',0,0);
--   INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES (298630,54316,1,616,5625,1,1,0,0,25204,0,5630.52,-2996.46,1559.32,4.97419,300,0,3,0,77490,8908,1,0,0,0,0,0,'',0,0);
--   INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES (298631,54316,1,616,5625,1,1,0,0,25204,0,5641.21,-2992.11,1559.51,4.97419,300,0,3,0,77490,8908,1,0,0,0,0,0,'',0,0);
--   INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `phaseId`, `phaseGroup`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `npcflag2`, `unit_flags`, `unit_flags2`, `dynamicflags`, `ScriptName`, `walk_mode`, `VerifiedBuild`) VALUES (298650,54382,1,616,5625,0,1,0,0,38778,0,5644.48,-3012.8,1560.88,3.19395,300,0,5,0,25767600,100,1,0,0,0,0,0,'',0,0);
-- Source: Wowhead quest 29437 (objective "Alysra slain" = kill NPC 54314) and quest comments (patch 4.1/4.2/5.0.4): the player asks Alysra the
--   gossip question, she yells her answer and attacks, after she is slain the Druids of the Flame show up ("We are too late! They killed her, as
--   Fandral predicted."), Leyara arrives ("No, the Firelord has already claimed this one for his own. Do you doubt his power?"), Alysrazor rises
--   from the remains ("Reborn in flame!") and flies off; client broadcast texts 52825 (Alysra, sound 24440), 52962, 52963, 52325 (sound 24437);
--   client creature template spells of NPC 54314: Chaotic Growth 101328/101329, Living Firebolt 101325, Living Flame 101321 (Spell.dbc).
--   Gossip menu 12990 option 0 (broadcast text 52961) already existed but NPC 54314 had no script.
--   Wowhead (Mists of Pandaria Classic) map pins: 8 for Druid of the Flame 54316, 1 for Leyara 54315, 2 for Alysra and 2 for Alysrazor at
--   the same spot, which is where the scene actors are summoned (count only, the pins are percentages of the map).
-- Not confirmed (no sniff): hostile faction (14 is the plain hostile monster faction), spell timers, exact positions and facing of the
--   Druids and Leyara (those of the former static spawns, not sniffed data), timing of the scene, the fly-away point and duration of
--   Alysrazor, the speaker of text 52962 (a Druid of the Flame is assumed), the condition (option only while quest 29437 is active,
--   derived from the option text). The former static spawns of the scene actors (guids 298623-298631 and 298650) are removed because they stood in the world
--   permanently, attacked passers-by at about 19 yards and kept the Alysra gossip out of reach.
UPDATE `creature_template` SET `AIName`='SmartAI' WHERE `entry` IN (54314,54315,54316,54382);

DELETE FROM `creature` WHERE `guid` IN (298623,298624,298625,298626,298627,298628,298629,298630,298631,298650) AND `id` IN (54315,54316,54382);

DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid` IN (54314,54315,54316,54382);
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(54314,0,0,1,62,0,100,0,12990,0,0,0,72,0,0,0,0,0,0,7,0,0,0,0,0,0,0,'Alysra - On Gossip Select (accusation) - Close Gossip'),
(54314,0,1,2,61,0,100,0,0,0,0,0,81,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - Linked To Id 0 - Remove Gossip Flag'),
(54314,0,2,3,61,0,100,0,0,0,0,0,2,14,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - Linked To Id 1 - Set Hostile Faction'),
(54314,0,3,4,61,0,100,0,0,0,0,0,1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - Linked To Id 2 - Yell Line 0'),
(54314,0,4,0,61,0,100,0,0,0,0,0,49,0,0,0,0,0,0,7,0,0,0,0,0,0,0,'Alysra - Linked To Id 3 - Attack Invoker'),
(54314,0,5,6,25,0,100,0,0,0,0,0,2,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - On Reset - Default Faction'),
(54314,0,6,0,61,0,100,0,0,0,0,0,81,1,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - Linked To Id 5 - Restore Gossip Flag'),
(54314,0,7,0,0,0,100,0,2000,2000,8000,8000,11,101325,0,0,0,0,0,2,0,0,0,0,0,0,0,'Alysra - In Combat - Cast Living Firebolt'),
(54314,0,8,0,0,0,100,0,6000,6000,12000,12000,11,101328,0,0,0,0,0,2,0,0,0,0,0,0,0,'Alysra - In Combat - Cast Chaotic Growth'),
(54314,0,9,0,0,0,100,0,10000,10000,20000,20000,11,101321,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysra - In Combat - Cast Living Flame'),
(54314,0,10,11,6,0,100,0,0,0,0,0,12,54315,3,40000,0,0,0,8,0,0,0,5658.46,-3002.82,1569.95,3.68265,'Alysra - On Death - Summon Leyara'),
(54314,0,11,12,61,0,100,0,0,0,0,0,12,54316,3,40000,0,0,0,8,0,0,0,5658.78,-3030.39,1559.51,2.07694,'Alysra - Linked To Id 10 - Summon Druid of the Flame 1'),
(54314,0,12,13,61,0,100,0,0,0,0,0,12,54316,3,40000,0,0,0,8,0,0,0,5631.98,-3026,1560.79,0.802851,'Alysra - Linked To Id 11 - Summon Druid of the Flame 2'),
(54314,0,13,14,61,0,100,0,0,0,0,0,12,54316,3,40000,0,0,0,8,0,0,0,5629.43,-3004.09,1565.92,5.70723,'Alysra - Linked To Id 12 - Summon Druid of the Flame 3'),
(54314,0,14,15,61,0,100,0,0,0,0,0,12,54316,3,40000,0,0,0,8,0,0,0,5658.98,-2989.67,1560.78,4.15388,'Alysra - Linked To Id 13 - Summon Druid of the Flame 4'),
(54314,0,15,16,61,0,100,0,0,0,0,0,12,54316,3,40000,0,0,0,8,0,0,0,5644.28,-3031.78,1559.51,1.5708,'Alysra - Linked To Id 14 - Summon Druid of the Flame 5'),
(54314,0,16,17,61,0,100,0,0,0,0,0,12,54316,3,40000,0,0,0,8,0,0,0,5627.1,-3019.95,1560.79,0.244346,'Alysra - Linked To Id 15 - Summon Druid of the Flame 6'),
(54314,0,17,18,61,0,100,0,0,0,0,0,12,54316,3,40000,0,0,0,8,0,0,0,5630.52,-2996.46,1559.32,4.97419,'Alysra - Linked To Id 16 - Summon Druid of the Flame 7'),
(54314,0,18,0,61,0,100,0,0,0,0,0,12,54316,3,40000,0,0,0,8,0,0,0,5641.21,-2992.11,1559.51,4.97419,'Alysra - Linked To Id 17 - Summon Druid of the Flame 8'),
(54315,0,0,0,54,0,100,0,0,0,0,0,8,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Leyara - On Summoned - Passive'),
(54315,0,1,0,1,0,100,1,2000,2000,0,0,1,0,0,0,0,0,0,9,54316,0,80,0,0,0,0,'Leyara - Out Of Combat 2s - Druid of the Flame Says Line 0'),
(54315,0,2,0,1,0,100,1,7000,7000,0,0,1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Leyara - Out Of Combat 7s - Say Line 0'),
(54315,0,3,0,1,0,100,1,13000,13000,0,0,12,54382,3,30000,0,0,0,8,0,0,0,5644.48,-3012.8,1560.88,3.19395,'Leyara - Out Of Combat 13s - Summon Alysrazor'),
(54316,0,0,0,54,0,100,0,0,0,0,0,8,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Druid of the Flame - On Summoned - Passive'),
(54382,0,0,1,54,0,100,0,0,0,0,0,8,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysrazor - On Summoned - Passive'),
(54382,0,1,0,61,0,100,0,0,0,0,0,1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysrazor - Linked To Id 0 - Yell Line 0'),
(54382,0,2,3,1,0,100,1,5000,5000,0,0,60,1,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysrazor - Out Of Combat 5s - Set Fly'),
(54382,0,3,0,61,0,100,0,0,0,0,0,69,1,0,0,0,0,0,8,0,0,0,5560,-3040,1680,0,'Alysrazor - Linked To Id 2 - Fly Away'),
(54382,0,4,0,1,0,100,1,14000,14000,0,0,41,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Alysrazor - Out Of Combat 14s - Despawn');

DELETE FROM `creature_text` WHERE `CreatureID` IN (54314,54316,54315,54382);
INSERT INTO `creature_text` (`CreatureID`,`GroupID`,`ID`,`Text`,`Type`,`Language`,`Probability`,`Emote`,`Duration`,`Sound`,`SoundType`,`BroadcastTextId`,`TextRange`,`comment`) VALUES
(54314,0,0,'No, NO! I didn''t "betray" the dragonflights. We were all betrayed. Ysera was lost in a dream while this whole world came undone.',14,0,100,0,0,24440,0,52825,0,'Alysra - accusation answer'),
(54316,0,0,'We are too late! They killed her, as Fandral predicted.',12,0,100,0,0,0,0,52962,0,'Druid of the Flame - Alysra slain'),
(54315,0,0,'No, the Firelord has already claimed this one for his own. Do you doubt his power?',12,0,100,0,0,0,0,52963,0,'Leyara - Alysra slain'),
(54382,0,0,'Reborn in flame!',14,0,100,0,0,24437,0,52325,0,'Alysrazor - reborn');

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=15 AND `SourceGroup`=12990 AND `SourceEntry`=0;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(15,12990,0,0,0,9,0,29437,0,0,0,0,0,'','Alysra - Gossip option only while quest 29437 The Fallen Guardian is active');
