-- 46006 Ginny Goodwin (Andorhal flight master, faction 1075 hostile to Horde, unit_flags 768): flags_extra 0 -> 8194 (CREATURE_FLAG_EXTRA_CIVILIAN 2 + NO_COMBAT 8192).
-- Cause: since the CanStartAttack change (item 439) unit_flags 768 no longer stops her from attacking hostile-faction players; a Horde level 85 at the inn was killed by her melee (client combat log).
-- Source: ref_cpp creature_template 46006 (sniff-based) has flags_extra 8192 (NO_COMBAT); our row was copied from ref_alex (flags_extra 0). Tested on dev: 8192 alone did not stop her melee (core Unit::Attack does not check NO_COMBAT), so CIVILIAN (2) is added: Creature::CanStartAttack returns false for civilians. npcflag (gossip + flight master) is untouched.
-- Rollback: UPDATE creature_template SET flags_extra = 0 WHERE entry = 46006;
UPDATE creature_template SET flags_extra = 8194 WHERE entry = 46006;
