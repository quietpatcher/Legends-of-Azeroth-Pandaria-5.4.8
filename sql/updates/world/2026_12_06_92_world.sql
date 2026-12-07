-- DB/Quests: quest 29310 "The Tipping Point": the Small Gravestone gossip gives the quest credit and plays the locket memory.
-- Rollback:
--   DELETE FROM `smart_scripts` WHERE (`source_type`=1 AND `entryorguid`=208791) OR (`source_type`=0 AND `entryorguid` IN (53292,53293));
--   DELETE FROM `creature_text` WHERE `CreatureID` IN (53292,53293);
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=15 AND `SourceGroup`=12837 AND `SourceEntry`=0;
--   UPDATE `gameobject_template` SET `AIName`='' WHERE `entry`=208791;
--   UPDATE `creature_template` SET `AIName`='' WHERE `entry` IN (53292,53293);
-- Source: Wowhead quest 29310 (objective "Look deeper into Leyara's memories" = credit for NPC 53302 "Locket C Event Controller"); Wowhead
--   quest 29310, object 208791 and NPC 53292/53293 comments (patch 4.1/4.2/5.0.3) with the memory lines and their order, spoken by Leyara and
--   Fandral Staghelm; client broadcast texts 51844-51852 and 51856 with their sound ids; client spells 98747/98748 summon 53292/53293, the
--   positions are the spell target positions of these two spells.
-- Not confirmed (no sniff): timing and facing of the scene; the credit is given directly by the grave (action 33 for 53302) and the script
--   summons the two figures directly instead of casting the client spells; the condition (option only while quest 29310 is active) is derived
--   from the option text. Game object 208791 already had gossip menu 12837 option 0 "Present the Smoke-Stained Locket." but no script.
UPDATE `gameobject_template` SET `AIName`='SmartGameObjectAI' WHERE `entry`=208791;
UPDATE `creature_template` SET `AIName`='SmartAI' WHERE `entry` IN (53292,53293);

DELETE FROM `smart_scripts` WHERE (`source_type`=1 AND `entryorguid`=208791) OR (`source_type`=0 AND `entryorguid` IN (53292,53293));
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(208791,1,0,1,62,0,100,0,12837,0,0,0,72,0,0,0,0,0,0,7,0,0,0,0,0,0,0,'Small Gravestone - On Gossip Select (Present the Smoke-Stained Locket) - Close Gossip'),
(208791,1,1,0,61,0,100,0,0,0,0,0,33,53302,0,0,0,0,0,7,0,0,0,0,0,0,0,'Small Gravestone - Linked To Id 0 - Quest Credit Locket C Event Controller'),
(208791,1,2,3,62,0,100,0,12837,0,0,0,12,53292,3,55000,0,0,0,8,0,0,0,5212.75,-1255.55,1371.56,1.68,'Small Gravestone - On Gossip Select - Summon Leyara (memory)'),
(208791,1,3,0,61,0,100,0,0,0,0,0,12,53293,3,55000,0,0,0,8,0,0,0,5210.98,-1238.68,1375.28,4.82,'Small Gravestone - Linked To Id 2 - Summon Fandral Staghelm (memory)'),
(53292,0,0,0,1,0,100,1,1000,1000,0,0,1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Leyara - Out Of Combat 1s (memory) - Say Line 0'),
(53292,0,1,0,1,0,100,1,6000,6000,0,0,1,1,0,0,0,0,0,1,0,0,0,0,0,0,0,'Leyara - Out Of Combat 6s (memory) - Say Line 1'),
(53292,0,2,0,1,0,100,1,17000,17000,0,0,1,2,0,0,0,0,0,1,0,0,0,0,0,0,0,'Leyara - Out Of Combat 17s (memory) - Say Line 2'),
(53292,0,3,0,1,0,100,1,26000,26000,0,0,1,3,0,0,0,0,0,1,0,0,0,0,0,0,0,'Leyara - Out Of Combat 26s (memory) - Say Line 3'),
(53292,0,4,0,1,0,100,1,36000,36000,0,0,1,4,0,0,0,0,0,1,0,0,0,0,0,0,0,'Leyara - Out Of Combat 36s (memory) - Say Line 4'),
(53292,0,5,0,1,0,100,1,49000,49000,0,0,1,5,0,0,0,0,0,1,0,0,0,0,0,0,0,'Leyara - Out Of Combat 49s (memory) - Say Line 5'),
(53293,0,0,0,1,0,100,1,13000,13000,0,0,1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,'Fandral Staghelm - Out Of Combat 13s (memory) - Say Line 0'),
(53293,0,1,0,1,0,100,1,20000,20000,0,0,1,1,0,0,0,0,0,1,0,0,0,0,0,0,0,'Fandral Staghelm - Out Of Combat 20s (memory) - Say Line 1'),
(53293,0,2,0,1,0,100,1,30000,30000,0,0,1,2,0,0,0,0,0,1,0,0,0,0,0,0,0,'Fandral Staghelm - Out Of Combat 30s (memory) - Say Line 2'),
(53293,0,3,0,1,0,100,1,41000,41000,0,0,1,3,0,0,0,0,0,1,0,0,0,0,0,0,0,'Fandral Staghelm - Out Of Combat 41s (memory) - Say Line 3');

DELETE FROM `creature_text` WHERE `CreatureID` IN (53292,53293);
INSERT INTO `creature_text` (`CreatureID`,`GroupID`,`ID`,`Text`,`Type`,`Language`,`Probability`,`Emote`,`Duration`,`Sound`,`SoundType`,`BroadcastTextId`,`TextRange`,`comment`) VALUES
(53292,0,0,'I tried to save you Istaria, but I was too weak.',12,0,100,0,0,24911,0,51844,0,'Leyara - locket memory'),
(53292,1,0,'Fandral would never have allowed the Horde to attack our home! And who did Malfurion send to defend us? No one!',12,0,100,0,0,24913,0,51845,0,'Leyara - locket memory'),
(53292,2,0,'Who''s there?',12,0,100,0,0,24914,0,51847,0,'Leyara - locket memory'),
(53292,3,0,'Fandral! You escaped from prison?',12,0,100,0,0,24915,0,51849,0,'Leyara - locket memory'),
(53292,4,0,'What is this power? What have you become?',12,0,100,0,0,24916,0,51851,0,'Leyara - locket memory'),
(53292,5,0,'Leyara nods.',16,0,100,0,0,0,0,51856,0,'Leyara - locket memory'),
(53293,0,0,'Your anger is not misguided.',12,0,100,0,0,24490,0,51846,0,'Fandral Staghelm - locket memory'),
(53293,1,0,'One who shares your pain. One who offers you the power to assuage it.',12,0,100,0,0,24491,0,51848,0,'Fandral Staghelm - locket memory'),
(53293,2,0,'I was rescued by some new allies. I''m sorry I was not here sooner.',12,0,100,0,0,24492,0,51850,0,'Fandral Staghelm - locket memory'),
(53293,3,0,'You will learn in due time, my daughter. Come with me. Together, we will bring vengeance to those who have wronged us...',12,0,100,0,0,24494,0,51852,0,'Fandral Staghelm - locket memory');

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=15 AND `SourceGroup`=12837 AND `SourceEntry`=0;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(15,12837,0,0,0,9,0,29310,0,0,0,0,0,'','Small Gravestone - Gossip option only while quest 29310 The Tipping Point is active');
