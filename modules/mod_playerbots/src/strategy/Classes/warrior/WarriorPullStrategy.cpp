/*
 * AC parity (#408): ported from AC mod-playerbots Ai/Class/Warrior/Strategy/WarriorPullStrategy.cpp.
 *
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option) any later version.
 */

#include "WarriorPullStrategy.h"

#include "AiObjectContext.h"
#include "Player.h"
#include "PlayerbotAI.h"

std::string WarriorPullStrategy::GetPullActionName() const
{
    Unit* target = GetTarget();
    if (!target)
        return PullStrategy::GetPullActionName();

    // #408: "heroic throw" has no action registered on this fork (AC registers it in its class
    // ActionContext). PullAction::Execute() dispatches GetPullActionName() through DoSpecificAction(), so
    // resolve the action as well, otherwise the pull would name an action the bot cannot run.
    if (botAI->CanCastSpell("heroic throw", target) && botAI->GetAiObjectContext()->GetAction("heroic throw"))
        return "heroic throw";

    // Beyond AC: Heroic Throw comes at level 22 and has a cooldown, and 5.4.8 has no ranged slot, so "shoot" never works
    // for a warrior and the pull ended after 15 s without a blow. Taunt (level 12, 30 yd) starts the fight as well, as
    // Provoke does for a monk (MonkPullStrategy).
    if (botAI->CanCastSpell("taunt", target) && botAI->GetAiObjectContext()->GetAction("taunt"))
        return "taunt";

    return PullStrategy::GetPullActionName();
}
