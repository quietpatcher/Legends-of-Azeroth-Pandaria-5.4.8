-- DB/Quests: 32250 The Might of the Warchief: Garrosh Hellscream 67867 (summoned by 2026_11_25_60 on quest accept) follows the player but never attacks, so the level 90
-- Alliance Sentinels (67900/67901/68483, faction 11) only shoot the player. Make him fight like an escort: out of combat, every 2 s, start attacking the
-- closest living Alliance Sentinel/Footman/Priest within 35 yd of him (SMART_TARGET_CLOSEST_CREATURE; the generic closest-enemy target 25 left him idle).
-- He keeps following the player between fights through the follow event of 2026_11_25_60.
-- Rollback (back to the state after 2026_11_25_60):
--   UPDATE creature_template SET speed_walk=1, speed_run=1.14286, faction=1734 WHERE entry=67867;
--   DELETE FROM smart_scripts WHERE entryorguid=67867 AND source_type=0 AND id IN (4,5,6,7,8,9);
--   DELETE FROM smart_scripts WHERE entryorguid=68072 AND source_type=0;
--   INSERT INTO smart_scripts (entryorguid,source_type,id,link,event_type,event_phase_mask,event_chance,event_flags,event_param1,event_param2,event_param3,event_param4,event_param5,action_type,action_param1,action_param2,action_param3,action_param4,action_param5,action_param6,target_type,target_param1,target_param2,target_param3,target_param4,target_x,target_y,target_z,target_o,comment)
--     VALUES (68072,0,0,0,19,0,100,0,32250,0,0,0,0,12,67867,3,1800000,0,0,0,1,0,0,0,0,0,0,0,0,'Kor''kron Bodyguard - On quest 32250 accepted - Summon Garrosh Hellscream (30 min)');
-- Source: Warcraft Wiki "The Might of the Warchief" notes (Garrosh joins the party on accept, boss NPC 590M HP, fights the Alliance ambushes at Gro'tash/Grizzle)
--   and Wowhead mop-classic NPC 67867 (elite, hostile to Alliance). No existing combat script for 67867 was found (only the landing summon 68088 has a C++ script);
--   the retail script/sniff is not available, so this plain SmartAI attack event is an approximation, not a verified retail mechanism.
-- Notes: Garrosh has 1200x health, so he survives the Sentinels. With run speed 1.14 he reached the archers too late, so speed 2.2. Kills by Garrosh give the player no
--   quest credit (Creature::IsDamageEnoughForLootingAndReward needs 50% player damage), so Garrosh grants credit 67900 to the closest player when he kills an Alliance
--   Sentinel/Footman/Priest (SMART_EVENT_KILL, param4 = creature entry; kills by the player keep the normal credit, no double count). A second accept left the first
--   Garrosh alive, so the accept now despawns any existing 67867 first (link to the summon).
--   Faction: with 1734 (flags 1) Garrosh never engaged the Alliance (faction 11, enemy group 4/8); Gro'tash (faction 1735, flags 0) fights them, so Garrosh gets 1735 as well.

UPDATE creature_template SET speed_walk=2.2, speed_run=2.2, faction=1735 WHERE entry=67867;

DELETE FROM smart_scripts WHERE entryorguid=67867 AND source_type=0 AND id IN (4,5,6,7,8,9);
DELETE FROM smart_scripts WHERE entryorguid=68072 AND source_type=0;
INSERT INTO smart_scripts (entryorguid,source_type,id,link,event_type,event_phase_mask,event_chance,event_flags,event_param1,event_param2,event_param3,event_param4,event_param5,action_type,action_param1,action_param2,action_param3,action_param4,action_param5,action_param6,target_type,target_param1,target_param2,target_param3,target_param4,target_x,target_y,target_z,target_o,comment) VALUES
(67867,0,4,0,1,0,100,0,2000,2000,2000,2000,0,49,0,0,0,0,0,0,19,67900,35,0,0,0,0,0,0,'Garrosh Hellscream - Out of combat, every 2 s - Attack closest living Alliance Sentinel within 35 yd (assists the player)'),
(67867,0,8,0,1,0,100,0,2000,2000,2000,2000,0,49,0,0,0,0,0,0,19,67901,35,0,0,0,0,0,0,'Garrosh Hellscream - Out of combat, every 2 s - Attack closest living Alliance Footman within 35 yd (assists the player)'),
(67867,0,9,0,1,0,100,0,2000,2000,2000,2000,0,49,0,0,0,0,0,0,19,67902,35,0,0,0,0,0,0,'Garrosh Hellscream - Out of combat, every 2 s - Attack closest living Alliance Priest within 35 yd (assists the player)'),
(67867,0,5,0,5,0,100,0,0,0,0,67900,0,33,67900,0,0,0,0,0,21,100,0,0,0,0,0,0,0,'Garrosh Hellscream - On kill Alliance Sentinel - Quest credit 67900 (32250 slain) for the closest player'),
(67867,0,6,0,5,0,100,0,0,0,0,67901,0,33,67900,0,0,0,0,0,21,100,0,0,0,0,0,0,0,'Garrosh Hellscream - On kill Alliance Footman - Quest credit 67900 (32250 slain) for the closest player'),
(67867,0,7,0,5,0,100,0,0,0,0,67902,0,33,67900,0,0,0,0,0,21,100,0,0,0,0,0,0,0,'Garrosh Hellscream - On kill Alliance Priest - Quest credit 67900 (32250 slain) for the closest player'),
(68072,0,0,1,19,0,100,0,32250,0,0,0,0,41,0,0,0,0,0,0,9,67867,0,300,0,0,0,0,0,'Kor''kron Bodyguard - On quest 32250 accepted - Despawn any existing Garrosh Hellscream'),
(68072,0,1,0,61,0,100,0,0,0,0,0,0,12,67867,3,1800000,0,0,0,1,0,0,0,0,0,0,0,0,'Kor''kron Bodyguard - Linked - Summon Garrosh Hellscream (30 min)');
