-- Lost Isles, quest 24901 "Town-In-A-Box: Under Attack": the B.C. Eliminator turret (38526) seats the rider twice per click and can be driven around.
-- What a player sees today: clicking the turret casts both of its spellclick rows. 46598 (Ride Vehicle Hardcoded) and 72240 (B.C. Eliminator)
--   are both CONTROL_VEHICLE auras on a one-seat vehicle (640), so the second aura unseats the first and seats the player again within one click.
--   The seat also hands the rider movement control, and the turret has no root of its own, so it can be moved away from its mount point.
-- Change: keep only the turret's own ride spell 72240 (spellclick), and root the template like the other fixed cannons (Rooted = 1).
-- Source: Cataclysm Preservation sniff database: npc_spellclick_spells for 38526 holds only spell 72240; fixed cannons 27894 and 49680
--   carry creature_template_movement Rooted = 1 there. Same change as a public fork commit.
-- Rollback: rollback_2026_11_26_76_world.sql (restores the spellclick row, removes the root): INSERT INTO `npc_spellclick_spells` (`npc_entry`,`spell_id`,`cast_flags`,`user_type`) VALUES (38526,46598,1,0) (before: row existed with these values; only if missing); DELETE FROM `creature_template_movement` WHERE `CreatureId`=38526 (before: no row).

DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` = 38526 AND `spell_id` = 46598;

DELETE FROM `creature_template_movement` WHERE `CreatureId` = 38526;
INSERT INTO `creature_template_movement` (`CreatureId`, `Ground`, `Swim`, `Flight`, `Rooted`, `Chase`, `Random`, `InteractionPauseTimer`) VALUES
(38526, NULL, NULL, NULL, 1, NULL, NULL, NULL);
