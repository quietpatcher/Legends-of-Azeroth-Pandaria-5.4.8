-- DB/Creatures: Silverpine Forest: Arthura (45318, To Forsaken Forward Command 27290) flaps her wings while she carries the player.
-- Rollback:
--   DELETE FROM `creature_template_movement` WHERE `CreatureId`=45318;
-- Source: https://warcraft.wiki.gg/wiki/Forsaken_Forward_Command and quest 27290 (the val'kyr Arthura flies the player to Forward Command).
--   Own client replay on the test realm: summoned without a movement row she is created as a ground creature and keeps the ground animation
--   tier, so during the whole flight her wings hang still, while the other Arthura spawns of the same model (44610 with this flight flag)
--   beat theirs. Flight=1 (gravity off, as on 44610) gives her the flying animation tier at creation.
-- Reload: .reload creature_template 45318
DELETE FROM `creature_template_movement` WHERE `CreatureId`=45318;
INSERT INTO `creature_template_movement` (`CreatureId`,`Ground`,`Swim`,`Flight`,`Rooted`) VALUES (45318,0,0,1,0);
