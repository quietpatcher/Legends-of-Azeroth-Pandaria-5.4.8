-- Wandering Isle, Singing Pools: script name for the balance poles (to-do 504).
-- What a player sees today: a player who steps off a balance pole into a curse pool is not cursed until he leaves the pool
--   and walks in again, and a player with the Curse of the Frog can stand on a pole.
-- Cause: the poles 54993, 55083, 57431 and the exit pole 57626 have no script; 54993 and 55083 carry AIName SmartAI without
--   any smart_scripts row.
-- Checked: Vehicle.dbc 1749 / 1760 / 1945 have one seat each (10177 / 10208 / 10620); npc_spellclick_spells already casts
--   130074 "Stand On Balance Pole" (57626: 108699 "Ride Vehicle"), both are control-vehicle auras in SpellEffect.dbc.
--   The nine area triggers of the pools (6986-6992, 7011, 7012) are already bound to AreaTrigger_at_bassin_curse.
-- Change: ScriptName npc_wi_balance_pole on the four pole entries, the empty SmartAI name removed from 54993 and 55083.
-- Source: 5.4.8 client data (Vehicle.dbc, VehicleSeat.dbc, SpellEffect.dbc, AreaTrigger.dbc); LegionCore 7.3.5 (GPL2)
--   wandering_island.cpp vehicle_balance_pole and AreaTrigger_at_bassin_curse.
-- Rollback (the values before this update):
--   UPDATE `creature_template` SET `ScriptName`='' WHERE `entry` IN (54993,55083,57431,57626);
--   UPDATE `creature_template` SET `AIName`='SmartAI' WHERE `entry` IN (54993,55083);

UPDATE `creature_template` SET `ScriptName`='npc_wi_balance_pole' WHERE `entry` IN (54993,55083,57431,57626);
UPDATE `creature_template` SET `AIName`='' WHERE `entry` IN (54993,55083) AND `AIName`='SmartAI';
