-- Rollback of 2026_12_19_14_world.sql (values read from world on dev before the update).
DELETE FROM `quest_template_addon` WHERE `ID`='27714';
DELETE FROM `quest_template_addon` WHERE `ID`='27715';
