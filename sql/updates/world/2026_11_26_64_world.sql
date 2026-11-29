-- T449-NOENDER-QUEST-OFFER: Burning Steppes/Kodocaller chain faction leak. The Alliance chain 28239 Into the Black Tooth Hovel
-- (Keeshan 48109) -> 28245 Grunt Work -> 28246/28252 and the Horde chain 28433 Grunt Work -> 28435 The Kodocaller's Horn have
-- AllowableRaces 0, so Horde can start the Alliance chain at Keeshan (faction 35) and vice versa. Neighbouring quests already carry
-- the faction mask (28253 Alliance 18875469, 28432/28434/28436 Horde 33555378).
-- Source: ref_cpp quest_template_addon AllowableRaces 2098253 (Alliance) for 28239, 28245, 28246, 28252 and 946 (Horde) for 28433, 28435; same 4.x quest text.
-- Rollback: rollback_2026_11_26_64_world.sql (AllowableRaces back to 0).
UPDATE `quest_template` SET `AllowableRaces` = 18875469 WHERE `ID` IN (28239, 28245, 28246, 28252) AND `AllowableRaces` = 0;
UPDATE `quest_template` SET `AllowableRaces` = 33555378 WHERE `ID` IN (28433, 28435) AND `AllowableRaces` = 0;
