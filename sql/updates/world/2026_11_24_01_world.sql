-- Gardener Fran (62377): the "hops" gossip option never gives the Hop Hunting (30053) kill credit.
-- Cause: smart_scripts 62377 id 4 (event 62, gossip select) uses event_param1 = 62377 (the creature entry) and
--   event_param2 = 1 (option of the unused menu 62377). The creature uses gossip_menu_id 13850, whose single option
--   (OptionID 0, condition: quest 30053 taken) is the hops option. The event never matched, so no credit.
-- Source: Gai Lan 57385 (menu 13334, option 0) and Den Mudclaw 62385 (menu 13853, option 0) use the same pattern
--   (event_param1 = menu id, event_param2 = option id); Wowhead MoP Classic: Hop Hunting 30053 objective "Ask Gardener Fran,
--   Gai Lan, and Den Mudclaw for hops". Rows 0-2 (menu 62377 option 0 "I'm ready to go!") are left untouched.
-- Rollback:
--   UPDATE `smart_scripts` SET `event_param1` = 62377, `event_param2` = 1 WHERE `entryorguid` = 62377 AND `source_type` = 0 AND `id` = 4;
UPDATE `smart_scripts` SET `event_param1` = 13850, `event_param2` = 0 WHERE `entryorguid` = 62377 AND `source_type` = 0 AND `id` = 4;
