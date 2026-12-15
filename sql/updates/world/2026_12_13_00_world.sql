-- Vehicle 33706 needs the spellclick flag in its template: a respawn resets npcflag from the template.
-- Source: core code (Creature respawn). Rollback: UPDATE creature_template SET npcflag = npcflag & ~16777216 WHERE entry = 33706;
UPDATE creature_template SET npcflag = npcflag | 16777216 WHERE entry = 33706;
