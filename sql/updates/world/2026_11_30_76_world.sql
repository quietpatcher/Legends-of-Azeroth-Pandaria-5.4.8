-- Caught Unawares (29197): the field druids greet the player, Thisalee Crow is attacked in waves, each druid says farewell when its objective is done.
-- Rollback: DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceGroup`=1 AND `SourceEntry` IN (52906,52907,52903) AND `SourceId`=0; DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceGroup` IN (5,6,7) AND `SourceEntry`=52557 AND `SourceId`=0; DELETE FROM `smart_scripts` WHERE `entryorguid` IN (52906,52907,52903) AND `source_type`=0; DELETE FROM `smart_scripts` WHERE `entryorguid`=5290700 AND `source_type`=9; DELETE FROM `smart_scripts` WHERE `entryorguid`=52557 AND `source_type`=0 AND `id` IN (4,5,6); DELETE FROM `creature_text` WHERE (`CreatureID`=52906 AND `GroupID`=2) OR (`CreatureID`=52907 AND `GroupID`=2) OR (`CreatureID`=52903 AND `GroupID`=3); UPDATE `creature_template` SET `AIName`='' WHERE `entry` IN (52906,52907,52903);
-- Source: retail video of the quest (Cataclysm 4.x, chat log): on arrival "Protect Thisalee from the fire elementals!" followed by Thisalee's greeting, the farewell at
-- "Kill elementals near Thisalee: 6/6"; the same pair for Elderlimb and for Tholo ("Look, Anren! ..." answered by an Anren line). The warning lines are broadcast_text
-- 51518 / 51524 / 51522 (5.4.8). They come with the "Protecting ..." area aura, so the greeting range is the aura radius (Spell.dbc: 98613 and 98614 50 yd, 97890 60 yd).
-- Waves: the 4.3.4 sniff has no Raging Invader standing near Thisalee (11 near Elderlimb, 8 near Tholo and Anren), Wowhead quest 29197 comment: "The MOBs are
-- attacking Thisalee in groups ... coming thick and fast"; LegionCore 7.3.5 world data (reference only) summons six Raging Invaders 52557 per approach at
-- 4638.85 -2000.07 1192.01 with a 90 s cooldown. Taken over: the point, six per approach and the cooldown; they come as two groups of three and attack Thisalee.
-- Not sourced and therefore approximate: the size of a group and the seconds between groups; the chat type of the warning line (sent as a raid boss whisper).
-- The greeting needs quest 29197 in the log with that objective still open (objective ids 265258 Elderlimb, 265259 Thisalee, 265260 Tholo and Anren), so the
-- spawns of the same entries at the Sanctuary (phase 432 and 425) never react. The farewell row repeats when the player keeps killing there after 6/6.

UPDATE `creature_template` SET `AIName`='SmartAI' WHERE `entry` IN (52906,52907,52903);

DELETE FROM `creature_text` WHERE (`CreatureID`=52906 AND `GroupID`=2) OR (`CreatureID`=52907 AND `GroupID`=2) OR (`CreatureID`=52903 AND `GroupID`=3);
INSERT INTO `creature_text` (`CreatureID`,`GroupID`,`ID`,`Text`,`Type`,`Language`,`Probability`,`Emote`,`Duration`,`Sound`,`SoundType`,`BroadcastTextId`,`TextRange`,`comment`) VALUES
(52906,2,0,'Protect Elderlimb from the fire elementals!',42,0,100,0,0,0,0,51524,0,'Elderlimb - Caught Unawares - warning to the player'),
(52907,2,0,'Protect Thisalee from the fire elementals!',42,0,100,0,0,0,0,51518,0,'Thisalee Crow - Caught Unawares - warning to the player'),
(52903,3,0,'Protect Tholo and Anren from the fire elementals!',42,0,100,0,0,0,0,51522,0,'Tholo Whitehoof - Caught Unawares - warning to the player');

DELETE FROM `smart_scripts` WHERE `entryorguid` IN (52906,52907,52903) AND `source_type`=0;
DELETE FROM `smart_scripts` WHERE `entryorguid`=5290700 AND `source_type`=9;
DELETE FROM `smart_scripts` WHERE `entryorguid`=52557 AND `source_type`=0 AND `id` IN (4,5,6);
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(52906,0,0,1,10,0,100,0,1,60,90000,90000,0,1,2,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Elderlimb - OOC LoS (Caught Unawares, objective open) - Say warning'),
(52906,0,1,0,61,0,100,0,0,0,0,0,0,1,0,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Elderlimb - Linked - Say greeting'),
(52907,0,0,1,10,0,100,0,1,50,90000,90000,0,1,2,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Thisalee Crow - OOC LoS (Caught Unawares, objective open) - Say warning'),
(52907,0,1,2,61,0,100,0,0,0,0,0,0,1,0,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Thisalee Crow - Linked - Say greeting'),
(52907,0,2,0,61,0,100,0,0,0,0,0,0,80,5290700,2,0,0,0,0,1,0,0,0,0,0,0,0,0,'Thisalee Crow - Linked - Run Raging Invader waves'),
(52903,0,0,1,10,0,100,0,1,50,90000,90000,0,1,3,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Tholo Whitehoof - OOC LoS (Caught Unawares, objective open) - Say warning'),
(52903,0,1,2,61,0,100,0,0,0,0,0,0,1,0,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Tholo Whitehoof - Linked - Say greeting'),
(52903,0,2,0,61,0,100,0,0,0,0,0,0,1,0,0,0,0,0,0,19,52904,20,0,0,0,0,0,0,'Tholo Whitehoof - Linked - Anren Shadowseeker answers'),
(5290700,9,0,0,0,0,100,0,2000,2000,0,0,0,12,52557,4,60000,0,1,0,8,0,0,0,0,4638.85,-2000.07,1192.01,1.75,'Thisalee Crow - Waves - Summon Raging Invader (group 1)'),
(5290700,9,1,0,0,0,100,0,0,0,0,0,0,12,52557,4,60000,0,1,0,8,0,0,0,0,4638.85,-2000.07,1192.01,1.75,'Thisalee Crow - Waves - Summon Raging Invader (group 1)'),
(5290700,9,2,0,0,0,100,0,0,0,0,0,0,12,52557,4,60000,0,1,0,8,0,0,0,0,4638.85,-2000.07,1192.01,1.75,'Thisalee Crow - Waves - Summon Raging Invader (group 1)'),
(5290700,9,3,0,0,0,100,0,10000,10000,0,0,0,12,52557,4,60000,0,1,0,8,0,0,0,0,4638.85,-2000.07,1192.01,1.75,'Thisalee Crow - Waves - Summon Raging Invader (group 2)'),
(5290700,9,4,0,0,0,100,0,0,0,0,0,0,12,52557,4,60000,0,1,0,8,0,0,0,0,4638.85,-2000.07,1192.01,1.75,'Thisalee Crow - Waves - Summon Raging Invader (group 2)'),
(5290700,9,5,0,0,0,100,0,0,0,0,0,0,12,52557,4,60000,0,1,0,8,0,0,0,0,4638.85,-2000.07,1192.01,1.75,'Thisalee Crow - Waves - Summon Raging Invader (group 2)'),
(52557,0,4,0,6,0,100,0,0,0,0,0,0,1,1,0,0,0,0,0,19,52906,60,0,0,0,0,0,0,'Raging Invader - On Death (killer finished ''near Elderlimb'') - Elderlimb says farewell'),
(52557,0,5,0,6,0,100,0,0,0,0,0,0,1,1,0,0,0,0,0,19,52907,60,0,0,0,0,0,0,'Raging Invader - On Death (killer finished ''near Thisalee'') - Thisalee Crow says farewell'),
(52557,0,6,0,6,0,100,0,0,0,0,0,0,1,1,0,0,0,0,0,19,52903,60,0,0,0,0,0,0,'Raging Invader - On Death (killer finished ''near Tholo and Anren'') - Tholo Whitehoof says farewell');

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceGroup`=1 AND `SourceEntry` IN (52906,52907,52903) AND `SourceId`=0;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceGroup` IN (5,6,7) AND `SourceEntry`=52557 AND `SourceId`=0;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(22,1,52906,0,0,9,0,29197,0,0,0,0,0,'','Elderlimb - greeting only with Caught Unawares in the log'),
(22,1,52906,0,0,48,0,265258,0,0,1,0,0,'','Elderlimb - greeting only while ''Kill elementals near Elderlimb'' is open'),
(22,1,52907,0,0,9,0,29197,0,0,0,0,0,'','Thisalee Crow - greeting and waves only with Caught Unawares in the log'),
(22,1,52907,0,0,48,0,265259,0,0,1,0,0,'','Thisalee Crow - greeting and waves only while ''Kill elementals near Thisalee'' is open'),
(22,1,52903,0,0,9,0,29197,0,0,0,0,0,'','Tholo Whitehoof - greeting only with Caught Unawares in the log'),
(22,1,52903,0,0,48,0,265260,0,0,1,0,0,'','Tholo Whitehoof - greeting only while ''Kill elementals near Tholo and Anren'' is open'),
(22,5,52557,0,0,1,0,97890,0,0,0,0,0,'','Raging Invader - Elderlimb farewell only if the killer has aura 97890 Protecting Elderlimb'),
(22,5,52557,0,0,48,0,265258,0,0,0,0,0,'','Raging Invader - Elderlimb farewell only once ''Kill elementals near Elderlimb'' is complete'),
(22,6,52557,0,0,1,0,98613,0,0,0,0,0,'','Raging Invader - Thisalee farewell only if the killer has aura 98613 Protecting Thisalee'),
(22,6,52557,0,0,48,0,265259,0,0,0,0,0,'','Raging Invader - Thisalee farewell only once ''Kill elementals near Thisalee'' is complete'),
(22,7,52557,0,0,1,0,98614,0,0,0,0,0,'','Raging Invader - Tholo farewell only if the killer has aura 98614 Protecting Tholo and Anren'),
(22,7,52557,0,0,48,0,265260,0,0,0,0,0,'','Raging Invader - Tholo farewell only once ''Kill elementals near Tholo and Anren'' is complete');
