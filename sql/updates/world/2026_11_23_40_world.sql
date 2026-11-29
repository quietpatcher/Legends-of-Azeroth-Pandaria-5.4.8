-- Kezan polish (to-do 97): Gallywix yell shows a literal "$n"; Kaja'mite Deposit stays visible after it is blown up.
-- 1) Trade Prince Gallywix 35222 (SmartAI id 0, OOC timer, Talk 0) used target_type 1 (self), so the chat packet carries no
--    player and the 5.4.8 client prints "Especially you, $n!" / "Is that you, $n?" literally. Now the closest player within
--    60 yd is the talk target (no player in range: no yell). The creature_text rows are unchanged.
-- 2) Kaja'mite Deposit 195488 (quest 14124) lacked the "consumable" goober flag (data5), so the deposit stayed on screen after a
--    Kablooey Bomb destroyed it and could be bombed again at once (the 60 s respawn timer hid nothing). With data5 = 1 the core
--    plays the despawn animation and the deposit grows back after its 60 s respawn. Three chunks per bomb is unchanged: it is
--    the retail count ("blow them up in to three Kaja'mite Chunks").
-- 3) The decorative Kaja'mite Deposit 195489 (phase 223) shared bit 64 with the player phase of quest 14124 (Kezan phase
--    definition 5 = 96 = 32 + 64), so a player on 14124 saw the decor crystal on top of the bombable deposit 195488 (phase 32)
--    and the deposit looked like it never went away. The decor spawns now use 159 (= 223 without bit 64): the player on 14124
--    sees only 195488; before 14120 and after 14125 (phases 1/2/4/8/16/128) the decor is shown as before.
-- Source: ref_cpp smart_scripts 35222 (same row, target self) and sniffed creature_text with $n; ref_alex gameobject_template
--   195488 (data1 14124, data5 1, data12 195493); Wowpedia "Liberate the Kaja'mite" (three chunks per deposit).
-- Rollback:
--   UPDATE `smart_scripts` SET `target_type`=1,`target_param1`=0 WHERE `source_type`=0 AND `entryorguid`=35222 AND `id`=0;
--   UPDATE `gameobject_template` SET `Data5`=0 WHERE `entry`=195488;
--   UPDATE `gameobject` SET `phaseMask`=223 WHERE `id`=195489 AND `phaseMask`=159;

UPDATE `smart_scripts` SET `target_type`=21,`target_param1`=60,`comment`='Trade Prince Gallywix - Out of combat (timer) - Talk 0 to the closest player (name for $n)'
WHERE `source_type`=0 AND `entryorguid`=35222 AND `id`=0;

UPDATE `gameobject_template` SET `Data5`=1 WHERE `entry`=195488;

UPDATE `gameobject` SET `phaseMask`=159 WHERE `id`=195489 AND `phaseMask`=223;
