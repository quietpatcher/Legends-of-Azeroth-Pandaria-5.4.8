-- 97/14126 Life Savings landing: Doc Zapnozzle (36608, guid 371521) and Geargrinder Gizmo (36600, guid 375711) were never shown to the
-- goblin right after the landing at Shipwreck Shore.
-- Rollback: DELETE FROM `creature_addon` WHERE `guid` = 371521 AND `auras` = '49416'; UPDATE `creature_addon` SET `auras` = '68327 91298' WHERE `guid` = 375711 AND `auras` = '68327 91298 49416';
-- Source: 5.4.8 client data (Spell.dbc/SpellEffect.dbc): 69010 "Near Death!" = stun + MOD_INVISIBILITY type 7 (given to the player by the 91847 link on
--   rewarding 14126, removed by 14239 via 69013); 68327 = "Infrared Heat Signature" and 91298 = "Cosmetic - Sit" (cosmetic dummies, no visibility effect);
--   49416 "Generic Quest Invisibility Detection 1" = MOD_INVISIBILITY_DETECT type 7, the generic quest detect aura that the Cataclysm creature data
--   (ref TDB 434, entry 40150, guids 384459/384469/384480) puts on creature addons.
--   Core: WorldObject::CanDetectInvisibilityOf returns false when the seer is invisible and a Unit target has no detect flag for the seer's
--   invisibility types ((m_invisibility.flags & target.m_invisibilityDetect.flags) != m_invisibility.flags); gameobjects skip that test, which is why the
--   gameobject in the same phase was shown and the two creatures were not. Both creatures get the type 7 detect aura; the player keeps Near Death!.
-- creature_addon replaces the template addon completely, so Gizmo's existing auras stay in the row.
DELETE FROM `creature_addon` WHERE `guid` = 371521;
INSERT INTO `creature_addon` (`guid`, `auras`) VALUES (371521, '49416');
UPDATE `creature_addon` SET `auras` = '68327 91298 49416' WHERE `guid` = 375711 AND `auras` = '68327 91298';
