-- Battle Pet Tamers: Kalimdor (31889 Alliance, 31891 Horde) -> Grand Master Trixxy (31897)
-- Source: Wowhead MoP Classic quest=31889 "Start: Audrey Burnhep", quest=31891 "Start: Varzok", both without an ender
--   (Flags 0x10000 QUEST_FLAGS_AUTO_COMPLETE: turned in from the quest log); SkyFire 5.4.8 world and LegionCore 7.3.5 world:
--   creature_queststarter 63596 -> 31889 and 63626 -> 31891, no creature_questender for either quest.
--   31897: SkyFire PrevQuestId 0 with NextQuestId 31897 on both 31889 and 31891; Wowhead series 31889 -> 31897 and 31891 -> 31897.
--   PrevQuestID 31891 is Horde-only and is checked together with the NextQuestID dependents, so Alliance (31889) never got 31897.
--   66260 Master Hight (Kun-Lai Summit) is not an ender of 31889 in any source.
-- Rollback: rollback_2026_11_29_53_world.sql
--   DELETE FROM creature_queststarter WHERE (id=63596 AND quest=31889) OR (id=63626 AND quest=31891);
--   DELETE FROM creature_questender WHERE id=66260 AND quest=31889; INSERT INTO creature_questender (id,quest) VALUES (66260,31889);
--   UPDATE quest_template_addon SET PrevQuestID=31891 WHERE ID=31897;

-- 31889 starter Audrey Burnhep 63596, 31891 starter Varzok 63626
DELETE FROM creature_queststarter WHERE (id=63596 AND quest=31889) OR (id=63626 AND quest=31891);
INSERT INTO creature_queststarter (id, quest) VALUES
(63596, 31889),
(63626, 31891);

-- 31889: no ender (auto complete), remove 66260
DELETE FROM creature_questender WHERE id=66260 AND quest=31889;

-- 31897 Grand Master Trixxy: reached through NextQuestID of 31889 and 31891
UPDATE quest_template_addon SET PrevQuestID=0 WHERE ID=31897;
