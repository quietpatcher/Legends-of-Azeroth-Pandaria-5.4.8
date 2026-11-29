-- Rollback: rollback_2026_11_25_53_world.sql (Deathguards 212914/212925/213032 and townsfolk 212071-212073 back to phase mask 1 at their old spots, Henderson aura 31261 restored, bodies 3127501-3127503 and their SmartAI removed, phase_definitions 2/3 and their conditions removed).
-- To-do 474: Andorhal Deathguards stand next to the living Alliance inn townsfolk (Foreman Milos, Alexis Torry, Benjamin Henderson)
-- Source: ref_cpp (Cata Preservation sniff) guids 327933/327934/327857 (Deathguards 44447 on the stalls), 327897/327898/327893
--   (bodies of Milos/Henderson/Torry away from the stalls) vs 327930/327931/327932 (the living vendors). The sniff batches mix
--   states, so that the Deathguard spots belong to the after-battle state is an INFERENCE (also 1LineAtaTime b2e1cbfe, same
--   inference; Wowhead/Warcraft Wiki: Alliance civilians found dead after the battle, Deathguards patrol; Alas, Andorhal
--   27206 "phases out the flight path"). Not 5.4.8 clientdata-proven.
-- Our mechanism (not 1L's phaseId): phase_definitions ORs bits; bit 1 must stay in every definition.
--   bit 4 = Forsaken-held Andorhal (after battle): Deathguards 212914/212925/213032 + bodies of the three townsfolk
--   bit 8 = living townsfolk (212071 Milos, 212072 Torry, 212073 Henderson), shown unless the after-battle state is reached
--   after-battle: Alliance 27206 rewarded, Horde 27089 rewarded. Dead Henderson aura 31261 (alex addon) removed: not in sniff.
START TRANSACTION;

-- 1. Deathguards: phase bit 4, sniffed positions (ref_cpp 327933/327934/327857)
UPDATE creature SET phaseMask=4, position_x=1364.20, position_y=-1310.48, position_z=54.41, orientation=0.192 WHERE guid=212914 AND id=44447;
UPDATE creature SET phaseMask=4, position_x=1396.50, position_y=-1282.66, position_z=60.28, orientation=1.941 WHERE guid=212925 AND id=44447;
UPDATE creature SET phaseMask=4, position_x=1334.17, position_y=-1257.06, position_z=59.50, orientation=1.694 WHERE guid=213032 AND id=44447;

-- 2. Living townsfolk: phase bit 8; Henderson stands (no feign-death aura on the sniffed spawn)
UPDATE creature SET phaseMask=8 WHERE guid IN (212071,212072,212073) AND id IN (47721,47719,47717);
DELETE FROM creature_addon WHERE guid=212073 AND auras='31261';

-- 3. Bodies in the after-battle state (ref_cpp 327893/327897/327898), feign death 29266, npcflags cleared on reset
DELETE FROM creature WHERE guid BETWEEN 3127501 AND 3127503;
DELETE FROM creature_addon WHERE guid BETWEEN 3127501 AND 3127503;
DELETE FROM smart_scripts WHERE entryorguid IN (-3127501,-3127502,-3127503) AND source_type=0;
INSERT INTO creature (guid,id,map,zoneId,areaId,spawnMask,phaseMask,phaseId,phaseGroup,modelid,equipment_id,position_x,position_y,position_z,orientation,spawntimesecs,spawntimesecs_max,wander_distance,currentwaypoint,curhealth,curmana,MovementType,npcflag,npcflag2,unit_flags,unit_flags2,dynamicflags,ScriptName,walk_mode,VerifiedBuild) VALUES
(3127501,47719,0,28,193,1,4,0,0,35787,0,1395.39,-1250.97,61.57,1.484,300,0,0,0,3678,3849,0,0,0,0,0,0,'',0,0),
(3127502,47721,0,28,193,1,4,0,0,35790,0,1408.33,-1284.47,61.55,1.763,300,0,0,0,4185,0,0,0,0,0,0,0,'',0,0),
(3127503,47717,0,28,193,1,4,0,0,35785,0,1390.83,-1318.68,58.40,1.414,300,0,0,0,4008,0,0,0,0,0,0,0,'',0,0);
INSERT INTO creature_addon (guid,path_id,mount,MountCreatureID,StandState,AnimTier,VisFlags,SheathState,PvPFlags,emote,aiAnimKit,movementAnimKit,meleeAnimKit,visibilityDistanceType,auras) VALUES
(3127501,0,0,0,0,0,0,1,0,0,0,0,0,0,'29266'),(3127502,0,0,0,0,0,0,1,0,0,0,0,0,0,'29266'),(3127503,0,0,0,0,0,0,1,0,0,0,0,0,0,'29266');
UPDATE creature_template SET AIName='SmartAI' WHERE entry IN (47717,47719,47721);
INSERT INTO smart_scripts (entryorguid,source_type,id,link,event_type,event_phase_mask,event_chance,event_flags,event_param1,event_param2,event_param3,event_param4,event_param5,action_type,action_param1,action_param2,action_param3,action_param4,action_param5,action_param6,target_type,target_param1,target_param2,target_param3,target_param4,target_x,target_y,target_z,target_o,comment) VALUES
(-3127501,0,0,0,25,0,100,0,0,0,0,0,0,81,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Alexis Torry (body by the inn) - On Reset - Clear npcflags'),
(-3127502,0,0,0,25,0,100,0,0,0,0,0,0,81,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Foreman Milos (body by the inn) - On Reset - Clear npcflags'),
(-3127503,0,0,0,25,0,100,0,0,0,0,0,0,81,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,'Benjamin Henderson (body by the inn) - On Reset - Clear npcflags');

-- NOTE: the quest-rewarded phase condition fails for a player whose race cannot take the quest (a negated condition on the
--   other faction's quest never passes), so every faction check sits in its own ElseGroup; two negated quests in one group never pass.
-- 4. Phase definitions zone 28: 2 = living townsfolk unless after-battle (mask 1|8); 3 = after-battle (mask 1|4)
DELETE FROM phase_definitions WHERE zoneId=28 AND entry IN (2,3);
INSERT INTO phase_definitions (zoneId,entry,phasemask,phaseId,terrainswapmap,worldMapArea,flags,comment) VALUES
(28,2,9,0,0,0,0,'Western Plaguelands: Andorhal inn townsfolk alive until the town falls (27206 A / 27089 H rewarded)'),
(28,3,5,0,0,0,0,'Western Plaguelands: Andorhal Forsaken-held (27206 A / 27089 H rewarded): Deathguards and bodies at the inn');
DELETE FROM conditions WHERE SourceTypeOrReferenceId=25 AND SourceGroup=28 AND SourceEntry IN (2,3);
INSERT INTO conditions (SourceTypeOrReferenceId,SourceGroup,SourceEntry,SourceId,ElseGroup,ConditionTypeOrReference,ConditionTarget,ConditionValue1,ConditionValue2,ConditionValue3,NegativeCondition,ErrorType,ErrorTextId,ScriptName,Comment) VALUES
(25,28,2,0,0,8,0,27206,0,0,1,0,0,'','Andorhal inn alive (Alliance): Alas, Andorhal not rewarded'),
(25,28,2,0,1,8,0,27089,0,0,1,0,0,'','Andorhal inn alive (Horde): Ace in the Hole not rewarded'),
(25,28,3,0,0,8,0,27206,0,0,0,0,0,'','Andorhal Forsaken-held: Alas, Andorhal rewarded'),
(25,28,3,0,1,8,0,27089,0,0,0,0,0,'','Andorhal Forsaken-held: Ace in the Hole rewarded');
COMMIT;
