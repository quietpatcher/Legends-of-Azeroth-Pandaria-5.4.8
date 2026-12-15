-- Rollback of 2026_12_19_81_world.sql (values read from world on dev before the update).
DELETE FROM `creature_text` WHERE `CreatureID`='46654' AND `GroupID`='1' AND `ID`='0';
