-- A Ritual of Flame (29195): scripted event on Nordune Ridge (controller 52967, Leyara 52863, power bar 97956), yell type for the lines that are yelled.
-- Rollback: UPDATE `creature_template` SET `ScriptName`='' WHERE `entry` IN (52863,52967); DELETE FROM `spell_script_names` WHERE `spell_id`=97956 AND `ScriptName`='spell_hyjal_ritual_of_flame_power_bar'; UPDATE `creature_text` SET `Type`=12 WHERE (`CreatureID`=52863 AND `GroupID` IN (0,1,2)) OR (`CreatureID` IN (52838,52845) AND `GroupID`=0);
-- Source: retail recordings of the quest (Cataclysm 4.2, screen and chat log with timestamps). The event runs in a loop for everyone on the Ridge:
--   the bar "Ritual Progress" rises steadily by about one point per second (44/105 to full in 59 s); when it is full it disappears and Leyara lands;
--   Hamuul yells 51490, 3 s later Malfurion yells 51491, 10 s after the landing Leyara yells 51482, at 21 s 51483, at 24 s 51484; she leaves wounded with the
--   say line 51485 and the quest shows complete right after it; 9 s later Hamuul says 51494 and Malfurion answers with 51495; 104 s after she left she lands again.
-- Spell.dbc / SpellEffect.dbc 5.4.8: 97956 A Ritual of Flame: Power Bar (Player) (alt power bar 63, maximum 105, periodic trigger of 100061 which is not in the
--   client data), 101481 Meteor Smash Birth - Leyara (transform 52863), 97723 Swift Flight Form (transform 53254 Leyara as a fire hawk).
-- 4.3.4 sniff: 30 of the 34 Charred Invaders 52853 of phase 426 stand at one point at the portal 208900 (4601.9 -2096.6 1238.6): they come through it one by one.
-- LegionCore 7.3.5 world data (reference only): the bar is cast on accept; Leyara turns hostile by a faction change, gives the credit 52863 to players within
--   20 yd, casts 97723 and flies to 4566.86 -2122.41 1268.04. Its gameobject 188875 does not exist in 5.4.8 and is not used: the portal is 208900.
-- Not sourced and therefore approximate (marked in the script): seconds between invaders and how many are alive at once, the health at which Leyara leaves
--   (20%; one recording shows her leaving with about 17% left, LegionCore uses 1%), the credit range, her flight path, the pause of the event when nobody on the
--   quest is on the Ridge.

UPDATE `creature_template` SET `ScriptName`='npc_hyjal_leyara_ritual' WHERE `entry`=52863;
UPDATE `creature_template` SET `ScriptName`='npc_hyjal_ritual_of_flame_controller' WHERE `entry`=52967;

DELETE FROM `spell_script_names` WHERE `spell_id`=97956 AND `ScriptName`='spell_hyjal_ritual_of_flame_power_bar';
INSERT INTO `spell_script_names` (`spell_id`,`ScriptName`) VALUES
(97956,'spell_hyjal_ritual_of_flame_power_bar');

-- Yelled in the recording: Leyara 51482-51484, Hamuul 51490, Malfurion 51491. Said: Leyara 51485, Hamuul 51494, Malfurion 51495.
UPDATE `creature_text` SET `Type`=14 WHERE `CreatureID`=52863 AND `GroupID` IN (0,1,2);
UPDATE `creature_text` SET `Type`=14 WHERE `CreatureID` IN (52838,52845) AND `GroupID`=0;
