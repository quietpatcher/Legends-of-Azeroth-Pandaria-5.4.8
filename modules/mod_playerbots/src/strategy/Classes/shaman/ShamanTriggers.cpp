/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 */

#include "ShamanTriggers.h"

#include "Playerbots.h"

bool ShamanWeaponNoImbueTrigger::IsActive()
{
    Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
    if (!item || item->IsBroken() || item->GetTemplate()->Class != ITEM_CLASS_WEAPON ||
        item->GetTemplate()->SubClass == ITEM_SUBCLASS_WEAPON_FISHING_POLE)
        return false;

    return !item->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT);
}
