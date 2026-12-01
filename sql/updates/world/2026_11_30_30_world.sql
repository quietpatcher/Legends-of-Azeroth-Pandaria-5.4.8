-- Rollback: rollback_2026_11_30_30_world.sql (re-inserts both spawns and the addon row, restores the old race masks and
--   ExclusiveGroup 0 on quests 9327 and 9329).
-- Entities: creature 16364 Infused Crystal (spawn 358705), creature 19456 Whitebark's Spirit (spawn 5127653),
--   quests 9327 and 9329 "The Forsaken", 8490 "Powering our Defenses", 10166 "Whitebark's Memory".
--
-- 1) Infused Crystal 16364: remove the permanent spawn 358705 (8278.23 -7224.09 138.06, 60 s respawn) and its addon row.
--    Cause: the crystal is placed by the player. With a permanent spawn next to the runestone there were two or more
--    crystals at the same time and the 60 second defence could start without the item being used.
--    Source: 5.4.8 client data (build 18414), SpellEffect.dbc: spell 28247 "Place Infused Crystal" (item 22693) has
--    effect 28 (summon) with creature 16364, summon properties 64, in front of the caster. The Cataclysm Preservation
--    Project world database (4.3.4) has no spawn of 16364. No pool, game event, formation, linked respawn or SmartAI
--    row refers to spawn 358705.
--
-- 2) Whitebark's Spirit 19456: remove the permanent spawn 5127653 (added by 2026_10_30_03 as a quest-ender spawn).
--    Cause: the spirit is summoned when the pendant is buried. A permanent spawn does not run the "just summoned"
--    SmartAI event (invincibility at 25% health), so it could be killed and never turned friendly for the hand-in.
--    Source: 5.4.8 client data, SpellEffect.dbc: spell 33980 "Bury Pendant" (item 28209) has effect 61 (send event)
--    with event 12530; `event_scripts` 12530 summons 19456 (command 10). The Cataclysm Preservation Project world
--    database has no spawn of 19456.
--    Not touched: the second `event_scripts` 12530 row (command 7, quest 10166). Quest 10166 has SpecialFlags 2 here, so
--    that row is what makes the quest completable; both come from the base world database.
--
-- 3) "The Forsaken": quest 9327 is the blood elf version, quest 9329 the version for the other Horde races. Both were
--    open to every Horde race without an exclusive group, so Arcanist Vandril offered both and High Executor Mavren
--    showed two hand-ins.
--    AllowableRaces 9327: 512 (blood elf, race 10). AllowableRaces 9329: 33554866 = orc 2 + undead 16 + tauren 32 +
--    troll 128 + goblin 256 + Horde pandaren 33554432 (race 26), from the race ids in ChrRaces.dbc.
--    ExclusiveGroup 9327 on both: taking or finishing one blocks the other.
--    Source: Wowhead (MoP Classic) quest 9327 "Race: Blood Elf", quest 9329 without a race label; Cataclysm Preservation
--    Project `quest_template_addon`: 9327 AllowableRaces 512, 9329 AllowableRaces 434, ExclusiveGroup 9327 on both
--    (4.3.4 has no pandaren, so the Horde pandaren bit is added here).
DELETE FROM `creature_addon` WHERE `guid`=358705;
DELETE FROM `creature` WHERE `guid`=358705 AND `id`=16364;

DELETE FROM `creature` WHERE `guid`=5127653 AND `id`=19456;

UPDATE `quest_template` SET `AllowableRaces`=512 WHERE `ID`=9327;
UPDATE `quest_template` SET `AllowableRaces`=33554866 WHERE `ID`=9329;
UPDATE `quest_template_addon` SET `ExclusiveGroup`=9327 WHERE `ID` IN (9327,9329);
