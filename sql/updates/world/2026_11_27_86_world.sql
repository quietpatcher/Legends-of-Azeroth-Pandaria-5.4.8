-- Rollback: rollback_2026_11_27_86_world.sql (range back to 20 yards)
-- Jade Forest, Alliance, quest 29894 Spirits of the Water: delta on the Lusshan ceremony script.
-- What a player sees today: standing at the pool 22-25 yards from the Rassharom summon point (for example behind Elder Lusshan 56398 while
--   clicking the ceremony option) watches the whole ceremony but "Witness the waterspeaking ceremony" stays 0/1 and the quest cannot be turned in.
-- Cause: Rassharom 54894 gives credit 54894 only to players within 20 yards of himself (smart_scripts 54894 id 0, target type 18); the pool
--   spawn of Lusshan is 18.8 yards from the summon point, so a player 3 to 5 yards behind him is out of range (measured: 20.8 yd credited, 23 yd not).
-- Change: range 20 -> 40 yards. The rest of the script is unchanged. Deviation from the source value (20 yd, LegionCore 7.3.5 dump) on purpose:
--   the retail pool phase put the player next to the summon point, our pool spawn stands further away; players who have the quest and
--   watch the ceremony get the credit, everyone else is unaffected (credit needs the quest objective).
UPDATE `smart_scripts` SET `target_param1`=40 WHERE `source_type`=0 AND `entryorguid`=54894 AND `id`=0 AND `target_type`=18 AND `target_param1` IN (20, 40);
