-- Enemy at the Gates (30264) objective "Mount a War Serpent" (creature 65336): the click must summon a rideable War Serpent and give the kill credit to the player.
-- Spell 127885 "Summon War Serpent" (Spell.dbc / SpellEffect.dbc 5.4.8 and Wowhead mop-classic): effect 0 SUMMON creature 65332 (SummonProperties 2976, category vehicle), effect 1 aura dummy, effect 2 KILL_CREDIT creature 65336 (personal).
-- Creature 65332 "War Serpent" (same models as vehicle 65335, VehicleId 1935 with seat 10598 in Vehicle.dbc/VehicleSeat.dbc) has VehicleId 0 on dev, so the core summon branch for vehicles returns before the rider boards. Reference DBs (ref_alex, ref_sf, LegionCore dump) also have VehicleId 0 for 65332 (summon-only entries are missing in sniff data); the mount vehicle must be VehicleId 1935 like 65335.
-- The click row is cast_flags 3 (clicker casts on itself) so the personal kill credit reaches the player; reference value 0 (Legion) makes caster and target the creature, which cannot credit a player in this core.
-- Evidence level: MEDIUM (spell effects and vehicle chain proven in DBC and core code; retail VehicleId of 65332 inferred from 65335). Client proof without GM required before bundling.
-- Rollback: rollback_war_serpent_mount.sql

UPDATE creature_template SET VehicleId = 1935 WHERE entry = 65332;
UPDATE creature_template SET npcflag = npcflag | 16777216 WHERE entry = 65336;
DELETE FROM npc_spellclick_spells WHERE npc_entry = 65336 AND spell_id = 127885;
INSERT INTO npc_spellclick_spells (npc_entry, spell_id, cast_flags, user_type) VALUES (65336, 127885, 3, 0);
