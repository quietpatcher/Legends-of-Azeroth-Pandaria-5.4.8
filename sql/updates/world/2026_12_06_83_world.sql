-- DB/Quests: SI:7 Report: Hostile Natives (29726): the teleport back to Pearlfin Village no longer kills the player.
-- Rollback:
--   UPDATE `smart_scripts` SET `target_z`=0.3 WHERE `source_type`=9 AND `action_type`=62 AND ((`entryorguid`=5537104 AND `id`=13) OR (`entryorguid`=5537109 AND `id`=0));
-- Source: own client replay on the test realm (three runs): after the Widow Greenpaw scene the player arrived dead in Pearlfin Village,
--   combat log "Falling damaged You <full health> Physical. You died." Cause: the return point of the scene (timed list 5537104 row 13 and the
--   failsafe list 5537109 row 0, Little Lu vehicle 55371) had z 0.3, below the ground at that spot (ground about 0.8), so the player fell
--   through the terrain. The two other reports return to points with z 1.0 and 1.2 and do not kill. Only the height changes (0.3 -> 1.5).
UPDATE `smart_scripts` SET `target_z`=1.5 WHERE `source_type`=9 AND `action_type`=62 AND ((`entryorguid`=5537104 AND `id`=13) OR (`entryorguid`=5537109 AND `id`=0));
