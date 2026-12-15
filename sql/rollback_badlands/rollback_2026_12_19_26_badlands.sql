-- Rollback of 2026_12_19_26_world.sql (values read from world on dev before the update).
DELETE FROM `spell_custom_attribute` WHERE `spell`='86557' AND `attribute`='SPELL_ATTR0_CU_DONT_SAVE_AURA_TO_DB';
DELETE FROM `spell_custom_attribute` WHERE `spell`='86637' AND `attribute`='SPELL_ATTR0_CU_DONT_SAVE_AURA_TO_DB';
DELETE FROM `spell_custom_attribute` WHERE `spell`='86675' AND `attribute`='SPELL_ATTR0_CU_DONT_SAVE_AURA_TO_DB';
DELETE FROM `spell_custom_attribute` WHERE `spell`='86723' AND `attribute`='SPELL_ATTR0_CU_DONT_SAVE_AURA_TO_DB';
DELETE FROM `spell_custom_attribute` WHERE `spell`='87737' AND `attribute`='SPELL_ATTR0_CU_DONT_SAVE_AURA_TO_DB';
DELETE FROM `spell_custom_attribute` WHERE `spell`='87785' AND `attribute`='SPELL_ATTR0_CU_DONT_SAVE_AURA_TO_DB';
DELETE FROM `spell_custom_attribute` WHERE `spell`='87790' AND `attribute`='SPELL_ATTR0_CU_DONT_SAVE_AURA_TO_DB';
