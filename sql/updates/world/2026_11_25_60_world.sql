-- DB/Quests: 32250 The Might of the Warchief: no credit source for objectives 269621/269622 (KILL_CREDIT 67927 Blood Guard Gro'tash, 67926 Grizzle Gearslip, "found")
-- and no "Garrosh joins the party" escort (starter Garrosh 67867 has no spawn; quest is also offered/ended by Kor'kron Bodyguard 68072).
-- Rollback:
--   DELETE FROM smart_scripts WHERE entryorguid IN (67867,68072,67926,67927) AND source_type=0;
--   DELETE FROM smart_scripts WHERE entryorguid IN (6786701,6792701,6792601) AND source_type=9;
--   DELETE FROM creature_text WHERE CreatureID IN (67867,67926,67927);
--   UPDATE creature_template SET AIName='' WHERE entry IN (67867,68072,67926,67927);
-- Source: Warcraft Wiki "The Might of the Warchief" notes + Wowhead mop-classic quest 32250 / NPC quotes: Garrosh joins the party on accept; found-credit when reaching
--   Gro'tash (yell 69390, Garrosh 69400/69401) and Grizzle (yell 69392, dialogue 69406/69402/69407/69405). creature_text broadcast ids 69390-69407 exist in broadcast_text.
--   No existing script or areatrigger for 67927/67926 was found. The retail script/sniff is not available: proximity credit (closest player within 30 yd, 2 s update) and
--   the line timing are an approximation, not a verified retail mechanism. No invented coordinates: Garrosh is summoned at the Bodyguard that gave the quest and follows the player.
-- Notes: SMART_ACTION_FOLLOW with EndCreatureEntry 0 ends (and despawns) the follower as soon as any creature is within 5 yd, hence the dummy entry 99999. Gro'tash is almost always
--   in combat with the Alliance around him, so an out-of-combat line-of-sight event never fired; the credit therefore runs on an update event with the closest player within 30 yd as
--   target, and the yells on a 90/120 s timer. Timed action list delays are relative to the previous row.

UPDATE creature_template SET AIName='SmartAI' WHERE entry IN (67867,68072,67926,67927) AND AIName='';

DELETE FROM smart_scripts WHERE entryorguid IN (67867,68072,67926,67927) AND source_type=0;
DELETE FROM smart_scripts WHERE entryorguid IN (6786701,6792701,6792601) AND source_type=9;
INSERT INTO smart_scripts (entryorguid,source_type,id,link,event_type,event_phase_mask,event_chance,event_flags,event_param1,event_param2,event_param3,event_param4,event_param5,action_type,action_param1,action_param2,action_param3,action_param4,action_param5,action_param6,target_type,target_param1,target_param2,target_param3,target_param4,target_x,target_y,target_z,target_o,comment) VALUES
-- Kor'kron Bodyguard 68072: accept of 32250 brings Garrosh (summoned at the Bodyguard, 30 min)
(68072,0,0,0,19,0,100,0,32250,0,0,0,0,12,67867,3,1800000,0,0,0,1,0,0,0,0,0,0,0,0,'Kor''kron Bodyguard - On quest 32250 accepted - Summon Garrosh Hellscream (30 min)'),
-- Garrosh 67867: re-issues follow of the closest player every 3 s; yells on data from Gro'tash / Grizzle
(67867,0,0,0,1,0,100,0,1000,1000,3000,3000,0,29,3,0,99999,0,0,0,21,100,0,0,0,0,0,0,0,'Garrosh Hellscream - Out of combat, every 3 s - Follow closest player (end entry 99999 = never arrives; JUST_SUMMONED finds no player yet)'),
(67867,0,1,0,38,0,100,0,1,1,0,0,0,80,6786701,2,0,0,0,0,1,0,0,0,0,0,0,0,0,'Garrosh Hellscream - On data 1/1 (at Gro''tash) - Run lines 69400, 69401'),
(67867,0,2,0,38,0,100,0,1,2,0,0,0,1,2,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Garrosh Hellscream - On data 1/2 (at Grizzle) - Say line 69402'),
(67867,0,3,0,38,0,100,0,1,3,0,0,0,1,3,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Garrosh Hellscream - On data 1/3 (at Grizzle) - Say line 69405'),
(6786701,9,0,0,0,0,100,0,0,0,0,0,0,1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Garrosh Hellscream - Actionlist - Say line 69400'),
(6786701,9,1,0,0,0,100,0,7000,7000,0,0,0,1,1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Garrosh Hellscream - Actionlist - Say line 69401'),
-- Gro'tash 67927: found credit + yell, then Garrosh lines (update events, not OOC LOS: Gro'tash is permanently in combat)
(67927,0,0,0,0,0,100,0,2000,2000,2000,2000,0,33,67927,0,0,0,0,0,21,30,0,0,0,0,0,0,0,'Blood Guard Gro''tash - Every 2 s - Quest credit 32250 (found) for the closest player within 30 yd'),
(67927,0,1,2,0,0,100,0,5000,5000,90000,90000,0,1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Blood Guard Gro''tash - Every 90 s (also in combat) - Yell line 69390'),
(67927,0,2,0,61,0,100,0,0,0,0,0,0,80,6792701,2,0,0,0,0,1,0,0,0,0,0,0,0,0,'Blood Guard Gro''tash - Linked - Run actionlist for Garrosh'),
(6792701,9,0,0,0,0,100,0,3000,3000,0,0,0,45,1,1,0,0,0,0,9,67867,0,60,0,0,0,0,0,'Blood Guard Gro''tash - Actionlist - Set data 1/1 on Garrosh (lines 69400, 69401)'),
-- Grizzle 67926: found credit + yell, then the dialogue with Garrosh
(67926,0,0,0,0,0,100,0,2000,2000,2000,2000,0,33,67926,0,0,0,0,0,21,30,0,0,0,0,0,0,0,'Grizzle Gearslip - Every 2 s - Quest credit 32250 (found) for the closest player within 30 yd'),
(67926,0,1,2,0,0,100,0,5000,5000,120000,120000,0,1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Grizzle Gearslip - Every 120 s (also in combat) - Yell line 69392'),
(67926,0,2,0,61,0,100,0,0,0,0,0,0,80,6792601,2,0,0,0,0,1,0,0,0,0,0,0,0,0,'Grizzle Gearslip - Linked - Run dialogue actionlist'),
(6792601,9,0,0,0,0,100,0,5000,5000,0,0,0,1,1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Grizzle Gearslip - Actionlist - Say line 69406'),
(6792601,9,1,0,0,0,100,0,4000,4000,0,0,0,45,1,2,0,0,0,0,9,67867,0,60,0,0,0,0,0,'Grizzle Gearslip - Actionlist - Set data 1/2 on Garrosh (line 69402)'),
(6792601,9,2,0,0,0,100,0,6000,6000,0,0,0,1,2,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Grizzle Gearslip - Actionlist - Say line 69407'),
(6792601,9,3,0,0,0,100,0,5000,5000,0,0,0,45,1,3,0,0,0,0,9,67867,0,60,0,0,0,0,0,'Grizzle Gearslip - Actionlist - Set data 1/3 on Garrosh (line 69405)');

-- Texts: type 14 yell, 12 say; Language 0
DELETE FROM creature_text WHERE CreatureID IN (67867,67926,67927);
INSERT INTO creature_text (CreatureID,GroupID,ID,Text,Type,Language,Probability,Emote,Duration,Sound,SoundType,BroadcastTextId,TextRange,comment) VALUES
(67927,0,0,'More elves to slaughter!',14,0,100,0,0,0,0,69390,0,'Blood Guard Gro''tash - yell'),
(67926,0,0,'Heads up, boys. More tin-men comin'' our way!',14,0,100,0,0,0,0,69392,0,'Grizzle Gearslip - yell'),
(67926,1,0,'I never thought the Warchief himself would come to bail me out!',12,0,100,0,0,0,0,69406,0,'Grizzle Gearslip - say'),
(67926,2,0,'Y-yes sir! We struck it big. There''s crude all along the coast. We''ll get an operation going right away, your hugeness!',12,0,100,0,0,0,0,69407,0,'Grizzle Gearslip - say'),
(67867,0,0,'A pitiful skirmish! The Alliance fights without conviction.',12,0,100,0,0,0,0,69400,0,'Garrosh Hellscream - say at Gro''tash'),
(67867,1,0,'Hold this ground, Blood Guard. Here is where we will build our keep. Expect peons within the hour, and be ready to motivate them.',12,0,100,0,0,0,0,69401,0,'Garrosh Hellscream - say at Gro''tash'),
(67867,2,0,'I didn''t come to save your sorry hide, goblin. Did you find fuel or not?',12,0,100,0,0,0,0,69402,0,'Garrosh Hellscream - say at Grizzle'),
(67867,3,0,'I know you will. I''m sending in grunts to make sure of it.',12,0,100,0,0,0,0,69405,0,'Garrosh Hellscream - say at Grizzle');
