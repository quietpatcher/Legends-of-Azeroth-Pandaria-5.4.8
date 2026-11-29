/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_PALADINTRIGGERS_H
#define _PLAYERBOT_PALADINTRIGGERS_H

#include "GenericTriggers.h"
#include "SharedDefines.h"
#include "Unit.h"

class PlayerbotAI;

class SealTrigger : public HasAuraTrigger
{
public:
	SealTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "seal", 5.0f) {}
	bool IsActive() override;
};

// The blessing a paladin keeps up. Blessing of Kings (5% strength, agility and intellect) shares its category with Mark of
// the Wild, Legacy of the Emperor and Embrace of the Shale Spider; Blessing of Might (mastery) shares it with Grace of
// Air, Roar of Courage and Spirit Beast Blessing. Both go to the whole party or raid and a paladin has one of them out
// at a time, so the choice is made once, for the paladin itself: Kings unless somebody else already brings the stats
// buff, then Might unless somebody else already brings mastery.
enum class PaladinBlessing : uint8
{
    NONE,
    KINGS,
    MIGHT
};

PaladinBlessing ChoosePaladinBlessing(PlayerbotAI* botAI, Player* bot);

// A blessing lasts an hour, so its trigger asks for the cast only when the paladin can cast it right now (alive, on its
// feet, not riding, not casting) and at most once in ten seconds. Measured: a paladin on the road asked for Blessing of
// Kings every second for 50 seconds (49 tries, no other action in that time); a try that does not put the aura up must
// not come back every tick and keep the bot from everything below it.
class BlessingGate
{
protected:
    bool MayAsk(PlayerbotAI* botAI, Player* bot, char const* blessing, uint32 spellId);

private:
    uint32 _lastAsk = 0;
    uint32 _repeats = 0;
    uint32 _quietUntil = 0;
};

class BlessingOfKingsTrigger : public BuffTrigger, protected BlessingGate
{
public:
    BlessingOfKingsTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "blessing of kings", 2) {}
    bool IsActive() override;
};

class BlessingOfKingsOnPartyTrigger : public BuffOnPartyTrigger, protected BlessingGate
{
public:
    BlessingOfKingsOnPartyTrigger(PlayerbotAI* botAI) : BuffOnPartyTrigger(botAI, "blessing of kings", 2) {}
    bool IsActive() override;
};

class BlessingOfMightTrigger : public BuffTrigger, protected BlessingGate
{
public:
    BlessingOfMightTrigger(PlayerbotAI* botAI) : BuffTrigger(botAI, "blessing of might", 2) {}
    bool IsActive() override;
};

class BlessingOfMightOnPartyTrigger : public BuffOnPartyTrigger, protected BlessingGate
{
public:
    BlessingOfMightOnPartyTrigger(PlayerbotAI* botAI) : BuffOnPartyTrigger(botAI, "blessing of might", 2) {}
    bool IsActive() override;
};

#endif /*_PLAYERBOT_PALADINTRIGGERS_H*/