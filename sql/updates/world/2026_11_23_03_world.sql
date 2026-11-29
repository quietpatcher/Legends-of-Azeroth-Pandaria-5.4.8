-- Pomfruit (58767) clickability: align the flags with the client-side expectation of a spellclick object.
-- Cause (suspected): dynamicflags 1 (lootable) + unit_flags 1536 (LOOTING) on a living unit; a right-click can be treated as loot.
-- Source: ref_sf creature_template 58767: unit_flags 33536, unit_flags2 67110912, dynamicflags 0.
-- Rollback:
--   UPDATE `creature_template` SET `dynamicflags` = 1, `unit_flags` = 1536, `unit_flags2` = 0 WHERE `entry` = 58767;
UPDATE `creature_template` SET `dynamicflags` = 0, `unit_flags` = 33536, `unit_flags2` = 67110912 WHERE `entry` = 58767;
