-- Caught Unawares (29197): screen line "You must stay by ...'s side!" when the player leaves a druid whose objective is still open.
-- Rollback: DELETE FROM `spell_script_names` WHERE `spell_id` IN (97890,98613,98614) AND `ScriptName`='spell_hyjal_protecting_druid'; DELETE FROM `creature_text` WHERE (`CreatureID`=52906 AND `GroupID`=3) OR (`CreatureID`=52907 AND `GroupID`=3) OR (`CreatureID`=52903 AND `GroupID`=4);
-- Source: 5.4.8 broadcast_text 51552 "You must stay by Thisalee's side!", 51553 "You must stay by Tholo and Anren's side!", 51554 "You must stay by Elderlimb's
-- side!"; Spell.dbc 97890 Protecting Elderlimb, 98613 Protecting Thisalee, 98614 Protecting Tholo and Anren (area auras around each druid).
-- Not sourced and therefore approximate: the moment (on leaving the area aura with the objective open, taken from the wording of the line) and the chat type
-- (raid boss whisper, the same as the "Protect ..." line of 2026_11_30_76).

DELETE FROM `spell_script_names` WHERE `spell_id` IN (97890,98613,98614) AND `ScriptName`='spell_hyjal_protecting_druid';
INSERT INTO `spell_script_names` (`spell_id`,`ScriptName`) VALUES
(97890,'spell_hyjal_protecting_druid'),
(98613,'spell_hyjal_protecting_druid'),
(98614,'spell_hyjal_protecting_druid');

DELETE FROM `creature_text` WHERE (`CreatureID`=52906 AND `GroupID`=3) OR (`CreatureID`=52907 AND `GroupID`=3) OR (`CreatureID`=52903 AND `GroupID`=4);
INSERT INTO `creature_text` (`CreatureID`,`GroupID`,`ID`,`Text`,`Type`,`Language`,`Probability`,`Emote`,`Duration`,`Sound`,`SoundType`,`BroadcastTextId`,`TextRange`,`comment`) VALUES
(52906,3,0,'You must stay by Elderlimb''s side!',42,0,100,0,0,0,0,51554,0,'Elderlimb - Caught Unawares - player leaves the area'),
(52907,3,0,'You must stay by Thisalee''s side!',42,0,100,0,0,0,0,51552,0,'Thisalee Crow - Caught Unawares - player leaves the area'),
(52903,4,0,'You must stay by Tholo and Anren''s side!',42,0,100,0,0,0,0,51553,0,'Tholo Whitehoof - Caught Unawares - player leaves the area');
