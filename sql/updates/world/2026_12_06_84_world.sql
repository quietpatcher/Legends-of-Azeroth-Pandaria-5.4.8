-- Quest 32250 "The Might of the Warchief" (Horde, Krasarang Wilds): the Garrosh Hellscream escort (67867) now holds the
-- Alliance ambush (Alliance Sentinel 67900, Footman 67901, Priest 67902) and the Kor'kron Bodyguard (68072) stays in place.
--
-- Found in the core source and the database:
--  1. SMART_ACTION_FORCE_DESPAWN ignores its target list and despawns the script owner. Row 0 of the Kor'kron Bodyguard
--     therefore removed the Bodyguard himself at every accept (respawn 2 hours): no hand-in of 32250, no accept of 32108.
--     The old Garrosh is now told to leave with SET_DATA and despawns himself.
--  2. Garrosh keeps a victim only within the threat radius of his home position (the landing). Home now follows him.
--  3. The Sentinels fight at range. A victim that cannot be reached (incomplete path is accepted by the chase movement)
--     kept Garrosh in combat on the spot, so he no longer followed and no longer attacked anything else. He now gives up
--     a victim that he could not get close to for 8 seconds and returns to the player.
--  4. Nothing moved the ambush from the player to Garrosh. Taunt (355) from Garrosh, cast from both sides: by Garrosh on
--     every ambusher within 28 yd while he fights, and by each fighting ambusher that has Garrosh within 30 yd.
--
-- Source: Warcraft Wiki "The Might of the Warchief" (Garrosh accompanies the player and fights the Alliance on the way),
-- Wowhead quest 32250 (objectives, start and end NPC), 5.4.8 client data (Spell 355 Taunt: 30 yd, attack-me effect and
-- 3 s taunt aura; Spell 133929 Shadowmeld on the Sentinels; kill credit spells 134041 and 134049).
-- The retail combat script of Garrosh is not available (no sniff): this is an approximation of the described behaviour.
--
-- Rollback:
--   DELETE FROM smart_scripts WHERE entryorguid=67867 AND source_type=0 AND id IN (10,11,12,13,14,15,16,17);
--   DELETE FROM smart_scripts WHERE entryorguid IN (67900,67901,67902) AND source_type=0 AND id=10;
--   UPDATE smart_scripts SET action_type=41, action_param1=0, action_param2=0, comment='Kor''kron Bodyguard - On quest 32250 accepted - Despawn any existing Garrosh Hellscream' WHERE entryorguid=68072 AND source_type=0 AND id=0;

DELETE FROM smart_scripts WHERE entryorguid=67867 AND source_type=0 AND id IN (10,11,12,13,14,15,16,17);
INSERT INTO smart_scripts (entryorguid,source_type,id,link,event_type,event_phase_mask,event_chance,event_flags,event_param1,event_param2,event_param3,event_param4,event_param5,action_type,action_param1,action_param2,action_param3,action_param4,action_param5,action_param6,target_type,target_param1,target_param2,target_param3,target_param4,target_x,target_y,target_z,target_o,comment) VALUES
(67867,0,10,0,0,0,100,0,2500,2500,2500,2500,0,11,355,2,0,0,0,0,9,67900,0,28,0,0,0,0,0,'Garrosh Hellscream - In combat, every 2.5 s - Cast Taunt on all Alliance Sentinels within 28 yd'),
(67867,0,11,0,0,0,100,0,2500,2500,2500,2500,0,11,355,2,0,0,0,0,9,67901,0,28,0,0,0,0,0,'Garrosh Hellscream - In combat, every 2.5 s - Cast Taunt on all Alliance Footmen within 28 yd'),
(67867,0,12,0,0,0,100,0,2500,2500,2500,2500,0,11,355,2,0,0,0,0,9,67902,0,28,0,0,0,0,0,'Garrosh Hellscream - In combat, every 2.5 s - Cast Taunt on all Alliance Priests within 28 yd'),
(67867,0,13,0,60,0,100,0,1000,1000,1000,1000,0,101,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Garrosh Hellscream - Every 1 s - Set home position to current position'),
(67867,0,14,0,38,0,100,0,9,9,0,0,0,41,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Garrosh Hellscream - On data 9/9 (quest accepted again) - Despawn'),
(67867,0,15,0,0,0,100,0,1000,1000,1000,1000,0,63,1,1,0,0,0,0,1,0,0,0,0,0,0,0,0,'Garrosh Hellscream - In combat, every 1 s - Add 1 to counter 1 (seconds without a victim in reach)'),
(67867,0,16,0,9,0,100,0,0,10,1000,1000,0,63,1,1,1,0,0,0,1,0,0,0,0,0,0,0,0,'Garrosh Hellscream - Victim within 10 yd - Set counter 1 back to 1'),
(67867,0,17,0,77,0,100,0,1,9,0,0,0,24,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Garrosh Hellscream - Counter 1 reaches 9 - Evade (give up the unreachable victim, return to the player)');

DELETE FROM smart_scripts WHERE entryorguid IN (67900,67901,67902) AND source_type=0 AND id=10;
INSERT INTO smart_scripts (entryorguid,source_type,id,link,event_type,event_phase_mask,event_chance,event_flags,event_param1,event_param2,event_param3,event_param4,event_param5,action_type,action_param1,action_param2,action_param3,action_param4,action_param5,action_param6,target_type,target_param1,target_param2,target_param3,target_param4,target_x,target_y,target_z,target_o,comment) VALUES
(67900,0,10,0,0,0,100,0,1000,1000,2500,2500,0,86,355,2,19,67867,30,0,1,0,0,0,0,0,0,0,0,'Alliance Sentinel - In combat, every 2.5 s - Garrosh Hellscream within 30 yd casts Taunt on self'),
(67901,0,10,0,0,0,100,0,1000,1000,2500,2500,0,86,355,2,19,67867,30,0,1,0,0,0,0,0,0,0,0,'Alliance Footman - In combat, every 2.5 s - Garrosh Hellscream within 30 yd casts Taunt on self'),
(67902,0,10,0,0,0,100,0,1000,1000,2500,2500,0,86,355,2,19,67867,30,0,1,0,0,0,0,0,0,0,0,'Alliance Priest - In combat, every 2.5 s - Garrosh Hellscream within 30 yd casts Taunt on self');

DELETE FROM smart_scripts WHERE entryorguid=68072 AND source_type=0 AND id=0;
INSERT INTO smart_scripts (entryorguid,source_type,id,link,event_type,event_phase_mask,event_chance,event_flags,event_param1,event_param2,event_param3,event_param4,event_param5,action_type,action_param1,action_param2,action_param3,action_param4,action_param5,action_param6,target_type,target_param1,target_param2,target_param3,target_param4,target_x,target_y,target_z,target_o,comment) VALUES
(68072,0,0,1,19,0,100,0,32250,0,0,0,0,45,9,9,0,0,0,0,9,67867,0,300,0,0,0,0,0,'Kor''kron Bodyguard - On quest 32250 accepted - Set data 9/9 on any existing Garrosh Hellscream (he despawns)');
