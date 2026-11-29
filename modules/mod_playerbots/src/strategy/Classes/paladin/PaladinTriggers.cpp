/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 */

#include "PaladinTriggers.h"

#include "LastSpellCastValue.h"
#include "PaladinActions.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"

bool SealTrigger::IsActive()
{
	return !botAI->HasAura("seal of righteousness", bot) || !botAI->HasAura("seal of command", bot) || !botAI->HasAura("seal of insight", bot);
}

namespace
{
    constexpr uint32 SPELL_BLESSING_OF_KINGS = 20217;
    constexpr uint32 SPELL_BLESSING_OF_MIGHT = 19740;
}

PaladinBlessing ChoosePaladinBlessing(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    bool const knowsKings = context->GetValue<uint32>("spell id", "blessing of kings")->Get() != 0;
    bool const knowsMight = context->GetValue<uint32>("spell id", "blessing of might")->Get() != 0;
    if (!knowsKings && !knowsMight)
        return PaladinBlessing::NONE;

    bool ownKings = false;
    bool otherKings = false;
    bool otherMastery = false;
    ObjectGuid kingsCaster;
    for (auto const& itr : bot->GetAppliedAuras())
    {
        Aura const* aura = itr.second->GetBase();
        SpellInfo const* info = aura->GetSpellInfo();
        bool const mine = aura->GetCasterGUID() == bot->GetGUID();
        if (info->Id == SPELL_BLESSING_OF_KINGS)
        {
            if (mine)
                ownKings = true;
            else if (!otherKings || aura->GetCasterGUID() < kingsCaster)
            {
                otherKings = true;
                kingsCaster = aura->GetCasterGUID();
            }
            continue;
        }

        if (mine || !info->IsPositive())
            continue;

        // a mastery buff of somebody else: Blessing of Might of another paladin, or one that lasts (Grace of Air is an
        // area aura without a duration); a short proc is no raid buff
        if (info->Id != SPELL_BLESSING_OF_MIGHT && info->GetMaxDuration() > 0 &&
            info->GetMaxDuration() < 10 * MINUTE * IN_MILLISECONDS)
            continue;

        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
            if (info->Effects[i].ApplyAuraName == SPELL_AURA_MOD_RATING && (info->Effects[i].MiscValue & (1 << CR_MASTERY)))
                otherMastery = true;
    }

    // Two paladins that cast Kings in the same moment both see the other one's: the lower guid keeps Kings
    bool const statsByOther = botAI->HasBuffOfSameCategory(SPELL_BLESSING_OF_KINGS, bot) ||
        (otherKings && (!ownKings || kingsCaster < bot->GetGUID()));

    if (knowsKings && !statsByOther)
        return PaladinBlessing::KINGS;

    if (knowsMight && !otherMastery && !botAI->HasBuffOfSameCategory(SPELL_BLESSING_OF_MIGHT, bot))
        return PaladinBlessing::MIGHT;

    return PaladinBlessing::NONE;
}

namespace
{
    bool CanBlessNow(Player* bot)
    {
        return bot->IsAlive() && bot->IsStandState() && !bot->IsMounted() && !bot->IsFlying() &&
            !bot->HasUnitState(UNIT_STATE_IN_FLIGHT | UNIT_STATE_CASTING | UNIT_STATE_LOST_CONTROL);
    }
}

bool BlessingGate::MayAsk(PlayerbotAI* botAI, Player* bot, char const* blessing, uint32 spellIdOf)
{
    uint32 const now = getMSTime();
    uint32 const since = _lastAsk ? getMSTimeDiff(_lastAsk, now) : 0;
    if (_lastAsk && since < 10 * IN_MILLISECONDS)
        return false;
    if (_quietUntil)
    {
        if (int32(_quietUntil - now) > 0)
            return false;
        _quietUntil = 0;
    }

    // asked again right after the last try: that try did not put the aura up
    _repeats = (_lastAsk && since < 30 * IN_MILLISECONDS) ? _repeats + 1 : 0;
    _lastAsk = now;
    if (_repeats == 3)
    {
        // which check holds the cast back: the same ones the cast itself runs (CanCastSpell, the strict check of CastSpell)
        uint32 const spellId = spellIdOf;
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        int32 strict = -1;
        if (info)
        {
            Spell* test = new Spell(bot, info, TRIGGERED_IGNORE_POWER_AND_REAGENT_COST);
            test->m_targets.SetUnitTarget(bot);
            strict = int32(test->CheckPetCast(nullptr));
            delete test;
        }
        TC_LOG_INFO("playerbots", "BotLife {}: {} asked for 4 times in a row without effect (moving {}, combat {}, mana {}%, group {}, "
            "engine {}, victim {}, can cast {}, strict {}, cooldown {}, casting {}, last spell {})",
            bot->GetName(), blessing, bot->isMoving() ? 1 : 0, bot->IsInCombat() ? 1 : 0, uint32(bot->GetPowerPct(POWER_MANA)),
            bot->GetGroup() ? 1 : 0, uint32(botAI->GetState()), bot->GetVictim() ? 1 : 0,
            spellId && botAI->CanCastSpell(spellId, bot) ? 1 : 0, strict, spellId && bot->HasSpellCooldown(spellId) ? 1 : 0,
            bot->GetCurrentSpell(CURRENT_GENERIC_SPELL) ? 1 : 0,
            botAI->GetAiObjectContext()->GetValue<LastSpellCast&>("last spell cast")->Get().id);
        // the gate went to ten seconds because a try that does nothing must not come back every tick; a try that keeps
        // doing nothing comes back once a minute
        _quietUntil = now + 60 * IN_MILLISECONDS;
    }
    return true;
}

bool BlessingOfKingsTrigger::IsActive()
{
    return CanBlessNow(bot) && BuffTrigger::IsActive() && ChoosePaladinBlessing(botAI, bot) == PaladinBlessing::KINGS &&
        MayAsk(botAI, bot, "Blessing of Kings", SPELL_BLESSING_OF_KINGS);
}

bool BlessingOfKingsOnPartyTrigger::IsActive()
{
    return CanBlessNow(bot) && BuffOnPartyTrigger::IsActive() && ChoosePaladinBlessing(botAI, bot) == PaladinBlessing::KINGS &&
        MayAsk(botAI, bot, "Blessing of Kings (party)", SPELL_BLESSING_OF_KINGS);
}

bool BlessingOfMightTrigger::IsActive()
{
    return CanBlessNow(bot) && BuffTrigger::IsActive() && ChoosePaladinBlessing(botAI, bot) == PaladinBlessing::MIGHT &&
        MayAsk(botAI, bot, "Blessing of Might", SPELL_BLESSING_OF_MIGHT);
}

bool BlessingOfMightOnPartyTrigger::IsActive()
{
    return CanBlessNow(bot) && BuffOnPartyTrigger::IsActive() && ChoosePaladinBlessing(botAI, bot) == PaladinBlessing::MIGHT &&
        MayAsk(botAI, bot, "Blessing of Might (party)", SPELL_BLESSING_OF_MIGHT);
}