-- Rollback:
--   UPDATE `creature_template` SET `ScriptName`='' WHERE `entry`=39582;
--   DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=39598 AND `id`=0;
--   INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
--   (39598,0,0,0,27,0,100,0,0,0,0,0,0,33,39582,0,0,0,0,0,7,0,0,0,0,0,0,0,0,'Ultimate Footbomb Uniform');
-- Source: quest 25251 Final Confrontation. Objective "Ultimate Footbomb Uniform" (credit 39592) comes from the ride spell 73989
--   (5.4.8 SpellEffect.dbc: effect 90 kill credit 39592); objective "Trade Prince Gallywix dealt with" (credit 39582) belongs to the fight.
--   Cause of the defect: the Ultimate Footbomb Uniform vehicle 39598 gave credit 39582 the moment a goblin boarded it (smart script
--   event 27 -> action 33); neither the Cataclysm Preservation sniff DB nor the Legion 7.3.5 world dump has that row (Legion gives the
--   credit when Gallywix is beaten). Wowhead quest text: "Thrall's down at the Gallywix Docks fighting the Trade Prince right now!";
--   FactionTemplate.dbc: Thrall's faction 2239 lists faction 14 (Gallywix) as its enemy.
-- Change: the boarding credit goes; Trade Prince Gallywix 39582 gets the script that runs the fight, his surrender and the talk with
--   Thrall 39594 (creature_text groups 0-11 of 39582 and 0-3 of 39594 already exist).
-- Needs the core build that contains the script (same build as 2026_11_29_10); without it the quest cannot be completed.
DELETE FROM `smart_scripts` WHERE `source_type`=0 AND `entryorguid`=39598 AND `id`=0 AND `event_type`=27 AND `action_type`=33;
UPDATE `creature_template` SET `ScriptName`='npc_lost_isles_gallywix_final' WHERE `entry`=39582;
