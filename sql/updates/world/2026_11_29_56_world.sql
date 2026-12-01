-- Battle pet tamer intro: Audrey Burnhep 32008 / Varzok 32009 -> Julia 31316 / Zunta 31812 -> Dagra 31813, A Tamer's Homecoming 31917 / 31918
-- Source: Wowhead MoP Classic quest=32008 (Start+End Audrey Burnhep), 32009 (Start+End Varzok), 31316 (Start Audrey Burnhep),
--   31812 (Start Varzok, End Zunta), 31813 (Start Zunta, End Dagra the Fierce), 31917 (Start Bill Buckler, End Audrey Burnhep),
--   31918 (Start Cassandra Kaboom, End Varzok); SkyFire 5.4.8 and LegionCore 7.3.5 creature_queststarter/questender agree.
--   Without a starter for 32008/32009, 31316 (PrevQuestID 32008) and 31812 (PrevQuestID 32009) could never be offered.
-- Rollback: rollback_2026_11_29_56_world.sql
--   DELETE the rows below; INSERT creature_queststarter (66126,31812) and creature_questender (66126,31813) back.

-- starters
DELETE FROM creature_queststarter WHERE (id=63596 AND quest IN (32008,31316)) OR (id=63626 AND quest IN (32009,31812))
  OR (id=66126 AND quest IN (31812,31813)) OR (id=65656 AND quest=31917) OR (id=66422 AND quest=31918);
INSERT INTO creature_queststarter (id, quest) VALUES
(63596, 32008), -- Audrey Burnhep
(63596, 31316), -- Julia, The Pet Tamer
(63626, 32009), -- Varzok
(63626, 31812), -- Zunta, The Pet Tamer (was Zunta 66126)
(66126, 31813), -- Dagra the Fierce, from Zunta
(65656, 31917), -- A Tamer's Homecoming, Bill Buckler
(66422, 31918); -- A Tamer's Homecoming, Cassandra Kaboom

-- enders
DELETE FROM creature_questender WHERE (id=63596 AND quest=32008) OR (id=63626 AND quest=32009) OR (id IN (66126,66135) AND quest=31813);
INSERT INTO creature_questender (id, quest) VALUES
(63596, 32008), -- Audrey Burnhep
(63626, 32009), -- Varzok
(66135, 31813); -- Dagra the Fierce (was Zunta 66126)
