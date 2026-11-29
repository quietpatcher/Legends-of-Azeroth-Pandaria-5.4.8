/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_SHAMANTRIGGERS_H
#define _PLAYERBOT_SHAMANTRIGGERS_H

#include "GenericTriggers.h"
#include "SharedDefines.h"

class PlayerbotAI;

// A weapon in the given hand that carries no temporary enchant: time for a weapon imbue (Windfury, Flametongue,
// Frostbrand, Earthliving or Rockbiter Weapon). A shield or a held item in the off hand never counts.
class ShamanWeaponNoImbueTrigger : public Trigger
{
public:
    ShamanWeaponNoImbueTrigger(PlayerbotAI* botAI, std::string const name, uint8 slot) : Trigger(botAI, name, 2), slot(slot) {}

    bool IsActive() override;

private:
    uint8 slot;
};

#endif
