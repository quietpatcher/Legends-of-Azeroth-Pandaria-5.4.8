#include "PartyMemberWithoutAuraValue.h"

#include "Playerbots.h"
#include "Helper.h"

class PlayerWithoutAuraPredicate : public FindPlayerPredicate, public PlayerbotAIAware
{
public:
    PlayerWithoutAuraPredicate(PlayerbotAI* botAI, std::string const aura)
        : PlayerbotAIAware(botAI), FindPlayerPredicate(), auras(split(aura, ','))
    {
        if (!auras.empty())
            if (uint32 spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", auras.front())->Get())
                spellInfo = sSpellMgr->GetSpellInfo(spellId);
    }

public:
    bool Check(Unit* unit) override
    {
        if (!unit->IsAlive())
            return false;

        for (std::vector<std::string>::iterator i = auras.begin(); i != auras.end(); ++i)
        {
            if (botAI->HasAura(*i, unit))
                return false;
        }

        if (spellInfo)
        {
            // A raid buff cast on a pet of a group member goes to the whole group and leaves out every pet and guardian
            // (Spell::SelectImplicitRaidTargetsIfNeed). The pet never gets the aura, stayed "without aura" and the bot
            // recast the buff for as long as the pet was near (Mark of the Wild several times a second, for minutes).
            if (unit->GetTypeId() != TYPEID_PLAYER)
                for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
                    if (spellInfo->Effects[i].TargetA.GetTarget() == TARGET_UNIT_TARGET_OR_UNIT_PARTY)
                        return false;

            // Another buff of the same category (Blessing of Kings or Legacy of the Emperor for Mark of the Wild)
            if (botAI->HasBuffOfSameCategory(spellInfo->Id, unit))
                return false;
        }

        return true;
    }

private:
    std::vector<std::string> auras;
    SpellInfo const* spellInfo = nullptr;
};

Unit* PartyMemberWithoutAuraValue::Calculate()
{
    PlayerWithoutAuraPredicate predicate(botAI, qualifier);
    return FindPartyMember(predicate);
}
