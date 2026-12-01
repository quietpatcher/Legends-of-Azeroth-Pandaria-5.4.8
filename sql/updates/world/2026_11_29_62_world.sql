-- Rollback: UPDATE `smart_scripts` SET `link`=4 WHERE `source_type`=0 AND `entryorguid`=25806 AND `id`=2; UPDATE `smart_scripts` SET `link`=5 WHERE `source_type`=0 AND `entryorguid`=8978 AND `id`=0;
-- Entity: creature 25806 Loot Crazed Poacher (48 spawns, Borean Tundra) row 2 and 8978 Thauris Balgarr (5 spawns, Burning Steppes) row 0. Both rows set link to a row id that does not exist (4 and 5): the engine logs "Link Event not found" and skips.
-- Source: Cataclysm Preservation Project world database (4.3.4): same rows with link 0 (25806 id 2, 8978 id 0).
UPDATE `smart_scripts` SET `link`=0 WHERE `source_type`=0 AND `entryorguid`=25806 AND `id`=2 AND `link`=4;
UPDATE `smart_scripts` SET `link`=0 WHERE `source_type`=0 AND `entryorguid`=8978 AND `id`=0 AND `link`=5;
