-- Enemy at the Gates (30264): the ridden War Serpent (creature 65332, VehicleId 1935) gets its flight movement, its vehicle ability Delayed Clusterbomb (127397) and the delayed explosion (127396).
-- Rollback:
--   DELETE FROM `creature_template_movement` WHERE `CreatureId`=65332;
--   UPDATE `creature_template` SET `spell1`=0 WHERE `entry`=65332;
--   DELETE FROM `spell_linked_spell` WHERE `spell_trigger`=-127851 AND `spell_effect`=127396;
-- Source: Wowhead mop-classic spell 127397 (Delayed Clusterbomb, 150 yd, 1.5 s cooldown: "triggering each of them to explode ... after 3 seconds") and the comments of quest 30264 (players fire Clusterbombs from the serpent).
-- Source: Spell.dbc / SpellEffect.dbc 5.4.8: 127397 effect TRIGGER_MISSILE -> 127851 (aura on enemies within 12 yd, knockback); the explosion after the aura is 127396 "Shado-Pan Explosive" (Fire damage). Nothing in the client data triggers 127396, so it is linked to the end of aura 127851.
-- Movement: the sibling vehicle 65335 (same VehicleId 1935, same models) has creature_template_movement Flight=1; 65332 had no row.
-- Evidence level: MEDIUM (spell ids and chain proven in DBC; the bar of the retail serpent was not sniffed, Wowhead lists only this ability).

DELETE FROM `creature_template_movement` WHERE `CreatureId`=65332;
INSERT INTO `creature_template_movement` (`CreatureId`, `Ground`, `Swim`, `Flight`, `Rooted`) VALUES (65332, 0, 0, 1, 0);
UPDATE `creature_template` SET `spell1`=127397 WHERE `entry`=65332;
DELETE FROM `spell_linked_spell` WHERE `spell_trigger`=-127851 AND `spell_effect`=127396;
INSERT INTO `spell_linked_spell` (`spell_trigger`, `spell_effect`, `type`, `comment`) VALUES (-127851, 127396, 0, 'Delayed Clusterbomb: explosion 127396 when the 3 s aura ends');
