-- DB/SmartAI: four dangling-link scripts settled after a source round (sync181).
-- Rollback:
--   DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceGroup`=3 AND `SourceEntry`=55155 AND `SourceId`=0;
--   DELETE FROM `smart_scripts` WHERE `entryorguid`=55155 AND `source_type`=0 AND `id`=2 AND `action_type`=56;
--   UPDATE `smart_scripts` SET `link`=2 WHERE `entryorguid`=55155 AND `source_type`=0 AND `id`=1 AND `link`=0;
--   UPDATE `smart_scripts` SET `link`=1 WHERE `entryorguid` IN (19763,19764,19766) AND `source_type`=0 AND `id`=0 AND `link`=0;
--   UPDATE `smart_scripts` SET `link`=27 WHERE `entryorguid`=28659 AND `source_type`=0 AND `id`=26 AND `link`=28;
--   UPDATE `smart_scripts` SET `link`=3 WHERE `entryorguid`=27292 AND `source_type`=0 AND `id`=2 AND `link`=0;
-- Source: 5.4.8 (build 18414) Spell.dbc / SpellEffect.dbc; Wowhead quest and NPC comments (quests 12255, 12581, 10238, 29555);
--   5.4.8 quest data of quest 29555 (source item 73410). Details per block below.

-- 1. Flamebringer 27292 (quest 12255 "The Thane of Voldrune"): id 2 linked to a missing id 3.
-- Source: SpellEffect.dbc 48606 "Flamebringer Summon Cue" = FORCE_CAST 48595; 48595 "Summon Flamebringer" = SUMMON creature 56914
--   (not 27292 as in 3.3.5); 48600 "Ride Flamebringer" = control vehicle aura on a nearby entry; 48602 "Flight".
--   Wowhead quest 12255 comment: "dismount him, heal yourself, then talk to the dragon and remount"; NPC 27292 comment:
--   "cannot be ridden outside of Voldrune".
-- The gossip chain (ids 0-2: summon cue, close gossip, ride) together with the script of the summoned 56914 (Flight on boarding,
--   despawn on leaving) uses every spell of the 5.4.8 chain; no step is left for an id 3. Link cleared, no change in behaviour.
UPDATE `smart_scripts` SET `link`=0 WHERE `entryorguid`=27292 AND `source_type`=0 AND `id`=2 AND `link`=3;

-- 2. Artruis the Heartless 28659 (quest 12581 "A Hero's Burden"): id 26 linked to a missing id 27, id 28 was unreachable.
-- Source: Wowhead quest 12581 / NPC 28659 comments: immune from 30% health, kill one of the two freed prisoners to drop the immunity.
--   The twin chain for the other prisoner (ids 17 -> 18 -> 19) ends with the same "Set Data 1 0" on self that id 28 holds.
-- Id 26 (remove Bindings of Submission) now links to id 28. No row listens to data 1 0, so nothing visible changes.
UPDATE `smart_scripts` SET `link`=28 WHERE `entryorguid`=28659 AND `source_type`=0 AND `id`=26 AND `link`=27;

-- 3. Manni 19763, Moh 19764, Jakk 19766 (quest 10238 "How to Serve Goblins"): id 0 linked to a missing id 1.
-- Source: Wowhead quest 10238 comments: "Upon rescuing the goblins they will say the following lines to you" (one line each, equal to
--   their creature_text group 0) and "If you don't get the completion 1/1 when you open a cage, just do it again" (credit comes from
--   the cage, here the gameobject objectives 183936 / 183940 / 183941).
-- The shared action list 1976300 only acts on the creature that runs it (move, say own line, face the player, despawn), so Moh and
--   Jakk say their own line. No further step is described. Link cleared, no change in behaviour.
UPDATE `smart_scripts` SET `link`=0 WHERE `entryorguid` IN (19763,19764,19766) AND `source_type`=0 AND `id`=0 AND `link`=1;

-- 4. Fine Leather Journal 55155 (quest 29555 "The White Pawn"): id 1 linked to a missing id 2.
-- Source: Wowhead quest 29555 comment (patch 5.1.0): "When you pick up the Fine Leather Journal, be sure you have inventory space
--   because you 'create' Partially Soaked Pages when you do."; 5.4.8 quest data: item 73410 Partially Soaked Pages is the source item
--   (ItemDrop1) of quest 29555. No spell in SpellEffect.dbc creates item 73410 and nothing else hands it out before the turn-in.
-- New id 2: on gossip hello the journal gives one Partially Soaked Pages to a player who is on the quest and does not carry it yet.
--   It is a separate event (conditions are not evaluated for linked rows), so the link of id 1 is cleared.
-- Alliance Banner 55167 and Alliance Bodyguard 55168 have the same gap; no source for a lost action there, left unchanged.
UPDATE `smart_scripts` SET `link`=0 WHERE `entryorguid`=55155 AND `source_type`=0 AND `id`=1 AND `link`=2;
DELETE FROM `smart_scripts` WHERE `entryorguid`=55155 AND `source_type`=0 AND `id`=2;
INSERT INTO `smart_scripts` (`entryorguid`,`source_type`,`id`,`link`,`event_type`,`event_phase_mask`,`event_chance`,`event_flags`,`event_param1`,`event_param2`,`event_param3`,`event_param4`,`event_param5`,`action_type`,`action_param1`,`action_param2`,`action_param3`,`action_param4`,`action_param5`,`action_param6`,`target_type`,`target_param1`,`target_param2`,`target_param3`,`target_param4`,`target_x`,`target_y`,`target_z`,`target_o`,`comment`) VALUES
(55155,0,2,0,64,0,100,0,0,0,0,0,0,56,73410,1,0,0,0,0,7,0,0,0,0,0,0,0,0,'Fine Leather Journal - On Gossip Hello - Add Item ''Partially Soaked Pages''');
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId`=22 AND `SourceGroup`=3 AND `SourceEntry`=55155 AND `SourceId`=0;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`,`SourceGroup`,`SourceEntry`,`SourceId`,`ElseGroup`,`ConditionTypeOrReference`,`ConditionTarget`,`ConditionValue1`,`ConditionValue2`,`ConditionValue3`,`NegativeCondition`,`ErrorType`,`ErrorTextId`,`ScriptName`,`Comment`) VALUES
(22,3,55155,0,0,9,0,29555,0,0,0,0,0,'','Fine Leather Journal id 2: quest 29555 The White Pawn in progress'),
(22,3,55155,0,0,2,0,73410,1,0,1,0,0,'','Fine Leather Journal id 2: does not carry Partially Soaked Pages'),
(22,3,55155,0,1,28,0,29555,0,0,0,0,0,'','Fine Leather Journal id 2: quest 29555 The White Pawn complete, not handed in'),
(22,3,55155,0,1,2,0,73410,1,0,1,0,0,'','Fine Leather Journal id 2: does not carry Partially Soaked Pages');
