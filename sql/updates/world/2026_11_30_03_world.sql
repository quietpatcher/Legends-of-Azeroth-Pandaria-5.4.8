-- Eastern Plaguelands, Defenders of Darrowshire (27529) and its old twin 5211: the freed Darrowshire Spirit gives its credit and its thank-you stays open.
-- Entity: creature 11064 Darrowshire Spirit (creature_template, smart_scripts, one orphan condition).
-- Cause: 11064 had AIName SmartAI, no smart_scripts rows and ScriptName npc_darrowshire_spirit. The C++ script answers the click with
--   Player::TalkedToCreature, which credits talk-to objectives (type 3) only; the objective of 27529 (8) and 5211 (15) is type 0 with
--   object 11064, so the click gave no credit. It also set the spirit not selectable on the click, which closes the gossip window at once.
-- Source: Cataclysm Preservation Project world database (4.3.4 sniffs), creature 11064: no ScriptName, six SmartAI rows (60 s out of combat
--   despawn; on reset Spirit Spawn-in 17321, clear not selectable, Spirit Particles 17327; on gossip hello, once, kill credit 11064 to the
--   invoker and despawn after 10 s). The rows below are those six. Wowhead quest 27529: "Free 8 Darrowshire Spirits from the bodies of
--   Cannibal Ghouls, then speak with them".
-- Kept: gossip menu 3141 -> npc_text 3873 (already there, opened by the core once no script takes the click); the summons by 8530 (SmartAI)
--   and 8531/8532 (C++ npc_ghoul_flayer), each a 60 s summon. The C++ class npc_darrowshire_spirit stays in the source, unused.
-- The condition on smart row id 2 (SAI phase, from an older row layout) has no row to belong to and would now sit on a linked row; it goes.
-- Rollback:
--   DELETE FROM `smart_scripts` WHERE `entryorguid`=11064 AND `source_type`=0;
--   UPDATE `creature_template` SET `ScriptName`='npc_darrowshire_spirit' WHERE `entry`=11064;
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceGroup`=3 AND `SourceEntry`=11064 AND `SourceId`=0;
--   INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
--   (22,3,11064,0,0,101,1,1,0,0,1,0,0,'','Execute SAI only if only if target is not in phase 1');

UPDATE `creature_template` SET `AIName`='SmartAI', `ScriptName`='' WHERE `entry`=11064;

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceGroup`=3 AND `SourceEntry`=11064 AND `SourceId`=0;

DELETE FROM `smart_scripts` WHERE `entryorguid`=11064 AND `source_type`=0;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`action_type`,`action_param1`,`action_param2`,`target_type`,`comment`) VALUES
(11064,0,0,0,1,0,100,0,60000,60000,60000,60000,41,0,0,1,'Darrowshire Spirit - OOC - Despawn'),
(11064,0,1,2,11,0,100,0,0,0,0,0,11,17321,0,1,'Darrowshire Spirit - On Reset - Cast Spirit Spawn-in'),
(11064,0,2,3,61,0,100,0,0,0,0,0,19,33554432,0,1,'Darrowshire Spirit - On Reset - Remove Unit Flag Not selectable'),
(11064,0,3,0,61,0,100,0,0,0,0,0,11,17327,0,1,'Darrowshire Spirit - On Reset - Cast Spirit Particles'),
(11064,0,4,5,64,0,100,1,0,0,0,0,33,11064,0,7,'Darrowshire Spirit - On Gossip Hello - Kill Credit'),
(11064,0,5,0,61,0,100,1,0,0,0,0,41,10000,0,1,'Darrowshire Spirit - On Gossip Hello - Despawn after 10 seconds');
