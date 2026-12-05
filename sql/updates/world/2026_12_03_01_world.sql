-- Lost Isles: Assistant Greely (38124) also gives and takes the follow-up quests 25122 and 25123.
-- Rollback:
--   DELETE FROM `creature_queststarter` WHERE (`id`,`quest`) IN ((38124,25122),(38124,25123));
--   DELETE FROM `creature_questender` WHERE (`id`,`quest`) IN ((38124,25122),(38124,25123));
-- Source: Wowhead quests 25122 (Morale Boost) and 25123 (Throw It On the Ground!) start and end at Assistant Greely in the Gallywix Labor Mine (secondary source, giver not re-checked on Wowhead for 5.4.8);
--   Wowhead npc 39199 / 38124 (both Assistant Greely); 5.4.8 SpellEffect.dbc: 39199 is a personal summon (73604 -> 73603) with no static spawn.
-- Cause: since sync151db (2026_11_28_93) the static 39199 spawn is gone; the personal summon after quest 25110 does not appear on dev (3 of 4 tries, fresh character 3-12),
--   so 25122/25123 (only 39199 as starter/ender) had no giver. 38124 is the same NPC (name, model) in the same spot and is already the giver of 25109/25110.
-- Change: add 38124 as starter and ender of 25122 and 25123 (PrevQuest 25110 still applies; the summoned 39199 keeps working as well).
DELETE FROM `creature_queststarter` WHERE (`id`,`quest`) IN ((38124,25122),(38124,25123));
INSERT INTO `creature_queststarter` (`id`,`quest`) VALUES (38124,25122),(38124,25123);
DELETE FROM `creature_questender` WHERE (`id`,`quest`) IN ((38124,25122),(38124,25123));
INSERT INTO `creature_questender` (`id`,`quest`) VALUES (38124,25122),(38124,25123);
