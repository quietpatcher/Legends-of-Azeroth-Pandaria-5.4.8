-- DB/Quests: quest 13892 "Leave No Tracks": Foreman Balsoth (34406) now gives the surveillance credit also while he is out of combat.
-- Rollback:
--   UPDATE `smart_scripts` SET `event_type`=0 WHERE `source_type`=0 AND `entryorguid`=34406 AND `id`=0 AND `event_type`=60;
-- Source: SmartScriptMgr.h event types: 0 = SMART_EVENT_UPDATE_IC (only while in combat), 60 = SMART_EVENT_UPDATE (always); both take the same four timer parameters.
-- Cause: row 0 of update 2026_12_06_96 used event type 0, so the credit spell 65449 was only cast while Balsoth was fighting. Own client replay (player in
--   panther form, 8 yd from an idle Balsoth, 30+ s): objective stayed 0/1; the credit only came when other characters fought him. Quest text (Wowhead
--   13892: sneak in and listen to Foreman Balsoth) does not need a fight. A live Balsoth keeps its old script until it respawns after a restart.
UPDATE `smart_scripts` SET `event_type`=60 WHERE `source_type`=0 AND `entryorguid`=34406 AND `id`=0 AND `event_type`=0;
