-- Pomfruit Pickup (quest 30231, Cook Tope): give Fresh Pomfruit (item 79250) a source.
-- Cause: item 79250 has no loot, gameobject, SmartAI or spell source on dev, so the objective (12 x 79250) cannot be reached.
-- The Pomfruit creature 58767 (83 spawns on map 870) exists but is not clickable: npcflag 0, no spellclick row.
-- Source: 5.4.8 client data (build 18414): spell 111626 has one effect, CREATE_ITEM 79250.
-- Source: ref_sf npc_spellclick_spells row (58767, 111626, cast_flags 3, user_type 0) and creature_template npcflag 16777216 (spellclick) on 58767.
-- Source: Wowhead MoP Classic quest 30231 and item 79250 comments: the fruit is picked directly from the tree (no kill, no firework needed),
--         and the fruit disappears from the tree when taken (branches respawn it). Tauri mop-shoot: respawn 3 min, 63 spawns.
-- cast_flags 3 = clicker casts on clicker (NPC_CLICK_CAST_CASTER_CLICKER | NPC_CLICK_CAST_TARGET_CLICKER), same as ref_sf.
-- The despawn after the click is the SmartAI event 73 (spellclick) + action 41 pattern already used on dev; the delay (1000 ms) is ours.
-- Rollback:
--   DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` = 58767 AND `spell_id` = 111626;
--   DELETE FROM `smart_scripts` WHERE `entryorguid` = 58767 AND `source_type` = 0;
--   UPDATE `creature_template` SET `npcflag` = `npcflag` & ~16777216, `AIName` = '' WHERE `entry` = 58767;
UPDATE `creature_template` SET `npcflag` = `npcflag` | 16777216, `AIName` = 'SmartAI' WHERE `entry` = 58767;

DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` = 58767 AND `spell_id` = 111626;
INSERT INTO `npc_spellclick_spells` (`npc_entry`,`spell_id`,`cast_flags`,`user_type`) VALUES
(58767,111626,3,0);

DELETE FROM `smart_scripts` WHERE `entryorguid` = 58767 AND `source_type` = 0;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(58767,0,0,0,73,0,100,0,0,0,0,0,0,41,1000,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Pomfruit - On spellclick - Despawn (fruit taken, respawns with the spawn timer)');
