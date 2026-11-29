-- Rollback: rollback_2026_11_27_80_world.sql (Road Rations 29885 PrevQuestID back to 29884).
-- Road Rations (29885, Rell Nightwind 66949) was never offered: its only prerequisite was the tracking quest 29884 "Tracking Event: Spies Leave" (objective credit 56223),
-- and nothing on the server grants or completes 29884 (no smart script, no relation, no condition; 29884 has no starter, no ender and is flagged tracking only).
-- Retail: Wowhead quest 29885 comment (patch 5.1.0, entropicdragon): "This quest becomes available after completing Jailbreak" (29562); Wowhead quest 29883 shows the same
-- prerequisite for the sister quest. The tracking quest only records that the scouts have left and is never a player-visible step. So the prerequisite is the visible quest Jailbreak.
-- Source: Wowhead quest 29885 / 29883 / 29884 pages (29884: "See the scouts off", tracking, no longer available); ref_cpp, ref_sf and ref_alex quest data carry no grant for 29884 either.
-- NextQuestID 32356 (Ambassadors Summoned tracking) and 29884's own row are left unchanged.
UPDATE `quest_template_addon` SET `PrevQuestID` = 29562 WHERE `ID` = 29885 AND `PrevQuestID` IN (29884, 29562);
