-- DB/Quest: Caught Unawares (29197), Thisalee waves: summon the six Raging Invaders (52557) next to the player and let them attack the player that triggered the script.
-- Entities: smart_scripts actionlist 5290700 (Thisalee Crow 52907 waves, ids 0-5), quest 29197, Raging Invader 52557, Thisalee Crow 52907, Tortolla 40341.
-- Cause: the old fixed point 4638.85 -2000.07 1192.01 lies inside the Twilight camp (Twilight Dominator guid 285046 at 4643.41 -2000.23, Nemesis guid 299027 at 4634.4 -1980.45),
--   so a player who steps toward the wave dies at once, and the invaders only stood around without a melee path.
-- Rollback:
--   UPDATE `smart_scripts` SET `target_type`=8,`target_x`=4638.85,`target_y`=-2000.07,`target_z`=1192.01,`target_o`=1.75,`action_param5`=1
--    WHERE `source_type`=9 AND `entryorguid`=5290700 AND `id` IN (0,1,2,3,4,5);
-- Source: sniff-confirmed positions: Thisalee Crow (guid 5320603 at 4617.36 -1967.67) and Tortolla (guid 284441 at 4620.52 -1975.48) stay unchanged.
--   The 4.3.4 sniff has no invader near Thisalee, so no blizzlike spawn point exists; the old point came from LegionCore 7.3.5 world data (reference only, not 5.4.8 truth).
--   Wowhead quest 29197 comment: the invaders attack in groups. The offset (3,1,0) from the invoker (target_type 1) and attackInvoker=1 are NOT source-confirmed;
--   they were chosen empirically on the dev server (waves 6/6 reached and the quest completed without GM commands).
UPDATE `smart_scripts` SET `target_type`=1,`target_x`=3,`target_y`=1,`target_z`=0,`target_o`=0,`action_param5`=1
 WHERE `source_type`=9 AND `entryorguid`=5290700 AND `id` IN (0,1,2,3,4,5);
