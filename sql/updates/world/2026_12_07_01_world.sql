-- DB/Quests: quest 32250 "The Might of the Warchief": Grizzle Gearslip (67926) and Blood Guard Gro'tash (67927) give the "found" credit also while out of combat.
-- Rollback:
--   UPDATE `smart_scripts` SET `event_type`=0 WHERE `source_type`=0 AND `entryorguid` IN (67926,67927) AND `id`=0 AND `event_type`=60;
-- Source: SmartScriptMgr.h event types: 0 = SMART_EVENT_UPDATE_IC (only while in combat), 60 = SMART_EVENT_UPDATE (always); same four timer parameters.
-- Cause: row 0 of both creatures (update 2026_11_25_60) used event type 0 although the header meant a plain update. Own client replay (player 6-10 yd from
--   Grizzle, not in combat, 56 s): "0/1 found", credit only came once the Footmen respawned and Grizzle fought.
--   A live creature keeps its old script until it respawns after a restart; the rows exist since update 2026_11_25_60.
UPDATE `smart_scripts` SET `event_type`=60 WHERE `source_type`=0 AND `entryorguid` IN (67926,67927) AND `id`=0 AND `event_type`=0;
