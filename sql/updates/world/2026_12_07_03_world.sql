-- DB/Quests: Lost Isles, quest 25267 "Message for Garrosh": the Battleworg at Bladefist Bay can be ridden (spellclick summons the vehicle Battleworg 39611 and the player rides it) while the quest is active.
-- Rollback:
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=18 AND `SourceGroup`=39610 AND `SourceEntry`=74031;
--   DELETE FROM `npc_spellclick_spells` WHERE `npc_entry`=39610 AND `spell_id`=74031;
--   UPDATE `creature_template` SET `npcflag`=0 WHERE `entry`=39610;
-- Source: client spell data (build 18414, Spell.dbc/SpellEffect.dbc): spell 74031 "Message For Garrosh: Summon Battleworg" = summon of NPC 39611 in a vehicle summon slot (properties 827) with
--   base points 74030; spell 74030 "Riding Battleworg" = Control Vehicle aura, tooltip "Riding a battleworg to Grommash Hold inside of Orgrimmar" (Wowhead, spell 74030). The quest text says
--   "Take my battleworg" (quest 25267; Ten Ton Hammer goblin walkthrough: he "offers you his battleworg for faster travel"). NPC 39611 is "spawned via a script" (Tauri and Wowhead: no location), VehicleId 802 whose
--   seat has the can-control flag (VehicleSeat.dbc). No world database we have (Legion 7.3.5, the 4.3.4 and the other reference cores) has a row for 74030/74031, a spellclick for 39610/39611 or a spawn of 39611.
-- Not sourced: which creature carries the spellclick in retail (assumed the standing Battleworg 39610 next to the Kor'kron Loyalist), the exact conditions, whether the ride is driven by the player or follows a fixed path (seat flag says
--   driven), the summon and destination behaviour. Needs a player-path replay before it counts.
UPDATE `creature_template` SET `npcflag`=`npcflag`|16777216 WHERE `entry`=39610;

DELETE FROM `npc_spellclick_spells` WHERE `npc_entry`=39610 AND `spell_id`=74031;
INSERT INTO `npc_spellclick_spells` (`npc_entry`,`spell_id`,`cast_flags`,`user_type`) VALUES (39610,74031,1,0);

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=18 AND `SourceGroup`=39610 AND `SourceEntry`=74031;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(18,39610,74031,0,0,9,0,25267,0,0,0,0,0,'','Battleworg - Required quest active for spellclick (Message for Garrosh)'),
(18,39610,74031,0,0,8,0,25267,0,0,1,0,0,'','Battleworg - Forbidden rewarded quest for spellclick (Message for Garrosh)');
