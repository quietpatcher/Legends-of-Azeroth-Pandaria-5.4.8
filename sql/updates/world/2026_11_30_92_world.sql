-- Wandering Isle: Huojin Monk (65558) answers when "Balanced Perspective" (29784) is accepted (to-do 504).
-- What a player sees today: the monk says nothing when the quest is accepted.
-- Cause: entry 65558 has no script and no creature_text row.
-- Checked: 65558 has one spawn, starts 29784 and ends 29779, 29780 and 29781; broadcast_text 60618 is "See you at the dock!".
-- Change: ScriptName npc_huojin_monk_balanced and creature_text group 0 (said to the player on accept). The monk stays where
--   he is: he is the only spawn and the quest ender for other players.
-- Source: 5.4.8 broadcast text 60618; LegionCore 7.3.5 (GPL2) wandering_island.cpp mob_huojin_monk (line on accept of 29784).
-- Rollback (the values before this update):
--   UPDATE `creature_template` SET `ScriptName`='' WHERE `entry`=65558;
--   DELETE FROM `creature_text` WHERE `CreatureID`=65558 AND `GroupID`=0;

UPDATE `creature_template` SET `ScriptName`='npc_huojin_monk_balanced' WHERE `entry`=65558;

DELETE FROM `creature_text` WHERE `CreatureID`=65558 AND `GroupID`=0;
INSERT INTO `creature_text` (`CreatureID`,`GroupID`,`ID`,`Text`,`Type`,`Language`,`Probability`,`Emote`,`Duration`,`Sound`,`SoundType`,`BroadcastTextId`,`TextRange`,`comment`) VALUES
(65558,0,0,'See you at the dock!',12,0,100,0,0,0,0,60618,0,'Huojin Monk - on accept of 29784');
